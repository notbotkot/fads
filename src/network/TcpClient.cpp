#include "TcpClient.h"

#include <QtEndian>
#include <QDebug>

// ==================== КОНСТРУКТОР / ДЕСТРУКТОР ====================

TcpClient::TcpClient(QObject *parent) 
    : QObject(parent)
{
    // Инициализация TCP сокета
    m_socket = new QTcpSocket(this);
    
    // Связываем сигналы нативного сокета с нашими внутренними слотами
    connect(m_socket, &QTcpSocket::connected,    this, &TcpClient::onSocketConnected);
    connect(m_socket, &QTcpSocket::disconnected, this, &TcpClient::onSocketDisconnected);
    connect(m_socket, &QTcpSocket::errorOccurred, this, &TcpClient::onSocketError);
    connect(m_socket, &QTcpSocket::readyRead,    this, &TcpClient::onReadyRead);

    qDebug() << "[TcpClient] Инициализирован.";
}

TcpClient::~TcpClient()
{
    disconnectFromServer();
}

// ==================== УПРАВЛЕНИЕ СОЕДИНЕНИЕМ ====================

void TcpClient::connectToServer(const QString &host, quint16 port)
{
    // Если сокет уже в каком-то состоянии (кроме отключенного), прерываем его
    if (m_socket->state() != QAbstractSocket::UnconnectedState) {
        m_socket->abort();
    }

    // Очищаем буфер чтения перед новым подключением
    m_readBuffer.clear();

    qDebug() << "[TcpClient] Попытка подключения к" << host << ":" << port;
    m_socket->connectToHost(host, port);
}

void TcpClient::disconnectFromServer()
{
    if (m_socket->state() != QAbstractSocket::UnconnectedState) {
        m_socket->disconnectFromHost();
        
        // Если сокет все еще не отключился (например, ждет закрытия), прерываем принудительно
        if (m_socket->state() != QAbstractSocket::UnconnectedState) {
            m_socket->abort();
        }
    }
    
    m_readBuffer.clear();
}

bool TcpClient::isConnected() const
{
    return m_socket->state() == QAbstractSocket::ConnectedState;
}

QString TcpClient::lastErrorString() const
{
    return m_socket->errorString();
}

// ==================== ОТПРАВКА ДАННЫХ ====================

bool TcpClient::sendFrame(const QByteArray &payload)
{
    if (!isConnected()) {
        qWarning() << "[TcpClient] Попытка отправки данных при разорванном соединении.";
        return false;
    }

    // 1. Формируем заголовок: 4 байта размера данных (Big-Endian)
    // Это полный аналог struct.pack('!I', len(data)) в Python
    quint32 size = static_cast<quint32>(payload.size());
    QByteArray header(HEADER_SIZE, '\0');
    qToBigEndian(size, header.data());

    // 2. Отправляем заголовок и полезные данные
    qint64 bytesWritten = 0;
    bytesWritten += m_socket->write(header);
    bytesWritten += m_socket->write(payload);

    // 3. Проверяем, удалось ли записать все байты во внутренний буфер сокета
    if (bytesWritten != (HEADER_SIZE + payload.size())) {
        qWarning() << "[TcpClient] Не удалось записать все данные в сокет. Записано:" << bytesWritten;
        return false;
    }

    return true;
}

// ==================== ВНУТРЕННИЕ СЛОТЫ QT ====================

void TcpClient::onSocketConnected()
{
    qDebug() << "[TcpClient] TCP соединение успешно установлено.";
    emit connected();
}

void TcpClient::onSocketDisconnected()
{
    qDebug() << "[TcpClient] TCP соединение разорвано.";
    m_readBuffer.clear();
    emit disconnected();
}

void TcpClient::onSocketError(QAbstractSocket::SocketError socketError)
{
    Q_UNUSED(socketError); // Используем errorString() для более понятного текста
    QString errorMsg = m_socket->errorString();
    qWarning() << "[TcpClient] Ошибка сокета:" << errorMsg;
    
    emit errorOccurred(errorMsg);
}

void TcpClient::onReadyRead()
{
    // Считываем все доступные на данный момент данные из сокета в наш буфер
    m_readBuffer.append(m_socket->readAll());
    
    // Пытаемся извлечь из буфера полные кадры (защита от TCP-фрагментации)
    processBuffer();
}

// ==================== ОБРАБОТКА БУФЕРА (ЗАЩИТА ОТ TCP-ФРАГМЕНТАЦИИ) ====================

void TcpClient::processBuffer()
{
    // Цикл работает до тех пор, пока в буфере есть данные, достаточные для формирования кадра
    while (true) {
        // 1. Проверка: достаточно ли байт для чтения заголовка (4 байта)?
        if (m_readBuffer.size() < HEADER_SIZE) {
            break; // Ждем следующих порций данных от readyRead
        }

        // 2. Читаем размер полезных данных (Big-Endian -> Host-Endian)
        quint32 dataSize = qFromBigEndian<quint32>(m_readBuffer.constData());

        // 3. Защита от переполнения памяти (OOM) и мусорных данных
        if (dataSize > MAX_FRAME_SIZE) {
            qCritical() << "[TcpClient] КРИТИЧЕСКАЯ ОШИБКА: Получен некорректный размер кадра:" << dataSize 
                        << "байт. Разрыв соединения.";
            emit errorOccurred("Received oversized frame (possible protocol error or attack)");
            m_socket->abort();
            break;
        }

        // 4. Проверка: достаточно ли байт для чтения всего кадра (Заголовок + Данные)?
        int totalFrameSize = HEADER_SIZE + static_cast<int>(dataSize);
        if (m_readBuffer.size() < totalFrameSize) {
            break; // Пакет еще не собран полностью, ждем следующего readyRead
        }

        // 5. Извлекаем полезные данные (Payload)
        QByteArray payload = m_readBuffer.mid(HEADER_SIZE, dataSize);

        // 6. Удаляем обработанный кадр из буфера
        // (Сдвигаем оставшиеся данные в начало массива)
        m_readBuffer.remove(0, totalFrameSize);

        // 7. Уведомляем слушателей (NetworkManager) о получении готового кадра
        emit frameReceived(payload);
    }
}