#pragma once

#include <QWidget>
#include <QListWidget>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>

// Forward declarations
class Contact;
class ContactDAO;
class MessageDAO;

/**
 * @brief ContactsList — виджет списка контактов (диалогов) в левой панели.
 * 
 * Архитектурная роль:
 * 1. Отображает список всех контактов с превью последних сообщений.
 * 2. Показывает счетчики непрочитанных сообщений (красные бейджи).
 * 3. Автоматически сортирует контакты (закрепленные сверху, затем по времени).
 * 4. Реактивно обновляется при изменениях в ContactDAO и MessageDAO.
 * 5. Поддерживает фильтрацию по поисковому запросу.
 * 
 * Принцип анонимности: показывает только никнеймы и аватарки, без реальных имен.
 */
class ContactsList : public QWidget
{
    Q_OBJECT

public:
    explicit ContactsList(QWidget *parent = nullptr);
    ~ContactsList() override;

    // ==================== УПРАВЛЕНИЕ СПИСКОМ ====================
    
    /**
     * @brief Загрузка всех контактов из ContactDAO и отрисовка.
     */
    void loadContacts();
    
    /**
     * @brief Очистка списка контактов.
     */
    void clearList();
    
    /**
     * @brief Фильтрация контактов по поисковому запросу.
     * @param searchText Текст для поиска (по никнейму или имени).
     */
    void filterContacts(const QString& searchText);
    
    /**
     * @brief Выделение конкретного контакта в списке.
     * @param username Никнейм контакта для выделения.
     */
    void selectContact(const QString& username);

signals:
    // ==================== СИГНАЛЫ ДЛЯ MAINWINDOW ====================
    
    /**
     * @brief Пользователь кликнул на контакт (открыть чат).
     * @param username Никнейм выбранного контакта.
     */
    void contactSelected(const QString& username);
    
    /**
     * @brief Запрос на добавление нового контакта.
     */
    void addContactRequested();

private slots:
    // ==================== ОБРАБОТКА СИГНАЛОВ CONTACTDAO ====================
    
    /// Новый контакт добавлен
    void onContactAdded(const Contact& contact);
    
    /// Данные контакта обновлены (статус, имя, ключ)
    void onContactUpdated(const Contact& contact);
    
    /// Контакт удален
    void onContactRemoved(const QString& username);
    
    /// Весь список контактов сброшен (перезагрузка)
    void onContactsReset();

    // ==================== ОБРАБОТКА СИГНАЛОВ MESSAGEDAO ====================
    
    /// Изменилось количество непрочитанных сообщений в чате
    void onUnreadCountChanged(const QString& chatWith, int newCount);

    // ==================== ОБРАБОТКА UI СОБЫТИЙ ====================
    
    /// Пользователь кликнул на элемент списка
    void onContactClicked(QListWidgetItem* item);
    
    /// Текст в поиске изменился
    void onSearchTextChanged(const QString& text);
    
    /// Нажата кнопка "Добавить контакт"
    void onAddContactClicked();

private:
    // ==================== ПОСТРОЕНИЕ UI ====================
    
    void setupUI();
    void connectSignals();

    // ==================== ЛОГИКА СПИСКА ====================
    
    /**
     * @brief Создание или обновление виджета контакта в списке.
     * @param contact Модель контакта с данными.
     */
    void updateContactItem(const Contact& contact);
    
    /**
     * @brief Проверка, проходит ли контакт фильтр поиска.
     * @param contact Модель контакта.
     * @return true если контакт соответствует поисковому запросу.
     */
    bool matchesSearchFilter(const Contact& contact) const;
    
    /**
     * @brief Получение модели Contact по никнейму из ContactDAO.
     * @param username Никнейм контакта.
     * @param[out] outContact Структура для заполнения.
     * @return true если контакт найден.
     */
    bool getContactByUsername(const QString& username, Contact& outContact) const;

    // ==================== UI КОМПОНЕНТЫ ====================
    
    QLabel* m_titleLabel;           // Заголовок "Контакты"
    QLineEdit* m_searchEdit;        // Поле поиска
    QListWidget* m_listWidget;      // Список контактов
    QPushButton* m_addContactBtn;   // Кнопка добавления контакта

    // ==================== DAO И СОСТОЯНИЕ ====================
    
    ContactDAO* m_contactDAO;       // Менеджер контактов
    MessageDAO* m_messageDAO;       // Менеджер сообщений (для счетчиков)
    QString m_searchText;           // Текущий поисковый запрос
};