cmake_minimum_required(VERSION 3.24)
project(RusfileManager VERSION 0.2.0 LANGUAGES CXX)
if(NOT WIN32 OR NOT MSVC)
    message(FATAL_ERROR "This release targets Windows x64 MSVC")
endif()
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "Qt edition currently targets x64")
endif()
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
find_package(Qt6 REQUIRED COMPONENTS Widgets Concurrent)
get_target_property(qt_type Qt6::Core TYPE)
if(NOT qt_type STREQUAL "STATIC_LIBRARY")
    message(FATAL_ERROR "Static Qt required; no external Qt DLLs allowed")
endif()
find_program(CARGO cargo REQUIRED)
set(RUST_TARGET x86_64-pc-windows-msvc)
set(RUST_DIR "${CMAKE_BINARY_DIR}/rust")
set(RUST_LIB "${RUST_DIR}/${RUST_TARGET}/release/rusfile_core.lib")
add_custom_command(OUTPUT "${RUST_LIB}"
    COMMAND "${CARGO}" build --release --locked --target ${RUST_TARGET} --target-dir "${RUST_DIR}"
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    DEPENDS src/lib.rs Cargo.toml Cargo.lock .cargo/config.toml VERBATIM)
add_custom_target(rusfile_rust DEPENDS "${RUST_LIB}")
qt_add_executable(RusfileManager WIN32 qt/main.cpp)
add_dependencies(RusfileManager rusfile_rust)
target_compile_options(RusfileManager PRIVATE /utf-8
    $<$<CONFIG:Release>:/O1>
    $<$<CONFIG:Release>:/GL>
    $<$<CONFIG:Release>:/Gy>
    $<$<CONFIG:Release>:/Gw>)
# Whole-program optimization of MSVC/Qt code; Rust has its own LTO.
# Keep PE unwind information and the normal Windows loader intact.
target_link_options(RusfileManager PRIVATE
    $<$<CONFIG:Release>:/LTCG>
    $<$<CONFIG:Release>:/OPT:REF>
    $<$<CONFIG:Release>:/OPT:ICF>
    $<$<CONFIG:Release>:/INCREMENTAL:NO>)
target_link_libraries(RusfileManager PRIVATE Qt6::Widgets Qt6::Concurrent "${RUST_LIB}"
    advapi32 bcrypt kernel32 ntdll userenv ws2_32 dbghelp ole32 shell32 user32)
# The app uses Fusion and QPainter-generated icons, not external image loaders.
# Retain the required Windows platform plugin; omit automatic plugin imports.
qt_import_plugins(RusfileManager NO_DEFAULT INCLUDE Qt6::QWindowsIntegrationPlugin)
set_target_properties(RusfileManager PROPERTIES OUTPUT_NAME "RusfileManager-x64")
