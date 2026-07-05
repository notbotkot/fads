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

MessageDAO::~MessageDAO() {}

// ==================== ВНУТРЕННИЕ КОНВЕРТЕРЫ ====================

MessageInfo MessageDAO::toMessageInfo(const Message& message)
{
    MessageInfo info;
    // Маппим ТОЛЬКО те поля, которые точно есть в MessageInfo (структуре БД)
    info.messageId = message.messageId();
    info.chatWith = message.isOutgoing() ? message.recipient() : message.sender();
    info.timestamp = message.timestamp();
    info.isOutgoing = message.isOutgoing();
    info.isRead = message.isRead();
    
    // ВНИМАНИЕ: В защищенном мессенджере БД хранит ШИФРОТЕКСТ, а не открытый content!
    // Поле info.content (или info.encryptedPayload) должно заполняться 
    // в связке с EncryptionManager перед сохранением. Здесь мы его не маппим.
    
    return info;
}

Message MessageDAO::toMessage(const MessageInfo& info)
{
    Message msg;
    msg.setMessageId(info.messageId);
    msg.setTimestamp(info.timestamp);
    msg.setIsOutgoing(info.isOutgoing);
    msg.setIsRead(info.isRead);
    
    // Восстанавливаем sender и recipient
    if (info.isOutgoing) {
        msg.setRecipient(info.chatWith);
        msg.setSender(""); // Мы - отправитель
    } else {
        msg.setSender(info.chatWith);
        msg.setRecipient("");
    }
    
    // content и deliveryStatus устанавливаются UI-слоем после дешифрования
    
    return msg;
}

// ==================== СОХРАНЕНИЕ И ОБРАБОТКА СООБЩЕНИЙ ====================

bool MessageDAO::saveMessage(const Message& message)
{
    if (!m_db) return false;

    MessageInfo dbMessage = toMessageInfo(message);
    bool isNewUnreadIncoming = (!message.isOutgoing() && !message.isRead());
    QString chatWith = dbMessage.chatWith;

    {
        QMutexLocker locker(&m_mutex);
        if (!m_db->saveMessage(dbMessage)) {
            qWarning() << "[MessageDAO] Ошибка сохранения сообщения в БД:" << message.messageId();
            return false;
        }
    }

    if (isNewUnreadIncoming) {
        emit newMessageReceived(message);
        int newCount = getUnreadCount(chatWith);
        emit unreadCountChanged(chatWith, newCount);
        notifyTotalUnreadCountChanged();
    }
    return true;
}

bool MessageDAO::saveMessages(const QList<Message>& messages)
{
    if (!m_db || messages.isEmpty()) return false;
    bool allSuccess = true;
    QMap<QString, bool> affectedChats;

    {
        QMutexLocker locker(&m_mutex);
        for (const auto& msg : messages) {
            MessageInfo dbMsg = toMessageInfo(msg);
            if (!m_db->saveMessage(dbMsg)) {
                allSuccess = false;
            } else if (!msg.isOutgoing() && !msg.isRead()) {
                affectedChats[dbMsg.chatWith] = true;
            }
        }
    }

    for (auto it = affectedChats.begin(); it != affectedChats.end(); ++it) {
        emit unreadCountChanged(it.key(), getUnreadCount(it.key()));
    }
    if (!affectedChats.isEmpty()) notifyTotalUnreadCountChanged();
    
    return allSuccess;
}

// ==================== ЧТЕНИЕ ИСТОРИИ ====================

QList<Message> MessageDAO::getChatHistory(const QString& chatWith, int limit) const
{
    if (!m_db) return {};
    QList<Message> result;
    {
        QMutexLocker locker(&m_mutex);
        QList<MessageInfo> dbHistory = m_db->getChatHistory(chatWith, limit);
        result.reserve(dbHistory.size());
        for (const auto& dbMsg : dbHistory) {
            result.append(toMessage(dbMsg));
        }
    }
    return result;
}

bool MessageDAO::getLastMessage(const QString& chatWith, Message& outMessage) const
{
    if (!m_db) return false;
    QMutexLocker locker(&m_mutex);
    QList<MessageInfo> history = m_db->getChatHistory(chatWith, 100);
    if (!history.isEmpty()) {
        outMessage = toMessage(history.last());
        return true;
    }
    return false;
}

// ==================== УПРАВЛЕНИЕ СТАТУСАМИ ====================

bool MessageDAO::markMessageRead(const QString& messageId)
{
    if (!m_db) return false;
    {
        QMutexLocker locker(&m_mutex);
        if (!m_db->markMessageRead(messageId)) return false;
    }
    emit messageReadStatusChanged(messageId, true);
    notifyTotalUnreadCountChanged();
    return true;
}

bool MessageDAO::markChatAsRead(const QString& chatWith)
{
    if (!m_db) return false;
    QList<QString> idsToMark;
    {
        QMutexLocker locker(&m_mutex);
        QList<MessageInfo> history = m_db->getChatHistory(chatWith, 1000);
        for (const auto& msg : history) {
            if (!msg.isRead && !msg.isOutgoing) idsToMark.append(msg.messageId);
        }
        for (const auto& id : idsToMark) m_db->markMessageRead(id);
    }
    for (const auto& id : idsToMark) emit messageReadStatusChanged(id, true);
    if (!idsToMark.isEmpty()) {
        emit unreadCountChanged(chatWith, 0);
        notifyTotalUnreadCountChanged();
    }
    return true;
}

// ==================== СЧЕТЧИКИ ====================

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
    int total = 0;
    QList<ContactInfo> contacts = m_db->getContacts();
    for (const auto& contact : contacts) {
        total += m_db->getUnreadCount(contact.username);
    }
    return total;
}

void MessageDAO::notifyTotalUnreadCountChanged()
{
    int totalCount = getTotalUnreadCount();
    emit totalUnreadCountChanged(totalCount);
}