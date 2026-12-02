cmake_minimum_required(VERSION 3.20)

project(simpleQR LANGUAGES CXX)

if(NOT WIN32)
    message(FATAL_ERROR "simpleQR can only be built on Windows.")
endif()

if(NOT MSVC)
    message(FATAL_ERROR "Build simpleQR with MSVC or Clang-CL.")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

add_executable(simpleQR WIN32
    src/capture.cpp
    src/hotkey.cpp
    src/install.cpp
    src/main.cpp
    src/overlay.cpp
    src/qr_decoder.cpp
    src/result_ui.cpp
)

target_include_directories(simpleQR PRIVATE src third_party/quirc)
target_compile_definitions(simpleQR PRIVATE UNICODE _UNICODE)
target_link_libraries(simpleQR PRIVATE user32 shell32)

target_compile_options(simpleQR PRIVATE /W4 /permissive- /O2 /GL)
target_link_options(simpleQR PRIVATE
    /LTCG
    /OPT:REF
    /OPT:ICF
    /MANIFEST:EMBED
    "/MANIFESTINPUT:${CMAKE_CURRENT_SOURCE_DIR}/src/app.manifest"
)
