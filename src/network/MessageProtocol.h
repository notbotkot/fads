#pragma once

#include <QByteArray>
#include <QString>
#include <QJsonObject>
#include <QDateTime>
#include <QVector>

// ==================== УРОВНИ ШИФРОВАНИЯ RPP ====================
/**
 * @brief Уровни шифрования протокола RPP (RUPIE Peer Protocol).
 * 
 * Определяет параметры деривации ключей и стойкость шифрования:
 * - COMMERCIAL: PBKDF2-HMAC-SHA256 (100k итераций) — быстрый, совместим с Python-клиентом
 * - GOVERNMENT: Argon2id INTERACTIVE — баланс скорости и стойкости
 * - MILITARY_GRADE: Argon2id MODERATE — высокая стойкость
 * - QUANTUM_IMMUNE: Argon2id SENSITIVE — максимальная защита
 */
enum class RPPEncryptionLevel {
    COMMERCIAL = 1,       ///< Быстрый PBKDF2 (100k итераций). Совместим с Python-клиентом.
    GOVERNMENT = 2,       ///< Argon2id INTERACTIVE. Баланс скорости и стойкости.
    MILITARY_GRADE = 3,   ///< Argon2id MODERATE. Высокая стойкость.
    QUANTUM_IMMUNE = 4    ///< Argon2id SENSITIVE. Максимальная защита.
};

/**
 * @brief Преобразование уровня шифрования в строковое представление.
 * @param level Уровень шифрования.
 * @return Строковое название уровня.
 */
inline QString encryptionLevelToString(RPPEncryptionLevel level)
{
    switch (level) {
    case RPPEncryptionLevel::COMMERCIAL:    return QStringLiteral("COMMERCIAL");
    case RPPEncryptionLevel::GOVERNMENT:    return QStringLiteral("GOVERNMENT");
    case RPPEncryptionLevel::MILITARY_GRADE: return QStringLiteral("MILITARY_GRADE");
    case RPPEncryptionLevel::QUANTUM_IMMUNE: return QStringLiteral("QUANTUM_IMMUNE");
    }
    return QStringLiteral("UNKNOWN");
}

/**
 * @brief Преобразование строки в уровень шифрования.
 * @param str Строковое название уровня.
 * @return Уровень шифрования.
 */
inline RPPEncryptionLevel stringToEncryptionLevel(const QString& str)
{
    if (str == QStringLiteral("COMMERCIAL"))     return RPPEncryptionLevel::COMMERCIAL;
    if (str == QStringLiteral("GOVERNMENT"))     return RPPEncryptionLevel::GOVERNMENT;
    if (str == QStringLiteral("MILITARY_GRADE")) return RPPEncryptionLevel::MILITARY_GRADE;
    if (str == QStringLiteral("QUANTUM_IMMUNE")) return RPPEncryptionLevel::QUANTUM_IMMUNE;
    return RPPEncryptionLevel::GOVERNMENT; // Значение по умолчанию
}

// ==================== СТРУКТУРЫ ДАННЫХ ====================

/**
 * @brief Структура, описывающая метаданные RPP-сообщения.
 * Используется как для отправки, так и для приема.
 */
struct RPPMessageMetadata {
    QString sender;
    QString recipient;
    QDateTime timestamp;
    int protocolVersion = 4;
    RPPEncryptionLevel encryptionLevel = RPPEncryptionLevel::QUANTUM_IMMUNE;
    QString senderFingerprint;
    QString recipientFingerprint;
    QString messageId; // Присваивается сервером при успешной отправке
};

/**
 * @brief Структура, представляющая "сырой" криптографический пакет.
 * Состоит из Nonce и зашифрованного текста (Ciphertext).
 */
struct RPPCryptoPacket {
    QByteArray nonce;       // 12 байт для ChaCha20-Poly1305
    QByteArray ciphertext;  // Зашифрованные данные + Auth Tag (16 байт)

    /// Объединяет nonce и ciphertext в один байтовый массив (для отправки по сети)
    QByteArray toCombinedPacket() const {
        return nonce + ciphertext;
    }

    /// Разбирает объединенный пакет на nonce и ciphertext
    static bool fromCombinedPacket(const QByteArray& combined, RPPCryptoPacket& outPacket) {
        if (combined.size() < 12) return false; // Минимум 12 байт на nonce
        outPacket.nonce = combined.left(12);
        outPacket.ciphertext = combined.mid(12);
        return true;
    }
};

// ==================== КЛАСС ПРОТОКОЛА ====================

/**
 * @brief Класс RPPMessageProtocol отвечает за форматирование данных
 * согласно спецификации протокола RPP (RUPIE Peer Protocol).
 *
 * Он не занимается самим шифрованием (это делает EncryptionManager),
 * но он знает, как правильно упаковать байты для сети, как сформировать AAD
 * и как парсить JSON-ответы сервера.
 */
class RPPMessageProtocol
{
public:
    // ==================== ФОРМИРОВАНИЕ AAD (Additional Authenticated Data) ====================

    /**
     * @brief Генерация AAD для ChaCha20-Poly1305.
     * ИСПРАВЛЕНИЕ ОТНОСИТЕЛЬНО PYTHON: Мы используем единый формат (ISO Date),
     * чтобы AAD при шифровании и расшифровании гарантированно совпадал.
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
     * Этот JSON передается в NetworkManager::sendRequest().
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