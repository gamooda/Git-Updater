cmake_minimum_required(VERSION 3.24)
project(GitUpdater VERSION 0.4.20 LANGUAGES CXX)
if(WIN32)
    enable_language(RC)
endif()
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)
find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Widgets Network Svg Concurrent)
qt_add_executable(Git-Updater WIN32
    src/main.cpp src/backend.cpp src/backend.h
    src/gamemanager.cpp src/gamemanager.h
    src/appwindow.cpp src/appwindow.h
    src/authlog.cpp src/authlog.h
    src/iconfactory.cpp src/iconfactory.h
    resources/resources.qrc
)
target_link_libraries(Git-Updater PRIVATE Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Network Qt6::Svg Qt6::Concurrent)
target_compile_definitions(Git-Updater PRIVATE APP_VERSION="${PROJECT_VERSION}" APP_REPOSITORY="gamooda/Git-Updater")
if(MSVC)
    target_compile_options(Git-Updater PRIVATE /W4 /permissive- /utf-8 /EHsc)
    target_link_options(Git-Updater PRIVATE /SUBSYSTEM:WINDOWS)
else()
    target_compile_options(Git-Updater PRIVATE -Wall -Wextra -Wpedantic)
endif()
set_target_properties(Git-Updater PROPERTIES OUTPUT_NAME "Git-Updater" WIN32_EXECUTABLE TRUE)
if(WIN32)
    file(TO_CMAKE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/resources/app.ico" APP_ICON_PATH)
    set(APP_ICON_RC "${CMAKE_CURRENT_BINARY_DIR}/Git-Updater-icon.rc")
    file(WRITE "${APP_ICON_RC}" "IDI_ICON1 ICON \"${APP_ICON_PATH}\"\n")
    target_sources(Git-Updater PRIVATE "${APP_ICON_RC}")
endif()
include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 6.8 REQUIRED COMPONENTS Test)
    qt_add_executable(Git-Updater-Tests tests/test_backend.cpp src/backend.cpp src/backend.h src/gamemanager.cpp src/gamemanager.h src/authlog.cpp src/authlog.h)
    target_include_directories(Git-Updater-Tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(Git-Updater-Tests PRIVATE Qt6::Core Qt6::Gui Qt6::Network Qt6::Test)
    add_test(NAME Git-Updater-Tests COMMAND Git-Updater-Tests)
endif()


option(BUILD_SCREENSHOT_CAPTURE "Build the documentation screenshot capture tool" OFF)
if(BUILD_SCREENSHOT_CAPTURE)
    qt_add_executable(Git-Updater-Screenshot-Capture
        tools/capture_screenshots.cpp
        src/appwindow.cpp src/appwindow.h
        src/backend.cpp src/backend.h
        src/gamemanager.cpp src/gamemanager.h
        src/authlog.cpp src/authlog.h
        src/iconfactory.cpp src/iconfactory.h
        resources/resources.qrc
    )
    target_include_directories(Git-Updater-Screenshot-Capture PRIVATE \${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_compile_definitions(Git-Updater-Screenshot-Capture PRIVATE
        GIT_UPDATER_SCREENSHOT_MODE=1
        APP_VERSION="\${PROJECT_VERSION}"
        APP_REPOSITORY="gamooda/Git-Updater"
    )
    target_link_libraries(Git-Updater-Screenshot-Capture PRIVATE
        Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Network Qt6::Svg Qt6::Concurrent
    )
    if(MSVC)
        target_compile_options(Git-Updater-Screenshot-Capture PRIVATE /W4 /permissive- /utf-8 /EHsc)
    endif()
endif()
