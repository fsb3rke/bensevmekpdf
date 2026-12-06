cmake_minimum_required(VERSION 3.21)
project(bensevmekpdf LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")

find_package(qpdf CONFIG REQUIRED)
find_package(JPEG REQUIRED)
find_package(ZLIB REQUIRED)
find_package(glfw3 CONFIG REQUIRED)
find_package(imgui CONFIG REQUIRED)
find_package(OpenGL REQUIRED)
find_path(PORTABLE_FILE_DIALOGS_INCLUDE_DIRS "portable-file-dialogs.h" REQUIRED)

add_executable(bensevmekpdf
    src/main.cpp
    src/core/pdf_engine.cpp
    src/i18n/locale.cpp
    src/ui/app.cpp
)

target_include_directories(bensevmekpdf PRIVATE
    src
    ${PORTABLE_FILE_DIALOGS_INCLUDE_DIRS}
)

target_link_directories(bensevmekpdf PRIVATE
    "${CMAKE_BINARY_DIR}/vcpkg_installed/${VCPKG_TARGET_TRIPLET}/lib"
    "${CMAKE_BINARY_DIR}/vcpkg_installed/${VCPKG_TARGET_TRIPLET}/debug/lib"
)

target_link_libraries(bensevmekpdf PRIVATE
    qpdf::libqpdf
    JPEG::JPEG
    ZLIB::ZLIB
    glfw
    imgui::imgui
    OpenGL::GL
)

if(APPLE)
    target_compile_definitions(bensevmekpdf PRIVATE GL_SILENCE_DEPRECATION)
endif()

if(WIN32)
    target_compile_definitions(bensevmekpdf PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
endif()

if(APPLE)
    target_sources(bensevmekpdf PRIVATE src/ui/file_dialog_mac.mm)
    target_link_libraries(bensevmekpdf PRIVATE "-framework Cocoa")
endif()
