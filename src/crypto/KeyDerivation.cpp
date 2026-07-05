#include "KeyDerivation.h"

#include <sodium.h>
#include <QCryptographicHash>
#include <QRandomGenerator>
#include <QDebug>

// ==================== ВНУТРЕННЯЯ РЕАЛИЗАЦИЯ HKDF-SHA256 (RFC 5869) ====================
// Мы выносим это в анонимное пространство имен, чтобы использовать и здесь,
// и в RPPProtocol, гарантируя 100% совместимость с Python cryptography.HKDF.

namespace {

// HKDF-Extract: PRK = HMAC-SHA256(salt, IKM)
QByteArray hkdf_extract(const QByteArray& salt, const QByteArray& ikm)
{
    QByteArray prk(crypto_auth_hmacsha256_BYTES, 0);
    QByteArray actualSalt = salt;
    if (actualSalt.isEmpty()) {
        actualSalt.fill(0, crypto_hash_sha256_BYTES);
    }
    crypto_auth_hmacsha256(
        reinterpret_cast<unsigned char*>(prk.data()),
        reinterpret_cast<const unsigned char*>(ikm.data()), ikm.size(),
        reinterpret_cast<const unsigned char*>(actualSalt.data())
    );
    return prk;
}

// HKDF-Expand: OKM = T(1) | T(2) | ...
QByteArray hkdf_expand(const QByteArray& prk, const QByteArray& info, size_t length)
{
    size_t hash_len = crypto_auth_hmacsha256_BYTES; // 32 байта
    size_t n = (length + hash_len - 1) / hash_len;
    if (n > 255) return QByteArray();

    QByteArray okm;
    QByteArray t_prev;
    for (size_t i = 1; i <= n; ++i) {
        QByteArray t_input = t_prev + info + QByteArray(1, static_cast<char>(i));
        QByteArray t_curr(crypto_auth_hmacsha256_BYTES, 0);
        crypto_auth_hmacsha256(
            reinterpret_cast<unsigned char*>(t_curr.data()),
            reinterpret_cast<const unsigned char*>(t_input.data()), t_input.size(),
            reinterpret_cast<const unsigned char*>(prk.data())
        );
        okm.append(t_curr);
        t_prev = t_curr;
    }
    return okm.left(static_cast<int>(length));
}

// Ручная реализация PBKDF2-HMAC-SHA256
// Qt 6 не предоставляет QCryptographicHash::pbkdf2, поэтому реализуем сами
QByteArray pbkdf2_hmac_sha256(const QByteArray& password, const QByteArray& salt,
                               quint32 iterations, quint32 keyLength)
{
    if (iterations == 0 || keyLength == 0) {
        return QByteArray();
    }

    // Вычисляем количество блоков (каждый блок = 32 байта для SHA256)
    quint32 hashLen = 32; // SHA256 = 32 байта
    quint32 blocks = (keyLength + hashLen - 1) / hashLen;

    QByteArray derivedKey;
    derivedKey.reserve(static_cast<int>(keyLength));

    for (quint32 block = 1; block <= blocks; ++block) {
        // U_1 = HMAC(password, salt || INT_32_BE(block))
        QByteArray saltWithBlock = salt;
        saltWithBlock.append(static_cast<char>((block >> 24) & 0xFF));
        saltWithBlock.append(static_cast<char>((block >> 16) & 0xFF));
        saltWithBlock.append(static_cast<char>((block >> 8) & 0xFF));
        saltWithBlock.append(static_cast<char>(block & 0xFF));

        // Первый HMAC должен использовать password как ключ
        // Но QCryptographicHash::hash не поддерживает HMAC напрямую
        // Используем libsodium для HMAC
        QByteArray key(password);
        QByteArray mac(crypto_auth_hmacsha256_BYTES, 0);
        crypto_auth_hmacsha256(
            reinterpret_cast<unsigned char*>(mac.data()),
            reinterpret_cast<const unsigned char*>(saltWithBlock.data()), saltWithBlock.size(),
            reinterpret_cast<const unsigned char*>(key.data())
        );
        QByteArray u = mac;
        QByteArray t = u;

        // U_2 ... U_iterations
        for (quint32 i = 1; i < iterations; ++i) {
            crypto_auth_hmacsha256(
                reinterpret_cast<unsigned char*>(mac.data()),
                reinterpret_cast<const unsigned char*>(u.data()), u.size(),
                reinterpret_cast<const unsigned char*>(key.data())
            );
            u = mac;

            // T = T XOR U_i
            for (int j = 0; j < t.size() && j < u.size(); ++j) {
                t[j] = t[j] ^ u[j];
            }
        }

        derivedKey.append(t);
    }

    return derivedKey.left(static_cast<int>(keyLength));
}

} // namespace

// ==================== НАСТРОЙКИ УРОВНЕЙ RPP ====================

KdfParameters KeyDerivation::getParametersForLevel(RPPEncryptionLevel level)
{
    KdfParameters params;
    params.keyLength = 32; // Стандартная длина ключа 256 бит

    switch (level) {
    case RPPEncryptionLevel::COMMERCIAL:
        // Быстрый PBKDF2. Совместим с Python-клиентом (ProfileManager).
        params.algorithm = KdfParameters::PBKDF2_SHA256;
        params.iterations = 100000;
        params.opsLimit = 0;
        params.memLimit = 0;
        break;

    case RPPEncryptionLevel::GOVERNMENT:
        // Argon2id INTERACTIVE. Баланс скорости и стойкости.
        params.algorithm = KdfParameters::ARGON2ID;
        params.iterations = 0;
        params.opsLimit = crypto_pwhash_OPSLIMIT_INTERACTIVE;
        params.memLimit = crypto_pwhash_MEMLIMIT_INTERACTIVE;
        break;

    case RPPEncryptionLevel::MILITARY_GRADE:
        // Argon2id MODERATE. Высокая стойкость, требует больше ресурсов.
        params.algorithm = KdfParameters::ARGON2ID;
        params.iterations = 0;
        params.opsLimit = crypto_pwhash_OPSLIMIT_MODERATE;
        params.memLimit = crypto_pwhash_MEMLIMIT_MODERATE;
        break;

    case RPPEncryptionLevel::QUANTUM_IMMUNE:
        // Argon2id SENSITIVE. Максимальная защита, долгое вычисление.
        params.algorithm = KdfParameters::ARGON2ID;
        params.iterations = 0;
        params.opsLimit = crypto_pwhash_OPSLIMIT_SENSITIVE;
        params.memLimit = crypto_pwhash_MEMLIMIT_SENSITIVE;
        break;

    default:
        // Fallback на GOVERNMENT
        params.algorithm = KdfParameters::ARGON2ID;
        params.opsLimit = crypto_pwhash_OPSLIMIT_INTERACTIVE;
        params.memLimit = crypto_pwhash_MEMLIMIT_INTERACTIVE;
        break;
    }

    return params;
}

// ==================== ДЕРИВАЦИЯ ИЗ ПАРОЛЯ (PASSWORD-BASED) ====================

QByteArray KeyDerivation::deriveMasterKey(const QString& password,
                                          const QByteArray& salt,
                                          RPPEncryptionLevel level)
{
    KdfParameters params = getParametersForLevel(level);

    if (params.algorithm == KdfParameters::PBKDF2_SHA256) {
        return derivePBKDF2(password, salt, params.iterations, params.keyLength);
    }
    else if (params.algorithm == KdfParameters::ARGON2ID) {
        return deriveArgon2id(password, salt, params.opsLimit, params.memLimit, params.keyLength);
    }

    return QByteArray();
}

QByteArray KeyDerivation::derivePBKDF2(const QString& password,
                                       const QByteArray& salt,
                                       quint32 iterations,
                                       quint32 keyLength)
{
    // Используем нашу ручную реализацию PBKDF2-HMAC-SHA256
    // Qt 6 не предоставляет QCryptographicHash::pbkdf2
    QByteArray pwdUtf8 = password.toUtf8();

    QByteArray key = pbkdf2_hmac_sha256(pwdUtf8, salt, iterations, keyLength);

    if (key.isEmpty()) {
        qCritical() << "[KeyDerivation] Ошибка деривации PBKDF2!";
    }

    return key;
}

QByteArray KeyDerivation::deriveArgon2id(const QString& password,
                                         const QByteArray& salt,
                                         quint64 opsLimit,
                                         quint64 memLimit,
                                         quint32 keyLength)
{
    if (sodium_init() < 0) {
        qCritical() << "[KeyDerivation] libsodium не инициализирована!";
        return QByteArray();
    }

    QByteArray masterKey(static_cast<int>(keyLength), 0);
    QByteArray pwdUtf8 = password.toUtf8();
    QByteArray actualSalt = salt;

    // Argon2id требует соль размером ровно crypto_pwhash_SALTBYTES (16 байт).
    // Если соль меньше или больше, хэшируем её до нужного размера.
    if (actualSalt.size() != static_cast<int>(crypto_pwhash_SALTBYTES)) {
        actualSalt = QCryptographicHash::hash(salt, QCryptographicHash::Sha256);
        actualSalt.resize(static_cast<int>(crypto_pwhash_SALTBYTES));
    }

    // Вызов libsodium для Argon2id
    int result = crypto_pwhash(
        reinterpret_cast<unsigned char*>(masterKey.data()),
        static_cast<unsigned long long>(masterKey.size()),
        pwdUtf8.constData(), static_cast<unsigned long long>(pwdUtf8.size()),
        reinterpret_cast<const unsigned char*>(actualSalt.constData()),
        static_cast<unsigned long long>(opsLimit),
        static_cast<unsigned long long>(memLimit),
        crypto_pwhash_ALG_ARGON2ID13
    );

    if (result != 0) {
        // result != 0 обычно означает, что не хватило памяти (OOM)
        qCritical() << "[KeyDerivation] Ошибка Argon2id (возможно, не хватает памяти для memLimit:"
                    << memLimit << "байт)";
        return QByteArray();
    }

    return masterKey;
}

// ==================== ДЕРИВАЦИЯ ИЗ СЫРОГО МАТЕРИАЛА (HKDF) ====================

QByteArray KeyDerivation::deriveHKDF(const QByteArray& ikm,
                                     const QByteArray& salt,
                                     const QByteArray& info,
                                     quint32 outputLength)
{
    // Используем нашу ручную реализацию HKDF-SHA256,
    // чтобы обойти ограничение libsodium (info <= 8 байт) и обеспечить
    // 100% совместимость с Python cryptography.HKDF.
    QByteArray prk = hkdf_extract(salt, ikm);
    QByteArray okm = hkdf_expand(prk, info, static_cast<size_t>(outputLength));

    // Затираем промежуточный ключ (PRK) из памяти
    if (!prk.isEmpty()) {
        sodium_memzero(prk.data(), static_cast<size_t>(prk.size()));
    }

    return okm;
}

// ==================== УТИЛИТЫ ====================

QByteArray KeyDerivation::generateSalt(quint32 length)
{
    if (sodium_init() < 0) {
        qWarning() << "[KeyDerivation] libsodium не инициализирована, используем Qt random.";
        // Fallback на Qt, если libsodium вдруг не загрузилась
        QByteArray fallback(static_cast<int>(length), 0);
        for (quint32 i = 0; i < length; ++i) {
            fallback[static_cast<int>(i)] = static_cast<char>(QRandomGenerator::global()->generate() & 0xFF);
        }
        return fallback;
    }

    QByteArray salt(static_cast<int>(length), 0);
    // Используем криптографически стойкий генератор libsodium
    randombytes_buf(salt.data(), static_cast<size_t>(length));
    return salt;
}

QByteArray KeyDerivation::quickHash(const QString& data)
{
    // Быстрое хэширование SHA256 (без соли, без итераций).
    // Используется только для проверки целостности или генерации ID,
    // НЕ для хранения паролей!
    return QCryptographicHash::hash(data.toUtf8(), QCryptographicHash::Sha256);
}