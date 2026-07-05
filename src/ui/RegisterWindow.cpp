#include "RegisterWindow.h"

#include "core/Application.h"
#include "auth/AuthManager.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QRegularExpression>
#include <QDebug>

// ==================== КОНСТРУКТОР / ДЕСТРУКТОР ====================

RegisterWindow::RegisterWindow(QWidget *parent)
    : QWidget(parent),
      m_authManager(nullptr)
{
    // Получаем AuthManager из ядра приложения
    m_authManager = Application::instance().auth();
    
    setupUI();
    connectSignals();
    
    qDebug() << "[RegisterWindow] Инициализирован.";
}

RegisterWindow::~RegisterWindow()
{
    qDebug() << "[RegisterWindow] Уничтожен.";
}

// ==================== ПОСТРОЕНИЕ UI ====================

void RegisterWindow::setupUI()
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
    m_titleLabel = new QLabel("Создание аккаунта", this);
    m_titleLabel->setStyleSheet("font-size: 32px; font-weight: bold; color: #ffffff;");
    m_titleLabel->setAlignment(Qt::AlignCenter);
    mainLayout->addWidget(m_titleLabel);

    m_subtitleLabel = new QLabel("Анонимный и безопасный", this);
    m_subtitleLabel->setStyleSheet("font-size: 14px; color: #888888;");
    m_subtitleLabel->setAlignment(Qt::AlignCenter);
    mainLayout->addWidget(m_subtitleLabel);

    mainLayout->addSpacing(20);

    // --- Контейнер для полей ввода ---
    QWidget* formContainer = new QWidget(this);
    formContainer->setMaximumWidth(450);
    formContainer->setStyleSheet("background-color: #252525; border-radius: 8px; padding: 20px;");
    
    QVBoxLayout* formLayout = new QVBoxLayout(formContainer);
    formLayout->setSpacing(15);

    // Общий стиль для полей ввода
    QString inputStyle = R"(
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
    )";

    // Поле "Никнейм"
    m_usernameEdit = new QLineEdit(this);
    m_usernameEdit->setPlaceholderText("Никнейм (минимум 3 символа)");
    m_usernameEdit->setStyleSheet(inputStyle);
    formLayout->addWidget(m_usernameEdit);

    // Поле "Пароль"
    m_passwordEdit = new QLineEdit(this);
    m_passwordEdit->setPlaceholderText("Пароль (минимум 6 символов)");
    m_passwordEdit->setEchoMode(QLineEdit::Password);
    m_passwordEdit->setStyleSheet(inputStyle);
    formLayout->addWidget(m_passwordEdit);

    // Поле "Подтверждение пароля"
    m_confirmPasswordEdit = new QLineEdit(this);
    m_confirmPasswordEdit->setPlaceholderText("Подтвердите пароль");
    m_confirmPasswordEdit->setEchoMode(QLineEdit::Password);
    m_confirmPasswordEdit->setStyleSheet(inputStyle);
    formLayout->addWidget(m_confirmPasswordEdit);

    // Чекбокс "Понимаю анонимность"
    m_understandAnonymityCheck = new QCheckBox(
        "Я понимаю, что аккаунт нельзя восстановить при утере пароля", this);
    m_understandAnonymityCheck->setStyleSheet("color: #aaaaaa; font-size: 13px;");
    formLayout->addWidget(m_understandAnonymityCheck);

    // Чекбокс "Согласие с условиями"
    m_agreeToTermsCheck = new QCheckBox(
        "Я согласен с условиями использования и политикой конфиденциальности", this);
    m_agreeToTermsCheck->setStyleSheet("color: #aaaaaa; font-size: 13px;");
    formLayout->addWidget(m_agreeToTermsCheck);

    // Кнопка "Зарегистрироваться"
    m_registerBtn = new QPushButton("Зарегистрироваться", this);
    m_registerBtn->setStyleSheet(R"(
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
    formLayout->addWidget(m_registerBtn);

    // Кнопка "Уже есть аккаунт? Войти"
    m_backToLoginBtn = new QPushButton("Уже есть аккаунт? Войти", this);
    m_backToLoginBtn->setStyleSheet(R"(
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
    formLayout->addWidget(m_backToLoginBtn);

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

void RegisterWindow::connectSignals()
{
    // Подключаем кнопки
    connect(m_registerBtn, &QPushButton::clicked, this, &RegisterWindow::onRegisterClicked);
    connect(m_backToLoginBtn, &QPushButton::clicked, this, &RegisterWindow::onBackToLoginClicked);

    // Подключаем сигналы от AuthManager
    if (m_authManager) {
        connect(m_authManager, &AuthManager::authOperationStarted, 
                this, &RegisterWindow::onAuthOperationStarted);
        connect(m_authManager, &AuthManager::authOperationFinished, 
                this, &RegisterWindow::onAuthOperationFinished);
        connect(m_authManager, &AuthManager::registrationSuccessful, 
                this, &RegisterWindow::onRegistrationSuccessful);
        connect(m_authManager, &AuthManager::registrationFailed, 
                this, &RegisterWindow::onRegistrationFailed);
    }

    // Enter в поле подтверждения пароля = нажатие кнопки регистрации
    connect(m_confirmPasswordEdit, &QLineEdit::returnPressed, this, &RegisterWindow::onRegisterClicked);
}

// ==================== ВАЛИДАЦИЯ ====================

bool RegisterWindow::validateFields()
{
    QString username = m_usernameEdit->text().trimmed();
    QString password = m_passwordEdit->text();
    QString confirmPassword = m_confirmPasswordEdit->text();

    // Проверка никнейма
    if (username.isEmpty()) {
        showError("Введите никнейм");
        return false;
    }

    if (username.length() < 3) {
        showError("Никнейм должен содержать минимум 3 символа");
        return false;
    }

    if (username.length() > 20) {
        showError("Никнейм не должен превышать 20 символов");
        return false;
    }

    // Проверка допустимых символов в никнейме (только буквы, цифры, подчеркивания)
    QRegularExpression usernameRegex("^[a-zA-Z0-9_]+$");
    if (!usernameRegex.match(username).hasMatch()) {
        showError("Никнейм может содержать только буквы, цифры и подчеркивания");
        return false;
    }

    // Проверка пароля
    if (password.isEmpty()) {
        showError("Введите пароль");
        return false;
    }

    if (password.length() < 6) {
        showError("Пароль должен содержать минимум 6 символов");
        return false;
    }

    if (password.length() > 100) {
        showError("Пароль не должен превышать 100 символов");
        return false;
    }

    // Проверка подтверждения пароля
    if (confirmPassword.isEmpty()) {
        showError("Подтвердите пароль");
        return false;
    }

    if (password != confirmPassword) {
        showError("Пароли не совпадают");
        return false;
    }

    // Проверка чекбоксов
    if (!m_understandAnonymityCheck->isChecked()) {
        showError("Вы должны подтвердить, что понимаете условия анонимности");
        return false;
    }

    if (!m_agreeToTermsCheck->isChecked()) {
        showError("Вы должны согласиться с условиями использования");
        return false;
    }

    return true;
}

// ==================== ОБРАБОТКА КНОПОК ====================

void RegisterWindow::onRegisterClicked()
{
    clearError();

    if (!validateFields()) {
        return;
    }

    QString username = m_usernameEdit->text().trimmed();
    QString password = m_passwordEdit->text();

    // Отправляем запрос на регистрацию
    if (m_authManager) {
        m_authManager->registerUser(username, password);
    }
}

void RegisterWindow::onBackToLoginClicked()
{
    clearFields();
    emit backToLoginRequested();
}

// ==================== ОБРАБОТКА СИГНАЛОВ AUTHMANAGER ====================

void RegisterWindow::onAuthOperationStarted()
{
    showLoading(true);
}

void RegisterWindow::onAuthOperationFinished()
{
    showLoading(false);
}

void RegisterWindow::onRegistrationSuccessful(const QString& username)
{
    qDebug() << "[RegisterWindow] Регистрация успешна:" << username;
    clearFields();
    emit registrationSuccessful(username);
    
    // Показываем уведомление
    QMessageBox::information(this, "Регистрация успешна", 
        QString("Аккаунт '%1' успешно создан!\n\n"
                "Теперь вы можете войти в систему.\n\n"
                "⚠ ВАЖНО: Сохраните свой пароль в надежном месте. "
                "Восстановление аккаунта невозможно!").arg(username));
}

void RegisterWindow::onRegistrationFailed(const QString& errorMessage)
{
    showError("Ошибка регистрации: " + errorMessage);
}

// ==================== УПРАВЛЕНИЕ СОСТОЯНИЕМ ====================

void RegisterWindow::clearFields()
{
    m_usernameEdit->clear();
    m_passwordEdit->clear();
    m_confirmPasswordEdit->clear();
    m_understandAnonymityCheck->setChecked(false);
    m_agreeToTermsCheck->setChecked(false);
    clearError();
}

void RegisterWindow::showError(const QString& message)
{
    m_errorLabel->setText(message);
    m_errorLabel->setVisible(true);
}

void RegisterWindow::clearError()
{
    m_errorLabel->clear();
    m_errorLabel->setVisible(false);
}

void RegisterWindow::showLoading(bool show)
{
    m_loadingIndicator->setVisible(show);
    m_registerBtn->setEnabled(!show);
    m_backToLoginBtn->setEnabled(!show);
    m_usernameEdit->setEnabled(!show);
    m_passwordEdit->setEnabled(!show);
    m_confirmPasswordEdit->setEnabled(!show);
    m_understandAnonymityCheck->setEnabled(!show);
    m_agreeToTermsCheck->setEnabled(!show);
}