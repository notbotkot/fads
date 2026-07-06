#include "MessageBubble.h"
#include "models/Message.h"
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QMenu>
#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QDebug>
#include <QPixmap>
#include <QPainter>
#include <QPainterPath>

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
        
        QPainter painter(&placeholder);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::white);
        painter.setFont(QFont("Arial", size / 2, QFont::Bold));
        painter.drawText(placeholder.rect(), Qt::AlignCenter, "");
        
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

// ==================== КОНСТРУКТОРЫ / ДЕСТРУКТОР ====================
MessageBubble::MessageBubble(QWidget *parent)
    : QWidget(parent),
      m_deliveryStatus(Message::StatusPending),
      m_isOutgoing(false),
      m_showHeader(true),
      m_isSystemMessage(false)
{
    setupUI();
}

MessageBubble::MessageBubble(const Message& message, bool showHeader, QWidget *parent)
    : QWidget(parent),
      m_deliveryStatus(Message::StatusPending),
      m_isOutgoing(false),
      m_showHeader(showHeader),
      m_isSystemMessage(false)
{
    setupUI();
    updateFromMessage(message);
}

MessageBubble::~MessageBubble()
{
}

// ==================== ГЕТТЕРЫ И СЕТТЕРЫ ====================
QString MessageBubble::content() const
{
    return m_content;
}

void MessageBubble::setContent(const QString& content)
{
    if (m_content != content) {
        m_content = content;
        if (m_contentLabel) {
            m_contentLabel->setText(content);
        }
        if (m_systemMessageLabel) {
            m_systemMessageLabel->setText(content);
        }
        emit contentChanged(content);
    }
}

bool MessageBubble::isOutgoing() const
{
    return m_isOutgoing;
}

void MessageBubble::setIsOutgoing(bool outgoing)
{
    if (m_isOutgoing != outgoing) {
        m_isOutgoing = outgoing;
        applyStyle();
        updateLayout();
        emit directionChanged(outgoing);
    }
}

bool MessageBubble::showHeader() const
{
    return m_showHeader;
}

void MessageBubble::setShowHeader(bool show)
{
    if (m_showHeader != show) {
        m_showHeader = show;
        updateLayout();
        emit headerVisibilityChanged(show);
    }
}

QString MessageBubble::formattedTime() const
{
    return m_time;
}

QString MessageBubble::statusIndicator() const
{
    switch (static_cast<Message::DeliveryStatus>(m_deliveryStatus)) {
        case Message::StatusPending:   return "";
        case Message::StatusSent:      return "✓";
        case Message::StatusDelivered: return "✓✓";
        case Message::StatusRead:      return "✓✓";
        case Message::StatusError:     return "⚠";
        default:                       return "";
    }
}

// ==================== УТИЛИТЫ ====================
void MessageBubble::updateFromMessage(const Message& message)
{
    m_content = message.content();
    m_senderName = message.isOutgoing() ? "Вы" : message.sender();
    m_time = message.formattedTime();
    m_deliveryStatus = message.deliveryStatus();
    m_isOutgoing = message.isOutgoing();
    m_isSystemMessage = message.isSystemMessage();
    
    // Обновляем UI
    if (m_isSystemMessage) {
        if (m_systemMessageLabel) {
            m_systemMessageLabel->setText(m_content);
        }
    } else {
        if (m_contentLabel) {
            m_contentLabel->setText(m_content);
        }
        if (m_timeLabel) {
            m_timeLabel->setText(m_time);
        }
        if (m_statusLabel) {
            m_statusLabel->setText(statusIndicator());
            // Синий цвет для прочитанных исходящих сообщений
            if (m_isOutgoing && m_deliveryStatus == Message::StatusRead) {
                m_statusLabel->setStyleSheet("color: #4fc3f7; font-size: 11px;");
            } else if (m_isOutgoing) {
                m_statusLabel->setStyleSheet("color: #888888; font-size: 11px;");
            }
        }
        if (m_senderNameLabel) {
            m_senderNameLabel->setText(m_senderName);
        }
    }
    
    applyStyle();
    updateLayout();
}

void MessageBubble::updateDeliveryStatus(int status)
{
    if (m_deliveryStatus != status) {
        m_deliveryStatus = status;
        if (m_statusLabel) {
            m_statusLabel->setText(statusIndicator());
            // Меняем цвет в зависимости от статуса
            if (m_deliveryStatus == Message::StatusRead) {
                m_statusLabel->setStyleSheet("color: #4fc3f7; font-size: 11px;");
            } else if (m_deliveryStatus == Message::StatusError) {
                m_statusLabel->setStyleSheet("color: #f44336; font-size: 11px;");
            } else {
                m_statusLabel->setStyleSheet("color: #888888; font-size: 11px;");
            }
        }
    }
}

// ==================== ПОСТРОЕНИЕ UI ====================
void MessageBubble::setupUI()
{
    setStyleSheet("background-color: transparent;");
    setContextMenuPolicy(Qt::CustomContextMenu);
    connect(this, &QWidget::customContextMenuRequested,
            this, &MessageBubble::onContextMenu);
}

void MessageBubble::applyStyle()
{
    if (m_isSystemMessage) {
        // Системные сообщения — серый курсив по центру
        if (m_systemMessageLabel) {
            m_systemMessageLabel->setStyleSheet(
                "color: #888888; "
                "font-size: 12px; "
                "font-style: italic; "
                "padding: 8px 16px; "
                "background-color: #2d2d2d; "
                "border-radius: 12px;"
            );
        }
        return;
    }
    
    // Обычные сообщения
    if (m_contentLabel) {
        if (m_isOutgoing) {
            // Исходящее — синий фон справа
            m_contentLabel->setStyleSheet(
                "background-color: #2a82da; "
                "color: #ffffff; "
                "border-radius: 12px; "
                "padding: 10px 14px; "
                "font-size: 14px;"
            );
        } else {
            // Входящее — серый фон слева
            m_contentLabel->setStyleSheet(
                "background-color: #2d2d2d; "
                "color: #ffffff; "
                "border-radius: 12px; "
                "padding: 10px 14px; "
                "font-size: 14px;"
            );
        }
    }
}

void MessageBubble::updateLayout()
{
    // Удаляем старый layout, если он есть
    QLayout* oldLayout = layout();
    if (oldLayout) {
        // Очищаем все виджеты из layout
        while (QLayoutItem* item = oldLayout->takeAt(0)) {
            if (item->widget()) {
                item->widget()->setParent(nullptr);
            }
            delete item;
        }
        delete oldLayout;
    }
    
    if (m_isSystemMessage) {
        setupSystemMessage();
    } else {
        setupRegularMessage();
    }
}

void MessageBubble::setupSystemMessage()
{
    QHBoxLayout* mainLayout = new QHBoxLayout(this);
    mainLayout->setContentsMargins(0, 4, 0, 4);
    mainLayout->addStretch();
    
    m_systemMessageLabel = new QLabel(m_content, this);
    m_systemMessageLabel->setAlignment(Qt::AlignCenter);
    m_systemMessageLabel->setWordWrap(true);
    m_systemMessageLabel->setMaximumWidth(400);
    mainLayout->addWidget(m_systemMessageLabel);
    
    mainLayout->addStretch();
    applyStyle();
}

void MessageBubble::setupRegularMessage()
{
    QHBoxLayout* mainLayout = new QHBoxLayout(this);
    mainLayout->setContentsMargins(10, 2, 10, 2);
    mainLayout->setSpacing(8);
    
    if (m_isOutgoing) {
        // Исходящее: [Stretch] [Контент] [Время+Статус]
        mainLayout->addStretch();
        
        // Контейнер для времени и статуса
        QVBoxLayout* metaLayout = new QVBoxLayout();
        metaLayout->setSpacing(2);
        metaLayout->setContentsMargins(0, 0, 0, 0);
        metaLayout->addStretch();
        
        // Время и статус в одной строке
        QHBoxLayout* timeStatusLayout = new QHBoxLayout();
        timeStatusLayout->setSpacing(4);
        timeStatusLayout->setContentsMargins(0, 0, 0, 0);
        
        m_timeLabel = new QLabel(m_time, this);
        m_timeLabel->setStyleSheet("color: #888888; font-size: 11px;");
        timeStatusLayout->addWidget(m_timeLabel);
        
        m_statusLabel = new QLabel(statusIndicator(), this);
        m_statusLabel->setStyleSheet("color: #888888; font-size: 11px;");
        timeStatusLayout->addWidget(m_statusLabel);
        
        metaLayout->addLayout(timeStatusLayout);
        mainLayout->addLayout(metaLayout);
        
        // Контент сообщения
        m_contentLabel = new QLabel(m_content, this);
        m_contentLabel->setWordWrap(true);
        m_contentLabel->setMaximumWidth(450);
        m_contentLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
        mainLayout->addWidget(m_contentLabel);
        
    } else {
        // Входящее: [Аватар] [Имя + Контент + Время] [Stretch]
        
        // Аватарка (только если showHeader)
        if (m_showHeader) {
            QLabel* avatarLabel = new QLabel(this);
            QPixmap avatar = createCircularAvatar("", AVATAR_SIZE);
            avatarLabel->setPixmap(avatar);
            avatarLabel->setFixedSize(AVATAR_SIZE, AVATAR_SIZE);
            avatarLabel->setStyleSheet("background-color: transparent;");
            mainLayout->addWidget(avatarLabel);
        } else {
            // Пустое пространство вместо аватарки
            QLabel* spacer = new QLabel(this);
            spacer->setFixedSize(AVATAR_SIZE, AVATAR_SIZE);
            spacer->setStyleSheet("background-color: transparent;");
            mainLayout->addWidget(spacer);
        }
        
        // Контейнер для имени, контента и времени
        QVBoxLayout* contentContainer = new QVBoxLayout();
        contentContainer->setSpacing(2);
        contentContainer->setContentsMargins(0, 0, 0, 0);
        
        // Имя отправителя (только если showHeader)
        if (m_showHeader) {
            m_senderNameLabel = new QLabel(m_senderName, this);
            m_senderNameLabel->setStyleSheet(
                "color: #aaaaaa; "
                "font-size: 12px; "
                "font-weight: bold; "
                "padding-left: 4px;"
            );
            contentContainer->addWidget(m_senderNameLabel);
        }
        
        // Контент сообщения
        m_contentLabel = new QLabel(m_content, this);
        m_contentLabel->setWordWrap(true);
        m_contentLabel->setMaximumWidth(450);
        m_contentLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
        contentContainer->addWidget(m_contentLabel);
        
        // Время
        m_timeLabel = new QLabel(m_time, this);
        m_timeLabel->setStyleSheet(
            "color: #888888; "
            "font-size: 11px; "
            "padding-left: 4px;"
        );
        contentContainer->addWidget(m_timeLabel);
        
        mainLayout->addLayout(contentContainer);
        mainLayout->addStretch();
    }
    
    applyStyle();
}

// ==================== ОБРАБОТКА UI СОБЫТИЙ ====================
void MessageBubble::onContextMenu(const QPoint& pos)
{
    if (m_isSystemMessage) {
        return; // Для системных сообщений меню не показываем
    }
    
    QMenu menu(this);
    menu.setStyleSheet(R"(
        QMenu {
            background-color: #252525;
            border: 1px solid #3d3d3d;
            border-radius: 4px;
            padding: 4px;
        }
        QMenu::item {
            padding: 8px 20px;
            color: #ffffff;
            font-size: 13px;
        }
        QMenu::item:selected {
            background-color: #2a82da;
        }
    )");
    
    // Действие "Копировать"
    QAction* copyAction = menu.addAction("📋 Копировать");
    connect(copyAction, &QAction::triggered, this, [this]() {
        QClipboard* clipboard = QApplication::clipboard();
        clipboard->setText(m_content);
        qDebug() << "[MessageBubble] Текст скопирован в буфер обмена";
    });
    
    menu.addSeparator();
    
    // Действие "Информация"
    QAction* infoAction = menu.addAction("ℹ Информация");
    connect(infoAction, &QAction::triggered, this, [this]() {
        emit messageInfoRequested();
    });
    
    menu.addSeparator();
    
    // Действие "Удалить" (только для своих сообщений)
    if (m_isOutgoing) {
        QAction* deleteAction = menu.addAction("🗑 Удалить");
        connect(deleteAction, &QAction::triggered, this, [this]() {
            qDebug() << "[MessageBubble] Запрошено удаление сообщения";
            // TODO: Реализовать удаление через MessageDAO
        });
    }
    
    menu.exec(mapToGlobal(pos));
    emit contextMenuRequested(pos);
}