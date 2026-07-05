#include "MessageProtocol.h"

#include <QJsonDocument>
#include <QDebug>

// ==================== ФОРМИРОВАНИЕ AAD ====================

QByteArray RPPMessageProtocol::generateAAD(const QString& sender, 
                                           const QString& recipient, 
                                           const QDateTime& timestamp)
{
    // Формат AAD: "sender:recipient:timestamp_iso"
    // Мы используем ISO-строку вместо Unix timestamp (как было в Python),
    // чтобы AAD при шифровании и расшифровании ГАРАНТИРОВАННО совпадал.
    // 
    // Python-баг: при отправке использовался int(time.time()), 
    // а при получении — ISO-строка из БД. Из-за этого расшифровка всегда падала.
    // Здесь мы исправляем это, стандартизируя формат.
    
    QString aadString = QString("%1:%2:%3")
                            .arg(sender)
                            .arg(recipient)
                            .arg(dateTimeToIsoString(timestamp));
    
    return aadString.toUtf8();
}

// ==================== УПАКОВКА И РАСПАКОВКА ПАКЕТОВ ====================

QString RPPMessageProtocol::encodePacketForNetwork(const RPPCryptoPacket& packet)
{
    // Объединяем nonce (12 байт) + ciphertext в один массив,
    // затем кодируем в Base64 для передачи через JSON
    QByteArray combined = packet.toCombinedPacket();
    return QString::fromLatin1(combined.toBase64());
}

bool RPPMessageProtocol::decodePacketFromNetwork(const QString& base64Packet, 
                                                  RPPCryptoPacket& outPacket)
{
    if (base64Packet.isEmpty()) {
        qWarning() << "[MessageProtocol] Пустой Base64-пакет.";
        return false;
    }

    // Декодируем Base64 -> сырые байты
    QByteArray combined = QByteArray::fromBase64(base64Packet.toLatin1());
    
    if (combined.isEmpty()) {
        qWarning() << "[MessageProtocol] Ошибка декодирования Base64.";
        return false;
    }

    // Разделяем на nonce (12 байт) и ciphertext (остальное)
    return RPPCryptoPacket::fromCombinedPacket(combined, outPacket);
}

// ==================== РАБОТА С JSON (СЕТЕВОЙ СЛОЙ) ====================

QJsonObject RPPMessageProtocol::buildSendRequestPayload(const QString& sessionId, 
                                                         const RPPMessageMetadata& meta, 
                                                         const QString& encryptedPacketBase64)
{
    // Формируем JSON, полностью совместимый с Python-сервером:
    // {
    //   "type": "send_rpp_message",
    //   "session_id": "...",
    //   "recipient": "...",
    //   "encrypted_packet": "<base64>",
    //   "protocol_version": 4,
    //   "encryption_level": 4,
    //   "sender_fingerprint": "...",
    //   "recipient_fingerprint": "..."
    // }
    
    QJsonObject req;
    req["type"] = "send_rpp_message";
    req["session_id"] = sessionId;
    req["recipient"] = meta.recipient;
    req["encrypted_packet"] = encryptedPacketBase64;
    req["protocol_version"] = meta.protocolVersion;
    req["encryption_level"] = static_cast<int>(meta.encryptionLevel);
    req["sender_fingerprint"] = meta.senderFingerprint;
    req["recipient_fingerprint"] = meta.recipientFingerprint;
    
    return req;
}

bool RPPMessageProtocol::parseReceivedMessagePayload(const QJsonObject& msgJson, 
                                                      RPPMessageMetadata& outMeta, 
                                                      QString& outEncryptedPacketBase64)
{
    // Парсим JSON от сервера (формат из Python-сервера):
    // {
    //   "message_id": "uuid",
    //   "sender": "username",
    //   "encrypted_packet": "<base64>",
    //   "protocol_version": 4,
    //   "encryption_level": 4,
    //   "sender_fingerprint": "...",
    //   "timestamp": "2024-01-15T12:30:00.000"
    // }
    
    // Проверяем наличие обязательных полей
    if (!msgJson.contains("message_id") || 
        !msgJson.contains("sender") || 
        !msgJson.contains("encrypted_packet")) {
        qWarning() << "[MessageProtocol] В полученном сообщении отсутствуют обязательные поля.";
        return false;
    }

    // Извлекаем метаданные
    outMeta.messageId = msgJson["message_id"].toString();
    outMeta.sender = msgJson["sender"].toString();
    // recipient в ответе сервера отсутствует (мы сами являемся получателем),
    // его нужно будет установить отдельно из контекста сессии
    
    outMeta.protocolVersion = msgJson["protocol_version"].toInt(4);
    outMeta.encryptionLevel = static_cast<RPPEncryptionLevel>(
        msgJson["encryption_level"].toInt(static_cast<int>(RPPEncryptionLevel::QUANTUM_IMMUNE))
    );
    
    outMeta.senderFingerprint = msgJson["sender_fingerprint"].toString();
    outMeta.timestamp = isoStringToDateTime(msgJson["timestamp"].toString());

    // Извлекаем Base64-строку с зашифрованным пакетом
    outEncryptedPacketBase64 = msgJson["encrypted_packet"].toString();

    // Базовая валидация
    if (outEncryptedPacketBase64.isEmpty()) {
        qWarning() << "[MessageProtocol] Пустой encrypted_packet в сообщении" << outMeta.messageId;
        return false;
    }

    return true;
}

// ==================== УТИЛИТЫ ВРЕМЕНИ ====================

QString RPPMessageProtocol::dateTimeToIsoString(const QDateTime& dt)
{
    // Формат: "2024-01-15T12:30:00.000" (ISO 8601, без часового пояса)
    // Совместим с Python: datetime.now().isoformat()
    
    QDateTime utc = dt.toUTC();
    return utc.toString(Qt::ISODateWithMs);
}

QDateTime RPPMessageProtocol::isoStringToDateTime(const QString& isoStr)
{
    if (isoStr.isEmpty()) {
        return QDateTime::currentDateTimeUtc();
    }

    // Пытаемся распарсить ISO-строку
    QDateTime dt = QDateTime::fromString(isoStr, Qt::ISODateWithMs);
    
    if (!dt.isValid()) {
        // Fallback: пробуем без миллисекунд
        dt = QDateTime::fromString(isoStr, Qt::ISODate);
    }
    
    if (!dt.isValid()) {
        // Fallback: пробуем формат Python (с 'T' разделителем, без часового пояса)
        // Python isoformat() выдает: "2024-01-15T12:30:00.123456"
        // Qt не всегда парсит микросекунды, поэтому обрезаем до миллисекунд
        
        QString trimmed = isoStr;
        int dotPos = trimmed.indexOf('.');
        if (dotPos != -1) {
            // Обрезаем дробную часть до 3 цифр (миллисекунды)
            QString intPart = trimmed.left(dotPos);
            QString fracPart = trimmed.mid(dotPos + 1);
            if (fracPart.length() > 3) {
                fracPart = fracPart.left(3);
            }
            trimmed = intPart + "." + fracPart;
        }
        
        dt = QDateTime::fromString(trimmed, Qt::ISODateWithMs);
    }

    if (!dt.isValid()) {
        qWarning() << "[MessageProtocol] Не удалось распарсить дату:" << isoStr 
                    << ". Используем текущее время.";
        return QDateTime::currentDateTimeUtc();
    }

    // Если дата не содержит информацию о часовом поясе, считаем её UTC
    if (dt.timeSpec() == Qt::LocalTime) {
        dt.setTimeSpec(Qt::UTC);
    }

    return dt;
}