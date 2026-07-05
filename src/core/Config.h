#pragma once

#include <QObject>
#include <QString>
#include <QJsonObject>
#include <QMutex>
#include <QSettings>
#include <QStandardPaths>
#include <QDir>

/**
 * @brief Config — синглтон для управления всеми настройками приложения RUPIE Messenger.
 * 
 * Архитектурная роль:
 * 1. Хранит все настройки приложения (сеть, шифрование, UI, БД, безопасность).
 * 2. Загружает настройки по умолчанию из default_settings.json.
 * 3. Перезаписывает пользовательскими настройками из QSettings.
 * 4. Сохраняет изменения в QSettings (INI файл в AppData).
 * 5. Уведомляет другие компоненты об изменениях через сигналы.
 * 6. Потокобезопасен (использует QMutex для защиты от гонок данных).
 * 
 * Принцип работы:
 * - При первом запуске загружаются настройки из JSON (default_settings.json).
 * - При последующих запусках загружаются из QSettings (перезаписывают JSON).
 * - При изменении настроек через сеттеры, они сохраняются в QSettings.
 * - Другие компоненты могут слушать сигналы (settingsChanged, encryptionLevelChanged и т.д.).
 */
class Config : public QObject
{
    Q_OBJECT

    // ==================== СВОЙСТВА ДЛЯ QT METAOBJECT ====================
    
    Q_PROPERTY(int encryptionLevel READ encryptionLevel WRITE setEncryptionLevel NOTIFY encryptionLevelChanged)
    Q_PROPERTY(QString language READ language WRITE setLanguage NOTIFY languageChanged)
    Q_PROPERTY(bool autoKeyRotation READ autoKeyRotation WRITE setAutoKeyRotation NOTIFY settingsChanged)
    Q_PROPERTY(int keyRotationIntervalHours READ keyRotationIntervalHours WRITE setKeyRotationIntervalHours NOTIFY settingsChanged)
    Q_PROPERTY(int sessionTTLHours READ sessionTTLHours WRITE setSessionTTLHours NOTIFY settingsChanged)
    Q_PROPERTY(int messageLimitPerSession READ messageLimitPerSession WRITE setMessageLimitPerSession NOTIFY settingsChanged)

public:
    // ==================== УРОВНИ ШИФРОВАНИЯ ====================
    
    enum EncryptionLevel {
        LevelCommercial = 1,      ///< COMMERCIAL: PBKDF2 (100k итераций)
        LevelGovernment = 2,      ///< GOVERNMENT: Argon2id INTERACTIVE
        LevelMilitary = 3,        ///< MILITARY_GRADE: Argon2id MODERATE
        LevelQuantumImmune = 4    ///< QUANTUM_IMMUNE: Argon2id SENSITIVE
    };
    Q_ENUM(EncryptionLevel)

    // ==================== СИНГЛТОН ====================
    
    /// Получение единственного экземпляра Config
    static Config& instance();
    
    // Запрещаем копирование
    Config(const Config&) = delete;
    Config& operator=(const Config&) = delete;

    // ==================== ИНИЦИАЛИЗАЦИЯ ====================
    
    /**
     * @brief Инициализация Config (загрузка настроек).
     * Вызывается один раз при старте приложения.
     */
    void initialize();
    
    /**
     * @brief Проверка, инициализирован ли Config.
     */
    bool isInitialized() const;

    // ==================== ГЕТТЕРЫ И СЕТТЕРЫ (ШИФРОВАНИЕ) ====================
    
    /// Уровень шифрования (1-4)
    int encryptionLevel() const;
    void setEncryptionLevel(int level);
    
    /// Название уровня шифрования (COMMERCIAL, GOVERNMENT и т.д.)
    QString encryptionLevelName() const;
    
    /// Автоматическая ротация ключей
    bool autoKeyRotation() const;
    void setAutoKeyRotation(bool enabled);
    
    /// Интервал ротации ключей (в часах)
    int keyRotationIntervalHours() const;
    void setKeyRotationIntervalHours(int hours);
    
    /// Ротация при неактивности
    bool rotateOnIdle() const;
    void setRotateOnIdle(bool enabled);
    
    /// Порог неактивности (в часах)
    int idleThresholdHours() const;
    void setIdleThresholdHours(int hours);
    
    /// TTL сессии (в часах)
    int sessionTTLHours() const;
    void setSessionTTLHours(int hours);
    
    /// Лимит сообщений на сессию
    int messageLimitPerSession() const;
    void setMessageLimitPerSession(int limit);
    
    /// Автоматическое продление сессий
    bool autoRenewSessions() const;
    void setAutoRenewSessions(bool enabled);

    // ==================== ГЕТТЕРЫ И СЕТТЕРЫ (СЕТЬ) ====================
    
    /// Адрес сервера
    QString serverHost() const;
    void setServerHost(const QString& host);
    
    /// Порт сервера
    quint16 serverPort() const;
    void setServerPort(quint16 port);
    
    /// Использовать SSL
    bool useSSL() const;
    void setUseSSL(bool enabled);
    
    /// Таймаут подключения (в секундах)
    int connectionTimeoutSeconds() const;
    void setConnectionTimeoutSeconds(int seconds);
    
    /// Автоматическое подключение
    bool autoConnect() const;
    void setAutoConnect(bool enabled);
    
    /// Интервал ping (в секундах)
    int pingIntervalSeconds() const;
    void setPingIntervalSeconds(int seconds);

    // ==================== ГЕТТЕРЫ И СЕТТЕРЫ (UI) ====================
    
    /// Язык интерфейса (en_US, ru_RU, zh_CN и т.д.)
    QString language() const;
    void setLanguage(const QString& lang);
    
    /// Тема (dark, light)
    QString theme() const;
    void setTheme(const QString& theme);
    
    /// Семейство шрифтов
    QString fontFamily() const;
    void setFontFamily(const QString& family);
    
    /// Размер шрифта
    int fontSize() const;
    void setFontSize(int size);
    
    /// Показывать аватарки в чате
    bool showAvatars() const;
    void setShowAvatars(bool show);
    
    /// Показывать временные метки
    bool showTimestamps() const;
    void setShowTimestamps(bool show);
    
    /// Группировка сообщений
    bool messageGrouping() const;
    void setMessageGrouping(bool enabled);
    
    /// Enter отправляет сообщение
    bool enterSendsMessage() const;
    void setEnterSendsMessage(bool enabled);
    
    /// Уведомления включены
    bool notificationsEnabled() const;
    void setNotificationsEnabled(bool enabled);
    
    /// Звук уведомлений
    bool soundEnabled() const;
    void setSoundEnabled(bool enabled);
    
    /// Превью сообщений в уведомлениях
    bool showNotificationPreview() const;
    void setShowNotificationPreview(bool show);

    // ==================== ГЕТТЕРЫ И СЕТТЕРЫ (БЕЗОПАСНОСТЬ) ====================
    
    /// Шифрование профиля
    bool profileEncrypted() const;
    void setProfileEncrypted(bool enabled);
    
    /// Автоблокировка
    bool autoLock() const;
    void setAutoLock(bool enabled);
    
    /// Таймаут автоблокировки (в минутах)
    int lockTimeoutMinutes() const;
    void setLockTimeoutMinutes(int minutes);
    
    /// Требовать пароль при запуске
    bool requirePasswordOnStart() const;
    void setRequirePasswordOnStart(bool required);
    
    /// Читать чеки (галочки прочтения)
    bool readReceipts() const;
    void setReadReceipts(bool enabled);
    
    /// Индикаторы набора текста
    bool typingIndicators() const;
    void setTypingIndicators(bool enabled);
    
    /// Показывать "был в сети"
    bool showLastSeen() const;
    void setShowLastSeen(bool show);
    
    /// Показывать уровень шифрования
    bool showEncryptionLevel() const;
    void setShowEncryptionLevel(bool show);
    
    /// История сообщений (в днях)
    int messageHistoryDays() const;
    void setMessageHistoryDays(int days);
    
    /// Автоудаление сообщений
    bool autoDeleteMessages() const;
    void setAutoDeleteMessages(bool enabled);
    
    /// Безопасное удаление
    bool secureDelete() const;
    void setSecureDelete(bool enabled);

    // ==================== ГЕТТЕРЫ И СЕТТЕРЫ (БАЗА ДАННЫХ) ====================
    
    /// Путь к базе данных
    QString databasePath() const;
    void setDatabasePath(const QString& path);
    
    /// Шифрование БД
    bool databaseEncryptionEnabled() const;
    void setDatabaseEncryptionEnabled(bool enabled);
    
    /// Автобэкап БД
    bool databaseBackupEnabled() const;
    void setDatabaseBackupEnabled(bool enabled);
    
    /// Интервал бэкапа (в часах)
    int databaseBackupIntervalHours() const;
    void setDatabaseBackupIntervalHours(int hours);

    // ==================== ГЕТТЕРЫ И СЕТТЕРЫ (ЛОГИРОВАНИЕ) ====================
    
    /// Логирование включено
    bool loggingEnabled() const;
    void setLoggingEnabled(bool enabled);
    
    /// Уровень логирования (debug, info, warning, error, critical)
    QString loggingLevel() const;
    void setLoggingLevel(const QString& level);
    
    /// Путь к лог-файлу
    QString logFilePath() const;
    void setLogFilePath(const QString& path);
    
    /// Максимальный размер лог-файла (в МБ)
    int logMaxSizeMB() const;
    void setLogMaxSizeMB(int size);
    
    /// Максимальное количество лог-файлов
    int logMaxFiles() const;
    void setLogMaxFiles(int count);
    
    /// Ротация логов
    bool logRotationEnabled() const;
    void setLogRotationEnabled(bool enabled);

    // ==================== ГЕТТЕРЫ И СЕТТЕРЫ (ОКНО) ====================
    
    /// Ширина окна
    int windowWidth() const;
    void setWindowWidth(int width);
    
    /// Высота окна
    int windowHeight() const;
    void setWindowHeight(int height);
    
    /// Ширина боковой панели
    int sidebarWidth() const;
    void setSidebarWidth(int width);
    
    /// Окно развернуто
    bool windowMaximized() const;
    void setWindowMaximized(bool maximized);
    
    /// Запоминать позицию окна
    bool rememberWindowPosition() const;
    void setRememberWindowPosition(bool remember);

    // ==================== ГЕТТЕРЫ И СЕТТЕРЫ (ПРОДВИНУТЫЕ) ====================
    
    /// Режим отладки
    bool debugMode() const;
    void setDebugMode(bool enabled);
    
    /// Инструменты разработчика
    bool developerTools() const;
    void setDeveloperTools(bool enabled);
    
    /// Экспериментальные функции
    bool experimentalFeatures() const;
    void setExperimentalFeatures(bool enabled);

    // ==================== УТИЛИТЫ ====================
    
    /**
     * @brief Получение значения настройки по ключу (в формате "section/key").
     * @param key Ключ в формате "section/key" (например, "encryption/level").
     * @param defaultValue Значение по умолчанию, если ключ не найден.
     * @return Значение настройки.
     */
    QVariant value(const QString& key, const QVariant& defaultValue = QVariant()) const;
    
    /**
     * @brief Установка значения настройки по ключу.
     * @param key Ключ в формате "section/key".
     * @param value Значение.
     */
    void setValue(const QString& key, const QVariant& value);
    
    /**
     * @brief Сброс всех настроек к значениям по умолчанию.
     */
    void resetToDefaults();
    
    /**
     * @brief Получение пути к файлу настроек (QSettings INI).
     */
    QString settingsFilePath() const;
    
    /**
     * @brief Получение пути к файлу default_settings.json.
     */
    QString defaultSettingsFilePath() const;

signals:
    // ==================== СИГНАЛЫ ====================
    
    /// Все настройки изменены (общий сигнал)
    void settingsChanged();
    
    /// Уровень шифрования изменен
    void encryptionLevelChanged(int newLevel);
    
    /// Язык интерфейса изменен
    void languageChanged(const QString& newLanguage);
    
    /// Тема изменена
    void themeChanged(const QString& newTheme);
    
    /// Настройки сети изменены
    void networkSettingsChanged();
    
    /// Настройки безопасности изменены
    void securitySettingsChanged();
    
    /// Настройки UI изменены
    void uiSettingsChanged();

private:
    // ==================== КОНСТРУКТОР / ДЕСТРУКТОР ====================
    
    Config();
    ~Config();

    // ==================== ВНУТРЕННИЕ МЕТОДЫ ====================
    
    /// Загрузка настроек по умолчанию из JSON
    void loadDefaults();
    
    /// Загрузка пользовательских настроек из QSettings
    void loadUserSettings();
    
    /// Сохранение настроек в QSettings
    void saveToQSettings();
    
    /// Получение пути к директории AppData
    QString getAppDataPath() const;
    
    /// Инициализация QSettings
    void initQSettings();

    // ==================== ЧЛЕНЫ КЛАССА ====================
    
    mutable QMutex m_mutex;           ///< Мьютекс для потокобезопасности
    QSettings* m_settings;            ///< QSettings для персистентности
    QJsonObject m_defaultConfig;      ///< Настройки по умолчанию из JSON
    bool m_isInitialized;             ///< Флаг инициализации
    
    // ==================== НАСТРОЙКИ (ШИФРОВАНИЕ) ====================
    
    int m_encryptionLevel;
    bool m_autoKeyRotation;
    int m_keyRotationIntervalHours;
    bool m_rotateOnIdle;
    int m_idleThresholdHours;
    int m_sessionTTLHours;
    int m_messageLimitPerSession;
    bool m_autoRenewSessions;
    
    // ==================== НАСТРОЙКИ (СЕТЬ) ====================
    
    QString m_serverHost;
    quint16 m_serverPort;
    bool m_useSSL;
    int m_connectionTimeoutSeconds;
    bool m_autoConnect;
    int m_pingIntervalSeconds;
    
    // ==================== НАСТРОЙКИ (UI) ====================
    
    QString m_language;
    QString m_theme;
    QString m_fontFamily;
    int m_fontSize;
    bool m_showAvatars;
    bool m_showTimestamps;
    bool m_messageGrouping;
    bool m_enterSendsMessage;
    bool m_notificationsEnabled;
    bool m_soundEnabled;
    bool m_showNotificationPreview;
    
    // ==================== НАСТРОЙКИ (БЕЗОПАСНОСТЬ) ====================
    
    bool m_profileEncrypted;
    bool m_autoLock;
    int m_lockTimeoutMinutes;
    bool m_requirePasswordOnStart;
    bool m_readReceipts;
    bool m_typingIndicators;
    bool m_showLastSeen;
    bool m_showEncryptionLevel;
    int m_messageHistoryDays;
    bool m_autoDeleteMessages;
    bool m_secureDelete;
    
    // ==================== НАСТРОЙКИ (БАЗА ДАННЫХ) ====================
    
    QString m_databasePath;
    bool m_databaseEncryptionEnabled;
    bool m_databaseBackupEnabled;
    int m_databaseBackupIntervalHours;
    
    // ==================== НАСТРОЙКИ (ЛОГИРОВАНИЕ) ====================
    
    bool m_loggingEnabled;
    QString m_loggingLevel;
    QString m_logFilePath;
    int m_logMaxSizeMB;
    int m_logMaxFiles;
    bool m_logRotationEnabled;
    
    // ==================== НАСТРОЙКИ (ОКНО) ====================
    
    int m_windowWidth;
    int m_windowHeight;
    int m_sidebarWidth;
    bool m_windowMaximized;
    bool m_rememberWindowPosition;
    
    // ==================== НАСТРОЙКИ (ПРОДВИНУТЫЕ) ====================
    
    bool m_debugMode;
    bool m_developerTools;
    bool m_experimentalFeatures;
};