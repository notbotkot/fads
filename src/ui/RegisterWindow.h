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
 * @brief RegisterWindow — отдельное окно регистрации в RUPIE Messenger.
 * 
 * Архитектурная роль:
 * 1. Предоставляет расширенный UI для создания нового аккаунта.
 * 2. Включает подтверждение пароля (защита от опечаток).
 * 3. Требует согласия с условиями (понимание анонимности и невозможности восстановления).
 * 4. Координирует работу с AuthManager для отправки запроса на сервер.
 * 
 * Принцип анонимности: здесь НЕТ полей для email, телефона или реального имени.
 * Только никнейм, пароль и подтверждение пароля.
 */
class RegisterWindow : public QWidget
{
    Q_OBJECT

public:
    explicit RegisterWindow(QWidget *parent = nullptr);
    ~RegisterWindow() override;

    // ==================== УПРАВЛЕНИЕ СОСТОЯНИЕМ ====================
    
    /// Очистка всех полей ввода
    void clearFields();
    
    /// Отображение ошибки (красный текст под полями)
    void showError(const QString& message);
    
    /// Очистка сообщения об ошибке
    void clearError();
    
    /// Показать/скрыть индикатор загрузки (блокирует кнопки)
    void showLoading(bool show);

signals:
    // ==================== СИГНАЛЫ ДЛЯ MAINWINDOW ====================
    
    /// Регистрация успешно выполнена
    void registrationSuccessful(const QString& username);
    
    /// Произошла ошибка (для логирования или показа уведомления)
    void errorOccurred(const QString& message);
    
    /// Запрос на переход к окну входа
    void backToLoginRequested();

private slots:
    // ==================== ОБРАБОТКА КНОПОК ====================
    
    /// Нажата кнопка "Зарегистрироваться"
    void onRegisterClicked();
    
    /// Нажата кнопка "Уже есть аккаунт? Войти"
    void onBackToLoginClicked();

    // ==================== ОБРАБОТКА СИГНАЛОВ AUTHMANAGER ====================
    
    /// Операция регистрации началась (показать спиннер)
    void onAuthOperationStarted();
    
    /// Операция регистрации завершена (скрыть спиннер)
    void onAuthOperationFinished();
    
    /// Регистрация успешно выполнена
    void onRegistrationSuccessful(const QString& username);
    
    /// Регистрация не удалась
    void onRegistrationFailed(const QString& errorMessage);

private:
    // ==================== ПОСТРОЕНИЕ UI ====================
    
    void setupUI();
    void connectSignals();
    
    /// Валидация всех полей перед отправкой
    bool validateFields();

    // ==================== UI КОМПОНЕНТЫ ====================
    
    // --- Заголовок ---
    QLabel* m_titleLabel;           // "Создание аккаунта"
    QLabel* m_subtitleLabel;        // "Анонимный и безопасный"

    // --- Поля ввода ---
    QLineEdit* m_usernameEdit;      // Никнейм
    QLineEdit* m_passwordEdit;      // Пароль
    QLineEdit* m_confirmPasswordEdit; // Подтверждение пароля
    
    // --- Чекбоксы ---
    QCheckBox* m_understandAnonymityCheck; // "Я понимаю, что аккаунт нельзя восстановить"
    QCheckBox* m_agreeToTermsCheck;        // "Я согласен с условиями использования"

    // --- Кнопки ---
    QPushButton* m_registerBtn;     // "Зарегистрироваться"
    QPushButton* m_backToLoginBtn;  // "Уже есть аккаунт? Войти"

    // --- Индикаторы ---
    QProgressBar* m_loadingIndicator; // Спиннер загрузки
    QLabel* m_errorLabel;           // Текст ошибки (красный)

    // ==================== СОСТОЯНИЕ ====================
    
    AuthManager* m_authManager;     // Указатель на менеджер аутентификации
};