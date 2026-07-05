#include "EncryptionSettings.h"

#include "core/Config.h"
#include "core/Application.h"
#include "database/SessionDAO.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QMessageBox>
#include <QDebug>

// ==================== КОНСТРУКТОР / ДЕСТРУКТОР ====================

EncryptionSettings::EncryptionSettings(QWidget *parent)
    : QWidget(parent)
{
    setupUI();
    loadSettings();
    
    qDebug() << "[EncryptionSettings] Инициализирован.";
}

EncryptionSettings::~EncryptionSettings()
{
    qDebug() << "[EncryptionSettings] Уничтожен.";
}

// ==================== ПОСТРОЕНИЕ UI ====================

void EncryptionSettings::setupUI()
{
    setStyleSheet("QWidget { background-color: #1e1e1e; }");
    
    QVBoxLayout* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(20, 20, 20, 20);
    mainLayout->setSpacing(20);
    
    // Заголовок
    QLabel* titleLabel = new QLabel("Расширенные настройки шифрования", this);
    titleLabel->setStyleSheet("font-size: 18px; font-weight: bold; color: #ffffff;");
    mainLayout->addWidget(titleLabel);
    
    // Группы настроек
    mainLayout->addWidget(createEncryptionLevelGroup());
    mainLayout->addWidget(createKeyRotationGroup());
    mainLayout->addWidget(createSessionsGroup());
    mainLayout->addWidget(createInfoGroup());
    
    // Кнопки управления
    QHBoxLayout* buttonLayout = new QHBoxLayout();
    buttonLayout->addStretch();
    
    QString buttonStyle = R"(
        QPushButton {
            background-color: #2d2d2d;
            border: 1px solid #3d3d3d;
            border-radius: 4px;
            padding: 8px 20px;
            color: #ffffff;
            font-size: 13px;
        }
        QPushButton:hover {
            background-color: #3d3d3d;
        }
    )";
    
    m_resetBtn = new QPushButton("Сбросить", this);
    m_resetBtn->setStyleSheet(buttonStyle);
    connect(m_resetBtn, &QPushButton::clicked, this, &EncryptionSettings::onResetClicked);
    buttonLayout->addWidget(m_resetBtn);
    
    QString applyButtonStyle = R"(
        QPushButton {
            background-color: #2a82da;
            border: none;
            border-radius: 4px;
            padding: 8px 20px;
            color: #ffffff;
            font-size: 13px;
            font-weight: bold;
        }
        QPushButton:hover {
            background-color: #3a92ea;
        }
    )";
    
    m_applyBtn = new QPushButton("Применить", this);
    m_applyBtn->setStyleSheet(applyButtonStyle);
    connect(m_applyBtn, &QPushButton::clicked, this, &EncryptionSettings::onApplyClicked);
    buttonLayout->addWidget(m_applyBtn);
    
    mainLayout->addLayout(buttonLayout);
    mainLayout->addStretch();
}

QGroupBox* EncryptionSettings::createEncryptionLevelGroup()
{
    QGroupBox* group = new QGroupBox("Уровень шифрования RPP", this);
    group->setStyleSheet(R"(
        QGroupBox {
            background-color: #252525;
            border: 1px solid #3d3d3d;
            border-radius: 8px;
            margin-top: 10px;
            padding-top: 20px;
            font-size: 14px;
            font-weight: bold;
            color: #ffffff;
        }
        QGroupBox::title {
            subcontrol-origin: margin;
            left: 15px;
            padding: 0 5px;
        }
    )");
    
    QVBoxLayout* layout = new QVBoxLayout(group);
    layout->setSpacing(15);
    
    // Выбор уровня
    QFormLayout* formLayout = new QFormLayout();
    formLayout->setSpacing(10);
    
    m_encryptionLevelCombo = new QComboBox(this);
    m_encryptionLevelCombo->addItem("1. Коммерческий (COMMERCIAL)");
    m_encryptionLevelCombo->addItem("2. Правительственный (GOVERNMENT)");
    m_encryptionLevelCombo->addItem("3. Военный (MILITARY_GRADE)");
    m_encryptionLevelCombo->addItem("4. Квантово-устойчивый (QUANTUM_IMMUNE)");
    m_encryptionLevelCombo->setStyleSheet(R"(
        QComboBox {
            background-color: #2d2d2d;
            border: 1px solid #3d3d3d;
            border-radius: 4px;
            padding: 8px;
            color: #ffffff;
            font-size: 13px;
        }
        QComboBox:hover {
            border: 1px solid #2a82da;
        }
    )");
    connect(m_encryptionLevelCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &EncryptionSettings::onEncryptionLevelChanged);
    formLayout->addRow("Уровень:", m_encryptionLevelCombo);
    
    layout->addLayout(formLayout);
    
    // Описание уровня
    m_encryptionDescription = new QLabel(this);
    m_encryptionDescription->setStyleSheet("color: #aaaaaa; font-size: 12px; padding: 10px; background-color: #2d2d2d; border-radius: 4px;");
    m_encryptionDescription->setWordWrap(true);
    layout->addWidget(m_encryptionDescription);
    
    // Информация об алгоритме
    QFormLayout* algoLayout = new QFormLayout();
    algoLayout->setSpacing(8);
    
    m_algorithmLabel = new QLabel(this);
    m_algorithmLabel->setStyleSheet("color: #ffffff; font-size: 12px;");
    algoLayout->addRow("Алгоритм:", m_algorithmLabel);
    
    m_iterationsLabel = new QLabel(this);
    m_iterationsLabel->setStyleSheet("color: #ffffff; font-size: 12px;");
    algoLayout->addRow("Итерации/Операции:", m_iterationsLabel);
    
    m_memoryLabel = new QLabel(this);
    m_memoryLabel->setStyleSheet("color: #ffffff; font-size: 12px;");
    algoLayout->addRow("Память:", m_memoryLabel);
    
    layout->addLayout(algoLayout);
    
    return group;
}

QGroupBox* EncryptionSettings::createKeyRotationGroup()
{
    QGroupBox* group = new QGroupBox("Ротация ключей", this);
    group->setStyleSheet(R"(
        QGroupBox {
            background-color: #252525;
            border: 1px solid #3d3d3d;
            border-radius: 8px;
            margin-top: 10px;
            padding-top: 20px;
            font-size: 14px;
            font-weight: bold;
            color: #ffffff;
        }
        QGroupBox::title {
            subcontrol-origin: margin;
            left: 15px;
            padding: 0 5px;
        }
    )");
    
    QVBoxLayout* layout = new QVBoxLayout(group);
    layout->setSpacing(15);
    
    // Автоматическая ротация
    m_autoRotationCheck = new QCheckBox("Включить автоматическую ротацию ключей", this);
    m_autoRotationCheck->setStyleSheet("color: #ffffff; font-size: 13px;");
    connect(m_autoRotationCheck, &QCheckBox::toggled, this, &EncryptionSettings::onAutoRotationToggled);
    layout->addWidget(m_autoRotationCheck);
    
    // Интервал ротации
    QFormLayout* formLayout = new QFormLayout();
    formLayout->setSpacing(10);
    
    m_rotationIntervalSpin = new QSpinBox(this);
    m_rotationIntervalSpin->setRange(1, 720); // 1 час - 30 дней
    m_rotationIntervalSpin->setValue(24);
    m_rotationIntervalSpin->setSuffix(" часов");
    m_rotationIntervalSpin->setStyleSheet(R"(
        QSpinBox {
            background-color: #2d2d2d;
            border: 1px solid #3d3d3d;
            border-radius: 4px;
            padding: 6px;
            color: #ffffff;
            font-size: 13px;
        }
        QSpinBox:hover {
            border: 1px solid #2a82da;
        }
    )");
    connect(m_rotationIntervalSpin, QOverload<int>::of(&QSpinBox::valueChanged),
            this, &EncryptionSettings::onRotationIntervalChanged);
    formLayout->addRow("Интервал ротации:", m_rotationIntervalSpin);
    
    layout->addLayout(formLayout);
    
    // Ротация при неактивности
    m_rotationOnIdleCheck = new QCheckBox("Ротировать ключи при неактивности (более 1 часа)", this);
    m_rotationOnIdleCheck->setStyleSheet("color: #ffffff; font-size: 13px;");
    layout->addWidget(m_rotationOnIdleCheck);
    
    // Информация
    QLabel* infoLabel = new QLabel("⚠ Ротация ключей повышает безопасность, но требует нового обмена ключами с собеседниками", this);
    infoLabel->setStyleSheet("color: #ff9800; font-size: 11px;");
    infoLabel->setWordWrap(true);
    layout->addWidget(infoLabel);
    
    return group;
}

QGroupBox* EncryptionSettings::createSessionsGroup()
{
    QGroupBox* group = new QGroupBox("Параметры сессий", this);
    group->setStyleSheet(R"(
        QGroupBox {
            background-color: #252525;
            border: 1px solid #3d3d3d;
            border-radius: 8px;
            margin-top: 10px;
            padding-top: 20px;
            font-size: 14px;
            font-weight: bold;
            color: #ffffff;
        }
        QGroupBox::title {
            subcontrol-origin: margin;
            left: 15px;
            padding: 0 5px;
        }
    )");
    
    QVBoxLayout* layout = new QVBoxLayout(group);
    layout->setSpacing(15);
    
    QFormLayout* formLayout = new QFormLayout();
    formLayout->setSpacing(10);
    
    // TTL сессии
    m_sessionTTLSpin = new QSpinBox(this);
    m_sessionTTLSpin->setRange(1, 720); // 1 час - 30 дней
    m_sessionTTLSpin->setValue(24);
    m_sessionTTLSpin->setSuffix(" часов");
    m_sessionTTLSpin->setStyleSheet(R"(
        QSpinBox {
            background-color: #2d2d2d;
            border: 1px solid #3d3d3d;
            border-radius: 4px;
            padding: 6px;
            color: #ffffff;
            font-size: 13px;
        }
        QSpinBox:hover {
            border: 1px solid #2a82da;
        }
    )");
    connect(m_sessionTTLSpin, QOverload<int>::of(&QSpinBox::valueChanged),
            this, &EncryptionSettings::onSessionTTLChanged);
    formLayout->addRow("Время жизни сессии (TTL):", m_sessionTTLSpin);
    
    // Лимит сообщений
    m_messageLimitSpin = new QSpinBox(this);
    m_messageLimitSpin->setRange(100, 1000000);
    m_messageLimitSpin->setValue(10000);
    m_messageLimitSpin->setSingleStep(1000);
    m_messageLimitSpin->setSuffix(" сообщений");
    m_messageLimitSpin->setStyleSheet(R"(
        QSpinBox {
            background-color: #2d2d2d;
            border: 1px solid #3d3d3d;
            border-radius: 4px;
            padding: 6px;
            color: #ffffff;
            font-size: 13px;
        }
        QSpinBox:hover {
            border: 1px solid #2a82da;
        }
    )");
    connect(m_messageLimitSpin, QOverload<int>::of(&QSpinBox::valueChanged),
            this, &EncryptionSettings::onMessageLimitChanged);
    formLayout->addRow("Лимит сообщений на сессию:", m_messageLimitSpin);
    
    layout->addLayout(formLayout);
    
    // Автоматическое продление
    m_autoRenewCheck = new QCheckBox("Автоматически продлевать сессии при активности", this);
    m_autoRenewCheck->setStyleSheet("color: #ffffff; font-size: 13px;");
    m_autoRenewCheck->setChecked(true);
    layout->addWidget(m_autoRenewCheck);
    
    // Информация
    QLabel* infoLabel = new QLabel("Сессии автоматически удаляются после истечения TTL или достижения лимита сообщений (Forward Secrecy)", this);
    infoLabel->setStyleSheet("color: #aaaaaa; font-size: 11px;");
    infoLabel->setWordWrap(true);
    layout->addWidget(infoLabel);
    
    return group;
}

QGroupBox* EncryptionSettings::createInfoGroup()
{
    QGroupBox* group = new QGroupBox("Текущее состояние", this);
    group->setStyleSheet(R"(
        QGroupBox {
            background-color: #252525;
            border: 1px solid #3d3d3d;
            border-radius: 8px;
            margin-top: 10px;
            padding-top: 20px;
            font-size: 14px;
            font-weight: bold;
            color: #ffffff;
        }
        QGroupBox::title {
            subcontrol-origin: margin;
            left: 15px;
            padding: 0 5px;
        }
    )");
    
    QVBoxLayout* layout = new QVBoxLayout(group);
    layout->setSpacing(10);
    
    QFormLayout* formLayout = new QFormLayout();
    formLayout->setSpacing(8);
    
    m_currentLevelLabel = new QLabel(this);
    m_currentLevelLabel->setStyleSheet("color: #4caf50; font-size: 13px; font-weight: bold;");
    formLayout->addRow("Активный уровень:", m_currentLevelLabel);
    
    m_activeSessionsLabel = new QLabel(this);
    m_activeSessionsLabel->setStyleSheet("color: #ffffff; font-size: 13px;");
    formLayout->addRow("Активных сессий:", m_activeSessionsLabel);
    
    m_lastRotationLabel = new QLabel(this);
    m_lastRotationLabel->setStyleSheet("color: #ffffff; font-size: 13px;");
    formLayout->addRow("Последняя ротация:", m_lastRotationLabel);
    
    layout->addLayout(formLayout);
    
    return group;
}

// ==================== ЗАГРУЗКА И СОХРАНЕНИЕ ====================

void EncryptionSettings::loadSettings()
{
    Config& config = Config::instance();
    
    // Уровень шифрования
    int level = config.encryptionLevel();
    m_encryptionLevelCombo->setCurrentIndex(level - 1);
    
    // Ротация ключей
    m_autoRotationCheck->setChecked(config.autoKeyRotation());
    m_rotationIntervalSpin->setValue(config.keyRotationIntervalHours());
    m_rotationOnIdleCheck->setChecked(config.rotateOnIdle());
    
    // Сессии
    m_sessionTTLSpin->setValue(config.sessionTTLHours());
    m_messageLimitSpin->setValue(config.messageLimitPerSession());
    m_autoRenewCheck->setChecked(config.autoRenewSessions());
    
    // Обновить UI
    updateEncryptionDescription();
    updateInfoLabels();
    
    qDebug() << "[EncryptionSettings] Настройки загружены.";
}

void EncryptionSettings::saveSettings()
{
    Config& config = Config::instance();
    
    int newLevel = m_encryptionLevelCombo->currentIndex() + 1;
    bool levelChanged = (newLevel != config.encryptionLevel());
    
    // Уровень шифрования
    config.setEncryptionLevel(newLevel);
    
    // Ротация ключей
    config.setAutoKeyRotation(m_autoRotationCheck->isChecked());
    config.setKeyRotationIntervalHours(m_rotationIntervalSpin->value());
    config.setRotateOnIdle(m_rotationOnIdleCheck->isChecked());
    
    // Сессии
    config.setSessionTTLHours(m_sessionTTLSpin->value());
    config.setMessageLimitPerSession(m_messageLimitSpin->value());
    config.setAutoRenewSessions(m_autoRenewCheck->isChecked());
    
    // Обновить информацию
    updateInfoLabels();
    
    // Уведомить об изменениях
    emit settingsChanged();
    
    if (levelChanged) {
        emit encryptionLevelChanged(newLevel);
    }
    
    qDebug() << "[EncryptionSettings] Настройки сохранены.";
}

void EncryptionSettings::resetToDefaults()
{
    // Уровень шифрования
    m_encryptionLevelCombo->setCurrentIndex(1); // GOVERNMENT
    
    // Ротация ключей
    m_autoRotationCheck->setChecked(true);
    m_rotationIntervalSpin->setValue(24);
    m_rotationOnIdleCheck->setChecked(false);
    
    // Сессии
    m_sessionTTLSpin->setValue(24);
    m_messageLimitSpin->setValue(10000);
    m_autoRenewCheck->setChecked(true);
    
    // Обновить UI
    updateEncryptionDescription();
    
    qDebug() << "[EncryptionSettings] Настройки сброшены к значениям по умолчанию.";
}

// ==================== ОБРАБОТКА UI СОБЫТИЙ ====================

void EncryptionSettings::onEncryptionLevelChanged(int index)
{
    updateEncryptionDescription();
}

void EncryptionSettings::onAutoRotationToggled(bool checked)
{
    m_rotationIntervalSpin->setEnabled(checked);
    m_rotationOnIdleCheck->setEnabled(checked);
}

void EncryptionSettings::onRotationIntervalChanged(int value)
{
    // Реакция на изменение интервала
}

void EncryptionSettings::onSessionTTLChanged(int value)
{
    // Реакция на изменение TTL
}

void EncryptionSettings::onMessageLimitChanged(int value)
{
    // Реакция на изменение лимита
}

void EncryptionSettings::onResetClicked()
{
    int reply = QMessageBox::question(this, "Сброс настроек",
        "Вы уверены, что хотите сбросить все настройки шифрования к значениям по умолчанию?",
        QMessageBox::Yes | QMessageBox::No);
    
    if (reply == QMessageBox::Yes) {
        resetToDefaults();
        emit resetRequested();
    }
}

void EncryptionSettings::onApplyClicked()
{
    saveSettings();
    QMessageBox::information(this, "Успех", "Настройки шифрования успешно применены");
}

// ==================== ОБНОВЛЕНИЕ UI ====================

void EncryptionSettings::updateEncryptionDescription()
{
    int index = m_encryptionLevelCombo->currentIndex();
    
    QString description;
    QString algorithm;
    QString iterations;
    QString memory;
    
    switch (index) {
        case 0: // COMMERCIAL
            description = "COMMERCIAL: Быстрый PBKDF2 с 100,000 итерациями. Подходит для обычного использования. Совместим с Python-клиентом. Минимальная нагрузка на CPU.";
            algorithm = "PBKDF2-HMAC-SHA256";
            iterations = "100,000 итераций";
            memory = "Не требуется";
            break;
            
        case 1: // GOVERNMENT
            description = "GOVERNMENT: Argon2id INTERACTIVE. Баланс скорости и стойкости. Рекомендуется для большинства пользователей. Защита от GPU-атак.";
            algorithm = "Argon2id";
            iterations = "INTERACTIVE (ops: 2, mem: 64MB)";
            memory = "64 MB";
            break;
            
        case 2: // MILITARY_GRADE
            description = "MILITARY_GRADE: Argon2id MODERATE. Высокая стойкость, требует больше ресурсов. Для конфиденциальной переписки. Защита от ASIC-атак.";
            algorithm = "Argon2id";
            iterations = "MODERATE (ops: 3, mem: 256MB)";
            memory = "256 MB";
            break;
            
        case 3: // QUANTUM_IMMUNE
            description = "QUANTUM_IMMUNE: Argon2id SENSITIVE. Максимальная защита, долгое вычисление (несколько секунд). Для критически важных данных. Квантово-устойчивый режим.";
            algorithm = "Argon2id";
            iterations = "SENSITIVE (ops: 4, mem: 1GB)";
            memory = "1 GB";
            break;
    }
    
    m_encryptionDescription->setText(description);
    m_algorithmLabel->setText(algorithm);
    m_iterationsLabel->setText(iterations);
    m_memoryLabel->setText(memory);
}

void EncryptionSettings::updateInfoLabels()
{
    Config& config = Config::instance();
    
    // Текущий уровень
    int level = config.encryptionLevel();
    QString levelName;
    switch (level) {
        case 1: levelName = "COMMERCIAL"; break;
        case 2: levelName = "GOVERNMENT"; break;
        case 3: levelName = "MILITARY_GRADE"; break;
        case 4: levelName = "QUANTUM_IMMUNE"; break;
        default: levelName = "Неизвестно";
    }
    m_currentLevelLabel->setText(levelName);
    
    // Активные сессии
    SessionDAO* sessionDAO = Application::instance().sessionDAO();
    if (sessionDAO) {
        // TODO: Получить реальное количество сессий
        m_activeSessionsLabel->setText("0 (заглушка)");
    } else {
        m_activeSessionsLabel->setText("Менеджер недоступен");
    }
    
    // Последняя ротация
    // TODO: Получить реальное время последней ротации
    m_lastRotationLabel->setText("Никогда (заглушка)");
}