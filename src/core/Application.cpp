#include "Application.h"

// Включаем заголовки всех подсистем (только в .cpp файле)
#include "network/NetworkManager.h"
#include "database/DatabaseManager.h"
#include "crypto/RPPProtocol.h"
#include "crypto/EncryptionManager.h"
#include "crypto/KeyManager.h"
#include "auth/AuthManager.h"
#include "database/ContactDAO.h"
#include "database/MessageDAO.h"
#include "database/SessionDAO.h"
#include "core/Config.h"

#include <QDebug>
#include <QDir>
#include <QStandardPaths>
#include <QMutexLocker>

// ==================== СИНГЛТОН ====================

Application& Application::instance()
{
    // Потокобезопасный синглтон (C++11 Magic Statics)
    static Application instance;
    return instance;
}

// ==================== КОНСТРУКТОР / ДЕСТРУКТОР ====================

Application::Application() : QObject(nullptr)
{
    qDebug() << "[Application] Создание экземпляра ядра...";
}

Application::~Application()
{
    qDebug() << "[Application] Уничтожение экземпляра ядра...";
    shutdown();
}

// ==================== ЖИЗНЕННЫЙ ЦИКЛ ====================

void Application::initialize()
{
    if (m_isInitialized) {
        qWarning() << "[Application] Ядро уже инициализировано.";
        return;
    }

    qDebug() << "[Application] ========================================";
    qDebug() << "[Application] Инициализация ядра RUPIE Messenger...";
    qDebug() << "[Application] ========================================";

    // Создаем директории для данных, если их нет (кроссплатформенно)
    QString dataPath = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dataPath);
    qDebug() << "[Application] Путь к данным приложения:" << dataPath;

    // Инициализируем подсистемы в СТРОГОМ порядке зависимостей
    initDatabase();  // 1. Фундамент: БД нужна всем остальным
    initCrypto();    // 2. Криптография (RPP, Encryption, KeyManager)
    initNetwork();   // 3. Сетевой транспорт
    initDAOs();      // 4. Слой данных (DAO), требует БД и KeyManager
    initAuth();      // 5. Аутентификация, требует Сеть, БД и Крипто
    
    // Связываем сигналы подсистем с глобальными сигналами Application
    connectSignals();

    m_isInitialized = true;
    qDebug() << "[Application] ========================================";
    qDebug() << "[✓] Ядро успешно инициализировано. Все системы в норме.";
    qDebug() << "[Application] ========================================";
    
    emit initialized();
}

void Application::shutdown()
{
    if (!m_isInitialized) {
        return;
    }

    qDebug() << "[Application] Завершение работы ядра...";

    // Отключаем сигналы, чтобы избежать обращений к удаляемым объектам
    disconnect();

    // Удаляем подсистемы в ОБРАТНОМ порядке создания!
    // Это критично, чтобы избежать обращений к уже удаленным объектам.

    // 5. Auth
    if (m_auth) {
        delete m_auth;
        m_auth = nullptr;
    }
    
    // 4. DAOs (Требуют БД и KeyManager, поэтому удаляем ДО них)
    if (m_sessionDAO) {
        m_sessionDAO->clearAll(); // Затираем сессионные ключи из RAM
        delete m_sessionDAO;
        m_sessionDAO = nullptr;
    }
    if (m_messageDAO) {
        delete m_messageDAO;
        m_messageDAO = nullptr;
    }
    if (m_contactDAO) {
        delete m_contactDAO;
        m_contactDAO = nullptr;
    }

    // 3. Network
    if (m_network) {
        m_network->disconnectFromServer(); 
        delete m_network;
        m_network = nullptr;
    }
    
    // 2. Crypto (KeyManager требует БД, поэтому удаляем её ДО DatabaseManager)
    if (m_keyManager) {
        m_keyManager->clearLocalKeys();
        m_keyManager->clearAllRppSessions();
        delete m_keyManager;
        m_keyManager = nullptr;
    }
    if (m_encryption) {
        delete m_encryption;
        m_encryption = nullptr;
    }
    if (m_rpp) {
        delete m_rpp;
        m_rpp = nullptr;
    }
    
    // 1. Database (Фундамент, удаляется последним)
    if (m_database) {
        m_database->close(); 
        delete m_database;
        m_database = nullptr;
    }

    m_isInitialized = false;
    m_isLoggedIn = false;
    m_currentNickname.clear();
    m_currentSessionId.clear();

    qDebug() << "[✓] Ядро успешно завершено. Память освобождена.";
}

bool Application::isInitialized() const
{
    return m_isInitialized;
}

// ==================== ИНИЦИАЛИЗАЦИЯ ПОДСИСТЕМ ====================

void Application::initDatabase()
{
    qDebug() << "[Application] [1/5] Инициализация базы данных (SQLite)...";
    m_database = new DatabaseManager(this);
    
    if (!m_database->initialize()) {
        qCritical() << "[✗] КРИТИЧЕСКАЯ ОШИБКА: Не удалось инициализировать БД!";
        emit coreErrorOccurred("Database", "Failed to initialize local database.");
    } else {
        qDebug() << "[✓] База данных успешно инициализирована.";
    }
}

void Application::initCrypto()
{
    qDebug() << "[Application] [2/5] Инициализация криптографии (RPP, Encryption, Keys)...";
    
    // 1. RPPProtocol (Математика: X25519, HKDF)
    m_rpp = new RPPProtocol(this);
    if (!m_rpp->initialize()) {
        qCritical() << "[✗] Ошибка инициализации libsodium в RPPProtocol!";
    }

    // 2. EncryptionManager (Симметричное шифрование: ChaCha20-Poly1305)
    m_encryption = new EncryptionManager(this);
    if (!m_encryption->initialize()) {
        qCritical() << "[✗] Ошибка инициализации EncryptionManager!";
    }

    // 3. KeyManager (Безопасное хранение ключей, требует DatabaseManager)
    m_keyManager = new KeyManager(m_database, this);
    
    qDebug() << "[✓] Криптографические модули загружены.";
}

void Application::initNetwork()
{
    qDebug() << "[Application] [3/5] Инициализация сетевого менеджера...";
    m_network = new NetworkManager(this);
    qDebug() << "[✓] Сетевой менеджер создан.";
}

void Application::initDAOs()
{
    qDebug() << "[Application] [4/5] Инициализация слоя данных (DAO)...";
    
    // ContactDAO (Кэш контактов, требует БД)
    m_contactDAO = new ContactDAO(m_database, this);
    
    // MessageDAO (История сообщений, требует БД)
    m_messageDAO = new MessageDAO(m_database, this);
    
    // SessionDAO (Кэш RPP-сессий, требует KeyManager для расшифровки blob-ов)
    m_sessionDAO = new SessionDAO(m_keyManager, this);
    
    // Загружаем контакты из БД в оперативную память (кэш)
    m_contactDAO->loadFromDatabase();
    
    qDebug() << "[✓] DAO-слой инициализирован. Кэш контактов загружен.";
}

void Application::initAuth()
{
    qDebug() << "[Application] [5/5] Инициализация менеджера аутентификации...";
    m_auth = new AuthManager(this);
    qDebug() << "[✓] Менеджер аутентификации создан.";
}

void Application::connectSignals()
{
    // Сеть -> Application (пробрасываем статус подключения наружу для UI)
    connect(m_network, &NetworkManager::connectionStateChanged,
            this, &Application::onNetworkConnectionChanged);

    // Auth -> Application (обрабатываем успешный вход и выход)
    connect(m_auth, &AuthManager::loginSuccessful,
            this, &Application::onAuthSuccess);
    connect(m_auth, &AuthManager::loggedOut,
            this, &Application::onAuthLogout);
            
    // Config -> Application (пробрасываем изменение уровня шифрования)
    connect(&Config::instance(), &Config::encryptionLevelChanged,
            this, &Application::encryptionLevelChanged);
            
    qDebug() << "[✓] Сигналы подсистем связаны.";
}

// ==================== ДОСТУП К ПОДСИСТЕМАМ (ГЕТТЕРЫ) ====================

NetworkManager* Application::network() const { return m_network; }
DatabaseManager* Application::database() const { return m_database; }
RPPProtocol* Application::rpp() const { return m_rpp; }
EncryptionManager* Application::encryption() const { return m_encryption; }
KeyManager* Application::keyManager() const { return m_keyManager; }
AuthManager* Application::auth() const { return m_auth; }
ContactDAO* Application::contactDAO() const { return m_contactDAO; }
MessageDAO* Application::messageDAO() const { return m_messageDAO; }
SessionDAO* Application::sessionDAO() const { return m_sessionDAO; }

// ==================== СОСТОЯНИЕ ПРИЛОЖЕНИЯ ====================

bool Application::isLoggedIn() const
{
    QMutexLocker locker(&m_stateMutex);
    return m_isLoggedIn;
}

QString Application::currentNickname() const
{
    QMutexLocker locker(&m_stateMutex);
    return m_currentNickname;
}

QString Application::currentSessionId() const
{
    QMutexLocker locker(&m_stateMutex);
    return m_currentSessionId;
}

// ==================== УПРАВЛЕНИЕ СОСТОЯНИЕМ ====================

void Application::setLoggedIn(bool loggedIn, const QString& nickname, const QString& sessionId)
{
    {
        QMutexLocker locker(&m_stateMutex);
        m_isLoggedIn = loggedIn;
        m_currentNickname = nickname;
        m_currentSessionId = sessionId;
    }

    if (loggedIn) {
        qDebug() << "[✓] Пользователь вошел в систему:" << nickname;
        emit userLoggedIn(nickname);
    } else {
        qDebug() << "[i] Пользователь вышел из системы.";
        emit userLoggedOut();
    }
}

// ==================== ВНУТРЕННИЕ СЛОТЫ ====================

void Application::onNetworkConnectionChanged(bool connected)
{
    qDebug() << "[Application] Статус сети изменился:" << (connected ? "Подключено" : "Отключено");
    emit connectionStateChanged(connected);
}

void Application::onAuthSuccess(const QString& nickname, const QString& sessionId)
{
    qDebug() << "[Application] Успешная авторизация:" << nickname;
    setLoggedIn(true, nickname, sessionId);
}

void Application::onAuthLogout()
{
    qDebug() << "[Application] Выход из системы.";
    setLoggedIn(false, QString(), QString());
}