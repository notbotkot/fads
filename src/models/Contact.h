#pragma once

#include <QString>
#include <QDateTime>
#include <QMetaType>

// Наследуемся от базовой модели User, чтобы переиспользовать 
// username, displayName, avatarPath, isOnline и т.д.
#include "User.h" 

/**
 * @brief Модель данных Контакта для UI (Списка диалогов).
 * 
 * Наследует анонимные данные пользователя (User) и добавляет 
 * метаданные чата, необходимые для отрисовки интерфейса:
 * превью последнего сообщения, счетчик непрочитанных, статус закрепления.
 * 
 * Принцип анонимности сохраняется: здесь НЕТ реальных имен, телефонов или email.
 * 
 * Использует Q_GADGET для интеграции с мета-объектной системой Qt.
 */
class Contact : public User
{
    Q_GADGET

    // Свойства, специфичные для Контакта (чата)
    Q_PROPERTY(QString lastMessagePreview READ lastMessagePreview WRITE setLastMessagePreview)
    Q_PROPERTY(QDateTime lastMessageTimestamp READ lastMessageTimestamp WRITE setLastMessageTimestamp)
    Q_PROPERTY(int unreadCount READ unreadCount WRITE setUnreadCount)
    Q_PROPERTY(bool isPinned READ isPinned WRITE setIsPinned)
    Q_PROPERTY(bool isMuted READ isMuted WRITE setIsMuted)
    Q_PROPERTY(bool hasDraft READ hasDraft WRITE setHasDraft)

public:
    // ==================== КОНСТРУКТОРЫ ====================
    
    /// Конструктор по умолчанию
    Contact();
    
    /// Конструктор на основе базового пользователя
    explicit Contact(const User& user);
    
    /// Полный конструктор
    Contact(const QString& username, const QString& displayName = QString(), const QString& avatarPath = QString());

    /// Конструктор копирования и оператор присваивания
    Contact(const Contact&) = default;
    Contact& operator=(const Contact&) = default;
    
    ~Contact() = default;

    // ==================== ГЕТТЕРЫ И СЕТТЕРЫ (МЕТАДАННЫЕ ЧАТА) ====================
    
    /// Текстовое превью последнего сообщения (обрезается до ~40 символов для UI)
    QString lastMessagePreview() const;
    void setLastMessagePreview(const QString& preview);

    /// Время отправки/получения последнего сообщения (используется для сортировки чатов)
    QDateTime lastMessageTimestamp() const;
    void setLastMessageTimestamp(const QDateTime& timestamp);

    /// Количество непрочитанных сообщений в этом чате
    int unreadCount() const;
    void setUnreadCount(int count);
    
    /// Инкремент счетчика непрочитанных (когда приходит новое сообщение)
    void incrementUnreadCount();
    
    /// Сброс счетчика непрочитанных (когда пользователь открыл чат)
    void clearUnreadCount();

    /// Закреплен ли чат вверху списка
    bool isPinned() const;
    void setIsPinned(bool pinned);

    /// Включен ли режим "Не беспокоить" для этого чата
    bool isMuted() const;
    void setIsMuted(bool muted);

    /// Есть ли в поле ввода не отправленный текст (черновик)
    bool hasDraft() const;
    void setHasDraft(bool hasDraft);

    // ==================== ВСПОМОГАТЕЛЬНЫЕ МЕТОДЫ ДЛЯ UI ====================
    
    /**
     * @brief Возвращает время для отображения в списке чатов.
     * - Если сообщение было сегодня: "14:30"
     * - Если вчера: "Вчера"
     * - Если на этой неделе: "Пн", "Вт"
     * - Если давно: "12.05.2023"
     */
    QString formattedLastMessageTime() const;

    /**
     * @brief Возвращает строку счетчика для UI.
     * - Если 0: пустая строка
     * - Если < 100: "5", "99"
     * - Если >= 100: "99+"
     */
    QString formattedUnreadCount() const;

    /**
     * @brief Проверка, есть ли в чате непрочитанные сообщения.
     */
    bool hasUnreadMessages() const;

    // ==================== ОПЕРАТОРЫ СРАВНЕНИЯ (ДЛЯ СОРТИРОВКИ СПИСКА ЧАТОВ) ====================
    
    /**
     * @brief Сравнение для сортировки списка чатов.
     * Правила сортировки:
     * 1. Закрепленные чаты всегда выше.
     * 2. Затем по времени последнего сообщения (новые выше).
     * 3. Если время одинаковое - по алфавиту.
     */
    bool operator<(const Contact& other) const;
    
    bool operator==(const Contact& other) const;
    bool operator!=(const Contact& other) const;

private:
    // ==================== ПОЛЯ (МЕТАДАННЫЕ ЧАТА) ====================
    
    QString m_lastMessagePreview;  ///< Превью текста последнего сообщения
    QDateTime m_lastMessageTimestamp; ///< Время последнего сообщения
    int m_unreadCount;             ///< Счетчик непрочитанных сообщений
    bool m_isPinned;               ///< Флаг закрепления чата
    bool m_isMuted;                ///< Флаг отключения уведомлений
    bool m_hasDraft;               ///< Флаг наличия черновика сообщения
};

// Регистрируем Contact в системе мета-объектов Qt
Q_DECLARE_METATYPE(Contact)