#include "NetworkManager.h"
#include "TcpClient.h"

#include <QElapsedTimer>
#include <QCoreApplication>
#include <QEventLoop>
#include <QTimer>
#include <QDateTime>
#include <QJsonArray>
#include <QThread>
#include <QDebug>
#include <QMutexLocker>

// ==================== КОНСТРУКТОР / ДЕСТРУКТОР ====================

NetworkManager::NetworkManager(QObject *parent)
    : QObject(parent),
      m_isConnected(false),
      m_responseReceived(false),
      m_tcpClient(nullptr),
      m_keepaliveTimer(nullptr),
      m_messageCheckerTimer(nullptr)
{
    // Инициализация TcpClient вместо прямого QTcpSocket
    m_tcpClient = new TcpClient(this);

    // Связываем сигналы транспорта с нашими слотами
    connect(m_tcpClient, &TcpClient::connected,
            this, &NetworkManager::onSocketConnected);
    connect(m_tcpClient, &TcpClient::disconnected,
            this, &NetworkManager::onSocketDisconnected);
    connect(m_tcpClient, &TcpClient::errorOccurred,
            this, &NetworkManager::onSocketError);
    connect(m_tcpClient, &TcpClient::frameReceived,
            this, &NetworkManager::onFrameReceived);

    // Инициализация таймеров (фоновые задачи)
    m_keepaliveTimer = new QTimer(this);
    m_keepaliveTimer->setInterval(30000); // 30 секунд
    connect(m_keepaliveTimer, &QTimer::timeout,
            this, &NetworkManager::onKeepaliveTimer);

    m_messageCheckerTimer = new QTimer(this);
    m_messageCheckerTimer->setInterval(5000); // 5 секунд
    connect(m_messageCheckerTimer, &QTimer::timeout,
            this, &NetworkManager::onMessageCheckerTimer);

    qDebug() << "[NetworkManager] Инициализирован (использует TcpClient).";
}

NetworkManager::~NetworkManager()
{
    disconnectFromServer();
}

// ==================== УПРАВЛЕНИЕ СОЕДИНЕНИЕМ ====================

void NetworkManager::connectToServer(const QString& host, quint16 port)
{
    m_responseReceived = false;
    qDebug() << "[NetworkManager] Запрос подключения к" << host << ":" << port;

    // Делегируем подключение транспортному слою
    m_tcpClient->connectToServer(host, port);
}

void NetworkManager::disconnectFromServer()
{
    m_keepaliveTimer->stop();
    m_messageCheckerTimer->stop();

    // Делегируем отключение транспортному слою
    if (m_tcpClient) {
        m_tcpClient->disconnectFromServer();
    }

    m_isConnected = false;
    m_sessionId.clear();
    emit connectionStateChanged(false);
}

bool NetworkManager::isConnected() const
{
    return m_isConnected;
}

// ==================== УПРАВЛЕНИЕ СЕССИЕЙ ====================

void NetworkManager::setSessionId(const QString& sessionId)
{
    m_sessionId = sessionId;
}

QString NetworkManager::sessionId() const
{
    return m_sessionId;
}

// ==================== СЛОТЫ (ОБРАБОТКА СОБЫТИЙ) ====================

void NetworkManager::onSocketConnected()
{
    qDebug() << "[NetworkManager] TCP соединение установлено. Отправка приветствия...";

    // Отправляем приветствие (Greeting) как в Python-клиенте
    QJsonObject greeting;
    greeting["version"] = "RUPIE RPP v4.2 C++";
    greeting["client_type"] = "RPP_ENCRYPTED";
    greeting["timestamp"] = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);

    // Ждем ответ сервера на приветствие
    QJsonObject response = sendRequest(greeting, 5000);

    if (response["status"].toString() == "connected") {
        m_isConnected = true;
        qDebug() << "[✓] Сервер подтвердил подключение:"
                 << response["server_version"].toString();

        // Запускаем фоновые таймеры
        m_keepaliveTimer->start();
        m_messageCheckerTimer->start();
        emit connectionStateChanged(true);
    } else {
        qWarning() << "[✗] Сервер отклонил подключение или неверный ответ.";
        if (m_tcpClient) {
            m_tcpClient->disconnectFromServer();
        }
    }
}

void NetworkManager::onSocketDisconnected()
{
    qDebug() << "[NetworkManager] Соединение разорвано.";
    m_isConnected = false;
    m_keepaliveTimer->stop();
    m_messageCheckerTimer->stop();
    emit connectionStateChanged(false);
}

void NetworkManager::onSocketError(const QString& errorMessage)
{
    qWarning() << "[✗] Ошибка сети:" << errorMessage;
    emit networkError(errorMessage);

    if (m_isConnected) {
        m_isConnected = false;
        emit connectionStateChanged(false);
    }
}

// Слот получения готового кадра данных от TcpClient
void NetworkManager::onFrameReceived(const QByteArray& frameData)
{
    // TcpClient уже отрезал 4-байтный заголовок и собрал пакет.
    // Нам осталось только распарсить JSON.
    QJsonParseError error;
    QJsonDocument doc = QJsonDocument::fromJson(frameData, &error);

    if (error.error == QJsonParseError::NoError && doc.isObject()) {
        processReceivedData(doc.object());
    } else {
        qWarning() << "[✗] Ошибка парсинга JSON от сервера:" << error.errorString();
    }
}

// ==================== ТАЙМЕРЫ ====================

void NetworkManager::onKeepaliveTimer()
{
    if (m_isConnected && !m_sessionId.isEmpty()) {
        QJsonObject ping;
        ping["type"] = "ping";
        ping["session_id"] = m_sessionId;

        // Отправляем асинхронно (не ждем ответа)
        QByteArray data = QJsonDocument(ping).toJson(QJsonDocument::Compact);
        sendRawData(data);
    }
}

void NetworkManager::onMessageCheckerTimer()
{
    if (m_isConnected && !m_sessionId.isEmpty()) {
        QJsonObject req;
        req["type"] = "get_rpp_messages";
        req["session_id"] = m_sessionId;
        req["limit"] = 50;

        QJsonObject resp = sendRequest(req, 10000);

        if (resp["status"].toString() == "success" && resp.contains("messages")) {
            QJsonArray messages = resp["messages"].toArray();

            // Имитируем пуш-уведомления для каждого полученного сообщения
            for (const QJsonValue& val : messages) {
                QJsonObject msg = val.toObject();
                QJsonObject pushPayload;
                pushPayload["type"] = "new_rpp_message";
                pushPayload["data"] = msg;
                emit pushMessageReceived(pushPayload);
            }
        }
    }
}

// ==================== ВНУТРЕННИЕ МЕТОДЫ ====================

bool NetworkManager::sendRawData(const QByteArray& data)
{
    // Делегируем отправку кадра в TcpClient
    if (m_tcpClient) {
        return m_tcpClient->sendFrame(data);
    }
    return false;
}

void NetworkManager::processReceivedData(const QJsonObject& json)
{
    QString type = json["type"].toString();

    // Если это пуш-уведомление о новом сообщении от сервера
    if (type == "new_rpp_message") {
        emit pushMessageReceived(json);
    }
    // Иначе это ответ на наш синхронный запрос
    else {
        QMutexLocker locker(&m_responseMutex);
        m_lastResponse = json;
        m_responseReceived = true;
    }
}

QJsonObject NetworkManager::sendRequest(const QJsonObject& request, int timeoutMs)
{
    if (!m_isConnected && request["type"].toString() != "greeting") {
        if (!m_tcpClient || !m_tcpClient->isConnected()) {
            return {{"status", "error"}, {"message", "Нет соединения с сервером"}};
        }
    }

    // Сбрасываем флаги ожидания
    {
        QMutexLocker locker(&m_responseMutex);
        m_responseReceived = false;
        m_lastResponse = QJsonObject();
    }

    // Отправляем данные
    QByteArray data = QJsonDocument(request).toJson(QJsonDocument::Compact);
    if (!sendRawData(data)) {
        return {{"status", "error"}, {"message", "Ошибка отправки данных"}};
    }

    // === СИНХРОННОЕ ОЖИДАНИЕ ОТВЕТА (Qt Way) ===
    QElapsedTimer elapsed;
    elapsed.start();

    while (elapsed.elapsed() < timeoutMs) {
        {
            QMutexLocker locker(&m_responseMutex);
            if (m_responseReceived) {
                return m_lastResponse;
            }
        }
        // Обрабатываем события сокета (чтобы TcpClient мог читать данные)
        QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
        QThread::msleep(10);
    }

    return {{"status", "error"}, {"message", "Таймаут ожидания ответа от сервера"}};
}

// ==================== СЕТЕВЫЕ ЗАПРОСЫ (API) ====================

QJsonObject NetworkManager::registerUser(const QString& username, const QString& password)
{
    QJsonObject req;
    req["type"] = "register";
    req["username"] = username;
    req["password"] = password;
    return sendRequest(req);
}

QJsonObject NetworkManager::loginUser(const QString& username, const QString& password)
{
    QJsonObject req;
    req["type"] = "login";
    req["username"] = username;
    req["password"] = password;
    req["client_info"] = "RUPIE C++ Client v1.0";

    QJsonObject resp = sendRequest(req);
    if (resp["status"].toString() == "success") {
        m_sessionId = resp["session_id"].toString();
    }
    return resp;
}

QJsonObject NetworkManager::logout()
{
    if (m_sessionId.isEmpty()) {
        return {{"status", "error"}, {"message", "Нет сессии"}};
    }

    QJsonObject req;
    req["type"] = "logout";
    req["session_id"] = m_sessionId;

    QJsonObject resp = sendRequest(req);
    m_sessionId.clear();
    return resp;
}

QJsonObject NetworkManager::getServerInfo()
{
    QJsonObject req;
    req["type"] = "get_server_info";
    return sendRequest(req, 5000);
}

QJsonObject NetworkManager::registerRppKey(const QString& publicKeyB64, const QString& fingerprint)
{
    if (m_sessionId.isEmpty()) {
        return {{"status", "error"}, {"message", "Нет сессии"}};
    }

    QJsonObject req;
    req["type"] = "register_rpp_key";
    req["session_id"] = m_sessionId;
    req["public_key"] = publicKeyB64;
    req["fingerprint"] = fingerprint;
    req["key_type"] = "X25519_CHACHA20";
    return sendRequest(req);
}

QJsonObject NetworkManager::getPublicKey(const QString& username)
{
    if (m_sessionId.isEmpty()) {
        return {{"status", "error"}, {"message", "Нет сессии"}};
    }

    QJsonObject req;
    req["type"] = "get_public_key";
    req["session_id"] = m_sessionId;
    req["username"] = username;
    return sendRequest(req);
}

QJsonObject NetworkManager::sendRppMessage(const QString& recipient,
                                           const QByteArray& encryptedPacketB64,
                                           int protocolVersion,
                                           int encryptionLevel,
                                           const QString& senderFingerprint,
                                           const QString& recipientFingerprint)
{
    if (m_sessionId.isEmpty()) {
        return {{"status", "error"}, {"message", "Нет сессии"}};
    }

    QJsonObject req;
    req["type"] = "send_rpp_message";
    req["session_id"] = m_sessionId;
    req["recipient"] = recipient;
    req["encrypted_packet"] = QString::fromLatin1(encryptedPacketB64);
    req["protocol_version"] = protocolVersion;
    req["encryption_level"] = encryptionLevel;
    req["sender_fingerprint"] = senderFingerprint;
    req["recipient_fingerprint"] = recipientFingerprint;
    return sendRequest(req);
}

QJsonObject NetworkManager::getRppMessages(int limit)
{
    if (m_sessionId.isEmpty()) {
        return {{"status", "error"}, {"message", "Нет сессии"}};
    }

    QJsonObject req;
    req["type"] = "get_rpp_messages";
    req["session_id"] = m_sessionId;
    req["limit"] = limit;
    return sendRequest(req, 15000);
}

QJsonObject NetworkManager::searchUser(const QString& username)
{
    if (m_sessionId.isEmpty()) {
        return {{"status", "error"}, {"message", "Нет сессии"}};
    }

    QJsonObject req;
    req["type"] = "search_user";
    req["session_id"] = m_sessionId;
    req["username"] = username;
    return sendRequest(req);
}

QJsonObject NetworkManager::getContacts()
{
    if (m_sessionId.isEmpty()) {
        return {{"status", "error"}, {"message", "Нет сессии"}};
    }

    QJsonObject req;
    req["type"] = "get_contacts";
    req["session_id"] = m_sessionId;
    return sendRequest(req);
}

void NetworkManager::confirmDeliveryAsync(const QString& messageId, const QString& status)
{
    if (m_sessionId.isEmpty()) {
        return;
    }

    QJsonObject req;
    req["type"] = "confirm_delivery";
    req["session_id"] = m_sessionId;
    req["message_id"] = messageId;
    req["status"] = status;

    QByteArray data = QJsonDocument(req).toJson(QJsonDocument::Compact);
    sendRawData(data);
}