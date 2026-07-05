#pragma once

#include <QObject>
#include <QString>
#include <QByteArray>

// Forward declarations (не включаем заголовки, чтобы ускорить компиляцию)
class NetworkManager;
class KeyManager;
class DatabaseManager;

/**
 * @brief Класс AuthManager управляет процессами регистрации, входа, выхода 
 * и автоматического входа (Auto-Login) в систему RUPIE.
 * 
 * Архитектурная роль:
 * 1. Координирует сетевые запросы (NetworkManager) и локальную криптографию (KeyManager).
 * 2. Реализует логику "Ensure Keys": если у пользователя нет ключей при входе, 
 *    он автоматически их генерирует и регистрирует на сервере (как в Python-клиенте).
 * 3. Безопасно хранит учетные данные для Auto-Login (шифрует их перед записью в БД).
 * 4. Испускает сигналы для UI, чтобы интерфейс мог реагировать на успех/ошибку/загрузку.
 */
class AuthManager : public QObject
{
    Q_OBJECT

public:
    explicit AuthManager(QObject *parent = nullptr);
    ~AuthManager() override;

    // ==================== ОСНОВНЫЕ ДЕЙСТВИЯ (ВЫЗЫВАЮТСЯ ИЗ UI) ====================
    
    /**
     * @brief Регистрация нового пользователя.
     * Асинхронно: отправляет запрос, генерирует ключи, регистрирует публичный ключ на сервере.
     */
    void registerUser(const QString& username, const QString& password);
    
    /**
     * @brief Вход в систему.
     * Асинхронно: авторизует, проверяет/генерирует ключи, регистрирует их на сервере.
     */
    void loginUser(const QString& username, const QString& password);
    
    /**
     * @brief Выход из системы.
     * Очищает сессии, ключи и закрывает сетевое соединение.
     */
    void logout();

    // ==================== АВТОМАТИЧЕСКИЙ ВХОД (AUTO-LOGIN) ====================
    
    /**
     * @brief Попытка автоматического входа, если сохранены зашифрованные учетные данные.
     */
    void tryAutoLogin();
    
    /**
     * @brief Шифрование и сохранение учетных данных для авто-входа в локальную БД.
     */
    void saveCredentialsForAutoLogin(const QString& username, const QString& password);
    
    /**
     * @brief Удаление сохраненных учетных данных (при выходе или отключении авто-входа).
     */
    void clearSavedCredentials();
    
    /**
     * @brief Проверка, существуют ли сохраненные учетные данные в БД.
     */
    bool hasSavedCredentials() const;

signals:
    // ==================== СИГНАЛЫ ДЛЯ UI (РЕАКТИВНОСТЬ) ====================
    
    /// Уведомление для UI: начать показывать спиннер загрузки
    void authOperationStarted();
    
    /// Уведомление для UI: скрыть спиннер загрузки
    void authOperationFinished();

    // --- Результаты Регистрации ---
    void registrationSuccessful(const QString& username);
    void registrationFailed(const QString& errorMessage);

    // --- Результаты Входа ---
    void loginSuccessful(const QString& username, const QString& sessionId);
    void loginFailed(const QString& errorMessage);

    // --- Результаты Выхода ---
    void loggedOut();

    // --- Результаты Авто-входа ---
    void autoLoginFinished(bool success, const QString& errorMessage);

private:
    // ==================== ВНУТРЕННЯЯ БИЗНЕС-ЛОГИКА ====================
    
    /// Выполнение сетевых и криптографических шагов регистрации
    void performRegistration(const QString& username, const QString& password);
    
    /// Выполнение сетевых и криптографических шагов входа (включая _ensure_user_keys)
    void performLogin(const QString& username, const QString& password);
    
    /// Выполнение шагов выхода
    void performLogout();

    // ==================== БЕЗОПАСНОЕ ХРАНЕНИЕ УЧЕТНЫХ ДАННЫХ ====================
    
    /**
     * @brief Шифрование логина и пароля перед сохранением в БД.
     * Использует KeyDerivation и libsodium (SecretBox) для защиты файла/БД.
     */
    QByteArray encryptCredentials(const QString& username, const QString& password) const;
    
    /**
     * @brief Расшифровка учетных данных при авто-входе.
     */
    bool decryptCredentials(const QByteArray& encryptedBlob, 
                            QString& outUsername, QString& outPassword) const;

    // ==================== ВСПОМОГАТЕЛЬНЫЕ МЕТОДЫ ====================
    
    /// Генерация ключей и их регистрация на сервере (общая логика для Register и Login)
    bool ensureKeysAndRegisterOnServer(const QString& username, const QString& password);
};