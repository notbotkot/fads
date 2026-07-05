#pragma once

#include <QObject>
#include <QString>
#include <QByteArray>
#include <QDateTime>

/**
 * @brief Структура, содержащая данные профиля пользователя.
 */
struct ProfileData {
    QString username;
    QString server;
    quint16 port;
    bool rppEnabled;
    QDateTime lastLogin;
    QString clientVersion;
};

/**
 * @brief Класс ProfileManager отвечает за сохранение, загрузку и управление 
 * локальным файлом профиля пользователя (аналог profile.dat из Python-клиента).
 * 
 * В отличие от Python-версии (которая использовала PBKDF2 + Fernet/AES-CBC),
 * C++ версия использует современные алгоритмы libsodium:
 * - Argon2id для деривации ключа из пароля.
 * - ChaCha20-Poly1305 (AEAD) для шифрования данных профиля.
 * 
 * Формат файла: [16 байт Salt] + [24 байт Nonce] + [Ciphertext + MAC]
 */
class ProfileManager
{
public:
    /**
     * @brief Конструктор.
     * @param profilePath Путь к файлу профиля. 
     *        Если пусто, используется стандартный путь в AppData (data/profile.dat).
     */
    explicit ProfileManager(const QString& profilePath = QString());
    
    /**
     * @brief Сохранение профиля в зашифрованный файл.
     * @param username Никнейм пользователя.
     * @param password Пароль (используется для деривации ключа шифрования файла).
     * @param server Адрес сервера.
     * @param port Порт сервера.
     * @param rppEnabled Включен ли RPP протокол.
     * @return true если профиль успешно сохранен.
     */
    bool saveProfile(const QString& username, const QString& password, 
                     const QString& server, quint16 port, bool rppEnabled = true);
    
    /**
     * @brief Загрузка и расшифровка профиля.
     * @param password Пароль для расшифровки.
     * @param outData Структура, в которую будут записаны данные профиля.
     * @return true если профиль успешно загружен и расшифрован.
     */
    bool loadProfile(const QString& password, ProfileData& outData);
    
    /**
     * @brief Проверка, существует ли файл профиля на диске.
     */
    bool hasSavedProfile() const;
    
    /**
     * @brief Удаление файла профиля (безопасное затирание перед удалением).
     */
    bool deleteProfile();
    
    /**
     * @brief Получение абсолютного пути к файлу профиля.
     */
    QString profilePath() const;

private:
    /**
     * @brief Деривация ключа шифрования из пароля и соли (Argon2id).
     */
    QByteArray deriveKey(const QString& password, const QByteArray& salt) const;
    
    /**
     * @brief Шифрование данных профиля (ChaCha20-Poly1305).
     * @return Байты формата: [Nonce (24)] + [Ciphertext + MAC]
     */
    QByteArray encryptData(const QByteArray& plaintext, const QByteArray& key) const;
    
    /**
     * @brief Расшифровка данных профиля.
     */
    QByteArray decryptData(const QByteArray& ciphertext, const QByteArray& key) const;

    /**
     * @brief Сериализация структуры ProfileData в JSON-байты.
     */
    QByteArray serializeProfile(const ProfileData& data) const;
    
    /**
     * @brief Десериализация JSON-байт в структуру ProfileData.
     */
    bool deserializeProfile(const QByteArray& jsonBytes, ProfileData& outData) const;

    QString m_profilePath; // Абсолютный путь к файлу профиля
};