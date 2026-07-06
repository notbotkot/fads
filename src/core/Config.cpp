#include "Config.h"
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QMutexLocker>
#include <QDebug>
#include <QStandardPaths>
#include <QCoreApplication>
#include <QDir>

// ==================== СИНГЛТОН ====================
Config& Config::instance()
{
    static Config instance;
    return instance;
}

// ==================== КОНСТРУКТОР / ДЕСТРУКТОР ====================
Config::Config()
    : QObject(nullptr),
      m_settings(nullptr),
      m_isInitialized(false),
      m_encryptionLevel(2),
      m_autoKeyRotation(true),
      m_keyRotationIntervalHours(24),
      m_rotateOnIdle(false),
      m_idleThresholdHours(1),
      m_sessionTTLHours(24),
      m_messageLimitPerSession(10000),
      m_autoRenewSessions(true),
      m_serverHost("localhost"),
      m_serverPort(25565),
      m_useSSL(false),
      m_connectionTimeoutSeconds(30),
      m_autoConnect(true),
      m_pingIntervalSeconds(60),
      m_language("en_US"),
      m_theme("dark"),
      m_fontFamily("Segoe UI"),
      m_fontSize(13),
      m_showAvatars(true),
      m_showTimestamps(true),
      m_messageGrouping(true),
      m_enterSendsMessage(true),
      m_notificationsEnabled(true),
      m_soundEnabled(true),
      m_showNotificationPreview(true),
      m_profileEncrypted(true),
      m_autoLock(false),
      m_lockTimeoutMinutes(5),
      m_requirePasswordOnStart(true),
      m_readReceipts(true),
      m_typingIndicators(true),
      m_showLastSeen(true),
      m_showEncryptionLevel(true),
      m_messageHistoryDays(365),
      m_autoDeleteMessages(false),
      m_secureDelete(true),
      m_databasePath("rupie_messenger.db"),
      m_databaseEncryptionEnabled(true),
      m_databaseBackupEnabled(false),
      m_databaseBackupIntervalHours(24),
      m_loggingEnabled(true),
      m_loggingLevel("info"),
      m_logFilePath("logs/rupie_messenger.log"),
      m_logMaxSizeMB(10),
      m_logMaxFiles(5),
      m_logRotationEnabled(true),
      m_windowWidth(1100),
      m_windowHeight(750),
      m_sidebarWidth(330),
      m_windowMaximized(false),
      m_rememberWindowPosition(true),
      m_debugMode(false),
      m_developerTools(false),
      m_experimentalFeatures(false)
{
}

Config::~Config()
{
    if (m_settings) {
        m_settings->sync();
        delete m_settings;
        m_settings = nullptr;
    }
}

// ==================== ИНИЦИАЛИЗАЦИЯ ====================
void Config::initialize()
{
    QMutexLocker locker(&m_mutex);
    
    if (m_isInitialized) {
        qWarning() << "[Config] Уже инициализирован";
        return;
    }
    
    qDebug() << "[Config] Инициализация...";
    
    initQSettings();
    loadDefaults();
    loadUserSettings();
    
    m_isInitialized = true;
    
    qDebug() << "[✓] Config инициализирован";
    qDebug() << "  Уровень шифрования:" << m_encryptionLevel << "(" << encryptionLevelName() << ")";
    qDebug() << "  Язык:" << m_language;
    qDebug() << "  Сервер:" << m_serverHost << ":" << m_serverPort;
}

bool Config::isInitialized() const
{
    QMutexLocker locker(&m_mutex);
    return m_isInitialized;
}

// ==================== ЯВНОЕ СОХРАНЕНИЕ ====================
bool Config::save()
{
    QMutexLocker locker(&m_mutex);
    
    if (!m_settings) {
        qWarning() << "[Config] QSettings не инициализирован, пытаемся пересоздать...";
        initQSettings();
        if (!m_settings) {
            qCritical() << "[Config] ✗ Не удалось создать QSettings!";
            return false;
        }
    }
    
    saveToQSettings();
    
    // Проверяем статус после сохранения
    if (m_settings->status() == QSettings::AccessError) {
        qCritical() << "[Config]  Ошибка доступа при сохранении:" << m_settings->fileName();
        return false;
    }
    
    qDebug() << "[Config] ✓ Настройки сохранены в:" << m_settings->fileName();
    return true;
}

// ==================== ВНУТРЕННИЕ МЕТОДЫ ====================
void Config::loadDefaults()
{
    QFile file(":/config/default_settings.json");
    if (!file.open(QIODevice::ReadOnly)) {
        qWarning() << "[Config] Не удалось открыть default_settings.json, используются hardcoded defaults";
        return;
    }
    
    QByteArray jsonData = file.readAll();
    file.close();
    
    QJsonParseError error;
    QJsonDocument doc = QJsonDocument::fromJson(jsonData, &error);
    if (error.error != QJsonParseError::NoError) {
        qWarning() << "[Config] Ошибка парсинга JSON:" << error.errorString();
        return;
    }
    
    m_defaultConfig = doc.object();
    
    QJsonObject encryption = m_defaultConfig["encryption"].toObject();
    m_encryptionLevel = encryption["level"].toInt(2);
    m_autoKeyRotation = encryption["auto_key_rotation"].toBool(true);
    m_keyRotationIntervalHours = encryption["key_rotation_interval_hours"].toInt(24);
    m_rotateOnIdle = encryption["rotate_on_idle"].toBool(false);
    m_idleThresholdHours = encryption["idle_threshold_hours"].toInt(1);
    
    QJsonObject session = encryption["session"].toObject();
    m_sessionTTLHours = session["ttl_hours"].toInt(24);
    m_messageLimitPerSession = session["message_limit"].toInt(10000);
    m_autoRenewSessions = session["auto_renew"].toBool(true);
    
    QJsonObject network = m_defaultConfig["network"].toObject();
    QJsonObject server = network["server"].toObject();
    m_serverHost = server["host"].toString("localhost");
    m_serverPort = server["port"].toInt(25565);
    m_useSSL = server["use_ssl"].toBool(false);
    m_connectionTimeoutSeconds = server["timeout_seconds"].toInt(30);
    
    QJsonObject connection = network["connection"].toObject();
    m_autoConnect = connection["auto_connect"].toBool(true);
    m_pingIntervalSeconds = connection["ping_interval_seconds"].toInt(60);
    
    QJsonObject ui = m_defaultConfig["ui"].toObject();
    m_language = ui["language"].toString("en_US");
    m_theme = ui["theme"].toString("dark");
    
    QJsonObject font = ui["font"].toObject();
    m_fontFamily = font["family"].toString("Segoe UI");
    m_fontSize = font["size"].toInt(13);
    
    QJsonObject chat = ui["chat"].toObject();
    m_showAvatars = chat["show_avatars"].toBool(true);
    m_showTimestamps = chat["show_timestamps"].toBool(true);
    m_messageGrouping = chat["message_grouping"].toBool(true);
    m_enterSendsMessage = chat["enter_sends_message"].toBool(true);
    
    QJsonObject notifications = ui["notifications"].toObject();
    m_notificationsEnabled = notifications["enabled"].toBool(true);
    m_soundEnabled = notifications["sound_enabled"].toBool(true);
    m_showNotificationPreview = notifications["show_preview"].toBool(true);
    
    QJsonObject security = m_defaultConfig["security"].toObject();
    QJsonObject profile = security["profile"].toObject();
    m_profileEncrypted = profile["encrypted"].toBool(true);
    
    QJsonObject sessionSec = security["session"].toObject();
    m_autoLock = sessionSec["auto_lock"].toBool(false);
    m_lockTimeoutMinutes = sessionSec["lock_timeout_minutes"].toInt(5);
    m_requirePasswordOnStart = sessionSec["require_password_on_start"].toBool(true);
    
    QJsonObject privacy = security["privacy"].toObject();
    m_readReceipts = privacy["read_receipts"].toBool(true);
    m_typingIndicators = privacy["typing_indicators"].toBool(true);
    m_showLastSeen = privacy["last_seen"].toBool(true);
    m_showEncryptionLevel = privacy["show_encryption_level"].toBool(true);
    
    QJsonObject retention = security["data_retention"].toObject();
    m_messageHistoryDays = retention["message_history_days"].toInt(365);
    m_autoDeleteMessages = retention["auto_delete_messages"].toBool(false);
    m_secureDelete = retention["secure_delete"].toBool(true);
    
    QJsonObject database = m_defaultConfig["database"].toObject();
    m_databasePath = database["path"].toString("rupie_messenger.db");
    
    QJsonObject dbEncryption = database["encryption"].toObject();
    m_databaseEncryptionEnabled = dbEncryption["enabled"].toBool(true);
    
    QJsonObject backup = database["backup"].toObject();
    m_databaseBackupEnabled = backup["enabled"].toBool(false);
    m_databaseBackupIntervalHours = backup["interval_hours"].toInt(24);
    
    QJsonObject logging = m_defaultConfig["logging"].toObject();
    m_loggingEnabled = logging["enabled"].toBool(true);
    m_loggingLevel = logging["level"].toString("info");
    
    QJsonObject logFile = logging["file"].toObject();
    m_logFilePath = logFile["path"].toString("logs/rupie_messenger.log");
    m_logMaxSizeMB = logFile["max_size_mb"].toInt(10);
    m_logMaxFiles = logFile["max_files"].toInt(5);
    m_logRotationEnabled = logFile["rotate"].toBool(true);
    
    QJsonObject window = ui["window"].toObject();
    m_windowWidth = window["width"].toInt(1100);
    m_windowHeight = window["height"].toInt(750);
    m_sidebarWidth = window["sidebar_width"].toInt(330);
    m_windowMaximized = window["maximized"].toBool(false);
    m_rememberWindowPosition = window["remember_position"].toBool(true);
    
    QJsonObject advanced = m_defaultConfig["advanced"].toObject();
    m_debugMode = advanced["debug_mode"].toBool(false);
    m_developerTools = advanced["developer_tools"].toBool(false);
    m_experimentalFeatures = advanced["experimental_features"].toBool(false);
    
    qDebug() << "[Config] Настройки по умолчанию загружены из JSON";
}

void Config::loadUserSettings()
{
    if (!m_settings) {
        qWarning() << "[Config] QSettings не инициализирован";
        return;
    }
    
    m_encryptionLevel = m_settings->value("encryption/level", m_encryptionLevel).toInt();
    m_autoKeyRotation = m_settings->value("encryption/auto_key_rotation", m_autoKeyRotation).toBool();
    m_keyRotationIntervalHours = m_settings->value("encryption/key_rotation_interval_hours", m_keyRotationIntervalHours).toInt();
    m_rotateOnIdle = m_settings->value("encryption/rotate_on_idle", m_rotateOnIdle).toBool();
    m_idleThresholdHours = m_settings->value("encryption/idle_threshold_hours", m_idleThresholdHours).toInt();
    m_sessionTTLHours = m_settings->value("encryption/session/ttl_hours", m_sessionTTLHours).toInt();
    m_messageLimitPerSession = m_settings->value("encryption/session/message_limit", m_messageLimitPerSession).toInt();
    m_autoRenewSessions = m_settings->value("encryption/session/auto_renew", m_autoRenewSessions).toBool();
    
    m_serverHost = m_settings->value("network/server/host", m_serverHost).toString();
    m_serverPort = m_settings->value("network/server/port", m_serverPort).toInt();
    m_useSSL = m_settings->value("network/server/use_ssl", m_useSSL).toBool();
    m_connectionTimeoutSeconds = m_settings->value("network/server/timeout_seconds", m_connectionTimeoutSeconds).toInt();
    m_autoConnect = m_settings->value("network/connection/auto_connect", m_autoConnect).toBool();
    m_pingIntervalSeconds = m_settings->value("network/connection/ping_interval_seconds", m_pingIntervalSeconds).toInt();
    
    m_language = m_settings->value("ui/language", m_language).toString();
    m_theme = m_settings->value("ui/theme", m_theme).toString();
    m_fontFamily = m_settings->value("ui/font/family", m_fontFamily).toString();
    m_fontSize = m_settings->value("ui/font/size", m_fontSize).toInt();
    m_showAvatars = m_settings->value("ui/chat/show_avatars", m_showAvatars).toBool();
    m_showTimestamps = m_settings->value("ui/chat/show_timestamps", m_showTimestamps).toBool();
    m_messageGrouping = m_settings->value("ui/chat/message_grouping", m_messageGrouping).toBool();
    m_enterSendsMessage = m_settings->value("ui/chat/enter_sends_message", m_enterSendsMessage).toBool();
    m_notificationsEnabled = m_settings->value("ui/notifications/enabled", m_notificationsEnabled).toBool();
    m_soundEnabled = m_settings->value("ui/notifications/sound_enabled", m_soundEnabled).toBool();
    m_showNotificationPreview = m_settings->value("ui/notifications/show_preview", m_showNotificationPreview).toBool();
    
    m_profileEncrypted = m_settings->value("security/profile/encrypted", m_profileEncrypted).toBool();
    m_autoLock = m_settings->value("security/session/auto_lock", m_autoLock).toBool();
    m_lockTimeoutMinutes = m_settings->value("security/session/lock_timeout_minutes", m_lockTimeoutMinutes).toInt();
    m_requirePasswordOnStart = m_settings->value("security/session/require_password_on_start", m_requirePasswordOnStart).toBool();
    m_readReceipts = m_settings->value("security/privacy/read_receipts", m_readReceipts).toBool();
    m_typingIndicators = m_settings->value("security/privacy/typing_indicators", m_typingIndicators).toBool();
    m_showLastSeen = m_settings->value("security/privacy/last_seen", m_showLastSeen).toBool();
    m_showEncryptionLevel = m_settings->value("security/privacy/show_encryption_level", m_showEncryptionLevel).toBool();
    m_messageHistoryDays = m_settings->value("security/data_retention/message_history_days", m_messageHistoryDays).toInt();
    m_autoDeleteMessages = m_settings->value("security/data_retention/auto_delete_messages", m_autoDeleteMessages).toBool();
    m_secureDelete = m_settings->value("security/data_retention/secure_delete", m_secureDelete).toBool();
    
    m_databasePath = m_settings->value("database/path", m_databasePath).toString();
    m_databaseEncryptionEnabled = m_settings->value("database/encryption/enabled", m_databaseEncryptionEnabled).toBool();
    m_databaseBackupEnabled = m_settings->value("database/backup/enabled", m_databaseBackupEnabled).toBool();
    m_databaseBackupIntervalHours = m_settings->value("database/backup/interval_hours", m_databaseBackupIntervalHours).toInt();
    
    m_loggingEnabled = m_settings->value("logging/enabled", m_loggingEnabled).toBool();
    m_loggingLevel = m_settings->value("logging/level", m_loggingLevel).toString();
    m_logFilePath = m_settings->value("logging/file/path", m_logFilePath).toString();
    m_logMaxSizeMB = m_settings->value("logging/file/max_size_mb", m_logMaxSizeMB).toInt();
    m_logMaxFiles = m_settings->value("logging/file/max_files", m_logMaxFiles).toInt();
    m_logRotationEnabled = m_settings->value("logging/file/rotate", m_logRotationEnabled).toBool();
    
    m_windowWidth = m_settings->value("ui/window/width", m_windowWidth).toInt();
    m_windowHeight = m_settings->value("ui/window/height", m_windowHeight).toInt();
    m_sidebarWidth = m_settings->value("ui/window/sidebar_width", m_sidebarWidth).toInt();
    m_windowMaximized = m_settings->value("ui/window/maximized", m_windowMaximized).toBool();
    m_rememberWindowPosition = m_settings->value("ui/window/remember_position", m_rememberWindowPosition).toBool();
    
    m_debugMode = m_settings->value("advanced/debug_mode", m_debugMode).toBool();
    m_developerTools = m_settings->value("advanced/developer_tools", m_developerTools).toBool();
    m_experimentalFeatures = m_settings->value("advanced/experimental_features", m_experimentalFeatures).toBool();
    
    qDebug() << "[Config] Пользовательские настройки загружены из QSettings";
}

void Config::saveToQSettings()
{
    if (!m_settings) {
        qWarning() << "[Config] QSettings не инициализирован";
        return;
    }
    
    // Шифрование
    m_settings->setValue("encryption/level", m_encryptionLevel);
    m_settings->setValue("encryption/auto_key_rotation", m_autoKeyRotation);
    m_settings->setValue("encryption/key_rotation_interval_hours", m_keyRotationIntervalHours);
    m_settings->setValue("encryption/rotate_on_idle", m_rotateOnIdle);
    m_settings->setValue("encryption/idle_threshold_hours", m_idleThresholdHours);
    m_settings->setValue("encryption/session/ttl_hours", m_sessionTTLHours);
    m_settings->setValue("encryption/session/message_limit", m_messageLimitPerSession);
    m_settings->setValue("encryption/session/auto_renew", m_autoRenewSessions);
    
    // Сеть
    m_settings->setValue("network/server/host", m_serverHost);
    m_settings->setValue("network/server/port", m_serverPort);
    m_settings->setValue("network/server/use_ssl", m_useSSL);
    m_settings->setValue("network/server/timeout_seconds", m_connectionTimeoutSeconds);
    m_settings->setValue("network/connection/auto_connect", m_autoConnect);
    m_settings->setValue("network/connection/ping_interval_seconds", m_pingIntervalSeconds);
    
    // UI
    m_settings->setValue("ui/language", m_language);
    m_settings->setValue("ui/theme", m_theme);
    m_settings->setValue("ui/font/family", m_fontFamily);
    m_settings->setValue("ui/font/size", m_fontSize);
    m_settings->setValue("ui/chat/show_avatars", m_showAvatars);
    m_settings->setValue("ui/chat/show_timestamps", m_showTimestamps);
    m_settings->setValue("ui/chat/message_grouping", m_messageGrouping);
    m_settings->setValue("ui/chat/enter_sends_message", m_enterSendsMessage);
    m_settings->setValue("ui/notifications/enabled", m_notificationsEnabled);
    m_settings->setValue("ui/notifications/sound_enabled", m_soundEnabled);
    m_settings->setValue("ui/notifications/show_preview", m_showNotificationPreview);
    
    // Безопасность
    m_settings->setValue("security/profile/encrypted", m_profileEncrypted);
    m_settings->setValue("security/session/auto_lock", m_autoLock);
    m_settings->setValue("security/session/lock_timeout_minutes", m_lockTimeoutMinutes);
    m_settings->setValue("security/session/require_password_on_start", m_requirePasswordOnStart);
    m_settings->setValue("security/privacy/read_receipts", m_readReceipts);
    m_settings->setValue("security/privacy/typing_indicators", m_typingIndicators);
    m_settings->setValue("security/privacy/last_seen", m_showLastSeen);
    m_settings->setValue("security/privacy/show_encryption_level", m_showEncryptionLevel);
    m_settings->setValue("security/data_retention/message_history_days", m_messageHistoryDays);
    m_settings->setValue("security/data_retention/auto_delete_messages", m_autoDeleteMessages);
    m_settings->setValue("security/data_retention/secure_delete", m_secureDelete);
    
    // База данных
    m_settings->setValue("database/path", m_databasePath);
    m_settings->setValue("database/encryption/enabled", m_databaseEncryptionEnabled);
    m_settings->setValue("database/backup/enabled", m_databaseBackupEnabled);
    m_settings->setValue("database/backup/interval_hours", m_databaseBackupIntervalHours);
    
    // Логирование
    m_settings->setValue("logging/enabled", m_loggingEnabled);
    m_settings->setValue("logging/level", m_loggingLevel);
    m_settings->setValue("logging/file/path", m_logFilePath);
    m_settings->setValue("logging/file/max_size_mb", m_logMaxSizeMB);
    m_settings->setValue("logging/file/max_files", m_logMaxFiles);
    m_settings->setValue("logging/file/rotate", m_logRotationEnabled);
    
    // Окно
    m_settings->setValue("ui/window/width", m_windowWidth);
    m_settings->setValue("ui/window/height", m_windowHeight);
    m_settings->setValue("ui/window/sidebar_width", m_sidebarWidth);
    m_settings->setValue("ui/window/maximized", m_windowMaximized);
    m_settings->setValue("ui/window/remember_position", m_rememberWindowPosition);
    
    // Продвинутые
    m_settings->setValue("advanced/debug_mode", m_debugMode);
    m_settings->setValue("advanced/developer_tools", m_developerTools);
    m_settings->setValue("advanced/experimental_features", m_experimentalFeatures);
    
    // Немедленно сохраняем на диск
    m_settings->sync();
}

void Config::initQSettings()
{
    // Удаляем старый QSettings если есть
    if (m_settings) {
        m_settings->sync();
        delete m_settings;
        m_settings = nullptr;
    }
    
    // ИСПРАВЛЕНИЕ: Используем надежный путь для настроек
    // Сначала пытаемся использовать AppDataLocation
    QString appDataPath = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    
    // Если AppDataLocation недоступен, используем HomeLocation
    if (appDataPath.isEmpty()) {
        appDataPath = QStandardPaths::writableLocation(QStandardPaths::HomeLocation) + "/.rupie_messenger";
    }
    
    // Явно создаем директорию
    QDir dir(appDataPath);
    if (!dir.exists()) {
        if (!dir.mkpath(".")) {
            qCritical() << "[Config] ✗ Не удалось создать директорию:" << appDataPath;
            // Fallback: используем временную директорию
            appDataPath = QStandardPaths::writableLocation(QStandardPaths::TempLocation) + "/rupie_messenger";
            dir.setPath(appDataPath);
            dir.mkpath(".");
            qWarning() << "[Config] Используем fallback путь:" << appDataPath;
        }
    }
    
    QString settingsPath = appDataPath + "/settings.ini";
    
    // Проверяем, что директория доступна для записи
    QFile testFile(appDataPath + "/test_write.tmp");
    if (!testFile.open(QIODevice::WriteOnly)) {
        qCritical() << "[Config] ✗ Директория недоступна для записи:" << appDataPath;
        // Fallback на временную директорию
        appDataPath = QStandardPaths::writableLocation(QStandardPaths::TempLocation) + "/rupie_messenger";
        dir.setPath(appDataPath);
        dir.mkpath(".");
        settingsPath = appDataPath + "/settings.ini";
        qWarning() << "[Config] Используем fallback путь:" << appDataPath;
    } else {
        testFile.close();
        testFile.remove();
    }
    
    m_settings = new QSettings(settingsPath, QSettings::IniFormat);
    
    // Проверяем статус QSettings
    if (m_settings->status() != QSettings::NoError) {
        qCritical() << "[Config] ✗ Ошибка создания QSettings:" << m_settings->status();
        delete m_settings;
        m_settings = nullptr;
        return;
    }
    
    qDebug() << "[Config] ✓ QSettings инициализирован:" << settingsPath;
    qDebug() << "[Config]   Статус:" << m_settings->status();
}

QString Config::getAppDataPath() const
{
    QString path = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (path.isEmpty()) {
        path = QStandardPaths::writableLocation(QStandardPaths::HomeLocation) + "/.rupie_messenger";
    }
    QDir().mkpath(path);
    return path;
}

// ==================== ГЕТТЕРЫ И СЕТТЕРЫ (ШИФРОВАНИЕ) ====================
int Config::encryptionLevel() const
{
    QMutexLocker locker(&m_mutex);
    return m_encryptionLevel;
}

void Config::setEncryptionLevel(int level)
{
    QMutexLocker locker(&m_mutex);
    if (m_encryptionLevel != level && level >= 1 && level <= 4) {
        m_encryptionLevel = level;
        saveToQSettings();
        emit encryptionLevelChanged(level);
        emit settingsChanged();
    }
}

QString Config::encryptionLevelName() const
{
    QMutexLocker locker(&m_mutex);
    switch (m_encryptionLevel) {
        case 1: return "COMMERCIAL";
        case 2: return "GOVERNMENT";
        case 3: return "MILITARY_GRADE";
        case 4: return "QUANTUM_IMMUNE";
        default: return "UNKNOWN";
    }
}

bool Config::autoKeyRotation() const
{
    QMutexLocker locker(&m_mutex);
    return m_autoKeyRotation;
}

void Config::setAutoKeyRotation(bool enabled)
{
    QMutexLocker locker(&m_mutex);
    if (m_autoKeyRotation != enabled) {
        m_autoKeyRotation = enabled;
        saveToQSettings();
        emit settingsChanged();
    }
}

int Config::keyRotationIntervalHours() const
{
    QMutexLocker locker(&m_mutex);
    return m_keyRotationIntervalHours;
}

void Config::setKeyRotationIntervalHours(int hours)
{
    QMutexLocker locker(&m_mutex);
    if (m_keyRotationIntervalHours != hours && hours > 0) {
        m_keyRotationIntervalHours = hours;
        saveToQSettings();
        emit settingsChanged();
    }
}

bool Config::rotateOnIdle() const
{
    QMutexLocker locker(&m_mutex);
    return m_rotateOnIdle;
}

void Config::setRotateOnIdle(bool enabled)
{
    QMutexLocker locker(&m_mutex);
    if (m_rotateOnIdle != enabled) {
        m_rotateOnIdle = enabled;
        saveToQSettings();
        emit settingsChanged();
    }
}

int Config::idleThresholdHours() const
{
    QMutexLocker locker(&m_mutex);
    return m_idleThresholdHours;
}

void Config::setIdleThresholdHours(int hours)
{
    QMutexLocker locker(&m_mutex);
    if (m_idleThresholdHours != hours && hours > 0) {
        m_idleThresholdHours = hours;
        saveToQSettings();
        emit settingsChanged();
    }
}

int Config::sessionTTLHours() const
{
    QMutexLocker locker(&m_mutex);
    return m_sessionTTLHours;
}

void Config::setSessionTTLHours(int hours)
{
    QMutexLocker locker(&m_mutex);
    if (m_sessionTTLHours != hours && hours > 0) {
        m_sessionTTLHours = hours;
        saveToQSettings();
        emit settingsChanged();
    }
}

int Config::messageLimitPerSession() const
{
    QMutexLocker locker(&m_mutex);
    return m_messageLimitPerSession;
}

void Config::setMessageLimitPerSession(int limit)
{
    QMutexLocker locker(&m_mutex);
    if (m_messageLimitPerSession != limit && limit > 0) {
        m_messageLimitPerSession = limit;
        saveToQSettings();
        emit settingsChanged();
    }
}

bool Config::autoRenewSessions() const
{
    QMutexLocker locker(&m_mutex);
    return m_autoRenewSessions;
}

void Config::setAutoRenewSessions(bool enabled)
{
    QMutexLocker locker(&m_mutex);
    if (m_autoRenewSessions != enabled) {
        m_autoRenewSessions = enabled;
        saveToQSettings();
        emit settingsChanged();
    }
}

// ==================== ГЕТТЕРЫ И СЕТТЕРЫ (СЕТЬ) ====================
QString Config::serverHost() const
{
    QMutexLocker locker(&m_mutex);
    return m_serverHost;
}

void Config::setServerHost(const QString& host)
{
    QMutexLocker locker(&m_mutex);
    if (m_serverHost != host && !host.isEmpty()) {
        m_serverHost = host;
        saveToQSettings();
        emit networkSettingsChanged();
        emit settingsChanged();
    }
}

quint16 Config::serverPort() const
{
    QMutexLocker locker(&m_mutex);
    return m_serverPort;
}

void Config::setServerPort(quint16 port)
{
    QMutexLocker locker(&m_mutex);
    if (m_serverPort != port && port > 0) {
        m_serverPort = port;
        saveToQSettings();
        emit networkSettingsChanged();
        emit settingsChanged();
    }
}

bool Config::useSSL() const
{
    QMutexLocker locker(&m_mutex);
    return m_useSSL;
}

void Config::setUseSSL(bool enabled)
{
    QMutexLocker locker(&m_mutex);
    if (m_useSSL != enabled) {
        m_useSSL = enabled;
        saveToQSettings();
        emit networkSettingsChanged();
        emit settingsChanged();
    }
}

int Config::connectionTimeoutSeconds() const
{
    QMutexLocker locker(&m_mutex);
    return m_connectionTimeoutSeconds;
}

void Config::setConnectionTimeoutSeconds(int seconds)
{
    QMutexLocker locker(&m_mutex);
    if (m_connectionTimeoutSeconds != seconds && seconds > 0) {
        m_connectionTimeoutSeconds = seconds;
        saveToQSettings();
        emit networkSettingsChanged();
        emit settingsChanged();
    }
}

bool Config::autoConnect() const
{
    QMutexLocker locker(&m_mutex);
    return m_autoConnect;
}

void Config::setAutoConnect(bool enabled)
{
    QMutexLocker locker(&m_mutex);
    if (m_autoConnect != enabled) {
        m_autoConnect = enabled;
        saveToQSettings();
        emit networkSettingsChanged();
        emit settingsChanged();
    }
}

int Config::pingIntervalSeconds() const
{
    QMutexLocker locker(&m_mutex);
    return m_pingIntervalSeconds;
}

void Config::setPingIntervalSeconds(int seconds)
{
    QMutexLocker locker(&m_mutex);
    if (m_pingIntervalSeconds != seconds && seconds > 0) {
        m_pingIntervalSeconds = seconds;
        saveToQSettings();
        emit networkSettingsChanged();
        emit settingsChanged();
    }
}

// ==================== ГЕТТЕРЫ И СЕТТЕРЫ (UI) ====================
QString Config::language() const
{
    QMutexLocker locker(&m_mutex);
    return m_language;
}

void Config::setLanguage(const QString& lang)
{
    QMutexLocker locker(&m_mutex);
    if (m_language != lang && !lang.isEmpty()) {
        m_language = lang;
        saveToQSettings();
        emit languageChanged(lang);
        emit settingsChanged();
    }
}

QString Config::theme() const
{
    QMutexLocker locker(&m_mutex);
    return m_theme;
}

void Config::setTheme(const QString& theme)
{
    QMutexLocker locker(&m_mutex);
    if (m_theme != theme && !theme.isEmpty()) {
        m_theme = theme;
        saveToQSettings();
        emit themeChanged(theme);
        emit settingsChanged();
    }
}

QString Config::fontFamily() const
{
    QMutexLocker locker(&m_mutex);
    return m_fontFamily;
}

void Config::setFontFamily(const QString& family)
{
    QMutexLocker locker(&m_mutex);
    if (m_fontFamily != family && !family.isEmpty()) {
        m_fontFamily = family;
        saveToQSettings();
        emit uiSettingsChanged();
        emit settingsChanged();
    }
}

int Config::fontSize() const
{
    QMutexLocker locker(&m_mutex);
    return m_fontSize;
}

void Config::setFontSize(int size)
{
    QMutexLocker locker(&m_mutex);
    if (m_fontSize != size && size > 0) {
        m_fontSize = size;
        saveToQSettings();
        emit uiSettingsChanged();
        emit settingsChanged();
    }
}

bool Config::showAvatars() const
{
    QMutexLocker locker(&m_mutex);
    return m_showAvatars;
}

void Config::setShowAvatars(bool show)
{
    QMutexLocker locker(&m_mutex);
    if (m_showAvatars != show) {
        m_showAvatars = show;
        saveToQSettings();
        emit uiSettingsChanged();
        emit settingsChanged();
    }
}

bool Config::showTimestamps() const
{
    QMutexLocker locker(&m_mutex);
    return m_showTimestamps;
}

void Config::setShowTimestamps(bool show)
{
    QMutexLocker locker(&m_mutex);
    if (m_showTimestamps != show) {
        m_showTimestamps = show;
        saveToQSettings();
        emit uiSettingsChanged();
        emit settingsChanged();
    }
}

bool Config::messageGrouping() const
{
    QMutexLocker locker(&m_mutex);
    return m_messageGrouping;
}

void Config::setMessageGrouping(bool enabled)
{
    QMutexLocker locker(&m_mutex);
    if (m_messageGrouping != enabled) {
        m_messageGrouping = enabled;
        saveToQSettings();
        emit uiSettingsChanged();
        emit settingsChanged();
    }
}

bool Config::enterSendsMessage() const
{
    QMutexLocker locker(&m_mutex);
    return m_enterSendsMessage;
}

void Config::setEnterSendsMessage(bool enabled)
{
    QMutexLocker locker(&m_mutex);
    if (m_enterSendsMessage != enabled) {
        m_enterSendsMessage = enabled;
        saveToQSettings();
        emit uiSettingsChanged();
        emit settingsChanged();
    }
}

bool Config::notificationsEnabled() const
{
    QMutexLocker locker(&m_mutex);
    return m_notificationsEnabled;
}

void Config::setNotificationsEnabled(bool enabled)
{
    QMutexLocker locker(&m_mutex);
    if (m_notificationsEnabled != enabled) {
        m_notificationsEnabled = enabled;
        saveToQSettings();
        emit uiSettingsChanged();
        emit settingsChanged();
    }
}

bool Config::soundEnabled() const
{
    QMutexLocker locker(&m_mutex);
    return m_soundEnabled;
}

void Config::setSoundEnabled(bool enabled)
{
    QMutexLocker locker(&m_mutex);
    if (m_soundEnabled != enabled) {
        m_soundEnabled = enabled;
        saveToQSettings();
        emit uiSettingsChanged();
        emit settingsChanged();
    }
}

bool Config::showNotificationPreview() const
{
    QMutexLocker locker(&m_mutex);
    return m_showNotificationPreview;
}

void Config::setShowNotificationPreview(bool show)
{
    QMutexLocker locker(&m_mutex);
    if (m_showNotificationPreview != show) {
        m_showNotificationPreview = show;
        saveToQSettings();
        emit uiSettingsChanged();
        emit settingsChanged();
    }
}

// ==================== ГЕТТЕРЫ И СЕТТЕРЫ (БЕЗОПАСНОСТЬ) ====================
bool Config::profileEncrypted() const
{
    QMutexLocker locker(&m_mutex);
    return m_profileEncrypted;
}

void Config::setProfileEncrypted(bool enabled)
{
    QMutexLocker locker(&m_mutex);
    if (m_profileEncrypted != enabled) {
        m_profileEncrypted = enabled;
        saveToQSettings();
        emit securitySettingsChanged();
        emit settingsChanged();
    }
}

bool Config::autoLock() const
{
    QMutexLocker locker(&m_mutex);
    return m_autoLock;
}

void Config::setAutoLock(bool enabled)
{
    QMutexLocker locker(&m_mutex);
    if (m_autoLock != enabled) {
        m_autoLock = enabled;
        saveToQSettings();
        emit securitySettingsChanged();
        emit settingsChanged();
    }
}

int Config::lockTimeoutMinutes() const
{
    QMutexLocker locker(&m_mutex);
    return m_lockTimeoutMinutes;
}

void Config::setLockTimeoutMinutes(int minutes)
{
    QMutexLocker locker(&m_mutex);
    if (m_lockTimeoutMinutes != minutes && minutes >= 0) {
        m_lockTimeoutMinutes = minutes;
        saveToQSettings();
        emit securitySettingsChanged();
        emit settingsChanged();
    }
}

bool Config::requirePasswordOnStart() const
{
    QMutexLocker locker(&m_mutex);
    return m_requirePasswordOnStart;
}

void Config::setRequirePasswordOnStart(bool required)
{
    QMutexLocker locker(&m_mutex);
    if (m_requirePasswordOnStart != required) {
        m_requirePasswordOnStart = required;
        saveToQSettings();
        emit securitySettingsChanged();
        emit settingsChanged();
    }
}

bool Config::readReceipts() const
{
    QMutexLocker locker(&m_mutex);
    return m_readReceipts;
}

void Config::setReadReceipts(bool enabled)
{
    QMutexLocker locker(&m_mutex);
    if (m_readReceipts != enabled) {
        m_readReceipts = enabled;
        saveToQSettings();
        emit securitySettingsChanged();
        emit settingsChanged();
    }
}

bool Config::typingIndicators() const
{
    QMutexLocker locker(&m_mutex);
    return m_typingIndicators;
}

void Config::setTypingIndicators(bool enabled)
{
    QMutexLocker locker(&m_mutex);
    if (m_typingIndicators != enabled) {
        m_typingIndicators = enabled;
        saveToQSettings();
        emit securitySettingsChanged();
        emit settingsChanged();
    }
}

bool Config::showLastSeen() const
{
    QMutexLocker locker(&m_mutex);
    return m_showLastSeen;
}

void Config::setShowLastSeen(bool show)
{
    QMutexLocker locker(&m_mutex);
    if (m_showLastSeen != show) {
        m_showLastSeen = show;
        saveToQSettings();
        emit securitySettingsChanged();
        emit settingsChanged();
    }
}

bool Config::showEncryptionLevel() const
{
    QMutexLocker locker(&m_mutex);
    return m_showEncryptionLevel;
}

void Config::setShowEncryptionLevel(bool show)
{
    QMutexLocker locker(&m_mutex);
    if (m_showEncryptionLevel != show) {
        m_showEncryptionLevel = show;
        saveToQSettings();
        emit securitySettingsChanged();
        emit settingsChanged();
    }
}

int Config::messageHistoryDays() const
{
    QMutexLocker locker(&m_mutex);
    return m_messageHistoryDays;
}

void Config::setMessageHistoryDays(int days)
{
    QMutexLocker locker(&m_mutex);
    if (m_messageHistoryDays != days && days > 0) {
        m_messageHistoryDays = days;
        saveToQSettings();
        emit securitySettingsChanged();
        emit settingsChanged();
    }
}

bool Config::autoDeleteMessages() const
{
    QMutexLocker locker(&m_mutex);
    return m_autoDeleteMessages;
}

void Config::setAutoDeleteMessages(bool enabled)
{
    QMutexLocker locker(&m_mutex);
    if (m_autoDeleteMessages != enabled) {
        m_autoDeleteMessages = enabled;
        saveToQSettings();
        emit securitySettingsChanged();
        emit settingsChanged();
    }
}

bool Config::secureDelete() const
{
    QMutexLocker locker(&m_mutex);
    return m_secureDelete;
}

void Config::setSecureDelete(bool enabled)
{
    QMutexLocker locker(&m_mutex);
    if (m_secureDelete != enabled) {
        m_secureDelete = enabled;
        saveToQSettings();
        emit securitySettingsChanged();
        emit settingsChanged();
    }
}

// ==================== ГЕТТЕРЫ И СЕТТЕРЫ (БАЗА ДАННЫХ) ====================
QString Config::databasePath() const
{
    QMutexLocker locker(&m_mutex);
    return m_databasePath;
}

void Config::setDatabasePath(const QString& path)
{
    QMutexLocker locker(&m_mutex);
    if (m_databasePath != path && !path.isEmpty()) {
        m_databasePath = path;
        saveToQSettings();
        emit settingsChanged();
    }
}

bool Config::databaseEncryptionEnabled() const
{
    QMutexLocker locker(&m_mutex);
    return m_databaseEncryptionEnabled;
}

void Config::setDatabaseEncryptionEnabled(bool enabled)
{
    QMutexLocker locker(&m_mutex);
    if (m_databaseEncryptionEnabled != enabled) {
        m_databaseEncryptionEnabled = enabled;
        saveToQSettings();
        emit settingsChanged();
    }
}

bool Config::databaseBackupEnabled() const
{
    QMutexLocker locker(&m_mutex);
    return m_databaseBackupEnabled;
}

void Config::setDatabaseBackupEnabled(bool enabled)
{
    QMutexLocker locker(&m_mutex);
    if (m_databaseBackupEnabled != enabled) {
        m_databaseBackupEnabled = enabled;
        saveToQSettings();
        emit settingsChanged();
    }
}

int Config::databaseBackupIntervalHours() const
{
    QMutexLocker locker(&m_mutex);
    return m_databaseBackupIntervalHours;
}

void Config::setDatabaseBackupIntervalHours(int hours)
{
    QMutexLocker locker(&m_mutex);
    if (m_databaseBackupIntervalHours != hours && hours > 0) {
        m_databaseBackupIntervalHours = hours;
        saveToQSettings();
        emit settingsChanged();
    }
}

// ==================== ГЕТТЕРЫ И СЕТТЕРЫ (ЛОГИРОВАНИЕ) ====================
bool Config::loggingEnabled() const
{
    QMutexLocker locker(&m_mutex);
    return m_loggingEnabled;
}

void Config::setLoggingEnabled(bool enabled)
{
    QMutexLocker locker(&m_mutex);
    if (m_loggingEnabled != enabled) {
        m_loggingEnabled = enabled;
        saveToQSettings();
        emit settingsChanged();
    }
}

QString Config::loggingLevel() const
{
    QMutexLocker locker(&m_mutex);
    return m_loggingLevel;
}

void Config::setLoggingLevel(const QString& level)
{
    QMutexLocker locker(&m_mutex);
    if (m_loggingLevel != level && !level.isEmpty()) {
        m_loggingLevel = level;
        saveToQSettings();
        emit settingsChanged();
    }
}

QString Config::logFilePath() const
{
    QMutexLocker locker(&m_mutex);
    return m_logFilePath;
}

void Config::setLogFilePath(const QString& path)
{
    QMutexLocker locker(&m_mutex);
    if (m_logFilePath != path && !path.isEmpty()) {
        m_logFilePath = path;
        saveToQSettings();
        emit settingsChanged();
    }
}

int Config::logMaxSizeMB() const
{
    QMutexLocker locker(&m_mutex);
    return m_logMaxSizeMB;
}

void Config::setLogMaxSizeMB(int size)
{
    QMutexLocker locker(&m_mutex);
    if (m_logMaxSizeMB != size && size > 0) {
        m_logMaxSizeMB = size;
        saveToQSettings();
        emit settingsChanged();
    }
}

int Config::logMaxFiles() const
{
    QMutexLocker locker(&m_mutex);
    return m_logMaxFiles;
}

void Config::setLogMaxFiles(int count)
{
    QMutexLocker locker(&m_mutex);
    if (m_logMaxFiles != count && count > 0) {
        m_logMaxFiles = count;
        saveToQSettings();
        emit settingsChanged();
    }
}

bool Config::logRotationEnabled() const
{
    QMutexLocker locker(&m_mutex);
    return m_logRotationEnabled;
}

void Config::setLogRotationEnabled(bool enabled)
{
    QMutexLocker locker(&m_mutex);
    if (m_logRotationEnabled != enabled) {
        m_logRotationEnabled = enabled;
        saveToQSettings();
        emit settingsChanged();
    }
}

// ==================== ГЕТТЕРЫ И СЕТТЕРЫ (ОКНО) ====================
int Config::windowWidth() const
{
    QMutexLocker locker(&m_mutex);
    return m_windowWidth;
}

void Config::setWindowWidth(int width)
{
    QMutexLocker locker(&m_mutex);
    if (m_windowWidth != width && width > 0) {
        m_windowWidth = width;
        saveToQSettings();
        emit settingsChanged();
    }
}

int Config::windowHeight() const
{
    QMutexLocker locker(&m_mutex);
    return m_windowHeight;
}

void Config::setWindowHeight(int height)
{
    QMutexLocker locker(&m_mutex);
    if (m_windowHeight != height && height > 0) {
        m_windowHeight = height;
        saveToQSettings();
        emit settingsChanged();
    }
}

int Config::sidebarWidth() const
{
    QMutexLocker locker(&m_mutex);
    return m_sidebarWidth;
}

void Config::setSidebarWidth(int width)
{
    QMutexLocker locker(&m_mutex);
    if (m_sidebarWidth != width && width > 0) {
        m_sidebarWidth = width;
        saveToQSettings();
        emit settingsChanged();
    }
}

bool Config::windowMaximized() const
{
    QMutexLocker locker(&m_mutex);
    return m_windowMaximized;
}

void Config::setWindowMaximized(bool maximized)
{
    QMutexLocker locker(&m_mutex);
    if (m_windowMaximized != maximized) {
        m_windowMaximized = maximized;
        saveToQSettings();
        emit settingsChanged();
    }
}

bool Config::rememberWindowPosition() const
{
    QMutexLocker locker(&m_mutex);
    return m_rememberWindowPosition;
}

void Config::setRememberWindowPosition(bool remember)
{
    QMutexLocker locker(&m_mutex);
    if (m_rememberWindowPosition != remember) {
        m_rememberWindowPosition = remember;
        saveToQSettings();
        emit settingsChanged();
    }
}

// ==================== ГЕТТЕРЫ И СЕТТЕРЫ (ПРОДВИНУТЫЕ) ====================
bool Config::debugMode() const
{
    QMutexLocker locker(&m_mutex);
    return m_debugMode;
}

void Config::setDebugMode(bool enabled)
{
    QMutexLocker locker(&m_mutex);
    if (m_debugMode != enabled) {
        m_debugMode = enabled;
        saveToQSettings();
        emit settingsChanged();
    }
}

bool Config::developerTools() const
{
    QMutexLocker locker(&m_mutex);
    return m_developerTools;
}

void Config::setDeveloperTools(bool enabled)
{
    QMutexLocker locker(&m_mutex);
    if (m_developerTools != enabled) {
        m_developerTools = enabled;
        saveToQSettings();
        emit settingsChanged();
    }
}

bool Config::experimentalFeatures() const
{
    QMutexLocker locker(&m_mutex);
    return m_experimentalFeatures;
}

void Config::setExperimentalFeatures(bool enabled)
{
    QMutexLocker locker(&m_mutex);
    if (m_experimentalFeatures != enabled) {
        m_experimentalFeatures = enabled;
        saveToQSettings();
        emit settingsChanged();
    }
}

// ==================== УТИЛИТЫ ====================
QVariant Config::value(const QString& key, const QVariant& defaultValue) const
{
    QMutexLocker locker(&m_mutex);
    if (!m_settings) {
        return defaultValue;
    }
    return m_settings->value(key, defaultValue);
}

void Config::setValue(const QString& key, const QVariant& value)
{
    QMutexLocker locker(&m_mutex);
    if (!m_settings) {
        qWarning() << "[Config] QSettings не инициализирован";
        return;
    }
    m_settings->setValue(key, value);
    m_settings->sync();
    emit settingsChanged();
}

void Config::resetToDefaults()
{
    QMutexLocker locker(&m_mutex);
    loadDefaults();
    saveToQSettings();
    emit settingsChanged();
    qDebug() << "[Config] Настройки сброшены к значениям по умолчанию";
}

QString Config::settingsFilePath() const
{
    QMutexLocker locker(&m_mutex);
    if (!m_settings) {
        return QString();
    }
    return m_settings->fileName();
}

QString Config::defaultSettingsFilePath() const
{
    return ":/config/default_settings.json";
}