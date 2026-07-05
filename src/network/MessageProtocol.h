#pragma once

#include <QByteArray>
#include <QString>
#include <QJsonObject>
#include <QDateTime>

// Подключаем криптографический модуль, чтобы использовать RPPEncryptionLevel.
// ВАЖНО: Мы НЕ определяем enum здесь, а берем его из RPPProtocol.h, 
// чтобы избежать ошибки C2011 (переопределение типа).
#include "../crypto/RPPProtocol.h"

// ==================== СТРУКТУРЫ ДАННЫХ СЕТЕВОГО УРОВНЯ ====================

/**
 * @brief Структура, описывающая метаданные RPP-сообщения.
 * Используется как для отправки, так и для приема.
 * Содержит только "открытую" информацию (без самого текста сообщения).
 */
struct RPPMessageMetadata {
    QString sender;
    QString recipient;
    QDateTime timestamp;
    
    int protocolVersion = 4;
    // Используем тип из RPPProtocol.h напрямую
    RPPEncryptionLevel encryptionLevel = RPPEncryptionLevel::QUANTUM_IMMUNE; 
    
    QString senderFingerprint;
    QString recipientFingerprint;
    QString messageId; // Присваивается сервером при успешной отправке
};

/**
 * @brief Структура, представляющая "сырой" криптографический пакет.
 * Состоит из Nonce (вектор инициализации) и зашифрованного текста (Ciphertext + Auth Tag).
 */
struct RPPCryptoPacket {
    QByteArray nonce;       // 12 байт для ChaCha20-Poly1305
    QByteArray ciphertext;  // Зашифрованные данные + Auth Tag (16 байт)

    /// Объединяет nonce и ciphertext в один байтовый массив (для отправки по сети)
    QByteArray toCombinedPacket() const {
        return nonce + ciphertext;
    }

    /// Разбирает объединенный пакет на nonce и ciphertext
    /// @return true если парсинг успешен, false если размер пакета невалиден
    static bool fromCombinedPacket(const QByteArray& combined, RPPCryptoPacket& outPacket) {
        if (combined.size() < 12) return false; // Минимум 12 байт на nonce
        outPacket.nonce = combined.left(12);
        outPacket.ciphertext = combined.mid(12);
        return true;
    }
};

// ==================== КЛАСС СЕТЕВОГО ПРОТОКОЛА ====================

/**
 * @brief Класс RPPMessageProtocol отвечает за форматирование данных
 * согласно спецификации протокола RPP (RUPIE Peer Protocol).
 * 
 * Он НЕ занимается самим шифрованием (это делает EncryptionManager),
 * но он знает, как правильно упаковать байты для сети, как сформировать AAD
 * (Additional Authenticated Data) и как парсить JSON-ответы сервера.
 */
class RPPMessageProtocol
{
public:
    // ==================== ФОРМИРОВАНИЕ AAD ====================
    /**
     * @brief Генерация AAD для ChaCha20-Poly1305.
     * AAD не шифруется, но подписывается тегом аутентичности.
     * Это гарантирует, что злоумышленник не сможет подменить метаданные (sender, timestamp).
     */
    static QByteArray generateAAD(const QString& sender,
                                  const QString& recipient,
                                  const QDateTime& timestamp);

    // ==================== УПАКОВКА И РАСПАКОВКА ПАКЕТОВ ====================
    /**
     * @brief Подготовка сырых байт для отправки по сети (Base64).
     * Сервер ожидает encrypted_packet в виде Base64-строки.
     */
    static QString encodePacketForNetwork(const RPPCryptoPacket& packet);

    /**
     * @brief Декодирование полученного из сети Base64-пакета.
     */
    static bool decodePacketFromNetwork(const QString& base64Packet,
                                        RPPCryptoPacket& outPacket);

    // ==================== РАБОТА С JSON (СЕТЕВОЙ СЛОЙ) ====================
    /**
     * @brief Формирует JSON-запрос для отправки зашифрованного сообщения на сервер.
     */
    static QJsonObject buildSendRequestPayload(const QString& sessionId,
                                               const RPPMessageMetadata& meta,
                                               const QString& encryptedPacketBase64);

    /**
     * @brief Парсит JSON-объект нового сообщения, полученного от сервера.
     * Извлекает метаданные и Base64-строку с шифротекстом.
     */
    static bool parseReceivedMessagePayload(const QJsonObject& msgJson,
                                            RPPMessageMetadata& outMeta,
                                            QString& outEncryptedPacketBase64);

    // ==================== УТИЛИТЫ ВРЕМЕНИ ====================
    /// Преобразование QDateTime в ISO-строку (формат сервера)
    static QString dateTimeToIsoString(const QDateTime& dt);
    
    /// Парсинг ISO-строки от сервера в QDateTime
    static QDateTime isoStringToDateTime(const QString& isoStr);
};