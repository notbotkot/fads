#pragma once

#include <QString>
#include <QDateTime>
#include <QMetaType>
#include <QByteArray>

/**
 * @brief Модель данных Сообщения для UI (Окно чата).
 * 
 * Предназначена для отрисовки "пузырьков" сообщений.
 * В отличие от MessageInfo (из DatabaseManager), не хранит сырые шифротексты,
 * а содержит готовый к отображению текст и метаданные статуса доставки.
 * 
 * Принцип анонимности сохраняется: только никнеймы, без IP или реальных имен.
 * 
 * Использует Q_GADGET для интеграции с мета-объектной системой Qt.
 */
class Message
{
    Q_GADGET

    // ==================== СВОЙСТВА ДЛЯ QT METAOBJECT SYSTEM ====================
    Q_PROPERTY(QString messageId READ messageId WRITE setMessageId)
    Q_PROPERTY(QString sender READ sender WRITE setSender)
    Q_PROPERTY(QString recipient READ recipient WRITE setRecipient)
    Q_PROPERTY(QString content READ content WRITE setContent)
    Q_PROPERTY(QDateTime timestamp READ timestamp WRITE setTimestamp)
    Q_PROPERTY(bool isOutgoing READ isOutgoing WRITE setIsOutgoing)
    Q_PROPERTY(bool isRead READ isRead WRITE setIsRead)
    Q_PROPERTY(bool isEncrypted READ isEncrypted WRITE setIsEncrypted)
    Q_PROPERTY(int deliveryStatus READ deliveryStatus WRITE setDeliveryStatus)
    Q_PROPERTY(int protocolVersion READ protocolVersion WRITE setProtocolVersion)
    Q_PROPERTY(int encryptionLevel READ encryptionLevel WRITE setEncryptionLevel)

public:
    // ==================== СТАТУСЫ ДОСТАВКИ (ДЛЯ UI) ====================
    /**
     * @brief Статусы доставки сообщения (аналог галочек в Telegram/WhatsApp).
     */
    enum DeliveryStatus {
        StatusPending   = 0, ///< ⏳ Отправляется (часики)
        StatusSent      = 1, ///< ✓ Отправлено на сервер (одна галочка)
        StatusDelivered = 2, ///< ✓✓ Доставлено получателю (две серые галочки)
        StatusRead      = 3, ///< ✓✓ Прочитано (две синие/цветные галочки)
        StatusError     = 4  ///< ⚠ Ошибка отправки (красный восклицательный знак)
    };
    // Q_ENUM(DeliveryStatus) // Для Q_GADGET Q_ENUM не поддерживается напрямую, используем int

    // ==================== КОНСТРУКТОРЫ ====================
    
    /// Конструктор по умолчанию
    Message();
    
    /// Конструктор для быстрого создания исходящего сообщения
    Message(const QString& sender, const QString& recipient, const QString& content);
    
    /// Полный конструктор
    Message(const QString& messageId, const QString& sender, const QString& recipient, 
            const QString& content, const QDateTime& timestamp, bool isOutgoing);

    /// Конструктор копирования и оператор присваивания
    Message(const Message&) = default;
    Message& operator=(const Message&) = default;
    
    ~Message() = default;

    // ==================== ГЕТТЕРЫ И СЕТТЕРЫ ====================
    
    QString messageId() const;
    void setMessageId(const QString& id);

    QString sender() const;
    void setSender(const QString& sender);

    QString recipient() const;
    void setRecipient(const QString& recipient);

    /// Текстовое содержимое сообщения (расшифрованное)
    QString content() const;
    void setContent(const QString& content);

    QDateTime timestamp() const;
    void setTimestamp(const QDateTime& timestamp);

    bool isOutgoing() const;
    void setIsOutgoing(bool outgoing);

    bool isRead() const;
    void setIsRead(bool read);

    bool isEncrypted() const;
    void setIsEncrypted(bool encrypted);

    /// Статус доставки (используется int для совместимости с Q_PROPERTY)
    int deliveryStatus() const;
    void setDeliveryStatus(int status);
    
    /// Удобный сеттер через Enum
    void setDeliveryStatusEnum(DeliveryStatus status);

    int protocolVersion() const;
    void setProtocolVersion(int version);

    int encryptionLevel() const;
    void setEncryptionLevel(int level);

    // ==================== ВСПОМОГАТЕЛЬНЫЕ МЕТОДЫ ДЛЯ UI ====================
    
    /**
     * @brief Возвращает время для отображения рядом с "пузырьком" сообщения.
     * - Если сообщение было сегодня: "14:30"
     * - Если вчера: "Вчера, 14:30"
     * - Если давно: "12.05, 14:30"
     */
    QString formattedTime() const;

    /**
     * @brief Возвращает текстовый индикатор статуса доставки (для UI).
     * - Pending: "⏳"
     * - Sent: "✓"
     * - Delivered: "✓✓"
     * - Read: "✓✓" (В UI можно красить в синий цвет через QSS, если статус == Read)
     * - Error: "⚠"
     */
    QString statusIndicator() const;
    
    /**
     * @brief Проверка, является ли сообщение "системным" (уведомление о смене ключей и т.д.).
     */
    bool isSystemMessage() const;

    /**
     * @brief Проверка, нужно ли показывать аватарку и имя отправителя.
     * (Скрывается, если предыдущее сообщение было от того же автора в течение 5 минут).
     * Логика для этого обычно лежит в UI-виджете, но модель может хранить флаг.
     */
    bool showHeader() const;
    void setShowHeader(bool show);

    // ==================== ОПЕРАТОРЫ СРАВНЕНИЯ (ДЛЯ СОРТИРОВКИ ИСТОРИИ) ====================
    
    /**
     * @brief Сравнение по времени (для сортировки истории чата от старого к новому).
     */
    bool operator<(const Message& other) const;
    
    bool operator==(const Message& other) const;
    bool operator!=(const Message& other) const;

private:
    // ==================== ПОЛЯ ====================
    
    QString m_messageId;         ///< Уникальный ID сообщения (от сервера или локальный UUID)
    QString m_sender;            ///< Никнейм отправителя
    QString m_recipient;         ///< Никнейм получателя
    QString m_content;           ///< Текст сообщения (plaintext)
    QDateTime m_timestamp;       ///< Время отправки/получения (UTC)
    
    bool m_isOutgoing;           ///< true если мы отправили, false если получили
    bool m_isRead;               ///< Прочитано ли сообщение
    bool m_isEncrypted;          ///< Было ли оно зашифровано (для иконки замка в UI)
    int m_deliveryStatus;        ///< Статус доставки (DeliveryStatus)
    
    int m_protocolVersion;       ///< Версия RPP протокола (обычно 4)
    int m_encryptionLevel;       ///< Уровень шифрования (1-4)
    
    bool m_showHeader;           ///< Флаг для UI: показывать ли аватарку/имя над пузырком
};

// Регистрируем Message в системе мета-объектов Qt
Q_DECLARE_METATYPE(Message)