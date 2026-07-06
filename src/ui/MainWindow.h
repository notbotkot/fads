#pragma once

#include <QMainWindow>
#include <QWidget>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QMouseEvent>
#include <QCloseEvent>

// Forward declarations
class ProfileWidget;
class QLineEdit;
class QStackedWidget;
class QSplitter;
class ContactsList;
class ChatWindow;
class LoginWindow;
class RegisterWindow;
class SettingsDialog;
class Message;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;
    
    void initialize();

signals:
    void chatRequested(const QString& username);
    void contactInfoRequested(const QString& username);
    void messageInfoRequested(const QString& messageId);

private slots:
    // Обработка сигналов ядра
    void onUserLoggedIn(const QString& nickname);
    void onUserLoggedOut();
    void onConnectionStateChanged(bool isConnected);
    void onNewMessageReceived(const Message& message);
    void onUnreadCountChanged(const QString& chatWith, int newCount);
    
    // Обработка UI событий
    void onSearchTextChanged(const QString& text);
    void onSettingsClicked();
    void onLogoutClicked();
    void onAddContactClicked();
    void onContactSelected(const QString& username);
    void onLoginSuccessful(const QString& username);
    void onRegistrationSuccessful(const QString& username);
    void onBackToLoginRequested();
    void onEditProfileRequested();
    void onLogoutRequested();
    void onSettingsChanged();
    void onLanguageChanged(const QString& languageCode);
    
    // Кастомный title bar
    void onMinimizeClicked();
    void onMaximizeClicked();
    void onCloseClicked();

private:
    // Построение UI
    void setupTitleBar();
    void setupTopBar();
    void setupSidebar();
    void setupMainArea();
    void connectCoreSignals();
    void connectWidgetSignals();
    
    // Управление страницами
    void showLoginPage();
    void showRegisterPage();
    void showMainPage();
    void openChat(const QString& contactUsername);
    void showSettings();
    
    // Вспомогательные методы
    void updateConnectionIndicator(bool isConnected);
    void updateProfileWidget();
    
    // События окна
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void closeEvent(QCloseEvent *event) override;

    // Title Bar компоненты
    QWidget* m_titleBar;
    QLabel* m_titleLabel;
    QPushButton* m_minimizeBtn;
    QPushButton* m_maximizeBtn;
    QPushButton* m_closeBtn;
    
    // Основные компоненты
    QWidget* m_topBar;
    QWidget* m_sidebar;
    QSplitter* m_mainSplitter;
    QStackedWidget* m_stackedWidget;
    ProfileWidget* m_profileWidget;
    QLineEdit* m_searchBar;
    QLabel* m_connectionIndicator;
    QPushButton* m_settingsBtn;
    QPushButton* m_logoutBtn;
    ContactsList* m_contactsList;
    
    // ВАЖНО: Изменены типы с QWidget* на правильные классы
    LoginWindow* m_loginPage;
    RegisterWindow* m_registerPage;
    QWidget* m_welcomePage;
    ChatWindow* m_chatPage;
    SettingsDialog* m_settingsDialog;
    
    QString m_currentChatUser;
    bool m_isLoggedIn;
    bool m_isMaximized;
    
    // Для перетаскивания
    QPoint m_dragPosition;
};