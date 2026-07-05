#pragma once

#include <QWidget>
#include <QComboBox>
#include <QCheckBox>
#include <QSpinBox>
#include <QLabel>
#include <QPushButton>
#include <QGroupBox>

// Forward declarations
class Config;

/**
 * @brief EncryptionSettings — виджет расширенных настроек шифрования.
 * 
 * Архитектурная роль:
 * 1. Предоставляет детальный контроль над параметрами шифрования RPP.
 * 2. Позволяет настраивать автоматическую ротацию ключей.
 * 3. Отображает информацию о текущих криптографических параметрах.
 * 4. Поддерживает 4 уровня защиты: COMMERCIAL, GOVERNMENT, MILITARY, QUANTUM_IMMUNE.
 * 5. Позволяет настраивать TTL сессий и лимиты сообщений.
 * 
 * Может использоваться как отдельный диалог или встраиваться в SettingsDialog.
 */
class EncryptionSettings : public QWidget
{
    Q_OBJECT

public:
    explicit EncryptionSettings(QWidget *parent = nullptr);
    ~EncryptionSettings() override;

    // ==================== УПРАВЛЕНИЕ НАСТРОЙКАМИ ====================
    
    /**
     * @brief Загрузка текущих настроек из Config.
     */
    void loadSettings();
    
    /**
     * @brief Сохранение настроек в Config.
     */
    void saveSettings();
    
    /**
     * @brief Сброс настроек к значениям по умолчанию.
     */
    void resetToDefaults();

signals:
    // ==================== СИГНАЛЫ ====================
    
    /// Настройки были изменены
    void settingsChanged();
    
    /// Уровень шифрования был изменен
    void encryptionLevelChanged(int newLevel);
    
    /// Запрошен сброс к настройкам по умолчанию
    void resetRequested();

private slots:
    // ==================== ОБРАБОТКА UI СОБЫТИЙ ====================
    
    /// Изменен уровень шифрования
    void onEncryptionLevelChanged(int index);
    
    /// Изменен чекбокс автоматической ротации
    void onAutoRotationToggled(bool checked);
    
    /// Изменен интервал ротации ключей
    void onRotationIntervalChanged(int value);
    
    /// Изменен TTL сессий
    void onSessionTTLChanged(int value);
    
    /// Изменен лимит сообщений на сессию
    void onMessageLimitChanged(int value);
    
    /// Нажата кнопка "Сбросить к настройкам по умолчанию"
    void onResetClicked();
    
    /// Нажата кнопка "Применить"
    void onApplyClicked();

private:
    // ==================== ПОСТРОЕНИЕ UI ====================
    
    void setupUI();
    
    /// Создание группы "Уровень шифрования"
    QGroupBox* createEncryptionLevelGroup();
    
    /// Создание группы "Ротация ключей"
    QGroupBox* createKeyRotationGroup();
    
    /// Создание группы "Сессии"
    QGroupBox* createSessionsGroup();
    
    /// Создание группы "Информация"
    QGroupBox* createInfoGroup();
    
    /// Обновление описания уровня шифрования
    void updateEncryptionDescription();
    
    /// Обновление информации о текущих параметрах
    void updateInfoLabels();

    // ==================== UI КОМПОНЕНТЫ ====================
    
    // --- Уровень шифрования ---
    QComboBox* m_encryptionLevelCombo;      ///< Выбор уровня (1-4)
    QLabel* m_encryptionDescription;        ///< Описание выбранного уровня
    QLabel* m_algorithmLabel;               ///< Используемый алгоритм (PBKDF2/Argon2id)
    QLabel* m_iterationsLabel;              ///< Количество итераций/операций
    QLabel* m_memoryLabel;                  ///< Лимит памяти (для Argon2id)

    // --- Ротация ключей ---
    QCheckBox* m_autoRotationCheck;         ///< Автоматическая ротация
    QSpinBox* m_rotationIntervalSpin;       ///< Интервал ротации (часы)
    QCheckBox* m_rotationOnIdleCheck;       ///< Ротация при неактивности

    // --- Сессии ---
    QSpinBox* m_sessionTTLSpin;             ///< TTL сессии (часы)
    QSpinBox* m_messageLimitSpin;           ///< Лимит сообщений на сессию
    QCheckBox* m_autoRenewCheck;            ///< Автоматическое продление

    // --- Информация ---
    QLabel* m_currentLevelLabel;            ///< Текущий активный уровень
    QLabel* m_activeSessionsLabel;          ///< Количество активных сессий
    QLabel* m_lastRotationLabel;            ///< Время последней ротации

    // --- Кнопки ---
    QPushButton* m_applyBtn;                ///< Кнопка "Применить"
    QPushButton* m_resetBtn;                ///< Кнопка "Сбросить"
};