#pragma once

#include <QObject>
#include <QString>
#include <QFile>
#include <QMutex>
#include <QTextStream>
#include <QDateTime>

// ==================== МАКРОСЫ ДЛЯ УДОБНОГО ЛОГИРОВАНИЯ ====================
// Эти макросы автоматически захватывают имя файла и номер строки, 
// чтобы в логе было видно, откуда именно пришло сообщение.

#define LOG_DEBUG(msg) Logger::instance().log(Logger::Debug, msg, __FILE__, __LINE__)
#define LOG_INFO(msg)  Logger::instance().log(Logger::Info, msg, __FILE__, __LINE__)
#define LOG_WARN(msg)  Logger::instance().log(Logger::Warning, msg, __FILE__, __LINE__)
#define LOG_ERROR(msg) Logger::instance().log(Logger::Error, msg, __FILE__, __LINE__)
#define LOG_CRIT(msg)  Logger::instance().log(Logger::Critical, msg, __FILE__, __LINE__)

/**
 * @brief Класс Logger реализует потокобезопасное логирование событий приложения.
 * 
 * Особенности:
 * 1. Синглтон: доступ из любой точки кода через Logger::instance().
 * 2. Интеграция с Qt: перехватывает все qDebug(), qWarning() и т.д.
 * 3. Потокобезопасность: использование QMutex для защиты файлового потока.
 * 4. Двойной вывод: одновременно в консоль (с цветами) и в файл.
 * 5. Уровни логирования: фильтрация ненужного шума (например, отключение Debug в Release).
 */
class Logger
{
public:
    // ==================== УРОВНИ ЛОГИРОВАНИЯ ====================
    enum LogLevel {
        Debug    = 0,  ///< Детальная отладочная информация
        Info     = 1,  ///< Стандартные информационные сообщения
        Warning  = 2,  ///< Предупреждения (не критично, но требует внимания)
        Error    = 3,  ///< Ошибки (операция не удалась)
        Critical = 4   ///< Критические ошибки (падение, невозможность запуска)
    };

    // ==================== СИНГЛТОН ====================
    
    /// Получение единственного экземпляра логгера
    static Logger& instance();

    // Запрещаем копирование
    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;

    // ==================== ИНИЦИАЛИЗАЦИЯ И НАСТРОЙКИ ====================
    
    /**
     * @brief Инициализация логгера.
     * Устанавливает перехватчик сообщений Qt (qInstallMessageHandler).
     * 
     * @param logDir Путь к папке для логов. Если пусто, используется AppData/logs.
     * @param minLevel Минимальный уровень логирования (сообщения ниже этого уровня игнорируются).
     */
    void init(const QString& logDir = QString(), LogLevel minLevel = Info);
    
    /// Установка минимального уровня логирования
    void setMinLevel(LogLevel level);
    
    /// Включение/выключение вывода в консоль
    void enableConsoleOutput(bool enable);
    
    /// Включение/выключение записи в файл
    void enableFileOutput(bool enable);

    // ==================== ОСНОВНОЕ ЛОГИРОВАНИЕ ====================
    
    /**
     * @brief Запись сообщения в лог.
     * Лучше использовать макросы LOG_INFO(), LOG_ERROR() и т.д.
     */
    void log(LogLevel level, const QString& message, const char* file = nullptr, int line = 0);

    // ==================== УТИЛИТЫ ====================
    
    /// Получение абсолютного пути к текущему файлу логов
    QString currentLogFilePath() const;
    
    /// Очистка файла логов (осторожно!)
    void clearLogFile();

private:
    // ==================== КОНСТРУКТОР / ДЕСТРУКТОР ====================
    
    Logger();
    ~Logger();

    // ==================== ВНУТРЕННИЕ МЕТОДЫ ====================
    
    /// Статический обработчик сообщений Qt (перехватывает qDebug, qWarning и т.д.)
    static void qtMessageHandler(QtMsgType type, const QMessageLogContext &context, const QString &msg);
    
    /// Преобразование QtMsgType в наш LogLevel
    static LogLevel qtTypeToLogLevel(QtMsgType type);
    
    /// Форматирование строки лога (время, уровень, файл, сообщение)
    QString formatMessage(LogLevel level, const QString& message, const QString& file, int line) const;
    
    /// Запись в файл (вызывается под мьютексом)
    void writeToFile(const QString& formattedMessage);
    
    /// Запись в консоль (с ANSI escape кодами для цветов)
    void writeToConsole(LogLevel level, const QString& formattedMessage);
    
    /// Получение строкового представления уровня логирования
    QString levelToString(LogLevel level) const;
    
    /// Получение ANSI цвета для консоли в зависимости от уровня
    QString levelToColor(LogLevel level) const;

    // ==================== ЧЛЕНЫ КЛАССА ====================
    
    QFile* m_logFile = nullptr;
    QTextStream* m_logStream = nullptr;
    
    mutable QMutex m_mutex;       ///< Мьютекс для потокобезопасной записи
    LogLevel m_minLevel = Info;   ///< Минимальный уровень логирования
    
    bool m_consoleEnabled = true; ///< Выводить ли в консоль
    bool m_fileEnabled = true;    ///< Писать ли в файл
    QString m_logFilePath;        ///< Путь к файлу логов
    
    bool m_isInitialized = false; ///< Флаг инициализации (защита от повторного init)
};