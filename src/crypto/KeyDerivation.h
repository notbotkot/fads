#pragma once

#include <QByteArray>
#include <QString>

// Включаем заголовок, где определен enum RPPEncryptionLevel.
// Обычно это RPPProtocol.h или Config.h. 
// Если у вас enum находится в Config.h, замените строку ниже на #include "core/Config.h"
#include "crypto/RPPProtocol.h"

/**
 * @brief Структура, описывающая параметры алгоритма деривации ключей (KDF).
 * Используется для адаптации криптостойкости под выбранный уровень RPP.
 */
struct KdfParameters {
    enum Algorithm {
        PBKDF2_SHA256,  ///< Быстрый, совместимый с Python-профилем
        ARGON2ID        ///< Самый современный, стойкий к GPU/ASIC атакам
    };

    Algorithm algorithm;
    quint32 iterations;     ///< Количество итераций (для PBKDF2)
    quint64 opsLimit;       ///< Лимит операций (для Argon2id, из libsodium)
    quint64 memLimit;       ///< Лимит памяти в байтах (для Argon2id, из libsodium)
    quint32 keyLength;      ///< Длина выходного ключа в байтах (обычно 32)
};

/**
 * @brief Класс KeyDerivation предоставляет статические методы для криптографической
 * деривации ключей из паролей и сырых материалов (IKM).
 *
 * Ключевая особенность: автоматическая адаптация параметров (итерации, память)
 * в зависимости от выбранного уровня шифрования RPP (RPPEncryptionLevel).
 *
 * Использует libsodium (Argon2id, HKDF) и нативные функции Qt6 (PBKDF2).
 */
class KeyDerivation
{
public:
    // ==================== НАСТРОЙКИ УРОВНЕЙ RPP ====================

    /**
     * @brief Получение параметров KDF для конкретного уровня шифрования RPP.
     *
     * COMMERCIAL: PBKDF2 (100k итераций) - быстро, базовая защита.
     * GOVERNMENT: Argon2id (INTERACTIVE) - баланс скорости и стойкости.
     * MILITARY_GRADE: Argon2id (MODERATE) - высокая стойкость, требует больше ресурсов.
     * QUANTUM_IMMUNE: Argon2id (SENSITIVE) - максимальная защита, долгое вычисление.
     */
    static KdfParameters getParametersForLevel(RPPEncryptionLevel level);

    // ==================== ДЕРИВАЦИЯ ИЗ ПАРОЛЯ (PASSWORD-BASED) ====================

    /**
     * @brief Универсальный метод деривации мастер-ключа из пароля.
     * Автоматически выбирает алгоритм (PBKDF2 или Argon2id) на основе уровня RPP.
     *
     * @param password Пароль пользователя.
     * @param salt Соль (должна быть уникальной для каждого пользователя).
     * @param level Текущий уровень шифрования RPP.
     * @return Байты мастер-ключа (обычно 32 байта).
     */
    static QByteArray deriveMasterKey(const QString& password,
                                      const QByteArray& salt,
                                      RPPEncryptionLevel level);

    /**
     * @brief Явная деривация через PBKDF2-HMAC-SHA256.
     * Используется для обратной совместимости с Python-клиентом (ProfileManager).
     */
    static QByteArray derivePBKDF2(const QString& password,
                                   const QByteArray& salt,
                                   quint32 iterations = 100000,
                                   quint32 keyLength = 32);

    /**
     * @brief Явная деривация через Argon2id (через libsodium).
     * Рекомендуется для всех новых профилей и высоких уровней защиты.
     */
    static QByteArray deriveArgon2id(const QString& password,
                                     const QByteArray& salt,
                                     quint64 opsLimit,
                                     quint64 memLimit,
                                     quint32 keyLength = 32);

    // ==================== ДЕРИВАЦИЯ ИЗ СЫРОГО МАТЕРИАЛА (HKDF) ====================

    /**
     * @brief Стандартная деривация HKDF-SHA256 (RFC 5869).
     * Используется для вывода сессионных ключей RPP из Shared Secret (X25519).
     *
     * @param ikm Input Key Material (например, Shared Secret).
     * @param salt Соль (если пусто, используется строка из нулей).
     * @param info Контекстная информация (например, "rpp_key_derivation").
     * @param outputLength Желаемая длина выходного ключа.
     * @return Байты производного ключа.
     */
    static QByteArray deriveHKDF(const QByteArray& ikm,
                                 const QByteArray& salt,
                                 const QByteArray& info,
                                 quint32 outputLength);

    // ==================== УТИЛИТЫ ====================

    /**
     * @brief Генерация криптографически стойкой случайной соли.
     * Использует генератор случайных чисел libsodium.
     *
     * @param length Длина соли в байтах (по умолчанию 32 байта / 256 бит).
     */
    static QByteArray generateSalt(quint32 length = 32);

    /**
     * @brief Быстрое хэширование пароля (без соли, только для проверки целостности).
     * НЕ использовать для хранения паролей!
     */
    static QByteArray quickHash(const QString& data);
};