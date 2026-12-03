cmake_minimum_required(VERSION 3.20)

project(simpleQR LANGUAGES C CXX)

if(NOT WIN32)
    message(FATAL_ERROR "simpleQR can only be built on Windows.")
endif()

if(NOT (MSVC OR (CMAKE_CXX_COMPILER_ID STREQUAL "Clang" AND CMAKE_CXX_SIMULATE_ID STREQUAL "MSVC")))
    message(FATAL_ERROR "Build simpleQR with MSVC or Clang targeting the MSVC ABI.")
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
    third_party/quirc/decode.c
    third_party/quirc/identify.c
    third_party/quirc/quirc.c
    third_party/quirc/version_db.c
)

target_include_directories(simpleQR PRIVATE src third_party/quirc)
target_compile_definitions(simpleQR PRIVATE UNICODE _UNICODE)
target_link_libraries(simpleQR PRIVATE
    user32
    gdi32
    msimg32
    shell32
    ole32
    advapi32
    shlwapi
)

if(MSVC)
    target_compile_options(simpleQR PRIVATE
        /W4
        /permissive-
        $<$<CONFIG:Release,RelWithDebInfo,MinSizeRel>:/O2>
        $<$<AND:$<CXX_COMPILER_ID:MSVC>,$<CONFIG:Release,RelWithDebInfo,MinSizeRel>>:/GL>
    )
    target_link_options(simpleQR PRIVATE
        $<$<AND:$<CXX_COMPILER_ID:MSVC>,$<CONFIG:Release,RelWithDebInfo,MinSizeRel>>:/LTCG>
        $<$<CONFIG:Release,RelWithDebInfo,MinSizeRel>:/OPT:REF>
        $<$<CONFIG:Release,RelWithDebInfo,MinSizeRel>:/OPT:ICF>
        /MANIFEST:EMBED
        "/MANIFESTINPUT:${CMAKE_CURRENT_SOURCE_DIR}/src/app.manifest"
    )
else()
    target_compile_options(simpleQR PRIVATE
        $<$<COMPILE_LANGUAGE:CXX>:-Wall -Wextra>
        $<$<CONFIG:Release,RelWithDebInfo,MinSizeRel>:-O2>
    )
    target_link_options(simpleQR PRIVATE
        LINKER:/ENTRY:wWinMainCRTStartup
        $<$<CONFIG:Release,RelWithDebInfo,MinSizeRel>:LINKER:/OPT:REF,/OPT:ICF>
        LINKER:/MANIFEST:EMBED
        "LINKER:/MANIFESTINPUT:${CMAKE_CURRENT_SOURCE_DIR}/src/app.manifest"
    )
endif()

add_custom_command(TARGET simpleQR POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_SOURCE_DIR}/release"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "$<TARGET_FILE:simpleQR>"
        "${CMAKE_CURRENT_SOURCE_DIR}/release/simpleQR-install.exe"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "$<TARGET_FILE:simpleQR>"
        "${CMAKE_CURRENT_SOURCE_DIR}/release/simpleQR-uninstall.exe"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "$<TARGET_FILE:simpleQR>"
        "${CMAKE_CURRENT_SOURCE_DIR}/release/simpleQR.exe"
    COMMENT "Copying release artifacts to /release"
)
