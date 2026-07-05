#pragma once

#include <QWidget>
#include <QLabel>
#include <QPushButton>

// Forward declarations
class Message;

/**
 * @brief MessageBubble — виджет для отображения отдельного сообщения в чате.
 * 
 * Архитектурная роль:
 * 1. Отображает текст сообщения с форматированием.
 * 2. Показывает время отправки и статус доставки (галочки).
 * 3. Поддерживает два режима: входящее (слева) и исходящее (справа) сообщение.
 * 4. Опционально показывает аватарку и имя отправителя (для группировки).
 * 5. Поддерживает системные сообщения (уведомления по центру).
 * 
 * Принцип анонимности: показывает только никнейм отправителя, без реальных данных.
 */
class MessageBubble : public QWidget
{
    Q_OBJECT

    Q_PROPERTY(QString content READ content WRITE setContent NOTIFY contentChanged)
    Q_PROPERTY(bool isOutgoing READ isOutgoing WRITE setIsOutgoing NOTIFY directionChanged)
    Q_PROPERTY(bool showHeader READ showHeader WRITE setShowHeader NOTIFY headerVisibilityChanged)

public:
    explicit MessageBubble(QWidget *parent = nullptr);
    
    /**
     * @brief Конструктор с инициализацией из модели Message.
     * @param message Модель сообщения для отображения.
     * @param showHeader Показывать ли аватарку и имя (для первого сообщения в серии).
     * @param parent Родительский виджет.
     */
    explicit MessageBubble(const Message& message, bool showHeader = true, QWidget *parent = nullptr);
    
    ~MessageBubble() override;

    // ==================== ГЕТТЕРЫ И СЕТТЕРЫ ====================
    
    /// Текстовое содержимое сообщения
    QString content() const;
    void setContent(const QString& content);
    
    /// Исходящее ли сообщение (true = справа, false = слева)
    bool isOutgoing() const;
    void setIsOutgoing(bool outgoing);
    
    /// Показывать ли заголовок (аватарку и имя)
    bool showHeader() const;
    void setShowHeader(bool show);
    
    /// Время отправки сообщения
    QString formattedTime() const;
    
    /// Статус доставки (галочки)
    QString statusIndicator() const;

    // ==================== УТИЛИТЫ ====================
    
    /**
     * @brief Обновление всех данных из модели Message.
     */
    void updateFromMessage(const Message& message);
    
    /**
     * @brief Обновление только статуса доставки (без перерисовки всего пузырька).
     */
    void updateDeliveryStatus(int status);

signals:
    // ==================== СИГНАЛЫ ====================
    
    /// Содержимое сообщения изменилось
    void contentChanged(const QString& content);
    
    /// Направление сообщения изменилось
    void directionChanged(bool isOutgoing);
    
    /// Видимость заголовка изменилась
    void headerVisibilityChanged(bool show);
    
    /// Запрошено контекстное меню (правый клик)
    void contextMenuRequested(const QPoint& pos);
    
    /// Запрошена информация о сообщении
    void messageInfoRequested();

private slots:
    // ==================== ОБРАБОТКА UI СОБЫТИЙ ====================
    
    /// Обработка события контекстного меню
    void onContextMenu(const QPoint& pos);

private:
    // ==================== ПОСТРОЕНИЕ UI ====================
    
    void setupUI();
    void applyStyle();
    void updateLayout();
    
    /// Создание контейнера для системного сообщения
    void setupSystemMessage();
    
    /// Создание контейнера для обычного сообщения
    void setupRegularMessage();

    // ==================== UI КОМПОНЕНТЫ ====================
    
    // --- Для обычных сообщений ---
    QLabel* m_avatarLabel;              ///< Аватарка отправителя (опционально)
    QLabel* m_senderNameLabel;          ///< Имя отправителя (опционально)
    QLabel* m_contentLabel;             ///< Текст сообщения
    QLabel* m_timeLabel;                ///< Время отправки
    QLabel* m_statusLabel;              ///< Статус доставки (галочки)
    
    // --- Для системных сообщений ---
    QLabel* m_systemMessageLabel;       ///< Текст системного уведомления

    // ==================== СОСТОЯНИЕ ====================
    
    QString m_content;                  ///< Текст сообщения
    QString m_senderName;               ///< Имя отправителя
    QString m_senderAvatar;             ///< Путь к аватарке
    QString m_time;                     ///< Форматированное время
    int m_deliveryStatus;               ///< Статус доставки (Message::DeliveryStatus)
    bool m_isOutgoing;                  ///< Исходящее сообщение
    bool m_showHeader;                  ///< Показывать заголовок
    bool m_isSystemMessage;             ///< Системное сообщение
};