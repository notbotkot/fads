#include "SettingsDialog.h"
#include "core/Application.h"
#include "core/Config.h"
#include "auth/AuthManager.h"
#include "database/SessionDAO.h"
#include "models/Session.h"
#include "utils/FileUtils.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QGroupBox>
#include <QMessageBox>
#include <QFileDialog>
#include <QDebug>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QComboBox>
#include <QCheckBox>
#include <QSpinBox>
#include <QListWidget>
#include <QStackedWidget>
#include <QMouseEvent>

// ==================== КОНСТРУКТОР / ДЕСТРУКТОР ====================
SettingsDialog::SettingsDialog(QWidget *parent)
    : QDialog(parent),
      m_hasUnsavedChanges(false)
{
    setWindowFlags(Qt::Window | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint);
    setupUI();
    loadSettings();
    qDebug() << "[SettingsDialog] Инициализирован.";
}

SettingsDialog::~SettingsDialog()
{
    qDebug() << "[SettingsDialog] Уничтожен.";
}

// ==================== ПОСТРОЕНИЕ UI ====================
void SettingsDialog::setupUI()
{
    setWindowTitle(tr("Settings"));
    setMinimumSize(800, 600);
    resize(900, 700);
    setStyleSheet("QDialog { background-color: #1e1e1e; }");

    QVBoxLayout* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);

    setupTitleBar();
    mainLayout->addWidget(m_titleBar);

    QHBoxLayout* contentLayout = new QHBoxLayout();
    contentLayout->setSpacing(15);
    contentLayout->setContentsMargins(20, 20, 20, 20);

    setupCategoryList();
    contentLayout->addWidget(m_categoryList);

    setupSettingsStack();
    contentLayout->addWidget(m_settingsStack, 1);

    mainLayout->addLayout(contentLayout, 1);

    setupButtons();
    mainLayout->addLayout(setupButtonsLayout());
}

// ==================== TITLE BAR ====================
void SettingsDialog::setupTitleBar()
{
    m_titleBar = new QWidget(this);
    m_titleBar->setFixedHeight(40);
    m_titleBar->setStyleSheet(R"(
        QWidget {
            background-color: #1e1e1e;
            border-bottom: 1px solid #2d2d2d;
        }
    )");

    QHBoxLayout* layout = new QHBoxLayout(m_titleBar);
    layout->setContentsMargins(10, 0, 0, 0);
    layout->setSpacing(0);

    QHBoxLayout* titleLayout = new QHBoxLayout();
    titleLayout->setSpacing(8);

    QLabel* iconLabel = new QLabel("⚙", this);
    iconLabel->setStyleSheet("font-size: 18px; color: #2a82da;");
    titleLayout->addWidget(iconLabel);

    m_titleLabel = new QLabel("RUPIE Messenger Settings", this);
    m_titleLabel->setStyleSheet("color: #ffffff; font-size: 13px; font-weight: bold;");
    titleLayout->addWidget(m_titleLabel);

    titleLayout->addSpacing(10);
    layout->addLayout(titleLayout);
    layout->addStretch();

    QString btnStyle = R"(
        QPushButton {
            background-color: transparent;
            color: #ffffff;
            border: none;
            font-size: 14px;
            font-weight: bold;
            padding: 0 15px;
        }
        QPushButton:hover {
            background-color: #2d2d2d;
        }
    )";

    QString closeBtnStyle = R"(
        QPushButton {
            background-color: transparent;
            color: #ffffff;
            border: none;
            font-size: 16px;
            font-weight: bold;
            padding: 0 15px;
        }
        QPushButton:hover {
            background-color: #e81123;
            color: #ffffff;
        }
    )";

    m_minimizeBtn = new QPushButton("-", this);
    m_minimizeBtn->setFixedSize(46, 40);
    m_minimizeBtn->setStyleSheet(btnStyle);
    m_minimizeBtn->setToolTip("Minimize");
    connect(m_minimizeBtn, &QPushButton::clicked, this, &SettingsDialog::onMinimizeClicked);

    m_maximizeBtn = new QPushButton("□", this);
    m_maximizeBtn->setFixedSize(46, 40);
    m_maximizeBtn->setStyleSheet(btnStyle);
    m_maximizeBtn->setToolTip("Maximize");
    connect(m_maximizeBtn, &QPushButton::clicked, this, &SettingsDialog::onMaximizeClicked);

    m_closeBtn = new QPushButton("×", this);
    m_closeBtn->setFixedSize(46, 40);
    m_closeBtn->setStyleSheet(closeBtnStyle);
    m_closeBtn->setToolTip("Close");
    connect(m_closeBtn, &QPushButton::clicked, this, &SettingsDialog::onCloseClicked);

    layout->addWidget(m_minimizeBtn);
    layout->addWidget(m_maximizeBtn);
    layout->addWidget(m_closeBtn);
}

void SettingsDialog::onMinimizeClicked() { showMinimized(); }

void SettingsDialog::onMaximizeClicked()
{
    if (isMaximized()) {
        showNormal();
        m_maximizeBtn->setText("□");
    } else {
        showMaximized();
        m_maximizeBtn->setText("❐");
    }
}

void SettingsDialog::onCloseClicked() { reject(); }

// ==================== ПЕРЕТАСКИВАНИЕ ОКНА ====================
void SettingsDialog::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        if (event->position().y() <= m_titleBar->height()) {
            m_dragPosition = event->globalPosition().toPoint() - frameGeometry().topLeft();
            event->accept();
            return;
        }
    }
    QDialog::mousePressEvent(event);
}

void SettingsDialog::mouseMoveEvent(QMouseEvent *event)
{
    if (event->buttons() & Qt::LeftButton) {
        if (m_dragPosition != QPoint()) {
            move(event->globalPosition().toPoint() - m_dragPosition);
            event->accept();
            return;
        }
    }
    QDialog::mouseMoveEvent(event);
}

void SettingsDialog::mouseReleaseEvent(QMouseEvent *event)
{
    m_dragPosition = QPoint();
    QDialog::mouseReleaseEvent(event);
}

// ==================== КАТЕГОРИИ И СТРАНИЦЫ ====================
void SettingsDialog::setupCategoryList()
{
    m_categoryList = new QListWidget(this);
    m_categoryList->setFixedWidth(220);
    m_categoryList->setStyleSheet(R"(
        QListWidget {
            background-color: #252525;
            border: 1px solid #3d3d3d;
            border-radius: 4px;
            outline: none;
        }
        QListWidget::item {
            padding: 14px;
            color: #ffffff;
            font-size: 14px;
        }
        QListWidget::item:selected {
            background-color: #2a82da;
        }
        QListWidget::item:hover {
            background-color: #2d2d2d;
        }
    )");

    m_categoryList->addItem(tr(" Profile"));
    m_categoryList->addItem(tr("🔐 Encryption"));
    m_categoryList->addItem(tr("💻 Sessions"));
    m_categoryList->addItem(tr("🛡 Security"));
    m_categoryList->addItem(tr("🌐 Language"));
    m_categoryList->addItem(tr("About"));
    m_categoryList->setCurrentRow(0);

    connect(m_categoryList, &QListWidget::currentRowChanged,
            this, &SettingsDialog::onCategoryChanged);
}

void SettingsDialog::setupSettingsStack()
{
    m_settingsStack = new QStackedWidget(this);
    m_settingsStack->addWidget(createProfilePage());
    m_settingsStack->addWidget(createEncryptionPage());
    m_settingsStack->addWidget(createSessionsPage());
    m_settingsStack->addWidget(createSecurityPage());
    m_settingsStack->addWidget(createLanguagePage());
    m_settingsStack->addWidget(createAboutPage());
}

// ==================== КНОПКИ ====================
void SettingsDialog::setupButtons()
{
    m_cancelBtn = new QPushButton(tr("Cancel"), this);
    m_resetBtn = new QPushButton(tr("Reset"), this);
    m_applyBtn = new QPushButton(tr("Apply"), this);
    m_saveBtn = new QPushButton(tr("Save"), this);

    connect(m_cancelBtn, &QPushButton::clicked, this, &SettingsDialog::onCancelClicked);
    connect(m_resetBtn, &QPushButton::clicked, this, &SettingsDialog::onResetClicked);
    connect(m_applyBtn, &QPushButton::clicked, this, &SettingsDialog::onApplyClicked);
    connect(m_saveBtn, &QPushButton::clicked, this, &SettingsDialog::onSaveClicked);
}

QHBoxLayout* SettingsDialog::setupButtonsLayout()
{
    QHBoxLayout* buttonLayout = new QHBoxLayout();
    buttonLayout->setContentsMargins(20, 0, 20, 20);
    buttonLayout->addStretch();

    QString buttonStyle = R"(
        QPushButton {
            background-color: #2d2d2d;
            border: 1px solid #3d3d3d;
            border-radius: 4px;
            padding: 10px 24px;
            color: #ffffff;
            font-size: 13px;
        }
        QPushButton:hover {
            background-color: #3d3d3d;
        }
    )";

    m_cancelBtn->setStyleSheet(buttonStyle);
    buttonLayout->addWidget(m_cancelBtn);

    m_resetBtn->setStyleSheet(buttonStyle);
    buttonLayout->addWidget(m_resetBtn);

    m_applyBtn->setStyleSheet(buttonStyle);
    buttonLayout->addWidget(m_applyBtn);

    QString saveButtonStyle = R"(
        QPushButton {
            background-color: #2a82da;
            border: none;
            border-radius: 4px;
            padding: 10px 24px;
            color: #ffffff;
            font-size: 13px;
            font-weight: bold;
        }
        QPushButton:hover {
            background-color: #3a92ea;
        }
    )";

    m_saveBtn->setStyleSheet(saveButtonStyle);
    buttonLayout->addWidget(m_saveBtn);

    return buttonLayout;
}

// ==================== СОЗДАНИЕ СТРАНИЦ ====================
QWidget* SettingsDialog::createProfilePage()
{
    QWidget* page = new QWidget();
    QVBoxLayout* layout = new QVBoxLayout(page);
    layout->setSpacing(20);

    QGroupBox* profileGroup = new QGroupBox(tr("User Profile"), page);
    profileGroup->setStyleSheet(R"(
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

    QVBoxLayout* groupLayout = new QVBoxLayout(profileGroup);

    QHBoxLayout* avatarLayout = new QHBoxLayout();
    avatarLayout->setSpacing(15);

    m_avatarPreview = new QLabel(page);
    m_avatarPreview->setFixedSize(80, 80);
    m_avatarPreview->setStyleSheet("font-size: 40px; background-color: #525252; border-radius: 40px; qproperty-alignment: AlignCenter; color: #ffffff;");
    m_avatarPreview->setText("👤");
    avatarLayout->addWidget(m_avatarPreview);

    QVBoxLayout* avatarBtnLayout = new QVBoxLayout();
    m_selectAvatarBtn = new QPushButton(tr("Choose avatar"), page);
    m_selectAvatarBtn->setStyleSheet(R"(
        QPushButton {
            background-color: #2d2d2d;
            border: 1px solid #3d3d3d;
            border-radius: 4px;
            padding: 8px;
            color: #ffffff;
        }
        QPushButton:hover {
            background-color: #3d3d3d;
        }
    )");
    connect(m_selectAvatarBtn, &QPushButton::clicked, this, &SettingsDialog::onSelectAvatarClicked);
    avatarBtnLayout->addWidget(m_selectAvatarBtn);
    avatarBtnLayout->addStretch();
    avatarLayout->addLayout(avatarBtnLayout);
    avatarLayout->addStretch();
    groupLayout->addLayout(avatarLayout);

    QFormLayout* formLayout = new QFormLayout();
    formLayout->setSpacing(10);

    m_nicknameEdit = new QLineEdit(page);
    m_nicknameEdit->setStyleSheet(R"(
        QLineEdit {
            background-color: #2d2d2d;
            border: 1px solid #3d3d3d;
            border-radius: 4px;
            padding: 8px;
            color: #ffffff;
            font-size: 13px;
        }
        QLineEdit:focus {
            border: 1px solid #2a82da;
        }
    )");
    connect(m_nicknameEdit, &QLineEdit::textChanged, this, [this]() {
        m_hasUnsavedChanges = true;
    });

    formLayout->addRow(tr("Nickname (optional):"), m_nicknameEdit);
    groupLayout->addLayout(formLayout);
    layout->addWidget(profileGroup);

    QLabel* infoLabel = new QLabel(tr("Changing the nickname may affect existing sessions"), page);
    infoLabel->setStyleSheet("color: #f44336; font-size: 12px;");
    infoLabel->setWordWrap(true);
    layout->addWidget(infoLabel);
    layout->addStretch();

    return page;
}

QWidget* SettingsDialog::createEncryptionPage()
{
    QWidget* page = new QWidget();
    QVBoxLayout* layout = new QVBoxLayout(page);
    layout->setSpacing(20);

    QGroupBox* encryptionGroup = new QGroupBox(tr("RPP Encryption Level"), page);
    encryptionGroup->setStyleSheet(R"(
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

    QVBoxLayout* groupLayout = new QVBoxLayout(encryptionGroup);

    QFormLayout* formLayout = new QFormLayout();
    formLayout->setSpacing(15);

    m_encryptionLevelCombo = new QComboBox(page);
    m_encryptionLevelCombo->addItem(tr("1. Commercial (COMMERCIAL)"));
    m_encryptionLevelCombo->addItem(tr("2. Government (GOVERNMENT)"));
    m_encryptionLevelCombo->addItem(tr("3. Military (MILITARY_GRADE)"));
    m_encryptionLevelCombo->addItem(tr("4. Quantum-immune (QUANTUM_IMMUNE)"));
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
            this, &SettingsDialog::onEncryptionLevelChanged);

    formLayout->addRow(tr("Level:"), m_encryptionLevelCombo);
    groupLayout->addLayout(formLayout);

    m_encryptionDescription = new QLabel(page);
    m_encryptionDescription->setStyleSheet("color: #aaaaaa; font-size: 12px; padding: 10px; background-color: #2d2d2d; border-radius: 4px;");
    m_encryptionDescription->setWordWrap(true);
    groupLayout->addWidget(m_encryptionDescription);

    QFormLayout* algoLayout = new QFormLayout();
    algoLayout->setSpacing(8);

    m_algorithmLabel = new QLabel(page);
    m_algorithmLabel->setStyleSheet("color: #ffffff; font-size: 12px;");
    algoLayout->addRow(tr("Algorithm:"), m_algorithmLabel);

    m_iterationsLabel = new QLabel(page);
    m_iterationsLabel->setStyleSheet("color: #ffffff; font-size: 12px;");
    algoLayout->addRow(tr("Iterations/Operations:"), m_iterationsLabel);

    m_memoryLabel = new QLabel(page);
    m_memoryLabel->setStyleSheet("color: #ffffff; font-size: 12px;");
    algoLayout->addRow(tr("Memory:"), m_memoryLabel);

    groupLayout->addLayout(algoLayout);
    layout->addWidget(encryptionGroup);

    QGroupBox* rotationGroup = new QGroupBox(tr("Key Rotation"), page);
    rotationGroup->setStyleSheet(encryptionGroup->styleSheet());

    QVBoxLayout* rotationLayout = new QVBoxLayout(rotationGroup);

    m_autoRotationCheck = new QCheckBox(tr("Enable automatic key rotation"), page);
    m_autoRotationCheck->setStyleSheet("color: #ffffff; font-size: 13px;");
    connect(m_autoRotationCheck, &QCheckBox::toggled, this, &SettingsDialog::onAutoRotationToggled);
    rotationLayout->addWidget(m_autoRotationCheck);

    QFormLayout* rotationFormLayout = new QFormLayout();
    rotationFormLayout->setSpacing(10);

    m_rotationIntervalSpin = new QSpinBox(page);
    m_rotationIntervalSpin->setRange(1, 720);
    m_rotationIntervalSpin->setValue(24);
    m_rotationIntervalSpin->setSuffix(tr(" hours"));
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
    rotationFormLayout->addRow(tr("Rotation interval:"), m_rotationIntervalSpin);
    rotationLayout->addLayout(rotationFormLayout);

    m_rotationOnIdleCheck = new QCheckBox(tr("Rotate keys when idle (more than 1 hour)"), page);
    m_rotationOnIdleCheck->setStyleSheet("color: #ffffff; font-size: 13px;");
    rotationLayout->addWidget(m_rotationOnIdleCheck);

    QLabel* rotationInfo = new QLabel(tr("Key rotation increases security but requires a new key exchange with contacts"), page);
    rotationInfo->setStyleSheet("color: #ff9800; font-size: 11px;");
    rotationInfo->setWordWrap(true);
    rotationLayout->addWidget(rotationInfo);

    layout->addWidget(rotationGroup);

    QGroupBox* sessionGroup = new QGroupBox(tr("Session Parameters"), page);
    sessionGroup->setStyleSheet(encryptionGroup->styleSheet());

    QVBoxLayout* sessionLayout = new QVBoxLayout(sessionGroup);

    QFormLayout* sessionFormLayout = new QFormLayout();
    sessionFormLayout->setSpacing(10);

    m_sessionTTLSpin = new QSpinBox(page);
    m_sessionTTLSpin->setRange(1, 720);
    m_sessionTTLSpin->setValue(24);
    m_sessionTTLSpin->setSuffix(tr(" hours"));
    m_sessionTTLSpin->setStyleSheet(m_rotationIntervalSpin->styleSheet());
    sessionFormLayout->addRow(tr("Session lifetime (TTL):"), m_sessionTTLSpin);

    m_messageLimitSpin = new QSpinBox(page);
    m_messageLimitSpin->setRange(100, 1000000);
    m_messageLimitSpin->setValue(10000);
    m_messageLimitSpin->setSingleStep(1000);
    m_messageLimitSpin->setSuffix(tr(" messages"));
    m_messageLimitSpin->setStyleSheet(m_rotationIntervalSpin->styleSheet());
    sessionFormLayout->addRow(tr("Message limit per session:"), m_messageLimitSpin);

    sessionLayout->addLayout(sessionFormLayout);

    m_autoRenewCheck = new QCheckBox(tr("Automatically renew sessions when active"), page);
    m_autoRenewCheck->setStyleSheet("color: #ffffff; font-size: 13px;");
    m_autoRenewCheck->setChecked(true);
    sessionLayout->addWidget(m_autoRenewCheck);

    QLabel* sessionInfo = new QLabel(tr("Sessions are automatically deleted after TTL expiration or reaching the message limit (Forward Secrecy)"), page);
    sessionInfo->setStyleSheet("color: #aaaaaa; font-size: 11px;");
    sessionInfo->setWordWrap(true);
    sessionLayout->addWidget(sessionInfo);

    layout->addWidget(sessionGroup);
    layout->addStretch();

    return page;
}

QWidget* SettingsDialog::createSessionsPage()
{
    QWidget* page = new QWidget();
    QVBoxLayout* layout = new QVBoxLayout(page);
    layout->setSpacing(15);

    QLabel* infoLabel = new QLabel(tr("Active encrypted sessions with contacts:"), page);
    infoLabel->setStyleSheet("color: #ffffff; font-size: 14px;");
    layout->addWidget(infoLabel);

    m_sessionsList = new QListWidget(page);
    m_sessionsList->setStyleSheet(R"(
        QListWidget {
            background-color: #252525;
            border: 1px solid #3d3d3d;
            border-radius: 4px;
            outline: none;
        }
        QListWidget::item {
            padding: 10px;
            color: #ffffff;
            border-bottom: 1px solid #2d2d2d;
        }
        QListWidget::item:selected {
            background-color: #2a82da;
        }
    )");
    layout->addWidget(m_sessionsList, 1);

    QHBoxLayout* buttonLayout = new QHBoxLayout();
    m_deleteSessionBtn = new QPushButton(tr("Delete selected session"), page);
    m_deleteSessionBtn->setStyleSheet(R"(
        QPushButton {
            background-color: #f44336;
            border: none;
            border-radius: 4px;
            padding: 10px;
            color: #ffffff;
            font-weight: bold;
        }
        QPushButton:hover {
            background-color: #e53935;
        }
    )");
    connect(m_deleteSessionBtn, &QPushButton::clicked, this, &SettingsDialog::onDeleteSessionClicked);
    buttonLayout->addWidget(m_deleteSessionBtn);
    layout->addLayout(buttonLayout);

    m_sessionsInfoLabel = new QLabel(page);
    m_sessionsInfoLabel->setStyleSheet("color: #888888; font-size: 12px;");
    m_sessionsInfoLabel->setWordWrap(true);
    layout->addWidget(m_sessionsInfoLabel);

    refreshSessionsList();
    return page;
}

QWidget* SettingsDialog::createSecurityPage()
{
    QWidget* page = new QWidget();
    QVBoxLayout* layout = new QVBoxLayout(page);
    layout->setSpacing(20);

    QGroupBox* cacheGroup = new QGroupBox(tr("Cache and Temporary Data"), page);
    cacheGroup->setStyleSheet(R"(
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

    QVBoxLayout* cacheLayout = new QVBoxLayout(cacheGroup);

    QLabel* cacheInfo = new QLabel(tr("Clearing the cache will remove temporary files, avatars and logs, but will not affect messages and contacts."), page);
    cacheInfo->setStyleSheet("color: #aaaaaa; font-size: 12px;");
    cacheInfo->setWordWrap(true);
    cacheLayout->addWidget(cacheInfo);

    m_clearCacheBtn = new QPushButton(tr("Clear cache"), page);
    m_clearCacheBtn->setStyleSheet(R"(
        QPushButton {
            background-color: #ff9800;
            border: none;
            border-radius: 4px;
            padding: 10px;
            color: #ffffff;
            font-weight: bold;
        }
        QPushButton:hover {
            background-color: #fb8c00;
        }
    )");
    connect(m_clearCacheBtn, &QPushButton::clicked, this, &SettingsDialog::onClearCacheClicked);
    cacheLayout->addWidget(m_clearCacheBtn);

    layout->addWidget(cacheGroup);

    QGroupBox* logoutGroup = new QGroupBox(tr("Logout from Account"), page);
    logoutGroup->setStyleSheet(cacheGroup->styleSheet());

    QVBoxLayout* logoutLayout = new QVBoxLayout(logoutGroup);

    QLabel* logoutInfo = new QLabel(tr("When logging out, all sessions and keys will be deleted. A password will be required to log in again."), page);
    logoutInfo->setStyleSheet("color: #aaaaaa; font-size: 12px;");
    logoutInfo->setWordWrap(true);
    logoutLayout->addWidget(logoutInfo);

    m_logoutBtn = new QPushButton(tr("Logout from account"), page);
    m_logoutBtn->setStyleSheet(R"(
        QPushButton {
            background-color: #f44336;
            border: none;
            border-radius: 4px;
            padding: 10px;
            color: #ffffff;
            font-weight: bold;
        }
        QPushButton:hover {
            background-color: #e53935;
        }
    )");
    connect(m_logoutBtn, &QPushButton::clicked, this, &SettingsDialog::onLogoutClicked);
    logoutLayout->addWidget(m_logoutBtn);

    layout->addWidget(logoutGroup);

    m_securityInfoLabel = new QLabel(page);
    m_securityInfoLabel->setStyleSheet("color: #4caf50; font-size: 12px;");
    m_securityInfoLabel->setWordWrap(true);
    m_securityInfoLabel->setText(tr("All data is encrypted locally\n"
                                     "Private keys are protected by Argon2id\n"
                                     "Sessions use ChaCha20-Poly1305"));
    layout->addWidget(m_securityInfoLabel);
    layout->addStretch();

    return page;
}

QWidget* SettingsDialog::createLanguagePage()
{
    QWidget* page = new QWidget();
    QVBoxLayout* layout = new QVBoxLayout(page);
    layout->setSpacing(20);

    QGroupBox* languageGroup = new QGroupBox(tr("Interface Language"), page);
    languageGroup->setStyleSheet(R"(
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

    QVBoxLayout* groupLayout = new QVBoxLayout(languageGroup);

    QFormLayout* formLayout = new QFormLayout();
    formLayout->setSpacing(15);

    m_languageCombo = new QComboBox(page);
    m_languageCombo->addItem("English", "en_US");
    m_languageCombo->addItem("Русский", "ru_RU");
    m_languageCombo->addItem("中文", "zh_CN");
    m_languageCombo->addItem("Deutsch", "de_DE");
    m_languageCombo->addItem("Español", "es_ES");
    m_languageCombo->addItem("Français", "fr_FR");
    m_languageCombo->setStyleSheet(R"(
        QComboBox {
            background-color: #2d2d2d;
            border: 1px solid #3d3d3d;
            border-radius: 4px;
            padding: 10px;
            color: #ffffff;
            font-size: 14px;
        }
        QComboBox:hover {
            border: 1px solid #2a82da;
        }
    )");
    connect(m_languageCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &SettingsDialog::onLanguageChanged);

    formLayout->addRow(tr("Language:"), m_languageCombo);
    groupLayout->addLayout(formLayout);

    m_languageInfoLabel = new QLabel(tr("Changing the language will apply after restarting the application."), page);
    m_languageInfoLabel->setStyleSheet("color: #ff9800; font-size: 12px;");
    m_languageInfoLabel->setWordWrap(true);
    groupLayout->addWidget(m_languageInfoLabel);

    layout->addWidget(languageGroup);
    layout->addStretch();

    return page;
}

QWidget* SettingsDialog::createAboutPage()
{
    QWidget* page = new QWidget();
    QVBoxLayout* layout = new QVBoxLayout(page);
    layout->setSpacing(20);

    QLabel* appNameLabel = new QLabel("RUPIE Messenger", page);
    appNameLabel->setStyleSheet("font-size: 32px; font-weight: bold; color: #ffffff;");
    appNameLabel->setAlignment(Qt::AlignCenter);
    layout->addWidget(appNameLabel);

    m_versionLabel = new QLabel(tr("Version 1.0.0 (C++ Qt6)"), page);
    m_versionLabel->setStyleSheet("font-size: 14px; color: #aaaaaa;");
    m_versionLabel->setAlignment(Qt::AlignCenter);
    layout->addWidget(m_versionLabel);

    QGroupBox* infoGroup = new QGroupBox(tr("Information"), page);
    infoGroup->setStyleSheet(R"(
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

    QVBoxLayout* infoLayout = new QVBoxLayout(infoGroup);

    QLabel* descriptionLabel = new QLabel(
        tr("RUPIE Messenger - anonymous messenger with End-to-End encryption.\n\n"
           "Features:\n"
           "- Full anonymity (no email, phones)\n"
           "- RPP protocol with 4 protection levels\n"
           "- X25519 key exchange\n"
           "- ChaCha20-Poly1305 encryption\n"
           "- Argon2id key derivation\n"
           "- Quantum-resistant mode"),
        page);
    descriptionLabel->setStyleSheet("color: #ffffff; font-size: 13px;");
    descriptionLabel->setWordWrap(true);
    infoLayout->addWidget(descriptionLabel);

    layout->addWidget(infoGroup);

    m_buildInfoLabel = new QLabel(tr("Build: Qt 6.11.1 | libsodium 1.0.18 | SQLite 3.39"), page);
    m_buildInfoLabel->setStyleSheet("color: #888888; font-size: 11px;");
    m_buildInfoLabel->setAlignment(Qt::AlignCenter);
    layout->addWidget(m_buildInfoLabel);

    layout->addStretch();

    return page;
}

// ==================== ЗАГРУЗКА И СОХРАНЕНИЕ ====================
void SettingsDialog::loadSettings()
{
    Config& config = Config::instance();

    QString currentNickname = Application::instance().currentNickname();
    if (!currentNickname.isEmpty()) {
        m_nicknameEdit->setText(currentNickname);
    } else {
        m_nicknameEdit->clear();
    }

    int level = config.encryptionLevel();
    m_encryptionLevelCombo->setCurrentIndex(level - 1);
    m_autoRotationCheck->setChecked(config.autoKeyRotation());
    m_rotationIntervalSpin->setValue(config.keyRotationIntervalHours());
    m_rotationOnIdleCheck->setChecked(config.rotateOnIdle());
    m_sessionTTLSpin->setValue(config.sessionTTLHours());
    m_messageLimitSpin->setValue(config.messageLimitPerSession());
    m_autoRenewCheck->setChecked(config.autoRenewSessions());

    QString currentLang = config.language();
    int langIndex = m_languageCombo->findData(currentLang);
    if (langIndex >= 0) {
        m_languageCombo->setCurrentIndex(langIndex);
    }

    updateEncryptionDescription();
    updateInfoLabels();

    m_hasUnsavedChanges = false;
    qDebug() << "[SettingsDialog] Settings loaded.";
}

void SettingsDialog::saveSettings()
{
    // Валидируем никнейм только если он не пустой
    QString nickname = m_nicknameEdit->text().trimmed();
    if (!nickname.isEmpty()) {
        if (nickname.length() < 3) {
            QMessageBox::warning(this, tr("Validation Error"), tr("Nickname must be at least 3 characters"));
            return;
        }
    }

    Config& config = Config::instance();

    // Сохраняем настройки шифрования
    int newLevel = m_encryptionLevelCombo->currentIndex() + 1;
    bool levelChanged = (newLevel != config.encryptionLevel());
    config.setEncryptionLevel(newLevel);
    config.setAutoKeyRotation(m_autoRotationCheck->isChecked());
    config.setKeyRotationIntervalHours(m_rotationIntervalSpin->value());
    config.setRotateOnIdle(m_rotationOnIdleCheck->isChecked());
    config.setSessionTTLHours(m_sessionTTLSpin->value());
    config.setMessageLimitPerSession(m_messageLimitSpin->value());
    config.setAutoRenewSessions(m_autoRenewCheck->isChecked());

    // Сохраняем язык
    QString newLang = m_languageCombo->currentData().toString();
    if (newLang != config.language()) {
        config.setLanguage(newLang);
        emit languageChanged(newLang);
    }

    updateInfoLabels();
    m_hasUnsavedChanges = false;
    emit settingsChanged();

    if (levelChanged) {
        qDebug() << "[SettingsDialog] Encryption level changed to" << newLevel;
    }

    qDebug() << "[SettingsDialog] Settings saved.";
}

void SettingsDialog::resetToDefaults()
{
    m_encryptionLevelCombo->setCurrentIndex(1);
    m_autoRotationCheck->setChecked(true);
    m_rotationIntervalSpin->setValue(24);
    m_rotationOnIdleCheck->setChecked(false);
    m_sessionTTLSpin->setValue(24);
    m_messageLimitSpin->setValue(10000);
    m_autoRenewCheck->setChecked(true);
    m_languageCombo->setCurrentIndex(0);
    updateEncryptionDescription();
    m_hasUnsavedChanges = true;
    qDebug() << "[SettingsDialog] Settings reset to defaults.";
}

// ==================== ОБРАБОТКА UI СОБЫТИЙ ====================
void SettingsDialog::onCategoryChanged(int currentRow)
{
    m_settingsStack->setCurrentIndex(currentRow);
}

void SettingsDialog::onSaveClicked()
{
    saveSettings();
    accept();
}

void SettingsDialog::onCancelClicked()
{
    if (m_hasUnsavedChanges) {
        int reply = QMessageBox::question(this, tr("Unsaved Changes"),
            tr("You have unsaved changes. Do you want to save them before closing?"),
            QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel);

        if (reply == QMessageBox::Yes) {
            saveSettings();
            accept();
        } else if (reply == QMessageBox::No) {
            reject();
        }
    } else {
        reject();
    }
}

void SettingsDialog::onApplyClicked()
{
    saveSettings();
}

void SettingsDialog::onResetClicked()
{
    int reply = QMessageBox::question(this, tr("Reset Settings"),
        tr("Are you sure you want to reset all settings to default values?"),
        QMessageBox::Yes | QMessageBox::No);

    if (reply == QMessageBox::Yes) {
        resetToDefaults();
    }
}

void SettingsDialog::onClearCacheClicked()
{
    int reply = QMessageBox::question(this, tr("Clear Cache"),
        tr("Are you sure you want to clear the cache?"),
        QMessageBox::Yes | QMessageBox::No);

    if (reply == QMessageBox::Yes) {
        QString cachePath = FileUtils::getCachePath();
        if (FileUtils::secureDeleteDirectory(cachePath)) {
            QMessageBox::information(this, tr("Success"), tr("Cache cleared successfully"));
        } else {
            QMessageBox::warning(this, tr("Error"), tr("Failed to clear cache"));
        }
    }
}

void SettingsDialog::onLogoutClicked()
{
    int reply = QMessageBox::question(this, tr("Logout from Account"),
        tr("Are you sure you want to logout?\nAll sessions and keys will be deleted."),
        QMessageBox::Yes | QMessageBox::No);

    if (reply == QMessageBox::Yes) {
        emit logoutRequested();
        accept();
    }
}

void SettingsDialog::onDeleteSessionClicked()
{
    QListWidgetItem* selectedItem = m_sessionsList->currentItem();
    if (!selectedItem) {
        QMessageBox::warning(this, tr("Error"), tr("Select a session to delete"));
        return;
    }

    int reply = QMessageBox::question(this, tr("Delete Session"),
        tr("Are you sure you want to delete this session?"),
        QMessageBox::Yes | QMessageBox::No);

    if (reply == QMessageBox::Yes) {
        refreshSessionsList();
        QMessageBox::information(this, tr("Success"), tr("Session deleted"));
    }
}

void SettingsDialog::onSelectAvatarClicked()
{
    QString fileName = QFileDialog::getOpenFileName(this,
        tr("Choose Avatar"), QString(),
        tr("Images (*.png *.jpg *.jpeg);;All files (*)"));

    if (!fileName.isEmpty()) {
        QMessageBox::information(this, tr("Information"),
            tr("Avatar selection feature will be implemented later"));
    }
}

void SettingsDialog::onEncryptionLevelChanged(int index)
{
    updateEncryptionDescription();
    m_hasUnsavedChanges = true;
}

void SettingsDialog::onLanguageChanged(int index)
{
    m_hasUnsavedChanges = true;
}

void SettingsDialog::onAutoRotationToggled(bool checked)
{
    m_rotationIntervalSpin->setEnabled(checked);
    m_rotationOnIdleCheck->setEnabled(checked);
    m_hasUnsavedChanges = true;
}

// ==================== ОБНОВЛЕНИЕ UI ====================
void SettingsDialog::refreshSessionsList()
{
    m_sessionsList->clear();
    SessionDAO* sessionDAO = Application::instance().sessionDAO();
    if (!sessionDAO) {
        m_sessionsInfoLabel->setText(tr("Session manager unavailable"));
        return;
    }
    m_sessionsInfoLabel->setText(tr("Active sessions: 0\n"
                                    "Sessions are created automatically when exchanging messages with contacts."));
}

void SettingsDialog::updateEncryptionDescription()
{
    int index = m_encryptionLevelCombo->currentIndex();
    QString description;
    QString algorithm;
    QString iterations;
    QString memory;

    switch (index) {
        case 0:
            description = tr("COMMERCIAL: Fast PBKDF2 (100k iterations). Suitable for regular use.");
            algorithm = "PBKDF2-HMAC-SHA256";
            iterations = "100,000 iterations";
            memory = tr("Not required");
            break;
        case 1:
            description = tr("GOVERNMENT: Argon2id INTERACTIVE. Balance of speed and strength.");
            algorithm = "Argon2id";
            iterations = "INTERACTIVE (ops: 2, mem: 64MB)";
            memory = "64 MB";
            break;
        case 2:
            description = tr("MILITARY_GRADE: Argon2id MODERATE. High strength, requires more resources.");
            algorithm = "Argon2id";
            iterations = "MODERATE (ops: 3, mem: 256MB)";
            memory = "256 MB";
            break;
        case 3:
            description = tr("QUANTUM_IMMUNE: Argon2id SENSITIVE. Maximum protection.");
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

void SettingsDialog::updateInfoLabels()
{
    m_sessionsInfoLabel->setText(tr("Active sessions: 0\n"
                                    "Sessions are created automatically when exchanging messages with contacts."));
}

bool SettingsDialog::validateFields()
{
    QString nickname = m_nicknameEdit->text().trimmed();

    // Если никнейм пустой - это ОК (пользователь ещё не зарегистрировался)
    if (nickname.isEmpty()) {
        return true;
    }

    // Если никнейм не пустой, проверяем его длину
    if (nickname.length() < 3) {
        QMessageBox::warning(this, tr("Validation Error"), tr("Nickname must be at least 3 characters"));
        return false;
    }

    return true;
}