#pragma once

#include <QObject>
#include <QList>
#include <QString>
#include <QMutex>

// Подключаем структуру данных и DatabaseManager
#include "DatabaseManager.h"

/**
 * @brief Класс MessageDAO (Data Access Object) управляет историей сообщений.
 * 
 * В отличие от ContactDAO, не кэширует все сообщения в памяти (из-за их большого объема).
 * Вместо этого он выступает реактивным прокси-слоем:
 * 1. Делегирует чтение/запись в DatabaseManager (SQLite).
 * 2. Перехватывает факт сохранения нового сообщения и испускает сигнал для UI.
 * 3. Автоматически отслеживает изменение счетчиков непрочитанных сообщений.
 * 
 * Потокобезопасен: все операции защищены QMutex.
 */
class MessageDAO : public QObject
{
    Q_OBJECT

public:
    explicit MessageDAO(DatabaseManager* dbManager, QObject *parent = nullptr);
    ~MessageDAO() override;

    // ==================== СОХРАНЕНИЕ И ОБРАБОТКА СООБЩЕНИЙ ====================
    
    /**
     * @brief Сохранение нового сообщения (входящего или исходящего).
     * Автоматически сохраняет в БД и, если это входящее непрочитанное сообщение,
     * испускает сигнал для обновления UI.
     */
    bool saveMessage(const MessageInfo& message);
    
    /**
     * @brief Массовое сохранение сообщений (например, при синхронизации с сервером).
     */
    bool saveMessages(const QList<MessageInfo>& messages);

    // ==================== ЧТЕНИЕ ИСТОРИИ ====================
    
    /**
     * @brief Получение истории переписки с конкретным пользователем.
     * @param chatWith Никнейм собеседника.
     * @param limit Максимальное количество сообщений (по умолчанию 50).
     * @return Список сообщений, отсортированный по времени (от старых к новым).
     */
    QList<MessageInfo> getChatHistory(const QString& chatWith, int limit = 50) const;
    
    /**
     * @brief Получение последнего сообщения в чате (для превью в списке контактов).
     */
    bool getLastMessage(const QString& chatWith, MessageInfo& outMessage) const;

    // ==================== УПРАВЛЕНИЕ СТАТУСАМИ (ЧИТАЕМОСТЬ) ====================
    
    /**
     * @brief Пометить конкретное сообщение как прочитанное.
     */
    bool markMessageRead(const QString& messageId);
    
    /**
     * @brief Пометить ВСЕ сообщения в чате с пользователем как прочитанные.
     * Вызывается, когда пользователь открывает окно чата.
     */
    bool markChatAsRead(const QString& chatWith);

    // ==================== СЧЕТЧИКИ НЕПРОЧИТАННЫХ ====================
    
    /**
     * @brief Получение количества непрочитанных сообщений для конкретного контакта.
     */
    int getUnreadCount(const QString& chatWith) const;
    
    /**
     * @brief Получение ОБЩЕГО количества непрочитанных сообщений по всем чатам.
     * Используется для отображения "красного бейджа" (badge) на иконке приложения 
     * или в главном меню.
     */
    int getTotalUnreadCount() const;

signals:
    // ==================== СИГНАЛЫ ДЛЯ UI (РЕАКТИВНОСТЬ) ====================
    
    /// Получено новое входящее сообщение (UI должен показать уведомление или обновить чат)
    void newMessageReceived(const MessageInfo& message);
    
    /// Статус прочтения сообщения изменился (UI должен убрать галочку "непрочитано")
    void messageReadStatusChanged(const QString& messageId, bool isRead);
    
    /// Изменилось количество непрочитанных сообщений в конкретном чате
    void unreadCountChanged(const QString& chatWith, int newCount);
    
    /// Изменилось общее количество непрочитанных сообщений во всем приложении
    void totalUnreadCountChanged(int newTotalCount);

private:
    // ==================== ВНУТРЕННИЕ МЕТОДЫ ====================
    
    /// Пересчет и уведомление об изменении общего счетчика непрочитанных
    void notifyTotalUnreadCountChanged();

    // ==================== ЧЛЕНЫ КЛАССА ====================
    
    DatabaseManager* m_db;      // Указатель на менеджер БД (не владеет)
    mutable QMutex m_mutex;     // Мьютекс для потокобезопасности операций
};