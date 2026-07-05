#include "MessageDAO.h"

#include <QMutexLocker>
#include <QDebug>

// ==================== КОНСТРУКТОР / ДЕСТРУКТОР ====================

MessageDAO::MessageDAO(DatabaseManager* dbManager, QObject *parent) 
    : QObject(parent), m_db(dbManager)
{
    if (!m_db) {
        qCritical() << "[MessageDAO] КРИТИЧЕСКАЯ ОШИБКА: DatabaseManager не передан!";
    }
    qDebug() << "[MessageDAO] Инициализирован.";
}

MessageDAO::~MessageDAO()
{
}

// ==================== СОХРАНЕНИЕ И ОБРАБОТКА СООБЩЕНИЙ ====================

bool MessageDAO::saveMessage(const MessageInfo& message)
{
    if (!m_db) return false;

    // Определяем, нужно ли уведомлять UI о новом непрочитанном сообщении
    bool isNewUnreadIncoming = (!message.isOutgoing && !message.isRead);
    QString chatWith = message.chatWith;

    {
        QMutexLocker locker(&m_mutex);
        
        // Делегируем физическое сохранение в DatabaseManager
        if (!m_db->saveMessage(message)) {
            qWarning() << "[MessageDAO] Ошибка сохранения сообщения в БД:" << message.messageId;
            return false;
        }
    } // <-- Мьютекс ОСВОБОЖДАЕТСЯ здесь, ДО испускания сигналов!

    // Уведомляем UI о новом сообщении (если оно входящее и непрочитанное)
    if (isNewUnreadIncoming) {
        emit newMessageReceived(message);
        
        // Пересчитываем счетчики и уведомляем об их изменении
        int newCount = getUnreadCount(chatWith);
        emit unreadCountChanged(chatWith, newCount);
        
        notifyTotalUnreadCountChanged();
    }

    return true;
}

bool MessageDAO::saveMessages(const QList<MessageInfo>& messages)
{
    if (!m_db || messages.isEmpty()) return false;

    bool allSuccess = true;
    QMap<QString, bool> affectedChats; // Чаты, в которых появились новые непрочитанные

    {
        QMutexLocker locker(&m_mutex);
        
        // Начинаем транзакцию для массовой вставки (ускоряет работу SQLite в разы)
        // Примечание: В DatabaseManager можно добавить методы beginTransaction/commit,
        // но пока будем сохранять по одному, полагаясь на WAL-режим SQLite.
        for (const auto& msg : messages) {
            if (!m_db->saveMessage(msg)) {
                allSuccess = false;
            } else if (!msg.isOutgoing && !msg.isRead) {
                affectedChats[msg.chatWith] = true;
            }
        }
    } // Освобождаем мьютекс

    // Уведомляем UI об изменении счетчиков для затронутых чатов
    for (auto it = affectedChats.begin(); it != affectedChats.end(); ++it) {
        const QString& chat = it.key();
        int newCount = getUnreadCount(chat);
        emit unreadCountChanged(chat, newCount);
    }

    if (!affectedChats.isEmpty()) {
        notifyTotalUnreadCountChanged();
    }

    return allSuccess;
}

// ==================== ЧТЕНИЕ ИСТОРИИ ====================

QList<MessageInfo> MessageDAO::getChatHistory(const QString& chatWith, int limit) const
{
    if (!m_db) return {};

    QMutexLocker locker(&m_mutex);
    return m_db->getChatHistory(chatWith, limit);
}

bool MessageDAO::getLastMessage(const QString& chatWith, MessageInfo& outMessage) const
{
    if (!m_db) return false;

    QMutexLocker locker(&m_mutex);
    // Получаем историю лимитом в 1 сообщение (самое последнее, так как в БД они идут по ASC, 
    // но мы берем последний элемент списка, либо можно изменить SQL в DatabaseManager).
    // Для простоты используем существующий метод и берем последний элемент.
    QList<MessageInfo> history = m_db->getChatHistory(chatWith, 100); 
    
    if (!history.isEmpty()) {
        outMessage = history.last();
        return true;
    }
    return false;
}

// ==================== УПРАВЛЕНИЕ СТАТУСАМИ (ЧИТАЕМОСТЬ) ====================

bool MessageDAO::markMessageRead(const QString& messageId)
{
    if (!m_db) return false;

    {
        QMutexLocker locker(&m_mutex);
        if (!m_db->markMessageRead(messageId)) {
            return false;
        }
    }

    // Уведомляем UI
    emit messageReadStatusChanged(messageId, true);
    
    // Пересчитываем общий счетчик (так как мы не знаем chatWith, мы просто обновляем глобальный счетчик)
    notifyTotalUnreadCountChanged();

    return true;
}

bool MessageDAO::markChatAsRead(const QString& chatWith)
{
    if (!m_db) return false;

    QList<QString> idsToMark;
    
    {
        QMutexLocker locker(&m_mutex);
        
        // Получаем историю чата, чтобы найти все непрочитанные входящие сообщения
        QList<MessageInfo> history = m_db->getChatHistory(chatWith, 1000); 
        
        for (const auto& msg : history) {
            if (!msg.isRead && !msg.isOutgoing) {
                idsToMark.append(msg.messageId);
            }
        }

        // Массово помечаем их как прочитанные в БД
        for (const auto& id : idsToMark) {
            m_db->markMessageRead(id);
        }
    } // Освобождаем мьютекс

    // Уведомляем UI о каждом помеченном сообщении
    for (const auto& id : idsToMark) {
        emit messageReadStatusChanged(id, true);
    }

    if (!idsToMark.isEmpty()) {
        // Счетчик непрочитанных для этого чата теперь равен 0
        emit unreadCountChanged(chatWith, 0);
        notifyTotalUnreadCountChanged();
    }

    return true;
}

// ==================== СЧЕТЧИКИ НЕПРОЧИТАННЫХ ====================

int MessageDAO::getUnreadCount(const QString& chatWith) const
{
    if (!m_db) return 0;

    QMutexLocker locker(&m_mutex);
    return m_db->getUnreadCount(chatWith);
}

int MessageDAO::getTotalUnreadCount() const
{
    if (!m_db) return 0;

    QMutexLocker locker(&m_mutex);
    
    // Элегантное решение: чтобы не добавлять новый метод в DatabaseManager,
    // мы получаем список всех контактов и суммируем их непрочитанные сообщения.
    // Благодаря индексу idx_messages_unread в SQLite, это работает очень быстро.
    int total = 0;
    QList<ContactInfo> contacts = m_db->getContacts();
    
    for (const auto& contact : contacts) {
        total += m_db->getUnreadCount(contact.username);
    }
    
    return total;
}

// ==================== ВНУТРЕННИЕ МЕТОДЫ ====================

void MessageDAO::notifyTotalUnreadCountChanged()
{
    // Вызываем вне блокировки мьютекса, чтобы избежать Deadlock
    int totalCount = getTotalUnreadCount();
    emit totalUnreadCountChanged(totalCount);
}