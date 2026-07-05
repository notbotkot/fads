#include "SessionDAO.h"
#include "crypto/KeyManager.h"

#include <sodium.h>
#include <QMutexLocker>
#include <QDateTime>
#include <QDebug>

// ==================== РЕАЛИЗАЦИЯ SessionInfo ====================

void SessionInfo::secureClear()
{
    // Физическое затирание чувствительных ключей в оперативной памяти.
    // sodium_memzero гарантированно затирает память и не оптимизируется компилятором.
    if (!keys.encryptionKey.isEmpty()) {
        sodium_memzero(keys.encryptionKey.data(), keys.encryptionKey.size());
    }
    if (!keys.authKey.isEmpty()) {
        sodium_memzero(keys.authKey.data(), keys.authKey.size());
    }
    if (!keys.macKey.isEmpty()) {
        sodium_memzero(keys.macKey.data(), keys.macKey.size());
    }
    if (!keys.salt.isEmpty()) {
        sodium_memzero(keys.salt.data(), keys.salt.size());
    }

    keys.encryptionKey.clear();
    keys.authKey.clear();
    keys.macKey.clear();
    keys.salt.clear();
    
    messageCounter = 0;
    isDirty = false;
}

// ==================== КОНСТРУКТОР / ДЕСТРУКТОР ====================

SessionDAO::SessionDAO(KeyManager* keyManager, QObject *parent) 
    : QObject(parent), m_keyManager(keyManager)
{
    if (!m_keyManager) {
        qCritical() << "[SessionDAO] КРИТИЧЕСКАЯ ОШИБКА: KeyManager не передан!";
    }
    qDebug() << "[SessionDAO] Инициализирован. TTL сессии:" << SESSION_TTL_SECONDS << "сек.";
}

SessionDAO::~SessionDAO()
{
    clearAll();
}

// ==================== ПОЛУЧЕНИЕ И УПРАВЛЕНИЕ СЕССИЯМИ ====================

bool SessionDAO::getActiveSession(const QString& otherUser, RPPSessionKeys& outKeys)
{
    // 1. Сначала ищем в кэше (мгновенно)
    {
        QMutexLocker locker(&m_mutex);
        auto it = m_sessionCache.find(otherUser);
        
        if (it != m_sessionCache.end()) {
            // Проверяем, не истекла ли сессия (TTL)
            qint64 ageSeconds = it->lastUsed.secsTo(QDateTime::currentDateTimeUtc());
            if (ageSeconds > SESSION_TTL_SECONDS) {
                // Сессия истекла. Помечаем для удаления (удалим после выхода из锁)
                it->secureClear();
                m_sessionCache.erase(it);
                // Выходим из блока, чтобы освободить锁 перед вызовом loadSessionToCache
            } else {
                // Сессия активна. Возвращаем ключи.
                // QByteArray использует Copy-On-Write, поэтому копирование быстрое и безопасное.
                outKeys = it->keys; 
                return true;
            }
        }
    } // <-- Мьютекс ОСВОБОЖДАЕТСЯ здесь!

    // 2. Если в кэше нет (или она истекла), пытаемся загрузить из БД
    if (loadSessionToCache(otherUser)) {
        QMutexLocker locker(&m_mutex);
        auto it = m_sessionCache.find(otherUser);
        if (it != m_sessionCache.end()) {
            outKeys = it->keys;
            return true;
        }
    }

    return false; // Сессия не найдена ни в кэше, ни в БД
}

void SessionDAO::cacheSession(const QString& otherUser, const RPPSessionKeys& keys)
{
    bool isNew = false;
    
    {
        QMutexLocker locker(&m_mutex);
        auto it = m_sessionCache.find(otherUser);
        
        if (it == m_sessionCache.end()) {
            // Создаем новую запись в кэше
            isNew = true;
            SessionInfo info;
            info.keys = keys;
            info.createdAt = QDateTime::currentDateTimeUtc();
            info.lastUsed = info.createdAt;
            info.messageCounter = 0;
            info.isDirty = true; // Нужно будет сохранить в БД
            
            m_sessionCache.insert(otherUser, info);
        } else {
            // Обновляем существующую (например, после рефреша ключей)
            it->secureClear(); // Затираем старые ключи перед заменой
            it->keys = keys;
            it->lastUsed = QDateTime::currentDateTimeUtc();
            it->isDirty = true;
        }
    } // Освобождаем мьютекс

    if (isNew) {
        qDebug() << "[SessionDAO] Создана новая сессия с" << otherUser;
        emit sessionCreated(otherUser);
    }
}

void SessionDAO::invalidateSession(const QString& otherUser)
{
    bool existed = false;
    
    {
        QMutexLocker locker(&m_mutex);
        auto it = m_sessionCache.find(otherUser);
        if (it != m_sessionCache.end()) {
            it->secureClear(); // Физически затираем ключи в RAM
            m_sessionCache.erase(it);
            existed = true;
        }
    } // Освобождаем мьютекс

    // Удаляем из БД
    if (m_keyManager) {
        m_keyManager->clearRppSession(otherUser);
    }

    if (existed) {
        qDebug() << "[SessionDAO] Сессия с" << otherUser << "аннулирована и затерта из памяти.";
        emit sessionExpired(otherUser);
    }
}

// ==================== ОБНОВЛЕНИЕ МЕТАДАННЫХ ====================

void SessionDAO::markSessionUsed(const QString& otherUser)
{
    QMutexLocker locker(&m_mutex);
    auto it = m_sessionCache.find(otherUser);
    
    if (it != m_sessionCache.end()) {
        it->lastUsed = QDateTime::currentDateTimeUtc();
        it->messageCounter++;
        it->isDirty = true; // Помечаем, что метаданные изменились и нужны flush в БД
    }
}

void SessionDAO::checkAndPurgeExpiredSessions()
{
    QList<QString> expiredUsers;
    
    {
        QMutexLocker locker(&m_mutex);
        QDateTime now = QDateTime::currentDateTimeUtc();
        
        // Ищем все просроченные сессии
        for (auto it = m_sessionCache.begin(); it != m_sessionCache.end(); ) {
            qint64 ageSeconds = it->lastUsed.secsTo(now);
            if (ageSeconds > SESSION_TTL_SECONDS) {
                it->secureClear();
                expiredUsers.append(it.key());
                it = m_sessionCache.erase(it);
            } else {
                ++it;
            }
        }
    } // Освобождаем мьютекс

    // Удаляем из БД и уведомляем UI (вне блокировки!)
    for (const QString& user : expiredUsers) {
        if (m_keyManager) {
            m_keyManager->clearRppSession(user);
        }
        qDebug() << "[SessionDAO] Сессия с" << user << "истекла по TTL и удалена.";
        emit sessionExpired(user);
    }
}

// ==================== СИНХРОНИЗАЦИЯ С БД ====================

void SessionDAO::flushToDatabase()
{
    if (!m_keyManager) return;

    // Собираем список "грязных" сессий под锁ом
    QList<QPair<QString, RPPSessionKeys>> toSave;
    {
        QMutexLocker locker(&m_mutex);
        for (auto it = m_sessionCache.begin(); it != m_sessionCache.end(); ++it) {
            if (it->isDirty) {
                toSave.append({it.key(), it->keys});
                it->isDirty = false; // Сбрасываем флаг
            }
        }
    } // Освобождаем мьютекс

    // Сохраняем в БД (шифрование и запись) вне блокировки кэша
    for (const auto& pair : toSave) {
        if (!m_keyManager->saveRppSession(pair.first, pair.second)) {
            qWarning() << "[SessionDAO] Ошибка сохранения сессии" << pair.first << "в БД.";
        }
    }
    
    if (!toSave.isEmpty()) {
        qDebug() << "[SessionDAO] Синхронизировано сессий с БД:" << toSave.size();
    }
}

void SessionDAO::clearAll()
{
    qDebug() << "[SessionDAO] Полная очистка кэша сессий (выход из аккаунта)...";
    
    {
        QMutexLocker locker(&m_mutex);
        // Затираем ВСЕ ключи в оперативной памяти
        for (auto it = m_sessionCache.begin(); it != m_sessionCache.end(); ++it) {
            it->secureClear();
        }
        m_sessionCache.clear();
    }

    // Очищаем БД
    if (m_keyManager) {
        m_keyManager->clearAllRppSessions();
    }
}

// ==================== ВНУТРЕННИЕ МЕТОДЫ ====================

bool SessionDAO::loadSessionToCache(const QString& otherUser)
{
    if (!m_keyManager) return false;

    RPPSessionKeys keys;
    
    // Запрашиваем у KeyManager расшифровку blob-а из БД
    if (m_keyManager->loadRppSession(otherUser, keys)) {
        {
            QMutexLocker locker(&m_mutex);
            // Проверяем еще раз (вдруг другой поток уже загрузил её, пока мы ждали расшифровки)
            if (!m_sessionCache.contains(otherUser)) {
                SessionInfo info;
                info.keys = keys;
                info.createdAt = QDateTime::currentDateTimeUtc(); // Приближенное время
                info.lastUsed = QDateTime::currentDateTimeUtc();
                info.messageCounter = 0;
                info.isDirty = false; // Только что загрузили из БД, она "чистая"
                
                m_sessionCache.insert(otherUser, info);
            }
        }
        return true;
    }
    
    return false; // Сессия не найдена в БД или ошибка расшифровки
}