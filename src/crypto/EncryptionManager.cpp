#include "EncryptionManager.h"

#include <sodium.h>
#include <QDebug>

// ==================== КОНСТРУКТОР / ДЕСТРУКТОР ====================

EncryptionManager::EncryptionManager(QObject *parent) 
    : QObject(parent), m_isInitialized(false)
{
}

EncryptionManager::~EncryptionManager()
{
}

// ==================== ИНИЦИАЛИЗАЦИЯ ====================

bool EncryptionManager::initialize()
{
    if (m_isInitialized) return true;

    // Убеждаемся, что libsodium инициализирована (вызов потокобезопасен)
    if (sodium_init() < 0) {
        qCritical() << "[EncryptionManager] КРИТИЧЕСКАЯ ОШИБКА: Не удалось инициализировать libsodium!";
        emit encryptionErrorOccurred("init", "Failed to initialize libsodium");
        return false;
    }

    m_isInitialized = true;
    qDebug() << "[✓] EncryptionManager инициализирован (ChaCha20-Poly1305 IETF).";
    return true;
}

// ==================== ШИФРОВАНИЕ ====================

bool EncryptionManager::encryptMessage(const QByteArray& plaintext,
                                       const RPPSessionKeys& sessionKeys,
                                       const QByteArray& aad,
                                       RPPCryptoPacket& outPacket)
{
    if (!m_isInitialized) {
        qWarning() << "[EncryptionManager] Попытка шифрования до инициализации.";
        return false;
    }

    // Строгая проверка размера ключа (должен быть ровно 32 байта / 256 бит)
    if (sessionKeys.encryptionKey.size() != crypto_aead_chacha20poly1305_ietf_KEYBYTES) {
        qCritical() << "[EncryptionManager] Неверный размер ключа шифрования!";
        emit encryptionErrorOccurred("encrypt", "Invalid encryption key size");
        return false;
    }

    if (plaintext.isEmpty()) {
        qWarning() << "[EncryptionManager] Попытка зашифровать пустое сообщение.";
        return false;
    }

    // 1. Генерируем криптографически стойкий случайный Nonce (12 байт)
    outPacket.nonce.resize(crypto_aead_chacha20poly1305_ietf_NPUBBYTES);
    randombytes_buf(outPacket.nonce.data(), outPacket.nonce.size());

    // 2. Выделяем память под Ciphertext.
    // Размер = размер исходного текста + размер MAC-тега (16 байт для Poly1305)
    outPacket.ciphertext.resize(plaintext.size() + crypto_aead_chacha20poly1305_ietf_ABYTES);
    unsigned long long ciphertext_len = 0;

    // 3. Выполняем шифрование (AEAD: шифрование + аутентификация)
    // Используем _ietf变体 для совместимости с Python (12-byte nonce)
    int result = crypto_aead_chacha20poly1305_ietf_encrypt(
        (unsigned char*)outPacket.ciphertext.data(), 
        &ciphertext_len,
        (const unsigned char*)plaintext.constData(), 
        plaintext.size(),
        (const unsigned char*)aad.constData(), 
        aad.size(),
        nullptr, // nsec (не используется)
        (const unsigned char*)outPacket.nonce.constData(),
        (const unsigned char*)sessionKeys.encryptionKey.constData()
    );

    if (result != 0) {
        qCritical() << "[EncryptionManager] Ошибка шифрования ChaCha20-Poly1305!";
        emit encryptionErrorOccurred("encrypt", "Encryption failed internally");
        outPacket.nonce.clear();
        outPacket.ciphertext.clear();
        return false;
    }

    // Обрезаем массив до реального размера (на случай, если libsodium дописал что-то лишнее, хотя не должен)
    outPacket.ciphertext.resize(ciphertext_len);

    qDebug() << "[✓] Сообщение успешно зашифровано. Размер ciphertext:" << ciphertext_len << "байт.";
    return true;
}

// ==================== ДЕШИФРОВАНИЕ ====================

bool EncryptionManager::decryptMessage(const RPPCryptoPacket& packet,
                                       const RPPSessionKeys& sessionKeys,
                                       const QByteArray& aad,
                                       QByteArray& outPlaintext)
{
    if (!m_isInitialized) {
        qWarning() << "[EncryptionManager] Попытка дешифрования до инициализации.";
        return false;
    }

    // Проверка размера ключа
    if (sessionKeys.encryptionKey.size() != crypto_aead_chacha20poly1305_ietf_KEYBYTES) {
        qCritical() << "[EncryptionManager] Неверный размер ключа дешифрования!";
        return false;
    }

    // Проверка размера Nonce (должен быть 12 байт)
    if (packet.nonce.size() != crypto_aead_chacha20poly1305_ietf_NPUBBYTES) {
        qWarning() << "[EncryptionManager] Неверный размер Nonce при дешифровании.";
        return false;
    }

    // Проверка минимального размера Ciphertext (должен содержать хотя бы MAC-тег, 16 байт)
    if (packet.ciphertext.size() < crypto_aead_chacha20poly1305_ietf_ABYTES) {
        qWarning() << "[EncryptionManager] Ciphertext слишком мал (поврежден или подделан).";
        return false;
    }

    // 1. Выделяем память под открытый текст.
    // Размер = размер ciphertext минус размер MAC-тега (16 байт)
    outPlaintext.resize(packet.ciphertext.size() - crypto_aead_chacha20poly1305_ietf_ABYTES);
    unsigned long long plaintext_len = 0;

    // 2. Выполняем дешифрование и проверку MAC (Poly1305)
    int result = crypto_aead_chacha20poly1305_ietf_decrypt(
        (unsigned char*)outPlaintext.data(), 
        &plaintext_len,
        nullptr, // nsec
        (const unsigned char*)packet.ciphertext.constData(), 
        packet.ciphertext.size(),
        (const unsigned char*)aad.constData(), 
        aad.size(),
        (const unsigned char*)packet.nonce.constData(),
        (const unsigned char*)sessionKeys.encryptionKey.constData()
    );

    // 3. Проверка результата
    if (result != 0) {
        // Ошибка дешифрования! Это означает, что:
        // 1. Неверный ключ.
        // 2. Неверный AAD (метаданные подделаны или не совпадают).
        // 3. Данные были повреждены при передаче (сработал Poly1305 MAC).
        qWarning() << "[✗] ОШИБКА АУТЕНТИФИКАЦИИ (MAC) при дешифровании! Сообщение подделано или повреждено.";
        emit encryptionErrorOccurred("decrypt", "Authentication failed (Invalid MAC or Key)");
        outPlaintext.clear();
        return false;
    }

    // Обрезаем до реального размера
    outPlaintext.resize(plaintext_len);

    qDebug() << "[✓] Сообщение успешно дешифровано и проверено. Размер plaintext:" << plaintext_len << "байт.";
    return true;
}