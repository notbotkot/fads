#pragma once

#include <QObject>
#include <QString>
#include <QMutex>

// ==================== ПРЕДВАРИТЕЛЬНЫЕ ОБЪЯВЛЕНИЯ (Forward Declarations) ====================
// Мы не включаем заголовки подсистем здесь, чтобы ускорить компиляцию и избежать циклических зависимостей.
class NetworkManager;
class DatabaseManager;
class RPPProtocol;
class EncryptionManager;
class KeyManager;
class AuthManager;
class ContactDAO;
class MessageDAO;
class SessionDAO;

/**
 * @brief Главный класс-синглтон приложения RUPIE Messenger.
 * 
 * Выполняет роль фасада (Facade) и координирует работу всех подсистем:
 * сети, базы данных, криптографии (RPP), DAO-слоя и аутентификации.
 * Гарантирует полную анонимность: хранит только сессионные данные и никнейм.
 */
class Application : public QObject
{
    Q_OBJECT

public:
    // ==================== СИНГЛТОН ====================
    
    /// Получение единственного экземпляра приложения
    static Application& instance();

    // Запрещаем копирование и перемещение (классический синглтон)
    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;
    Application(Application&&) = delete;
    Application& operator=(Application&&) = delete;

    // ==================== ЖИЗНЕННЫЙ ЦИКЛ ====================
    
    /// Инициализация всех подсистем (БД, Сеть, Крипто, DAO, Auth)
    void initialize();
    
    /// Корректное завершение работы и освобождение ресурсов
    void shutdown();
    
    /// Проверка, было ли ядро успешно инициализировано
    bool isInitialized() const;

    // ==================== ДОСТУП К ПОДСИСТЕМАМ ====================
    
    /// Менеджер сети (TCP клиент, подключение к серверу)
    NetworkManager* network() const;
    
    /// Менеджер локальной базы данных (SQLite)
    DatabaseManager* database() const;
    
    /// Основной движок протокола RPP (обмен ключами, сессии)
    RPPProtocol* rpp() const;
    
    /// Менеджер шифрования (выбор уровня, шифрование/дешифрование пакетов)
    EncryptionManager* encryption() const;
    
    /// Менеджер криптографических ключей (безопасное хранение и деривация)
    KeyManager* keyManager() const;
    
    /// Менеджер аутентификации и управления анонимным профилем
    AuthManager* auth() const;

    /// DAO для работы с контактами (кэш в памяти, реактивность для UI)
    ContactDAO* contactDAO() const;
    
    /// DAO для работы с историей сообщений
    MessageDAO* messageDAO() const;
    
    /// DAO для управления активными RPP-сессиями в памяти
    SessionDAO* sessionDAO() const;

    // ==================== СОСТОЯНИЕ ПРИЛОЖЕНИЯ ====================
    
    /// Проверка, авторизован ли пользователь в данный момент
    bool isLoggedIn() const;
    
    /// Получение текущего анонимного никнейма (если авторизован)
    QString currentNickname() const;
    
    /// Получение текущего ID сессии на сервере
    QString currentSessionId() const;

    // ==================== УПРАВЛЕНИЕ СОСТОЯНИЕМ ====================
    
    /// Установить состояние авторизации (вызывается из AuthManager)
    void setLoggedIn(bool loggedIn, const QString& nickname, const QString& sessionId);

signals:
    // ==================== СИГНАЛЫ ДЛЯ UI И ДРУГИХ МОДУЛЕЙ ====================
    
    /// Ядро успешно инициализировано
    void initialized();
    
    /// Статус подключения к серверу изменился
    void connectionStateChanged(bool isConnected);
    
    /// Пользователь успешно вошел в систему (передаем только никнейм для анонимности)
    void userLoggedIn(const QString& nickname);
    
    /// Пользователь вышел из системы
    void userLoggedOut();
    
    /// Произошла критическая ошибка в ядре
    void coreErrorOccurred(const QString& module, const QString& errorMessage);
    
    /// Уровень шифрования RPP был изменен пользователем
    void encryptionLevelChanged(int newLevel);

private slots:
    // ==================== ВНУТРЕННИЕ СЛОТЫ ====================
    
    /// Обработка изменения статуса сети (пробрасываем наружу)
    void onNetworkConnectionChanged(bool connected);
    
    /// Обработка успешной авторизации
    void onAuthSuccess(const QString& nickname, const QString& sessionId);
    
    /// Обработка выхода из системы
    void onAuthLogout();

private:
    // ==================== КОНСТРУКТОР / ДЕСТРУКТОР ====================
    
    /// Приватный конструктор (для синглтона)
    explicit Application();
    
    /// Приватный деструктор
    ~Application() override;

    // ==================== ИНИЦИАЛИЗАЦИЯ ПОДСИСТЕМ ====================
    
    void initDatabase();
    void initCrypto();      // Инициализация RPP, EncryptionManager и KeyManager
    void initNetwork();
    void initDAOs();        // Инициализация ContactDAO, MessageDAO, SessionDAO
    void initAuth();
    void connectSignals();  // Связывание сигналов подсистем с сигналами Application

    // ==================== ЧЛЕНЫ КЛАССА (СОСТОЯНИЕ) ====================
    
    bool m_isInitialized = false;
    bool m_isLoggedIn = false;
    
    QString m_currentNickname; // Только никнейм! Никаких реальных имен или ID.
    QString m_currentSessionId;

    // Указатели на подсистемы (владеет ими Application)
    NetworkManager*    m_network     = nullptr;
    DatabaseManager*   m_database    = nullptr;
    RPPProtocol*       m_rpp         = nullptr;
    EncryptionManager* m_encryption  = nullptr;
    KeyManager*        m_keyManager  = nullptr;
    AuthManager*       m_auth        = nullptr;
    
    ContactDAO*        m_contactDAO  = nullptr;
    MessageDAO*        m_messageDAO  = nullptr;
    SessionDAO*        m_sessionDAO  = nullptr;

    // Потокобезопасность
    mutable QMutex m_stateMutex;
};