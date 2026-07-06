/**
 * @file main.cpp
 * @brief Точка входа приложения RUPIE Messenger
 * 
 * Инициализирует ядро, загружает тему и переводы, запускает главный цикл событий.
 * Устанавливает иконку приложения для всех окон.
 */

#include <QApplication>
#include <QFile>
#include <QDir>
#include <QDebug>
#include <QStandardPaths>
#include <QMessageBox>
#include <QTranslator>
#include <QLocale>
#include <QIcon>

#include "core/Application.h"
#include "core/Config.h"
#include "ui/MainWindow.h"
#include "utils/Logger.h"
#include "utils/FileUtils.h"

// ==================== ГЛОБАЛЬНЫЕ КОНСТАНТЫ ====================
const QString APP_NAME = "RUPIE Messenger";
const QString APP_VERSION = "1.0.0";
const QString APP_ORGANIZATION = "RUPIE";

// ==================== ГЛОБАЛЬНЫЕ ПЕРЕМЕННЫЕ ====================
QTranslator* g_translator = nullptr;

// ==================== ВСПОМОГАТЕЛЬНЫЕ ФУНКЦИИ ====================

/**
 * @brief Загрузка и применение перевода интерфейса
 * @param app Экземпляр QApplication
 * @param languageCode Код языка (например, "ru_RU", "en_US")
 * @return true если перевод успешно загружен
 */
bool loadTranslation(QApplication& app, const QString& languageCode)
{
    // Удаляем старый перевод, если он есть
    if (g_translator) {
        app.removeTranslator(g_translator);
        delete g_translator;
        g_translator = nullptr;
    }

    // Создаем новый переводчик
    g_translator = new QTranslator();

    // Пытаемся загрузить перевод из ресурсов
    QString translationPath = QString(":/translations/%1.qm").arg(languageCode);
    if (g_translator->load(translationPath)) {
        app.installTranslator(g_translator);
        qDebug() << "[✓] Перевод загружен:" << languageCode;
        return true;
    } else {
        qWarning() << "[✗] Не удалось загрузить перевод:" << languageCode;
        delete g_translator;
        g_translator = nullptr;
        return false;
    }
}

/**
 * @brief Загрузка и применение темной темы из QSS файла
 * @param app Экземпляр QApplication
 * @return true если тема успешно загружена
 */
bool loadDarkTheme(QApplication& app)
{
    // Пытаемся загрузить тему из ресурсов
    QFile styleFile(":/styles/dark_theme.qss");
    if (!styleFile.exists()) {
        // Если в ресурсах нет, пробуем загрузить из файловой системы
        QString themePath = FileUtils::getAppDataPath() + "/dark_theme.qss";
        styleFile.setFileName(themePath);
    }

    if (styleFile.open(QFile::ReadOnly | QFile::Text)) {
        QString styleSheet = QLatin1String(styleFile.readAll());
        app.setStyleSheet(styleSheet);
        qDebug() << "[✓] Темная тема успешно загружена";
        return true;
    } else {
        qWarning() << "[✗] Не удалось загрузить темную тему, используется стандартная";
        return false;
    }
}

/**
 * @brief Инициализация логгера
 */
void initLogger()
{
    Logger& logger = Logger::instance();
    
    // Определяем путь для логов
    QString logPath = FileUtils::getLogsPath();

    // Инициализируем логгер с уровнем Info (в Debug сборке можно поставить Debug)
#ifdef QT_DEBUG
    logger.init(logPath, Logger::Debug);
    qDebug() << "[i] Логгер инициализирован в режиме DEBUG";
#else
    logger.init(logPath, Logger::Info);
    qDebug() << "[i] Логгер инициализирован в режиме INFO";
#endif
}

/**
 * @brief Обработка критических ошибок при запуске
 */
void handleCriticalError(const QString& message)
{
    qCritical() << "[✗] КРИТИЧЕСКАЯ ОШИБКА:" << message;
    
    // Показываем сообщение пользователю (если GUI уже инициализирован)
    QMessageBox::critical(nullptr, "Критическая ошибка",
        QString("Не удалось запустить приложение:\n\n%1\n\n"
                "Проверьте логи для получения дополнительной информации:\n%2")
            .arg(message)
            .arg(Logger::instance().currentLogFilePath()));
}

/**
 * @brief Получение кода языка по умолчанию
 * @return Код языка (например, "ru_RU", "en_US")
 */
QString getDefaultLanguage()
{
    // Пытаемся получить язык из настроек
    Config& config = Config::instance();
    QString savedLang = config.language();
    if (!savedLang.isEmpty()) {
        return savedLang;
    }

    // Если язык не сохранен, определяем по системной локали
    QLocale locale = QLocale::system();
    QString langCode = locale.name(); // Например, "ru_RU", "en_US"

    // Поддерживаемые языки
    QStringList supportedLanguages = {
        "en_US", "ru_RU", "zh_CN", "de_DE", "es_ES", "fr_FR"
    };

    // Если системный язык поддерживается, используем его
    if (supportedLanguages.contains(langCode)) {
        return langCode;
    }

    // Иначе используем английский по умолчанию
    return "en_US";
}

/**
 * @brief Установка иконки приложения для всех окон
 * Иконка загружается из ресурсов Qt
 */
void setupAppIcon(QApplication& app)
{
    // Загружаем иконку из ресурсов
    // Путь должен начинаться с :/ (двоеточие + слэш)
    QIcon appIcon(":/icons/app_icon.png");
    
    if (!appIcon.isNull()) {
        // Устанавливаем иконку для всего приложения
        // Это автоматически применит её ко всем окнам
        app.setWindowIcon(appIcon);
        qDebug() << "[✓] Иконка приложения установлена из ресурсов";
    } else {
        qWarning() << "[✗] Не удалось загрузить иконку приложения из :/icons/app_icon.png";
    }
}

// ==================== ТОЧКА ВХОДА ====================
int main(int argc, char *argv[])
{
    // 1. Создаем экземпляр QApplication
    QApplication app(argc, argv);

    // 2. Настраиваем метаданные приложения
    app.setApplicationName(APP_NAME);
    app.setApplicationDisplayName(APP_NAME);
    app.setOrganizationName(APP_ORGANIZATION);
    app.setOrganizationDomain("rupie.dev");
    app.setApplicationVersion(APP_VERSION);

    // 3. Устанавливаем иконку приложения
    setupAppIcon(app);

    // 4. Инициализируем логгер
    initLogger();
    qDebug() << "========================================";
    qDebug() << "Запуск" << APP_NAME << "v" << APP_VERSION;
    qDebug() << "========================================";

    // 5. Инициализируем ядро приложения
    try {
        Application& coreApp = Application::instance();
        if (!coreApp.isInitialized()) {
            coreApp.initialize();
        }
        if (!coreApp.isInitialized()) {
            handleCriticalError("Не удалось инициализировать ядро приложения");
            return -1;
        }
        qDebug() << "[✓] Ядро приложения инициализировано";
    } catch (const std::exception& e) {
        handleCriticalError(QString("Исключение при инициализации: %1").arg(e.what()));
        return -1;
    } catch (...) {
        handleCriticalError("Неизвестное исключение при инициализации");
        return -1;
    }

    // 6. Загружаем темную тему
    loadDarkTheme(app);

    // 7. Загружаем перевод
    QString languageCode = getDefaultLanguage();
    loadTranslation(app, languageCode);
    qDebug() << "[✓] Язык интерфейса:" << languageCode;

    // 8. Создаем и инициализируем главное окно
    MainWindow* mainWindow = nullptr;
    try {
        mainWindow = new MainWindow();
        mainWindow->initialize();
        qDebug() << "[✓] Главное окно создано и инициализировано";
    } catch (const std::exception& e) {
        handleCriticalError(QString("Ошибка создания главного окна: %1").arg(e.what()));
        Application::instance().shutdown();
        return -1;
    } catch (...) {
        handleCriticalError("Неизвестная ошибка создания главного окна");
        Application::instance().shutdown();
        return -1;
    }

    // 9. Показываем главное окно
    mainWindow->show();
    mainWindow->raise();
    mainWindow->activateWindow();
    qDebug() << "[✓] Главное окно показано";
    qDebug() << "========================================";
    qDebug() << "Приложение готово к работе";
    qDebug() << "========================================";

    // 10. Запускаем главный цикл событий
    int result = app.exec();

    // 11. Завершаем работу приложения
    qDebug() << "========================================";
    qDebug() << "Завершение работы приложения...";
    qDebug() << "========================================";

    // Удаляем главное окно
    if (mainWindow) {
        delete mainWindow;
        mainWindow = nullptr;
    }

    // Удаляем переводчик
    if (g_translator) {
        app.removeTranslator(g_translator);
        delete g_translator;
        g_translator = nullptr;
    }

    // Завершаем работу ядра
    Application::instance().shutdown();
    qDebug() << "[✓] Приложение завершено корректно";

    return result;
}