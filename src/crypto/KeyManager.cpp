#include <QFile>
#include <QSaveFile>
#include <QIODevice>
#include "KeyManager.h"
#include "core/Application.h"
#include "database/DatabaseManager.h" // Подключаем, так как используем его методы

#include <sodium.h>
#include <QDataStream>
#include <QDebug>
#include <QDateTime>

// ==================== КОНСТРУКТОР / ДЕСТРУКТОР ====================

KeyManager::KeyManager(DatabaseManager* dbManager, QObject *parent) 
    : QObject(parent), m_db(dbManager), m_keysLoaded(false)
{
    if (!m_db) {
        qCritical() << "[KeyManager] КРИТИЧЕСКАЯ ОШИБКА: DatabaseManager не передан!";
    }
    
    // Убеждаемся, что libsodium инициализирована
    if (sodium_init() < 0) {
        qCritical() << "[KeyManager] Не удалось инициализировать libsodium!";
    }
    
    qDebug() << "[KeyManager] Инициализирован.";
}

KeyManager::~KeyManager()
{
    clearLocalKeys();
    clearAllRppSessions();
    
    // Затираем мастер-ключ при уничтожении менеджера
    secureZeroMemory(m_masterKey);
}

// ==================== УПРАВЛЕНИЕ ЛОКАЛЬНЫМИ КЛЮЧАМИ ====================

bool KeyManager::generateAndSaveLocalKeys(const QString& userPassword)
{
    if (!m_db) return false;

    qDebug() << "[KeyManager] Генерация и сохранение новых локальных ключей...";

    // 1. Получаем или генерируем соль для мастер-ключа
    QByteArray salt = m_db->getSetting("master_salt").toUtf8();
    if (salt.size() < crypto_pwhash_SALTBYTES) {
        salt.resize(crypto_pwhash_SALTBYTES);
        randombytes_buf(salt.data(), salt.size());
        m_db->setSetting("master_salt", QString::fromLatin1(salt.toBase64()));
        qDebug() << "[KeyManager] Сгенерирована новая соль для мастер-ключа.";
    } else {
        salt = QByteArray::fromBase64(salt);
    }

    // 2. Деривируем мастер-ключ из пароля
    m_masterKey = deriveMasterKey(userPassword, salt);
    if (m_masterKey.isEmpty()) {
        emit keyErrorOccurred("generate", "Failed to derive master key");
        return false;
    }

    // 3. Генерируем пару ключей X25519 через RPPProtocol
    RPPProtocol* rpp = Application::instance().rpp();
    if (!rpp) {
        qCritical() << "[KeyManager] RPPProtocol недоступен!";
        return false;
    }

    RPPKeyPair newKeys = rpp->generateLocalKeyPair();
    if (!newKeys.isValid()) {
        emit keyErrorOccurred("generate", "Failed to generate X25519 keypair");
        return false;
    }

    // 4. Шифруем приватный ключ перед сохранением в БД
    QByteArray encryptedPrivKey = encryptKeyData(newKeys.privateKey, m_masterKey);
    
    // Затираем открытый приватный ключ из памяти RPPProtocol (он уже зашифрован и сохранен)
    // Примечание: RPPProtocol хранит его для работы, но мы можем очистить нашу локальную копию
    secureZeroMemory(newKeys.privateKey); 

    if (encryptedPrivKey.isEmpty()) {
        emit keyErrorOccurred("generate", "Failed to encrypt private key");
        return false;
    }

    // 5. Сохраняем в БД (публичный ключ и fingerprint храним в открытом виде, они не секретны)
    bool saved = m_db->saveUserKey(
        "X25519_CHACHA20", 
        encryptedPrivKey, 
        newKeys.publicKey, 
        newKeys.fingerprint
    );

    if (saved) {
        m_keysLoaded = true;
        m_localKeyPair = newKeys; // Сохраняем открытые ключи в памяти для быстрого доступа
        qDebug() << "[✓] Локальные ключи успешно сгенерированы и сохранены в БД.";
        emit localKeysGenerated(newKeys.fingerprint);
    } else {
        emit keyErrorOccurred("generate", "Failed to save keys to database");
    }

    return saved;
}

bool KeyManager::loadLocalKeys(const QString& userPassword)
{
    if (!m_db) return false;

    qDebug() << "[KeyManager] Загрузка локальных ключей из БД...";

    // 1. Получаем соль и деривируем мастер-ключ
    QByteArray saltB64 = m_db->getSetting("master_salt").toUtf8();
    if (saltB64.isEmpty()) {
        qWarning() << "[KeyManager] Соль не найдена. Ключи еще не генерировались.";
        return false;
    }
    QByteArray salt = QByteArray::fromBase64(saltB64);

    m_masterKey = deriveMasterKey(userPassword, salt);
    if (m_masterKey.isEmpty()) {
        emit keyErrorOccurred("load", "Failed to derive master key (wrong password?)");
        return false;
    }

    // 2. Читаем зашифрованные ключи из БД
    QByteArray encryptedPrivKey, pubKey;
    QString fingerprint;
    
    if (!m_db->getUserKey("X25519_CHACHA20", encryptedPrivKey, pubKey, fingerprint)) {
        qWarning() << "[KeyManager] Ключи не найдены в БД.";
        secureZeroMemory(m_masterKey);
        return false;
    }

    // 3. Расшифровываем приватный ключ
    QByteArray decryptedPrivKey = decryptKeyData(encryptedPrivKey, m_masterKey);
    
    // Затираем зашифрованные данные и мастер-ключ (он больше не нужен в памяти, если мы не храним сессии)
    // Но мастер-ключ нам еще понадобится для сессий, поэтому пока оставим.
    secureZeroMemory(encryptedPrivKey);

    if (decryptedPrivKey.isEmpty()) {
        qCritical() << "[✗] Ошибка расшифровки приватного ключа. Неверный пароль или повреждены данные!";
        secureZeroMemory(m_masterKey);
        emit keyErrorOccurred("load", "Decryption failed. Invalid password or corrupted data.");
        return false;
    }

    // 4. Формируем структуру и передаем в RPPProtocol
    RPPKeyPair loadedKeys;
    loadedKeys.privateKey = decryptedPrivKey;
    loadedKeys.publicKey = pubKey;
    loadedKeys.fingerprint = fingerprint;

    RPPProtocol* rpp = Application::instance().rpp();
    if (rpp) {
        rpp->setLocalKeyPair(loadedKeys);
    }

    // 5. Сохраняем в памяти менеджера (приватный ключ затираем, он теперь в RPPProtocol)
    m_localKeyPair = loadedKeys;
    secureZeroMemory(m_localKeyPair.privateKey); // Оставляем копию в KeyManager "чистой"
    m_localKeyPair.privateKey.clear(); 

    m_keysLoaded = true;
    qDebug() << "[✓] Локальные ключи успешно загружены и расшифрованы. Fingerprint:" << fingerprint;
    
    return true;
}

const RPPKeyPair& KeyManager::localKeyPair() const
{
    return m_localKeyPair;
}

bool KeyManager::hasLocalKeys() const
{
    return m_keysLoaded && !m_localKeyPair.publicKey.isEmpty();
}

void KeyManager::clearLocalKeys()
{
    qDebug() << "[KeyManager] Очистка локальных ключей...";
    
    // Затираем приватный ключ в памяти
    secureZeroMemory(m_localKeyPair.privateKey);
    m_localKeyPair = RPPKeyPair();
    
    // Затираем мастер-ключ
    secureZeroMemory(m_masterKey);
    
    m_keysLoaded = false;
    
    // Очищаем RPPProtocol
    RPPProtocol* rpp = Application::instance().rpp();
    if (rpp) {
        // В RPPProtocol нужно добавить метод clearLocalKeys(), если его нет
        // rpp->clearLocalKeys(); 
    }

    emit keysCleared();
}

// ==================== УПРАВЛЕНИЕ СЕССИОННЫМИ КЛЮЧАМИ RPP ====================

bool KeyManager::saveRppSession(const QString& otherUser, const RPPSessionKeys& keys)
{
    if (!m_db || m_masterKey.isEmpty()) {
        qWarning() << "[KeyManager] Невозможно сохранить сессию: нет БД или мастер-ключа.";
        return false;
    }

    // 1. Сериализуем ключи в один байтовый массив
    QByteArray serializedKeys;
    QDataStream stream(&serializedKeys, QIODevice::WriteOnly);
    stream << keys.encryptionKey << keys.authKey << keys.macKey << keys.salt;

    // 2. Шифруем сериализованные данные
    QByteArray encryptedBlob = encryptKeyData(serializedKeys, m_masterKey);
    secureZeroMemory(serializedKeys); // Затираем открытые ключи из памяти

    if (encryptedBlob.isEmpty()) {
        emit keyErrorOccurred("save_session", "Failed to encrypt session keys");
        return false;
    }

    // 3. Сохраняем в БД
    bool saved = m_db->saveRppSessionBlob(otherUser, encryptedBlob);
    
    if (saved) {
        qDebug() << "[✓] Сессия RPP с" << otherUser << "зашифрована и сохранена.";
    }
    return saved;
}

bool KeyManager::loadRppSession(const QString& otherUser, RPPSessionKeys& outKeys)
{
    if (!m_db || m_masterKey.isEmpty()) {
        return false;
    }

    // 1. Читаем зашифрованный blob из БД
    QByteArray encryptedBlob;
    if (!m_db->getRppSessionBlob(otherUser, encryptedBlob)) {
        return false; // Сессия не найдена
    }

    // 2. Расшифровываем
    QByteArray serializedKeys = decryptKeyData(encryptedBlob, m_masterKey);
    secureZeroMemory(encryptedBlob);

    if (serializedKeys.isEmpty()) {
        qWarning() << "[KeyManager] Ошибка расшифровки сессии с" << otherUser;
        return false;
    }

    // 3. Десериализуем обратно в структуру
    QDataStream stream(serializedKeys);
    stream >> outKeys.encryptionKey >> outKeys.authKey >> outKeys.macKey >> outKeys.salt;
    
    secureZeroMemory(serializedKeys); // Затираем открытые ключи

    if (!outKeys.isValid()) {
        qWarning() << "[KeyManager] Десериализованные ключи сессии невалидны.";
        return false;
    }

    qDebug() << "[✓] Сессия RPP с" << otherUser << "успешно загружена и расшифрована.";
    return true;
}

void KeyManager::clearRppSession(const QString& otherUser)
{
    if (m_db) {
        m_db->deleteRppSession(otherUser);
        qDebug() << "[KeyManager] Сессия с" << otherUser << "удалена.";
    }
}

void KeyManager::clearAllRppSessions()
{
    if (m_db) {
        m_db->clearAllRppSessions();
        qDebug() << "[KeyManager] Все сессии RPP удалены.";
    }
}

// ==================== ВНУТРЕННИЕ МЕТОДЫ (КРИПТОГРАФИЯ ХРАНИЛИЩА) ====================

QByteArray KeyManager::deriveMasterKey(const QString& userPassword, const QByteArray& salt) const
{
    QByteArray masterKey(crypto_secretbox_KEYBYTES, 0); // 32 байта
    QByteArray pwdUtf8 = userPassword.toUtf8();

    // Используем Argon2id (самый стойкий алгоритм KDF на сегодня)
    // Opslimit и Memlimit - INTERACTIVE (быстро для пользователя, но стойко к брутфорсу)
    int result = crypto_pwhash(
        (unsigned char*)masterKey.data(),
        masterKey.size(),
        pwdUtf8.constData(), pwdUtf8.size(),
        (const unsigned char*)salt.constData(),
        crypto_pwhash_OPSLIMIT_INTERACTIVE,
        crypto_pwhash_MEMLIMIT_INTERACTIVE,
        crypto_pwhash_ALG_ARGON2ID13
    );

    if (result != 0) {
        qCritical() << "[KeyManager] Out of memory during master key derivation!";
        return QByteArray();
    }

    return masterKey;
}

QByteArray KeyManager::encryptKeyData(const QByteArray& rawData, const QByteArray& masterKey) const
{
    if (rawData.isEmpty() || masterKey.size() != crypto_secretbox_KEYBYTES) {
        return QByteArray();
    }

    // Генерируем случайный nonce (24 байта для XSalsa20)
    QByteArray nonce(crypto_secretbox_NONCEBYTES, 0);
    randombytes_buf(nonce.data(), nonce.size());

    // Выделяем память под шифротекст + MAC (16 байт)
    QByteArray ciphertext(rawData.size() + crypto_secretbox_MACBYTES, 0);

    // Шифруем (XSalsa20-Poly1305)
    if (crypto_secretbox_easy(
        (unsigned char*)ciphertext.data(),
        (const unsigned char*)rawData.constData(), rawData.size(),
        (const unsigned char*)nonce.constData(),
        (const unsigned char*)masterKey.constData()) != 0) {
        return QByteArray();
    }

    // Возвращаем Nonce + Ciphertext (чтобы при расшифровке знать, какой nonce использовать)
    return nonce + ciphertext;
}

QByteArray KeyManager::decryptKeyData(const QByteArray& encryptedData, const QByteArray& masterKey) const
{
    int nonceSize = crypto_secretbox_NONCEBYTES;
    int macSize = crypto_secretbox_MACBYTES;

    // Минимальный размер: Nonce (24) + MAC (16) = 40 байт
    if (encryptedData.size() < nonceSize + macSize || 
        masterKey.size() != crypto_secretbox_KEYBYTES) {
        return QByteArray();
    }

    // Разделяем Nonce и Ciphertext
    QByteArray nonce = encryptedData.left(nonceSize);
    QByteArray ciphertext = encryptedData.mid(nonceSize);

    // Выделяем память под открытый текст
    QByteArray plaintext(ciphertext.size() - macSize, 0);

    // Расшифровываем и проверяем аутентичность (Poly1305 MAC)
    if (crypto_secretbox_open_easy(
        (unsigned char*)plaintext.data(),
        (const unsigned char*)ciphertext.constData(), ciphertext.size(),
        (const unsigned char*)nonce.constData(),
        (const unsigned char*)masterKey.constData()) != 0) {
        // Ошибка расшифровки (неверный ключ или данные повреждены)
        return QByteArray();
    }

    return plaintext;
}

void KeyManager::secureZeroMemory(QByteArray& data) const
{
    if (!data.isEmpty()) {
        // sodium_memzero гарантированно затирает память и не оптимизируется компилятором
        sodium_memzero(data.data(), data.size());
        data.clear();
    }
}