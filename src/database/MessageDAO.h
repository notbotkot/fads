#pragma once

#include <QObject>
#include <QList>
#include <QString>
#include <QMutex>

// Подключаем UI-модель (с которой будет работать весь проект)
#include "Message.h"
// Подключаем DatabaseManager, т.к. он определяет MessageInfo для внутренней работы с БД
#include "DatabaseManager.h"

/**
 * @brief Класс MessageDAO (Data Access Object) управляет историей сообщений.
 *
 * Архитектурная роль:
 * - СНАРУЖИ работает с моделью Message (единый язык для всего UI)
 * - ВНУТРИ конвертирует Message <-> MessageInfo для записи в SQLite
 * - Испускает сигналы с Message, чтобы слоты MainWindow/ChatWindow совпадали
 * - Потокобезопасен: все операции защищены QMutex
 *
 * Принцип анонимности сохраняется: только никнеймы, без IP или реальных имён.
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
     * испускает сигнал newMessageReceived для обновления UI.
     */
    bool saveMessage(const Message& message);

    /**
     * @brief Массовое сохранение сообщений (например, при синхронизации с сервером).
     */
    bool saveMessages(const QList<Message>& messages);

    // ==================== ЧТЕНИЕ ИСТОРИИ ====================
    /**
     * @brief Получение истории переписки с конкретным пользователем.
     * @param chatWith Никнейм собеседника.
     * @param limit Максимальное количество сообщений (по умолчанию 50).
     * @return Список сообщений, отсортированный по времени (от старых к новым).
     */
    QList<Message> getChatHistory(const QString& chatWith, int limit = 50) const;

    /**
     * @brief Получение последнего сообщения в чате (для превью в списке контактов).
     */
    bool getLastMessage(const QString& chatWith, Message& outMessage) const;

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
     */
    int getTotalUnreadCount() const;

signals:
    // ==================== СИГНАЛЫ ДЛЯ UI (РЕАКТИВНОСТЬ) ====================
    /// Получено новое входящее сообщение (теперь передаём Message, а не MessageInfo!)
    void newMessageReceived(const Message& message);

    /// Статус прочтения сообщения изменился
    void messageReadStatusChanged(const QString& messageId, bool isRead);

    /// Изменилось количество непрочитанных сообщений в конкретном чате
    void unreadCountChanged(const QString& chatWith, int newCount);

    /// Изменилось общее количество непрочитанных сообщений во всем приложении
    void totalUnreadCountChanged(int newTotalCount);

private:
    // ==================== ВНУТРЕННИЕ МЕТОДЫ ====================
    /// Пересчет и уведомление об изменении общего счетчика непрочитанных
    void notifyTotalUnreadCountChanged();

    /**
     * @brief Конвертер: Message (UI-модель) -> MessageInfo (БД-структура).
     * Используется при сохранении в БД.
     */
    static MessageInfo toMessageInfo(const Message& message);

    /**
     * @brief Конвертер: MessageInfo (БД-структура) -> Message (UI-модель).
     * Используется при чтении из БД.
     */
    static Message toMessage(const MessageInfo& info);

    // ==================== ЧЛЕНЫ КЛАССА ====================
    DatabaseManager* m_db;      ///< Указатель на менеджер БД (не владеет)
    mutable QMutex m_mutex;     ///< Мьютекс для потокобезопасности операций
};