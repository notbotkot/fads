#pragma once

#include <QObject>
#include <QMap>
#include <QList>
#include <QMutex>

// Подключаем структуру данных и DatabaseManager
#include "DatabaseManager.h"

/**
 * @brief Класс ContactDAO (Data Access Object) управляет коллекцией контактов.
 * 
 * Реализует паттерн Repository:
 * 1. Кэширует контакты в оперативной памяти (QMap) для мгновенного чтения UI-потоком.
 * 2. Делегирует физическое сохранение в DatabaseManager (SQLite).
 * 3. Испускает Qt-сигналы при любых изменениях, чтобы UI (ContactsList) мог 
 *    автоматически перерисовываться без ручных обновлений.
 * 
 * Потокобезопасен: все операции защищены QMutex.
 */
class ContactDAO : public QObject
{
    Q_OBJECT

public:
    explicit ContactDAO(DatabaseManager* dbManager, QObject *parent = nullptr);
    ~ContactDAO() override;

    // ==================== ЖИЗНЕННЫЙ ЦИКЛ ====================
    
    /// Загрузка всех контактов из БД в оперативную память (кэш)
    void loadFromDatabase();
    
    /// Очистка кэша (например, при выходе из аккаунта)
    void clear();

    // ==================== CRUD ОПЕРАЦИИ ====================
    
    /**
     * @brief Добавление нового контакта или обновление существующего.
     * Сохраняет в БД и испускает сигнал для UI.
     * @return true если контакт был успешно сохранен.
     */
    bool addOrUpdateContact(const ContactInfo& contact);
    
    /**
     * @brief Удаление контакта из памяти и БД.
     * @return true если контакт был найден и удален.
     */
    bool removeContact(const QString& username);
    
    /**
     * @brief Получение контакта по нику (из кэша, очень быстро).
     * @return true если контакт найден.
     */
    bool getContact(const QString& username, ContactInfo& outContact) const;
    
    /**
     * @brief Получение списка всех контактов (отсортированного по алфавиту или статусу).
     * Возвращает копию списка из кэша.
     */
    QList<ContactInfo> getAllContacts() const;
    
    /**
     * @brief Проверка, существует ли контакт в базе.
     */
    bool hasContact(const QString& username) const;

    // ==================== БИЗНЕС-ЛОГИКА ====================
    
    /// Обновление статуса "онлайн" для конкретного контакта
    void updateOnlineStatus(const QString& username, bool isOnline);
    
    /// Обновление публичного ключа и отпечатка (например, после успешного RPP обмена)
    void updatePublicKey(const QString& username, const QByteArray& publicKey, const QString& fingerprint);

signals:
    // ==================== СИГНАЛЫ ДЛЯ UI ====================
    
    /// Новый контакт был добавлен в список
    void contactAdded(const ContactInfo& contact);
    
    /// Данные контакта (статус, имя, ключ) были обновлены
    void contactUpdated(const ContactInfo& contact);
    
    /// Контакт был удален из списка
    void contactRemoved(const QString& username);
    
    /// Весь список контактов был перезагружен или очищен
    void contactsReset();

private:
    // ==================== ВНУТРЕННИЕ МЕТОДЫ ====================
    
    /// Сортировка контактов (например, сначала онлайн, потом по алфавиту)
    void sortContacts();

    // ==================== ЧЛЕНЫ КЛАССА ====================
    
    DatabaseManager* m_db;                      // Указатель на менеджер БД (не владеет)
    QMap<QString, ContactInfo> m_contactsCache; // Кэш контактов в памяти (ключ = username)
    mutable QMutex m_mutex;                     // Мьютекс для потокобезопасности кэша
};