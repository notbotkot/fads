#include "AuthManager.h"

#include "core/Application.h"
#include "network/NetworkManager.h"
#include "database/DatabaseManager.h"
#include "crypto/KeyManager.h"
#include "crypto/RPPProtocol.h"

#include <sodium.h>
#include <QJsonObject>
#include <QJsonDocument>
#include <QDebug>

// ==================== КОНСТРУКТОР / ДЕСТРУКТОР ====================

AuthManager::AuthManager(QObject *parent) 
    : QObject(parent)
{
    // Убеждаемся, что libsodium инициализирована (для шифрования учетных данных)
    if (sodium_init() < 0) {
        qCritical() << "[AuthManager] Не удалось инициализировать libsodium!";
    }
    qDebug() << "[AuthManager] Инициализирован.";
}

AuthManager::~AuthManager()
{
}

// ==================== ОСНОВНЫЕ ДЕЙСТВИЯ (ВЫЗЫВАЮТСЯ ИЗ UI) ====================

void AuthManager::registerUser(const QString& username, const QString& password)
{
    performRegistration(username, password);
}

void AuthManager::loginUser(const QString& username, const QString& password)
{
    performLogin(username, password);
}

void AuthManager::logout()
{
    performLogout();
}

// ==================== АВТОМАТИЧЕСКИЙ ВХОД (AUTO-LOGIN) ====================

void AuthManager::tryAutoLogin()
{
    if (!hasSavedCredentials()) {
        emit autoLoginFinished(false, "Нет сохраненных данных для авто-входа");
        return;
    }

    DatabaseManager* db = Application::instance().database();
    if (!db) {
        emit autoLoginFinished(false, "База данных недоступна");
        return;
    }

    // Читаем зашифрованный blob из настроек
    QString blobB64 = db->getSetting("auto_login_blob");
    if (blobB64.isEmpty()) {
        emit autoLoginFinished(false, "Данные авто-входа повреждены");
        return;
    }

    QString username, password;
    if (!decryptCredentials(QByteArray::fromBase64(blobB64.toUtf8()), username, password)) {
        clearSavedCredentials(); // Очищаем, если ключ дешифрования не подходит
        emit autoLoginFinished(false, "Ошибка расшифровки данных авто-входа");
        return;
    }

    // Пытаемся выполнить вход с расшифрованными данными
    emit authOperationStarted();
    
    NetworkManager* net = Application::instance().network();
    QJsonObject resp = net->loginUser(username, password);
    
    if (resp["status"].toString() == "success") {
        QString sessionId = resp["session_id"].toString();
        net->setSessionId(sessionId);
        Application::instance().setLoggedIn(true, username, sessionId);
        
        ensureKeysAndRegisterOnServer(username, password);
        
        qDebug() << "[✓] Автоматический вход выполнен как" << username;
        emit autoLoginFinished(true, "");
    } else {
        // Если вход не удался (например, изменился пароль на сервере), очищаем сохраненные данные
        clearSavedCredentials();
        emit autoLoginFinished(false, resp["message"].toString());
    }
    
    emit authOperationFinished();
}

void AuthManager::saveCredentialsForAutoLogin(const QString& username, const QString& password)
{
    DatabaseManager* db = Application::instance().database();
    if (!db) return;

    QByteArray encryptedBlob = encryptCredentials(username, password);
    if (!encryptedBlob.isEmpty()) {
        db->setSetting("auto_login_blob", QString::fromLatin1(encryptedBlob.toBase64()));
        qDebug() << "[✓] Учетные данные для авто-входа зашифрованы и сохранены.";
    }
}

void AuthManager::clearSavedCredentials()
{
    DatabaseManager* db = Application::instance().database();
    if (db) {
        db->setSetting("auto_login_blob", "");
    }
    qDebug() << "[i] Сохраненные учетные данные для авто-входа удалены.";
}

bool AuthManager::hasSavedCredentials() const
{
    DatabaseManager* db = Application::instance().database();
    if (!db) return false;
    return !db->getSetting("auto_login_blob").isEmpty();
}

// ==================== ВНУТРЕННЯЯ БИЗНЕС-ЛОГИКА ====================

void AuthManager::performRegistration(const QString& username, const QString& password)
{
    emit authOperationStarted();
    
    NetworkManager* net = Application::instance().network();
    if (!net) {
        emit registrationFailed("Сетевой менеджер недоступен");
        emit authOperationFinished();
        return;
    }

    qDebug() << "[AuthManager] Регистрация пользователя" << username << "...";
    QJsonObject resp = net->registerUser(username, password);
    
    if (resp["status"].toString() == "success") {
        // ИСПРАВЛЕНИЕ БАГА PYTHON-КЛИЕНТА: 
        // После регистрации мы должны сразу войти, чтобы получить session_id для регистрации ключа.
        qDebug() << "[AuthManager] Регистрация успешна. Автоматический вход для получения сессии...";
        
        QJsonObject loginResp = net->loginUser(username, password);
        if (loginResp["status"].toString() == "success") {
            QString sessionId = loginResp["session_id"].toString();
            net->setSessionId(sessionId);
            Application::instance().setLoggedIn(true, username, sessionId);
            
            // Генерируем ключи и регистрируем их на сервере
            ensureKeysAndRegisterOnServer(username, password);
            
            emit registrationSuccessful(username);
        } else {
            emit registrationFailed("Регистрация успешна, но не удалось войти: " + loginResp["message"].toString());
        }
    } else {
        emit registrationFailed(resp["message"].toString());
    }
    
    emit authOperationFinished();
}

void AuthManager::performLogin(const QString& username, const QString& password)
{
    emit authOperationStarted();
    
    NetworkManager* net = Application::instance().network();
    if (!net) {
        emit loginFailed("Сетевой менеджер недоступен");
        emit authOperationFinished();
        return;
    }

    qDebug() << "[AuthManager] Вход пользователя" << username << "...";
    QJsonObject resp = net->loginUser(username, password);
    
    if (resp["status"].toString() == "success") {
        QString sessionId = resp["session_id"].toString();
        net->setSessionId(sessionId);
        Application::instance().setLoggedIn(true, username, sessionId);
        
        // Гарантируем наличие ключей (как в Python _ensure_user_keys)
        ensureKeysAndRegisterOnServer(username, password);
        
        // Сохраняем себя в локальные контакты (как в Python)
        DatabaseManager* db = Application::instance().database();
        if (db) {
            ContactInfo me;
            me.username = username;
            me.isOnline = true;
            db->saveContact(me);
        }
        
        qDebug() << "[✓] Вход выполнен как" << username;
        emit loginSuccessful(username, sessionId);
    } else {
        emit loginFailed(resp["message"].toString());
    }
    
    emit authOperationFinished();
}

void AuthManager::performLogout()
{
    emit authOperationStarted();
    
    qDebug() << "[AuthManager] Выход из системы...";
    
    NetworkManager* net = Application::instance().network();
    if (net) {
        net->logout(); // Отправляет запрос на сервер и очищает session_id
    }
    
    Application::instance().setLoggedIn(false, QString(), QString());
    
    // Очищаем чувствительные данные из памяти
    KeyManager* keyMgr = Application::instance().keyManager();
    if (keyMgr) {
        keyMgr->clearLocalKeys();
        keyMgr->clearAllRppSessions();
    }
    
    qDebug() << "[✓] Выход выполнен. Ключи и сессии затерты из памяти.";
    emit loggedOut();
    emit authOperationFinished();
}

// ==================== БЕЗОПАСНОЕ ХРАНЕНИЕ УЧЕТНЫХ ДАННЫХ ====================

QByteArray AuthManager::encryptCredentials(const QString& username, const QString& password) const
{
    DatabaseManager* db = Application::instance().database();
    if (!db) return QByteArray();

    // Получаем или генерируем "Локальный Мастер-Ключ" для авто-входа.
    // Он хранится в БД и используется только для шифрования blob-а авто-входа.
    QString localKeyB64 = db->getSetting("auto_login_local_key");
    QByteArray localKey;
    
    if (localKeyB64.isEmpty()) {
        localKey.resize(crypto_secretbox_KEYBYTES); // 32 байта
        randombytes_buf(localKey.data(), localKey.size());
        db->setSetting("auto_login_local_key", QString::fromLatin1(localKey.toBase64()));
    } else {
        localKey = QByteArray::fromBase64(localKeyB64.toUtf8());
    }

    // Формируем данные для шифрования (username:password)
    QByteArray data = (username + ":" + password).toUtf8();

    // Шифруем через XSalsa20-Poly1305 (crypto_secretbox)
    QByteArray nonce(crypto_secretbox_NONCEBYTES, 0); // 24 байта
    randombytes_buf(nonce.data(), nonce.size());

    QByteArray ciphertext(data.size() + crypto_secretbox_MACBYTES, 0);
    
    if (crypto_secretbox_easy(
        (unsigned char*)ciphertext.data(),
        (const unsigned char*)data.constData(), data.size(),
        (const unsigned char*)nonce.constData(),
        (const unsigned char*)localKey.constData()) != 0) {
        return QByteArray();
    }

    // Возвращаем Nonce + Ciphertext
    return nonce + ciphertext;
}

bool AuthManager::decryptCredentials(const QByteArray& encryptedBlob, 
                                     QString& outUsername, QString& outPassword) const
{
    DatabaseManager* db = Application::instance().database();
    if (!db) return false;

    QString localKeyB64 = db->getSetting("auto_login_local_key");
    if (localKeyB64.isEmpty()) return false;
    
    QByteArray localKey = QByteArray::fromBase64(localKeyB64.toUtf8());

    int nonceSize = crypto_secretbox_NONCEBYTES;
    int macSize = crypto_secretbox_MACBYTES;

    if (encryptedBlob.size() < nonceSize + macSize) return false;

    QByteArray nonce = encryptedBlob.left(nonceSize);
    QByteArray ciphertext = encryptedBlob.mid(nonceSize);

    QByteArray plaintext(ciphertext.size() - macSize, 0);
    
    if (crypto_secretbox_open_easy(
        (unsigned char*)plaintext.data(),
        (const unsigned char*)ciphertext.constData(), ciphertext.size(),
        (const unsigned char*)nonce.constData(),
        (const unsigned char*)localKey.constData()) != 0) {
        return false; // Ошибка аутентификации (неверный ключ или данные повреждены)
    }

    QString data = QString::fromUtf8(plaintext);
    int colonPos = data.indexOf(':');
    if (colonPos == -1) return false;

    outUsername = data.left(colonPos);
    outPassword = data.mid(colonPos + 1);
    
    // Затираем открытый текст в памяти
    sodium_memzero(plaintext.data(), plaintext.size());
    
    return true;
}

// ==================== ВСПОМОГАТЕЛЬНЫЕ МЕТОДЫ ====================

bool AuthManager::ensureKeysAndRegisterOnServer(const QString& username, const QString& password)
{
    KeyManager* keyMgr = Application::instance().keyManager();
    NetworkManager* net = Application::instance().network();
    
    if (!keyMgr || !net) return false;

    // 1. Проверяем наличие локальных ключей (аналог Python _ensure_user_keys)
    if (!keyMgr->hasLocalKeys()) {
        qDebug() << "[AuthManager] Ключи не найдены. Генерация новых...";
        if (!keyMgr->generateAndSaveLocalKeys(password)) {
            qWarning() << "[AuthManager] Ошибка генерации ключей!";
            return false;
        }
    } else {
        qDebug() << "[AuthManager] Загрузка существующих ключей...";
        if (!keyMgr->loadLocalKeys(password)) {
            qWarning() << "[AuthManager] Ошибка загрузки ключей (неверный пароль?)!";
            return false;
        }
    }

    // 2. Регистрируем публичный ключ на сервере (аналог Python _register_public_key)
    QByteArray pubKey = keyMgr->localKeyPair().publicKey;
    QString fingerprint = keyMgr->localKeyPair().fingerprint;
    
    if (pubKey.isEmpty() || fingerprint.isEmpty()) {
        qWarning() << "[AuthManager] Публичный ключ или отпечаток пусты!";
        return false;
    }

    qDebug() << "[AuthManager] Регистрация публичного ключа на сервере...";
    QJsonObject keyResp = net->registerRppKey(
        QString::fromLatin1(pubKey.toBase64()), 
        fingerprint
    );

    if (keyResp["status"].toString() == "success") {
        qDebug() << "[✓] Публичный ключ успешно зарегистрирован на сервере.";
        return true;
    } else {
        QString errMsg = keyResp["message"].toString();
        // Если ключ уже существует, это не считается критической ошибкой
        if (errMsg.contains("уже существует", Qt::CaseInsensitive) || 
            errMsg.contains("already exists", Qt::CaseInsensitive)) {
            qDebug() << "[i] Ключ уже зарегистрирован на сервере.";
            return true;
        }
        
        qWarning() << "[✗] Ошибка регистрации ключа на сервере:" << errMsg;
        return false;
    }
}