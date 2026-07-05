#pragma once

#include <QString>
#include <QDateTime>
#include <QMetaType>

/**
 * @brief Модель данных Активной RPP-сессии для UI.
 * 
 * Предназначена для отображения информации о состоянии End-to-End шифрования 
 * с конкретным собеседником (например, в настройках безопасности).
 * 
 * ВНИМАНИЕ: Эта модель НЕ хранит сами симметричные ключи шифрования (encryption_key и т.д.).
 * Ключи хранятся в SessionDAO/RPPSessionKeys. Эта модель содержит только метаданные,
 * чтобы UI мог показать статус сессии без риска утечки сырых ключей через Qt MetaObject.
 * 
 * Принцип анонимности сохраняется: только никнейм и криптографический отпечаток.
 */
class Session
{
    Q_GADGET

    // ==================== СВОЙСТВА ДЛЯ QT METAOBJECT SYSTEM ====================
    Q_PROPERTY(QString sessionIdentifier READ sessionIdentifier WRITE setSessionIdentifier)
    Q_PROPERTY(QString otherUser READ otherUser WRITE setOtherUser)
    Q_PROPERTY(QString peerFingerprint READ peerFingerprint WRITE setPeerFingerprint)
    Q_PROPERTY(QDateTime createdAt READ createdAt WRITE setCreatedAt)
    Q_PROPERTY(QDateTime lastUsed READ lastUsed WRITE setLastUsed)
    Q_PROPERTY(QDateTime expiresAt READ expiresAt WRITE setExpiresAt)
    Q_PROPERTY(int messageCounter READ messageCounter WRITE setMessageCounter)
    Q_PROPERTY(bool isActive READ isActive WRITE setIsActive)
    Q_PROPERTY(int encryptionLevel READ encryptionLevel WRITE setEncryptionLevel)

public:
    // ==================== КОНСТРУКТОРЫ ====================
    
    /// Конструктор по умолчанию
    Session();
    
    /// Конструктор с основными метаданными
    Session(const QString& otherUser, const QString& peerFingerprint);
    
    /// Конструктор копирования и оператор присваивания
    Session(const Session&) = default;
    Session& operator=(const Session&) = default;
    
    ~Session() = default;

    // ==================== ГЕТТЕРЫ И СЕТТЕРЫ ====================
    
    /// Локальный UUID сессии (для идентификации в БД/UI)
    QString sessionIdentifier() const;
    void setSessionIdentifier(const QString& id);

    /// Никнейм собеседника
    QString otherUser() const;
    void setOtherUser(const QString& user);

    /// SHA256-отпечаток публичного ключа собеседника (hex string)
    QString peerFingerprint() const;
    void setPeerFingerprint(const QString& fingerprint);

    /// Время создания сессии (после обмена ключами X25519)
    QDateTime createdAt() const;
    void setCreatedAt(const QDateTime& dt);

    /// Время последнего обмена сообщениями в этой сессии
    QDateTime lastUsed() const;
    void setLastUsed(const QDateTime& dt);

    /// Время истечения срока жизни сессии (TTL)
    QDateTime expiresAt() const;
    void setExpiresAt(const QDateTime& dt);

    /// Количество сообщений, обработанных в рамках этой сессии
    int messageCounter() const;
    void setMessageCounter(int count);
    void incrementMessageCounter();

    /// Активна ли сессия (не отозвана и не истекла)
    bool isActive() const;
    void setIsActive(bool active);

    /// Уровень шифрования RPP, используемый в этой сессии (1-4)
    int encryptionLevel() const;
    void setEncryptionLevel(int level);

    // ==================== ВСПОМОГАТЕЛЬНЫЕ МЕТОДЫ ДЛЯ UI ====================
    
    /**
     * @brief Проверка, истек ли срок жизни сессии (TTL).
     */
    bool isExpired() const;
    
    /**
     * @brief Вычисление оставшегося времени жизни сессии.
     * @return Строка вида "2ч 15м", "45м", "Истекла".
     */
    QString timeRemainingString() const;

    /**
     * @brief Форматирование отпечатка ключа для удобного чтения и сравнения.
     * Разбивает длинный hex-ключ на группы по 4 символа.
     * Пример: "A1B2 C3D4 E5F6 7890 ..."
     */
    QString formattedFingerprint() const;

    /**
     * @brief Возвращает человекочитаемое название уровня шифрования.
     */
    QString encryptionLevelName() const;

    /**
     * @brief Проверка, является ли сессия "свежей" (создана менее 5 минут назад).
     */
    bool isFresh() const;

    // ==================== ОПЕРАТОРЫ СРАВНЕНИЯ ====================
    
    /// Сравнение по локальному идентификатору сессии
    bool operator==(const Session& other) const;
    bool operator!=(const Session& other) const;

private:
    // ==================== ПОЛЯ (ТОЛЬКО МЕТАДАННЫЕ, БЕЗ КЛЮЧЕЙ) ====================
    
    QString m_sessionIdentifier;  ///< Локальный UUID сессии
    QString m_otherUser;          ///< Никнейм собеседника
    QString m_peerFingerprint;    ///< Отпечаток ключа собеседника
    
    QDateTime m_createdAt;        ///< Время создания
    QDateTime m_lastUsed;         ///< Время последней активности
    QDateTime m_expiresAt;        ///< Время истечения (TTL)
    
    int m_messageCounter;         ///< Счетчик сообщений
    bool m_isActive;              ///< Статус активности
    int m_encryptionLevel;        ///< Уровень шифрования (RPPEncryptionLevel)
};

// Регистрируем Session в системе мета-объектов Qt
Q_DECLARE_METATYPE(Session)