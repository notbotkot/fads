#pragma once

#include <QObject>
#include <QString>
#include <QByteArray>

// Подключаем заголовок с структурами ключей
#include "RPPProtocol.h"

// Forward declaration для менеджера БД (избегаем циклических include)
class DatabaseManager;

/**
 * @brief Класс KeyManager отвечает за безопасное хранение, загрузку и управление
 * криптографическими ключами (локальными ключами пользователя и сессионными ключами RPP).
 * 
 * Гарантирует, что приватные ключи и сессионные секреты НИКОГДА не хранятся на диске
 * в открытом виде. Они шифруются с использованием мастер-ключа, деривированного 
 * из пароля пользователя (PBKDF2 / Argon2 через libsodium).
 * 
 * Физическое чтение/запись в SQLite делегируется DatabaseManager.
 */
class KeyManager : public QObject
{
    Q_OBJECT

public:
    explicit KeyManager(DatabaseManager* dbManager, QObject *parent = nullptr);
    ~KeyManager() override;

    // ==================== УПРАВЛЕНИЕ ЛОКАЛЬНЫМИ КЛЮЧАМИ ====================
    
    /**
     * @brief Генерация новой пары локальных ключей X25519 и сохранение их в БД.
     * Приватный ключ шифруется с использованием пароля пользователя.
     * @param userPassword Пароль пользователя для шифрования приватного ключа.
     * @return true если операция прошла успешно.
     */
    bool generateAndSaveLocalKeys(const QString& userPassword);
    
    /**
     * @brief Загрузка локальных ключей из БД и их расшифровка в память.
     * @param userPassword Пароль пользователя для расшифровки.
     * @return true если ключи успешно загружены и расшифрованы.
     */
    bool loadLocalKeys(const QString& userPassword);
    
    /**
     * @brief Получение текущей пары локальных ключей (из оперативной памяти).
     */
    const RPPKeyPair& localKeyPair() const;
    
    /**
     * @brief Проверка, загружены ли локальные ключи в память.
     */
    bool hasLocalKeys() const;
    
    /**
     * @brief Удаление локальных ключей из БД и затирание из памяти.
     */
    void clearLocalKeys();

    // ==================== УПРАВЛЕНИЕ СЕССИОННЫМИ КЛЮЧАМИ RPP ====================
    
    /**
     * @brief Сохранение сессионных ключей RPP для общения с конкретным пользователем.
     * Ключи шифруются мастер-ключом перед сохранением в БД.
     * @param otherUser Никнейм собеседника.
     * @param keys Структура сессионных ключей (Encryption, Auth, MAC).
     * @return true если успешно сохранено.
     */
    bool saveRppSession(const QString& otherUser, const RPPSessionKeys& keys);
    
    /**
     * @brief Загрузка активной сессии RPP для общения с конкретным пользователем.
     * @param otherUser Никнейм собеседника.
     * @param outKeys Структура, в которую будут записаны расшифрованные ключи.
     * @return true если сессия найдена и успешно расшифрована.
     */
    bool loadRppSession(const QString& otherUser, RPPSessionKeys& outKeys);
    
    /**
     * @brief Удаление сессии RPP с конкретным пользователем.
     */
    void clearRppSession(const QString& otherUser);
    
    /**
     * @brief Очистка всех сессионных ключей (например, при выходе из аккаунта).
     */
    void clearAllRppSessions();

signals:
    // ==================== СИГНАЛЫ ====================
    
    /// Локальные ключи были успешно сгенерированы и сохранены
    void localKeysGenerated(const QString& fingerprint);
    
    /// Все ключи были очищены (при выходе или смене аккаунта)
    void keysCleared();
    
    /// Произошла ошибка при работе с хранилищем ключей
    void keyErrorOccurred(const QString& operation, const QString& errorMessage);

private:
    // ==================== ВНУТРЕННИЕ МЕТОДЫ (КРИПТОГРАФИЯ ХРАНИЛИЩА) ====================
    
    /**
     * @brief Деривация мастер-ключа из пароля пользователя (использует Argon2/PBKDF2).
     * Мастер-ключ используется для шифрования приватных ключей перед записью в БД.
     */
    QByteArray deriveMasterKey(const QString& userPassword, const QByteArray& salt) const;
    
    /**
     * @brief Шифрование сырых байт ключа с использованием мастер-ключа (AES/ChaCha20).
     */
    QByteArray encryptKeyData(const QByteArray& rawData, const QByteArray& masterKey) const;
    
    /**
     * @brief Расшифровка сырых байт ключа.
     */
    QByteArray decryptKeyData(const QByteArray& encryptedData, const QByteArray& masterKey) const;
    
    /**
     * @brief Безопасное затирание чувствительных данных в памяти.
     */
    void secureZeroMemory(QByteArray& data) const;

    // ==================== ЧЛЕНЫ КЛАССА ====================
    
    DatabaseManager* m_db;            // Менеджер БД для физического хранения (не владеет объектом)
    RPPKeyPair m_localKeyPair;        // Текущие локальные ключи (хранятся в памяти)
    bool m_keysLoaded = false;        // Флаг загрузки ключей в память
    
    QByteArray m_masterKey;           // Мастер-ключ в памяти (для шифрования сессионных ключей)
};