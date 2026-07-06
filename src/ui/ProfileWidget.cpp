#include "ProfileWidget.h"
#include "models/User.h"
#include "core/Config.h"
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QPixmap>
#include <QPainter>
#include <QPainterPath>
#include <QDebug>

// ==================== КОНСТАНТЫ ====================
/// Путь к аватару по умолчанию в ресурсах Qt
static const QString DEFAULT_AVATAR_PATH = ":/images/default_avatar.png";

/// Размер аватара в пикселях
static const int AVATAR_SIZE = 40;

// ==================== ВСПОМОГАТЕЛЬНЫЕ ФУНКЦИИ ====================

/**
 * @brief Создает круглую аватарку из изображения
 * @param imagePath Путь к изображению (может быть путь к ресурсу Qt)
 * @param size Размер аватарки
 * @return Pixmap с круглой аватаркой
 */
static QPixmap createCircularAvatar(const QString& imagePath, int size)
{
    QPixmap pixmap;
    
    // Пытаемся загрузить изображение
    if (!imagePath.isEmpty()) {
        pixmap.load(imagePath);
    }
    
    // Если не загрузилось, используем аватар по умолчанию
    if (pixmap.isNull()) {
        pixmap.load(DEFAULT_AVATAR_PATH);
    }
    
    // Если даже дефолтный не загрузился, создаем placeholder
    if (pixmap.isNull()) {
        QPixmap placeholder(size, size);
        placeholder.fill(QColor("#2a82da"));
        return placeholder;
    }
    
    // Масштабируем с сохранением пропорций
    QPixmap scaled = pixmap.scaled(
        size, size,
        Qt::KeepAspectRatioByExpanding,
        Qt::SmoothTransformation
    );
    
    // Обрезаем по центру до квадрата
    QPixmap cropped = scaled.copy(
        (scaled.width() - size) / 2,
        (scaled.height() - size) / 2,
        size,
        size
    );
    
    // Создаем круглую маску
    QPixmap circularAvatar(size, size);
    circularAvatar.fill(Qt::transparent);
    
    QPainter painter(&circularAvatar);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    
    // Рисуем круглую маску
    QPainterPath path;
    path.addEllipse(0, 0, size, size);
    painter.setClipPath(path);
    painter.drawPixmap(0, 0, cropped);
    painter.end();
    
    return circularAvatar;
}

// ==================== КОНСТРУКТОР / ДЕСТРУКТОР ====================
ProfileWidget::ProfileWidget(QWidget *parent)
    : QWidget(parent),
      m_nickname("Anonymous User"),
      m_avatarPath(""),
      m_isOnline(false),
      m_encryptionLevel(4) // По умолчанию QUANTUM_IMMUNE
{
    setupUI();
    updateAvatar();
    updateStatusIndicator();
    updateEncryptionIndicator();
    qDebug() << "[ProfileWidget] Initialized.";
}

ProfileWidget::~ProfileWidget()
{
    qDebug() << "[ProfileWidget] Destroyed.";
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
    m_avatarLabel->setFixedSize(AVATAR_SIZE, AVATAR_SIZE);
    m_avatarLabel->setStyleSheet("background-color: transparent;");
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
    m_statusLabel = new QLabel("Offline", this);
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

/**
 * @brief Обновление отображения аватара
 * Загружает картинку из ресурсов или показывает fallback (эмодзи)
 */
void ProfileWidget::updateAvatar()
{
    QPixmap pixmap;
    bool useImage = false;

    // 1. Пытаемся загрузить аватар пользователя
    if (!m_avatarPath.isEmpty()) {
        pixmap.load(m_avatarPath);
        if (!pixmap.isNull()) {
            useImage = true;
        }
    }

    // 2. Если аватар не задан или не загрузился — используем дефолтный из ресурсов
    if (!useImage) {
        pixmap.load(DEFAULT_AVATAR_PATH);
        if (!pixmap.isNull()) {
            useImage = true;
            qDebug() << "[ProfileWidget] Аватарка загружена из ресурсов:" << DEFAULT_AVATAR_PATH;
        }
    }

    // 3. Применяем аватар
    if (useImage) {
        // Создаем круглую аватарку
        QPixmap circularAvatar = createCircularAvatar(m_avatarPath, AVATAR_SIZE);
        
        // Устанавливаем аватар
        m_avatarLabel->setPixmap(circularAvatar);
        m_avatarLabel->setStyleSheet("background-color: transparent;");
    } else {
        // Fallback: показываем эмодзи, если даже дефолтный ресурс не загрузился
        m_avatarLabel->setText("");
        m_avatarLabel->setStyleSheet(R"(
            background-color: #2a82da;
            border-radius: 20px;
            font-size: 20px;
            qproperty-alignment: AlignCenter;
            color: #ffffff;
        )");
        qWarning() << "[ProfileWidget] Не удалось загрузить аватар по умолчанию:" << DEFAULT_AVATAR_PATH;
    }
}

void ProfileWidget::updateStatusIndicator()
{
    if (m_isOnline) {
        m_statusLabel->setText("● Online");
        m_statusLabel->setStyleSheet("font-size: 11px; color: #4caf50;");
    } else {
        m_statusLabel->setText("● Offline");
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
        case 2: icon = "💼"; break; // Замок для GOVERNMENT
        case 3: icon = "🛡"; break;  // Щит для MILITARY
        case 4: icon = "🔐"; break;  // Атом для QUANTUM_IMMUNE
        default: icon = "🔒";
    }
    m_encryptionLevelLabel->setText(icon);
}