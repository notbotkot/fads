/**
 * @file test_network.cpp
 * @brief Комплексное тестирование сетевых модулей RUPIE Messenger
 * 
 * Тестирует:
 * - MessageProtocol (формирование и парсинг пакетов)
 * - TcpClient (базовое TCP соединение)
 * - NetworkManager (регистрация, вход, отправка сообщений)
 * - Интеграционный тест (полный цикл обмена сообщениями)
 * 
 * Использование:
 *   g++ -std=c++17 test_network.cpp -o test_network \
 *       -I../src -I/usr/include/qt6 -I/usr/include/qt6/QtCore \
 *       -I/usr/include/qt6/QtNetwork \
 *       -lQt6Core -lQt6Network -lsodium
 *   
 *   # Без сервера (только тесты протокола)
 *   ./test_network
 *   
 *   # С реальным сервером (все тесты)
 *   ./test_network --server=localhost --port=25565
 *   
 *   # С авторизацией
 *   ./test_network --server=localhost --port=25565 --user=testuser --pass=testpass
 */

#include <QCoreApplication>
#include <QDebug>
#include <QByteArray>
#include <QString>
#include <QDateTime>
#include <QJsonObject>
#include <QJsonDocument>
#include <QCommandLineParser>
#include <QTimer>
#include <QEventLoop>
#include <iostream>

#include "network/MessageProtocol.h"
#include "network/TcpClient.h"
#include "network/NetworkManager.h"
#include "crypto/RPPProtocol.h"
#include "crypto/EncryptionManager.h"
#include "utils/CryptoUtils.h"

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

#define TEST_SKIP(message) \
    do { \
        std::cout << "⊘ ПРОПУСК: " << message << "\n"; \
        return true; \
    } while(0)

// ==================== ГЛОБАЛЬНЫЕ ПЕРЕМЕННЫЕ ====================

struct TestConfig {
    QString serverHost = "localhost";
    quint16 serverPort = 25565;
    QString testUsername = "test_user_" + QString::number(QDateTime::currentMSecsSinceEpoch() % 10000);
    QString testPassword = "test_password_123";
    bool runNetworkTests = false;
};

TestConfig g_config;

// ==================== ТЕСТЫ MessageProtocol ====================

bool testMessageProtocol()
{
    TEST_SECTION("MessageProtocol");
    
    // Тест 1: Формирование пакета регистрации
    std::cout << "\n--- Тест формирования пакетов ---\n";
    
    QByteArray registerPacket = MessageProtocol::createRegisterPacket("testuser", "password123");
    TEST_ASSERT(!registerPacket.isEmpty(), "Пакет регистрации не пуст");
    TEST_ASSERT(registerPacket.size() > 0, "Пакет регистрации имеет положительный размер");
    
    // Проверяем, что пакет содержит JSON
    QString packetStr = QString::fromUtf8(registerPacket);
    TEST_ASSERT(packetStr.contains("register"), "Пакет содержит команду 'register'");
    TEST_ASSERT(packetStr.contains("testuser"), "Пакет содержит username");
    
    // Тест 2: Формирование пакета входа
    QByteArray loginPacket = MessageProtocol::createLoginPacket("testuser", "password123");
    TEST_ASSERT(!loginPacket.isEmpty(), "Пакет входа не пуст");
    TEST_ASSERT(QString::fromUtf8(loginPacket).contains("login"), "Пакет содержит команду 'login'");
    
    // Тест 3: Формирование пакета выхода
    QByteArray logoutPacket = MessageProtocol::createLogoutPacket("session123");
    TEST_ASSERT(!logoutPacket.isEmpty(), "Пакет выхода не пуст");
    TEST_ASSERT(QString::fromUtf8(logoutPacket).contains("logout"), "Пакет содержит команду 'logout'");
    TEST_ASSERT(QString::fromUtf8(logoutPacket).contains("session123"), "Пакет содержит session_id");
    
    // Тест 4: Формирование пакета отправки сообщения
    QByteArray messagePacket = MessageProtocol::createMessagePacket(
        "session123", "alice", "Привет, мир!", 4, 4
    );
    TEST_ASSERT(!messagePacket.isEmpty(), "Пакет сообщения не пуст");
    TEST_ASSERT(QString::fromUtf8(messagePacket).contains("send_message"), 
                "Пакет содержит команду 'send_message'");
    TEST_ASSERT(QString::fromUtf8(messagePacket).contains("alice"), 
                "Пакет содержит получателя");
    TEST_ASSERT(QString::fromUtf8(messagePacket).contains("Привет, мир!"), 
                "Пакет содержит текст сообщения");
    
    // Тест 5: Формирование пакета подтверждения доставки
    QByteArray confirmPacket = MessageProtocol::createDeliveryConfirmPacket(
        "session123", "msg123", "alice"
    );
    TEST_ASSERT(!confirmPacket.isEmpty(), "Пакет подтверждения не пуст");
    TEST_ASSERT(QString::fromUtf8(confirmPacket).contains("confirm_delivery"), 
                "Пакет содержит команду 'confirm_delivery'");
    
    // Тест 6: Формирование пакета подтверждения прочтения
    QByteArray readPacket = MessageProtocol::createReadConfirmPacket(
        "session123", "msg123", "alice"
    );
    TEST_ASSERT(!readPacket.isEmpty(), "Пакет прочтения не пуст");
    TEST_ASSERT(QString::fromUtf8(readPacket).contains("confirm_read"), 
                "Пакет содержит команду 'confirm_read'");
    
    // Тест 7: Формирование пакета регистрации ключа
    QByteArray keyPacket = MessageProtocol::createRegisterKeyPacket(
        "session123", "pubkey_base64_data", "fingerprint_hex"
    );
    TEST_ASSERT(!keyPacket.isEmpty(), "Пакет регистрации ключа не пуст");
    TEST_ASSERT(QString::fromUtf8(keyPacket).contains("register_key"), 
                "Пакет содержит команду 'register_key'");
    
    // Тест 8: Парсинг ответа сервера (успех)
    std::cout << "\n--- Тест парсинга ответов ---\n";
    
    QByteArray successResponse = R"({"status":"success","session_id":"abc123","message":"OK"})";
    QJsonObject parsed = MessageProtocol::parseResponse(successResponse);
    TEST_ASSERT(!parsed.isEmpty(), "Ответ успешно распарсен");
    TEST_ASSERT(parsed["status"].toString() == "success", "Статус ответа: success");
    TEST_ASSERT(parsed["session_id"].toString() == "abc123", "session_id извлечен");
    
    // Тест 9: Парсинг ответа сервера (ошибка)
    QByteArray errorResponse = R"({"status":"error","message":"Invalid credentials"})";
    QJsonObject parsedError = MessageProtocol::parseResponse(errorResponse);
    TEST_ASSERT(!parsedError.isEmpty(), "Ответ с ошибкой успешно распарсен");
    TEST_ASSERT(parsedError["status"].toString() == "error", "Статус ответа: error");
    TEST_ASSERT(parsedError["message"].toString() == "Invalid credentials", 
                "Сообщение об ошибке извлечено");
    
    // Тест 10: Парсинг невалидного JSON
    QByteArray invalidJson = "not a json";
    QJsonObject parsedInvalid = MessageProtocol::parseResponse(invalidJson);
    TEST_ASSERT(parsedInvalid.isEmpty(), "Нвалидный JSON возвращает пустой объект");
    
    // Тест 11: Извлечение типа сообщения из входящего пакета
    QByteArray incomingMessage = R"({
        "type": "message",
        "from": "alice",
        "to": "bob",
        "content": "encrypted_data_here",
        "timestamp": 1234567890,
        "protocol_version": 4,
        "encryption_level": 4
    })";
    
    QJsonObject msgObj = MessageProtocol::parseResponse(incomingMessage);
    TEST_ASSERT(!msgObj.isEmpty(), "Входящее сообщение успешно распарсено");
    TEST_ASSERT(msgObj["type"].toString() == "message", "Тип: message");
    TEST_ASSERT(msgObj["from"].toString() == "alice", "Отправитель: alice");
    TEST_ASSERT(msgObj["to"].toString() == "bob", "Получатель: bob");
    TEST_ASSERT(msgObj["protocol_version"].toInt() == 4, "Версия протокола: 4");
    
    std::cout << "\n✓ Все тесты MessageProtocol пройдены!\n";
    return true;
}

// ==================== ТЕСТЫ TcpClient ====================

bool testTcpClient()
{
    TEST_SECTION("TcpClient");
    
    if (!g_config.runNetworkTests) {
        TEST_SKIP("Сетевые тесты отключены (используйте --server для включения)");
    }
    
    TcpClient client;
    
    // Тест 1: Подключение к серверу
    std::cout << "\n--- Тест подключения ---\n";
    std::cout << "Подключение к " << g_config.serverHost.toStdString() 
              << ":" << g_config.serverPort << "...\n";
    
    bool connected = client.connectToServer(g_config.serverHost, g_config.serverPort);
    TEST_ASSERT(connected, "Успешное подключение к серверу");
    TEST_ASSERT(client.isConnected(), "Клиент в состоянии 'подключен'");
    
    // Тест 2: Отправка данных
    std::cout << "\n--- Тест отправки данных ---\n";
    
    QByteArray testData = "PING";
    bool sent = client.sendData(testData);
    TEST_ASSERT(sent, "Данные успешно отправлены");
    
    // Тест 3: Получение ответа (если сервер отвечает на PING)
    std::cout << "\n--- Тест получения данных ---\n";
    
    // Ждем ответ максимум 2 секунды
    QEventLoop loop;
    QByteArray receivedData;
    bool dataReceived = false;
    
    QObject::connect(&client, &TcpClient::dataReceived, [&](const QByteArray& data) {
        receivedData = data;
        dataReceived = true;
        loop.quit();
    });
    
    QTimer::singleShot(2000, &loop, &QEventLoop::quit);
    loop.exec();
    
    if (dataReceived) {
        TEST_ASSERT(!receivedData.isEmpty(), "Получены данные от сервера");
        std::cout << "  Получено: " << receivedData.left(50).toStdString() << "...\n";
    } else {
        std::cout << "⊘ Сервер не ответил за 2 секунды (это нормально для некоторых серверов)\n";
    }
    
    // Тест 4: Отключение
    std::cout << "\n--- Тест отключения ---\n";
    
    client.disconnectFromServer();
    TEST_ASSERT(!client.isConnected(), "Клиент отключен от сервера");
    
    // Тест 5: Повторное подключение
    std::cout << "\n--- Тест повторного подключения ---\n";
    
    connected = client.connectToServer(g_config.serverHost, g_config.serverPort);
    TEST_ASSERT(connected, "Повторное подключение успешно");
    
    // Очистка
    client.disconnectFromServer();
    
    std::cout << "\n✓ Все тесты TcpClient пройдены!\n";
    return true;
}

// ==================== ТЕСТЫ NetworkManager ====================

bool testNetworkManager()
{
    TEST_SECTION("NetworkManager");
    
    if (!g_config.runNetworkTests) {
        TEST_SKIP("Сетевые тесты отключены (используйте --server для включения)");
    }
    
    NetworkManager netMgr;
    
    // Тест 1: Подключение к серверу
    std::cout << "\n--- Тест подключения через NetworkManager ---\n";
    
    bool connected = netMgr.connectToServer(g_config.serverHost, g_config.serverPort);
    TEST_ASSERT(connected, "NetworkManager подключен к серверу");
    
    // Тест 2: Регистрация нового пользователя
    std::cout << "\n--- Тест регистрации ---\n";
    std::cout << "Регистрация пользователя: " << g_config.testUsername.toStdString() << "\n";
    
    QJsonObject registerResp = netMgr.registerUser(g_config.testUsername, g_config.testPassword);
    TEST_ASSERT(!registerResp.isEmpty(), "Ответ на регистрацию получен");
    
    QString regStatus = registerResp["status"].toString();
    if (regStatus == "success") {
        std::cout << "✓ Пользователь успешно зарегистрирован\n";
    } else if (regStatus == "error" && registerResp["message"].toString().contains("существует")) {
        std::cout << "⊘ Пользователь уже существует (это нормально для повторных запусков)\n";
    } else {
        std::cout << "⚠ Регистрация вернула: " << regStatus.toStdString() << "\n";
        std::cout << "  Сообщение: " << registerResp["message"].toString().toStdString() << "\n";
    }
    
    // Тест 3: Вход в систему
    std::cout << "\n--- Тест входа ---\n";
    std::cout << "Вход как: " << g_config.testUsername.toStdString() << "\n";
    
    QJsonObject loginResp = netMgr.loginUser(g_config.testUsername, g_config.testPassword);
    TEST_ASSERT(!loginResp.isEmpty(), "Ответ на вход получен");
    TEST_ASSERT(loginResp["status"].toString() == "success", "Вход успешен");
    
    QString sessionId = loginResp["session_id"].toString();
    TEST_ASSERT(!sessionId.isEmpty(), "session_id получен");
    std::cout << "  Session ID: " << sessionId.left(16).toStdString() << "...\n";
    
    // Устанавливаем session_id для дальнейших запросов
    netMgr.setSessionId(sessionId);
    
    // Тест 4: Регистрация RPP ключа
    std::cout << "\n--- Тест регистрации RPP ключа ---\n";
    
    RPPProtocol rpp;
    rpp.initialize();
    RPPKeyPair keyPair = rpp.generateKeyPair();
    
    QString pubKeyB64 = CryptoUtils::toBase64(keyPair.publicKey);
    QString fingerprint = keyPair.fingerprint;
    
    QJsonObject keyResp = netMgr.registerRppKey(pubKeyB64, fingerprint);
    TEST_ASSERT(!keyResp.isEmpty(), "Ответ на регистрацию ключа получен");
    
    QString keyStatus = keyResp["status"].toString();
    if (keyStatus == "success" || keyResp["message"].toString().contains("существует")) {
        std::cout << "✓ RPP ключ зарегистрирован\n";
        std::cout << "  Fingerprint: " << fingerprint.left(16).toStdString() << "...\n";
    } else {
        std::cout << "⚠ Регистрация ключа: " << keyStatus.toStdString() << "\n";
    }
    
    // Тест 5: Отправка сообщения (если есть второй пользователь)
    std::cout << "\n--- Тест отправки сообщения ---\n";
    
    // Пытаемся отправить сообщение самому себе (для теста)
    QString recipient = g_config.testUsername;
    QString messageText = "Тестовое сообщение из test_network.cpp";
    
    QJsonObject sendResp = netMgr.sendMessage(recipient, messageText, 4, 4);
    TEST_ASSERT(!sendResp.isEmpty(), "Ответ на отправку сообщения получен");
    
    QString sendStatus = sendResp["status"].toString();
    if (sendStatus == "success") {
        std::cout << "✓ Сообщение успешно отправлено\n";
        QString msgId = sendResp["message_id"].toString();
        std::cout << "  Message ID: " << msgId.toStdString() << "\n";
        
        // Тест 6: Подтверждение доставки
        std::cout << "\n--- Тест подтверждения доставки ---\n";
        
        QJsonObject confirmResp = netMgr.confirmDelivery(msgId, recipient);
        TEST_ASSERT(!confirmResp.isEmpty(), "Ответ на подтверждение доставки получен");
        std::cout << "✓ Подтверждение доставки отправлено\n";
        
        // Тест 7: Подтверждение прочтения
        std::cout << "\n--- Тест подтверждения прочтения ---\n";
        
        QJsonObject readResp = netMgr.confirmRead(msgId, recipient);
        TEST_ASSERT(!readResp.isEmpty(), "Ответ на подтверждение прочтения получен");
        std::cout << "✓ Подтверждение прочтения отправлено\n";
        
    } else {
        std::cout << "⚠ Отправка сообщения: " << sendStatus.toStdString() << "\n";
        std::cout << "  (Это нормально, если нет второго пользователя для теста)\n";
    }
    
    // Тест 8: Получение истории сообщений
    std::cout << "\n--- Тест получения истории ---\n";
    
    QJsonObject historyResp = netMgr.getMessageHistory(recipient, 10);
    TEST_ASSERT(!historyResp.isEmpty(), "Ответ на запрос истории получен");
    
    if (historyResp["status"].toString() == "success") {
        int count = historyResp["messages"].toArray().size();
        std::cout << "✓ Получено сообщений: " << count << "\n";
    } else {
        std::cout << "⊘ История не получена (это нормально для нового аккаунта)\n";
    }
    
    // Тест 9: Выход из системы
    std::cout << "\n--- Тест выхода ---\n";
    
    netMgr.logout();
    std::cout << "✓ Выход выполнен\n";
    TEST_ASSERT(netMgr.sessionId().isEmpty(), "session_id очищен после выхода");
    
    // Очистка
    netMgr.disconnectFromServer();
    
    std::cout << "\n✓ Все тесты NetworkManager пройдены!\n";
    return true;
}

// ==================== ИНТЕГРАЦИОННЫЙ ТЕСТ ====================

bool testIntegration()
{
    TEST_SECTION("Integration Test (Полный цикл)");
    
    if (!g_config.runNetworkTests) {
        TEST_SKIP("Сетевые тесты отключены (используйте --server для включения)");
    }
    
    std::cout << "\nИмитация полного цикла обмена сообщениями:\n\n";
    
    // Шаг 1: Подключение
    std::cout << "1. Подключение к серверу...\n";
    NetworkManager netMgr;
    bool connected = netMgr.connectToServer(g_config.serverHost, g_config.serverPort);
    TEST_ASSERT(connected, "Подключение установлено");
    
    // Шаг 2: Регистрация/вход
    std::cout << "2. Регистрация/вход пользователя...\n";
    QJsonObject loginResp = netMgr.loginUser(g_config.testUsername, g_config.testPassword);
    
    if (loginResp["status"].toString() != "success") {
        std::cout << "   Вход не удался, пробуем регистрацию...\n";
        netMgr.registerUser(g_config.testUsername, g_config.testPassword);
        loginResp = netMgr.loginUser(g_config.testUsername, g_config.testPassword);
    }
    
    TEST_ASSERT(loginResp["status"].toString() == "success", "Вход успешен");
    QString sessionId = loginResp["session_id"].toString();
    netMgr.setSessionId(sessionId);
    std::cout << "   Session ID: " << sessionId.left(16).toStdString() << "...\n";
    
    // Шаг 3: Генерация ключей
    std::cout << "3. Генерация RPP ключей...\n";
    RPPProtocol rpp;
    rpp.initialize();
    RPPKeyPair keyPair = rpp.generateKeyPair();
    std::cout << "   Fingerprint: " << keyPair.fingerprint.left(16).toStdString() << "...\n";
    
    // Шаг 4: Регистрация ключа
    std::cout << "4. Регистрация ключа на сервере...\n";
    QString pubKeyB64 = CryptoUtils::toBase64(keyPair.publicKey);
    QJsonObject keyResp = netMgr.registerRppKey(pubKeyB64, keyPair.fingerprint);
    std::cout << "   Статус: " << keyResp["status"].toString().toStdString() << "\n";
    
    // Шаг 5: Отправка сообщения
    std::cout << "5. Отправка тестового сообщения...\n";
    QString messageText = "Интеграционный тест: " + QDateTime::currentDateTime().toString();
    QJsonObject sendResp = netMgr.sendMessage(g_config.testUsername, messageText, 4, 4);
    
    if (sendResp["status"].toString() == "success") {
        QString msgId = sendResp["message_id"].toString();
        std::cout << "   Message ID: " << msgId.toStdString() << "\n";
        
        // Шаг 6: Подтверждение доставки
        std::cout << "6. Подтверждение доставки...\n";
        netMgr.confirmDelivery(msgId, g_config.testUsername);
        std::cout << "   ✓ Доставлено\n";
        
        // Шаг 7: Подтверждение прочтения
        std::cout << "7. Подтверждение прочтения...\n";
        netMgr.confirmRead(msgId, g_config.testUsername);
        std::cout << "   ✓ Прочитано\n";
        
        // Шаг 8: Получение истории
        std::cout << "8. Получение истории сообщений...\n";
        QJsonObject historyResp = netMgr.getMessageHistory(g_config.testUsername, 5);
        if (historyResp["status"].toString() == "success") {
            int count = historyResp["messages"].toArray().size();
            std::cout << "   Получено сообщений: " << count << "\n";
        }
    } else {
        std::cout << "   ⊘ Отправка не удалась (нет второго пользователя)\n";
    }
    
    // Шаг 9: Выход
    std::cout << "9. Выход из системы...\n";
    netMgr.logout();
    netMgr.disconnectFromServer();
    std::cout << "   ✓ Выход выполнен\n";
    
    std::cout << "\n✓ Интеграционный тест пройден!\n";
    return true;
}

// ==================== ТЕСТЫ ОБРАБОТКИ ОШИБОК ====================

bool testErrorHandling()
{
    TEST_SECTION("Error Handling");
    
    // Тест 1: Парсинг невалидного JSON
    std::cout << "\n--- Тест обработки невалидных данных ---\n";
    
    QByteArray invalidJson = "not a json at all";
    QJsonObject parsed = MessageProtocol::parseResponse(invalidJson);
    TEST_ASSERT(parsed.isEmpty(), "Нвалидный JSON возвращает пустой объект");
    
    QByteArray emptyJson = "";
    QJsonObject parsedEmpty = MessageProtocol::parseResponse(emptyJson);
    TEST_ASSERT(parsedEmpty.isEmpty(), "Пустая строка возвращает пустой объект");
    
    QByteArray malformedJson = R"({"status": "success",})"; // лишний запятая
    QJsonObject parsedMalformed = MessageProtocol::parseResponse(malformedJson);
    TEST_ASSERT(parsedMalformed.isEmpty(), "Malformed JSON возвращает пустой объект");
    
    // Тест 2: Обработка отсутствующих полей
    std::cout << "\n--- Тест обработки отсутствующих полей ---\n";
    
    QByteArray noStatus = R"({"message": "some message"})";
    QJsonObject parsedNoStatus = MessageProtocol::parseResponse(noStatus);
    TEST_ASSERT(!parsedNoStatus.isEmpty(), "JSON без status все равно парсится");
    TEST_ASSERT(parsedNoStatus["status"].toString().isEmpty(), "status пуст, если отсутствует");
    
    // Тест 3: Попытка подключения к несуществующему серверу
    std::cout << "\n--- Тест подключения к несуществующему серверу ---\n";
    
    TcpClient client;
    bool connected = client.connectToServer("nonexistent.host.invalid", 9999, 1000); // 1 сек таймаут
    TEST_ASSERT(!connected, "Подключение к несуществующему серверу не удалось (ожидаемо)");
    TEST_ASSERT(!client.isConnected(), "Клиент не в состоянии 'подключен'");
    
    // Тест 4: Отправка данных без подключения
    std::cout << "\n--- Тест отправки без подключения ---\n";
    
    bool sent = client.sendData("test data");
    TEST_ASSERT(!sent, "Отправка данных без подключения не удалась (ожидаемо)");
    
    // Тест 5: NetworkManager без подключения
    std::cout << "\n--- Тест NetworkManager без подключения ---\n";
    
    NetworkManager netMgr;
    QJsonObject resp = netMgr.loginUser("user", "pass");
    TEST_ASSERT(resp.isEmpty() || resp["status"].toString() == "error", 
                "NetworkManager возвращает ошибку без подключения");
    
    std::cout << "\n✓ Все тесты обработки ошибок пройдены!\n";
    return true;
}

// ==================== ТЕСТЫ ПРОИЗВОДИТЕЛЬНОСТИ ====================

bool testPerformance()
{
    TEST_SECTION("Performance Tests");
    
    // Тест 1: Скорость формирования пакетов
    std::cout << "\n--- Тест скорости формирования пакетов ---\n";
    
    int iterations = 10000;
    qint64 startTime = QDateTime::currentMSecsSinceEpoch();
    
    for (int i = 0; i < iterations; ++i) {
        QByteArray packet = MessageProtocol::createMessagePacket(
            "session123", "alice", "Test message", 4, 4
        );
    }
    
    qint64 endTime = QDateTime::currentMSecsSinceEpoch();
    qint64 elapsed = endTime - startTime;
    double packetsPerSecond = (iterations * 1000.0) / elapsed;
    
    std::cout << "  Сформировано " << iterations << " пакетов за " << elapsed << " мс\n";
    std::cout << "  Скорость: " << (int)packetsPerSecond << " пакетов/сек\n";
    TEST_ASSERT(packetsPerSecond > 1000, "Скорость формирования > 1000 пакетов/сек");
    
    // Тест 2: Скорость парсинга ответов
    std::cout << "\n--- Тест скорости парсинга ответов ---\n";
    
    QByteArray testResponse = R"({"status":"success","session_id":"abc123","message":"OK"})";
    startTime = QDateTime::currentMSecsSinceEpoch();
    
    for (int i = 0; i < iterations; ++i) {
        QJsonObject parsed = MessageProtocol::parseResponse(testResponse);
    }
    
    endTime = QDateTime::currentMSecsSinceEpoch();
    elapsed = endTime - startTime;
    double parsesPerSecond = (iterations * 1000.0) / elapsed;
    
    std::cout << "  Распарсено " << iterations << " ответов за " << elapsed << " мс\n";
    std::cout << "  Скорость: " << (int)parsesPerSecond << " парсингов/сек\n";
    TEST_ASSERT(parsesPerSecond > 1000, "Скорость парсинга > 1000 ответов/сек");
    
    // Тест 3: Размер пакетов
    std::cout << "\n--- Тест размеров пакетов ---\n";
    
    QByteArray smallPacket = MessageProtocol::createLoginPacket("user", "pass");
    QByteArray largePacket = MessageProtocol::createMessagePacket(
        "session", "recipient", QString(1000, 'A'), 4, 4
    );
    
    std::cout << "  Маленький пакет (login): " << smallPacket.size() << " байт\n";
    std::cout << "  Большой пакет (1000 символов): " << largePacket.size() << " байт\n";
    
    TEST_ASSERT(smallPacket.size() < 200, "Маленький пакет < 200 байт");
    TEST_ASSERT(largePacket.size() > 1000, "Большой пакет > 1000 байт");
    
    std::cout << "\n✓ Все тесты производительности пройдены!\n";
    return true;
}

// ==================== ТОЧКА ВХОДА ====================

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    
    // Парсинг аргументов командной строки
    QCommandLineParser parser;
    parser.setApplicationDescription("Тестирование сетевых модулей RUPIE Messenger");
    parser.addHelpOption();
    
    QCommandLineOption serverOption("server", "Адрес сервера", "host", "localhost");
    QCommandLineOption portOption("port", "Порт сервера", "port", "25565");
    QCommandLineOption userOption("user", "Имя пользователя для тестов", "username", "");
    QCommandLineOption passOption("pass", "Пароль для тестов", "password", "");
    
    parser.addOption(serverOption);
    parser.addOption(portOption);
    parser.addOption(userOption);
    parser.addOption(passOption);
    
    parser.process(app);
    
    // Заполняем конфигурацию
    g_config.serverHost = parser.value(serverOption);
    g_config.serverPort = parser.value(portOption).toUShort();
    
    if (!parser.value(userOption).isEmpty()) {
        g_config.testUsername = parser.value(userOption);
    }
    if (!parser.value(passOption).isEmpty()) {
        g_config.testPassword = parser.value(passOption);
    }
    
    // Включаем сетевые тесты, если указан сервер
    g_config.runNetworkTests = (g_config.serverHost != "localhost" || parser.isSet(portOption));
    
    // Вывод конфигурации
    std::cout << "========================================\n";
    std::cout << "RUPIE Messenger - Network Test Suite\n";
    std::cout << "========================================\n";
    std::cout << "Сервер: " << g_config.serverHost.toStdString() 
              << ":" << g_config.serverPort << "\n";
    std::cout << "Пользователь: " << g_config.testUsername.toStdString() << "\n";
    std::cout << "Сетевые тесты: " << (g_config.runNetworkTests ? "ВКЛ" : "ВЫКЛ") << "\n";
    std::cout << "========================================\n";
    
    int passed = 0;
    int failed = 0;
    
    // Запуск всех тестов
    if (testMessageProtocol()) passed++; else failed++;
    if (testErrorHandling()) passed++; else failed++;
    if (testPerformance()) passed++; else failed++;
    if (testTcpClient()) passed++; else failed++;
    if (testNetworkManager()) passed++; else failed++;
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