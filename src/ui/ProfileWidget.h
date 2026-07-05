#pragma once

#include <QWidget>
#include <QLabel>
#include <QPushButton>

// Forward declarations
class User;

/**
 * @brief ProfileWidget — виджет для отображения анонимного профиля пользователя 
 * в верхней панели MainWindow.
 * 
 * Архитектурная роль:
 * 1. Отображает аватарку, никнейм и статус пользователя.
 * 2. Показывает текущий уровень шифрования RPP.
 * 3. Предоставляет кнопку для редактирования профиля.
 * 4. Реактивно обновляется при изменении данных в Application.
 * 
 * Принцип анонимности: показывает только никнейм и аватарку,
 * без реальных имен, email или телефонов.
 */
class ProfileWidget : public QWidget
{
    Q_OBJECT

    Q_PROPERTY(QString nickname READ nickname WRITE setNickname NOTIFY nicknameChanged)
    Q_PROPERTY(QString avatarPath READ avatarPath WRITE setAvatarPath NOTIFY avatarPathChanged)
    Q_PROPERTY(bool isOnline READ isOnline WRITE setIsOnline NOTIFY onlineStatusChanged)
    Q_PROPERTY(int encryptionLevel READ encryptionLevel WRITE setEncryptionLevel NOTIFY encryptionLevelChanged)

public:
    explicit ProfileWidget(QWidget *parent = nullptr);
    ~ProfileWidget() override;

    // ==================== ГЕТТЕРЫ И СЕТТЕРЫ ====================
    
    /// Никнейм пользователя
    QString nickname() const;
    void setNickname(const QString& nickname);
    
    /// Путь к аватарке (локальный путь или Qt-ресурс)
    QString avatarPath() const;
    void setAvatarPath(const QString& path);
    
    /// Статус онлайн
    bool isOnline() const;
    void setIsOnline(bool online);
    
    /// Уровень шифрования RPP (1-4)
    int encryptionLevel() const;
    void setEncryptionLevel(int level);

    // ==================== УТИЛИТЫ ====================
    
    /**
     * @brief Обновление всех данных профиля из модели User.
     */
    void updateFromUser(const User& user);
    
    /**
     * @brief Получение человекочитаемого названия уровня шифрования.
     */
    QString encryptionLevelName() const;
    
    /**
     * @brief Получение цвета индикатора уровня шифрования.
     */
    QString encryptionLevelColor() const;

signals:
    // ==================== СИГНАЛЫ ====================
    
    /// Никнейм изменился
    void nicknameChanged(const QString& nickname);
    
    /// Путь к аватарке изменился
    void avatarPathChanged(const QString& path);
    
    /// Статус онлайн изменился
    void onlineStatusChanged(bool isOnline);
    
    /// Уровень шифрования изменился
    void encryptionLevelChanged(int level);
    
    /// Запрошено редактирование профиля
    void editProfileRequested();

private slots:
    // ==================== ОБРАБОТКА UI СОБЫТИЙ ====================
    
    /// Нажата кнопка редактирования профиля
    void onEditClicked();

private:
    // ==================== ПОСТРОЕНИЕ UI ====================
    
    void setupUI();
    void updateAvatar();
    void updateStatusIndicator();
    void updateEncryptionIndicator();

    // ==================== UI КОМПОНЕНТЫ ====================
    
    QLabel* m_avatarLabel;              ///< Круглая аватарка
    QLabel* m_nicknameLabel;            ///< Никнейм пользователя
    QLabel* m_statusLabel;              ///< Статус (онлайн/оффлайн)
    QLabel* m_encryptionLevelLabel;     ///< Индикатор уровня шифрования
    QPushButton* m_editBtn;             ///< Кнопка редактирования профиля

    // ==================== СОСТОЯНИЕ ====================
    
    QString m_nickname;                 ///< Текущий никнейм
    QString m_avatarPath;               ///< Путь к аватарке
    bool m_isOnline;                    ///< Статус онлайн
    int m_encryptionLevel;              ///< Уровень шифрования (1-4)
};