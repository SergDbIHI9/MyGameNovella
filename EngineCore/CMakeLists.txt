cmake_minimum_required(VERSION 3.20)
project(EngineCore LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(WIN32)
    # На Windows используем предсобранную SFML 3.1 из репозитория.
    set(SFML_DIR "${CMAKE_CURRENT_SOURCE_DIR}/SFML/lib/cmake/SFML")
    find_package(SFML 3 REQUIRED COMPONENTS Graphics Window System Audio)
else()
    # Включаем PIC и скрытую видимость символов для всех статических зависимостей,
    # чтобы встроенные SFML / FreeType / FLAC / Vorbis не конфликтовали с Avalonia/SkiaSharp.
    set(CMAKE_POSITION_INDEPENDENT_CODE ON)
    set(CMAKE_C_VISIBILITY_PRESET hidden)
    set(CMAKE_CXX_VISIBILITY_PRESET hidden)
    set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)
    set(CMAKE_BUILD_RPATH "$ORIGIN")
    set(CMAKE_INSTALL_RPATH "$ORIGIN")

    option(ENGINECORE_PORTABLE_LINUX "Build SFML 3.1 and audio/font deps statically into libEngineCore.so" OFF)

    if(NOT ENGINECORE_PORTABLE_LINUX)
        find_package(SFML 3 QUIET COMPONENTS Graphics Window System Audio)
    endif()

    if(ENGINECORE_PORTABLE_LINUX OR NOT SFML_FOUND)
        include(FetchContent)
        set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
        set(SFML_USE_SYSTEM_DEPS OFF CACHE BOOL "" FORCE)
        set(SFML_BUILD_NETWORK OFF CACHE BOOL "" FORCE)
        set(SFML_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
        set(SFML_BUILD_DOC OFF CACHE BOOL "" FORCE)
        set(SFML_BUILD_TEST_SUITE OFF CACHE BOOL "" FORCE)
        FetchContent_Declare(
            SFML
            GIT_REPOSITORY https://github.com/SFML/SFML.git
            GIT_TAG 3.1.0
            GIT_SHALLOW TRUE
        )
        FetchContent_MakeAvailable(SFML)
    endif()
endif()

add_library(EngineCore SHARED EngineCore.cpp Puzzle2D.hpp)

if(MSVC)
    # Принудительно включаем UTF-8 для MSVC, чтобы русские строки в C++17 корректно отображались в SFML.
    target_compile_options(EngineCore PRIVATE /utf-8)
else()
    # На Linux экспортируем только функции с макросом EXPORT и прописываем RPATH=$ORIGIN.
    set_target_properties(EngineCore PROPERTIES
        POSITION_INDEPENDENT_CODE ON
        CXX_VISIBILITY_PRESET hidden
        BUILD_RPATH "$ORIGIN"
        INSTALL_RPATH "$ORIGIN"
    )
    target_compile_options(EngineCore PRIVATE -fPIC)
    if(ENGINECORE_PORTABLE_LINUX OR NOT SFML_FOUND)
        # Статически вшиваем libstdc++/libgcc и прячем символы статических библиотек,
        # чтобы libEngineCore.so запускалась на любом Linux (Ubuntu 22.04+, Debian, Arch, Fedora, SteamOS).
        target_link_options(EngineCore PRIVATE -static-libstdc++ -static-libgcc -Wl,--exclude-libs,ALL)
    endif()
endif()

target_link_libraries(EngineCore PRIVATE SFML::Graphics SFML::Window SFML::System SFML::Audio)
