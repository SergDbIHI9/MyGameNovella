cmake_minimum_required(VERSION 3.20)
project(EngineCore LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(WIN32)
    # На Windows используем предсобранную SFML 3.1 из репозитория.
    set(SFML_DIR "${CMAKE_CURRENT_SOURCE_DIR}/SFML/lib/cmake/SFML")
    find_package(SFML 3 REQUIRED COMPONENTS Graphics Window System Audio)
else()
    # Прописываем RPATH=$ORIGIN для самой библиотеки и собираемых через FetchContent SFML .so
    set(CMAKE_BUILD_RPATH "$ORIGIN")
    set(CMAKE_INSTALL_RPATH "$ORIGIN")
    # На Linux ищем системную SFML 3, а если её нет — автоматически собираем SFML 3.1.0 через FetchContent.
    find_package(SFML 3 QUIET COMPONENTS Graphics Window System Audio)
    if(NOT SFML_FOUND)
        include(FetchContent)
        set(BUILD_SHARED_LIBS ON CACHE BOOL "" FORCE)
        set(SFML_BUILD_NETWORK OFF CACHE BOOL "" FORCE)
        set(SFML_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
        set(SFML_BUILD_DOC OFF CACHE BOOL "" FORCE)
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
    # На Linux экспортируем только функции с макросом EXPORT и прописываем RPATH=$ORIGIN,
    # чтобы libEngineCore.so находила libsfml-*.so.3.1 в той же папке без LD_LIBRARY_PATH.
    set_target_properties(EngineCore PROPERTIES
        POSITION_INDEPENDENT_CODE ON
        CXX_VISIBILITY_PRESET hidden
        BUILD_RPATH "$ORIGIN"
        INSTALL_RPATH "$ORIGIN"
    )
    target_compile_options(EngineCore PRIVATE -fPIC)
endif()

target_link_libraries(EngineCore PRIVATE SFML::Graphics SFML::Window SFML::System SFML::Audio)
