#pragma once

#include <QByteArray>
#include <QString>

/**
 * @brief Класс CryptoUtils предоставляет набор статических методов для 
 * низкоуровневых криптографических операций и утилит безопасности.
 * 
 * Этот класс служит "фундаментом" для всех криптографических модулей.
 * Он инкапсулирует работу с libsodium и Qt Cryptographic API, предоставляя
 * безопасные и удобные методы для генерации случайности, хэширования, 
 * кодирования и защиты памяти.
 * 
 * Все методы являются статическими, класс не имеет состояния и не требует создания экземпляров.
 */
class CryptoUtils
{
public:
    // ==================== ГЕНЕРАЦИЯ СЛУЧАЙНЫХ ДАННЫХ (CSPRNG) ====================
    
    /**
     * @brief Генерация криптографически стойких случайных байт.
     * Использует генератор libsodium (резервный: Qt QRandomGenerator).
     * @param size Количество байт.
     */
    static QByteArray generateRandomBytes(int size);
    
    /**
     * @brief Генерация Nonce для ChaCha20-Poly1305 IETF (12 байт).
     */
    static QByteArray generateNonce12();
    
    /**
     * @brief Генерация Nonce для XSalsa20-Poly1305 / SecretBox (24 байта).
     */
    static QByteArray generateNonce24();
    
    /**
     * @brief Генерация соли для Argon2id / PBKDF2 (16 байт).
     */
    static QByteArray generateSalt16();

    // ==================== БЕЗОПАСНОСТЬ ПАМЯТИ ====================
    
    /**
     * @brief Безопасное затирание байтового массива.
     * Гарантированно перезаписывает память нулями (защита от Cold Boot атак).
     * Компилятор не может оптимизировать эту операцию.
     */
    static void secureZero(QByteArray& data);
    
    /**
     * @brief Безопасное затирание сырого указателя.
     */
    static void secureZero(void* ptr, size_t len);

    // ==================== ХЭШИРОВАНИЕ ====================
    
    /**
     * @brief Вычисление SHA-256 хэша.
     * @param data Исходные данные.
     * @return Бинарный хэш (32 байта).
     */
    static QByteArray sha256(const QByteArray& data);
    
    /**
     * @brief Вычисление SHA-256 хэша и возврат в виде Hex-строки (lowercase).
     * Идеально для генерации отпечатков ключей (Fingerprints).
     */
    static QString sha256Hex(const QByteArray& data);

    // ==================== КОДИРОВАНИЕ И ДЕКОДИРОВАНИЕ ====================
    
    /**
     * @brief Безопасное кодирование в Base64 (без переносов строк).
     */
    static QString toBase64(const QByteArray& data);
    
    /**
     * @brief Декодирование из Base64.
     */
    static QByteArray fromBase64(const QString& b64);
    
    /**
     * @brief Кодирование в Hex-строку (lowercase).
     */
    static QString toHex(const QByteArray& data);
    
    /**
     * @brief Декодирование из Hex-строки.
     */
    static QByteArray fromHex(const QString& hex);

    // ==================== ЗАЩИТА ОТ АТАК ПО ВРЕМЕНИ (TIMING ATTACKS) ====================
    
    /**
     * @brief Сравнение двух массивов байт за константное время.
     * 
     * КРИТИЧЕСКИ ВАЖНО для сравнения MAC-тегов, токенов или хэшей.
     * Обычное оператор== в C++ прерывает сравнение при первом несовпадающем байте,
     * что позволяет хакеру подобрать правильные данные, измеряя время ответа (Timing Attack).
     * Этот метод всегда сравнивает ВСЕ байты, независимо от того, где произошло несовпадение.
     * 
     * @return true если массивы идентичны.
     */
    static bool constantTimeCompare(const QByteArray& a, const QByteArray& b);
    
    /**
     * @brief Сравнение двух строк за константное время.
     */
    static bool constantTimeCompare(const QString& a, const QString& b);

    // ==================== УТИЛИТЫ ФОРМАТИРОВАНИЯ ====================
    
    /**
     * @brief Форматирование длинного Hex-ключа в читаемый вид (группы по 4 символа).
     * Пример: "a1b2c3d4..." -> "A1B2 C3D4 ..."
     */
    static QString formatFingerprint(const QString& hexFingerprint);
};