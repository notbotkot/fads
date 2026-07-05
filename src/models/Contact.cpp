#include <QUuid>
#include "Contact.h"

#include <QDateTime>
#include <QDate>
#include <QLocale>
#include <QDebug>

// ==================== КОНСТРУКТОРЫ ====================

Contact::Contact()
    : User(),
      m_unreadCount(0),
      m_isPinned(false),
      m_isMuted(false),
      m_hasDraft(false)
{
}

Contact::Contact(const User& user)
    : User(user),
      m_unreadCount(0),
      m_isPinned(false),
      m_isMuted(false),
      m_hasDraft(false)
{
}

Contact::Contact(const QString& username, const QString& displayName, const QString& avatarPath)
    : User(username, displayName, avatarPath),
      m_unreadCount(0),
      m_isPinned(false),
      m_isMuted(false),
      m_hasDraft(false)
{
}

// ==================== ГЕТТЕРЫ И СЕТТЕРЫ ====================

QString Contact::lastMessagePreview() const { return m_lastMessagePreview; }
void Contact::setLastMessagePreview(const QString& preview) { m_lastMessagePreview = preview; }

QDateTime Contact::lastMessageTimestamp() const { return m_lastMessageTimestamp; }
void Contact::setLastMessageTimestamp(const QDateTime& timestamp) { m_lastMessageTimestamp = timestamp; }

int Contact::unreadCount() const { return m_unreadCount; }
void Contact::setUnreadCount(int count) { m_unreadCount = (count < 0) ? 0 : count; }

void Contact::incrementUnreadCount() { m_unreadCount++; }
void Contact::clearUnreadCount() { m_unreadCount = 0; }

bool Contact::isPinned() const { return m_isPinned; }
void Contact::setIsPinned(bool pinned) { m_isPinned = pinned; }

bool Contact::isMuted() const { return m_isMuted; }
void Contact::setIsMuted(bool muted) { m_isMuted = muted; }

bool Contact::hasDraft() const { return m_hasDraft; }
void Contact::setHasDraft(bool hasDraft) { m_hasDraft = hasDraft; }

// ==================== ВСПОМОГАТЕЛЬНЫЕ МЕТОДЫ ДЛЯ UI ====================

QString Contact::formattedLastMessageTime() const
{
    if (!m_lastMessageTimestamp.isValid()) {
        return "";
    }

    QDateTime now = QDateTime::currentDateTime();
    QDate msgDate = m_lastMessageTimestamp.date();
    QDate today = now.date();
    
    int daysDiff = msgDate.daysTo(today);

    // 1. Если сообщение было сегодня -> показываем время "14:30"
    if (daysDiff == 0) {
        return m_lastMessageTimestamp.toString("HH:mm");
    }
    
    // 2. Если сообщение было вчера -> показываем "Вчера"
    if (daysDiff == 1) {
        return "Вчера";
    }
    
    // 3. Если сообщение было в течение последних 7 дней -> показываем день недели "Пн", "Вт"
    if (daysDiff > 1 && daysDiff < 7) {
        // Используем короткий формат имени дня недели
        return QLocale::system().dayName(msgDate.dayOfWeek(), QLocale::ShortFormat);
    }
    
    // 4. Если сообщение было давно -> показываем дату "12.05.2023"
    return m_lastMessageTimestamp.toString("dd.MM.yyyy");
}

QString Contact::formattedUnreadCount() const
{
    if (m_unreadCount <= 0) {
        return "";
    }
    if (m_unreadCount < 100) {
        return QString::number(m_unreadCount);
    }
    return "99+";
}

bool Contact::hasUnreadMessages() const
{
    return m_unreadCount > 0;
}

// ==================== ОПЕРАТОРЫ СРАВНЕНИЯ (ДЛЯ СОРТИРОВКИ) ====================

bool Contact::operator<(const Contact& other) const
{
    // Правило 1: Закрепленные чаты всегда идут выше (первыми)
    if (m_isPinned != other.m_isPinned) {
        return m_isPinned > other.m_isPinned; 
    }

    // Правило 2: Чаты с более новым последним сообщением идут выше
    if (m_lastMessageTimestamp.isValid() && other.m_lastMessageTimestamp.isValid()) {
        if (m_lastMessageTimestamp != other.m_lastMessageTimestamp) {
            return m_lastMessageTimestamp > other.m_lastMessageTimestamp;
        }
    } 
    // Если у одного есть время, а у другого нет (новый контакт без сообщений), 
    // тот у кого есть время - идет выше (или ниже, если мы хотим новые контакты сверху).
    // Обычно чаты без сообщений идут в самый низ.
    else if (m_lastMessageTimestamp.isValid() && !other.m_lastMessageTimestamp.isValid()) {
        return true; 
    } 
    else if (!m_lastMessageTimestamp.isValid() && other.m_lastMessageTimestamp.isValid()) {
        return false; 
    }

    // Правило 3: Если время одинаковое (или оба пусты), сортируем по алфавиту (никнейму)
    return User::operator<(other); // Вызываем базовый оператор < из User (сравнение по username.toLower())
}

bool Contact::operator==(const Contact& other) const
{
    // Наследуем логику сравнения от User (по username)
    return User::operator==(other);
}

bool Contact::operator!=(const Contact& other) const
{
    return !(*this == other);
}