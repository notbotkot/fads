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
#include <QApplication>

// ==================== КОНСТРУКТОР / ДЕСТРУКТОР ====================
MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent),
      m_titleBar(nullptr),
      m_titleLabel(nullptr),
      m_minimizeBtn(nullptr),
      m_maximizeBtn(nullptr),
      m_closeBtn(nullptr),
      m_topBar(nullptr),
      m_sidebar(nullptr),
      m_mainSplitter(nullptr),
      m_stackedWidget(nullptr),
      m_profileWidget(nullptr),
      m_searchBar(nullptr),
      m_connectionIndicator(nullptr),
      m_settingsBtn(nullptr),
      m_logoutBtn(nullptr),
      m_contactsList(nullptr),
      m_loginPage(nullptr),
      m_registerPage(nullptr),
      m_welcomePage(nullptr),
      m_chatPage(nullptr),
      m_settingsDialog(nullptr),
      m_isLoggedIn(false),
      m_isMaximized(false)
{
    // Убираем стандартную рамку окна
    setWindowFlags(Qt::FramelessWindowHint);
    // Делаем фон прозрачным для title bar
    setAttribute(Qt::WA_TranslucentBackground);
    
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

    setWindowTitle(tr("RUPIE Messenger | RPP Encrypted"));
    setMinimumSize(900, 600);
    resize(1100, 750);

    QWidget* centralWidget = new QWidget(this);
    setCentralWidget(centralWidget);

    QVBoxLayout* mainLayout = new QVBoxLayout(centralWidget);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);

    // 1. Title Bar (кастомная панель с кнопками)
    setupTitleBar();
    mainLayout->addWidget(m_titleBar);

    // 2. Top Bar (профиль, поиск, настройки)
    setupTopBar();
    mainLayout->addWidget(m_topBar);

    // 3. Основной разделитель (Sidebar + Main Area)
    m_mainSplitter = new QSplitter(Qt::Horizontal, this);
    m_mainSplitter->setHandleWidth(1);
    m_mainSplitter->setChildrenCollapsible(false);

    setupSidebar();
    m_mainSplitter->addWidget(m_sidebar);

    setupMainArea();
    m_mainSplitter->addWidget(m_stackedWidget);

    m_mainSplitter->setSizes({330, 770});
    mainLayout->addWidget(m_mainSplitter);

    connectCoreSignals();
    connectWidgetSignals();

    showLoginPage();

    qDebug() << "[MainWindow] UI инициализирован.";
}

// ==================== TITLE BAR ====================
void MainWindow::setupTitleBar()
{
    m_titleBar = new QWidget(this);
    m_titleBar->setFixedHeight(40);
    m_titleBar->setStyleSheet(R"(
        QWidget {
            background-color: #1e1e1e;
            border-bottom: 1px solid #2d2d2d;
        }
    )");
    
    QHBoxLayout* layout = new QHBoxLayout(m_titleBar);
    layout->setContentsMargins(10, 0, 0, 0);
    layout->setSpacing(0);
    
    // Логотип и название (можно перетаскивать за это)
    QHBoxLayout* titleLayout = new QHBoxLayout();
    titleLayout->setSpacing(8);
    
    // Иконка приложения (эмодзи или текст)
    QLabel* iconLabel = new QLabel("🔐", this);
    iconLabel->setStyleSheet("font-size: 18px; color: #2a82da;");
    titleLayout->addWidget(iconLabel);
    
    // Название приложения
    m_titleLabel = new QLabel("RUPIE Messenger", this);
    m_titleLabel->setStyleSheet("color: #ffffff; font-size: 13px; font-weight: bold;");
    titleLayout->addWidget(m_titleLabel);
    
    titleLayout->addSpacing(10);
    layout->addLayout(titleLayout);
    
    layout->addStretch();
    
    // Кнопки управления окном
    QString btnStyle = R"(
        QPushButton {
            background-color: transparent;
            color: #ffffff;
            border: none;
            font-size: 14px;
            font-weight: bold;
            padding: 0 15px;
        }
        QPushButton:hover {
            background-color: #2d2d2d;
        }
    )";
    
    QString closeBtnStyle = R"(
        QPushButton {
            background-color: transparent;
            color: #ffffff;
            border: none;
            font-size: 16px;
            font-weight: bold;
            padding: 0 15px;
        }
        QPushButton:hover {
            background-color: #e81123;
            color: #ffffff;
        }
    )";
    
    m_minimizeBtn = new QPushButton("➖", this);
    m_minimizeBtn->setFixedSize(46, 40);
    m_minimizeBtn->setStyleSheet(btnStyle);
    m_minimizeBtn->setToolTip("Свернуть");
    connect(m_minimizeBtn, &QPushButton::clicked, this, &MainWindow::onMinimizeClicked);
    
    m_maximizeBtn = new QPushButton("◻", this);
    m_maximizeBtn->setFixedSize(46, 40);
    m_maximizeBtn->setStyleSheet(btnStyle);
    m_maximizeBtn->setToolTip("Развернуть");
    connect(m_maximizeBtn, &QPushButton::clicked, this, &MainWindow::onMaximizeClicked);
    
    m_closeBtn = new QPushButton("x", this);
    m_closeBtn->setFixedSize(46, 40);
    m_closeBtn->setStyleSheet(closeBtnStyle);
    m_closeBtn->setToolTip("Закрыть");
    connect(m_closeBtn, &QPushButton::clicked, this, &MainWindow::onCloseClicked);
    
    layout->addWidget(m_minimizeBtn);
    layout->addWidget(m_maximizeBtn);
    layout->addWidget(m_closeBtn);
}

void MainWindow::onMinimizeClicked()
{
    showMinimized();
}

void MainWindow::onMaximizeClicked()
{
    if (m_isMaximized) {
        showNormal();
        m_maximizeBtn->setText("◻");
        m_maximizeBtn->setToolTip("Развернуть");
    } else {
        showMaximized();
        m_maximizeBtn->setText("❐");
        m_maximizeBtn->setToolTip("Восстановить");
    }
    m_isMaximized = !m_isMaximized;
}

void MainWindow::onCloseClicked()
{
    close();
}

// ==================== ПЕРЕТАСКИВАНИЕ ОКНА ====================
void MainWindow::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        // Проверяем, что клик был по title bar
        if (event->position().y() <= m_titleBar->height()) {
            m_dragPosition = event->globalPosition().toPoint() - frameGeometry().topLeft();
            event->accept();
        }
    }
    QMainWindow::mousePressEvent(event);
}

void MainWindow::mouseMoveEvent(QMouseEvent *event)
{
    if (event->buttons() & Qt::LeftButton) {
        // Проверяем, что клик был по title bar
        if (event->position().y() <= m_titleBar->height()) {
            move(event->globalPosition().toPoint() - m_dragPosition);
            event->accept();
        }
    }
    QMainWindow::mouseMoveEvent(event);
}

void MainWindow::mouseReleaseEvent(QMouseEvent *event)
{
    m_dragPosition = QPoint();
    QMainWindow::mouseReleaseEvent(event);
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

    m_profileWidget = new ProfileWidget(m_topBar);
    topLayout->addWidget(m_profileWidget);
    topLayout->addStretch();

    m_searchBar = new QLineEdit(m_topBar);
    m_searchBar->setPlaceholderText(tr(" Search contacts..."));
    m_searchBar->setFixedWidth(250);
    connect(m_searchBar, &QLineEdit::textChanged, this, &MainWindow::onSearchTextChanged);
    topLayout->addWidget(m_searchBar);

    m_connectionIndicator = new QLabel("●", m_topBar);
    m_connectionIndicator->setStyleSheet("color: #888888; font-size: 20px;");
    m_connectionIndicator->setToolTip(tr("Disconnected from server"));
    topLayout->addWidget(m_connectionIndicator);

    m_settingsBtn = new QPushButton("⚙", m_topBar);
    m_settingsBtn->setFixedSize(36, 36);
    m_settingsBtn->setToolTip(tr("Settings"));
    connect(m_settingsBtn, &QPushButton::clicked, this, &MainWindow::onSettingsClicked);
    topLayout->addWidget(m_settingsBtn);

    m_logoutBtn = new QPushButton(tr("Logout"), m_topBar);
    m_logoutBtn->setFixedHeight(36);
    m_logoutBtn->setEnabled(false);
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

    m_contactsList = new ContactsList(m_sidebar);
    sidebarLayout->addWidget(m_contactsList, 1);
}

void MainWindow::setupMainArea()
{
    m_stackedWidget = new QStackedWidget(this);
    m_stackedWidget->setStyleSheet("background-color: #1e1e1e;");

    m_loginPage = new LoginWindow();
    m_stackedWidget->addWidget(m_loginPage);

    m_registerPage = new RegisterWindow();
    m_stackedWidget->addWidget(m_registerPage);

    m_welcomePage = new QWidget();
    m_welcomePage->setStyleSheet("background-color: #1e1e1e;");
    QVBoxLayout* welcomeLayout = new QVBoxLayout(m_welcomePage);
    QLabel* welcomeLabel = new QLabel(tr("Welcome to RUPIE Messenger!\nSelect a contact on the left to start chatting."));
    welcomeLabel->setAlignment(Qt::AlignCenter);
    welcomeLabel->setStyleSheet("font-size: 16px; color: #aaaaaa;");
    welcomeLabel->setWordWrap(true);
    welcomeLayout->addWidget(welcomeLabel);
    m_stackedWidget->addWidget(m_welcomePage);

    m_chatPage = new ChatWindow();
    m_stackedWidget->addWidget(m_chatPage);

    m_settingsDialog = nullptr;
}

// ==================== ПОДКЛЮЧЕНИЕ СИГНАЛОВ ====================
void MainWindow::connectCoreSignals()
{
    Application& app = Application::instance();
    connect(&app, &Application::userLoggedIn, this, &MainWindow::onUserLoggedIn);
    connect(&app, &Application::userLoggedOut, this, &MainWindow::onUserLoggedOut);
    connect(&app, &Application::connectionStateChanged, this, &MainWindow::onConnectionStateChanged);

    MessageDAO* msgDAO = app.messageDAO();
    if (msgDAO) {
        connect(msgDAO, &MessageDAO::newMessageReceived, this, &MainWindow::onNewMessageReceived);
        connect(msgDAO, &MessageDAO::unreadCountChanged, this, &MainWindow::onUnreadCountChanged);
    }

    connect(this, &MainWindow::chatRequested, this, &MainWindow::openChat);
}

void MainWindow::connectWidgetSignals()
{
    connect(m_loginPage, &LoginWindow::loginSuccessful,
            this, &MainWindow::onLoginSuccessful);
    connect(m_loginPage, &LoginWindow::registrationSuccessful,
            this, &MainWindow::onRegistrationSuccessful);

    connect(m_registerPage, &RegisterWindow::registrationSuccessful,
            this, &MainWindow::onRegistrationSuccessful);
    connect(m_registerPage, &RegisterWindow::backToLoginRequested,
            this, &MainWindow::onBackToLoginRequested);

    connect(m_contactsList, &ContactsList::contactSelected,
            this, &MainWindow::onContactSelected);
    connect(m_contactsList, &ContactsList::addContactRequested,
            this, &MainWindow::onAddContactClicked);

    connect(m_chatPage, &ChatWindow::contactInfoRequested,
            this, &MainWindow::contactInfoRequested);
    connect(m_chatPage, &ChatWindow::messageInfoRequested,
            this, &MainWindow::messageInfoRequested);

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
    m_sidebar->setEnabled(false);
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
    m_sidebar->setEnabled(true);

    updateProfileWidget();
}

void MainWindow::openChat(const QString& contactUsername)
{
    qDebug() << "[MainWindow] Открытие чата с" << contactUsername;
    m_currentChatUser = contactUsername;

    m_stackedWidget->setCurrentWidget(m_chatPage);
    m_chatPage->openChat(contactUsername);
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
}

void MainWindow::onUnreadCountChanged(const QString& chatWith, int newCount)
{
    qDebug() << "[MainWindow] Изменился счетчик непрочитанных для" << chatWith << ":" << newCount;
}

// ==================== ОБРАБОТКА UI СОБЫТИЙ ====================
void MainWindow::onSearchTextChanged(const QString& text)
{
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
}

void MainWindow::onRegistrationSuccessful(const QString& username)
{
    qDebug() << "[MainWindow] Регистрация успешна:" << username;
    showLoginPage();
}

void MainWindow::onBackToLoginRequested()
{
    showLoginPage();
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
    updateProfileWidget();
}

void MainWindow::onLanguageChanged(const QString& languageCode)
{
    qDebug() << "[MainWindow] Язык изменен на:" << languageCode;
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

    Config& config = Config::instance();
    m_profileWidget->setEncryptionLevel(config.encryptionLevel());
}

// ==================== СОБЫТИЯ ОКНА ====================
void MainWindow::closeEvent(QCloseEvent *event)
{
    qDebug() << "[MainWindow] Закрытие окна.";
    event->accept();
}