#include "ProfileManager.h"

#include <sodium.h>
#include <QFile>
#include <QDir>
#include <QStandardPaths>
#include <QJsonDocument>
#include <QJsonObject>
#include <QCryptographicHash>
#include <QDebug>

// ==================== КОНСТРУКТОР ====================

ProfileManager::ProfileManager(const QString& profilePath)
{
    if (profilePath.isEmpty()) {
        // Используем стандартную папку данных приложения (AppData / .config)
        QString dataPath = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        QDir().mkpath(dataPath); // Создаем папку, если её нет
        m_profilePath = dataPath + "/profile.dat";
    } else {
        m_profilePath = profilePath;
    }
    
    // Убеждаемся, что libsodium инициализирована
    if (sodium_init() < 0) {
        qCritical() << "[ProfileManager] Не удалось инициализировать libsodium!";
    }
}

// ==================== УТИЛИТЫ ФАЙЛОВОЙ СИСТЕМЫ ====================

QString ProfileManager::profilePath() const
{
    return m_profilePath;
}

bool ProfileManager::hasSavedProfile() const
{
    return QFile::exists(m_profilePath);
}

bool ProfileManager::deleteProfile()
{
    QFile file(m_profilePath);
    if (!file.exists()) return true;

    // БЕЗОПАСНОЕ УДАЛЕНИЕ: Перед удалением перезаписываем файл нулями,
    // чтобы данные нельзя было восстановить программами для recovery.
    if (file.open(QIODevice::ReadWrite)) {
        qint64 size = file.size();
        if (size > 0) {
            QByteArray zeros(size, 0);
            file.write(zeros);
            file.flush();
        }
        file.close();
    }

    bool removed = file.remove();
    if (removed) {
        qDebug() << "[ProfileManager] Профиль безопасно удален.";
    }
    return removed;
}

// ==================== СЕРИАЛИЗАЦИЯ (JSON) ====================

QByteArray ProfileManager::serializeProfile(const ProfileData& data) const
{
    QJsonObject json;
    json["username"] = data.username;
    json["server"] = data.server;
    json["port"] = data.port;
    json["rpp_enabled"] = data.rppEnabled;
    json["last_login"] = data.lastLogin.toString(Qt::ISODate);
    json["client_version"] = data.clientVersion;

    return QJsonDocument(json).toJson(QJsonDocument::Compact);
}

bool ProfileManager::deserializeProfile(const QByteArray& jsonBytes, ProfileData& outData) const
{
    QJsonParseError error;
    QJsonDocument doc = QJsonDocument::fromJson(jsonBytes, &error);

    if (error.error != QJsonParseError::NoError || !doc.isObject()) {
        qWarning() << "[ProfileManager] Ошибка парсинга JSON профиля:" << error.errorString();
        return false;
    }

    QJsonObject json = doc.object();
    outData.username = json["username"].toString();
    outData.server = json["server"].toString();
    outData.port = static_cast<quint16>(json["port"].toInt(25565));
    outData.rppEnabled = json["rpp_enabled"].toBool(true);
    outData.lastLogin = QDateTime::fromString(json["last_login"].toString(), Qt::ISODate);
    outData.clientVersion = json["client_version"].toString();

    if (outData.username.isEmpty()) {
        qWarning() << "[ProfileManager] В профиле отсутствует имя пользователя.";
        return false;
    }

    return true;
}

// ==================== КРИПТОГРАФИЯ ====================

QByteArray ProfileManager::deriveKey(const QString& password, const QByteArray& salt) const
{
    QByteArray key(crypto_aead_chacha20poly1305_ietf_KEYBYTES, 0); // 32 байта
    QByteArray pwdUtf8 = password.toUtf8();
    
    // Argon2id требует соль строго определенного размера (16 байт).
    // Если соль другого размера, хэшируем её до нужного.
    QByteArray actualSalt = salt;
    if (actualSalt.size() != crypto_pwhash_SALTBYTES) {
        actualSalt = QCryptographicHash::hash(salt, QCryptographicHash::Sha256);
        actualSalt.resize(crypto_pwhash_SALTBYTES);
    }

    // Используем Argon2id (INTERACTIVE - баланс скорости и стойкости)
    int result = crypto_pwhash(
        (unsigned char*)key.data(), key.size(),
        pwdUtf8.constData(), pwdUtf8.size(),
        (const unsigned char*)actualSalt.constData(),
        crypto_pwhash_OPSLIMIT_INTERACTIVE,
        crypto_pwhash_MEMLIMIT_INTERACTIVE,
        crypto_pwhash_ALG_ARGON2ID13
    );

    if (result != 0) {
        qCritical() << "[ProfileManager] Ошибка деривации ключа (нехватка памяти?)";
        return QByteArray();
    }

    return key;
}

QByteArray ProfileManager::encryptData(const QByteArray& plaintext, const QByteArray& key) const
{
    if (key.size() != crypto_aead_chacha20poly1305_ietf_KEYBYTES) {
        return QByteArray();
    }

    // Генерируем случайный Nonce (24 байта для IETF варианта)
    QByteArray nonce(crypto_aead_chacha20poly1305_ietf_NPUBBYTES, 0);
    randombytes_buf(nonce.data(), nonce.size());

    // Выделяем память под шифротекст + MAC (16 байт)
    QByteArray ciphertext(plaintext.size() + crypto_aead_chacha20poly1305_ietf_ABYTES, 0);
    unsigned long long ciphertext_len = 0;

    // Шифруем (AEAD: шифрование + аутентификация)
    int result = crypto_aead_chacha20poly1305_ietf_encrypt(
        (unsigned char*)ciphertext.data(), &ciphertext_len,
        (const unsigned char*)plaintext.constData(), plaintext.size(),
        nullptr, 0, // Нет дополнительных данных (AAD)
        nullptr,
        (const unsigned char*)nonce.constData(),
        (const unsigned char*)key.constData()
    );

    if (result != 0) {
        qCritical() << "[ProfileManager] Ошибка шифрования профиля!";
        return QByteArray();
    }

    ciphertext.resize(ciphertext_len);

    // Возвращаем Nonce + Ciphertext
    return nonce + ciphertext;
}

QByteArray ProfileManager::decryptData(const QByteArray& encryptedData, const QByteArray& key) const
{
    int nonceSize = crypto_aead_chacha20poly1305_ietf_NPUBBYTES; // 24
    int macSize = crypto_aead_chacha20poly1305_ietf_ABYTES;      // 16

    // Минимальный размер: Nonce (24) + MAC (16) = 40 байт
    if (encryptedData.size() < nonceSize + macSize || 
        key.size() != crypto_aead_chacha20poly1305_ietf_KEYBYTES) {
        return QByteArray();
    }

    // Разделяем Nonce и Ciphertext
    QByteArray nonce = encryptedData.left(nonceSize);
    QByteArray ciphertext = encryptedData.mid(nonceSize);

    // Выделяем память под открытый текст
    QByteArray plaintext(ciphertext.size() - macSize, 0);
    unsigned long long plaintext_len = 0;

    // Расшифровываем и проверяем MAC
    int result = crypto_aead_chacha20poly1305_ietf_decrypt(
        (unsigned char*)plaintext.data(), &plaintext_len,
        nullptr,
        (const unsigned char*)ciphertext.constData(), ciphertext.size(),
        nullptr, 0, // AAD
        (const unsigned char*)nonce.constData(),
        (const unsigned char*)key.constData()
    );

    if (result != 0) {
        // Ошибка аутентификации! Неверный пароль или файл поврежден.
        return QByteArray();
    }

    plaintext.resize(plaintext_len);
    return plaintext;
}

// ==================== ПУБЛИЧНЫЕ МЕТОДЫ (SAVE / LOAD) ====================

bool ProfileManager::saveProfile(const QString& username, const QString& password, 
                                 const QString& server, quint16 port, bool rppEnabled)
{
    qDebug() << "[ProfileManager] Сохранение профиля для" << username << "...";

    // 1. Формируем данные профиля
    ProfileData data;
    data.username = username;
    data.server = server;
    data.port = port;
    data.rppEnabled = rppEnabled;
    data.lastLogin = QDateTime::currentDateTimeUtc();
    data.clientVersion = "RUPIE C++ v1.0";

    // 2. Сериализуем в JSON
    QByteArray jsonBytes = serializeProfile(data);
    if (jsonBytes.isEmpty()) return false;

    // 3. Генерируем случайную соль (16 байт)
    QByteArray salt(crypto_pwhash_SALTBYTES, 0);
    randombytes_buf(salt.data(), salt.size());

    // 4. Деривируем ключ из пароля (Argon2id)
    QByteArray key = deriveKey(password, salt);
    if (key.isEmpty()) {
        sodium_memzero(jsonBytes.data(), jsonBytes.size());
        return false;
    }

    // 5. Шифруем данные (ChaCha20-Poly1305)
    QByteArray encryptedData = encryptData(jsonBytes, key);
    
    // Затираем чувствительные данные из памяти
    sodium_memzero(key.data(), key.size());
    sodium_memzero(jsonBytes.data(), jsonBytes.size());

    if (encryptedData.isEmpty()) return false;

    // 6. Записываем в файл: [Salt (16)] + [Nonce (24) + Ciphertext + MAC]
    QFile file(m_profilePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        qCritical() << "[ProfileManager] Не удалось открыть файл для записи:" << m_profilePath;
        return false;
    }

    file.write(salt);
    file.write(encryptedData);
    file.close();

    qDebug() << "[✓] Профиль успешно сохранен и зашифрован.";
    return true;
}

bool ProfileManager::loadProfile(const QString& password, ProfileData& outData)
{
    if (!hasSavedProfile()) {
        return false;
    }

    QFile file(m_profilePath);
    if (!file.open(QIODevice::ReadOnly)) {
        qWarning() << "[ProfileManager] Не удалось открыть файл профиля для чтения.";
        return false;
    }

    QByteArray fileData = file.readAll();
    file.close();

    int saltSize = crypto_pwhash_SALTBYTES; // 16
    int minFileSize = saltSize + crypto_aead_chacha20poly1305_ietf_NPUBBYTES + crypto_aead_chacha20poly1305_ietf_ABYTES; // 16 + 24 + 16 = 56

    if (fileData.size() < minFileSize) {
        qWarning() << "[ProfileManager] Файл профиля поврежден или слишком мал.";
        return false;
    }

    // 1. Извлекаем соль
    QByteArray salt = fileData.left(saltSize);
    QByteArray encryptedData = fileData.mid(saltSize);

    // 2. Деривируем ключ из введенного пароля
    QByteArray key = deriveKey(password, salt);
    if (key.isEmpty()) return false;

    // 3. Пытаемся расшифровать
    QByteArray jsonBytes = decryptData(encryptedData, key);
    
    // Затираем ключ из памяти
    sodium_memzero(key.data(), key.size());

    if (jsonBytes.isEmpty()) {
        qWarning() << "[ProfileManager] Ошибка расшифровки. Неверный пароль или файл поврежден.";
        return false;
    }

    // 4. Десериализуем JSON в структуру
    bool success = deserializeProfile(jsonBytes, outData);
    
    // Затираем открытый текст из памяти
    sodium_memzero(jsonBytes.data(), jsonBytes.size());

    if (success) {
        qDebug() << "[✓] Профиль успешно загружен и расшифрован для" << outData.username;
    }

    return success;
}