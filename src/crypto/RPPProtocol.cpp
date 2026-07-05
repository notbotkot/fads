#include "RPPProtocol.h"

#include <sodium.h>
#include <QCryptographicHash>
#include <QDebug>

// ==================== ВСПОМОГАТЕЛЬНЫЕ ФУНКЦИИ (HKDF-SHA256) ====================
// Ручная реализация HKDF (RFC 5869) для 100% совместимости с Python cryptography.HKDF.
// Мы используем HMAC-SHA256 из libsodium, чтобы обойти ограничение libsodium's crypto_kdf 
// на длину параметра info (ctx), который в Python равен b'rpp_key_derivation' (18 байт).

namespace {
    // HKDF-Extract: PRK = HMAC-SHA256(salt, IKM)
    QByteArray hkdf_extract(const QByteArray& salt, const QByteArray& ikm) {
        QByteArray prk(crypto_auth_hmacsha256_BYTES, 0);
        QByteArray actualSalt = salt;
        
        // Если соль не предоставлена, по стандарту RFC 5869 используется строка из нулей
        if (actualSalt.isEmpty()) {
            actualSalt.fill(0, crypto_hash_sha256_BYTES);
        }

        crypto_auth_hmacsha256(
            (unsigned char*)prk.data(),
            (const unsigned char*)ikm.data(), ikm.size(),
            (const unsigned char*)actualSalt.data()
        );
        return prk;
    }

    // HKDF-Expand: OKM = T(1) | T(2) | ...
    QByteArray hkdf_expand(const QByteArray& prk, const QByteArray& info, size_t length) {
        size_t hash_len = crypto_auth_hmacsha256_BYTES; // 32 байта
        size_t n = (length + hash_len - 1) / hash_len;
        
        if (n > 255) return QByteArray(); // Ошибка: длина слишком велика

        QByteArray okm;
        QByteArray t_prev; // T(0) - пустая строка

        for (size_t i = 1; i <= n; ++i) {
            // T(i) = HMAC-SHA256(PRK, T(i-1) | info | i)
            QByteArray t_input = t_prev + info + QByteArray(1, static_cast<char>(i));
            QByteArray t_curr(crypto_auth_hmacsha256_BYTES, 0);
            
            crypto_auth_hmacsha256(
                (unsigned char*)t_curr.data(),
                (const unsigned char*)t_input.data(), t_input.size(),
                (const unsigned char*)prk.data()
            );
            
            okm.append(t_curr);
            t_prev = t_curr;
        }
        
        return okm.left(length); // Обрезаем до нужной длины
    }
}

// ==================== КОНСТРУКТОР / ДЕСТРУКТОР ====================

RPPProtocol::RPPProtocol(QObject *parent) 
    : QObject(parent), m_isInitialized(false)
{
}

RPPProtocol::~RPPProtocol()
{
    // Безопасное затирание приватного ключа в памяти при уничтожении
    if (m_localKeyPair.privateKey.size() > 0) {
        sodium_memzero(m_localKeyPair.privateKey.data(), m_localKeyPair.privateKey.size());
    }
}

// ==================== ИНИЦИАЛИЗАЦИЯ ====================

bool RPPProtocol::initialize()
{
    if (m_isInitialized) return true;

    // Инициализация libsodium. Эта функция потокобезопасна и может вызываться многократно.
    if (sodium_init() < 0) {
        qCritical() << "[RPPProtocol] КРИТИЧЕСКАЯ ОШИБКА: Не удалось инициализировать libsodium!";
        emit cryptoErrorOccurred("init", "Failed to initialize libsodium");
        return false;
    }

    m_isInitialized = true;
    qDebug() << "[✓] Криптографическая библиотека (libsodium) успешно инициализирована.";
    return true;
}

// ==================== УПРАВЛЕНИЕ ЛОКАЛЬНЫМИ КЛЮЧАМИ ====================

RPPKeyPair RPPProtocol::generateLocalKeyPair()
{
    if (!m_isInitialized) {
        qWarning() << "[RPPProtocol] Попытка генерации ключей до инициализации.";
        return {};
    }

    RPPKeyPair newKeys;
    newKeys.publicKey.resize(crypto_scalarmult_BYTES);   // 32 байта
    newKeys.privateKey.resize(crypto_scalarmult_SCALARBYTES); // 32 байта

    // Генерируем криптографически стойкий случайный приватный ключ
    randombytes_buf(newKeys.privateKey.data(), newKeys.privateKey.size());

    // Вычисляем публичный ключ: Public = Private * Basepoint
    if (crypto_scalarmult_base((unsigned char*)newKeys.publicKey.data(), 
                               (const unsigned char*)newKeys.privateKey.data()) != 0) {
        qCritical() << "[RPPProtocol] Ошибка вычисления публичного ключа.";
        sodium_memzero(newKeys.privateKey.data(), newKeys.privateKey.size());
        return {};
    }

    // Вычисляем отпечаток (SHA256 от публичного ключа)
    newKeys.fingerprint = calculateFingerprint(newKeys.publicKey);

    // Сохраняем во внутреннее состояние и затираем старые ключи
    if (m_localKeyPair.privateKey.size() > 0) {
        sodium_memzero(m_localKeyPair.privateKey.data(), m_localKeyPair.privateKey.size());
    }
    m_localKeyPair = newKeys;

    qDebug() << "[✓] Локальная пара ключей X25519 сгенерирована. Fingerprint:" << newKeys.fingerprint;
    emit localKeysGenerated(newKeys.fingerprint);

    return newKeys;
}

void RPPProtocol::setLocalKeyPair(const RPPKeyPair& keyPair)
{
    if (!keyPair.isValid()) {
        qWarning() << "[RPPProtocol] Попытка установить невалидную пару ключей.";
        return;
    }

    // Затираем старые ключи
    if (m_localKeyPair.privateKey.size() > 0) {
        sodium_memzero(m_localKeyPair.privateKey.data(), m_localKeyPair.privateKey.size());
    }

    m_localKeyPair = keyPair;
    qDebug() << "[i] Локальные ключи загружены извне. Fingerprint:" << m_localKeyPair.fingerprint;
}

QByteArray RPPProtocol::localPublicKey() const
{
    return m_localKeyPair.publicKey;
}

QString RPPProtocol::localFingerprint() const
{
    return m_localKeyPair.fingerprint;
}

bool RPPProtocol::hasLocalKeys() const
{
    return m_localKeyPair.isValid();
}

// ==================== КРИПТОГРАФИЧЕСКИЕ ОПЕРАЦИИ ====================

QString RPPProtocol::calculateFingerprint(const QByteArray& publicKey)
{
    // Полная совместимость с Python: hashlib.sha256(public_bytes).hexdigest()
    // QCryptographicHash::Sha256 возвращает бинарный хэш, toHex() переводит в lowercase hex string.
    QByteArray hash = QCryptographicHash::hash(publicKey, QCryptographicHash::Sha256);
    return QString::fromLatin1(hash.toHex());
}

bool RPPProtocol::performKeyExchange(const QByteArray& otherPublicKey, RPPSessionKeys& outSessionKeys)
{
    if (!m_isInitialized || !m_localKeyPair.isValid()) {
        qWarning() << "[RPPProtocol] Невозможно выполнить обмен ключами: нет инициализации или локальных ключей.";
        return false;
    }

    if (otherPublicKey.size() != crypto_scalarmult_BYTES) {
        qWarning() << "[RPPProtocol] Неверный размер публичного ключа собеседника.";
        return false;
    }

    QByteArray sharedSecret(crypto_scalarmult_BYTES, 0);

    // Выполняем ECDH (X25519): SharedSecret = MyPrivate * OtherPublic
    int result = crypto_scalarmult(
        (unsigned char*)sharedSecret.data(),
        (const unsigned char*)m_localKeyPair.privateKey.data(),
        (const unsigned char*)otherPublicKey.data()
    );

    if (result != 0) {
        qCritical() << "[RPPProtocol] Ошибка обмена ключами (возможно, ключи принадлежат малой подгруппе).";
        emit cryptoErrorOccurred("key_exchange", "ECDH failed (invalid public key)");
        return false;
    }

    // Дополнительная проверка на случай, если libsodium вернул вектор из нулей
    bool allZero = true;
    for (char c : sharedSecret) {
        if (c != 0) { allZero = false; break; }
    }
    if (allZero) {
        qCritical() << "[RPPProtocol] Обнаружен нулевой общий секрет. Атака или ошибка ключей.";
        return false;
    }

    qDebug() << "[✓] Общий секрет (Shared Secret) успешно вычислен. Запуск деривации...";

    // Деривируем сессионные ключи из общего секрета
    bool derived = deriveSessionKeys(sharedSecret, QByteArray(), outSessionKeys);
    
    // Затираем общий секрет в памяти, он больше не нужен
    sodium_memzero(sharedSecret.data(), sharedSecret.size());

    return derived;
}

bool RPPProtocol::deriveSessionKeys(const QByteArray& sharedSecret, 
                                    const QByteArray& salt, 
                                    RPPSessionKeys& outSessionKeys)
{
    // 1. Определяем соль. Если она не передана, генерируем случайную (как в Python: os.urandom(32))
    QByteArray actualSalt = salt;
    if (actualSalt.isEmpty()) {
        actualSalt.resize(32);
        randombytes_buf(actualSalt.data(), 32);
    }
    outSessionKeys.salt = actualSalt;

    // 2. Параметры для HKDF (строго как в Python-клиенте)
    QByteArray info = QByteArray("rpp_key_derivation"); // 18 байт
    size_t requiredLength = 96; // 32 * 3 = 96 байт

    // 3. Выполняем HKDF-Extract и HKDF-Expand (наша ручная реализация)
    QByteArray prk = hkdf_extract(actualSalt, sharedSecret);
    QByteArray keyMaterial = hkdf_expand(prk, info, requiredLength);

    // Затираем промежуточный ключ (PRK)
    sodium_memzero(prk.data(), prk.size());

    if (keyMaterial.size() < static_cast<int>(requiredLength)) {
        qCritical() << "[RPPProtocol] Ошибка деривации ключей: недостаточно байт.";
        return false;
    }

    // 4. Разделяем материал на 3 ключа (как в Python)
    outSessionKeys.encryptionKey = keyMaterial.mid(0, 32);   // Для ChaCha20-Poly1305
    outSessionKeys.authKey       = keyMaterial.mid(32, 32);  // Для аутентификации
    outSessionKeys.macKey        = keyMaterial.mid(64, 32);  // Для HMAC

    // Затираем исходный материал ключей
    sodium_memzero(keyMaterial.data(), keyMaterial.size());

    qDebug() << "[✓] Сессионные ключи (Encryption, Auth, MAC) успешно деривированы.";
    return true;
}