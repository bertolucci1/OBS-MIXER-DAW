cmake_minimum_required(VERSION 3.22...3.31)
project(obs-daw-workspace LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# ----------------------------------------------------------------------------
# Qt6 Dependencies (Using Local OBS Qt6 SDK if available)
# ----------------------------------------------------------------------------
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/qt6/lib/cmake/Qt6/Qt6Config.cmake")
    list(PREPEND CMAKE_PREFIX_PATH "${CMAKE_CURRENT_SOURCE_DIR}/qt6")
endif()

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Network)

# ----------------------------------------------------------------------------
# Source Files
# ----------------------------------------------------------------------------
set(DAW_SOURCES
    src/obs-daw-plugin.cpp
    src/daw-main-workspace.hpp
    src/daw-main-workspace.cpp
    src/daw-channel-strip.hpp
    src/daw-channel-strip.cpp
    src/daw-compact-strip.hpp
    src/daw-compact-strip.cpp
    src/daw-insert-rack.hpp
    src/daw-insert-rack.cpp
    src/daw-plugin-picker.hpp
    src/daw-plugin-picker.cpp
    src/daw-meter-widget.hpp
    src/daw-meter-widget.cpp
    src/marshall-code-controller.hpp
    src/marshall-code-controller.cpp
    src/marshall-code-editor.hpp
    src/marshall-code-editor.cpp
    src/daw-template-manager.hpp
    src/daw-template-manager.cpp
    src/daw-resources.qrc
)

add_library(obs-daw-workspace MODULE ${DAW_SOURCES})

# ----------------------------------------------------------------------------
# Include Directories & OBS Linkage
# ----------------------------------------------------------------------------
target_include_directories(obs-daw-workspace PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

# Standalone build against installed OBS Studio
set(OBS_HEADERS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/obs-src" CACHE PATH "Path to OBS Studio source headers")
set(OBS_INSTALL_DIR "C:/Program Files/obs-studio" CACHE PATH "Path to OBS Studio installation")

target_include_directories(obs-daw-workspace PRIVATE
    ${OBS_HEADERS_DIR}/libobs
    ${OBS_HEADERS_DIR}/libobs/util
    ${OBS_HEADERS_DIR}/frontend/api
)

set(OBS_LIB_DIR "${CMAKE_CURRENT_SOURCE_DIR}/lib")

target_link_directories(obs-daw-workspace PRIVATE
    ${OBS_LIB_DIR}
    "${OBS_INSTALL_DIR}/bin/64bit"
)

target_link_libraries(obs-daw-workspace PRIVATE
    obs
    obs-frontend-api
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Network
)

# Windows Multimedia MIDI library for Marshall CODE USB MIDI control
if(WIN32)
    target_link_libraries(obs-daw-workspace PRIVATE winmm)
endif()

# Compiler specific definitions
if(MSVC)
    target_compile_definitions(obs-daw-workspace PRIVATE
        UNICODE
        _UNICODE
        _CRT_SECURE_NO_WARNINGS
    )
    target_compile_options(obs-daw-workspace PRIVATE /W4 /utf-8 /wd4201 /wd4996 /wd4458 /wd4100)
endif()

# ----------------------------------------------------------------------------
# Installation Target
# ----------------------------------------------------------------------------
if(NOT DEFINED OBS_PLUGIN_DESTINATION)
    set(OBS_PLUGIN_DESTINATION "C:/Program Files/obs-studio/obs-plugins/64bit")
endif()

install(TARGETS obs-daw-workspace
    RUNTIME DESTINATION "${OBS_PLUGIN_DESTINATION}"
    LIBRARY DESTINATION "${OBS_PLUGIN_DESTINATION}"
)
