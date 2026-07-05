#include "ContactDAO.h"
#include "../models/Contact.h" // Подключаем модель Contact
#include <QMutexLocker>
#include <QDateTime>
#include <QDebug>
#include <algorithm> // Для std::sort

// ==================== КОНСТРУКТОР / ДЕСТРУКТОР ====================
ContactDAO::ContactDAO(DatabaseManager* dbManager, QObject *parent)
    : QObject(parent), m_db(dbManager)
{
    if (!m_db) {
        qCritical() << "[ContactDAO] КРИТИЧЕСКАЯ ОШИБКА: DatabaseManager не передан!";
    }
    qDebug() << "[ContactDAO] Инициализирован.";
}

ContactDAO::~ContactDAO()
{
    clear();
}

// ==================== ВНУТРЕННИЕ КОНВЕРТЕРЫ ====================

ContactInfo ContactDAO::toContactInfo(const Contact& contact)
{
    ContactInfo info;
    // Маппим ТОЛЬКО те поля, которые реально есть в ContactInfo (структуре БД)
    info.username = contact.username();
    info.displayName = contact.displayName();
    info.isOnline = contact.isOnline();
    
    // В UI-модели Contact нет ключей, поэтому в БД-структуру пишем дефолтные значения
    info.publicKey = QByteArray(); 
    info.fingerprint = "";
    info.isVerified = false;
    
    info.lastSeen = QDateTime::currentDateTimeUtc();
    
    // ВАЖНО: unreadCount и lastMessage НЕ маппим в БД, они вычисляемые!
    return info;
}

Contact ContactDAO::toContact(const ContactInfo& info)
{
    Contact contact;
    // Маппим ТОЛЬКО базовые поля UI-модели
    contact.setUsername(info.username);
    contact.setDisplayName(info.displayName);
    contact.setIsOnline(info.isOnline);
    
    // Счетчик непрочитанных и превью сообщения подтянутся из MessageDAO отдельно
    contact.setUnreadCount(0); 
    contact.setLastMessagePreview("");
    
    // setLastMessageTime УДАЛЕН, так как у UI-модели Contact нет такого сеттера!
    
    return contact;
}

// ==================== ЖИЗНЕННЫЙ ЦИКЛ ====================

void ContactDAO::loadFromDatabase()
{
    if (!m_db) return;
    qDebug() << "[ContactDAO] Загрузка контактов из БД в кэш...";
    {
        QMutexLocker locker(&m_mutex);
        m_contactsCache.clear();
        QList<ContactInfo> dbContacts = m_db->getContacts();
        for (const auto& dbContact : dbContacts) {
            Contact uiContact = toContact(dbContact);
            m_contactsCache.insert(uiContact.username(), uiContact);
        }
    } 
    qDebug() << "[✓] Загружено контактов:" << m_contactsCache.size();
    emit contactsReset();
}

void ContactDAO::clear()
{
    {
        QMutexLocker locker(&m_mutex);
        m_contactsCache.clear();
    }
    qDebug() << "[ContactDAO] Кэш контактов очищен.";
    emit contactsReset();
}

// ==================== CRUD ОПЕРАЦИИ ====================

bool ContactDAO::addOrUpdateContact(const Contact& contact)
{
    if (!m_db) return false;
    const QString username = contact.username();
    bool isNew = false;

    {
        QMutexLocker locker(&m_mutex);
        isNew = !m_contactsCache.contains(username);
        
        ContactInfo dbContact = toContactInfo(contact);
        if (!m_db->saveContact(dbContact)) {
            qWarning() << "[ContactDAO] Ошибка сохранения в БД:" << username;
            return false;
        }
        m_contactsCache.insert(username, contact);
    } 

    if (isNew) {
        qDebug() << "[ContactDAO] Добавлен новый контакт:" << username;
        emit contactAdded(contact);
    } else {
        emit contactUpdated(contact);
    }
    return true;
}

bool ContactDAO::removeContact(const QString& username)
{
    if (!m_db) return false;
    bool existed = false;
    {
        QMutexLocker locker(&m_mutex);
        existed = m_contactsCache.contains(username);
        if (!existed) return false;
        if (!m_db->deleteContact(username)) return false;
        m_contactsCache.remove(username);
    } 
    qDebug() << "[ContactDAO] Удален контакт:" << username;
    emit contactRemoved(username);
    return true;
}

bool ContactDAO::getContact(const QString& username, Contact& outContact) const
{
    QMutexLocker locker(&m_mutex);
    auto it = m_contactsCache.find(username);
    if (it != m_contactsCache.end()) {
        outContact = it.value(); 
        return true;
    }
    return false;
}

QList<Contact> ContactDAO::getAllContacts() const
{
    QList<Contact> result;
    {
        QMutexLocker locker(&m_mutex);
        result = m_contactsCache.values(); 
    } 
    
    std::sort(result.begin(), result.end(), [](const Contact& a, const Contact& b) {
        if (a.isOnline() != b.isOnline()) return a.isOnline() > b.isOnline();
        return a.username() < b.username(); 
    });
    return result;
}

bool ContactDAO::hasContact(const QString& username) const
{
    QMutexLocker locker(&m_mutex);
    return m_contactsCache.contains(username);
}

// ==================== БИЗНЕС-ЛОГИКА ====================

void ContactDAO::updateOnlineStatus(const QString& username, bool isOnline)
{
    if (!m_db) return;
    Contact updatedContact;
    bool found = false;
    {
        QMutexLocker locker(&m_mutex);
        auto it = m_contactsCache.find(username);
        if (it == m_contactsCache.end()) return;
        
        it->setIsOnline(isOnline);
        m_db->saveContact(toContactInfo(it.value()));
        updatedContact = it.value();
        found = true;
    } 
    if (found) emit contactUpdated(updatedContact);
}

void ContactDAO::updatePublicKey(const QString& username, const QByteArray& publicKey, const QString& fingerprint)
{
    if (!m_db) return;
    Contact updatedContact;
    bool found = false;
    {
        QMutexLocker locker(&m_mutex);
        auto it = m_contactsCache.find(username);
        if (it == m_contactsCache.end()) return;
        
        // В UI-модели Contact нет полей для ключей, но мы обновляем их в БД
        ContactInfo dbInfo = toContactInfo(it.value());
        dbInfo.publicKey = publicKey;
        dbInfo.fingerprint = fingerprint;
        dbInfo.isVerified = true;
        m_db->saveContact(dbInfo);
        
        updatedContact = it.value();
        found = true;
    }
    if (found) {
        qDebug() << "[ContactDAO] Обновлен публичный ключ для" << username;
        emit contactUpdated(updatedContact);
    }
}

// ==================== ВНУТРЕННИЕ МЕТОДЫ ====================

void ContactDAO::sortContacts()
{
    // Сортировка происходит внутри getAllContacts()
}