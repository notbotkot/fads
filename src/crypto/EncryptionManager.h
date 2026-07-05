#pragma once

#include <QObject>
#include <QByteArray>
#include <QString>

// Подключаем структуры данных, которые мы создали ранее
#include "RPPProtocol.h"       // Для RPPSessionKeys
#include "MessageProtocol.h"   // Для RPPCryptoPacket

/**
 * @brief Класс EncryptionManager отвечает за симметричное шифрование и дешифрование
 * сообщений с использованием алгоритма AEAD ChaCha20-Poly1305.
 * 
 * Он НЕ управляет ключами (это делает KeyManager) и НЕ формирует сетевые пакеты 
 * (это делает MessageProtocol). Он просто берет байты и ключи, и выполняет 
 * криптографическое преобразование.
 * 
 * Полностью совместим с Python-клиентом (cryptography.hazmat.ChaCha20Poly1305).
 */
class EncryptionManager : public QObject
{
    Q_OBJECT

public:
    explicit EncryptionManager(QObject *parent = nullptr);
    ~EncryptionManager() override;

    // ==================== ИНИЦИАЛИЗАЦИЯ ====================
    
    /**
     * @brief Убеждается, что криптографическая библиотека (libsodium) инициализирована.
     */
    bool initialize();

    // ==================== ШИФРОВАНИЕ ====================
    
    /**
     * @brief Шифрование сообщения (plaintext) с использованием сессионных ключей RPP.
     * 
     * Генерирует случайный Nonce (12 байт), шифрует текст алгоритмом ChaCha20-Poly1305,
     * добавляет Poly1305 MAC (16 байт) и формирует итоговый пакет.
     * 
     * @param plaintext Исходное сообщение в виде байтов (обычно UTF-8).
     * @param sessionKeys Сессионные ключи (используется только encryptionKey).
     * @param aad Additional Authenticated Data (дополнительные аутентифицируемые данные).
     *            В RPP это строка "sender:recipient:timestamp". 
     *            AAD не шифруется, но подписывается MAC'ом.
     * @param outPacket Структура, в которую будут записаны Nonce и Ciphertext.
     * @return true если шифрование прошло успешно.
     */
    bool encryptMessage(const QByteArray& plaintext,
                        const RPPSessionKeys& sessionKeys,
                        const QByteArray& aad,
                        RPPCryptoPacket& outPacket);

    // ==================== ДЕШИФРОВАНИЕ ====================
    
    /**
     * @brief Дешифрование сообщения (ciphertext) с использованием сессионных ключей RPP.
     * 
     * Проверяет Poly1305 MAC. Если AAD или ключи неверны, или данные были повреждены,
     * метод вернет false (ошибка аутентификации).
     * 
     * @param packet Зашифрованный пакет (содержит Nonce и Ciphertext).
     * @param sessionKeys Сессионные ключи (используется только encryptionKey).
     * @param aad Те же самые Additional Authenticated Data, что и при шифровании.
     * @param outPlaintext Структура, в которую будет записан расшифрованный текст.
     * @return true если дешифрование и проверка MAC прошли успешно.
     */
    bool decryptMessage(const RPPCryptoPacket& packet,
                        const RPPSessionKeys& sessionKeys,
                        const QByteArray& aad,
                        QByteArray& outPlaintext);

signals:
    // ==================== СИГНАЛЫ ====================
    
    /// Произошла ошибка при шифровании/дешифровании (например, неверный MAC)
    void encryptionErrorOccurred(const QString& operation, const QString& errorMessage);

private:
    // ==================== ВНУТРЕННЕЕ СОСТОЯНИЕ ====================
    
    bool m_isInitialized; // Флаг инициализации libsodium
};