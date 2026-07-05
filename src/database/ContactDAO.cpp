#include "ContactDAO.h"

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

// ==================== ЖИЗНЕННЫЙ ЦИКЛ ====================

void ContactDAO::loadFromDatabase()
{
    if (!m_db) return;

    qDebug() << "[ContactDAO] Загрузка контактов из БД в кэш...";
    
    {
        QMutexLocker locker(&m_mutex);
        m_contactsCache.clear();
        
        QList<ContactInfo> dbContacts = m_db->getContacts();
        for (const auto& contact : dbContacts) {
            m_contactsCache.insert(contact.username, contact);
        }
    } // Мьютекс освобождается здесь, ДО испускания сигнала
    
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

bool ContactDAO::addOrUpdateContact(const ContactInfo& contact)
{
    if (!m_db) return false;

    bool isNew = false;
    {
        QMutexLocker locker(&m_mutex);
        isNew = !m_contactsCache.contains(contact.username);
        
        // Сохраняем в БД
        if (!m_db->saveContact(contact)) {
            qWarning() << "[ContactDAO] Ошибка сохранения контакта в БД:" << contact.username;
            return false;
        }
        
        // Обновляем кэш
        m_contactsCache.insert(contact.username, contact);
    } // Освобождаем мьютекс перед emit

    // Уведомляем UI
    if (isNew) {
        qDebug() << "[ContactDAO] Добавлен новый контакт:" << contact.username;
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

        // Удаляем из БД
        if (!m_db->deleteContact(username)) {
            qWarning() << "[ContactDAO] Ошибка удаления контакта из БД:" << username;
            return false;
        }
        
        // Удаляем из кэша
        m_contactsCache.remove(username);
    } // Освобождаем мьютекс перед emit

    qDebug() << "[ContactDAO] Удален контакт:" << username;
    emit contactRemoved(username);
    
    return true;
}

bool ContactDAO::getContact(const QString& username, ContactInfo& outContact) const
{
    QMutexLocker locker(&m_mutex);
    
    auto it = m_contactsCache.find(username);
    if (it != m_contactsCache.end()) {
        outContact = it.value();
        return true;
    }
    return false;
}

QList<ContactInfo> ContactDAO::getAllContacts() const
{
    QList<ContactInfo> result;
    
    {
        QMutexLocker locker(&m_mutex);
        result = m_contactsCache.values();
    } // Освобождаем мьютекс, чтобы не блокировать UI во время сортировки

    // Сортируем контакты для удобного отображения в UI
    // Правила сортировки:
    // 1. Сначала те, кто "Онлайн" (isOnline = true)
    // 2. Затем по дате последней активности (убывание)
    // 3. В конце по алфавиту (username)
    std::sort(result.begin(), result.end(), [](const ContactInfo& a, const ContactInfo& b) {
        if (a.isOnline != b.isOnline) {
            return a.isOnline > b.isOnline; // Онлайн первыми
        }
        if (a.lastSeen.isValid() && b.lastSeen.isValid() && a.lastSeen != b.lastSeen) {
            return a.lastSeen > b.lastSeen; // Недавние первыми
        }
        return a.username < b.username; // Алфавит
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

    ContactInfo updatedContact;
    bool found = false;

    {
        QMutexLocker locker(&m_mutex);
        auto it = m_contactsCache.find(username);
        if (it == m_contactsCache.end()) {
            return; // Контакт не найден в кэше
        }

        // Обновляем статус в кэше
        it->isOnline = isOnline;
        if (isOnline) {
            it->lastSeen = QDateTime::currentDateTimeUtc();
        }
        
        // Синхронизируем с БД
        m_db->saveContact(it.value());
        
        // Копируем данные для сигнала
        updatedContact = it.value();
        found = true;
    } // Освобождаем мьютекс

    if (found) {
        // qDebug() << "[ContactDAO] Статус" << username << "изменен на" << (isOnline ? "Online" : "Offline");
        emit contactUpdated(updatedContact);
    }
}

void ContactDAO::updatePublicKey(const QString& username, const QByteArray& publicKey, const QString& fingerprint)
{
    if (!m_db) return;

    ContactInfo updatedContact;
    bool found = false;

    {
        QMutexLocker locker(&m_mutex);
        auto it = m_contactsCache.find(username);
        if (it == m_contactsCache.end()) {
            return; 
        }

        // Обновляем ключи в кэше
        it->publicKey = publicKey;
        it->fingerprint = fingerprint;
        it->isVerified = true; // Если мы успешно получили и сохранили ключ, считаем его проверенным
        
        // Синхронизируем с БД
        m_db->saveContact(it.value());
        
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
    // Этот метод оставлен для совместимости с заголовочным файлом.
    // Фактическая сортировка происходит внутри getAllContacts(), 
    // так как QMap всегда отсортирован по ключу (username), 
    // и мы не можем изменить его внутренний порядок.
    // Вместо этого мы сортируем временный QList при выдаче наружу.
}