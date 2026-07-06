# ============================================
# RUPIE Messenger — CMake Build Configuration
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
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Автоматическая обработка Qt (MOC, UIC, RCC)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

set(CMAKE_INCLUDE_CURRENT_DIR ON)

# ============================================
# НАСТРОЙКИ КОМПИЛЯЦИИ
# ============================================
if(CMAKE_BUILD_TYPE STREQUAL "Release")
    if(MSVC)
        add_compile_options(/O2 /W4)
    else()
        add_compile_options(-O3 -Wall -Wextra -Wpedantic)
    endif()
endif()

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
# --- Qt6 ---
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

message(STATUS "Found Qt6 version: ${Qt6_VERSION}")
message(STATUS "Qt6 path: ${Qt6_DIR}")

# --- libsodium ---
if(WIN32)
    set(PKG_CONFIG_FOUND FALSE)
    message(STATUS "Windows: pkg-config disabled to avoid MinGW conflicts.")
endif()

if(PKG_CONFIG_FOUND)
    pkg_check_modules(SODIUM QUIET libsodium)
endif()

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

# --- SQLite ---
find_package(SQLite3 QUIET)
if(SQLite3_FOUND)
    message(STATUS "Found SQLite3: ${SQLite3_VERSION}")
else()
    message(STATUS "Using Qt bundled SQLite")
endif()

# ============================================
# ИСХОДНЫЕ ФАЙЛЫ
# ============================================
# Core
set(CORE_SOURCES
    src/core/Application.cpp
    src/core/Application.h
    src/core/Config.cpp
    src/core/Config.h
)

# Network
set(NETWORK_SOURCES
    src/network/TcpClient.cpp
    src/network/TcpClient.h
    src/network/NetworkManager.cpp
    src/network/NetworkManager.h
    src/network/MessageProtocol.cpp
    src/network/MessageProtocol.h
)

# Crypto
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

# Database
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

# Auth
set(AUTH_SOURCES
    src/auth/AuthManager.cpp
    src/auth/AuthManager.h
    src/auth/ProfileManager.cpp
    src/auth/ProfileManager.h
)

# Models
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

# Utils
set(UTILS_SOURCES
    src/utils/Logger.cpp
    src/utils/Logger.h
    src/utils/CryptoUtils.cpp
    src/utils/CryptoUtils.h
    src/utils/FileUtils.cpp
    src/utils/FileUtils.h
)

# UI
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

# Main
set(MAIN_SOURCES
    src/main.cpp
)

# All sources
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
# ПЕРЕВОДЫ
# ============================================
set(TS_FILES
    translations/en_US.ts
    translations/ru_RU.ts
    translations/zh_CN.ts
    translations/de_DE.ts
    translations/es_ES.ts
    translations/fr_FR.ts
)

qt6_add_translation(QM_FILES ${TS_FILES})

# ============================================
# РЕСУРСЫ
# ============================================
set(RESOURCE_FILES
    resources/resources.qrc
)

# ============================================
# СОЗДАНИЕ ИСПОЛНЯЕМОГО ФАЙЛА
# ============================================
if(WIN32)
    # Windows: GUI приложение с иконкой
    add_executable(${PROJECT_NAME} WIN32
        ${ALL_SOURCES}
        ${QM_FILES}
        ${RESOURCE_FILES}
    )
    
    # Добавляем .rc файл с иконкой для Windows
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/resources/icons/app_icon.rc")
        target_sources(${PROJECT_NAME} PRIVATE resources/icons/app_icon.rc)
        message(STATUS "Using Windows icon: resources/icons/app_icon.rc")
    elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/resources/icons/app_icon.ico")
        # Если .rc файла нет, создаем его автоматически
        set(WIN_ICON_FILE "${CMAKE_CURRENT_BINARY_DIR}/app_icon.rc")
        file(WRITE ${WIN_ICON_FILE} "IDI_ICON1 ICON \"${CMAKE_CURRENT_SOURCE_DIR}/resources/icons/app_icon.ico\"\n")
        target_sources(${PROJECT_NAME} PRIVATE ${WIN_ICON_FILE})
        message(STATUS "Using Windows icon: resources/icons/app_icon.ico")
    endif()
    
elseif(APPLE)
    # macOS: .app bundle с иконкой
    set(MACOSX_BUNDLE_ICON_FILE app_icon.icns)
    
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/resources/icons/app_icon.icns")
        set(APP_ICON_MACOSX resources/icons/app_icon.icns)
        set_source_files_properties(${APP_ICON_MACOSX} PROPERTIES
            MACOSX_PACKAGE_LOCATION "Resources"
        )
    endif()
    
    add_executable(${PROJECT_NAME} MACOSX_BUNDLE
        ${ALL_SOURCES}
        ${QM_FILES}
        ${RESOURCE_FILES}
        ${APP_ICON_MACOSX}
    )
    
    set_target_properties(${PROJECT_NAME} PROPERTIES
        MACOSX_BUNDLE_GUI_IDENTIFIER "dev.rupie.messenger"
        MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
        MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION}
        MACOSX_BUNDLE_ICON_FILE "app_icon.icns"
    )
    
else()
    # Linux: обычное GUI приложение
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

if(SODIUM_INCLUDE_DIRS)
    target_include_directories(${PROJECT_NAME} PRIVATE ${SODIUM_INCLUDE_DIRS})
endif()

# ============================================
# ЛИНКОВКА БИБЛИОТЕК
# ============================================
target_link_libraries(${PROJECT_NAME} PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Network
    Qt6::Sql
)

if(SODIUM_LIBRARIES)
    target_link_libraries(${PROJECT_NAME} PRIVATE ${SODIUM_LIBRARIES})
    target_compile_definitions(${PROJECT_NAME} PRIVATE HAS_SODIUM=1)
else()
    target_compile_definitions(${PROJECT_NAME} PRIVATE HAS_SODIUM=0)
    message(WARNING "Building without libsodium - crypto features disabled")
endif()

if(SQLite3_FOUND)
    target_link_libraries(${PROJECT_NAME} PRIVATE SQLite::SQLite3)
endif()

# ============================================
# КОМПЛЕКТАЦИЯ (DEPLOYMENT)
# ============================================
if(WIN32)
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
# УСТАНОВКА
# ============================================
install(TARGETS ${PROJECT_NAME}
    BUNDLE DESTINATION .
    RUNTIME DESTINATION bin
    LIBRARY DESTINATION lib
)

install(DIRECTORY resources/
    DESTINATION share/${PROJECT_NAME}/resources
    FILES_MATCHING
        PATTERN "*.qss"
        PATTERN "*.json"
        PATTERN "*.png"
        PATTERN "*.wav"
)

install(FILES ${QM_FILES}
    DESTINATION share/${PROJECT_NAME}/translations
)

# ============================================
# ТЕСТЫ
# ============================================
option(BUILD_TESTS "Build test executables" OFF)
if(BUILD_TESTS)
    enable_testing()
    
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
    
    message(STATUS "Tests enabled. Run 'ctest' to execute tests.")
endif()

# ============================================
# ПАКЕТИРОВАНИЕ (CPACK)
# ============================================
set(CPACK_PACKAGE_NAME "RUPIE_Messenger")
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
set(CPACK_PACKAGE_VENDOR "RUPIE")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Anonymous messenger with End-to-End encryption")
set(CPACK_PACKAGE_INSTALL_DIRECTORY "RUPIE Messenger")

if(WIN32)
    set(CPACK_GENERATOR "NSIS;ZIP")
    set(CPACK_NSIS_DISPLAY_NAME "RUPIE Messenger ${PROJECT_VERSION}")
    set(CPACK_NSIS_PACKAGE_NAME "RUPIE Messenger")
    set(CPACK_NSIS_INSTALL_ROOT "$PROGRAMFILES64")
    
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/resources/icons/app_icon.ico")
        set(CPACK_NSIS_MUI_ICON "${CMAKE_CURRENT_SOURCE_DIR}/resources/icons/app_icon.ico")
        set(CPACK_NSIS_MUI_UNIICON "${CMAKE_CURRENT_SOURCE_DIR}/resources/icons/app_icon.ico")
    endif()
endif()

include(CPack)

# ============================================
# ВЫВОД ИНФОРМАЦИИ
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
message(STATUS "========================================")