#include "ProfileWidget.h"

#include "models/User.h"
#include "core/Config.h"

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QPixmap>
#include <QDebug>

// ==================== КОНСТРУКТОР / ДЕСТРУКТОР ====================

ProfileWidget::ProfileWidget(QWidget *parent)
    : QWidget(parent),
      m_nickname("Анонимный Пользователь"),
      m_avatarPath(""),
      m_isOnline(false),
      m_encryptionLevel(4) // По умолчанию QUANTUM_IMMUNE
{
    setupUI();
    updateAvatar();
    updateStatusIndicator();
    updateEncryptionIndicator();
    
    qDebug() << "[ProfileWidget] Инициализирован.";
}

ProfileWidget::~ProfileWidget()
{
    qDebug() << "[ProfileWidget] Уничтожен.";
}

// ==================== ПОСТРОЕНИЕ UI ====================

void ProfileWidget::setupUI()
{
    setStyleSheet("background-color: transparent;");
    
    QHBoxLayout* mainLayout = new QHBoxLayout(this);
    mainLayout->setContentsMargins(10, 5, 10, 5);
    mainLayout->setSpacing(10);
    
    // Аватарка (круглый QLabel)
    m_avatarLabel = new QLabel(this);
    m_avatarLabel->setFixedSize(40, 40);
    m_avatarLabel->setStyleSheet(R"(
        background-color: #2a82da;
        border-radius: 20px;
        font-size: 20px;
        qproperty-alignment: AlignCenter;
        color: #ffffff;
    )");
    mainLayout->addWidget(m_avatarLabel);
    
    // Контейнер для текста
    QVBoxLayout* textLayout = new QVBoxLayout();
    textLayout->setSpacing(2);
    textLayout->setContentsMargins(0, 0, 0, 0);
    
    // Никнейм и статус в одной строке
    QHBoxLayout* nameLayout = new QHBoxLayout();
    nameLayout->setSpacing(5);
    nameLayout->setContentsMargins(0, 0, 0, 0);
    
    m_nicknameLabel = new QLabel(m_nickname, this);
    m_nicknameLabel->setStyleSheet("font-size: 14px; font-weight: bold; color: #ffffff;");
    nameLayout->addWidget(m_nicknameLabel);
    
    // Индикатор уровня шифрования (маленький значок)
    m_encryptionLevelLabel = new QLabel("🔒", this);
    m_encryptionLevelLabel->setStyleSheet("font-size: 12px;");
    m_encryptionLevelLabel->setToolTip("Уровень шифрования: QUANTUM_IMMUNE");
    nameLayout->addWidget(m_encryptionLevelLabel);
    
    nameLayout->addStretch();
    textLayout->addLayout(nameLayout);
    
    // Статус
    m_statusLabel = new QLabel("Не в сети", this);
    m_statusLabel->setStyleSheet("font-size: 11px; color: #888888;");
    textLayout->addWidget(m_statusLabel);
    
    mainLayout->addLayout(textLayout, 1);
    
    // Кнопка редактирования
    m_editBtn = new QPushButton("✏", this);
    m_editBtn->setFixedSize(30, 30);
    m_editBtn->setStyleSheet(R"(
        QPushButton {
            background-color: transparent;
            border: none;
            color: #888888;
            font-size: 16px;
        }
        QPushButton:hover {
            background-color: #3d3d3d;
            border-radius: 15px;
            color: #ffffff;
        }
    )");
    m_editBtn->setToolTip("Редактировать профиль");
    connect(m_editBtn, &QPushButton::clicked, this, &ProfileWidget::onEditClicked);
    mainLayout->addWidget(m_editBtn);
}

// ==================== ГЕТТЕРЫ И СЕТТЕРЫ ====================

QString ProfileWidget::nickname() const
{
    return m_nickname;
}

void ProfileWidget::setNickname(const QString& nickname)
{
    if (m_nickname != nickname) {
        m_nickname = nickname;
        m_nicknameLabel->setText(nickname);
        emit nicknameChanged(nickname);
    }
}

QString ProfileWidget::avatarPath() const
{
    return m_avatarPath;
}

void ProfileWidget::setAvatarPath(const QString& path)
{
    if (m_avatarPath != path) {
        m_avatarPath = path;
        updateAvatar();
        emit avatarPathChanged(path);
    }
}

bool ProfileWidget::isOnline() const
{
    return m_isOnline;
}

void ProfileWidget::setIsOnline(bool online)
{
    if (m_isOnline != online) {
        m_isOnline = online;
        updateStatusIndicator();
        emit onlineStatusChanged(online);
    }
}

int ProfileWidget::encryptionLevel() const
{
    return m_encryptionLevel;
}

void ProfileWidget::setEncryptionLevel(int level)
{
    if (m_encryptionLevel != level && level >= 1 && level <= 4) {
        m_encryptionLevel = level;
        updateEncryptionIndicator();
        emit encryptionLevelChanged(level);
    }
}

// ==================== УТИЛИТЫ ====================

void ProfileWidget::updateFromUser(const User& user)
{
    setNickname(user.username());
    setAvatarPath(user.avatarPath());
    setIsOnline(user.isOnline());
}

QString ProfileWidget::encryptionLevelName() const
{
    switch (m_encryptionLevel) {
        case 1: return "COMMERCIAL";
        case 2: return "GOVERNMENT";
        case 3: return "MILITARY_GRADE";
        case 4: return "QUANTUM_IMMUNE";
        default: return "Неизвестно";
    }
}

QString ProfileWidget::encryptionLevelColor() const
{
    switch (m_encryptionLevel) {
        case 1: return "#4caf50"; // Зеленый
        case 2: return "#2a82da"; // Синий
        case 3: return "#ff9800"; // Оранжевый
        case 4: return "#f44336"; // Красный
        default: return "#888888";
    }
}

// ==================== ОБРАБОТКА UI СОБЫТИЙ ====================

void ProfileWidget::onEditClicked()
{
    qDebug() << "[ProfileWidget] Запрошено редактирование профиля";
    emit editProfileRequested();
}

// ==================== ОБНОВЛЕНИЕ UI ====================

void ProfileWidget::updateAvatar()
{
    if (m_avatarPath.isEmpty()) {
        // Показываем эмодзи по умолчанию
        m_avatarLabel->setText("👤");
        m_avatarLabel->setStyleSheet(R"(
            background-color: #2a82da;
            border-radius: 20px;
            font-size: 20px;
            qproperty-alignment: AlignCenter;
            color: #ffffff;
        )");
    } else {
        // Пытаемся загрузить картинку
        QPixmap pixmap(m_avatarPath);
        if (!pixmap.isNull()) {
            // Масштабируем и обрезаем в круг
            QPixmap scaled = pixmap.scaled(40, 40, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
            m_avatarLabel->setPixmap(scaled);
            m_avatarLabel->setStyleSheet(R"(
                border-radius: 20px;
            )");
        } else {
            // Если не удалось загрузить, показываем эмодзи
            m_avatarLabel->setText("👤");
            m_avatarLabel->setStyleSheet(R"(
                background-color: #2a82da;
                border-radius: 20px;
                font-size: 20px;
                qproperty-alignment: AlignCenter;
                color: #ffffff;
            )");
        }
    }
}

void ProfileWidget::updateStatusIndicator()
{
    if (m_isOnline) {
        m_statusLabel->setText("● В сети");
        m_statusLabel->setStyleSheet("font-size: 11px; color: #4caf50;");
    } else {
        m_statusLabel->setText("● Не в сети");
        m_statusLabel->setStyleSheet("font-size: 11px; color: #888888;");
    }
}

void ProfileWidget::updateEncryptionIndicator()
{
    QString color = encryptionLevelColor();
    QString levelName = encryptionLevelName();
    
    // Меняем цвет индикатора
    m_encryptionLevelLabel->setStyleSheet(QString("font-size: 12px; color: %1;").arg(color));
    m_encryptionLevelLabel->setToolTip(QString("Уровень шифрования: %1").arg(levelName));
    
    // Меняем иконку в зависимости от уровня
    QString icon;
    switch (m_encryptionLevel) {
        case 1: icon = "🔓"; break; // Открытый замок для COMMERCIAL
        case 2: icon = "🔒"; break; // Замок для GOVERNMENT
        case 3: icon = "🛡"; break;  // Щит для MILITARY
        case 4: icon = "⚛"; break;  // Атом для QUANTUM_IMMUNE
        default: icon = "🔒";
    }
    m_encryptionLevelLabel->setText(icon);
}