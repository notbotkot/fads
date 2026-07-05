#include <QUuid>
#include "Message.h"

#include <QDateTime>
#include <QDate>
#include <QLocale>
#include <QDebug>

// ==================== КОНСТРУКТОРЫ ====================

Message::Message()
    : m_isOutgoing(false),
      m_isRead(false),
      m_isEncrypted(true),
      m_deliveryStatus(StatusPending),
      m_protocolVersion(4),
      m_encryptionLevel(4),
      m_showHeader(true)
{
}

Message::Message(const QString& sender, const QString& recipient, const QString& content)
    : m_messageId(QUuid::createUuid().toString()), // Генерируем локальный ID, если нет серверного
      m_sender(sender),
      m_recipient(recipient),
      m_content(content),
      m_timestamp(QDateTime::currentDateTimeUtc()),
      m_isOutgoing(true),
      m_isRead(false),
      m_isEncrypted(true),
      m_deliveryStatus(StatusPending),
      m_protocolVersion(4),
      m_encryptionLevel(4),
      m_showHeader(true)
{
}

Message::Message(const QString& messageId, const QString& sender, const QString& recipient, 
                 const QString& content, const QDateTime& timestamp, bool isOutgoing)
    : m_messageId(messageId),
      m_sender(sender),
      m_recipient(recipient),
      m_content(content),
      m_timestamp(timestamp),
      m_isOutgoing(isOutgoing),
      m_isRead(false),
      m_isEncrypted(true),
      m_deliveryStatus(StatusPending),
      m_protocolVersion(4),
      m_encryptionLevel(4),
      m_showHeader(true)
{
}

// ==================== ГЕТТЕРЫ И СЕТТЕРЫ ====================

QString Message::messageId() const { return m_messageId; }
void Message::setMessageId(const QString& id) { m_messageId = id; }

QString Message::sender() const { return m_sender; }
void Message::setSender(const QString& sender) { m_sender = sender; }

QString Message::recipient() const { return m_recipient; }
void Message::setRecipient(const QString& recipient) { m_recipient = recipient; }

QString Message::content() const { return m_content; }
void Message::setContent(const QString& content) { m_content = content; }

QDateTime Message::timestamp() const { return m_timestamp; }
void Message::setTimestamp(const QDateTime& timestamp) { m_timestamp = timestamp; }

bool Message::isOutgoing() const { return m_isOutgoing; }
void Message::setIsOutgoing(bool outgoing) { m_isOutgoing = outgoing; }

bool Message::isRead() const { return m_isRead; }
void Message::setIsRead(bool read) { 
    m_isRead = read; 
    if (read && m_isOutgoing) {
        m_deliveryStatus = StatusRead; // Если наше сообщение прочитали, обновляем статус
    }
}

bool Message::isEncrypted() const { return m_isEncrypted; }
void Message::setIsEncrypted(bool encrypted) { m_isEncrypted = encrypted; }

int Message::deliveryStatus() const { return m_deliveryStatus; }
void Message::setDeliveryStatus(int status) { m_deliveryStatus = status; }

void Message::setDeliveryStatusEnum(DeliveryStatus status) {
    m_deliveryStatus = static_cast<int>(status);
}

int Message::protocolVersion() const { return m_protocolVersion; }
void Message::setProtocolVersion(int version) { m_protocolVersion = version; }

int Message::encryptionLevel() const { return m_encryptionLevel; }
void Message::setEncryptionLevel(int level) { m_encryptionLevel = level; }

// ==================== ВСПОМОГАТЕЛЬНЫЕ МЕТОДЫ ДЛЯ UI ====================

QString Message::formattedTime() const
{
    if (!m_timestamp.isValid()) {
        return "";
    }

    QDateTime now = QDateTime::currentDateTime();
    QDate msgDate = m_timestamp.date();
    QDate today = now.date();
    
    int daysDiff = msgDate.daysTo(today);
    QString timeStr = m_timestamp.toString("HH:mm");

    // 1. Если сообщение было сегодня -> показываем только время "14:30"
    if (daysDiff == 0) {
        return timeStr;
    }
    
    // 2. Если сообщение было вчера -> "Вчера, 14:30"
    if (daysDiff == 1) {
        return "Вчера, " + timeStr;
    }
    
    // 3. Если сообщение было в течение последних 7 дней -> "Пн, 14:30"
    if (daysDiff > 1 && daysDiff < 7) {
        QString dayName = QLocale::system().dayName(msgDate.dayOfWeek(), QLocale::ShortFormat);
        return dayName + ", " + timeStr;
    }
    
    // 4. Если сообщение было давно -> "12.05, 14:30"
    return m_timestamp.toString("dd.MM") + ", " + timeStr;
}

QString Message::statusIndicator() const
{
    // Возвращаем Unicode-символы для статусов доставки.
    // UI-слой (QSS или HTML) может раскрашивать их (например, синим для Read).
    switch (static_cast<DeliveryStatus>(m_deliveryStatus)) {
        case StatusPending:   return "⏳"; // Часики (отправляется)
        case StatusSent:      return "✓";  // Одна галочка (принято сервером)
        case StatusDelivered: return "✓✓"; // Две галочки (доставлено на устройство)
        case StatusRead:      return "✓✓"; // Две галочки (в UI красим в синий/зеленый)
        case StatusError:     return "⚠";  // Ошибка (в UI красим в красный)
        default:              return "";
    }
}

bool Message::isSystemMessage() const
{
    // Системные сообщения (уведомления о смене ключей, входах и т.д.) 
    // обычно имеют пустого отправителя или специального системного отправителя.
    return m_sender.isEmpty() || m_sender.toLower() == "system" || m_sender.toLower() == "rpp_system";
}

bool Message::showHeader() const { return m_showHeader; }
void Message::setShowHeader(bool show) { m_showHeader = show; }

// ==================== ОПЕРАТОРЫ СРАВНЕНИЯ ====================

bool Message::operator<(const Message& other) const
{
    // Сортировка истории чата: от старых сообщений к новым.
    // Если время невалидно, считаем его "самым старым" (отправляем в начало).
    if (!m_timestamp.isValid() && !other.m_timestamp.isValid()) return false;
    if (!m_timestamp.isValid()) return true;
    if (!other.m_timestamp.isValid()) return false;

    return m_timestamp < other.m_timestamp;
}

bool Message::operator==(const Message& other) const
{
    // Два сообщения равны, если у них одинаковый ID.
    // Если ID пусты (например, локальные черновики), сравниваем по содержимому и времени.
    if (!m_messageId.isEmpty() && !other.m_messageId.isEmpty()) {
        return m_messageId == other.m_messageId;
    }
    
    return m_content == other.m_content && 
           m_timestamp == other.m_timestamp && 
           m_sender == other.m_sender;
}

bool Message::operator!=(const Message& other) const
{
    return !(*this == other);
}