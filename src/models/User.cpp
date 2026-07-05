#include "User.h"

// ==================== КОНСТРУКТОРЫ ====================

User::User()
    : m_isOnline(false),
      m_isVerified(false),
      m_trustLevel(0)
{
}

User::User(const QString& username)
    : m_username(username),
      m_displayName(username), // По умолчанию отображаемое имя совпадает с никнеймом
      m_isOnline(false),
      m_isVerified(false),
      m_trustLevel(0)
{
}

User::User(const QString& username, const QString& displayName, const QString& avatarPath)
    : m_username(username),
      m_displayName(displayName.isEmpty() ? username : displayName),
      m_avatarPath(avatarPath),
      m_isOnline(false),
      m_isVerified(false),
      m_trustLevel(0)
{
}

// ==================== ГЕТТЕРЫ И СЕТТЕРЫ ====================

QString User::username() const { return m_username; }
void User::setUsername(const QString& username) { m_username = username; }

QString User::displayName() const { return m_displayName; }
void User::setDisplayName(const QString& displayName) { m_displayName = displayName; }

QString User::avatarPath() const { return m_avatarPath; }
void User::setAvatarPath(const QString& avatarPath) { m_avatarPath = avatarPath; }

bool User::isOnline() const { return m_isOnline; }
void User::setIsOnline(bool online) { m_isOnline = online; }

QDateTime User::lastSeen() const { return m_lastSeen; }
void User::setLastSeen(const QDateTime& lastSeen) { m_lastSeen = lastSeen; }

QString User::keyFingerprint() const { return m_keyFingerprint; }
void User::setKeyFingerprint(const QString& fingerprint) { m_keyFingerprint = fingerprint; }

bool User::isVerified() const { return m_isVerified; }
void User::setIsVerified(bool verified) { m_isVerified = verified; }

int User::trustLevel() const { return m_trustLevel; }
void User::setTrustLevel(int level) { m_trustLevel = level; }

// ==================== ВСПОМОГАТЕЛЬНЫЕ МЕТОДЫ ====================

QString User::displayableName() const
{
    // Если задано кастомное отображаемое имя, используем его.
    // Иначе fallback на никнейм.
    return m_displayName.isEmpty() ? m_username : m_displayName;
}

bool User::isEmpty() const
{
    return m_username.isEmpty();
}

bool User::isValid() const
{
    return !m_username.isEmpty();
}

// ==================== ОПЕРАТОРЫ СРАВНЕНИЯ ====================

bool User::operator==(const User& other) const
{
    // Два пользователя считаются равными, если у них одинаковый никнейм.
    // Сравнение регистрозависимое, так как никнеймы на сервере уникальны.
    return m_username == other.m_username;
}

bool User::operator!=(const User& other) const
{
    return !(*this == other);
}

bool User::operator<(const User& other) const
{
    // Сравниваем в нижнем регистре для корректной алфавитной сортировки в UI.
    // Это гарантирует, что "alice", "Alice" и "ALICE" будут стоять рядом.
    return m_username.toLower() < other.m_username.toLower();
}