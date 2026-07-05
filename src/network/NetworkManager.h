#pragma once

#include <QObject>
#include <QTcpSocket>
#include <QJsonObject>
#include <QJsonDocument>
#include <QTimer>
#include <QMutex>
#include <QByteArray>
#include <QQueue>

// Forward declaration для TcpClient
class TcpClient;

/**
 * @brief Класс NetworkManager отвечает за все сетевое взаимодействие с сервером RUPIE.
 *
 * Реализует TCP-клиент с бинарным протоколом (4 байта размера + JSON).
 * Поддерживает синхронные запросы с таймаутом, фоновые keep-alive пакеты
 * и автоматическую проверку новых сообщений.
 * Полностью совместим с Python-сервером (RPP v4.3).
 */
class NetworkManager : public QObject
{
    Q_OBJECT

public:
    explicit NetworkManager(QObject *parent = nullptr);
    ~NetworkManager() override;

    // ==================== УПРАВЛЕНИЕ СОЕДИНЕНИЕМ ====================
    
    /// Подключение к серверу (асинхронное, результат придет через сигналы)
    void connectToServer(const QString& host, quint16 port);
    
    /// Отключение от сервера
    void disconnectFromServer();
    
    /// Текущий статус подключения
    bool isConnected() const;

    // ==================== УПРАВЛЕНИЕ СЕССИЕЙ ====================
    
    /// Установка ID сессии (получается после успешного логина)
    void setSessionId(const QString& sessionId);
    QString sessionId() const;

    // ==================== СЕТЕВЫЕ ЗАПРОСЫ (API) ====================
    
    // Все эти методы являются синхронными (блокируют вызывающий поток до получения ответа или таймаута).
    // Они возвращают QJsonObject с ответом сервера.
    
    /// Регистрация нового пользователя
    QJsonObject registerUser(const QString& username, const QString& password);
    
    /// Авторизация пользователя
    QJsonObject loginUser(const QString& username, const QString& password);
    
    /// Выход из системы
    QJsonObject logout();
    
    /// Получение информации о сервере
    QJsonObject getServerInfo();
    
    /// Регистрация публичного ключа RPP на сервере
    QJsonObject registerRppKey(const QString& publicKeyB64, const QString& fingerprint);
    
    /// Получение публичного ключа другого пользователя
    QJsonObject getPublicKey(const QString& username);
    
    /// Отправка зашифрованного RPP-сообщения
    QJsonObject sendRppMessage(const QString& recipient, 
                               const QByteArray& encryptedPacketB64,
                               int protocolVersion, 
                               int encryptionLevel,
                               const QString& senderFingerprint, 
                               const QString& recipientFingerprint);
    
    /// Получение новых зашифрованных сообщений с сервера
    QJsonObject getRppMessages(int limit = 50);
    
    /// Поиск пользователя по нику
    QJsonObject searchUser(const QString& username);
    
    /// Получение списка контактов
    QJsonObject getContacts();
    
    /// Асинхронное подтверждение доставки сообщения (не ждем ответа)
    void confirmDeliveryAsync(const QString& messageId, const QString& status = "READ");

signals:
    // ==================== СИГНАЛЫ ДЛЯ UI И ДРУГИХ МОДУЛЕЙ ====================
    
    /// Статус подключения изменился
    void connectionStateChanged(bool isConnected);
    
    /// Сервер прислал пуш-уведомление (например, о новом входящем сообщении)
    void pushMessageReceived(const QJsonObject& data);
    
    /// Произошла сетевая ошибка
    void networkError(const QString& errorMessage);

private slots:
    // ==================== СЛОТЫ QT (ОБРАБОТКА СОБЫТИЙ СОКЕТА И ТАЙМЕРОВ) ====================
    
    void onSocketConnected();
    void onSocketDisconnected();
    void onSocketError(const QString& errorMessage);
    void onFrameReceived(const QByteArray& frameData);
    void onKeepaliveTimer();
    void onMessageCheckerTimer();

private:
    // ==================== ВНУТРЕННИЕ МЕТОДЫ ====================
    
    /// Базовый метод отправки JSON и синхронного ожидания ответа
    QJsonObject sendRequest(const QJsonObject& request, int timeoutMs = 30000);
    
    /// Низкоуровневая отправка сырых данных с префиксом размера (4 байта, Big-Endian)
    bool sendRawData(const QByteArray& data);
    
    /// Обработка входящего JSON (разделение на ответы на запросы и пуш-уведомления)
    void processReceivedData(const QJsonObject& json);

    // ==================== ЧЛЕНЫ КЛАССА ====================
    
    TcpClient* m_tcpClient = nullptr;           // Транспортный слой (вместо QTcpSocket)
    QTimer* m_keepaliveTimer = nullptr;         // Таймер для отправки ping каждые 30 сек
    QTimer* m_messageCheckerTimer = nullptr;    // Таймер для проверки новых сообщений каждые 5 сек
    
    bool m_isConnected = false;                 // Флаг состояния подключения
    QString m_sessionId;                        // ID текущей сессии (нужен для keepalive и API)
    
    // Механизм для синхронного ожидания ответа в sendRequest()
    QJsonObject m_lastResponse;                 // Последний полученный ответ на запрос
    bool m_responseReceived = false;            // Флаг получения ответа
    QMutex m_responseMutex;                     // Мьютекс для защиты m_lastResponse
};