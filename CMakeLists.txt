cmake_minimum_required(VERSION 3.24)
project(GitUpdater VERSION 0.4.0 LANGUAGES CXX)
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
    src/iconfactory.cpp src/iconfactory.h
    resources/resources.qrc
)
target_link_libraries(Git-Updater PRIVATE Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Network Qt6::Svg Qt6::Concurrent)
target_compile_definitions(Git-Updater PRIVATE APP_VERSION="0.4.0" APP_REPOSITORY="gamooda/Git-Updater")
if(MSVC)
    target_compile_options(Git-Updater PRIVATE /W4 /permissive- /utf-8 /EHsc)
    target_link_options(Git-Updater PRIVATE /SUBSYSTEM:WINDOWS)
else()
    target_compile_options(Git-Updater PRIVATE -Wall -Wextra -Wpedantic)
endif()
set_target_properties(Git-Updater PROPERTIES OUTPUT_NAME "Git-Updater" WIN32_EXECUTABLE TRUE)
include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 6.8 REQUIRED COMPONENTS Test)
    qt_add_executable(Git-Updater-Tests tests/test_backend.cpp src/backend.cpp src/backend.h src/gamemanager.cpp src/gamemanager.h)
    target_include_directories(Git-Updater-Tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(Git-Updater-Tests PRIVATE Qt6::Core Qt6::Gui Qt6::Network Qt6::Test)
    add_test(NAME Git-Updater-Tests COMMAND Git-Updater-Tests)
endif()
