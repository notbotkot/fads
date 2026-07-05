#include "Logger.h"

#include <QDateTime>
#include <QDir>
#include <QStandardPaths>
#include <QMutexLocker>
#include <QCoreApplication>
#include <cstdio>   // Для fprintf
#include <iostream>

// Windows-специфичные заголовки для включения ANSI-цветов в консоли
#ifdef Q_OS_WIN
#include <windows.h>
#endif

// ==================== СИНГЛТОН ====================

Logger& Logger::instance()
{
    // Потокобезопасный синглтон (C++11 Magic Statics)
    static Logger instance;
    return instance;
}

// ==================== КОНСТРУКТОР / ДЕСТРУКТОР ====================

Logger::Logger()
{
}

Logger::~Logger()
{
    if (m_logStream) {
        m_logStream->flush();
        delete m_logStream;
        m_logStream = nullptr;
    }
    if (m_logFile) {
        m_logFile->close();
        delete m_logFile;
        m_logFile = nullptr;
    }
    
    // Восстанавливаем стандартный обработчик Qt
    qInstallMessageHandler(nullptr);
}

// ==================== ИНИЦИАЛИЗАЦИЯ И НАСТРОЙКИ ====================

void Logger::init(const QString& logDir, LogLevel minLevel)
{
    if (m_isInitialized) return;

    m_minLevel = minLevel;

    // 1. Определяем путь к папке с логами
    QString dirPath = logDir;
    if (dirPath.isEmpty()) {
        QString dataPath = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        dirPath = dataPath + "/logs";
    }

    // Создаем папку, если её нет
    QDir().mkpath(dirPath);

    // 2. Формируем имя файла (с датой, чтобы логи не разрастались до бесконечности)
    QString dateStr = QDateTime::currentDateTime().toString("yyyy-MM-dd");
    m_logFilePath = dirPath + QString("/rupie_messenger_%1.log").arg(dateStr);

    // 3. Открываем файл для записи (в режиме добавления)
    m_logFile = new QFile(m_logFilePath);
    if (!m_logFile->open(QIODevice::Append | QIODevice::Text)) {
        fprintf(stderr, "[Logger] CRITICAL: Failed to open log file %s\n", qPrintable(m_logFilePath));
        delete m_logFile;
        m_logFile = nullptr;
    } else {
        m_logStream = new QTextStream(m_logFile);
    }

    // 4. Включаем поддержку ANSI escape кодов в Windows консоли
#ifdef Q_OS_WIN
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    if (hOut != INVALID_HANDLE_VALUE) {
        DWORD dwMode = 0;
        GetConsoleMode(hOut, &dwMode);
        dwMode |= ENABLE_VIRTUAL_TERMINAL_PROCESSING;
        SetConsoleMode(hOut, dwMode);
    }
    HANDLE hErr = GetStdHandle(STD_ERROR_HANDLE);
    if (hErr != INVALID_HANDLE_VALUE) {
        DWORD dwMode = 0;
        GetConsoleMode(hErr, &dwMode);
        dwMode |= ENABLE_VIRTUAL_TERMINAL_PROCESSING;
        SetConsoleMode(hErr, dwMode);
    }
#endif

    // 5. Устанавливаем наш перехватчик сообщений Qt
    qInstallMessageHandler(Logger::qtMessageHandler);

    m_isInitialized = true;
    
    // Пишем первое сообщение в лог
    log(Info, "=== Logger initialized. Log file: " + m_logFilePath + " ===");
}

void Logger::setMinLevel(LogLevel level)
{
    QMutexLocker locker(&m_mutex);
    m_minLevel = level;
}

void Logger::enableConsoleOutput(bool enable)
{
    QMutexLocker locker(&m_mutex);
    m_consoleEnabled = enable;
}

void Logger::enableFileOutput(bool enable)
{
    QMutexLocker locker(&m_mutex);
    m_fileEnabled = enable;
}

// ==================== ОСНОВНОЕ ЛОГИРОВАНИЕ ====================

void Logger::log(LogLevel level, const QString& message, const char* file, int line)
{
    // Фильтрация по уровню
    if (level < m_minLevel) return;

    // Форматируем строку
    QString fileName = file ? QString(file).split('/').last().split('\\').last() : "unknown";
    QString formattedMsg = formatMessage(level, message, fileName, line);

    // Блокируем мьютекс для безопасной записи
    QMutexLocker locker(&m_mutex);

    // Запись в файл
    if (m_fileEnabled && m_logStream) {
        writeToFile(formattedMsg);
    }

    // Запись в консоль
    if (m_consoleEnabled) {
        writeToConsole(level, formattedMsg);
    }
}

// ==================== УТИЛИТЫ ====================

QString Logger::currentLogFilePath() const
{
    return m_logFilePath;
}

void Logger::clearLogFile()
{
    QMutexLocker locker(&m_mutex);
    if (m_logFile) {
        m_logFile->resize(0);
        log(Info, "Log file cleared.");
    }
}

// ==================== ВНУТРЕННИЕ МЕТОДЫ ====================

void Logger::qtMessageHandler(QtMsgType type, const QMessageLogContext &context, const QString &msg)
{
    // Преобразуем тип Qt в наш уровень
    LogLevel level = qtTypeToLogLevel(type);

    // Извлекаем имя файла и строку из контекста Qt
    const char* file = context.file;
    int line = context.line;

    // Вызываем наш логгер. 
    // ВАЖНО: Мы не используем здесь qDebug(), чтобы избежать бесконечной рекурсии!
    Logger::instance().log(level, msg, file, line);
}

Logger::LogLevel Logger::qtTypeToLogLevel(QtMsgType type)
{
    switch (type) {
        case QtDebugMsg:    return Debug;
        case QtInfoMsg:     return Info;
        case QtWarningMsg:  return Warning;
        case QtCriticalMsg: return Critical;
        case QtFatalMsg:    return Critical;
        default:            return Info;
    }
}

QString Logger::formatMessage(LogLevel level, const QString& message, const QString& file, int line) const
{
    // Формат: [YYYY-MM-DD HH:MM:SS.mmm] [LEVEL] [file:line] message
    QString timestamp = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss.zzz");
    QString levelStr = levelToString(level).leftJustified(8, ' '); // Выравниваем по 8 символов
    
    QString location = (line > 0) ? QString("[%1:%2]").arg(file).arg(line) : "";
    
    return QString("[%1] [%2] %3 %4")
        .arg(timestamp)
        .arg(levelStr)
        .arg(location)
        .arg(message);
}

void Logger::writeToFile(const QString& formattedMessage)
{
    if (!m_logStream) return;

    // В файл пишем чистый текст, без ANSI цветов
    (*m_logStream) << formattedMessage << "\n";
    m_logStream->flush(); // Гарантируем, что данные сразу уйдут на диск
}

void Logger::writeToConsole(LogLevel level, const QString& formattedMessage)
{
    // Получаем ANSI цвет для уровня
    QString color = levelToColor(level);
    QString reset = "\033[0m";

    // Ошибки и критические ошибки выводим в stderr, остальное в stdout
    FILE* stream = (level >= Error) ? stderr : stdout;

    // Используем fprintf для прямого вывода, минуя Qt (защита от рекурсии)
    fprintf(stream, "%s%s%s\n", 
            color.toLocal8Bit().constData(), 
            formattedMessage.toLocal8Bit().constData(), 
            reset.toLocal8Bit().constData());
    
    fflush(stream); // Мгновенный вывод в консоль
}

QString Logger::levelToString(LogLevel level) const
{
    switch (level) {
        case Debug:    return "DEBUG";
        case Info:     return "INFO";
        case Warning:  return "WARNING";
        case Error:    return "ERROR";
        case Critical: return "CRITICAL";
        default:       return "UNKNOWN";
    }
}

QString Logger::levelToColor(LogLevel level) const
{
    // ANSI Escape коды для цветов
    switch (level) {
        case Debug:    return "\033[90m";   // Темно-серый
        case Info:     return "\033[32m";   // Зеленый
        case Warning:  return "\033[33m";   // Желтый
        case Error:    return "\033[31m";   // Красный
        case Critical: return "\033[1;31m"; // Жирный Красный
        default:       return "\033[0m";    // Сброс
    }
}