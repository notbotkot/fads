#pragma once

#include <QString>
#include <QDateTime>
#include <QMetaType>
#include <QByteArray>

/**
 * @brief Модель данных пользователя RUPIE.
 * 
 * Принцип анонимности: хранит ТОЛЬКО никнейм и аватарку.
 * Никаких реальных имен, email, телефонов или IP-адресов.
 * 
 * Использует Q_GADGET для регистрации в мета-объектной системе Qt,
 * что позволяет передавать объекты User через QVariant и сигналы/слоты.
 */
class User
{
    Q_GADGET

    Q_PROPERTY(QString username READ username WRITE setUsername)
    Q_PROPERTY(QString displayName READ displayName WRITE setDisplayName)
    Q_PROPERTY(QString avatarPath READ avatarPath WRITE setAvatarPath)
    Q_PROPERTY(bool isOnline READ isOnline WRITE setIsOnline)
    Q_PROPERTY(QDateTime lastSeen READ lastSeen WRITE setLastSeen)
    Q_PROPERTY(QString keyFingerprint READ keyFingerprint WRITE setKeyFingerprint)
    Q_PROPERTY(bool isVerified READ isVerified WRITE setIsVerified)
    Q_PROPERTY(int trustLevel READ trustLevel WRITE setTrustLevel)

public:
    // ==================== КОНСТРУКТОРЫ ====================
    
    /// Конструктор по умолчанию (создает "пустого" пользователя)
    User();
    
    /// Конструктор с минимальными данными (никнейм)
    explicit User(const QString& username);
    
    /// Полный конструктор
    User(const QString& username, const QString& displayName, const QString& avatarPath = QString());

    /// Конструктор копирования и оператор присваивания (по умолчанию, так как нет сырых указателей)
    User(const User&) = default;
    User& operator=(const User&) = default;
    
    /// Деструктор (по умолчанию)
    ~User() = default;

    // ==================== ГЕТТЕРЫ И СЕТТЕРЫ ====================
    
    /// Уникальный никнейм (логин) пользователя
    QString username() const;
    void setUsername(const QString& username);

    /// Отображаемое имя (может совпадать с никнеймом)
    QString displayName() const;
    void setDisplayName(const QString& displayName);

    /// Путь к аватарке (локальный путь или Qt-ресурс ":/icons/...")
    QString avatarPath() const;
    void setAvatarPath(const QString& avatarPath);

    /// Статус "онлайн"
    bool isOnline() const;
    void setIsOnline(bool online);

    /// Время последней активности (UTC)
    QDateTime lastSeen() const;
    void setLastSeen(const QDateTime& lastSeen);

    /// SHA256-отпечаток публичного ключа RPP (hex string, 64 символа)
    QString keyFingerprint() const;
    void setKeyFingerprint(const QString& fingerprint);

    /// Проверен ли ключ пользователя (true после успешного RPP key exchange)
    bool isVerified() const;
    void setIsVerified(bool verified);

    /// Уровень доверия (0 = не проверен, 1 = проверен ключ, 2 = доверенный контакт)
    int trustLevel() const;
    void setTrustLevel(int level);

    // ==================== ВСПОМОГАТЕЛЬНЫЕ МЕТОДЫ ====================
    
    /// Возвращает имя для отображения в UI (displayName, если задан, иначе username)
    QString displayableName() const;
    
    /// Проверка, является ли пользователь "пустым" (не инициализированным)
    bool isEmpty() const;
    
    /// Проверка валидности (username не пуст)
    bool isValid() const;

    // ==================== ОПЕРАТОРЫ СРАВНЕНИЯ ====================
    
    /// Сравнение по никнейму (для использования в QMap/QSet)
    bool operator==(const User& other) const;
    bool operator!=(const User& other) const;
    bool operator<(const User& other) const;

private:
    // ==================== ПОЛЯ (ТОЛЬКО АНОНИМНЫЕ ДАННЫЕ) ====================
    
    QString m_username;         // Уникальный никнейм
    QString m_displayName;      // Отображаемое имя (по умолчанию совпадает с username)
    QString m_avatarPath;       // Путь к аватарке
    bool m_isOnline;            // Статус онлайн
    QDateTime m_lastSeen;       // Время последней активности
    QString m_keyFingerprint;   // SHA256-отпечаток публичного ключа
    bool m_isVerified;          // Верифицирован ли ключ
    int m_trustLevel;           // Уровень доверия
};

// Регистрируем User в системе мета-объектов Qt (необходимо для QVariant и сигналов)
Q_DECLARE_METATYPE(User)