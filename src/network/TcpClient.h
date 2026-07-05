#pragma once

#include <QObject>
#include <QTcpSocket>
#include <QByteArray>
#include <QString>

/**
 * @brief Низкоуровневый TCP-клиент, инкапсулирующий работу с сырыми байтами.
 * 
 * Реализует бинарный протокол framing, полностью совместимый с Python-сервером RUPIE:
 * [4 байта размера данных (Big-Endian)] + [Полезные данные (Payload)]
 * 
 * Гарантирует корректную обработку TCP-фрагментации (sticky/split packets).
 * Не знает ничего про JSON или бизнес-логику (чистый транспорт).
 */
class TcpClient : public QObject
{
    Q_OBJECT

public:
    explicit TcpClient(QObject *parent = nullptr);
    ~TcpClient() override;

    // ==================== УПРАВЛЕНИЕ СОЕДИНЕНИЕМ ====================
    
    /// Асинхронное подключение к серверу
    void connectToServer(const QString &host, quint16 port);
    
    /// Корректное отключение от сервера
    void disconnectFromServer();
    
    /// Текущий статус подключения
    bool isConnected() const;
    
    /// Получить строку с последней ошибкой сокета
    QString lastErrorString() const;

    // ==================== ОТПРАВКА ДАННЫХ ====================
    
    /**
     * @brief Отправка кадра данных (Frame).
     * Автоматически добавляет 4-байтный заголовок с размером (Big-Endian),
     * как того требует Python-сервер (struct.pack('!I', len)).
     * 
     * @param payload Полезные данные (например, сериализованный JSON).
     * @return true если данные успешно записаны в буфер сокета.
     */
    bool sendFrame(const QByteArray &payload);

signals:
    // ==================== СИГНАЛЫ СОСТОЯНИЯ ====================
    
    /// Соединение успешно установлено (TCP handshake завершен)
    void connected();
    
    /// Соединение разорвано (по инициативе клиента или сервера)
    void disconnected();
    
    /// Произошла ошибка сети
    void errorOccurred(const QString &errorMessage);

    // ==================== СИГНАЛЫ ПРИЕМА ДАННЫХ ====================
    
    /**
     * @brief Получен полностью собранный кадр данных.
     * 4-байтный заголовок уже отрезан и обработан. 
     * В frameData находятся "чистые" полезные данные (Payload).
     */
    void frameReceived(const QByteArray &frameData);

private slots:
    // ==================== ВНУТРЕННИЕ СЛОТЫ QT ====================
    
    /// Обработка поступления новых данных из сокета
    void onReadyRead();
    
    /// Обработка ошибок сокета
    void onSocketError(QAbstractSocket::SocketError socketError);
    
    /// Обработка успешного подключения
    void onSocketConnected();
    
    /// Обработка отключения
    void onSocketDisconnected();

private:
    // ==================== ВНУТРЕННИЕ МЕТОДЫ ====================
    
    /// Попытка извлечь хотя бы один полный кадр из буфера чтения
    void processBuffer();

    // ==================== ЧЛЕНЫ КЛАССА ====================
    
    QTcpSocket *m_socket;       // Нативный TCP-сокет Qt
    QByteArray m_readBuffer;    // Буфер для накопления данных (защита от фрагментации TCP)
    
    // Константы протокола
    static constexpr int HEADER_SIZE = 4; // Размер заголовка в байтах (32 бита)
    static constexpr quint32 MAX_FRAME_SIZE = 10 * 1024 * 1024; // Макс размер кадра (10 МБ) для защиты от OOM
};