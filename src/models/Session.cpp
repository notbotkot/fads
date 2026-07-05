#include "Session.h"

#include <QDateTime>
#include <QTime>
#include <QUuid>
#include <QDebug>

// ==================== КОНСТРУКТОРЫ ====================

Session::Session()
    : m_sessionIdentifier(QUuid::createUuid().toString()), // Генерируем уникальный ID
      m_messageCounter(0),
      m_isActive(true),
      m_encryptionLevel(4) // По умолчанию QUANTUM_IMMUNE
{
}

Session::Session(const QString& otherUser, const QString& peerFingerprint)
    : m_sessionIdentifier(QUuid::createUuid().toString()),
      m_otherUser(otherUser),
      m_peerFingerprint(peerFingerprint),
      m_createdAt(QDateTime::currentDateTimeUtc()),
      m_lastUsed(QDateTime::currentDateTimeUtc()),
      m_messageCounter(0),
      m_isActive(true),
      m_encryptionLevel(4)
{
    // Устанавливаем время истечения (TTL) по умолчанию: 24 часа
    m_expiresAt = m_createdAt.addSecs(86400);
}

// ==================== ГЕТТЕРЫ И СЕТТЕРЫ ====================

QString Session::sessionIdentifier() const { return m_sessionIdentifier; }
void Session::setSessionIdentifier(const QString& id) { m_sessionIdentifier = id; }

QString Session::otherUser() const { return m_otherUser; }
void Session::setOtherUser(const QString& user) { m_otherUser = user; }

QString Session::peerFingerprint() const { return m_peerFingerprint; }
void Session::setPeerFingerprint(const QString& fingerprint) { m_peerFingerprint = fingerprint; }

QDateTime Session::createdAt() const { return m_createdAt; }
void Session::setCreatedAt(const QDateTime& dt) { m_createdAt = dt; }

QDateTime Session::lastUsed() const { return m_lastUsed; }
void Session::setLastUsed(const QDateTime& dt) { m_lastUsed = dt; }

QDateTime Session::expiresAt() const { return m_expiresAt; }
void Session::setExpiresAt(const QDateTime& dt) { m_expiresAt = dt; }

int Session::messageCounter() const { return m_messageCounter; }
void Session::setMessageCounter(int count) { m_messageCounter = (count < 0) ? 0 : count; }

void Session::incrementMessageCounter() { m_messageCounter++; }

bool Session::isActive() const { return m_isActive; }
void Session::setIsActive(bool active) { m_isActive = active; }

int Session::encryptionLevel() const { return m_encryptionLevel; }
void Session::setEncryptionLevel(int level) { m_encryptionLevel = level; }

// ==================== ВСПОМОГАТЕЛЬНЫЕ МЕТОДЫ ДЛЯ UI ====================

bool Session::isExpired() const
{
    if (!m_expiresAt.isValid()) return true;
    
    // Сравниваем в UTC для корректности
    return QDateTime::currentDateTimeUtc() >= m_expiresAt.toUTC();
}

QString Session::timeRemainingString() const
{
    if (!m_expiresAt.isValid()) {
        return "Неизвестно";
    }

    // Вычисляем разницу в секундах (текущее время -> время истечения)
    qint64 secsRemaining = QDateTime::currentDateTimeUtc().secsTo(m_expiresAt.toUTC());

    if (secsRemaining <= 0) {
        return "Истекла";
    }

    // Форматируем время
    int days = secsRemaining / 86400;
    int hours = (secsRemaining % 86400) / 3600;
    int minutes = (secsRemaining % 3600) / 60;

    if (days > 0) {
        return QString("%1д %2ч").arg(days).arg(hours);
    }
    if (hours > 0) {
        return QString("%1ч %2м").arg(hours).arg(minutes);
    }
    return QString("%1м").arg(minutes);
}

QString Session::formattedFingerprint() const
{
    if (m_peerFingerprint.isEmpty()) {
        return "Нет ключа";
    }

    QString result;
    result.reserve(m_peerFingerprint.length() + m_peerFingerprint.length() / 4);

    // Разбиваем длинный hex-ключ на группы по 4 символа для удобства чтения
    for (int i = 0; i < m_peerFingerprint.length(); ++i) {
        if (i > 0 && i % 4 == 0) {
            result += ' ';
        }
        result += m_peerFingerprint[i].toUpper();
    }

    return result;
}

QString Session::encryptionLevelName() const
{
    switch (m_encryptionLevel) {
        case 1: return "Коммерческий (COMMERCIAL)";
        case 2: return "Правительственный (GOVERNMENT)";
        case 3: return "Военный (MILITARY_GRADE)";
        case 4: return "Квантово-устойчивый (QUANTUM_IMMUNE)";
        default: return "Неизвестно";
    }
}

bool Session::isFresh() const
{
    if (!m_createdAt.isValid()) return false;
    
    // Сессия считается "свежей", если она создана менее 5 минут (300 сек) назад
    qint64 ageSeconds = m_createdAt.toUTC().secsTo(QDateTime::currentDateTimeUtc());
    return ageSeconds >= 0 && ageSeconds < 300;
}

// ==================== ОПЕРАТОРЫ СРАВНЕНИЯ ====================

bool Session::operator==(const Session& other) const
{
    // Две сессии равны, если у них одинаковый локальный идентификатор
    return m_sessionIdentifier == other.m_sessionIdentifier;
}

bool Session::operator!=(const Session& other) const
{
    return !(*this == other);
}