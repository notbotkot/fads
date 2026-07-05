#pragma once

#include <QString>
#include <QByteArray>
#include <QCryptographicHash>

/**
 * @brief Класс FileUtils предоставляет статические методы для безопасной 
 * и кроссплатформенной работы с файловой системой.
 * 
 * Особенности:
 * 1. Безопасное удаление: перезапись файла нулями/мусором перед удалением (защита от recovery).
 * 2. Управление стандартными директориями (AppData, Cache, Logs).
 * 3. Удобные методы для чтения/записи бинарных данных (QByteArray).
 * 4. Вычисление хэшей файлов для проверки целостности.
 * 
 * Все методы являются статическими, класс не имеет состояния.
 */
class FileUtils
{
public:
    // ==================== УПРАВЛЕНИЕ ДИРЕКТОРИЯМИ ====================
    
    /**
     * @brief Получение корневой директории данных приложения.
     * Windows: C:/Users/<User>/AppData/Roaming/RUPIE_Messenger
     * Linux: ~/.config/RUPIE_Messenger
     * macOS: ~/Library/Application Support/RUPIE_Messenger
     */
    static QString getAppDataPath();
    
    /**
     * @brief Получение директории для логов.
     */
    static QString getLogsPath();
    
    /**
     * @brief Получение директории для кэша (например, аватарок).
     */
    static QString getCachePath();
    
    /**
     * @brief Получение директории для загрузок (экспорт ключей, бэкапы).
     */
    static QString getDownloadsPath();
    
    /**
     * @brief Проверка существования директории и её создание, если её нет.
     * @return true если директория существует или была успешно создана.
     */
    static bool ensureDirectoryExists(const QString& path);

    // ==================== ЧТЕНИЕ И ЗАПИСЬ ФАЙЛОВ ====================
    
    /**
     * @brief Чтение всего содержимого файла в QByteArray.
     * @param filePath Путь к файлу.
     * @param[out] success Указатель на bool, в который будет записан статус операции (можно передать nullptr).
     * @return Содержимое файла или пустой QByteArray при ошибке.
     */
    static QByteArray readFile(const QString& filePath, bool* success = nullptr);
    
    /**
     * @brief Запись QByteArray в файл.
     * @param filePath Путь к файлу.
     * @param data Данные для записи.
     * @param overwrite Перезаписывать ли файл, если он существует (по умолчанию true).
     * @return true если запись успешна.
     */
    static bool writeFile(const QString& filePath, const QByteArray& data, bool overwrite = true);
    
    /**
     * @brief Добавление данных в конец файла.
     */
    static bool appendToFile(const QString& filePath, const QByteArray& data);

    // ==================== БЕЗОПАСНОЕ УДАЛЕНИЕ (SECURE WIPE) ====================
    
    /**
     * @brief Безопасное удаление файла.
     * Перед удалением файл открывается, его содержимое перезаписывается нулями 
     * (или случайными байтами), и только затем он удаляется.
     * Защищает от восстановления данных программами типа Recuva.
     * 
     * @param filePath Путь к файлу.
     * @param passes Количество проходов перезаписи (по умолчанию 1, для ключей можно 3).
     * @return true если файл успешно удален или не существовал.
     */
    static bool secureDeleteFile(const QString& filePath, int passes = 1);
    
    /**
     * @brief Безопасное удаление всей директории рекурсивно.
     */
    static bool secureDeleteDirectory(const QString& dirPath, int passes = 1);

    // ==================== ИНФОРМАЦИЯ О ФАЙЛАХ ====================
    
    /**
     * @brief Проверка существования файла.
     */
    static bool fileExists(const QString& filePath);
    
    /**
     * @brief Получение размера файла в байтах.
     * @return Размер файла или -1, если файл не найден.
     */
    static qint64 getFileSize(const QString& filePath);
    
    /**
     * @brief Вычисление хэша файла (для проверки целостности).
     * @param filePath Путь к файлу.
     * @param algorithm Алгоритм хэширования (по умолчанию SHA-256).
     * @return Hex-строка хэша или пустая строка при ошибке.
     */
    static QString calculateFileHash(const QString& filePath, 
                                     QCryptographicHash::Algorithm algorithm = QCryptographicHash::Sha256);

    // ==================== ВРЕМЕННЫЕ ФАЙЛЫ ====================
    
    /**
     * @brief Создание уникального временного файла в системной Temp-директории.
     * @param suffix Расширение файла (например, ".tmp" или ".jpg").
     * @return Абсолютный путь к созданному файлу.
     */
    static QString createTempFile(const QString& suffix = ".tmp");
};