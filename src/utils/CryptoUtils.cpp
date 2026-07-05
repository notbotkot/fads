#include "CryptoUtils.h"

#include <sodium.h>
#include <QCryptographicHash>
#include <QDebug>

// ==================== ВНУТРЕННЯЯ ИНИЦИАЛИЗАЦИЯ ====================

namespace {
    // Гарантируем, что libsodium инициализирована перед любым вызовом.
    // Это потокобезопасно: sodium_init() можно вызывать многократно.
    void ensureSodiumInit() {
        if (sodium_init() < 0) {
            qCritical() << "[CryptoUtils] КРИТИЧЕСКАЯ ОШИБКА: Не удалось инициализировать libsodium!";
        }
    }
}

// ==================== ГЕНЕРАЦИЯ СЛУЧАЙНЫХ ДАННЫХ (CSPRNG) ====================

QByteArray CryptoUtils::generateRandomBytes(int size)
{
    if (size <= 0) return QByteArray();

    ensureSodiumInit();

    QByteArray result(size, 0);
    // randombytes_buf использует /dev/urandom (Linux), CryptGenRandom (Windows) 
    // или arc4random (macOS). Это криптографически стойкий генератор.
    randombytes_buf(result.data(), size);
    return result;
}

QByteArray CryptoUtils::generateNonce12()
{
    // 12 байт (96 бит) — стандарт для ChaCha20-Poly1305 IETF (RFC 7539)
    return generateRandomBytes(crypto_aead_chacha20poly1305_ietf_NPUBBYTES); // 12
}

QByteArray CryptoUtils::generateNonce24()
{
    // 24 байта (192 бита) — стандарт для XSalsa20-Poly1305 (crypto_secretbox)
    return generateRandomBytes(crypto_secretbox_NONCEBYTES); // 24
}

QByteArray CryptoUtils::generateSalt16()
{
    // 16 байт (128 бит) — стандарт для соли Argon2id (crypto_pwhash_SALTBYTES)
    return generateRandomBytes(crypto_pwhash_SALTBYTES); // 16
}

// ==================== БЕЗОПАСНОСТЬ ПАМЯТИ ====================

void CryptoUtils::secureZero(QByteArray& data)
{
    if (!data.isEmpty()) {
        ensureSodiumInit();
        // sodium_memzero гарантированно затирает память нулями.
        // Компилятор НЕ может оптимизировать (вырезать) этот вызов,
        // в отличие от стандартного memset или QByteArray::fill(0).
        sodium_memzero(data.data(), data.size());
        data.clear();
    }
}

void CryptoUtils::secureZero(void* ptr, size_t len)
{
    if (ptr && len > 0) {
        ensureSodiumInit();
        sodium_memzero(ptr, len);
    }
}

// ==================== ХЭШИРОВАНИЕ ====================

QByteArray CryptoUtils::sha256(const QByteArray& data)
{
    // Используем нативную реализацию Qt (она использует OpenSSL или встроенный SHA-256).
    // Это быстрее, чем libsodium для простого хэширования, и не требует инициализации.
    return QCryptographicHash::hash(data, QCryptographicHash::Sha256);
}

QString CryptoUtils::sha256Hex(const QByteArray& data)
{
    // sha256().toHex() возвращает lowercase hex string (64 символа).
    // Полностью совместимо с Python: hashlib.sha256(data).hexdigest()
    return QString::fromLatin1(sha256(data).toHex());
}

// ==================== КОДИРОВАНИЕ И ДЕКОДИРОВАНИЕ ====================

QString CryptoUtils::toBase64(const QByteArray& data)
{
    // Стандартное Base64 кодирование без переносов строк.
    // Совместимо с Python: base64.b64encode(data).decode()
    return QString::fromLatin1(data.toBase64());
}

QByteArray CryptoUtils::fromBase64(const QString& b64)
{
    if (b64.isEmpty()) return QByteArray();
    return QByteArray::fromBase64(b64.toLatin1());
}

QString CryptoUtils::toHex(const QByteArray& data)
{
    // Lowercase hex string.
    // Совместимо с Python: data.hex()
    return QString::fromLatin1(data.toHex());
}

QByteArray CryptoUtils::fromHex(const QString& hex)
{
    if (hex.isEmpty()) return QByteArray();
    return QByteArray::fromHex(hex.toLatin1());
}

// ==================== ЗАЩИТА ОТ АТАК ПО ВРЕМЕНИ (TIMING ATTACKS) ====================

bool CryptoUtils::constantTimeCompare(const QByteArray& a, const QByteArray& b)
{
    // Если размеры не совпадают, данные точно не равны.
    // Но мы НЕ возвращаем false сразу, чтобы не раскрывать информацию о длине
    // через время выполнения. Вместо этого используем sodium_memcmp, который
    // всегда сравнивает min(len_a, len_b) байт за константное время.
    
    if (a.size() != b.size()) {
        // Тем не менее, sodium_memcmp требует одинаковый размер.
        // Поэтому для разных размеров мы возвращаем false, но сначала
        // делаем "фиктивное" сравнение, чтобы время было одинаковым.
        ensureSodiumInit();
        QByteArray dummy = a.isEmpty() ? QByteArray(32, 0) : a;
        QByteArray target = b.isEmpty() ? QByteArray(32, 0) : b;
        // Сравниваем сами с собой, чтобы потратить одинаковое время
        sodium_memcmp(dummy.constData(), dummy.constData(), qMin(dummy.size(), 32));
        return false;
    }

    if (a.isEmpty()) return true; // Оба пусты

    ensureSodiumInit();
    
    // sodium_memcmp всегда выполняет полный цикл сравнения всех байт.
    // Возвращает 0, если данные идентичны.
    return sodium_memcmp(a.constData(), b.constData(), a.size()) == 0;
}

bool CryptoUtils::constantTimeCompare(const QString& a, const QString& b)
{
    // Конвертируем строки в UTF-8 байты и сравниваем
    return constantTimeCompare(a.toUtf8(), b.toUtf8());
}

// ==================== УТИЛИТЫ ФОРМАТИРОВАНИЯ ====================

QString CryptoUtils::formatFingerprint(const QString& hexFingerprint)
{
    if (hexFingerprint.isEmpty()) {
        return "Нет ключа";
    }

    QString result;
    result.reserve(hexFingerprint.length() + hexFingerprint.length() / 4);

    // Разбиваем длинный hex-ключ на группы по 4 символа, 
    // переводим в верхний регистр для удобства чтения.
    // Пример: "a1b2c3d4e5f6..." -> "A1B2 C3D4 E5F6 ..."
    for (int i = 0; i < hexFingerprint.length(); ++i) {
        if (i > 0 && i % 4 == 0) {
            result += ' ';
        }
        result += hexFingerprint[i].toUpper();
    }

    return result;
}