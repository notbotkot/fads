#include "LoginWindow.h"

#include "core/Application.h"
#include "auth/AuthManager.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QDebug>

// ==================== КОНСТРУКТОР / ДЕСТРУКТОР ====================

LoginWindow::LoginWindow(QWidget *parent)
    : QWidget(parent),
      m_isRegistrationMode(false),
      m_authManager(nullptr)
{
    // Получаем AuthManager из ядра приложения
    m_authManager = Application::instance().auth();
    
    setupUI();
    connectSignals();
    
    qDebug() << "[LoginWindow] Инициализирован.";
}

LoginWindow::~LoginWindow()
{
    qDebug() << "[LoginWindow] Уничтожен.";
}

// ==================== ПОСТРОЕНИЕ UI ====================

void LoginWindow::setupUI()
{
    // Устанавливаем темный фон
    setStyleSheet(R"(
       QWidget {
           background-color: #1e1e1e;
           color: #ffffff;
       }
    )");

    // Основной вертикальный layout (центрированный)
    QVBoxLayout* mainLayout = new QVBoxLayout(this);
    mainLayout->setAlignment(Qt::AlignCenter);
    mainLayout->setSpacing(20);
    mainLayout->setContentsMargins(40, 40, 40, 40);

    // --- Заголовок ---
    m_titleLabel = new QLabel("RUPIE Messenger", this);
    m_titleLabel->setStyleSheet("font-size: 32px; font-weight: bold; color: #ffffff;");
    m_titleLabel->setAlignment(Qt::AlignCenter);
    mainLayout->addWidget(m_titleLabel);

    m_subtitleLabel = new QLabel("Безопасный анонимный чат", this);
    m_subtitleLabel->setStyleSheet("font-size: 14px; color: #888888;");
    m_subtitleLabel->setAlignment(Qt::AlignCenter);
    mainLayout->addWidget(m_subtitleLabel);

    mainLayout->addSpacing(20);

    // --- Контейнер для полей ввода ---
    QWidget* formContainer = new QWidget(this);
    formContainer->setMaximumWidth(400);
    formContainer->setStyleSheet("background-color: #252525; border-radius: 8px; padding: 20px;");
    
    QVBoxLayout* formLayout = new QVBoxLayout(formContainer);
    formLayout->setSpacing(15);

    // Поле "Никнейм"
    m_usernameEdit = new QLineEdit(this);
    m_usernameEdit->setPlaceholderText("Никнейм");
    m_usernameEdit->setStyleSheet(R"(
        QLineEdit {
            background-color: #2d2d2d;
            border: 1px solid #3d3d3d;
            border-radius: 4px;
            padding: 10px;
            color: #ffffff;
            font-size: 14px;
        }
        QLineEdit:focus {
            border: 1px solid #2a82da;
        }
    )");
    formLayout->addWidget(m_usernameEdit);

    // Поле "Пароль"
    m_passwordEdit = new QLineEdit(this);
    m_passwordEdit->setPlaceholderText("Пароль");
    m_passwordEdit->setEchoMode(QLineEdit::Password);
    m_passwordEdit->setStyleSheet(m_usernameEdit->styleSheet());
    formLayout->addWidget(m_passwordEdit);

    // Чекбокс "Запомнить меня"
    m_rememberMeCheck = new QCheckBox("Запомнить меня", this);
    m_rememberMeCheck->setStyleSheet("color: #aaaaaa; font-size: 13px;");
    m_rememberMeCheck->setChecked(true); // По умолчанию включено
    formLayout->addWidget(m_rememberMeCheck);

    // Кнопка "Войти" / "Зарегистрироваться"
    m_loginBtn = new QPushButton("Войти", this);
    m_loginBtn->setStyleSheet(R"(
        QPushButton {
            background-color: #2a82da;
            border: none;
            border-radius: 4px;
            padding: 12px;
            color: #ffffff;
            font-size: 15px;
            font-weight: bold;
        }
        QPushButton:hover {
            background-color: #3a92ea;
        }
        QPushButton:pressed {
            background-color: #1a72ca;
        }
        QPushButton:disabled {
            background-color: #555555;
        }
    )");
    formLayout->addWidget(m_loginBtn);

    // Кнопка "Зарегистрироваться" (скрыта по умолчанию)
    m_registerBtn = new QPushButton("Зарегистрироваться", this);
    m_registerBtn->setStyleSheet(m_loginBtn->styleSheet());
    m_registerBtn->setVisible(false);
    formLayout->addWidget(m_registerBtn);

    // Кнопка переключения режима
    m_toggleModeBtn = new QPushButton("Нет аккаунта? Зарегистрироваться", this);
    m_toggleModeBtn->setStyleSheet(R"(
        QPushButton {
            background-color: transparent;
            border: none;
            color: #2a82da;
            font-size: 13px;
            text-decoration: underline;
        }
        QPushButton:hover {
            color: #3a92ea;
        }
    )");
    formLayout->addWidget(m_toggleModeBtn);

    mainLayout->addWidget(formContainer);

    // --- Индикатор загрузки ---
    m_loadingIndicator = new QProgressBar(this);
    m_loadingIndicator->setRange(0, 0); // Индетерминантный прогресс (спиннер)
    m_loadingIndicator->setFixedHeight(4);
    m_loadingIndicator->setStyleSheet(R"(
        QProgressBar {
            background-color: transparent;
            border: none;
        }
        QProgressBar::chunk {
            background-color: #2a82da;
        }
    )");
    m_loadingIndicator->setVisible(false);
    mainLayout->addWidget(m_loadingIndicator);

    // --- Лейбл ошибки ---
    m_errorLabel = new QLabel("", this);
    m_errorLabel->setStyleSheet("color: #f44336; font-size: 13px;");
    m_errorLabel->setAlignment(Qt::AlignCenter);
    m_errorLabel->setWordWrap(true);
    m_errorLabel->setVisible(false);
    mainLayout->addWidget(m_errorLabel);
}

void LoginWindow::connectSignals()
{
    // Подключаем кнопки
    connect(m_loginBtn, &QPushButton::clicked, this, &LoginWindow::onLoginClicked);
    connect(m_registerBtn, &QPushButton::clicked, this, &LoginWindow::onRegisterClicked);
    connect(m_toggleModeBtn, &QPushButton::clicked, this, &LoginWindow::onToggleModeClicked);

    // Подключаем сигналы от AuthManager
    if (m_authManager) {
        connect(m_authManager, &AuthManager::authOperationStarted, 
                this, &LoginWindow::onAuthOperationStarted);
        connect(m_authManager, &AuthManager::authOperationFinished, 
                this, &LoginWindow::onAuthOperationFinished);
        connect(m_authManager, &AuthManager::loginSuccessful, 
                this, &LoginWindow::onLoginSuccessful);
        connect(m_authManager, &AuthManager::loginFailed, 
                this, &LoginWindow::onLoginFailed);
        connect(m_authManager, &AuthManager::registrationSuccessful, 
                this, &LoginWindow::onRegistrationSuccessful);
        connect(m_authManager, &AuthManager::registrationFailed, 
                this, &LoginWindow::onRegistrationFailed);
    }

    // Enter в поле пароля = нажатие кнопки входа/регистрации
    connect(m_passwordEdit, &QLineEdit::returnPressed, this, [this]() {
        if (m_isRegistrationMode) {
            onRegisterClicked();
        } else {
            onLoginClicked();
        }
    });
}

// ==================== ОБРАБОТКА КНОПОК ====================

void LoginWindow::onLoginClicked()
{
    clearError();

    QString username = m_usernameEdit->text().trimmed();
    QString password = m_passwordEdit->text();

    // Валидация
    if (username.isEmpty() || password.isEmpty()) {
        showError("Заполните все поля");
        return;
    }

    if (username.length() < 3) {
        showError("Никнейм должен содержать минимум 3 символа");
        return;
    }

    if (password.length() < 6) {
        showError("Пароль должен содержать минимум 6 символов");
        return;
    }

    // Сохраняем учетные данные для авто-входа, если отмечен чекбокс
    if (m_rememberMeCheck->isChecked() && m_authManager) {
        m_authManager->saveCredentialsForAutoLogin(username, password);
    } else if (m_authManager) {
        m_authManager->clearSavedCredentials();
    }

    // Отправляем запрос на вход
    if (m_authManager) {
        m_authManager->loginUser(username, password);
    }
}

void LoginWindow::onRegisterClicked()
{
    clearError();

    QString username = m_usernameEdit->text().trimmed();
    QString password = m_passwordEdit->text();

    // Валидация
    if (username.isEmpty() || password.isEmpty()) {
        showError("Заполните все поля");
        return;
    }

    if (username.length() < 3) {
        showError("Никнейм должен содержать минимум 3 символа");
        return;
    }

    if (password.length() < 6) {
        showError("Пароль должен содержать минимум 6 символов");
        return;
    }

    // Отправляем запрос на регистрацию
    if (m_authManager) {
        m_authManager->registerUser(username, password);
    }
}

void LoginWindow::onToggleModeClicked()
{
    setMode(!m_isRegistrationMode);
}

// ==================== ОБРАБОТКА СИГНАЛОВ AUTHMANAGER ====================

void LoginWindow::onAuthOperationStarted()
{
    showLoading(true);
}

void LoginWindow::onAuthOperationFinished()
{
    showLoading(false);
}

void LoginWindow::onLoginSuccessful(const QString& username, const QString& sessionId)
{
    qDebug() << "[LoginWindow] Вход успешен:" << username;
    clearFields();
    emit loginSuccessful(username);
}

void LoginWindow::onLoginFailed(const QString& errorMessage)
{
    showError("Ошибка входа: " + errorMessage);
}

void LoginWindow::onRegistrationSuccessful(const QString& username)
{
    qDebug() << "[LoginWindow] Регистрация успешна:" << username;
    clearFields();
    emit registrationSuccessful(username);
    
    // Показываем уведомление
    QMessageBox::information(this, "Регистрация", 
        "Регистрация прошла успешно!\nТеперь вы можете войти в систему.");
    
    // Переключаемся в режим входа
    setMode(false);
}

void LoginWindow::onRegistrationFailed(const QString& errorMessage)
{
    showError("Ошибка регистрации: " + errorMessage);
}

// ==================== УПРАВЛЕНИЕ СОСТОЯНИЕМ ====================

void LoginWindow::clearFields()
{
    m_usernameEdit->clear();
    m_passwordEdit->clear();
    clearError();
}

void LoginWindow::showError(const QString& message)
{
    m_errorLabel->setText(message);
    m_errorLabel->setVisible(true);
}

void LoginWindow::clearError()
{
    m_errorLabel->clear();
    m_errorLabel->setVisible(false);
}

void LoginWindow::showLoading(bool show)
{
    m_loadingIndicator->setVisible(show);
    m_loginBtn->setEnabled(!show);
    m_registerBtn->setEnabled(!show);
    m_toggleModeBtn->setEnabled(!show);
    m_usernameEdit->setEnabled(!show);
    m_passwordEdit->setEnabled(!show);
}

void LoginWindow::setMode(bool isRegistrationMode)
{
    m_isRegistrationMode = isRegistrationMode;
    clearError();

    if (isRegistrationMode) {
        m_loginBtn->setVisible(false);
        m_registerBtn->setVisible(true);
        m_toggleModeBtn->setText("Уже есть аккаунт? Войти");
        m_titleLabel->setText("Регистрация");
        m_subtitleLabel->setText("Создайте анонимный аккаунт");
    } else {
        m_loginBtn->setVisible(true);
        m_registerBtn->setVisible(false);
        m_toggleModeBtn->setText("Нет аккаунта? Зарегистрироваться");
        m_titleLabel->setText("RUPIE Messenger");
        m_subtitleLabel->setText("Безопасный анонимный чат");
    }
}