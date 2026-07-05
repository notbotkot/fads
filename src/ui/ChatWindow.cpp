#include "ChatWindow.h"
#include "core/Application.h"
#include "models/Message.h"
#include "models/Contact.h"
#include "database/MessageDAO.h"
#include "database/SessionDAO.h"
#include "crypto/EncryptionManager.h"
#include "network/NetworkManager.h"
#include "network/MessageProtocol.h"
#include "ui/MessageBubble.h"

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QKeyEvent>
#include <QScrollBar>
#include <QDateTime>
#include <QMessageBox>
#include <QDebug>
#include <QLayoutItem>

// ==================== КОНСТРУКТОР / ДЕСТРУКТОР ====================

ChatWindow::ChatWindow(QWidget *parent)
    : QWidget(parent),
      m_isChatOpen(false)
{
    setupUI();
    connectSignals();
    qDebug() << "[ChatWindow] Инициализирован.";
}

ChatWindow::~ChatWindow()
{
    qDebug() << "[ChatWindow] Уничтожен.";
}

// ==================== ПОСТРОЕНИЕ UI ====================

void ChatWindow::setupUI()
{
    setStyleSheet("background-color: #1e1e1e;");
    
    QVBoxLayout* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);

    // 1. Шапка чата
    setupHeader();
    mainLayout->addWidget(m_header);

    // 2. Лента сообщений
    setupMessageArea();
    mainLayout->addWidget(m_messageScrollArea, 1);

    // 3. Панель ввода
    setupInputArea();
    mainLayout->addWidget(m_inputArea);
}

void ChatWindow::setupHeader()
{
    m_header = new QWidget(this);
    m_header->setFixedHeight(60);
    m_header->setStyleSheet("background-color: #252525; border-bottom: 1px solid #3d3d3d;");

    QHBoxLayout* headerLayout = new QHBoxLayout(m_header);
    headerLayout->setContentsMargins(15, 0, 15, 0);
    headerLayout->setSpacing(10);

    // Аватарка (круглый QLabel)
    m_contactAvatar = new QLabel("", m_header);
    m_contactAvatar->setFixedSize(40, 40);
    m_contactAvatar->setStyleSheet(R"(
        background-color: #2a82da;
        border-radius: 20px;
        font-size: 20px;
        qproperty-alignment: AlignCenter;
    )");
    headerLayout->addWidget(m_contactAvatar);

    // Имя контакта
    m_contactName = new QLabel(tr("Select a contact"), m_header);
    m_contactName->setStyleSheet("font-size: 16px; font-weight: bold; color: #ffffff;");
    headerLayout->addWidget(m_contactName);

    // Статус
    m_contactStatus = new QLabel("", m_header);
    m_contactStatus->setStyleSheet("font-size: 12px; color: #888888;");
    headerLayout->addWidget(m_contactStatus);

    headerLayout->addStretch();

    // Кнопка информации
    m_contactInfoBtn = new QPushButton("ℹ", m_header);
    m_contactInfoBtn->setFixedSize(36, 36);
    m_contactInfoBtn->setStyleSheet(R"(
        QPushButton {
            background-color: transparent;
            border: none;
            color: #ffffff;
            font-size: 18px;
        }
        QPushButton:hover {
            background-color: #3d3d3d;
            border-radius: 18px;
        }
    )");
    m_contactInfoBtn->setToolTip(tr("Contact information"));
    headerLayout->addWidget(m_contactInfoBtn);
}

void ChatWindow::setupMessageArea()
{
    m_messageScrollArea = new QScrollArea(this);
    m_messageScrollArea->setWidgetResizable(true);
    m_messageScrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_messageScrollArea->setStyleSheet("QScrollArea { border: none; background-color: #1e1e1e; }");

    m_messageContainer = new QWidget();
    m_messageContainer->setStyleSheet("background-color: #1e1e1e;");

    m_messagesLayout = new QVBoxLayout(m_messageContainer);
    m_messagesLayout->setContentsMargins(15, 15, 15, 15);
    m_messagesLayout->setSpacing(4);
    m_messagesLayout->addStretch(); // Stretch внизу, чтобы сообщения прижимались к верху

    m_messageScrollArea->setWidget(m_messageContainer);
}

void ChatWindow::setupInputArea()
{
    m_inputArea = new QWidget(this);
    m_inputArea->setFixedHeight(80);
    m_inputArea->setStyleSheet("background-color: #252525; border-top: 1px solid #3d3d3d;");

    QHBoxLayout* inputLayout = new QHBoxLayout(m_inputArea);
    inputLayout->setContentsMargins(15, 10, 15, 10);
    inputLayout->setSpacing(10);

    // Кнопка прикрепления (заглушка)
    m_attachBtn = new QPushButton("📎", m_inputArea);
    m_attachBtn->setFixedSize(40, 40);
    m_attachBtn->setStyleSheet(R"(
        QPushButton {
            background-color: transparent;
            border: none;
            color: #888888;
            font-size: 20px;
        }
        QPushButton:hover {
            color: #ffffff;
        }
    )");
    m_attachBtn->setToolTip(tr("Attach file (coming soon)"));
    inputLayout->addWidget(m_attachBtn);

    // Поле ввода
    m_messageInput = new QTextEdit(m_inputArea);
    m_messageInput->setPlaceholderText(tr("Enter message..."));
    m_messageInput->setMaximumHeight(60);
    m_messageInput->setStyleSheet(R"(
        QTextEdit {
            background-color: #2d2d2d;
            border: 1px solid #3d3d3d;
            border-radius: 4px;
            padding: 8px;
            color: #ffffff;
            font-size: 14px;
        }
        QTextEdit:focus {
            border: 1px solid #2a82da;
        }
    )");
    inputLayout->addWidget(m_messageInput, 1);

    // Кнопка отправки
    m_sendBtn = new QPushButton("➤", m_inputArea);
    m_sendBtn->setFixedSize(50, 50);
    m_sendBtn->setStyleSheet(R"(
        QPushButton {
            background-color: #2a82da;
            border: none;
            border-radius: 25px;
            color: #ffffff;
            font-size: 20px;
        }
        QPushButton:hover {
            background-color: #3a92ea;
        }
        QPushButton:pressed {
            background-color: #1a72ca;
        }
        QPushButton:disabled {
            background-color: #555555;
        }
    )");
    m_sendBtn->setToolTip(tr("Send message"));
    inputLayout->addWidget(m_sendBtn);
}

void ChatWindow::connectSignals()
{
    // Кнопки
    connect(m_sendBtn, &QPushButton::clicked, this, &ChatWindow::onSendClicked);
    connect(m_contactInfoBtn, &QPushButton::clicked, this, &ChatWindow::onContactInfoClicked);

    // Enter для отправки, Shift+Enter для новой строки
    m_messageInput->installEventFilter(this);

    // Сигналы от MessageDAO
    MessageDAO* msgDAO = Application::instance().messageDAO();
    if (msgDAO) {
        connect(msgDAO, &MessageDAO::newMessageReceived,
                this, &ChatWindow::onNewMessageReceived);
        connect(msgDAO, &MessageDAO::messageReadStatusChanged,
                this, &ChatWindow::onMessageReadStatusChanged);
    }
}

// ==================== УПРАВЛЕНИЕ ЧАТОМ ====================

void ChatWindow::openChat(const QString& contactUsername)
{
    if (contactUsername.isEmpty()) {
        qWarning() << "[ChatWindow] Пустой никнейм контакта!";
        return;
    }

    qDebug() << "[ChatWindow] Открытие чата с" << contactUsername;
    m_currentContact = contactUsername;
    m_isChatOpen = true;

    // Обновляем шапку
    m_contactName->setText(contactUsername);
    m_contactStatus->setText(tr("Online")); // TODO: Получать реальный статус из ContactDAO

    // Очищаем ленту и загружаем историю
    clearChat();
    loadHistory();

    // Помечаем все сообщения как прочитанные
    MessageDAO* msgDAO = Application::instance().messageDAO();
    if (msgDAO) {
        msgDAO->markChatAsRead(contactUsername);
    }
}

void ChatWindow::clearChat()
{
    // Удаляем все пузырьки из карты
    m_messageBubbles.clear();

    // Удаляем все виджеты из layout (кроме stretch)
    while (m_messagesLayout->count() > 1) {
        QLayoutItem* item = m_messagesLayout->takeAt(0);
        if (item->widget()) {
            item->widget()->deleteLater();
        }
        delete item;
    }
}

QString ChatWindow::currentContactUsername() const
{
    return m_currentContact;
}

bool ChatWindow::isChatOpen() const
{
    return m_isChatOpen;
}

// ==================== ЛОГИКА ЧАТА ====================

void ChatWindow::loadHistory()
{
    if (m_currentContact.isEmpty()) return;

    MessageDAO* msgDAO = Application::instance().messageDAO();
    if (!msgDAO) return;

    qDebug() << "[ChatWindow] Загрузка истории для" << m_currentContact;
    
    // ИСПРАВЛЕНИЕ: используем Message вместо MessageInfo
    QList<Message> history = msgDAO->getChatHistory(m_currentContact, 100);
    
    for (const Message& msg : history) {
        renderMessage(msg, false); // Не показываем заголовок сразу
    }

    // Обновляем группировку (показываем аватарки только у первого сообщения в серии)
    updateMessageGrouping();
    scrollToBottom();
}

void ChatWindow::renderMessage(const Message& message, bool showHeader)
{
    // Создаем MessageBubble вместо простого QLabel
    MessageBubble* bubble = new MessageBubble(message, showHeader, m_messageContainer);

    // Сохраняем в карту для быстрого поиска
    m_messageBubbles[message.messageId()] = bubble;

    // Подключаем сигналы пузырька
    connect(bubble, &MessageBubble::contextMenuRequested,
            this, &ChatWindow::onBubbleContextMenuRequested);
    connect(bubble, &MessageBubble::messageInfoRequested,
            this, &ChatWindow::onBubbleMessageInfoRequested);

    // Вставляем перед stretch
    int insertIndex = m_messagesLayout->count() - 1;
    m_messagesLayout->insertWidget(insertIndex, bubble);
}

void ChatWindow::sendCurrentMessage()
{
    if (m_currentContact.isEmpty()) {
        QMessageBox::warning(this, tr("Error"), tr("Select a contact to send a message"));
        return;
    }

    QString text = m_messageInput->toPlainText().trimmed();
    if (text.isEmpty()) return;

    qDebug() << "[ChatWindow] Отправка сообщения для" << m_currentContact;

    // Создаем локальное сообщение (пока без шифрования для простоты)
    Message msg;
    msg.setSender(Application::instance().currentNickname());
    msg.setRecipient(m_currentContact);
    msg.setContent(text);
    msg.setTimestamp(QDateTime::currentDateTimeUtc());
    msg.setIsOutgoing(true);
    msg.setIsRead(false);
    msg.setIsEncrypted(true);
    msg.setDeliveryStatusEnum(Message::StatusSent);

    // Сохраняем в БД
    MessageDAO* msgDAO = Application::instance().messageDAO();
    if (msgDAO) {
        // ИСПРАВЛЕНИЕ: передаем Message напрямую
        msgDAO->saveMessage(msg);
    }

    // Отрисовываем (временно без группировки, обновим после)
    renderMessage(msg, false);
    updateMessageGrouping();
    scrollToBottom();

    // Очищаем поле ввода
    m_messageInput->clear();

    // TODO: Здесь должна быть реальная отправка через сеть с шифрованием
    // NetworkManager* net = Application::instance().network();
    // EncryptionManager* enc = Application::instance().encryption();
    // SessionDAO* sessionDAO = Application::instance().sessionDAO();
    // ... шифрование и отправка ...

    emit messageSentSuccessfully(msg.messageId());
}

void ChatWindow::scrollToBottom()
{
    QScrollBar* scrollBar = m_messageScrollArea->verticalScrollBar();
    scrollBar->setValue(scrollBar->maximum());
}

void ChatWindow::updateMessageGrouping()
{
    // Проходим по всем сообщениям в layout
    QList<bool> outgoingFlags;
    
    // Собираем флаги исходящих сообщений
    for (int i = 0; i < m_messagesLayout->count() - 1; ++i) {
        QLayoutItem* item = m_messagesLayout->itemAt(i);
        if (item->widget()) {
            MessageBubble* bubble = qobject_cast<MessageBubble*>(item->widget());
            if (bubble) {
                outgoingFlags.append(bubble->isOutgoing());
            }
        }
    }

    // Определяем, какие сообщения должны показывать заголовок
    bool firstInSeries = true;
    bool prevOutgoing = false;

    for (int i = 0; i < m_messagesLayout->count() - 1; ++i) {
        QLayoutItem* item = m_messagesLayout->itemAt(i);
        if (item->widget()) {
            MessageBubble* bubble = qobject_cast<MessageBubble*>(item->widget());
            if (bubble) {
                bool currentOutgoing = outgoingFlags.value(i, false);
                
                // Показываем заголовок, если это первое сообщение или изменилось направление
                bool showHeader = firstInSeries || (currentOutgoing != prevOutgoing);
                bubble->setShowHeader(showHeader);
                
                prevOutgoing = currentOutgoing;
                firstInSeries = false;
            }
        }
    }
}

MessageBubble* ChatWindow::findBubbleByMessageId(const QString& messageId) const
{
    auto it = m_messageBubbles.find(messageId);
    if (it != m_messageBubbles.end()) {
        return it.value();
    }
    return nullptr;
}

void ChatWindow::removeBubble(const QString& messageId)
{
    MessageBubble* bubble = findBubbleByMessageId(messageId);
    if (bubble) {
        m_messagesLayout->removeWidget(bubble);
        bubble->deleteLater();
        m_messageBubbles.remove(messageId);
        
        // Обновляем группировку после удаления
        updateMessageGrouping();
    }
}

// ==================== ОБРАБОТКА UI СОБЫТИЙ ====================

void ChatWindow::onSendClicked()
{
    sendCurrentMessage();
}

void ChatWindow::onContactInfoClicked()
{
    if (m_currentContact.isEmpty()) return;
    emit contactInfoRequested(m_currentContact);
}

// ==================== ОБРАБОТКА СИГНАЛОВ ЯДРА ====================

void ChatWindow::onNewMessageReceived(const Message& message)
{
    // Если чат открыт и сообщение от текущего контакта
    if (m_isChatOpen && (message.sender() == m_currentContact || message.recipient() == m_currentContact)) {
        qDebug() << "[ChatWindow] Получено новое сообщение в активном чате";
        
        // TODO: Расшифровать сообщение, если оно зашифровано
        // SessionDAO* sessionDAO = Application::instance().sessionDAO();
        // EncryptionManager* enc = Application::instance().encryption();
        // ... дешифрование ...

        // Отрисовываем новое сообщение
        renderMessage(message, false);
        updateMessageGrouping();
        scrollToBottom();

        // Помечаем как прочитанное
        MessageDAO* msgDAO = Application::instance().messageDAO();
        if (msgDAO) {
            msgDAO->markMessageRead(message.messageId());
        }
    }
}

void ChatWindow::onMessageReadStatusChanged(const QString& messageId, bool isRead)
{
    // Находим пузырек по ID и обновляем только статус
    MessageBubble* bubble = findBubbleByMessageId(messageId);
    if (bubble) {
        int newStatus = isRead ? Message::StatusRead : Message::StatusDelivered;
        bubble->updateDeliveryStatus(newStatus);
        qDebug() << "[ChatWindow] Статус прочтения обновлен для" << messageId;
    }
}

// ==================== ОБРАБОТКА СИГНАЛОВ MESSAGEBUBBLE ====================

void ChatWindow::onBubbleContextMenuRequested(const QPoint& pos)
{
    // Контекстное меню уже обрабатывается внутри MessageBubble
    // Здесь можно добавить дополнительную логику, если нужно
    qDebug() << "[ChatWindow] Контекстное меню запрошено в позиции" << pos;
}

void ChatWindow::onBubbleMessageInfoRequested()
{
    // Определяем, какой пузырек запросил информацию
    MessageBubble* bubble = qobject_cast<MessageBubble*>(sender());
    if (bubble) {
        // Находим ID сообщения по пузырьку
        QString messageId;
        for (auto it = m_messageBubbles.begin(); it != m_messageBubbles.end(); ++it) {
            if (it.value() == bubble) {
                messageId = it.key();
                break;
            }
        }
        
        if (!messageId.isEmpty()) {
            emit messageInfoRequested(messageId);
        }
    }
}

// ==================== EVENT FILTER ====================

bool ChatWindow::eventFilter(QObject* obj, QEvent* event)
{
    if (obj == m_messageInput && event->type() == QEvent::KeyPress) {
        QKeyEvent* keyEvent = static_cast<QKeyEvent*>(event);
        
        // Enter без Shift - отправка
        if (keyEvent->key() == Qt::Key_Return || keyEvent->key() == Qt::Key_Enter) {
            if (!(keyEvent->modifiers() & Qt::ShiftModifier)) {
                sendCurrentMessage();
                return true;
            }
        }
    }
    
    return QWidget::eventFilter(obj, event);
}