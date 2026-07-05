#include "FileUtils.h"
#include "CryptoUtils.h" // Для генерации случайных байт при безопасном удалении

#include <QStandardPaths>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryFile>
#include <QDateTime>
#include <QDebug>

// ==================== УПРАВЛЕНИЕ ДИРЕКТОРИЯМИ ====================

QString FileUtils::getAppDataPath()
{
    // QStandardPaths автоматически выбирает правильную папку для ОС:
    // Windows: C:/Users/<User>/AppData/Roaming/RUPIE_Messenger
    // Linux: ~/.config/RUPIE_Messenger
    // macOS: ~/Library/Application Support/RUPIE_Messenger
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
}

QString FileUtils::getLogsPath()
{
    return getAppDataPath() + "/logs";
}

QString FileUtils::getCachePath()
{
    return QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
}

QString FileUtils::getDownloadsPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
}

bool FileUtils::ensureDirectoryExists(const QString& path)
{
    QDir dir(path);
    if (dir.exists()) {
        return true;
    }
    // mkpath создает все промежуточные директории, если их нет
    return dir.mkpath(".");
}

// ==================== ЧТЕНИЕ И ЗАПИСЬ ФАЙЛОВ ====================

QByteArray FileUtils::readFile(const QString& filePath, bool* success)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        if (success) *success = false;
        qWarning() << "[FileUtils] Не удалось открыть файл для чтения:" << filePath;
        return QByteArray();
    }

    QByteArray data = file.readAll();
    file.close();

    if (success) *success = true;
    return data;
}

bool FileUtils::writeFile(const QString& filePath, const QByteArray& data, bool overwrite)
{
    QFile file(filePath);
    
    // Если файл существует и мы не хотим его перезаписывать
    if (file.exists() && !overwrite) {
        qWarning() << "[FileUtils] Файл уже существует и перезапись отключена:" << filePath;
        return false;
    }

    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        qWarning() << "[FileUtils] Не удалось открыть файл для записи:" << filePath;
        return false;
    }

    qint64 written = file.write(data);
    file.close();

    return written == data.size();
}

bool FileUtils::appendToFile(const QString& filePath, const QByteArray& data)
{
    QFile file(filePath);
    if (!file.open(QIODevice::Append | QIODevice::Text)) {
        return false;
    }

    qint64 written = file.write(data);
    file.close();

    return written == data.size();
}

// ==================== БЕЗОПАСНОЕ УДАЛЕНИЕ (SECURE WIPE) ====================

bool FileUtils::secureDeleteFile(const QString& filePath, int passes)
{
    QFile file(filePath);
    if (!file.exists()) {
        return true; // Файла уже нет, считаем успехом
    }

    // Пытаемся открыть файл для чтения и записи
    if (!file.open(QIODevice::ReadWrite)) {
        // Если не удается открыть (например, нет прав), пытаемся хотя бы удалить
        qWarning() << "[FileUtils] Не удалось открыть файл для затирания, удаляем как есть:" << filePath;
        return file.remove();
    }

    qint64 fileSize = file.size();
    
    if (fileSize > 0 && passes > 0) {
        // Генерируем блок случайных данных (4 КБ) для перезаписи.
        // Используем CryptoUtils, чтобы не зависеть от std::random_device напрямую.
        QByteArray randomBlock = CryptoUtils::generateRandomBytes(4096);
        
        for (int pass = 0; pass < passes; ++pass) {
            file.seek(0); // Возвращаемся в начало файла
            qint64 written = 0;
            
            // Перезаписываем весь файл случайными байтами
            while (written < fileSize) {
                qint64 toWrite = qMin((qint64)randomBlock.size(), fileSize - written);
                file.write(randomBlock.constData(), toWrite);
                written += toWrite;
            }
            file.flush(); // Гарантируем сброс буферов на диск
        }
    }
    
    file.close();
    
    // Теперь удаляем сам файл
    bool removed = file.remove();
    if (removed) {
        // qDebug() << "[FileUtils] Файл безопасно удален:" << filePath;
    } else {
        qWarning() << "[FileUtils] Не удалось удалить файл после затирания:" << filePath;
    }
    
    return removed;
}

bool FileUtils::secureDeleteDirectory(const QString& dirPath, int passes)
{
    QDir dir(dirPath);
    if (!dir.exists()) {
        return true;
    }

    // Получаем список всех вложенных файлов и папок (без . и ..)
    QFileInfoList entries = dir.entryInfoList(QDir::NoDotAndDotDot | QDir::AllEntries);
    
    // Рекурсивно обрабатываем содержимое
    for (const QFileInfo& info : entries) {
        if (info.isDir()) {
            secureDeleteDirectory(info.absoluteFilePath(), passes);
        } else {
            secureDeleteFile(info.absoluteFilePath(), passes);
        }
    }
    
    // После очистки содержимого удаляем саму пустую папку
    bool removed = dir.rmdir(".");
    if (!removed) {
        qWarning() << "[FileUtils] Не удалось удалить директорию:" << dirPath;
    }
    return removed;
}

// ==================== ИНФОРМАЦИЯ О ФАЙЛАХ ====================

bool FileUtils::fileExists(const QString& filePath)
{
    return QFile::exists(filePath);
}

qint64 FileUtils::getFileSize(const QString& filePath)
{
    QFileInfo info(filePath);
    if (!info.exists() || !info.isFile()) {
        return -1;
    }
    return info.size();
}

QString FileUtils::calculateFileHash(const QString& filePath, QCryptographicHash::Algorithm algorithm)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        return QString();
    }

    QCryptographicHash hash(algorithm);
    
    // addData(QIODevice*) автоматически читает файл чанками, 
    // что позволяет хэшировать большие файлы без загрузки их целиком в RAM.
    if (!hash.addData(&file)) {
        file.close();
        return QString();
    }
    
    file.close();
    
    // Возвращаем хэш в виде lowercase hex строки
    return QString::fromLatin1(hash.result().toHex());
}

// ==================== ВРЕМЕННЫЕ ФАЙЛЫ ====================

QString FileUtils::createTempFile(const QString& suffix)
{
    // Создаем шаблон имени файла в системной временной папке
    // XXXXXX будет заменено на уникальные символы
    QString templateName = QDir::tempPath() + "/rupie_XXXXXX" + suffix;
    
    QTemporaryFile tempFile(templateName);
    
    // ВАЖНО: Отключаем автоматическое удаление при уничтожении объекта,
    // иначе файл исчезнет сразу после выхода из этой функции.
    tempFile.setAutoRemove(false); 
    
    if (!tempFile.open()) {
        qWarning() << "[FileUtils] Не удалось создать временный файл";
        return QString();
    }
    
    QString path = tempFile.fileName();
    tempFile.close(); // Закрываем, но файл остается на диске
    
    return path;
}