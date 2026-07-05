#include "MainWindow.h"
#include "core/Application.h"
#include "core/Config.h"
#include "auth/AuthManager.h"
#include "network/NetworkManager.h"
#include "database/ContactDAO.h"
#include "database/MessageDAO.h"
#include "ui/LoginWindow.h"
#include "ui/RegisterWindow.h"
#include "ui/ChatWindow.h"
#include "ui/ContactsList.h"
#include "ui/SettingsDialog.h"
#include "ui/ProfileWidget.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QSplitter>
#include <QStackedWidget>
#include <QLabel>
#include <QPushButton>
#include <QLineEdit>
#include <QCloseEvent>
#include <QDebug>
#include <QMessageBox>

// ==================== КОНСТРУКТОР / ДЕСТРУКТОР ====================
MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent),
      m_isLoggedIn(false)
{
    qDebug() << "[MainWindow] Создание главного окна...";
}

MainWindow::~MainWindow()
{
    qDebug() << "[MainWindow] Уничтожение главного окна.";
}

// ==================== ИНИЦИАЛИЗАЦИЯ ====================
void MainWindow::initialize()
{
    qDebug() << "[MainWindow] Инициализация UI...";

    // Устанавливаем заголовок и минимальный размер
    setWindowTitle(tr("RUPIE Messenger | RPP Encrypted"));
    setMinimumSize(900, 600);
    resize(1100, 750);

    // Создаем центральный виджет
    QWidget* centralWidget = new QWidget(this);
    setCentralWidget(centralWidget);

    QVBoxLayout* mainLayout = new QVBoxLayout(centralWidget);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);

    // 1. Верхняя панель
    setupTopBar();
    mainLayout->addWidget(m_topBar);

    // 2. Основной разделитель (Sidebar + Main Area)
    m_mainSplitter = new QSplitter(Qt::Horizontal, this);
    m_mainSplitter->setHandleWidth(1);
    m_mainSplitter->setChildrenCollapsible(false);

    // Левая панель (Sidebar)
    setupSidebar();
    m_mainSplitter->addWidget(m_sidebar);

    // Правая панель (Stacked Area)
    setupMainArea();
    m_mainSplitter->addWidget(m_stackedWidget);

    // Устанавливаем начальные размеры (30% для sidebar, 70% для main area)
    m_mainSplitter->setSizes({330, 770});
    mainLayout->addWidget(m_mainSplitter);

    // 3. Подключаем сигналы от ядра
    connectCoreSignals();

    // 4. Подключаем сигналы между виджетами
    connectWidgetSignals();

    // 5. Показываем страницу входа (по умолчанию)
    showLoginPage();

    qDebug() << "[MainWindow] UI инициализирован.";
}

// ==================== ПОСТРОЕНИЕ UI КОМПОНЕНТОВ ====================
void MainWindow::setupTopBar()
{
    m_topBar = new QWidget(this);
    m_topBar->setFixedHeight(60);
    m_topBar->setStyleSheet("background-color: #252525; border-bottom: 1px solid #3d3d3d;");

    QHBoxLayout* topLayout = new QHBoxLayout(m_topBar);
    topLayout->setContentsMargins(10, 0, 10, 0);
    topLayout->setSpacing(10);

    // Profile Widget (реальный виджет)
    m_profileWidget = new ProfileWidget(m_topBar);
    topLayout->addWidget(m_profileWidget);
    topLayout->addStretch();

    // Search Bar
    m_searchBar = new QLineEdit(m_topBar);
    m_searchBar->setPlaceholderText(tr(" Search contacts..."));
    m_searchBar->setFixedWidth(250);
    connect(m_searchBar, &QLineEdit::textChanged, this, &MainWindow::onSearchTextChanged);
    topLayout->addWidget(m_searchBar);

    // Connection Indicator
    m_connectionIndicator = new QLabel("●", m_topBar);
    m_connectionIndicator->setStyleSheet("color: #888888; font-size: 20px;");
    m_connectionIndicator->setToolTip(tr("Disconnected from server"));
    topLayout->addWidget(m_connectionIndicator);

    // Settings Button
    m_settingsBtn = new QPushButton("⚙", m_topBar);
    m_settingsBtn->setFixedSize(36, 36);
    m_settingsBtn->setToolTip(tr("Settings"));
    connect(m_settingsBtn, &QPushButton::clicked, this, &MainWindow::onSettingsClicked);
    topLayout->addWidget(m_settingsBtn);

    // Logout Button
    m_logoutBtn = new QPushButton(tr("Logout"), m_topBar);
    m_logoutBtn->setFixedHeight(36);
    m_logoutBtn->setEnabled(false); // Отключена до входа
    connect(m_logoutBtn, &QPushButton::clicked, this, &MainWindow::onLogoutClicked);
    topLayout->addWidget(m_logoutBtn);
}

void MainWindow::setupSidebar()
{
    m_sidebar = new QWidget(this);
    m_sidebar->setMinimumWidth(280);
    m_sidebar->setMaximumWidth(400);
    m_sidebar->setStyleSheet("background-color: #252525;");

    QVBoxLayout* sidebarLayout = new QVBoxLayout(m_sidebar);
    sidebarLayout->setContentsMargins(0, 0, 0, 0);
    sidebarLayout->setSpacing(0);

    // Contacts List (реальный виджет)
    m_contactsList = new ContactsList(m_sidebar);
    sidebarLayout->addWidget(m_contactsList, 1);
}

void MainWindow::setupMainArea()
{
    m_stackedWidget = new QStackedWidget(this);

    // 1. Login Page (реальный виджет)
    m_loginPage = new LoginWindow();
    m_stackedWidget->addWidget(m_loginPage);

    // 2. Register Page (реальный виджет)
    m_registerPage = new RegisterWindow();
    m_stackedWidget->addWidget(m_registerPage);

    // 3. Welcome Page
    m_welcomePage = new QWidget();
    QVBoxLayout* welcomeLayout = new QVBoxLayout(m_welcomePage);
    QLabel* welcomeLabel = new QLabel(tr("Welcome to RUPIE Messenger!\nSelect a contact on the left to start chatting."));
    welcomeLabel->setAlignment(Qt::AlignCenter);
    welcomeLabel->setStyleSheet("font-size: 16px; color: #aaaaaa;");
    welcomeLabel->setWordWrap(true);
    welcomeLayout->addWidget(welcomeLabel);
    m_stackedWidget->addWidget(m_welcomePage);

    // 4. Chat Page (реальный виджет)
    m_chatPage = new ChatWindow();
    m_stackedWidget->addWidget(m_chatPage);

    // SettingsDialog и EncryptionSettings — модальные диалоги, создаются по требованию
    m_settingsDialog = nullptr;
}

// ==================== ПОДКЛЮЧЕНИЕ СИГНАЛОВ ====================
void MainWindow::connectCoreSignals()
{
    Application& app = Application::instance();
    connect(&app, &Application::userLoggedIn, this, &MainWindow::onUserLoggedIn);
    connect(&app, &Application::userLoggedOut, this, &MainWindow::onUserLoggedOut);
    connect(&app, &Application::connectionStateChanged, this, &MainWindow::onConnectionStateChanged);

    // Подключаем сигналы от MessageDAO
    MessageDAO* msgDAO = app.messageDAO();
    if (msgDAO) {
        connect(msgDAO, &MessageDAO::newMessageReceived, this, &MainWindow::onNewMessageReceived);
        connect(msgDAO, &MessageDAO::unreadCountChanged, this, &MainWindow::onUnreadCountChanged);
    }

    // Внутренние сигналы
    connect(this, &MainWindow::chatRequested, this, &MainWindow::openChat);
}

void MainWindow::connectWidgetSignals()
{
    // LoginWindow
    connect(m_loginPage, &LoginWindow::loginSuccessful,
            this, &MainWindow::onLoginSuccessful);
    connect(m_loginPage, &LoginWindow::registrationSuccessful,
            this, &MainWindow::onRegistrationSuccessful);
    // Если в LoginWindow есть сигнал запроса регистрации, подключаем его сюда:
    // connect(m_loginPage, &LoginWindow::registerRequested, this, &MainWindow::onRegisterRequested);

    // RegisterWindow
    connect(m_registerPage, &RegisterWindow::registrationSuccessful,
            this, &MainWindow::onRegistrationSuccessful);
    connect(m_registerPage, &RegisterWindow::backToLoginRequested,
            this, &MainWindow::onBackToLoginRequested);

    // ContactsList
    connect(m_contactsList, &ContactsList::contactSelected,
            this, &MainWindow::onContactSelected);
    connect(m_contactsList, &ContactsList::addContactRequested,
            this, &MainWindow::onAddContactClicked);

    // ChatWindow
    connect(m_chatPage, &ChatWindow::contactInfoRequested,
            this, &MainWindow::contactInfoRequested);
    connect(m_chatPage, &ChatWindow::messageInfoRequested,
            this, &MainWindow::messageInfoRequested);

    // ProfileWidget
    connect(m_profileWidget, &ProfileWidget::editProfileRequested,
            this, &MainWindow::onEditProfileRequested);
}

// ==================== УПРАВЛЕНИЕ СТРАНИЦАМИ ====================
void MainWindow::showLoginPage()
{
    qDebug() << "[MainWindow] Показ страницы входа.";
    m_stackedWidget->setCurrentWidget(m_loginPage);
    m_isLoggedIn = false;
    m_logoutBtn->setEnabled(false);
    m_sidebar->setEnabled(false); // Блокируем sidebar до входа
}

void MainWindow::showRegisterPage()
{
    qDebug() << "[MainWindow] Показ страницы регистрации.";
    m_stackedWidget->setCurrentWidget(m_registerPage);
}

void MainWindow::showMainPage()
{
    qDebug() << "[MainWindow] Показ главной страницы.";
    m_stackedWidget->setCurrentWidget(m_welcomePage);
    m_isLoggedIn = true;
    m_logoutBtn->setEnabled(true);
    m_sidebar->setEnabled(true); // Разблокируем sidebar после входа

    // Обновляем профиль
    updateProfileWidget();
}

void MainWindow::openChat(const QString& contactUsername)
{
    qDebug() << "[MainWindow] Открытие чата с" << contactUsername;
    m_currentChatUser = contactUsername;

    // Переключаем на Chat Page
    m_stackedWidget->setCurrentWidget(m_chatPage);

    // Открываем чат с контактом
    m_chatPage->openChat(contactUsername);

    // Выделяем контакт в списке
    m_contactsList->selectContact(contactUsername);
}

void MainWindow::showSettings()
{
    qDebug() << "[MainWindow] Показ настроек.";
    if (!m_settingsDialog) {
        m_settingsDialog = new SettingsDialog(this);
        connect(m_settingsDialog, &SettingsDialog::logoutRequested,
                this, &MainWindow::onLogoutRequested);
        connect(m_settingsDialog, &SettingsDialog::settingsChanged,
                this, &MainWindow::onSettingsChanged);
        connect(m_settingsDialog, &SettingsDialog::languageChanged,
                this, &MainWindow::onLanguageChanged);
    }
    m_settingsDialog->exec();
}

// ==================== ОБРАБОТКА СИГНАЛОВ ЯДРА ====================
void MainWindow::onUserLoggedIn(const QString& nickname)
{
    qDebug() << "[MainWindow] Пользователь вошел:" << nickname;
    showMainPage();
}

void MainWindow::onUserLoggedOut()
{
    qDebug() << "[MainWindow] Пользователь вышел.";
    showLoginPage();
}

void MainWindow::onConnectionStateChanged(bool isConnected)
{
    updateConnectionIndicator(isConnected);
}

void MainWindow::onNewMessageReceived(const Message& message)
{
    qDebug() << "[MainWindow] Получено новое сообщение от" << message.sender();
    // Если это сообщение для текущего открытого чата, ChatWindow сам обработает через сигнал
    // Здесь можно добавить логику для показа уведомлений (toast)
}

void MainWindow::onUnreadCountChanged(const QString& chatWith, int newCount)
{
    qDebug() << "[MainWindow] Изменился счетчик непрочитанных для" << chatWith << ":" << newCount;
    // ContactsList сам обновится через сигнал от MessageDAO
}

// ==================== ОБРАБОТКА UI СОБЫТИЙ ====================
void MainWindow::onSearchTextChanged(const QString& text)
{
    // Передаем текст поиска в ContactsList
    m_contactsList->filterContacts(text);
}

void MainWindow::onSettingsClicked()
{
    showSettings();
}

void MainWindow::onLogoutClicked()
{
    int reply = QMessageBox::question(this, tr("Logout"),
                                      tr("Are you sure you want to logout?\nAll sessions and keys will be deleted."),
                                      QMessageBox::Yes | QMessageBox::No);
    if (reply == QMessageBox::Yes) {
        Application::instance().auth()->logout();
    }
}

void MainWindow::onAddContactClicked()
{
    QMessageBox::information(this, tr("Add Contact"),
                             tr("Add contact feature will be implemented later."));
}

// ==================== ОБРАБОТКА СИГНАЛОВ ОТ ДОЧЕРНИХ ВИДЖЕТОВ ====================
void MainWindow::onContactSelected(const QString& username)
{
    emit chatRequested(username);
}

void MainWindow::onLoginSuccessful(const QString& username)
{
    qDebug() << "[MainWindow] Вход успешен:" << username;
    // Application сам испустит userLoggedIn, который вызовет showMainPage
}

void MainWindow::onRegistrationSuccessful(const QString& username)
{
    qDebug() << "[MainWindow] Регистрация успешна:" << username;
    // Переключаемся на страницу входа
    showLoginPage();
}

void MainWindow::onBackToLoginRequested()
{
    showLoginPage();
}

// 🎯 ВОТ ОНО! ТОТ САМЫЙ ОТСУТСТВУЮЩИЙ СЛОТ, КОТОРЫЙ ТРЕБОВАЛСЯ ЛИНКОВЩИКУ!
void MainWindow::onRegisterRequested()
{
    qDebug() << "[MainWindow] Запрошен переход к окну регистрации.";
    showRegisterPage();
}

void MainWindow::onEditProfileRequested()
{
    QMessageBox::information(this, tr("Edit Profile"),
                             tr("Profile editing feature will be implemented later."));
}

void MainWindow::onLogoutRequested()
{
    onLogoutClicked();
}

void MainWindow::onSettingsChanged()
{
    qDebug() << "[MainWindow] Настройки изменены.";
    // Можно обновить UI, если нужно
    updateProfileWidget();
}

void MainWindow::onLanguageChanged(const QString& languageCode)
{
    qDebug() << "[MainWindow] Язык изменен на:" << languageCode;
    // Перезагрузка переводов
    // В реальном приложении здесь нужно перезагрузить QTranslator
    // и обновить все тексты в UI
}

// ==================== ВСПОМОГАТЕЛЬНЫЕ МЕТОДЫ ====================
void MainWindow::updateConnectionIndicator(bool isConnected)
{
    if (isConnected) {
        m_connectionIndicator->setStyleSheet("color: #4caf50; font-size: 20px;");
        m_connectionIndicator->setToolTip(tr("Connected to server"));
    } else {
        m_connectionIndicator->setStyleSheet("color: #f44336; font-size: 20px;");
        m_connectionIndicator->setToolTip(tr("Disconnected from server"));
    }
}

void MainWindow::updateProfileWidget()
{
    QString nickname = Application::instance().currentNickname();
    m_profileWidget->setNickname(nickname);
    m_profileWidget->setIsOnline(true);

    // Получаем уровень шифрования из Config
    Config& config = Config::instance();
    m_profileWidget->setEncryptionLevel(config.encryptionLevel());
}

// ==================== СОБЫТИЯ ОКНА ====================
void MainWindow::closeEvent(QCloseEvent *event)
{
    qDebug() << "[MainWindow] Закрытие окна.";
    // Здесь можно реализовать сворачивание в трей вместо закрытия
    // event->ignore();
    // hide();
    event->accept();
}