cmake_minimum_required(VERSION 3.10)
project(EngineCore)

set(CMAKE_CXX_STANDARD 17)

set(SFML_DIR "${CMAKE_CURRENT_SOURCE_DIR}/SFML/lib/cmake/SFML")

# ИСПРАВЛЕНИЕ: Добавлен компонент Audio в поиск!
find_package(SFML 3 REQUIRED COMPONENTS Graphics Window System Audio)

add_library(EngineCore SHARED EngineCore.cpp Puzzle2D.hpp)

# Принудительно включаем UTF-8 для MSVC, чтобы русские строки в C++17 корректно отображались в SFML
if(MSVC)
    target_compile_options(EngineCore PRIVATE /utf-8)
endif()

target_link_libraries(EngineCore PRIVATE SFML::Graphics SFML::Window SFML::System SFML::Audio)