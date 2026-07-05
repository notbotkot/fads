#pragma once

#include <QWidget>
#include <QLineEdit>
#include <QPushButton>
#include <QLabel>
#include <QCheckBox>
#include <QProgressBar>

// Forward declarations
class AuthManager;

/**
 * @brief LoginWindow — окно входа и регистрации в RUPIE Messenger.
 * 
 * Архитектурная роль:
 * 1. Предоставляет UI для ввода логина/пароля.
 * 2. Координирует работу с AuthManager (отправка запросов, обработка ответов).
 * 3. Отображает ошибки сервера и индикаторы загрузки.
 * 4. Поддерживает опцию "Запомнить меня" для авто-входа.
 * 
 * Принцип анонимности: здесь НЕТ полей для email, телефона или реального имени.
 * Только никнейм и пароль.
 */
class LoginWindow : public QWidget
{
    Q_OBJECT

public:
    explicit LoginWindow(QWidget *parent = nullptr);
    ~LoginWindow() override;

    // ==================== УПРАВЛЕНИЕ СОСТОЯНИЕМ ====================
    
    /// Очистка всех полей ввода
    void clearFields();
    
    /// Отображение ошибки (красный текст под полями)
    void showError(const QString& message);
    
    /// Очистка сообщения об ошибке
    void clearError();
    
    /// Показать/скрыть индикатор загрузки (блокирует кнопки)
    void showLoading(bool show);
    
    /// Переключение в режим "Регистрация" (меняет текст кнопок и логику)
    void setMode(bool isRegistrationMode);

signals:
    // ==================== СИГНАЛЫ ДЛЯ MAINWINDOW ====================
    
    /// Вход успешно выполнен
    void loginSuccessful(const QString& username);
    
    /// Регистрация успешно выполнена
    void registrationSuccessful(const QString& username);
    
    /// Произошла ошибка (для логирования или показа уведомления)
    void errorOccurred(const QString& message);

private slots:
    // ==================== ОБРАБОТКА КНОПОК ====================
    
    /// Нажата кнопка "Войти"
    void onLoginClicked();
    
    /// Нажата кнопка "Зарегистрироваться"
    void onRegisterClicked();
    
    /// Нажата кнопка "Переключить режим" (Вход <-> Регистрация)
    void onToggleModeClicked();

    // ==================== ОБРАБОТКА СИГНАЛОВ AUTHMANAGER ====================
    
    /// Операция аутентификации началась (показать спиннер)
    void onAuthOperationStarted();
    
    /// Операция аутентификации завершена (скрыть спиннер)
    void onAuthOperationFinished();
    
    /// Вход успешно выполнен
    void onLoginSuccessful(const QString& username, const QString& sessionId);
    
    /// Вход не удался
    void onLoginFailed(const QString& errorMessage);
    
    /// Регистрация успешно выполнена
    void onRegistrationSuccessful(const QString& username);
    
    /// Регистрация не удалась
    void onRegistrationFailed(const QString& errorMessage);

private:
    // ==================== ПОСТРОЕНИЕ UI ====================
    
    void setupUI();
    void connectSignals();

    // ==================== UI КОМПОНЕНТЫ ====================
    
    // --- Заголовок ---
    QLabel* m_titleLabel;           // "RUPIE Messenger"
    QLabel* m_subtitleLabel;        // "Безопасный анонимный чат"

    // --- Поля ввода ---
    QLineEdit* m_usernameEdit;      // Никнейм
    QLineEdit* m_passwordEdit;      // Пароль
    QCheckBox* m_rememberMeCheck;   // "Запомнить меня"

    // --- Кнопки ---
    QPushButton* m_loginBtn;        // "Войти"
    QPushButton* m_registerBtn;     // "Зарегистрироваться"
    QPushButton* m_toggleModeBtn;   // "Нет аккаунта? Зарегистрироваться"

    // --- Индикаторы ---
    QProgressBar* m_loadingIndicator; // Спиннер загрузки
    QLabel* m_errorLabel;           // Текст ошибки (красный)

    // ==================== СОСТОЯНИЕ ====================
    
    bool m_isRegistrationMode;      // true если мы в режиме регистрации
    AuthManager* m_authManager;     // Указатель на менеджер аутентификации
};