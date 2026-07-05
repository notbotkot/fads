#include "ContactsList.h"
#include "core/Application.h"
#include "models/Contact.h"
#include "database/ContactDAO.h"
#include "database/MessageDAO.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QDebug>
#include <QSize>

ContactsList::ContactsList(QWidget *parent)
    : QWidget(parent), m_contactDAO(nullptr), m_messageDAO(nullptr)
{
    m_contactDAO = Application::instance().contactDAO();
    m_messageDAO = Application::instance().messageDAO();
    setupUI();
    connectSignals();
    loadContacts();
}

ContactsList::~ContactsList() {}

void ContactsList::setupUI()
{
    setStyleSheet("background-color: #252525;");
    QVBoxLayout* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);

    m_titleLabel = new QLabel(tr("Contacts"), this);
    m_titleLabel->setFixedHeight(50);
    m_titleLabel->setStyleSheet("font-size: 18px; font-weight: bold; color: #ffffff; padding-left: 15px; background-color: #1e1e1e;");
    mainLayout->addWidget(m_titleLabel);

    m_searchEdit = new QLineEdit(this);
    m_searchEdit->setPlaceholderText(tr("🔍 Search..."));
    m_searchEdit->setFixedHeight(40);
    m_searchEdit->setStyleSheet("QLineEdit { background-color: #2d2d2d; border: none; border-bottom: 1px solid #3d3d3d; padding: 0 15px; color: #ffffff; }");
    mainLayout->addWidget(m_searchEdit);

    m_listWidget = new QListWidget(this);
    m_listWidget->setStyleSheet("QListWidget { background-color: #252525; border: none; outline: none; } QListWidget::item { background-color: #252525; border-bottom: 1px solid #2d2d2d; padding: 10px; } QListWidget::item:selected { background-color: #2a82da; }");
    m_listWidget->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    mainLayout->addWidget(m_listWidget, 1);

    m_addContactBtn = new QPushButton(tr("+ Add Contact"), this);
    m_addContactBtn->setFixedHeight(50);
    m_addContactBtn->setStyleSheet("QPushButton { background-color: #2a82da; border: none; color: #ffffff; font-weight: bold; } QPushButton:hover { background-color: #3a92ea; }");
    mainLayout->addWidget(m_addContactBtn);
}

void ContactsList::connectSignals()
{
    connect(m_searchEdit, &QLineEdit::textChanged, this, &ContactsList::onSearchTextChanged);
    connect(m_listWidget, &QListWidget::itemClicked, this, &ContactsList::onContactClicked);
    connect(m_addContactBtn, &QPushButton::clicked, this, &ContactsList::onAddContactClicked);

    if (m_contactDAO) {
        connect(m_contactDAO, &ContactDAO::contactAdded, this, &ContactsList::onContactAdded);
        connect(m_contactDAO, &ContactDAO::contactUpdated, this, &ContactsList::onContactUpdated);
        connect(m_contactDAO, &ContactDAO::contactRemoved, this, &ContactsList::onContactRemoved);
        connect(m_contactDAO, &ContactDAO::contactsReset, this, &ContactsList::onContactsReset);
    }
    if (m_messageDAO) {
        connect(m_messageDAO, &MessageDAO::unreadCountChanged, this, &ContactsList::onUnreadCountChanged);
    }
}

void ContactsList::loadContacts()
{
    if (!m_contactDAO) return;
    m_listWidget->clear();
    QList<Contact> contacts = m_contactDAO->getAllContacts();
    for (const Contact& contact : contacts) {
        if (matchesSearchFilter(contact)) updateContactItem(contact);
    }
}

void ContactsList::clearList() { m_listWidget->clear(); }

void ContactsList::filterContacts(const QString& searchText)
{
    m_searchText = searchText.trimmed().toLower();
    loadContacts();
}

void ContactsList::selectContact(const QString& username)
{
    for (int i = 0; i < m_listWidget->count(); ++i) {
        QListWidgetItem* item = m_listWidget->item(i);
        if (item && item->data(Qt::UserRole).toString() == username) {
            m_listWidget->setCurrentItem(item);
            break;
        }
    }
}

// ==================== ОБРАБОТКА СИГНАЛОВ DAO ====================

void ContactsList::onContactAdded(const Contact& contact) {
    if (matchesSearchFilter(contact)) updateContactItem(contact);
}

void ContactsList::onContactUpdated(const Contact& contact) {
    if (matchesSearchFilter(contact)) {
        updateContactItem(contact);
    } else {
        // Удаляем, если не подходит под фильтр
        for (int i = 0; i < m_listWidget->count(); ++i) {
            QListWidgetItem* item = m_listWidget->item(i);
            if (item && item->data(Qt::UserRole).toString() == contact.username()) {
                QWidget* w = m_listWidget->itemWidget(item);
                if (w) w->deleteLater();
                delete m_listWidget->takeItem(i);
                break;
            }
        }
    }
}

void ContactsList::onContactRemoved(const QString& username) {
    for (int i = 0; i < m_listWidget->count(); ++i) {
        QListWidgetItem* item = m_listWidget->item(i);
        if (item && item->data(Qt::UserRole).toString() == username) {
            QWidget* w = m_listWidget->itemWidget(item);
            if (w) w->deleteLater();
            delete m_listWidget->takeItem(i);
            break;
        }
    }
}

void ContactsList::onContactsReset() { loadContacts(); }

void ContactsList::onUnreadCountChanged(const QString& chatWith, int newCount) {
    for (int i = 0; i < m_listWidget->count(); ++i) {
        QListWidgetItem* item = m_listWidget->item(i);
        if (item && item->data(Qt::UserRole).toString() == chatWith) {
            Contact contact;
            if (getContactByUsername(chatWith, contact)) {
                contact.setUnreadCount(newCount);
                updateContactItem(contact);
            }
            break;
        }
    }
}

// ==================== UI СОБЫТИЯ ====================

void ContactsList::onContactClicked(QListWidgetItem* item) {
    if (!item) return;
    QString username = item->data(Qt::UserRole).toString();
    selectContact(username);
    emit contactSelected(username);
}

void ContactsList::onSearchTextChanged(const QString& text) { filterContacts(text); }
void ContactsList::onAddContactClicked() { emit addContactRequested(); }

// ==================== ЛОГИКА ОТРИСОВКИ ====================

void ContactsList::updateContactItem(const Contact& contact)
{
    const QString username = contact.username();
    QListWidgetItem* existingItem = nullptr;

    // Ищем существующий
    for (int i = 0; i < m_listWidget->count(); ++i) {
        QListWidgetItem* item = m_listWidget->item(i);
        if (item && item->data(Qt::UserRole).toString() == username) {
            existingItem = item;
            break;
        }
    }

    if (!existingItem) {
        existingItem = new QListWidgetItem(m_listWidget);
        existingItem->setData(Qt::UserRole, username);
        existingItem->setSizeHint(QSize(0, 70));
        m_listWidget->addItem(existingItem);
    } else {
        // Удаляем старый виджет, чтобы заменить на новый
        QWidget* oldWidget = m_listWidget->itemWidget(existingItem);
        if (oldWidget) {
            oldWidget->deleteLater();
        }
    }

    // --- СОЗДАЕМ НОВЫЙ ВИДЖЕТ (INLINE) ---
    QWidget* contactWidget = new QWidget();
    contactWidget->setStyleSheet("background-color: transparent;");
    QHBoxLayout* layout = new QHBoxLayout(contactWidget);
    layout->setContentsMargins(10, 5, 10, 5);
    layout->setSpacing(10);

    QLabel* avatarLabel = new QLabel("👤");
    avatarLabel->setFixedSize(50, 50);
    avatarLabel->setStyleSheet("background-color: #2a82da; border-radius: 25px; font-size: 24px; qproperty-alignment: AlignCenter; color: white;");
    layout->addWidget(avatarLabel);

    QVBoxLayout* textLayout = new QVBoxLayout();
    textLayout->setSpacing(2);

    QHBoxLayout* topRow = new QHBoxLayout();
    QLabel* nameLabel = new QLabel(contact.displayableName());
    nameLabel->setStyleSheet("font-size: 15px; font-weight: bold; color: #ffffff;");
    topRow->addWidget(nameLabel);
    topRow->addStretch();
    QLabel* timeLabel = new QLabel(contact.formattedLastMessageTime());
    timeLabel->setStyleSheet("font-size: 11px; color: #888888;");
    topRow->addWidget(timeLabel);
    textLayout->addLayout(topRow);

    QHBoxLayout* bottomRow = new QHBoxLayout();
    QLabel* previewLabel = new QLabel(contact.lastMessagePreview());
    previewLabel->setStyleSheet("font-size: 13px; color: #aaaaaa;");
    previewLabel->setMaximumWidth(200);
    bottomRow->addWidget(previewLabel);
    bottomRow->addStretch();

    if (contact.unreadCount() > 0) {
        QLabel* unreadLabel = new QLabel(contact.formattedUnreadCount());
        unreadLabel->setFixedSize(24, 24);
        unreadLabel->setStyleSheet("background-color: #f44336; border-radius: 12px; color: #ffffff; font-size: 11px; font-weight: bold; qproperty-alignment: AlignCenter;");
        bottomRow->addWidget(unreadLabel);
    }
    textLayout->addLayout(bottomRow);
    layout->addLayout(textLayout, 1);

    if (contact.isOnline()) {
        QLabel* onlineIndicator = new QLabel("●");
        onlineIndicator->setStyleSheet("color: #4caf50; font-size: 16px;");
        layout->addWidget(onlineIndicator);
    }

    m_listWidget->setItemWidget(existingItem, contactWidget);
}

bool ContactsList::matchesSearchFilter(const Contact& contact) const
{
    if (m_searchText.isEmpty()) return true;
    return contact.username().toLower().contains(m_searchText) ||
           contact.displayName().toLower().contains(m_searchText);
}

bool ContactsList::getContactByUsername(const QString& username, Contact& outContact) const
{
    if (!m_contactDAO) return false;
    return m_contactDAO->getContact(username, outContact);
}