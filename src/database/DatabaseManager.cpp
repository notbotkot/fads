#include "DatabaseManager.h"

#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QVariant>
#include <QUuid>
#include <QStandardPaths>
#include <QDir>
#include <QDateTime>
#include <QMutexLocker>
#include <QDebug>

// ==================== КОНСТРУКТОР / ДЕСТРУКТОР ====================

DatabaseManager::DatabaseManager(QObject *parent) 
    : QObject(parent)
{
    // Генерируем уникальное имя соединения, чтобы избежать конфликтов, 
    // если в будущем БД будет использоваться из разных потоков.
    m_connectionName = QUuid::createUuid().toString();
    
    // Определяем путь к БД в стандартной папке данных приложения
    QString dataPath = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dataPath); // Создаем папку, если её нет
    m_dbPath = dataPath + "/rupie_messenger.db";
    
    qDebug() << "[DatabaseManager] Путь к базе данных:" << m_dbPath;
}

DatabaseManager::~DatabaseManager()
{
    close();
}

// ==================== ЖИЗНЕННЫЙ ЦИКЛ ====================

bool DatabaseManager::initialize()
{
    QMutexLocker locker(&m_mutex);
    
    if (m_isOpen) return true;

    // Добавляем SQLite соединение с уникальным именем
    QSqlDatabase db = QSqlDatabase::addDatabase("QSQLITE", m_connectionName);
    db.setDatabaseName(m_dbPath);
    
    // Включаем режим WAL (Write-Ahead Logging) для лучшей производительности 
    // и возможности одновременного чтения/записи
    db.setConnectOptions("QSQLITE_ENABLE_WAL=1");

    if (!db.open()) {
        qCritical() << "[✗] Ошибка открытия БД:" << db.lastError().text();
        emit databaseErrorOccurred("init", db.lastError().text());
        return false;
    }

    m_isOpen = true;
    
    // Создаем таблицы и индексы
    if (!createTables()) {
        qCritical() << "[✗] Ошибка создания таблиц в БД!";
        close();
        return false;
    }

    qDebug() << "[✓] База данных успешно инициализирована и открыта.";
    return true;
}

void DatabaseManager::close()
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_isOpen) return;

    {
        QSqlDatabase db = QSqlDatabase::database(m_connectionName);
        if (db.isOpen()) {
            db.close();
        }
    }
    
    QSqlDatabase::removeDatabase(m_connectionName);
    m_isOpen = false;
    qDebug() << "[DatabaseManager] Соединение с БД закрыто.";
}

bool DatabaseManager::isOpen() const
{
    QMutexLocker locker(&m_mutex);
    return m_isOpen;
}

bool DatabaseManager::createTables()
{
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery query(db);

    // 1. Таблица настроек (Settings)
    if (!query.exec("CREATE TABLE IF NOT EXISTS settings ("
                    "key TEXT PRIMARY KEY, "
                    "value TEXT NOT NULL, "
                    "updated_at TEXT DEFAULT CURRENT_TIMESTAMP)")) {
        qWarning() << "[DB] Error creating settings table:" << query.lastError().text();
        return false;
    }

    // 2. Таблица контактов (Contacts)
    if (!query.exec("CREATE TABLE IF NOT EXISTS contacts ("
                    "username TEXT PRIMARY KEY, "
                    "display_name TEXT, "
                    "public_key BLOB, "
                    "key_fingerprint TEXT, "
                    "last_seen TEXT, "
                    "online INTEGER DEFAULT 0, "
                    "last_updated TEXT DEFAULT CURRENT_TIMESTAMP, "
                    "is_verified INTEGER DEFAULT 0, "
                    "trust_level INTEGER DEFAULT 0)")) {
        qWarning() << "[DB] Error creating contacts table:" << query.lastError().text();
        return false;
    }

    // 3. Таблица сообщений (Messages)
    if (!query.exec("CREATE TABLE IF NOT EXISTS messages ("
                    "message_id TEXT PRIMARY KEY, "
                    "chat_with TEXT NOT NULL, "
                    "sender TEXT NOT NULL, "
                    "recipient TEXT NOT NULL, "
                    "encrypted_packet BLOB, "
                    "plaintext TEXT, "
                    "is_encrypted INTEGER DEFAULT 1, "
                    "timestamp TEXT, "
                    "is_read INTEGER DEFAULT 0, "
                    "is_outgoing INTEGER DEFAULT 0, "
                    "protocol_version INTEGER DEFAULT 4, "
                    "encryption_level INTEGER DEFAULT 4)")) {
        qWarning() << "[DB] Error creating messages table:" << query.lastError().text();
        return false;
    }

    // 4. Таблица ключей пользователя (User Keys) - ХРАНИМ ТОЛЬКО ЗАШИФРОВАННЫЕ!
    if (!query.exec("CREATE TABLE IF NOT EXISTS user_keys ("
                    "key_type TEXT PRIMARY KEY, "
                    "encrypted_private_key BLOB NOT NULL, "
                    "public_key BLOB NOT NULL, "
                    "key_fingerprint TEXT NOT NULL, "
                    "is_active INTEGER DEFAULT 1)")) {
        qWarning() << "[DB] Error creating user_keys table:" << query.lastError().text();
        return false;
    }

    // 5. Таблица сессий RPP (RPP Sessions) - ХРАНИМ ТОЛЬКО ЗАШИФРОВАННЫЙ BLOB!
    if (!query.exec("CREATE TABLE IF NOT EXISTS rpp_sessions ("
                    "other_user TEXT PRIMARY KEY, "
                    "encrypted_blob BLOB NOT NULL)")) {
        qWarning() << "[DB] Error creating rpp_sessions table:" << query.lastError().text();
        return false;
    }

    // Создание индексов для ускорения поиска
    query.exec("CREATE INDEX IF NOT EXISTS idx_messages_chat ON messages(chat_with, timestamp)");
    query.exec("CREATE INDEX IF NOT EXISTS idx_messages_unread ON messages(chat_with, is_read)");

    qDebug() << "[✓] Структура таблиц БД создана/проверена.";
    return true;
}

bool DatabaseManager::executeQuery(const QString& queryStr) const
{
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery query(db);
    if (!query.exec(queryStr)) {
        qWarning() << "[DB] Query failed:" << queryStr << "Error:" << query.lastError().text();
        return false;
    }
    return true;
}

// ==================== НАСТРОЙКИ (SETTINGS) ====================

QString DatabaseManager::getSetting(const QString& key) const
{
    QMutexLocker locker(&m_mutex);
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery query(db);
    
    query.prepare("SELECT value FROM settings WHERE key = :key");
    query.bindValue(":key", key);
    
    if (query.exec() && query.next()) {
        return query.value(0).toString();
    }
    return QString();
}

void DatabaseManager::setSetting(const QString& key, const QString& value)
{
    QMutexLocker locker(&m_mutex);
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery query(db);
    
    QString now = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
    
    // Используем INSERT OR REPLACE для простоты (upsert)
    query.prepare("INSERT OR REPLACE INTO settings (key, value, updated_at) VALUES (:key, :val, :time)");
    query.bindValue(":key", key);
    query.bindValue(":val", value);
    query.bindValue(":time", now);
    
    if (!query.exec()) {
        qWarning() << "[DB] Failed to set setting" << key << ":" << query.lastError().text();
    }
}

// ==================== КОНТАКТЫ (CONTACTS) ====================

bool DatabaseManager::saveContact(const ContactInfo& contact)
{
    QMutexLocker locker(&m_mutex);
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery query(db);
    
    QString now = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
    QString lastSeenStr = contact.lastSeen.isValid() ? contact.lastSeen.toString(Qt::ISODate) : now;

    query.prepare("INSERT OR REPLACE INTO contacts "
                  "(username, display_name, public_key, key_fingerprint, online, last_seen, last_updated, is_verified, trust_level) "
                  "VALUES (:user, :disp, :pub, :fp, :onl, :ls, :lu, :ver, :trust)");
    
    query.bindValue(":user", contact.username);
    query.bindValue(":disp", contact.displayName.isEmpty() ? contact.username : contact.displayName);
    query.bindValue(":pub", contact.publicKey); // QByteArray -> BLOB
    query.bindValue(":fp", contact.fingerprint);
    query.bindValue(":onl", contact.isOnline ? 1 : 0);
    query.bindValue(":ls", lastSeenStr);
    query.bindValue(":lu", now);
    query.bindValue(":ver", contact.isVerified ? 1 : 0);
    query.bindValue(":trust", contact.trustLevel);

    if (!query.exec()) {
        qWarning() << "[DB] Failed to save contact" << contact.username << ":" << query.lastError().text();
        return false;
    }
    return true;
}

bool DatabaseManager::getContact(const QString& username, ContactInfo& outContact) const
{
    QMutexLocker locker(&m_mutex);
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery query(db);
    
    query.prepare("SELECT * FROM contacts WHERE username = :user");
    query.bindValue(":user", username);
    
    if (query.exec() && query.next()) {
        outContact.username = query.value("username").toString();
        outContact.displayName = query.value("display_name").toString();
        outContact.publicKey = query.value("public_key").toByteArray();
        outContact.fingerprint = query.value("key_fingerprint").toString();
        outContact.isOnline = query.value("online").toBool();
        outContact.lastSeen = QDateTime::fromString(query.value("last_seen").toString(), Qt::ISODate);
        outContact.isVerified = query.value("is_verified").toBool();
        outContact.trustLevel = query.value("trust_level").toInt();
        return true;
    }
    return false;
}

QList<ContactInfo> DatabaseManager::getContacts() const
{
    QMutexLocker locker(&m_mutex);
    QList<ContactInfo> contacts;
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery query(db);
    
    if (query.exec("SELECT * FROM contacts ORDER BY last_updated DESC")) {
        while (query.next()) {
            ContactInfo c;
            c.username = query.value("username").toString();
            c.displayName = query.value("display_name").toString();
            c.publicKey = query.value("public_key").toByteArray();
            c.fingerprint = query.value("key_fingerprint").toString();
            c.isOnline = query.value("online").toBool();
            c.lastSeen = QDateTime::fromString(query.value("last_seen").toString(), Qt::ISODate);
            c.isVerified = query.value("is_verified").toBool();
            c.trustLevel = query.value("trust_level").toInt();
            contacts.append(c);
        }
    }
    return contacts;
}

bool DatabaseManager::deleteContact(const QString& username)
{
    QMutexLocker locker(&m_mutex);
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery query(db);
    
    query.prepare("DELETE FROM contacts WHERE username = :user");
    query.bindValue(":user", username);
    return query.exec();
}

// ==================== СООБЩЕНИЯ (MESSAGES) ====================

bool DatabaseManager::saveMessage(const MessageInfo& message)
{
    QMutexLocker locker(&m_mutex);
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery query(db);
    
    QString ts = message.timestamp.isValid() ? message.timestamp.toString(Qt::ISODate) 
                                             : QDateTime::currentDateTimeUtc().toString(Qt::ISODate);

    query.prepare("INSERT OR REPLACE INTO messages "
                  "(message_id, chat_with, sender, recipient, encrypted_packet, plaintext, "
                  "is_encrypted, timestamp, is_read, is_outgoing, protocol_version, encryption_level) "
                  "VALUES (:id, :chat, :snd, :rec, :enc, :txt, :isenc, :ts, :rd, :out, :pver, :elvl)");
    
    query.bindValue(":id", message.messageId);
    query.bindValue(":chat", message.chatWith);
    query.bindValue(":snd", message.sender);
    query.bindValue(":rec", message.recipient);
    query.bindValue(":enc", message.encryptedPacket); // BLOB
    query.bindValue(":txt", message.plaintext);
    query.bindValue(":isenc", message.isEncrypted ? 1 : 0);
    query.bindValue(":ts", ts);
    query.bindValue(":rd", message.isRead ? 1 : 0);
    query.bindValue(":out", message.isOutgoing ? 1 : 0);
    query.bindValue(":pver", message.protocolVersion);
    query.bindValue(":elvl", message.encryptionLevel);

    if (!query.exec()) {
        qWarning() << "[DB] Failed to save message" << message.messageId << ":" << query.lastError().text();
        return false;
    }
    
    // Уведомляем UI, если это новое входящее сообщение
    if (!message.isOutgoing && !message.isRead) {
        emit newMessageStored(message);
    }
    
    return true;
}

QList<MessageInfo> DatabaseManager::getChatHistory(const QString& chatWith, int limit) const
{
    QMutexLocker locker(&m_mutex);
    QList<MessageInfo> messages;
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery query(db);
    
    query.prepare("SELECT * FROM messages WHERE chat_with = :chat ORDER BY timestamp ASC LIMIT :lim");
    query.bindValue(":chat", chatWith);
    query.bindValue(":lim", limit);
    
    if (query.exec()) {
        while (query.next()) {
            MessageInfo m;
            m.messageId = query.value("message_id").toString();
            m.chatWith = query.value("chat_with").toString();
            m.sender = query.value("sender").toString();
            m.recipient = query.value("recipient").toString();
            m.encryptedPacket = query.value("encrypted_packet").toByteArray();
            m.plaintext = query.value("plaintext").toString();
            m.isEncrypted = query.value("is_encrypted").toBool();
            m.timestamp = QDateTime::fromString(query.value("timestamp").toString(), Qt::ISODate);
            m.isRead = query.value("is_read").toBool();
            m.isOutgoing = query.value("is_outgoing").toBool();
            m.protocolVersion = query.value("protocol_version").toInt();
            m.encryptionLevel = query.value("encryption_level").toInt();
            messages.append(m);
        }
    }
    return messages;
}

bool DatabaseManager::markMessageRead(const QString& messageId)
{
    QMutexLocker locker(&m_mutex);
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery query(db);
    
    query.prepare("UPDATE messages SET is_read = 1 WHERE message_id = :id");
    query.bindValue(":id", messageId);
    return query.exec();
}

int DatabaseManager::getUnreadCount(const QString& chatWith) const
{
    QMutexLocker locker(&m_mutex);
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery query(db);
    
    query.prepare("SELECT COUNT(*) FROM messages WHERE chat_with = :chat AND is_read = 0 AND is_outgoing = 0");
    query.bindValue(":chat", chatWith);
    
    if (query.exec() && query.next()) {
        return query.value(0).toInt();
    }
    return 0;
}

// ==================== КЛЮЧИ ПОЛЬЗОВАТЕЛЯ (USER KEYS) ====================

bool DatabaseManager::saveUserKey(const QString& keyType, 
                                  const QByteArray& encryptedPrivateKey, 
                                  const QByteArray& publicKey, 
                                  const QString& fingerprint)
{
    QMutexLocker locker(&m_mutex);
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery query(db);
    
    // Сначала деактивируем все старые ключи этого типа
    QSqlQuery deactivate(db);
    deactivate.prepare("UPDATE user_keys SET is_active = 0 WHERE key_type = :type");
    deactivate.bindValue(":type", keyType);
    deactivate.exec();

    // Сохраняем новый ключ
    query.prepare("INSERT OR REPLACE INTO user_keys "
                  "(key_type, encrypted_private_key, public_key, key_fingerprint, is_active) "
                  "VALUES (:type, :priv, :pub, :fp, 1)");
    
    query.bindValue(":type", keyType);
    query.bindValue(":priv", encryptedPrivateKey); // Уже зашифровано KeyManager'ом!
    query.bindValue(":pub", publicKey);
    query.bindValue(":fp", fingerprint);

    if (!query.exec()) {
        qWarning() << "[DB] Failed to save user key:" << query.lastError().text();
        return false;
    }
    return true;
}

bool DatabaseManager::getUserKey(const QString& keyType, 
                                 QByteArray& outEncryptedPrivateKey, 
                                 QByteArray& outPublicKey, 
                                 QString& outFingerprint) const
{
    QMutexLocker locker(&m_mutex);
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery query(db);
    
    query.prepare("SELECT encrypted_private_key, public_key, key_fingerprint "
                  "FROM user_keys WHERE key_type = :type AND is_active = 1 LIMIT 1");
    query.bindValue(":type", keyType);
    
    if (query.exec() && query.next()) {
        outEncryptedPrivateKey = query.value(0).toByteArray();
        outPublicKey = query.value(1).toByteArray();
        outFingerprint = query.value(2).toString();
        return true;
    }
    return false;
}

void DatabaseManager::clearUserKeys()
{
    QMutexLocker locker(&m_mutex);
    executeQuery("DELETE FROM user_keys");
}

// ==================== СЕССИИ RPP (RPP SESSIONS) ====================

bool DatabaseManager::saveRppSessionBlob(const QString& otherUser, const QByteArray& encryptedBlob)
{
    QMutexLocker locker(&m_mutex);
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery query(db);
    
    query.prepare("INSERT OR REPLACE INTO rpp_sessions (other_user, encrypted_blob) VALUES (:user, :blob)");
    query.bindValue(":user", otherUser);
    query.bindValue(":blob", encryptedBlob); // Уже зашифровано KeyManager'ом!

    if (!query.exec()) {
        qWarning() << "[DB] Failed to save RPP session blob:" << query.lastError().text();
        return false;
    }
    return true;
}

bool DatabaseManager::getRppSessionBlob(const QString& otherUser, QByteArray& outEncryptedBlob) const
{
    QMutexLocker locker(&m_mutex);
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery query(db);
    
    query.prepare("SELECT encrypted_blob FROM rpp_sessions WHERE other_user = :user");
    query.bindValue(":user", otherUser);
    
    if (query.exec() && query.next()) {
        outEncryptedBlob = query.value(0).toByteArray();
        return true;
    }
    return false;
}

bool DatabaseManager::deleteRppSession(const QString& otherUser)
{
    QMutexLocker locker(&m_mutex);
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery query(db);
    
    query.prepare("DELETE FROM rpp_sessions WHERE other_user = :user");
    query.bindValue(":user", otherUser);
    return query.exec();
}

void DatabaseManager::clearAllRppSessions()
{
    QMutexLocker locker(&m_mutex);
    executeQuery("DELETE FROM rpp_sessions");
}