#pragma once

#include <QWidget>
#include <QVBoxLayout>
#include <QScrollArea>
#include <QTextEdit>
#include <QPushButton>
#include <QLabel>
#include <QMap>

// Forward declarations (не включаем тяжелые заголовки, чтобы ускорить компиляцию)
class Message;
class MessageBubble;
class Contact;
class MessageDAO;
class SessionDAO;
class EncryptionManager;
class NetworkManager;

/**
 * @brief ChatWindow — окно активного чата с конкретным контактом.
 *
 * Архитектурная роль:
 * - Отображает историю переписки (лента сообщений) через MessageBubble.
 * - Обеспечечивает ввод и отправку новых сообщений.
 * - Автоматически шифрует исходящие сообщения (через EncryptionManager + SessionDAO).
 * - Автоматически дешифрует входящие сообщения и отрисовывает их.
 * - Отслеживает статусы доставки (галочки) и факт прочтения.
 * - Группирует сообщения от одного отправителя (аватарка только у первого).
 *
 * Принцип анонимности: UI не видит сырых ключей или шифротекстов.
 * Вся криптография происходит "под капотом" при вызове методов ядра.
 */
class ChatWindow : public QWidget
{
    Q_OBJECT

public:
    explicit ChatWindow(QWidget *parent = nullptr);
    ~ChatWindow() override;

    // ==================== УПРАВЛЕНИЕ ЧАТОМ ====================
    /**
     * @brief Открыть чат с конкретным контактом.
     * Загружает историю сообщений из MessageDAO и отрисовывает их.
     * @param contactUsername Никнейм собеседника.
     */
    void openChat(const QString& contactUsername);

    /**
     * @brief Очистка ленты сообщений и сброс состояния.
     */
    void clearChat();

    /**
     * @brief Получение никнейма текущего собеседника.
     */
    QString currentContactUsername() const;

    /**
     * @brief Проверка, открыт ли чат.
     */
    bool isChatOpen() const;

signals:
    // ==================== СИГНАЛЫ ДЛЯ MAINWINDOW ====================
    /// Сообщение успешно зашифровано и отправлено (для обновления счетчиков/статусов)
    void messageSentSuccessfully(const QString& messageId);

    /// Запрос на показ профиля/информации о контакте
    void contactInfoRequested(const QString& username);

    /// Запрос на показ информации о конкретном сообщении
    void messageInfoRequested(const QString& messageId);

private slots:
    // ==================== ОБРАБОТКА UI СОБЫТИЙ ====================
    /// Нажата кнопка "Отправить" или Enter в поле ввода
    void onSendClicked();

    /// Нажата кнопка "Информация о контакте" в шапке
    void onContactInfoClicked();

    // ==================== ОБРАБОТКА СИГНАЛОВ ЯДРА ====================
    /// Получено новое сообщение (от MessageDAO). 
    /// ВАЖНО: Тип Message теперь полностью совпадает с сигналом MessageDAO!
    void onNewMessageReceived(const Message& message);

    /// Изменился статус прочтения сообщения
    void onMessageReadStatusChanged(const QString& messageId, bool isRead);

    // ==================== ОБРАБОТКА СИГНАЛОВ MESSAGEBUBBLE ====================
    /// Запрошено контекстное меню для сообщения
    void onBubbleContextMenuRequested(const QPoint& pos);

    /// Запрошена информация о сообщении
    void onBubbleMessageInfoRequested();

protected:
    // ==================== ПЕРЕОПРЕДЕЛЕНИЕ СОБЫТИЙ QT ====================
    /**
     * @brief Фильтр событий для отслеживания нажатий Enter в поле ввода 
     * и других специфичных UI-событий.
     * ДОЛЖЕН быть в секции protected, иначе Qt MOC и компилятор могут его не найти.
     */
    bool eventFilter(QObject *obj, QEvent *event) override;

private:
    // ==================== ПОСТРОЕНИЕ UI ====================
    void setupUI();
    void setupHeader();
    void setupMessageArea();
    void setupInputArea();
    void connectSignals();

    // ==================== ЛОГИКА ЧАТА ====================
    /// Загрузка истории сообщений из БД и отрисовка
    void loadHistory();

    /// Отрисовка одного "пузырька" сообщения в ленте
    void renderMessage(const Message& message, bool showHeader = true);

    /// Отправка текущего текста из поля ввода (шифрование + сеть)
    void sendCurrentMessage();

    /// Прокрутка ленты в самый низ (к новому сообщению)
    void scrollToBottom();

    /// Обновление группировки сообщений (показ/скрытие аватарок)
    void updateMessageGrouping();

    /// Поиск пузырька по ID сообщения
    MessageBubble* findBubbleByMessageId(const QString& messageId) const;

    /// Удаление пузырька из ленты
    void removeBubble(const QString& messageId);

    // ==================== UI КОМПОНЕНТЫ ====================
    // --- Шапка чата ---
    QWidget* m_header;
    QLabel* m_contactAvatar;        // Аватарка собеседника
    QLabel* m_contactName;          // Имя/никнейм
    QLabel* m_contactStatus;        // "В сети" / "Был(а) 5 мин назад"
    QPushButton* m_contactInfoBtn;  // Кнопка "i" (информация)

    // --- Лента сообщений ---
    QScrollArea* m_messageScrollArea;
    QWidget* m_messageContainer;    // Контейнер внутри ScrollArea
    QVBoxLayout* m_messagesLayout;  // Layout для "пузырьков"

    // --- Панель ввода ---
    QWidget* m_inputArea;
    QTextEdit* m_messageInput;      // Поле ввода (поддержка многострочности)
    QPushButton* m_attachBtn;       // Кнопка прикрепления файла (заглушка)
    QPushButton* m_sendBtn;         // Кнопка отправки

    // ==================== СОСТОЯНИЕ ====================
    QString m_currentContact;       // Никнейм текущего собеседника
    bool m_isChatOpen;              // Флаг, открыт ли чат

    // Карта для быстрого поиска пузырьков по ID сообщения
    QMap<QString, MessageBubble*> m_messageBubbles;
};