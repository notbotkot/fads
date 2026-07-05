#pragma once

#include <QDialog>
#include <QListWidget>
#include <QStackedWidget>
#include <QPushButton>
#include <QLabel>
#include <QLineEdit>
#include <QComboBox>
#include <QCheckBox>
#include <QSpinBox>
#include <QGroupBox>

// Forward declarations
class User;
class Session;
class Config;
class ProfileWidget;
class EncryptionSettings;

/**
 * @brief SettingsDialog — диалог настроек приложения RUPIE Messenger.
 * 
 * Архитектурная роль:
 * 1. Предоставляет интерфейс для управления профилем пользователя.
 * 2. Позволяет выбирать уровень шифрования RPP (COMMERCIAL, GOVERNMENT, MILITARY, QUANTUM_IMMUNE).
 * 3. Показывает список активных сессий с возможностью их удаления.
 * 4. Содержит функции безопасности (очистка кэша, выход из аккаунта).
 * 5. Отображает информацию о приложении.
 * 6. Поддерживает смену языка интерфейса.
 * 
 * Принцип анонимности: показывает только никнейм и технические данные,
 * без реальных имен, email или телефонов.
 */
class SettingsDialog : public QDialog
{
    Q_OBJECT

public:
    // ==================== КОНСТРУКТОР / ДЕСТРУКТОР ====================
    explicit SettingsDialog(QWidget *parent = nullptr);
    ~SettingsDialog() override;

    // ==================== УПРАВЛЕНИЕ НАСТРОЙКАМИ ====================
    /**
     * @brief Загрузка текущих настроек из Config и Application.
     */
    void loadSettings();
    
    /**
     * @brief Сохранение настроек в Config и Application.
     */
    void saveSettings();
    
    /**
     * @brief Сброс настроек к значениям по умолчанию.
     */
    void resetToDefaults();

signals:
    // ==================== СИГНАЛЫ ====================
    /// Настройки были изменены и сохранены
    void settingsChanged();
    
    /// Пользователь запросил выход из аккаунта
    void logoutRequested();
    
    /// Язык интерфейса был изменен
    void languageChanged(const QString& languageCode);
    
    /// Запрошено редактирование профиля
    void editProfileRequested();

private slots:
    // ==================== ОБРАБОТКА UI СОБЫТИЙ ====================
    /// Переключение между категориями настроек
    void onCategoryChanged(int currentRow);
    
    /// Нажата кнопка "Сохранить"
    void onSaveClicked();
    
    /// Нажата кнопка "Отмена"
    void onCancelClicked();
    
    /// Нажата кнопка "Применить"
    void onApplyClicked();
    
    /// Нажата кнопка "Сбросить"
    void onResetClicked();
    
    /// Нажата кнопка "Очистить кэш"
    void onClearCacheClicked();
    
    /// Нажата кнопка "Выйти из аккаунта"
    void onLogoutClicked();
    
    /// Нажата кнопка "Удалить сессию"
    void onDeleteSessionClicked();
    
    /// Нажата кнопка "Выбрать аватарку"
    void onSelectAvatarClicked();
    
    /// Изменен уровень шифрования
    void onEncryptionLevelChanged(int index);
    
    /// Изменен язык интерфейса
    void onLanguageChanged(int index);
    
    /// Изменен чекбокс автоматической ротации
    void onAutoRotationToggled(bool checked);

private:
    // ==================== ПОСТРОЕНИЕ UI ====================
    void setupUI();
    void setupCategoryList();
    void setupSettingsStack();
    void setupButtons();
    
    /// Создание layout для кнопок управления
    QHBoxLayout* setupButtonsLayout();
    
    /// Создание страницы "Профиль"
    QWidget* createProfilePage();
    
    /// Создание страницы "Шифрование"
    QWidget* createEncryptionPage();
    
    /// Создание страницы "Сессии"
    QWidget* createSessionsPage();
    
    /// Создание страницы "Безопасность"
    QWidget* createSecurityPage();
    
    /// Создание страницы "О программе"
    QWidget* createAboutPage();
    
    /// Создание страницы "Язык"
    QWidget* createLanguagePage();

    // ==================== ОБНОВЛЕНИЕ UI ====================
    /// Обновление списка активных сессий
    void refreshSessionsList();
    
    /// Обновление описания уровня шифрования
    void updateEncryptionDescription();
    
    /// Обновление информации о текущих параметрах
    void updateInfoLabels();
    
    /// Валидация полей перед сохранением
    bool validateFields();

    // ==================== UI КОМПОНЕНТЫ ====================
    // --- Основная структура ---
    QListWidget* m_categoryList;        ///< Список категорий слева
    QStackedWidget* m_settingsStack;    ///< Стек страниц настроек справа
    
    // --- Кнопки управления ---
    QPushButton* m_saveBtn;             ///< Кнопка "Сохранить"
    QPushButton* m_applyBtn;            ///< Кнопка "Применить"
    QPushButton* m_cancelBtn;           ///< Кнопка "Отмена"
    QPushButton* m_resetBtn;            ///< Кнопка "Сбросить"

    // --- Страница "Профиль" ---
    QLineEdit* m_nicknameEdit;          ///< Поле ввода никнейма
    QLabel* m_avatarPreview;            ///< Превью аватарки
    QPushButton* m_selectAvatarBtn;     ///< Кнопка выбора аватарки

    // --- Страница "Шифрование" ---
    QComboBox* m_encryptionLevelCombo;  ///< Выбор уровня шифрования RPP
    QLabel* m_encryptionDescription;    ///< Описание выбранного уровня
    QLabel* m_algorithmLabel;           ///< Используемый алгоритм
    QLabel* m_iterationsLabel;          ///< Количество итераций
    QLabel* m_memoryLabel;              ///< Лимит памяти
    QCheckBox* m_autoRotationCheck;     ///< Автоматическая ротация ключей
    QSpinBox* m_rotationIntervalSpin;   ///< Интервал ротации (часы)
    QCheckBox* m_rotationOnIdleCheck;   ///< Ротация при неактивности
    QSpinBox* m_sessionTTLSpin;         ///< TTL сессии (часы)
    QSpinBox* m_messageLimitSpin;       ///< Лимит сообщений на сессию
    QCheckBox* m_autoRenewCheck;        ///< Автоматическое продление сессий

    // --- Страница "Сессии" ---
    QListWidget* m_sessionsList;        ///< Список активных сессий
    QPushButton* m_deleteSessionBtn;    ///< Кнопка удаления сессии
    QLabel* m_sessionsInfoLabel;        ///< Информация о сессиях

    // --- Страница "Безопасность" ---
    QPushButton* m_clearCacheBtn;       ///< Кнопка очистки кэша
    QPushButton* m_logoutBtn;           ///< Кнопка выхода из аккаунта
    QLabel* m_securityInfoLabel;        ///< Информация о безопасности

    // --- Страница "Язык" ---
    QComboBox* m_languageCombo;         ///< Выбор языка интерфейса
    QLabel* m_languageInfoLabel;        ///< Информация о языке

    // --- Страница "О программе" ---
    QLabel* m_versionLabel;             ///< Версия приложения
    QLabel* m_buildInfoLabel;           ///< Информация о сборке

    // ==================== СОСТОЯНИЕ ====================
    bool m_hasUnsavedChanges;           ///< Флаг наличия несохраненных изменений
};