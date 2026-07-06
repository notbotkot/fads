#pragma once

#include <QDialog>
#include <QListWidget>
#include <QStackedWidget>
#include <QPushButton>
#include <QLabel>
#include <QLineEdit>
#include <QComboBox>
#include <QCheckBox>
#include <QSpinBox>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QMouseEvent>

// Forward declarations
class User;
class Session;
class Config;
class ProfileWidget;
class EncryptionSettings;

class SettingsDialog : public QDialog
{
    Q_OBJECT

public:
    explicit SettingsDialog(QWidget *parent = nullptr);
    ~SettingsDialog() override;

    void loadSettings();
    void saveSettings();
    void resetToDefaults();

signals:
    void settingsChanged();
    void logoutRequested();
    void languageChanged(const QString& languageCode);
    void editProfileRequested();

private slots:
    void onCategoryChanged(int currentRow);
    void onSaveClicked();
    void onCancelClicked();
    void onApplyClicked();
    void onResetClicked();
    void onClearCacheClicked();
    void onLogoutClicked();
    void onDeleteSessionClicked();
    void onSelectAvatarClicked();
    void onEncryptionLevelChanged(int index);
    void onLanguageChanged(int index);
    void onAutoRotationToggled(bool checked);

    void onMinimizeClicked();
    void onMaximizeClicked();
    void onCloseClicked();

private:
    void setupUI();
    void setupTitleBar();
    void setupCategoryList();
    void setupSettingsStack();
    void setupButtons();
    QHBoxLayout* setupButtonsLayout();

    QWidget* createProfilePage();
    QWidget* createEncryptionPage();
    QWidget* createSessionsPage();
    QWidget* createSecurityPage();
    QWidget* createAboutPage();
    QWidget* createLanguagePage();

    void refreshSessionsList();
    void updateEncryptionDescription();
    void updateInfoLabels();
    bool validateFields();

    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

    // Title Bar
    QWidget* m_titleBar;
    QLabel* m_titleLabel;
    QPushButton* m_minimizeBtn;
    QPushButton* m_maximizeBtn;
    QPushButton* m_closeBtn;

    // Основная структура
    QListWidget* m_categoryList;
    QStackedWidget* m_settingsStack;

    // Кнопки управления
    QPushButton* m_saveBtn;
    QPushButton* m_applyBtn;
    QPushButton* m_cancelBtn;
    QPushButton* m_resetBtn;

    // Страница "Профиль"
    QLineEdit* m_nicknameEdit;
    QLabel* m_avatarPreview;
    QPushButton* m_selectAvatarBtn;

    // Страница "Шифрование"
    QComboBox* m_encryptionLevelCombo;
    QLabel* m_encryptionDescription;
    QLabel* m_algorithmLabel;
    QLabel* m_iterationsLabel;
    QLabel* m_memoryLabel;
    QCheckBox* m_autoRotationCheck;
    QSpinBox* m_rotationIntervalSpin;
    QCheckBox* m_rotationOnIdleCheck;
    QSpinBox* m_sessionTTLSpin;
    QSpinBox* m_messageLimitSpin;
    QCheckBox* m_autoRenewCheck;

    // Страница "Сессии"
    QListWidget* m_sessionsList;
    QPushButton* m_deleteSessionBtn;
    QLabel* m_sessionsInfoLabel;

    // Страница "Безопасность"
    QPushButton* m_clearCacheBtn;
    QPushButton* m_logoutBtn;
    QLabel* m_securityInfoLabel;

    // Страница "Язык"
    QComboBox* m_languageCombo;
    QLabel* m_languageInfoLabel;

    // Страница "О программе"
    QLabel* m_versionLabel;
    QLabel* m_buildInfoLabel;

    // Состояние
    bool m_hasUnsavedChanges;
    bool m_isMaximized;
    QPoint m_dragPosition;
};