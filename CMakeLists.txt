# ============================================
# RUPIE Messenger — CMake Build Configuration
# ============================================
# Минимальная версия CMake: 3.16 (для Qt6)
# ============================================

cmake_minimum_required(VERSION 3.16)

# ============================================
# НАСТРОЙКИ ПРОЕКТА
# ============================================

project(RUPIE_Messenger
    VERSION 1.0.0
    DESCRIPTION "Anonymous messenger with End-to-End encryption"
    LANGUAGES CXX
)

# ============================================
# ГЛОБАЛЬНЫЕ НАСТРОЙКИ CMAKE
# ============================================

# Стандарт C++ (C++17 для Qt6)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Автоматическая обработка Qt (MOC, UIC, RCC)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

# Включаем папку build в пути поиска
set(CMAKE_INCLUDE_CURRENT_DIR ON)

# ============================================
# НАСТРОЙКИ КОМПИЛЯЦИИ
# ============================================

# Оптимизация для Release
if(CMAKE_BUILD_TYPE STREQUAL "Release")
    if(MSVC)
        add_compile_options(/O2 /W4)
    else()
        add_compile_options(-O3 -Wall -Wextra -Wpedantic)
    endif()
endif()

# Оптимизация для Debug
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    if(MSVC)
        add_compile_options(/Od /W4 /Zi)
    else()
        add_compile_options(-O0 -g -Wall -Wextra -Wpedantic)
    endif()
endif()

# ============================================
# ПОИСК ЗАВИСИМОСТЕЙ
# ============================================

# --- Qt6 (обязательные компоненты) ---
# Явно указываем путь к Qt если задан
if(DEFINED ENV{QTDIR})
    list(APPEND CMAKE_PREFIX_PATH $ENV{QTDIR})
endif()

find_package(Qt6 REQUIRED COMPONENTS
    Core
    Gui
    Widgets
    Network
    Sql
    LinguistTools
)

# Вывод информации о найденной версии Qt
message(STATUS "Found Qt6 version: ${Qt6_VERSION}")
message(STATUS "Qt6 path: ${Qt6_DIR}")

# --- libsodium (криптографическая библиотека) ---
if(WIN32)
    # НА WINDOWS ОТКЛЮЧАЕМ PKG-CONFIG, ЧТОБЫ НЕ ПОДХВАТИТЬ MINGW!
    set(PKG_CONFIG_FOUND FALSE)
    message(STATUS "Windows: pkg-config disabled to avoid MinGW conflicts.")
endif()

# Пытаемся найти через pkg-config (только Linux/macOS)
if(PKG_CONFIG_FOUND)
    pkg_check_modules(SODIUM QUIET libsodium)
endif()

# Если не нашли через pkg-config, ищем вручную или через vcpkg
if(NOT SODIUM_FOUND)
    find_library(SODIUM_LIBRARY 
        NAMES sodium libsodium
        PATHS
            ${SODIUM_ROOT}/lib
            /usr/lib /usr/local/lib /opt/homebrew/lib
    )
    find_path(SODIUM_INCLUDE_DIR 
        NAMES sodium.h
        PATHS
            ${SODIUM_ROOT}/include
            /usr/include /usr/local/include /opt/homebrew/include
    )
    
    if(SODIUM_LIBRARY AND SODIUM_INCLUDE_DIR)
        set(SODIUM_FOUND TRUE)
        set(SODIUM_LIBRARIES ${SODIUM_LIBRARY})
        set(SODIUM_INCLUDE_DIRS ${SODIUM_INCLUDE_DIR})
        message(STATUS "Found libsodium: ${SODIUM_LIBRARY}")
    else()
        message(WARNING "libsodium not found! Crypto features might be disabled.")
        set(SODIUM_LIBRARIES "")
        set(SODIUM_INCLUDE_DIRS "")
    endif()
endif()

# --- SQLite (обычно идет с Qt, но проверяем явно) ---
find_package(SQLite3 QUIET)
if(SQLite3_FOUND)
    message(STATUS "Found SQLite3: ${SQLite3_VERSION}")
else()
    message(STATUS "Using Qt bundled SQLite")
endif()

# ============================================
# ИСХОДНЫЕ ФАЙЛЫ (SOURCES)
# ============================================

# --- Core ---
set(CORE_SOURCES
    src/core/Application.cpp
    src/core/Application.h
    src/core/Config.cpp
    src/core/Config.h
)

# --- Network ---
set(NETWORK_SOURCES
    src/network/TcpClient.cpp
    src/network/TcpClient.h
    src/network/NetworkManager.cpp
    src/network/NetworkManager.h
    src/network/MessageProtocol.cpp
    src/network/MessageProtocol.h
)

# --- Crypto ---
set(CRYPTO_SOURCES
    src/crypto/RPPProtocol.cpp
    src/crypto/RPPProtocol.h
    src/crypto/KeyDerivation.cpp
    src/crypto/KeyDerivation.h
    src/crypto/KeyManager.cpp
    src/crypto/KeyManager.h
    src/crypto/EncryptionManager.cpp
    src/crypto/EncryptionManager.h
)

# --- Database ---
set(DATABASE_SOURCES
    src/database/DatabaseManager.cpp
    src/database/DatabaseManager.h
    src/database/ContactDAO.cpp
    src/database/ContactDAO.h
    src/database/MessageDAO.cpp
    src/database/MessageDAO.h
    src/database/SessionDAO.cpp
    src/database/SessionDAO.h
)

# --- Auth ---
set(AUTH_SOURCES
    src/auth/AuthManager.cpp
    src/auth/AuthManager.h
    src/auth/ProfileManager.cpp
    src/auth/ProfileManager.h
)

# --- Models ---
set(MODEL_SOURCES
    src/models/User.cpp
    src/models/User.h
    src/models/Contact.cpp
    src/models/Contact.h
    src/models/Message.cpp
    src/models/Message.h
    src/models/Session.cpp
    src/models/Session.h
)

# --- Utils ---
set(UTILS_SOURCES
    src/utils/Logger.cpp
    src/utils/Logger.h
    src/utils/CryptoUtils.cpp
    src/utils/CryptoUtils.h
    src/utils/FileUtils.cpp
    src/utils/FileUtils.h
)

# --- UI ---
set(UI_SOURCES
    src/ui/MainWindow.cpp
    src/ui/MainWindow.h
    src/ui/LoginWindow.cpp
    src/ui/LoginWindow.h
    src/ui/RegisterWindow.cpp
    src/ui/RegisterWindow.h
    src/ui/ChatWindow.cpp
    src/ui/ChatWindow.h
    src/ui/ContactsList.cpp
    src/ui/ContactsList.h
    src/ui/SettingsDialog.cpp
    src/ui/SettingsDialog.h
    src/ui/EncryptionSettings.cpp
    src/ui/EncryptionSettings.h
    src/ui/ProfileWidget.cpp
    src/ui/ProfileWidget.h
    src/ui/MessageBubble.cpp
    src/ui/MessageBubble.h
)

# --- Main ---
set(MAIN_SOURCES
    src/main.cpp
)

# --- Все исходники вместе ---
set(ALL_SOURCES
    ${MAIN_SOURCES}
    ${CORE_SOURCES}
    ${NETWORK_SOURCES}
    ${CRYPTO_SOURCES}
    ${DATABASE_SOURCES}
    ${AUTH_SOURCES}
    ${MODEL_SOURCES}
    ${UTILS_SOURCES}
    ${UI_SOURCES}
)

# ============================================
# ПЕРЕВОДЫ (TRANSLATIONS)
# ============================================

# Исходные .ts файлы
set(TS_FILES
    translations/en_US.ts
    translations/ru_RU.ts
    translations/zh_CN.ts
    translations/de_DE.ts
    translations/es_ES.ts
    translations/fr_FR.ts
)

# Компилируем .ts в .qm (бинарные файлы переводов)
qt6_add_translation(QM_FILES ${TS_FILES})

# ============================================
# РЕСУРСЫ (RESOURCES)
# ============================================

# Файл ресурсов Qt
set(RESOURCE_FILES
    resources/resources.qrc
)

# ============================================
# СОЗДАНИЕ ИСПОЛНЯЕМОГО ФАЙЛА
# ============================================

# Определяем тип исполняемого файла в зависимости от ОС
if(WIN32)
    # На Windows создаем GUI приложение (без консоли)
    add_executable(${PROJECT_NAME} WIN32
        ${ALL_SOURCES}
        ${QM_FILES}
        ${RESOURCE_FILES}
    )
    
    # Добавляем иконку приложения (Windows)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/resources/icons/app_icon.ico")
        target_sources(${PROJECT_NAME} PRIVATE resources/icons/app_icon.rc)
    endif()
    
elseif(APPLE)
    # На macOS создаем .app bundle
    set(MACOSX_BUNDLE_ICON_FILE app_icon.icns)
    set(APP_ICON_MACOSX resources/icons/app_icon.icns)
    set_source_files_properties(${APP_ICON_MACOSX} PROPERTIES
        MACOSX_PACKAGE_LOCATION "Resources")
    
    add_executable(${PROJECT_NAME} MACOSX_BUNDLE
        ${ALL_SOURCES}
        ${QM_FILES}
        ${RESOURCE_FILES}
        ${APP_ICON_MACOSX}
    )
    
    # Настройки Info.plist для macOS
    set_target_properties(${PROJECT_NAME} PROPERTIES
        MACOSX_BUNDLE_GUI_IDENTIFIER "dev.rupie.messenger"
        MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
        MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION}
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/cmake/MacOSXBundleInfo.plist.in"
    )
    
else()
    # На Linux создаем обычное GUI приложение
    add_executable(${PROJECT_NAME}
        ${ALL_SOURCES}
        ${QM_FILES}
        ${RESOURCE_FILES}
    )
endif()

# ============================================
# INCLUDE DIRECTORIES
# ============================================

target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/src/core
    ${CMAKE_CURRENT_SOURCE_DIR}/src/network
    ${CMAKE_CURRENT_SOURCE_DIR}/src/crypto
    ${CMAKE_CURRENT_SOURCE_DIR}/src/database
    ${CMAKE_CURRENT_SOURCE_DIR}/src/auth
    ${CMAKE_CURRENT_SOURCE_DIR}/src/models
    ${CMAKE_CURRENT_SOURCE_DIR}/src/utils
    ${CMAKE_CURRENT_SOURCE_DIR}/src/ui
)

# Добавляем libsodium include только если найден
if(SODIUM_INCLUDE_DIRS)
    target_include_directories(${PROJECT_NAME} PRIVATE ${SODIUM_INCLUDE_DIRS})
endif()

# ============================================
# ЛИНКОВКА БИБЛИОТЕК
# ============================================

# Qt6 библиотеки
target_link_libraries(${PROJECT_NAME} PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Network
    Qt6::Sql
)

# libsodium (если найден)
if(SODIUM_LIBRARIES)
    target_link_libraries(${PROJECT_NAME} PRIVATE ${SODIUM_LIBRARIES})
    target_compile_definitions(${PROJECT_NAME} PRIVATE HAS_SODIUM=1)
else()
    target_compile_definitions(${PROJECT_NAME} PRIVATE HAS_SODIUM=0)
    message(WARNING "Building without libsodium - crypto features disabled")
endif()

# SQLite (если найден отдельно)
if(SQLite3_FOUND)
    target_link_libraries(${PROJECT_NAME} PRIVATE SQLite::SQLite3)
endif()

# ============================================
# КОМПЛЕКТАЦИЯ (DEPLOYMENT)
# ============================================

# Автоматическая комплектация Qt (для Windows/macOS)
if(WIN32)
    # Используем windeployqt для копирования Qt DLL
    find_program(WINDEPLOYQT_EXECUTABLE windeployqt)
    if(WINDEPLOYQT_EXECUTABLE)
        add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
            COMMAND ${WINDEPLOYQT_EXECUTABLE}
                --no-translations
                --no-system-d3d-compiler
                --no-opengl-sw
                $<TARGET_FILE:${PROJECT_NAME}>
            COMMENT "Deploying Qt dependencies..."
        )
    endif()
    
elseif(APPLE)
    # Используем macdeployqt для создания .app bundle
    find_program(MACDEPLOYQT_EXECUTABLE macdeployqt)
    if(MACDEPLOYQT_EXECUTABLE)
        add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
            COMMAND ${MACDEPLOYQT_EXECUTABLE}
                $<TARGET_FILE_DIR:${PROJECT_NAME}>/../..
                -qmldir=${CMAKE_CURRENT_SOURCE_DIR}
            COMMENT "Deploying Qt dependencies for macOS..."
        )
    endif()
endif()

# ============================================
# УСТАНОВКА (INSTALL)
# ============================================

# Установка исполняемого файла
install(TARGETS ${PROJECT_NAME}
    BUNDLE DESTINATION .
    RUNTIME DESTINATION bin
    LIBRARY DESTINATION lib
)

# Установка ресурсов (опционально)
install(DIRECTORY resources/
    DESTINATION share/${PROJECT_NAME}/resources
    FILES_MATCHING
        PATTERN "*.qss"
        PATTERN "*.json"
        PATTERN "*.png"
        PATTERN "*.wav"
)

# Установка переводов (опционально)
install(FILES ${QM_FILES}
    DESTINATION share/${PROJECT_NAME}/translations
)

# ============================================
# ТЕСТЫ (TESTING)
# ============================================

# Включаем поддержку тестирования
option(BUILD_TESTS "Build test executables" OFF)

if(BUILD_TESTS)
    enable_testing()
    
    # Тест криптографии
    add_executable(test_crypto
        tools/test_crypto.cpp
        ${CRYPTO_SOURCES}
        ${UTILS_SOURCES}
    )
    target_link_libraries(test_crypto PRIVATE
        Qt6::Core
        ${SODIUM_LIBRARIES}
    )
    target_include_directories(test_crypto PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${SODIUM_INCLUDE_DIRS}
    )
    add_test(NAME CryptoTest COMMAND test_crypto)
    
    # Тест сети
    add_executable(test_network
        tools/test_network.cpp
        ${NETWORK_SOURCES}
        ${CRYPTO_SOURCES}
        ${UTILS_SOURCES}
    )
    target_link_libraries(test_network PRIVATE
        Qt6::Core
        Qt6::Network
        ${SODIUM_LIBRARIES}
    )
    target_include_directories(test_network PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${SODIUM_INCLUDE_DIRS}
    )
    add_test(NAME NetworkTest COMMAND test_network)
    
    # Тест базы данных
    add_executable(test_database
        tools/test_database.cpp
        ${DATABASE_SOURCES}
        ${CRYPTO_SOURCES}
        ${MODEL_SOURCES}
        ${UTILS_SOURCES}
    )
    target_link_libraries(test_database PRIVATE
        Qt6::Core
        Qt6::Sql
        ${SODIUM_LIBRARIES}
    )
    target_include_directories(test_database PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${SODIUM_INCLUDE_DIRS}
    )
    add_test(NAME DatabaseTest COMMAND test_database)
    
    message(STATUS "Tests enabled. Run 'ctest' to execute tests.")
endif()

# ============================================
# УТИЛИТЫ (TOOLS)
# ============================================

# Утилита генерации тестового профиля
option(BUILD_TOOLS "Build utility tools" OFF)

if(BUILD_TOOLS)
    add_executable(generate_test_profile
        tools/generate_test_profile.cpp
    )
    target_link_libraries(generate_test_profile PRIVATE
        Qt6::Core
        ${SODIUM_LIBRARIES}
    )
    target_include_directories(generate_test_profile PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${SODIUM_INCLUDE_DIRS}
    )
    
    message(STATUS "Tools enabled. 'generate_test_profile' will be built.")
endif()

# ============================================
# НАСТРОЙКИ ПАКЕТИРОВАНИЯ (CPACK)
# ============================================

set(CPACK_PACKAGE_NAME "RUPIE_Messenger")
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
set(CPACK_PACKAGE_VENDOR "RUPIE")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Anonymous messenger with End-to-End encryption")
set(CPACK_PACKAGE_INSTALL_DIRECTORY "RUPIE Messenger")

# Linux: DEB и RPM пакеты
if(UNIX AND NOT APPLE)
    set(CPACK_GENERATOR "DEB;RPM;TGZ")
    set(CPACK_DEBIAN_PACKAGE_MAINTAINER "RUPIE Team <support@rupie.dev>")
    set(CPACK_DEBIAN_PACKAGE_DEPENDS "libsodium23, libqt6widgets6, libqt6network6, libqt6sql6")
    set(CPACK_RPM_PACKAGE_LICENSE "MIT")
    set(CPACK_RPM_PACKAGE_REQUIRES "libsodium, qt6-qtbase, qt6-qtbase-gui")
endif()

# Windows: NSIS установщик
if(WIN32)
    set(CPACK_GENERATOR "NSIS;ZIP")
    set(CPACK_NSIS_DISPLAY_NAME "RUPIE Messenger ${PROJECT_VERSION}")
    set(CPACK_NSIS_PACKAGE_NAME "RUPIE Messenger")
    set(CPACK_NSIS_INSTALL_ROOT "$PROGRAMFILES64")
    set(CPACK_NSIS_MUI_ICON "${CMAKE_CURRENT_SOURCE_DIR}/resources/icons/app_icon.ico")
    set(CPACK_NSIS_MUI_UNIICON "${CMAKE_CURRENT_SOURCE_DIR}/resources/icons/app_icon.ico")
endif()

# macOS: DMG образ
if(APPLE)
    set(CPACK_GENERATOR "DragNDrop")
    set(CPACK_DMG_VOLUME_NAME "RUPIE Messenger")
    set(CPACK_DMG_DS_STORE "${CMAKE_CURRENT_SOURCE_DIR}/cmake/DS_Store.in")
endif()

include(CPack)

# ============================================
# ВЫВОД ИНФОРМАЦИИ О СБОРКЕ
# ============================================

message(STATUS "========================================")
message(STATUS "RUPIE Messenger Build Configuration")
message(STATUS "========================================")
message(STATUS "Project: ${PROJECT_NAME}")
message(STATUS "Version: ${PROJECT_VERSION}")
message(STATUS "Build type: ${CMAKE_BUILD_TYPE}")
message(STATUS "C++ Standard: ${CMAKE_CXX_STANDARD}")
message(STATUS "Qt6 version: ${Qt6_VERSION}")
message(STATUS "libsodium: ${SODIUM_LIBRARIES}")
message(STATUS "Build tests: ${BUILD_TESTS}")
message(STATUS "Build tools: ${BUILD_TOOLS}")
message(STATUS "========================================")

# ============================================
# ПРИМЕЧАНИЯ ДЛЯ РАЗРАБОТЧИКОВ
# ============================================

# Как собрать проект:
#
# Linux/macOS:
#   mkdir build && cd build
#   cmake .. -DCMAKE_BUILD_TYPE=Release
#   cmake --build .
#   ./RUPIE_Messenger
#
# Windows (Visual Studio):
#   mkdir build && cd build
#   cmake .. -G "Visual Studio 17 2022" -A x64
#   cmake --build . --config Release
#   Release\RUPIE_Messenger.exe
#
# Windows (MinGW):
#   mkdir build && cd build
#   cmake .. -G "MinGW Makefiles"
#   cmake --build .
#   RUPIE_Messenger.exe
#
# С тестами:
#   cmake .. -DBUILD_TESTS=ON
#   cmake --build .
#   ctest
#
# С утилитами:
#   cmake .. -DBUILD_TOOLS=ON
#   cmake --build .
#
# Создать пакет:
#   cpack
#
# Установить:
#   cmake --install . --prefix /usr/local