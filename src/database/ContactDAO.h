#pragma once

#include <QObject>
#include <QMap>
#include <QList>
#include <QMutex>
#include <QByteArray>

// Подключаем структуру данных БД (для внутренней конвертации)
#include "DatabaseManager.h"
// Подключаем UI-модель (с которой будет работать весь проект)
#include "../models/Contact.h"

/**
 * @brief Класс ContactDAO (Data Access Object) управляет коллекцией контактов.
 *
 * Архитектурная роль:
 * - СНАРУЖИ работает с моделью Contact (единый язык для всего UI)
 * - ВНУТРИ конвертирует Contact <-> ContactInfo для записи в SQLite
 * - Кэширует контакты в оперативной памяти (QMap) для мгновенного чтения UI-потоком.
 * - Испускает Qt-сигналы при любых изменениях, чтобы UI (ContactsList) мог
 *   автоматически перерисовываться без ручных обновлений.
 * - Потокобезопасен: все операции защищены QMutex.
 *
 * Принцип анонимности сохраняется: только никнеймы и технические данные.
 */
class ContactDAO : public QObject
{
    Q_OBJECT

public:
    explicit ContactDAO(DatabaseManager* dbManager, QObject *parent = nullptr);
    ~ContactDAO() override;

    // ==================== ЖИЗНЕННЫЙ ЦИКЛ ====================
    /**
     * @brief Загрузка всех контактов из БД в оперативную память (кэш).
     * При загрузке происходит конвертация ContactInfo -> Contact.
     */
    void loadFromDatabase();

    /**
     * @brief Очистка кэша (например, при выходе из аккаунта).
     */
    void clear();

    // ==================== CRUD ОПЕРАЦИИ ====================
    /**
     * @brief Добавление нового контакта или обновление существующего.
     * Автоматически конвертирует Contact -> ContactInfo, сохраняет в БД
     * и испускает сигнал для UI.
     * @return true если контакт был успешно сохранен.
     */
    bool addOrUpdateContact(const Contact& contact);

    /**
     * @brief Удаление контакта из памяти и БД.
     * @return true если контакт был найден и удален.
     */
    bool removeContact(const QString& username);

    /**
     * @brief Получение контакта по нику (из кэша, очень быстро).
     * @param outContact Ссылка на объект, в который будет скопирован контакт.
     * @return true если контакт найден в кэше.
     */
    bool getContact(const QString& username, Contact& outContact) const;

    /**
     * @brief Получение списка всех контактов (отсортированного).
     * Возвращает копию списка из кэша (уже в формате UI-модели Contact).
     */
    QList<Contact> getAllContacts() const;

    /**
     * @brief Проверка, существует ли контакт в базе (и в кэше).
     */
    bool hasContact(const QString& username) const;

    // ==================== БИЗНЕС-ЛОГИКА ====================
    /**
     * @brief Обновление статуса "онлайн" для конкретного контакта.
     * Обновляет кэш, БД и испускает сигнал contactUpdated.
     */
    void updateOnlineStatus(const QString& username, bool isOnline);

    /**
     * @brief Обновление публичного ключа и отпечатка (например, после успешного RPP обмена).
     */
    void updatePublicKey(const QString& username, const QByteArray& publicKey, const QString& fingerprint);

signals:
    // ==================== СИГНАЛЫ ДЛЯ UI ====================
    /// Новый контакт был добавлен в список (передается UI-модель Contact)
    void contactAdded(const Contact& contact);
    
    /// Данные контакта (статус, имя, ключ, счетчик непрочитанных) были обновлены
    void contactUpdated(const Contact& contact);
    
    /// Контакт был удален из списка
    void contactRemoved(const QString& username);
    
    /// Весь список контактов был перезагружен или очищен
    void contactsReset();

private:
    // ==================== ВНУТРЕННИЕ КОНВЕРТЕРЫ ====================
    /**
     * @brief Конвертер: Contact (UI-модель) -> ContactInfo (БД-структура).
     */
    static ContactInfo toContactInfo(const Contact& contact);

    /**
     * @brief Конвертер: ContactInfo (БД-структура) -> Contact (UI-модель).
     */
    static Contact toContact(const ContactInfo& info);

    // ==================== ВНУТРЕННИЕ МЕТОДЫ ====================
    /// Сортировка контактов в кэше (например, сначала онлайн, потом по алфавиту)
    void sortContacts();

    // ==================== ЧЛЕНЫ КЛАССА ====================
    DatabaseManager* m_db;                  ///< Указатель на менеджер БД (не владеет)
    
    /// Кэш контактов в памяти (ключ = username). 
    /// ВАЖНО: Теперь храним сразу UI-модель Contact для мгновенной отдачи в UI.
    QMap<QString, Contact> m_contactsCache; 
    
    mutable QMutex m_mutex;                 ///< Мьютекс для потокобезопасности кэша
};