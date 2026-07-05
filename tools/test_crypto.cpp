/**
 * @file test_crypto.cpp
 * @brief Комплексное тестирование криптографических модулей RUPIE Messenger
 * 
 * Тестирует:
 * - CryptoUtils (генерация случайности, хэширование, кодирование)
 * - KeyDerivation (Argon2id, PBKDF2)
 * - RPPProtocol (X25519, обмен ключами)
 * - EncryptionManager (ChaCha20-Poly1305)
 * - ProfileManager (шифрование профиля)
 * 
 * Использование:
 *   g++ -std=c++17 test_crypto.cpp -o test_crypto \
 *       -I../src -I/usr/include/qt6 -I/usr/include/qt6/QtCore \
 *       -lQt6Core -lsodium
 *   ./test_crypto
 */

#include <QCoreApplication>
#include <QDebug>
#include <QByteArray>
#include <QString>
#include <QDateTime>
#include <iostream>

#include "utils/CryptoUtils.h"
#include "crypto/KeyDerivation.h"
#include "crypto/RPPProtocol.h"
#include "crypto/EncryptionManager.h"
#include "auth/ProfileManager.h"

// ==================== МАКРОСЫ ДЛЯ ТЕСТИРОВАНИЯ ====================

#define TEST_SECTION(name) \
    std::cout << "\n========================================\n"; \
    std::cout << "ТЕСТ: " << name << "\n"; \
    std::cout << "========================================\n";

#define TEST_ASSERT(condition, message) \
    do { \
        if (!(condition)) { \
            std::cerr << "✗ ПРОВАЛ: " << message << "\n"; \
            std::cerr << "  Файл: " << __FILE__ << ":" << __LINE__ << "\n"; \
            return false; \
        } else { \
            std::cout << "✓ " << message << "\n"; \
        } \
    } while(0)

#define TEST_ASSERT_EQUAL(expected, actual, message) \
    do { \
        if ((expected) != (actual)) { \
            std::cerr << "✗ ПРОВАЛ: " << message << "\n"; \
            std::cerr << "  Ожидалось: " << (expected) << "\n"; \
            std::cerr << "  Получено:  " << (actual) << "\n"; \
            std::cerr << "  Файл: " << __FILE__ << ":" << __LINE__ << "\n"; \
            return false; \
        } else { \
            std::cout << "✓ " << message << "\n"; \
        } \
    } while(0)

// ==================== ТЕСТЫ CryptoUtils ====================

bool testCryptoUtils()
{
    TEST_SECTION("CryptoUtils");
    
    // Тест 1: Генерация случайных байт
    QByteArray random16 = CryptoUtils::generateRandomBytes(16);
    TEST_ASSERT(random16.size() == 16, "Генерация 16 случайных байт");
    TEST_ASSERT(!random16.isEmpty(), "Случайные байты не пусты");
    
    // Проверяем, что два вызова дают разные результаты
    QByteArray random16_2 = CryptoUtils::generateRandomBytes(16);
    TEST_ASSERT(random16 != random16_2, "Два вызова генератора дают разные результаты");
    
    // Тест 2: Генерация Nonce
    QByteArray nonce12 = CryptoUtils::generateNonce12();
    TEST_ASSERT(nonce12.size() == 12, "Nonce12 имеет размер 12 байт");
    
    QByteArray nonce24 = CryptoUtils::generateNonce24();
    TEST_ASSERT(nonce24.size() == 24, "Nonce24 имеет размер 24 байта");
    
    // Тест 3: Генерация соли
    QByteArray salt16 = CryptoUtils::generateSalt16();
    TEST_ASSERT(salt16.size() == 16, "Salt16 имеет размер 16 байт");
    
    // Тест 4: SHA-256 хэширование
    QByteArray testData = "Hello, RUPIE!";
    QByteArray hash = CryptoUtils::sha256(testData);
    TEST_ASSERT(hash.size() == 32, "SHA-256 хэш имеет размер 32 байта");
    
    QString hashHex = CryptoUtils::sha256Hex(testData);
    TEST_ASSERT(hashHex.size() == 64, "SHA-256 hex строка имеет 64 символа");
    TEST_ASSERT(hashHex == hash.toHex(), "Hex строка соответствует бинарному хэшу");
    
    // Тест 5: Base64 кодирование/декодирование
    QByteArray originalData = "Test data for Base64 encoding";
    QString base64 = CryptoUtils::toBase64(originalData);
    QByteArray decoded = CryptoUtils::fromBase64(base64);
    TEST_ASSERT_EQUAL(originalData, decoded, "Base64 кодирование/декодирование");
    
    // Тест 6: Hex кодирование/декодирование
    QByteArray hexData = QByteArray::fromHex("deadbeef");
    QString hexStr = CryptoUtils::toHex(hexData);
    QByteArray decodedHex = CryptoUtils::fromHex(hexStr);
    TEST_ASSERT_EQUAL(hexData, decodedHex, "Hex кодирование/декодирование");
    
    // Тест 7: Константное сравнение
    QByteArray a = "secret123";
    QByteArray b = "secret123";
    QByteArray c = "secret456";
    
    TEST_ASSERT(CryptoUtils::constantTimeCompare(a, b), "Одинаковые данные равны");
    TEST_ASSERT(!CryptoUtils::constantTimeCompare(a, c), "Разные данные не равны");
    TEST_ASSERT(!CryptoUtils::constantTimeCompare(a, QByteArray()), "Пустые данные не равны непустым");
    
    // Тест 8: Форматирование отпечатка
    QString longHex = "a1b2c3d4e5f6789012345678901234567890abcdef1234567890abcdef123456";
    QString formatted = CryptoUtils::formatFingerprint(longHex);
    TEST_ASSERT(formatted.contains(" "), "Форматированный отпечаток содержит пробелы");
    TEST_ASSERT(formatted.length() > longHex.length(), "Форматированный отпечаток длиннее исходного");
    
    std::cout << "\n✓ Все тесты CryptoUtils пройдены!\n";
    return true;
}

// ==================== ТЕСТЫ KeyDerivation ====================

bool testKeyDerivation()
{
    TEST_SECTION("KeyDerivation");
    
    KeyDerivation kd;
    
    // Тест 1: Argon2id деривация
    QString password = "test_password_123";
    QByteArray salt = CryptoUtils::generateSalt16();
    
    QByteArray key = kd.deriveKeyArgon2id(password, salt, KeyDerivation::LevelGovernment);
    TEST_ASSERT(key.size() == 32, "Argon2id ключ имеет размер 32 байта");
    TEST_ASSERT(!key.isEmpty(), "Argon2id ключ не пуст");
    
    // Проверяем детерминированность (одинаковые входные данные = одинаковый ключ)
    QByteArray key2 = kd.deriveKeyArgon2id(password, salt, KeyDerivation::LevelGovernment);
    TEST_ASSERT(key == key2, "Argon2id детерминирован (одинаковые входы = одинаковый выход)");
    
    // Тест 2: Разные пароли дают разные ключи
    QByteArray key3 = kd.deriveKeyArgon2id("different_password", salt, KeyDerivation::LevelGovernment);
    TEST_ASSERT(key != key3, "Разные пароли дают разные ключи");
    
    // Тест 3: Разные соли дают разные ключи
    QByteArray salt2 = CryptoUtils::generateSalt16();
    QByteArray key4 = kd.deriveKeyArgon2id(password, salt2, KeyDerivation::LevelGovernment);
    TEST_ASSERT(key != key4, "Разные соли дают разные ключи");
    
    // Тест 4: Разные уровни дают разные ключи
    QByteArray keyCommercial = kd.deriveKeyArgon2id(password, salt, KeyDerivation::LevelCommercial);
    QByteArray keyMilitary = kd.deriveKeyArgon2id(password, salt, KeyDerivation::LevelMilitary);
    QByteArray keyQuantum = kd.deriveKeyArgon2id(password, salt, KeyDerivation::LevelQuantumImmune);
    
    TEST_ASSERT(keyCommercial != keyMilitary, "Разные уровни дают разные ключи (Commercial != Military)");
    TEST_ASSERT(keyMilitary != keyQuantum, "Разные уровни дают разные ключи (Military != Quantum)");
    
    // Тест 5: PBKDF2 деривация (для совместимости)
    QByteArray pbkdf2Key = kd.deriveKeyPBKDF2(password, salt, 100000);
    TEST_ASSERT(pbkdf2Key.size() == 32, "PBKDF2 ключ имеет размер 32 байта");
    TEST_ASSERT(!pbkdf2Key.isEmpty(), "PBKDF2 ключ не пуст");
    
    std::cout << "\n✓ Все тесты KeyDerivation пройдены!\n";
    return true;
}

// ==================== ТЕСТЫ RPPProtocol ====================

bool testRPPProtocol()
{
    TEST_SECTION("RPPProtocol");
    
    RPPProtocol rpp;
    
    if (!rpp.initialize()) {
        std::cerr << "✗ Не удалось инициализировать RPPProtocol\n";
        return false;
    }
    std::cout << "✓ RPPProtocol инициализирован\n";
    
    // Тест 1: Генерация пары ключей X25519
    RPPKeyPair keyPair1 = rpp.generateKeyPair();
    TEST_ASSERT(!keyPair1.publicKey.isEmpty(), "Публичный ключ не пуст");
    TEST_ASSERT(!keyPair1.privateKey.isEmpty(), "Приватный ключ не пуст");
    TEST_ASSERT(keyPair1.publicKey.size() == 32, "Публичный ключ X25519 имеет 32 байта");
    TEST_ASSERT(keyPair1.privateKey.size() == 32, "Приватный ключ X25519 имеет 32 байта");
    
    // Тест 2: Генерация отпечатка ключа
    TEST_ASSERT(!keyPair1.fingerprint.isEmpty(), "Отпечаток ключа не пуст");
    TEST_ASSERT(keyPair1.fingerprint.size() == 64, "Отпечаток SHA-256 имеет 64 hex символа");
    
    // Тест 3: Генерация второй пары ключей
    RPPKeyPair keyPair2 = rpp.generateKeyPair();
    TEST_ASSERT(keyPair1.publicKey != keyPair2.publicKey, "Две пары ключей различны");
    
    // Тест 4: Обмен ключами (Diffie-Hellman на X25519)
    QByteArray sharedSecret1 = rpp.computeSharedSecret(keyPair1.privateKey, keyPair2.publicKey);
    QByteArray sharedSecret2 = rpp.computeSharedSecret(keyPair2.privateKey, keyPair1.publicKey);
    
    TEST_ASSERT(!sharedSecret1.isEmpty(), "Shared secret 1 не пуст");
    TEST_ASSERT(!sharedSecret2.isEmpty(), "Shared secret 2 не пуст");
    TEST_ASSERT(sharedSecret1.size() == 32, "Shared secret имеет 32 байта");
    TEST_ASSERT_EQUAL(sharedSecret1, sharedSecret2, "Обе стороны вычислили одинаковый shared secret");
    
    // Тест 5: Деривация сессионных ключей из shared secret
    QByteArray salt = CryptoUtils::generateSalt16();
    RPPSessionKeys sessionKeys = rpp.deriveSessionKeys(sharedSecret1, salt);
    
    TEST_ASSERT(!sessionKeys.encryptionKey.isEmpty(), "Ключ шифрования не пуст");
    TEST_ASSERT(!sessionKeys.authKey.isEmpty(), "Ключ аутентификации не пуст");
    TEST_ASSERT(!sessionKeys.macKey.isEmpty(), "MAC ключ не пуст");
    TEST_ASSERT(sessionKeys.encryptionKey.size() == 32, "Ключ шифрования имеет 32 байта");
    TEST_ASSERT(sessionKeys.authKey.size() == 32, "Ключ аутентификации имеет 32 байта");
    TEST_ASSERT(sessionKeys.macKey.size() == 32, "MAC ключ имеет 32 байта");
    
    // Тест 6: Детерминированность деривации сессионных ключей
    RPPSessionKeys sessionKeys2 = rpp.deriveSessionKeys(sharedSecret1, salt);
    TEST_ASSERT(sessionKeys.encryptionKey == sessionKeys2.encryptionKey, 
                "Деривация сессионных ключей детерминирована");
    
    std::cout << "\n✓ Все тесты RPPProtocol пройдены!\n";
    return true;
}

// ==================== ТЕСТЫ EncryptionManager ====================

bool testEncryptionManager()
{
    TEST_SECTION("EncryptionManager");
    
    EncryptionManager encMgr;
    
    if (!encMgr.initialize()) {
        std::cerr << "✗ Не удалось инициализировать EncryptionManager\n";
        return false;
    }
    std::cout << "✓ EncryptionManager инициализирован\n";
    
    // Генерируем тестовые сессионные ключи
    RPPSessionKeys sessionKeys;
    sessionKeys.encryptionKey = CryptoUtils::generateRandomBytes(32);
    sessionKeys.authKey = CryptoUtils::generateRandomBytes(32);
    sessionKeys.macKey = CryptoUtils::generateRandomBytes(32);
    
    // Тест 1: Шифрование и дешифрование сообщения
    QByteArray plaintext = "Привет, это секретное сообщение для RUPIE Messenger!";
    QByteArray nonce = CryptoUtils::generateNonce12();
    
    QByteArray ciphertext = encMgr.encryptMessage(plaintext, sessionKeys.encryptionKey, nonce);
    TEST_ASSERT(!ciphertext.isEmpty(), "Шифротекст не пуст");
    TEST_ASSERT(ciphertext != plaintext, "Шифротекст отличается от открытого текста");
    TEST_ASSERT(ciphertext.size() > plaintext.size(), "Шифротекст больше открытого текста (включает MAC)");
    
    QByteArray decrypted = encMgr.decryptMessage(ciphertext, sessionKeys.encryptionKey, nonce);
    TEST_ASSERT_EQUAL(plaintext, decrypted, "Дешифрованное сообщение совпадает с оригиналом");
    
    // Тест 2: Неверный ключ не может дешифровать
    QByteArray wrongKey = CryptoUtils::generateRandomBytes(32);
    QByteArray failedDecrypt = encMgr.decryptMessage(ciphertext, wrongKey, nonce);
    TEST_ASSERT(failedDecrypt.isEmpty(), "Неверный ключ возвращает пустой результат");
    
    // Тест 3: Неверный nonce не может дешифровать
    QByteArray wrongNonce = CryptoUtils::generateRandomBytes(12);
    QByteArray failedDecrypt2 = encMgr.decryptMessage(ciphertext, sessionKeys.encryptionKey, wrongNonce);
    TEST_ASSERT(failedDecrypt2.isEmpty(), "Неверный nonce возвращает пустой результат");
    
    // Тест 4: Шифрование пустого сообщения
    QByteArray emptyPlaintext = "";
    QByteArray emptyCiphertext = encMgr.encryptMessage(emptyPlaintext, sessionKeys.encryptionKey, nonce);
    TEST_ASSERT(!emptyCiphertext.isEmpty(), "Шифрование пустого сообщения дает непустой результат (MAC)");
    
    QByteArray emptyDecrypted = encMgr.decryptMessage(emptyCiphertext, sessionKeys.encryptionKey, nonce);
    TEST_ASSERT_EQUAL(emptyPlaintext, emptyDecrypted, "Дешифрование пустого сообщения работает");
    
    // Тест 5: Шифрование больших данных
    QByteArray largePlaintext(10000, 'A'); // 10 KB
    QByteArray largeCiphertext = encMgr.encryptMessage(largePlaintext, sessionKeys.encryptionKey, nonce);
    QByteArray largeDecrypted = encMgr.decryptMessage(largeCiphertext, sessionKeys.encryptionKey, nonce);
    TEST_ASSERT_EQUAL(largePlaintext, largeDecrypted, "Шифрование/дешифрование больших данных (10 KB)");
    
    // Тест 6: Вычисление MAC
    QByteArray data = "Data to authenticate";
    QByteArray mac = encMgr.computeMAC(data, sessionKeys.macKey);
    TEST_ASSERT(!mac.isEmpty(), "MAC не пуст");
    TEST_ASSERT(mac.size() == 16, "MAC имеет размер 16 байт (Poly1305)");
    
    // Тест 7: Верификация MAC
    bool macValid = encMgr.verifyMAC(data, mac, sessionKeys.macKey);
    TEST_ASSERT(macValid, "Верный MAC проходит верификацию");
    
    QByteArray wrongMAC = CryptoUtils::generateRandomBytes(16);
    bool macInvalid = encMgr.verifyMAC(data, wrongMAC, sessionKeys.macKey);
    TEST_ASSERT(!macInvalid, "Неверный MAC не проходит верификацию");
    
    std::cout << "\n✓ Все тесты EncryptionManager пройдены!\n";
    return true;
}

// ==================== ТЕСТЫ ProfileManager ====================

bool testProfileManager()
{
    TEST_SECTION("ProfileManager");
    
    QString testProfilePath = "./test_profile.dat";
    ProfileManager profileMgr(testProfilePath);
    
    // Тест 1: Сохранение профиля
    QString username = "test_user";
    QString password = "test_password_123";
    QString server = "localhost";
    quint16 port = 25565;
    
    bool saved = profileMgr.saveProfile(username, password, server, port, true);
    TEST_ASSERT(saved, "Профиль успешно сохранен");
    TEST_ASSERT(profileMgr.hasSavedProfile(), "Файл профиля существует");
    
    // Тест 2: Загрузка профиля с правильным паролем
    ProfileData loadedData;
    bool loaded = profileMgr.loadProfile(password, loadedData);
    TEST_ASSERT(loaded, "Профиль успешно загружен");
    TEST_ASSERT_EQUAL(username, loadedData.username, "Имя пользователя совпадает");
    TEST_ASSERT_EQUAL(server, loadedData.server, "Сервер совпадает");
    TEST_ASSERT_EQUAL(port, loadedData.port, "Порт совпадает");
    TEST_ASSERT(loadedData.rppEnabled, "RPP включен");
    
    // Тест 3: Загрузка профиля с неправильным паролем
    ProfileData wrongData;
    bool wrongLoad = profileMgr.loadProfile("wrong_password", wrongData);
    TEST_ASSERT(!wrongLoad, "Неправильный пароль не может загрузить профиль");
    
    // Тест 4: Безопасное удаление профиля
    bool deleted = profileMgr.deleteProfile();
    TEST_ASSERT(deleted, "Профиль успешно удален");
    TEST_ASSERT(!profileMgr.hasSavedProfile(), "Файл профиля больше не существует");
    
    // Тест 5: Повторное сохранение и загрузка
    saved = profileMgr.saveProfile("user2", "pass2", "example.com", 8080, false);
    TEST_ASSERT(saved, "Повторное сохранение успешно");
    
    loaded = profileMgr.loadProfile("pass2", loadedData);
    TEST_ASSERT(loaded, "Повторная загрузка успешна");
    TEST_ASSERT_EQUAL(QString("user2"), loadedData.username, "Новое имя пользователя совпадает");
    TEST_ASSERT_EQUAL(QString("example.com"), loadedData.server, "Новый сервер совпадает");
    TEST_ASSERT_EQUAL((quint16)8080, loadedData.port, "Новый порт совпадает");
    TEST_ASSERT(!loadedData.rppEnabled, "RPP выключен");
    
    // Очистка
    profileMgr.deleteProfile();
    
    std::cout << "\n✓ Все тесты ProfileManager пройдены!\n";
    return true;
}

// ==================== ТЕСТЫ БЕЗОПАСНОСТИ ПАМЯТИ ====================

bool testMemorySafety()
{
    TEST_SECTION("Memory Safety");
    
    // Тест 1: Безопасное затирание QByteArray
    QByteArray sensitiveData = "SuperSecretKey123456789";
    QByteArray originalData = sensitiveData;
    
    CryptoUtils::secureZero(sensitiveData);
    TEST_ASSERT(sensitiveData.isEmpty(), "secureZero очищает QByteArray");
    
    // Тест 2: Безопасное затирание сырого указателя
    char* rawBuffer = new char[32];
    for (int i = 0; i < 32; ++i) {
        rawBuffer[i] = 'X';
    }
    
    CryptoUtils::secureZero(rawBuffer, 32);
    
    bool allZeros = true;
    for (int i = 0; i < 32; ++i) {
        if (rawBuffer[i] != 0) {
            allZeros = false;
            break;
        }
    }
    
    TEST_ASSERT(allZeros, "secureZero затирает сырой указатель нулями");
    delete[] rawBuffer;
    
    // Тест 3: Затирание после использования ключей
    QByteArray key = CryptoUtils::generateRandomBytes(32);
    QByteArray keyCopy = key;
    
    // Имитация использования ключа
    QByteArray encrypted = key; // Просто для теста
    
    // Затирание
    CryptoUtils::secureZero(key);
    CryptoUtils::secureZero(encrypted);
    
    TEST_ASSERT(key.isEmpty(), "Ключ затерт после использования");
    TEST_ASSERT(encrypted.isEmpty(), "Зашифрованные данные затерты");
    
    std::cout << "\n✓ Все тесты безопасности памяти пройдены!\n";
    return true;
}

// ==================== ИНТЕГРАЦИОННЫЙ ТЕСТ ====================

bool testIntegration()
{
    TEST_SECTION("Integration Test (Полный цикл)");
    
    std::cout << "\nИмитация полного цикла обмена сообщениями:\n\n";
    
    // Шаг 1: Пользователь A генерирует ключи
    std::cout << "1. Пользователь A генерирует ключи X25519...\n";
    RPPProtocol rpp;
    rpp.initialize();
    
    RPPKeyPair userA_keys = rpp.generateKeyPair();
    std::cout << "   Публичный ключ A: " << userA_keys.fingerprint.left(16).toStdString() << "...\n";
    
    // Шаг 2: Пользователь B генерирует ключи
    std::cout << "2. Пользователь B генерирует ключи X25519...\n";
    RPPKeyPair userB_keys = rpp.generateKeyPair();
    std::cout << "   Публичный ключ B: " << userB_keys.fingerprint.left(16).toStdString() << "...\n";
    
    // Шаг 3: Обмен ключами (Diffie-Hellman)
    std::cout << "3. Обмен ключами (Diffie-Hellman)...\n";
    QByteArray sharedA = rpp.computeSharedSecret(userA_keys.privateKey, userB_keys.publicKey);
    QByteArray sharedB = rpp.computeSharedSecret(userB_keys.privateKey, userA_keys.publicKey);
    TEST_ASSERT_EQUAL(sharedA, sharedB, "Обе стороны вычислили одинаковый shared secret");
    
    // Шаг 4: Деривация сессионных ключей
    std::cout << "4. Деривация сессионных ключей из shared secret...\n";
    QByteArray salt = CryptoUtils::generateSalt16();
    RPPSessionKeys sessionKeys = rpp.deriveSessionKeys(sharedA, salt);
    
    // Шаг 5: Шифрование сообщения
    std::cout << "5. Шифрование сообщения...\n";
    QString messageText = "Привет, это секретное сообщение!";
    QByteArray plaintext = messageText.toUtf8();
    QByteArray nonce = CryptoUtils::generateNonce12();
    
    EncryptionManager encMgr;
    encMgr.initialize();
    
    QByteArray ciphertext = encMgr.encryptMessage(plaintext, sessionKeys.encryptionKey, nonce);
    std::cout << "   Открытый текст: " << messageText.toStdString() << "\n";
    std::cout << "   Шифротекст (hex): " << ciphertext.left(20).toHex().toStdString() << "...\n";
    
    // Шаг 6: Дешифрование сообщения
    std::cout << "6. Дешифрование сообщения...\n";
    QByteArray decrypted = encMgr.decryptMessage(ciphertext, sessionKeys.encryptionKey, nonce);
    QString decryptedText = QString::fromUtf8(decrypted);
    
    TEST_ASSERT_EQUAL(messageText, decryptedText, "Дешифрованное сообщение совпадает с оригиналом");
    std::cout << "   Дешифрованный текст: " << decryptedText.toStdString() << "\n";
    
    // Шаг 7: Сохранение и загрузка профиля
    std::cout << "7. Сохранение профиля пользователя...\n";
    ProfileManager profileMgr("./integration_test_profile.dat");
    bool saved = profileMgr.saveProfile("alice", "password123", "localhost", 25565, true);
    TEST_ASSERT(saved, "Профиль сохранен");
    
    ProfileData loadedProfile;
    bool loaded = profileMgr.loadProfile("password123", loadedProfile);
    TEST_ASSERT(loaded, "Профиль загружен");
    TEST_ASSERT_EQUAL(QString("alice"), loadedProfile.username, "Имя пользователя совпадает");
    
    // Очистка
    profileMgr.deleteProfile();
    
    std::cout << "\n✓ Интеграционный тест пройден!\n";
    return true;
}

// ==================== ТОЧКА ВХОДА ====================

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    
    std::cout << "========================================\n";
    std::cout << "RUPIE Messenger - Crypto Test Suite\n";
    std::cout << "========================================\n";
    
    int passed = 0;
    int failed = 0;
    
    // Запуск всех тестов
    if (testCryptoUtils()) passed++; else failed++;
    if (testKeyDerivation()) passed++; else failed++;
    if (testRPPProtocol()) passed++; else failed++;
    if (testEncryptionManager()) passed++; else failed++;
    if (testProfileManager()) passed++; else failed++;
    if (testMemorySafety()) passed++; else failed++;
    if (testIntegration()) passed++; else failed++;
    
    // Итоговый отчет
    std::cout << "\n========================================\n";
    std::cout << "ИТОГОВЫЙ ОТЧЕТ\n";
    std::cout << "========================================\n";
    std::cout << "Пройдено тестов: " << passed << "\n";
    std::cout << "Провалено тестов: " << failed << "\n";
    std::cout << "========================================\n";
    
    if (failed > 0) {
        std::cout << "✗ НЕКОТОРЫЕ ТЕСТЫ ПРОВАЛЕНЫ!\n";
        return 1;
    } else {
        std::cout << "✓ ВСЕ ТЕСТЫ ПРОЙДЕНЫ УСПЕШНО!\n";
        return 0;
    }
}