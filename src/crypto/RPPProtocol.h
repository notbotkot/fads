#pragma once

#include <QObject>
#include <QByteArray>
#include <QString>
#include <QDateTime>

// ==================== УРОВНИ ШИФРОВАНИЯ RPP ====================
// Этот enum должен быть здесь, а не в Config.h, так как он является
// частью криптографического протокола RPP и используется в MessageProtocol.h,
// KeyDerivation.h и других криптографических модулях.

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

// ==================== СТРУКТУРЫ КЛЮЧЕЙ ====================

/**
 * @brief Структура, представляющая пару криптографических ключей X25519.
 */
struct RPPKeyPair {
    QByteArray privateKey;  // 32 байта (сырые, без PEM/DER обертки)
    QByteArray publicKey;   // 32 байта
    QString fingerprint;    // SHA256 хэш от publicKey (hex string)

    bool isValid() const {
        return privateKey.size() == 32 && publicKey.size() == 32 && !fingerprint.isEmpty();
    }
};

/**
 * @brief Структура, представляющая производные ключи сессии RPP.
 * Генерируется из общего секрета (Shared Secret) с помощью HKDF.
 */
struct RPPSessionKeys {
    QByteArray encryptionKey; // 32 байта (для ChaCha20-Poly1305)
    QByteArray authKey;       // 32 байта (для дополнительной аутентификации)
    QByteArray macKey;        // 32 байта (для HMAC)
    QByteArray salt;          // 32 байта (соль, использованная при деривации)

    bool isValid() const {
        return encryptionKey.size() == 32 && authKey.size() == 32 && macKey.size() == 32;
    }
};

// ==================== КЛАСС RPPProtocol ====================

/**
 * @brief Класс RPPProtocol реализует базовые криптографические операции
 * протокола RUPIE Peer Protocol (RPP).
 *
 * Отвечает за:
 * - Генерацию и управление локальной парой ключей X25519.
 * - Вычисление отпечатков (fingerprints) ключей.
 * - Выполнение Diffie-Hellman обмена (X25519) для получения общего секрета.
 * - Деривацию сессионных ключей (HKDF-SHA256) из общего секрета.
 *
 * НЕ занимается сетью (это NetworkManager) и не сохраняет данные в БД
 * (это задача KeyManager/DatabaseManager).
 */
class RPPProtocol : public QObject
{
    Q_OBJECT

public:
    explicit RPPProtocol(QObject *parent = nullptr);
    ~RPPProtocol() override;

    // ==================== ИНИЦИАЛИЗАЦИЯ ====================

    /**
     * @brief Инициализация криптографической библиотеки (libsodium).
     * Должна быть вызвана один раз при старте приложения.
     * @return true если инициализация успешна.
     */
    bool initialize();

    // ==================== УПРАВЛЕНИЕ ЛОКАЛЬНЫМИ КЛЮЧАМИ ====================

    /**
     * @brief Генерация новой пары ключей X25519.
     * Ключи сохраняются во внутреннем состоянии класса.
     */
    RPPKeyPair generateLocalKeyPair();

    /**
     * @brief Установка локальных ключей (например, загруженных из БД).
     */
    void setLocalKeyPair(const RPPKeyPair& keyPair);

    /**
     * @brief Получение текущего локального публичного ключа.
     */
    QByteArray localPublicKey() const;

    /**
     * @brief Получение отпечатка (fingerprint) локального публичного ключа.
     */
    QString localFingerprint() const;

    /**
     * @brief Проверка, сгенерированы ли локальные ключи.
     */
    bool hasLocalKeys() const;

    // ==================== КРИПТОГРАФИЧЕСКИЕ ОПЕРАЦИИ ====================

    /**
     * @brief Вычисление отпечатка (SHA256) для публичного ключа.
     * Полностью совместимо с Python: hashlib.sha256(public_bytes).hexdigest()
     */
    static QString calculateFingerprint(const QByteArray& publicKey);

    /**
     * @brief Выполнение обмена ключами (ECDH X25519) и деривация сессионных ключей.
     *
     * Берет наш приватный ключ и публичный ключ собеседника, вычисляет Shared Secret,
     * а затем с помощью HKDF-SHA256 выводит 3 ключа (Encryption, Auth, MAC).
     *
     * @param otherPublicKey Публичный ключ собеседника (32 байта).
     * @param[out] outSessionKeys Структура, в которую будут записаны производные ключи.
     * @return true если операция прошла успешно.
     */
    bool performKeyExchange(const QByteArray& otherPublicKey, RPPSessionKeys& outSessionKeys);

    /**
     * @brief Деривация ключей из уже готового Shared Secret (использует HKDF).
     * Аналог Python-метода derive_keys().
     */
    static bool deriveSessionKeys(const QByteArray& sharedSecret,
                                  const QByteArray& salt,
                                  RPPSessionKeys& outSessionKeys);

signals:
    // ==================== СИГНАЛЫ ====================

    /// Локальные ключи были успешно сгенерированы
    void localKeysGenerated(const QString& fingerprint);

    /// Произошла критическая ошибка в криптографическом модуле
    void cryptoErrorOccurred(const QString& operation, const QString& errorMessage);

private:
    // ==================== ВНУТРЕННЕЕ СОСТОЯНИЕ ====================

    RPPKeyPair m_localKeyPair;  // Текущая пара ключей пользователя
    bool m_isInitialized;       // Флаг инициализации libsodium
};