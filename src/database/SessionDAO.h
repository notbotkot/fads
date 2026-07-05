#pragma once

#include <QObject>
#include <QMap>
#include <QMutex>
#include <QDateTime>
#include <QString>

// Подключаем структуру сессионных ключей
#include "crypto/RPPProtocol.h"

// Forward declaration
class KeyManager;

/**
 * @brief Структура, описывающая активную RPP-сессию в оперативной памяти.
 * Содержит как сами ключи, так и метаданные для управления жизненным циклом.
 */
struct SessionInfo {
    RPPSessionKeys keys;      ///< Сами криптографические ключи (Encryption, Auth, MAC)
    QDateTime createdAt;      ///< Время создания сессии
    QDateTime lastUsed;       ///< Время последнего обмена сообщениями
    quint64 messageCounter;   ///< Счетчик сообщений (для статистики или ротации ключей)
    bool isDirty;             ///< Флаг: были ли изменения, которые нужно сохранить в БД

    SessionInfo() : messageCounter(0), isDirty(false) {}
    
    /// Метод для безопасного затирания чувствительных данных (реализован в .cpp)
    void secureClear();
};

/**
 * @brief Класс SessionDAO управляет активными RPP-сессиями в оперативной памяти.
 * 
 * Архитектурная роль:
 * 1. Кэширует расшифрованные сессионные ключи для мгновенного доступа (без обращений к БД).
 * 2. Отслеживает метаданные сессий (время жизни, счетчик сообщений).
 * 3. Обеспечивает безопасное уничтожение ключей из RAM при выходе или истечении TTL.
 * 4. Делегирует физическое сохранение/загрузку зашифрованных blob-ов в KeyManager.
 * 
 * Потокобезопасен: все операции с кэшем защищены QMutex.
 */
class SessionDAO : public QObject
{
    Q_OBJECT

public:
    explicit SessionDAO(KeyManager* keyManager, QObject *parent = nullptr);
    ~SessionDAO() override;

    // ==================== ПОЛУЧЕНИЕ И УПРАВЛЕНИЕ СЕССИЯМИ ====================
    
    /**
     * @brief Получение активной сессии для общения с пользователем.
     * Сначала ищет в кэше (мгновенно). Если не находит, запрашивает у KeyManager 
     * (который читает и расшифровывает blob из БД), после чего кладет в кэш.
     * 
     * @param otherUser Никнейм собеседника.
     * @param outKeys Структура, в которую будут записаны ключи (если сессия найдена).
     * @return true если сессия найдена/загружена и валидна.
     */
    bool getActiveSession(const QString& otherUser, RPPSessionKeys& outKeys);
    
    /**
     * @brief Помещение новой (или обновленной) сессии в кэш.
     * Вызывается после успешного RPP Key Exchange.
     * Помечает сессию как "грязную" (isDirty = true), чтобы она была сохранена в БД при flush.
     */
    void cacheSession(const QString& otherUser, const RPPSessionKeys& keys);
    
    /**
     * @brief Удаление сессии из кэша и БД (например, при отзыве ключа или ошибке MAC).
     * Гарантированно затирает ключи из оперативной памяти.
     */
    void invalidateSession(const QString& otherUser);

    // ==================== ОБНОВЛЕНИЕ МЕТАДАННЫХ ====================
    
    /**
     * @brief Отметить сессию как использованную.
     * Обновляет lastUsed, инкрементирует messageCounter и помечает как isDirty.
     */
    void markSessionUsed(const QString& otherUser);
    
    /**
     * @brief Проверка сессий на истечение срока жизни (TTL).
     * Удаляет просроченные сессии из кэша и БД.
     */
    void checkAndPurgeExpiredSessions();

    // ==================== СИНХРОНИЗАЦИЯ С БД ====================
    
    /**
     * @brief Запись всех "грязных" (измененных) сессий из кэша обратно в БД.
     * Делегирует шифрование и запись в KeyManager -> DatabaseManager.
     * Вызывается периодически или перед выходом из приложения.
     */
    void flushToDatabase();
    
    /**
     * @brief Полная очистка кэша (при выходе из аккаунта).
     * Затирает ВСЕ сессионные ключи из оперативной памяти.
     */
    void clearAll();

signals:
    // ==================== СИГНАЛЫ ====================
    
    /// Создана новая сессия с пользователем (после успешного обмена ключами)
    void sessionCreated(const QString& otherUser);
    
    /// Сессия была удалена (истекла, отозвана или ошибка шифрования)
    void sessionExpired(const QString& otherUser);

private:
    // ==================== ВНУТРЕННИЕ МЕТОДЫ ====================
    
    /// Загрузка сессии из БД (через KeyManager) и помещение в кэш
    bool loadSessionToCache(const QString& otherUser);

    // ==================== ЧЛЕНЫ КЛАССА ====================
    
    KeyManager* m_keyManager;                 // Менеджер для работы с зашифрованным хранилищем
    QMap<QString, SessionInfo> m_sessionCache; ///< Кэш активных сессий в памяти (ключ = username)
    mutable QMutex m_mutex;                   // Мьютекс для потокобезопасности кэша
    
    /// Время жизни сессии в секундах (по умолчанию 24 часа, как в Python-клиенте)
    static constexpr int SESSION_TTL_SECONDS = 86400; 
};