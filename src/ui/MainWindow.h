#pragma once

#include <QMainWindow>
#include <QStackedWidget>
#include <QSplitter>
#include <QLabel>
#include <QPushButton>
#include <QLineEdit>

// ==================== ИНКЛЮДЫ ДЛЯ ТИПОВ, ИСПОЛЬЗУЕМЫХ В СЛОТАХ ====================
#include "models/Message.h"
#include "auth/AuthManager.h"
#include "core/Config.h"

// ==================== FORWARD DECLARATIONS ====================
class LoginWindow;
class RegisterWindow;
class ContactsList;
class ChatWindow;
class SettingsDialog;
class EncryptionSettings;
class ProfileWidget;

/**
 * @brief MainWindow — главный контейнер интерфейса RUPIE Messenger.
 *
 * Архитектура UI:
 * QSplitter разделяет экран на левую (контакты) и правую (чат/настройки) части.
 * QStackedWidget управляет переключением между экранами (Login, Register, Welcome, Chat).
 *
 * Принцип анонимности: UI слой не работает с паролями или ключами напрямую,
 * он только отправляет запросы в Application и слушает его сигналы.
 *
 * Реактивность: Автоматическое обновление счетчиков непрочитанных,
 * индикатора сети и списка контактов при изменении состояния в ядре.
 */
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    /// Инициализация UI, создание виджетов и связывание сигналов
    void initialize();

    // ==================== УПРАВЛЕНИЕ СТРАНИЦАМИ ====================
    /// Показать экран входа
    void showLoginPage();
    /// Показать экран регистрации
    void showRegisterPage();
    /// Показать главный экран (список контактов и приветствие)
    void showMainPage();
    /// Открыть чат с конкретным контактом
    void openChat(const QString& contactUsername);
    /// Показать диалог настроек
    void showSettings();
    /// Показать расширенные настройки шифрования
    void showEncryptionSettings();

signals:
    // ==================== ВНУТРЕННИЕ СИГНАЛЫ (ДЛЯ СВЯЗИ ПОДВИЖЕТОВ) ====================
    /// Запрос на открытие чата (используется ContactsList -> MainWindow)
    void chatRequested(const QString& username);
    /// Запрос на добавление нового контакта
    void addContactRequested();
    /// Запрос на показ информации о контакте
    void contactInfoRequested(const QString& username);
    /// Запрос на показ информации о сообщении
    void messageInfoRequested(const QString& messageId);

private slots:
    // ==================== ОБРАБОТКА СИГНАЛОВ ЯДРА (APPLICATION) ====================
    /// Пользователь успешно вошел в систему
    void onUserLoggedIn(const QString& nickname);
    /// Пользователь вышел из системы
    void onUserLoggedOut();
    /// Изменился статус подключения к серверу
    void onConnectionStateChanged(bool isConnected);
    /// Получено новое сообщение (для обновления счетчиков или показа уведомления)
    void onNewMessageReceived(const Message& message);
    /// Изменилось количество непрочитанных сообщений в чате
    void onUnreadCountChanged(const QString& chatWith, int newCount);

    // ==================== ОБРАБОТКА UI СОБЫТИЙ ====================
    /// Текст в поиске изменился (фильтрация контактов)
    void onSearchTextChanged(const QString& text);
    /// Нажата кнопка "Настройки"
    void onSettingsClicked();
    /// Нажата кнопка "Выйти"
    void onLogoutClicked();
    /// Нажата кнопка "Добавить контакт"
    void onAddContactClicked();

    // ==================== ОБРАБОТКА СИГНАЛОВ ОТ ДОЧЕРНИХ ВИДЖЕТОВ ====================
    /// Контакт выбран в списке (открыть чат)
    void onContactSelected(const QString& username);
    /// Вход успешен (от LoginWindow)
    void onLoginSuccessful(const QString& username);
    /// Регистрация успешна (от RegisterWindow)
    void onRegistrationSuccessful(const QString& username);
    /// Запрошен переход к регистрации (от LoginWindow)
    void onRegisterRequested();
    /// Запрошен переход к входу (от RegisterWindow)
    void onBackToLoginRequested();
    /// Запрошено редактирование профиля (от ProfileWidget)
    void onEditProfileRequested();
    /// Запрошен выход из аккаунта (от SettingsDialog)
    void onLogoutRequested();
    /// Настройки изменены (от SettingsDialog или EncryptionSettings)
    void onSettingsChanged();
    /// Язык интерфейса изменен (от SettingsDialog)
    void onLanguageChanged(const QString& languageCode);

protected:
    /// Событие закрытия окна (безопасное завершение или сворачивание в трей)
    void closeEvent(QCloseEvent *event) override;

private:
    // ==================== ПОСТРОЕНИЕ UI ====================
    void setupTopBar();
    void setupSidebar();
    void setupMainArea();
    void connectCoreSignals();
    void connectWidgetSignals();
    void updateConnectionIndicator(bool isConnected);
    void updateProfileWidget();

    // ==================== UI КОМПОНЕНТЫ ====================
    // --- Верхняя панель ---
    QWidget* m_topBar = nullptr;
    ProfileWidget* m_profileWidget = nullptr;       // Анонимный аватар и никнейм текущего юзера
    QLineEdit* m_searchBar = nullptr;               // Поиск по контактам
    QLabel* m_connectionIndicator = nullptr;        // Индикатор сети (зеленая/красная точка)
    QPushButton* m_settingsBtn = nullptr;           // Кнопка настроек
    QPushButton* m_logoutBtn = nullptr;             // Кнопка выхода

    // --- Основной Layout ---
    QSplitter* m_mainSplitter = nullptr;            // Разделитель между списком и чатом

    // --- Левая панель (Sidebar) ---
    QWidget* m_sidebar = nullptr;
    ContactsList* m_contactsList = nullptr;         // Список диалогов
    QPushButton* m_addContactBtn = nullptr;         // Кнопка добавления контакта

    // --- Правая панель (Stacked Area) ---
    QStackedWidget* m_stackedWidget = nullptr;      // Контейнер для переключения страниц
    // Страницы
    LoginWindow* m_loginPage = nullptr;             // Экран входа
    RegisterWindow* m_registerPage = nullptr;       // Экран регистрации
    QWidget* m_welcomePage = nullptr;               // Экран приветствия (когда чат не выбран)
    ChatWindow* m_chatPage = nullptr;               // Окно чата с контактом
    SettingsDialog* m_settingsDialog = nullptr;     // Диалог настроек (модальный)
    EncryptionSettings* m_encryptionSettings = nullptr; // Расширенные настройки шифрования

    // ==================== СОСТОЯНИЕ ====================
    QString m_currentChatUser;                      // Никнейм контакта, с которым открыт чат
    bool m_isLoggedIn = false;                      // Флаг авторизации
};