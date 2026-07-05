#pragma once

#include <QObject>
#include <QString>
#include <QByteArray>
#include <QList>
#include <QDateTime>
#include <QMutex>
#include <QVariant>

// ==================== СТРУКТУРЫ ДАННЫХ ====================

/**
 * @brief Структура, представляющая контакт пользователя.
 */
struct ContactInfo {
    QString username;
    QString displayName;
    QByteArray publicKey;     // Сырые байты публичного ключа (или Base64)
    QString fingerprint;      // SHA256 хэш публичного ключа
    bool isOnline = false;
    QDateTime lastSeen;
    bool isVerified = false;
    int trustLevel = 0;
};

/**
 * @brief Структура, представляющая сообщение (локальная копия).
 */
struct MessageInfo {
    QString messageId;
    QString chatWith;         // С кем ведется переписка
    QString sender;
    QString recipient;
    QByteArray encryptedPacket; // Зашифрованный пакет (сырые байты)
    QString plaintext;        // Расшифрованный текст (может быть пустым, если еще не расшифрован)
    bool isEncrypted = true;
    QDateTime timestamp;
    bool isRead = false;
    bool isOutgoing = false;
    int protocolVersion = 4;
    int encryptionLevel = 4;
};

/**
 * @brief Класс DatabaseManager отвечает за все взаимодействие с локальной SQLite базой данных.
 * 
 * Особенности реализации:
 * 1. Потокобезопасность: Все методы защищены внутренним QMutex.
 * 2. Безопасность: Приватные ключи и сессии RPP хранятся ТОЛЬКО в виде зашифрованных BLOB.
 * 3. Совместимость: Структура таблиц максимально приближена к Python-клиенту, 
 *    но с учетом улучшений безопасности C++ версии.
 */
class DatabaseManager : public QObject
{
    Q_OBJECT

public:
    explicit DatabaseManager(QObject *parent = nullptr);
    ~DatabaseManager() override;

    // ==================== ЖИЗНЕННЫЙ ЦИКЛ ====================
    
    /// Инициализация БД, создание таблиц и индексов
    bool initialize();
    
    /// Корректное закрытие соединения с БД
    void close();
    
    /// Проверка, открыто ли соединение
    bool isOpen() const;

    // ==================== НАСТРОЙКИ (SETTINGS) ====================
    
    /// Получение настройки по ключу (возвращает пустую строку, если не найдено)
    QString getSetting(const QString& key) const;
    
    /// Сохранение/обновление настройки
    void setSetting(const QString& key, const QString& value);

    // ==================== КОНТАКТЫ (CONTACTS) ====================
    
    /// Сохранение или обновление контакта
    bool saveContact(const ContactInfo& contact);
    
    /// Получение информации о конкретном контакте
    bool getContact(const QString& username, ContactInfo& outContact) const;
    
    /// Получение списка всех контактов (отсортировано по дате последнего обновления)
    QList<ContactInfo> getContacts() const;
    
    /// Удаление контакта
    bool deleteContact(const QString& username);

    // ==================== СООБЩЕНИЯ (MESSAGES) ====================
    
    /// Сохранение сообщения в локальную историю
    bool saveMessage(const MessageInfo& message);
    
    /// Получение истории переписки с пользователем
    QList<MessageInfo> getChatHistory(const QString& chatWith, int limit = 50) const;
    
    /// Пометить сообщение как прочитанное
    bool markMessageRead(const QString& messageId);
    
    /// Получение количества непрочитанных сообщений для контакта
    int getUnreadCount(const QString& chatWith) const;

    // ==================== КЛЮЧИ ПОЛЬЗОВАТЕЛЯ (USER KEYS) ====================
    // Методы, которые вызывает KeyManager для хранения зашифрованных ключей.

    /// Сохранение зашифрованного приватного ключа и публичного ключа
    bool saveUserKey(const QString& keyType, 
                     const QByteArray& encryptedPrivateKey, 
                     const QByteArray& publicKey, 
                     const QString& fingerprint);
    
    /// Получение активной пары ключей (в зашифрованном виде)
    bool getUserKey(const QString& keyType, 
                    QByteArray& outEncryptedPrivateKey, 
                    QByteArray& outPublicKey, 
                    QString& outFingerprint) const;
    
    /// Очистка всех локальных ключей пользователя (при выходе)
    void clearUserKeys();

    // ==================== СЕССИИ RPP (RPP SESSIONS) ====================
    // Методы для хранения зашифрованных сессионных ключей (BLOB).

    /// Сохранение зашифрованного BLOB-а сессионных ключей для собеседника
    bool saveRppSessionBlob(const QString& otherUser, const QByteArray& encryptedBlob);
    
    /// Получение зашифрованного BLOB-а сессионных ключей
    bool getRppSessionBlob(const QString& otherUser, QByteArray& outEncryptedBlob) const;
    
    /// Удаление сессии с конкретным пользователем
    bool deleteRppSession(const QString& otherUser);
    
    /// Очистка всех сессий RPP (при выходе)
    void clearAllRppSessions();

signals:
    // ==================== СИГНАЛЫ ====================
    
    /// Произошла ошибка при работе с БД
    void databaseErrorOccurred(const QString& operation, const QString& errorMessage);
    
    /// В БД появилось новое сообщение (уведомление для UI)
    void newMessageStored(const MessageInfo& message);

private:
    // ==================== ВНУТРЕННИЕ МЕТОДЫ ====================
    
    /// Создание структуры таблиц и индексов
    bool createTables();
    
    /// Вспомогательный метод для выполнения простых запросов без результатов
    bool executeQuery(const QString& queryStr) const;

    // ==================== ЧЛЕНЫ КЛАССА ====================
    
    QString m_dbPath;             // Путь к файлу БД
    QString m_connectionName;     // Уникальное имя соединения Qt (для потокобезопасности)
    
    mutable QMutex m_mutex;       // Мьютекс для защиты от многопоточного доступа к SQLite
    bool m_isOpen = false;        // Флаг состояния соединения
};