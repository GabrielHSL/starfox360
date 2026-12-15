cmake_minimum_required(VERSION 3.25)

if (NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "RelWithDebInfo" CACHE STRING
            "Build type options: Debug Release RelWithDebInfo MinSizeRel" FORCE)
endif ()

project(foxhollow LANGUAGES C CXX VERSION 1.0.19)

option(FOXHOLLOW_DEBUG_SHORTCUTS "Enable Foxhollow development shortcuts" ON)
option(FOXHOLLOW_DEBUG_INPUT_TIMING "Build the input timing overlay into the performance overlay" OFF)

if (APPLE)
    enable_language(OBJC OBJCXX)
    if (NOT CMAKE_OSX_SYSROOT)
        execute_process(COMMAND xcrun --sdk macosx --show-sdk-path
                OUTPUT_VARIABLE CMAKE_OSX_SYSROOT
                OUTPUT_STRIP_TRAILING_WHITESPACE)
    endif ()
endif ()

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if (MSVC)
    set(FOXHOLLOW_C_DIALECT_FLAGS /clang:-std=gnu11 /clang:-fsigned-char /clang:-fcommon)
    set(FOXHOLLOW_CXX_DIALECT_FLAGS /clang:-fsigned-char)
    set(FOXHOLLOW_NO_WARN_FLAGS /w -Wno-error=incompatible-pointer-types)
    set(FOXHOLLOW_FORCE_INCLUDE_FLAGS /FI${CMAKE_CURRENT_SOURCE_DIR}/port/include/foxhollow_compat.h)
else ()
    set(FOXHOLLOW_C_DIALECT_FLAGS -std=gnu11 -fsigned-char -fcommon)
    set(FOXHOLLOW_CXX_DIALECT_FLAGS -fsigned-char)
    set(FOXHOLLOW_NO_WARN_FLAGS -w -Wno-error=incompatible-pointer-types)
    set(FOXHOLLOW_FORCE_INCLUDE_FLAGS -include ${CMAKE_CURRENT_SOURCE_DIR}/port/include/foxhollow_compat.h)
endif ()

if (CMAKE_SYSTEM_PROCESSOR MATCHES "^(arm64|aarch64|ARM64)$")
    set(FOXHOLLOW_PATCH_ENTRY_NOPS 4)
else ()
    set(FOXHOLLOW_PATCH_ENTRY_NOPS 16)
endif ()
if (MSVC)
    set(FOXHOLLOW_PATCHABLE_ENTRY_FLAGS /clang:-fpatchable-function-entry=${FOXHOLLOW_PATCH_ENTRY_NOPS})
else ()
    set(FOXHOLLOW_PATCHABLE_ENTRY_FLAGS -fpatchable-function-entry=${FOXHOLLOW_PATCH_ENTRY_NOPS})
endif ()

if (XSDK)
    message(STATUS "Foxhollow: XSDK target (Xbox 360), bring-up build")
    set(MUSYX_ENABLE_SDL OFF CACHE BOOL "" FORCE)
    set(MUSYX_ENABLE_DEBUGGER OFF CACHE BOOL "" FORCE)
    add_subdirectory(extern/musyx EXCLUDE_FROM_ALL)

    option(FOXHOLLOW_AURORA_GX "XSDK: draw GX through aurora-xenon/vulkan4xenon instead of the PM4 fallback" OFF)
    set(FOXHOLLOW_AURORA_BACKEND "vulkan4xenon" CACHE STRING "Aurora GX backend when FOXHOLLOW_AURORA_GX (vulkan4xenon|null diagnostic)")
    if (FOXHOLLOW_AURORA_GX)
        set(FOXHOLLOW_AURORA_XENON_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../refs/aurora-xenon" CACHE PATH "aurora-xenon checkout")
        set(FOXHOLLOW_VULKAN4XENON_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../refs/vulkan4xenon" CACHE PATH "vulkan4xenon checkout (built)")
        set(FOXHOLLOW_GLSLANG_XENON_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../refs/glslang-xenon" CACHE PATH "glslang-xenon checkout")
        set(FOXHOLLOW_SDL3_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../refs/SDL-xenon/build-xsdk" CACHE PATH "SDL-xenon build dir (SDL3Config.cmake)")
        foreach (_fh_dir IN ITEMS FOXHOLLOW_AURORA_XENON_DIR FOXHOLLOW_VULKAN4XENON_DIR FOXHOLLOW_GLSLANG_XENON_DIR FOXHOLLOW_SDL3_DIR)
            if (NOT IS_DIRECTORY "${${_fh_dir}}")
                message(FATAL_ERROR "FOXHOLLOW_AURORA_GX: ${_fh_dir}='${${_fh_dir}}' not found; clone xenosworks aurora-xenon/glslang-xenon/SDL-xenon/vulkan4xenon into refs/ (see docs/STATUS.md Marco 4A)")
            endif ()
        endforeach ()
        set(AURORA_GFX_BACKEND ${FOXHOLLOW_AURORA_BACKEND} CACHE STRING "" FORCE)
        set(AURORA_ENABLE_DVD OFF CACHE BOOL "" FORCE)
        set(AURORA_ENABLE_CARD OFF CACHE BOOL "" FORCE)
        set(AURORA_ENABLE_THP OFF CACHE BOOL "" FORCE)
        set(AURORA_ENABLE_RMLUI OFF CACHE BOOL "" FORCE)
        set(AURORA_SDL3_PROVIDER system CACHE STRING "" FORCE)
        set(SDL3_DIR "${FOXHOLLOW_SDL3_DIR}" CACHE PATH "" FORCE)
        set(AURORA_VERTEX_POOL_SIZE 2097152 CACHE STRING "" FORCE)
        set(AURORA_UNIFORM_POOL_SIZE 4194304 CACHE STRING "" FORCE)
        set(AURORA_INDEX_POOL_SIZE 1048576 CACHE STRING "" FORCE)
        set(AURORA_STORAGE_POOL_SIZE 2097152 CACHE STRING "" FORCE)
        set(AURORA_TEXTURE_UPLOAD_POOL_SIZE 8388608 CACHE STRING "" FORCE)
        set(AURORA_INDEX_PATTERN_VERTICES 4096 CACHE STRING "" FORCE)
        set(AURORA_TEXTURE_CONTENT_CACHE_BYTES 16777216 CACHE STRING "" FORCE)
        set(AURORA_TEXTURE_PRECONVERT_READY_BYTES 16777216 CACHE STRING "" FORCE)
        set(AURORA_TEXTURE_PRECONVERT_QUEUE_BYTES 8388608 CACHE STRING "" FORCE)
        add_library(vulkan4xenon STATIC IMPORTED)
        set_target_properties(vulkan4xenon PROPERTIES
                IMPORTED_LOCATION "${FOXHOLLOW_VULKAN4XENON_DIR}/build/libvulkan4xenon.a"
                INTERFACE_INCLUDE_DIRECTORIES "${FOXHOLLOW_VULKAN4XENON_DIR}/include;${FOXHOLLOW_VULKAN4XENON_DIR}/third_party/vulkan-headers/include")
        set(ENABLE_OPT OFF CACHE BOOL "" FORCE)
        set(ENABLE_HLSL OFF CACHE BOOL "" FORCE)
        set(ENABLE_GLSLANG_BINARIES OFF CACHE BOOL "" FORCE)
        set(GLSLANG_TESTS OFF CACHE BOOL "" FORCE)
        set(BUILD_EXTERNAL OFF CACHE BOOL "" FORCE)
        set(GLSLANG_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
        add_subdirectory("${FOXHOLLOW_GLSLANG_XENON_DIR}" glslang EXCLUDE_FROM_ALL)
        add_subdirectory("${FOXHOLLOW_AURORA_XENON_DIR}" aurora-xenon EXCLUDE_FROM_ALL)
        if (TARGET aurora_mtx)
            target_compile_definitions(aurora_mtx PRIVATE MTX_USE_PS=1)
        endif ()
    endif ()

    add_library(foxhollow_xsdk_thp OBJECT
            extern/aurora/lib/dolphin/thp/THPAudio.cpp
            extern/aurora/lib/dolphin/thp/THPDec.cpp)
    set(FOXHOLLOW_XSDK_THP_COMPAT_DIR "${CMAKE_CURRENT_BINARY_DIR}/foxhollow_xsdk_thp_compat")
    file(MAKE_DIRECTORY "${FOXHOLLOW_XSDK_THP_COMPAT_DIR}/fmt")
    file(WRITE "${FOXHOLLOW_XSDK_THP_COMPAT_DIR}/fmt/base.h"
            "#pragma once\n#include <string_view>\nnamespace fmt { template <typename... T> using format_string = const char*; struct format_context { using iterator = char*; }; template <typename T> struct formatter {}; }\n")
    file(WRITE "${FOXHOLLOW_XSDK_THP_COMPAT_DIR}/fmt/format.h"
            "#pragma once\n#include <string>\n#include <utility>\nnamespace fmt { template <typename... T> std::string format(const char*, T&&...) { return {}; } }\n")
    target_include_directories(foxhollow_xsdk_thp BEFORE PUBLIC
            "${FOXHOLLOW_XSDK_THP_COMPAT_DIR}" extern/aurora/include)
    target_compile_definitions(foxhollow_xsdk_thp PUBLIC AURORA TARGET_PC)
    target_compile_options(foxhollow_xsdk_thp PRIVATE ${FOXHOLLOW_CXX_DIALECT_FLAGS} ${FOXHOLLOW_NO_WARN_FLAGS})

    set(FOXHOLLOW_XSDK_PORT_SOURCES
            port/src/aram_shim.c
            port/src/cache_shim.c
            port/src/foxhollow_config.c
            port/src/foxhollow_autosave.c
            port/src/foxhollow_menu.c
            port/src/foxhollow_quit.c
            port/src/game_data_gen.c
            port/src/game_endian.c
            port/src/game_math_port.c
            port/src/gx_shim.c
            port/src/model_anim_joints.c
            port/src/os_font_shim.c
            port/src/os_msg_shim.c
            port/src/os_stopwatch_shim.c
            port/src/os_thread_shim.c
            port/src/ppc_shim.c
            port/src/xsdk/gx_stub.c
            port/src/xsdk/gx_frame.c
            port/src/xsdk/gx_state.c
            port/src/xsdk/gx_capture.c
            port/src/xsdk/gx_matrix.c
            port/src/xsdk/gx_attributes.c
            port/src/xsdk/gx_vertex_stream.c
            port/src/xsdk/gx_texture.c
            port/src/xsdk/gx_tev.c
            port/src/xsdk/gx_draw.c
            port/src/xsdk/gx_pm4_demo.c
            port/src/xsdk/dvd_fs.c
            port/src/xsdk/game_boot_diag.c
            port/src/xsdk/runtime_stub.c
            extern/aurora/lib/dolphin/mtx/mtx.c
            extern/aurora/lib/dolphin/mtx/mtx44.c
            extern/aurora/lib/dolphin/mtx/mtxstack.c
            extern/aurora/lib/dolphin/mtx/mtxvec.c
            extern/aurora/lib/dolphin/mtx/quat.c
            extern/aurora/lib/dolphin/mtx/vec.c)
    if (FOXHOLLOW_AURORA_GX)
        list(FILTER FOXHOLLOW_XSDK_PORT_SOURCES EXCLUDE REGEX "gx_(stub|frame|state|capture|matrix|attributes|vertex_stream|texture|tev|draw|pm4_demo)\\.c$")
    endif ()
    set_source_files_properties(port/src/xsdk/runtime_stub.c PROPERTIES COMPILE_DEFINITIONS
            "THPAudioDecode=fhTHPAudioDecodeStub;THPInit=fhTHPInitStub;THPVideoDecode=fhTHPVideoDecodeStub")
    add_library(foxhollow_port STATIC ${FOXHOLLOW_XSDK_PORT_SOURCES})
    target_sources(foxhollow_port PRIVATE $<TARGET_OBJECTS:foxhollow_xsdk_thp>)
    target_include_directories(foxhollow_port PUBLIC
            port/include
            port/src
            extern/aurora/include
            extern/musyx/include
            game/include
            game)
    target_compile_definitions(foxhollow_port PUBLIC AURORA TARGET_PC)
    target_link_libraries(foxhollow_port PUBLIC musyx)
    if (FOXHOLLOW_AURORA_GX)
        target_compile_definitions(foxhollow_port PUBLIC FOXHOLLOW_AURORA_GX)
        if (FOXHOLLOW_AURORA_BACKEND STREQUAL "null")
            target_compile_definitions(foxhollow_port PUBLIC FOXHOLLOW_AURORA_NULL)
        endif ()
        target_link_libraries(foxhollow_port PUBLIC aurora::gx aurora::vi)
    endif ()
    target_compile_options(foxhollow_port PRIVATE ${FOXHOLLOW_C_DIALECT_FLAGS} ${FOXHOLLOW_NO_WARN_FLAGS})

    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS port/compiling.txt)
    file(STRINGS ${CMAKE_CURRENT_SOURCE_DIR}/port/compiling.txt FOXHOLLOW_GAME_SOURCES)
    list(FILTER FOXHOLLOW_GAME_SOURCES EXCLUDE REGEX "^ *(#|$)")
    list(FILTER FOXHOLLOW_GAME_SOURCES EXCLUDE REGEX "main/zlb\\.c$")
    list(TRANSFORM FOXHOLLOW_GAME_SOURCES PREPEND ${CMAKE_CURRENT_SOURCE_DIR}/game/src/)
    add_library(game STATIC ${FOXHOLLOW_GAME_SOURCES} port/src/xsdk/zlb_stub.c)
    target_include_directories(game PRIVATE
            port/include
            extern/aurora/include
            game/include
            game
            extern/musyx/include)
    target_link_libraries(game PRIVATE musyx)
    target_compile_definitions(game PRIVATE BUILD_VERSION=0 VERSION_GSAE01 NDEBUG=1 AURORA TARGET_PC)
    target_compile_options(game PRIVATE
            ${FOXHOLLOW_C_DIALECT_FLAGS} ${FOXHOLLOW_NO_WARN_FLAGS} ${FOXHOLLOW_FORCE_INCLUDE_FLAGS})

    add_executable(foxhollow src/xsdk_main.c $<TARGET_OBJECTS:foxhollow_xsdk_thp>)
    target_include_directories(foxhollow PRIVATE port/include extern/aurora/include)
    target_compile_definitions(foxhollow PRIVATE FOXHOLLOW_VERSION="${PROJECT_VERSION}")
    target_link_libraries(foxhollow PRIVATE foxhollow_port game)
    if (FOXHOLLOW_AURORA_GX)
        target_include_directories(foxhollow BEFORE PRIVATE "${FOXHOLLOW_AURORA_XENON_DIR}/include")
    endif ()
    set_property(TARGET foxhollow APPEND PROPERTY LINK_DEPENDS
            "${XSDK_ROOT}/build/libxsdk.a" "${XSDK_ROOT}/src/xsdk.ld")
    add_custom_command(TARGET foxhollow POST_BUILD
            COMMAND sh -c "'${CMAKE_OBJDUMP}' -d '$<TARGET_FILE:foxhollow>' | python3 '${XSDK_ROOT}/tools/xenia_scan.py'"
            COMMAND python3 "${XSDK_ROOT}/tools/elf2xex.py" --title-id 0x53464158 "$<TARGET_FILE:foxhollow>" "$<TARGET_FILE_DIR:foxhollow>/foxhollow.xex"
            VERBATIM)
    return()
endif ()

function(foxhollow_link_whole_archive target archive)
    if (APPLE)
        target_link_options(${target} PRIVATE -Wl,-force_load,$<TARGET_FILE:${archive}>)
    elseif (MSVC)
        target_link_options(${target} PRIVATE /WHOLEARCHIVE:$<TARGET_FILE:${archive}> /FORCE:MULTIPLE)
    else ()
        target_link_options(${target} PRIVATE
                -Wl,--whole-archive $<TARGET_FILE:${archive}> -Wl,--no-whole-archive)
    endif ()
endfunction()

set(AURORA_ENABLE_DVD ON CACHE BOOL "" FORCE)
add_subdirectory(extern/aurora EXCLUDE_FROM_ALL)
find_package(nlohmann_json 3 CONFIG QUIET)
add_subdirectory(extern/borealis EXCLUDE_FROM_ALL)
set(MUSYX_ENABLE_SDL OFF CACHE BOOL "" FORCE)
add_subdirectory(extern/musyx EXCLUDE_FROM_ALL)

find_package(ZLIB REQUIRED)

set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS port/compiling.txt)
file(STRINGS ${CMAKE_CURRENT_SOURCE_DIR}/port/compiling.txt FOXHOLLOW_GAME_SOURCES)
list(FILTER FOXHOLLOW_GAME_SOURCES EXCLUDE REGEX "^ *(#|$)")
if (FOXHOLLOW_GAME_SOURCES)
    list(TRANSFORM FOXHOLLOW_GAME_SOURCES PREPEND ${CMAKE_CURRENT_SOURCE_DIR}/game/src/)
    add_library(game STATIC ${FOXHOLLOW_GAME_SOURCES})
    target_include_directories(game PRIVATE port/include extern/aurora/include game/include game)
    target_link_libraries(game PRIVATE ZLIB::ZLIB aurora::core musyx)
    target_compile_definitions(game PRIVATE BUILD_VERSION=0 VERSION_GSAE01 NDEBUG=1)
    target_compile_options(game PRIVATE
            ${FOXHOLLOW_C_DIALECT_FLAGS} ${FOXHOLLOW_NO_WARN_FLAGS} ${FOXHOLLOW_FORCE_INCLUDE_FLAGS}
            ${FOXHOLLOW_PATCHABLE_ENTRY_FLAGS})
endif ()

add_executable(foxhollow src/main.c)
target_include_directories(foxhollow PRIVATE port/include)
target_link_libraries(foxhollow PRIVATE
        ZLIB::ZLIB
        port_shims
        musyx
        aurora::core aurora::gx aurora::main aurora::vi
        aurora::os aurora::pad aurora::dvd aurora::card
        aurora::mtx aurora::si aurora::gd aurora::ms aurora::thp)
if (TARGET game)
    foxhollow_link_whole_archive(foxhollow game)
    add_dependencies(foxhollow game)
    set_target_properties(foxhollow PROPERTIES LINK_DEPENDS $<TARGET_FILE:game>)
endif ()

set_target_properties(foxhollow PROPERTIES ENABLE_EXPORTS ON)

if (APPLE)
    add_custom_command(TARGET foxhollow POST_BUILD
            COMMAND codesign -s - --entitlements
            ${CMAKE_CURRENT_SOURCE_DIR}/debug.entitlements -f $<TARGET_FILE:foxhollow>
            COMMENT "Re-signing with get-task-allow so lldb can attach")
endif ()

include(${CMAKE_CURRENT_SOURCE_DIR}/extern/aurora/cmake/AuroraCopyRuntimeDLLs.cmake)
aurora_copy_runtime_dlls(foxhollow)

file(GLOB FOXHOLLOW_SHIM_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/port/src/*.c)
list(APPEND FOXHOLLOW_SHIM_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/port/src/crash_handler.cpp)
list(APPEND FOXHOLLOW_SHIM_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/port/src/foxhollow_mods.cpp)
list(APPEND FOXHOLLOW_SHIM_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/port/src/foxhollow_hook.cpp)
list(APPEND FOXHOLLOW_SHIM_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/port/src/foxhollow_ui.cpp)
list(APPEND FOXHOLLOW_SHIM_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/port/src/foxhollow_controls.cpp)
list(APPEND FOXHOLLOW_SHIM_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/port/src/foxhollow_splash.cpp)
list(APPEND FOXHOLLOW_SHIM_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/port/src/net/session.cpp)
if (WIN32)
    list(APPEND FOXHOLLOW_SHIM_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/port/src/net/websocket_winhttp.cpp)
elseif (APPLE)
    enable_language(OBJCXX)
    list(APPEND FOXHOLLOW_SHIM_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/port/src/net/websocket_url_session.mm)
    set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/port/src/net/websocket_url_session.mm
            PROPERTIES COMPILE_FLAGS -fobjc-arc)
else ()
    find_package(CURL 7.86 REQUIRED)
    list(APPEND FOXHOLLOW_SHIM_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/port/src/net/websocket_curl.cpp)
endif ()

include(FetchContent)
FetchContent_GetProperties(imgui)
set(FOXHOLLOW_SPLASH_FONT ${imgui_SOURCE_DIR}/misc/fonts/Roboto-Medium.ttf)
if (NOT EXISTS ${FOXHOLLOW_SPLASH_FONT})
    message(FATAL_ERROR "Splash font not found at ${FOXHOLLOW_SPLASH_FONT}")
endif ()
set(FOXHOLLOW_SPLASH_FONT_SOURCE ${CMAKE_BINARY_DIR}/generated/foxhollow_splash_font.c)
file(READ ${FOXHOLLOW_SPLASH_FONT} FOXHOLLOW_SPLASH_FONT_HEX HEX)
file(SIZE ${FOXHOLLOW_SPLASH_FONT} FOXHOLLOW_SPLASH_FONT_SIZE)
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," FOXHOLLOW_SPLASH_FONT_BYTES ${FOXHOLLOW_SPLASH_FONT_HEX})
file(WRITE ${FOXHOLLOW_SPLASH_FONT_SOURCE}.tmp
        "#include <stddef.h>\nconst unsigned char gFoxhollowSplashFont[] = {${FOXHOLLOW_SPLASH_FONT_BYTES}};\nconst size_t gFoxhollowSplashFontSize = ${FOXHOLLOW_SPLASH_FONT_SIZE};\n")
configure_file(${FOXHOLLOW_SPLASH_FONT_SOURCE}.tmp ${FOXHOLLOW_SPLASH_FONT_SOURCE} COPYONLY)
list(APPEND FOXHOLLOW_SHIM_SOURCES ${FOXHOLLOW_SPLASH_FONT_SOURCE})
if (FOXHOLLOW_DEBUG_SHORTCUTS)
    list(APPEND FOXHOLLOW_SHIM_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/port/src/debug_overlay.cpp)
    list(APPEND FOXHOLLOW_SHIM_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/port/src/foxhollow_gallery_ui.cpp)
endif ()
add_library(port_shims STATIC ${FOXHOLLOW_SHIM_SOURCES})
if (NOT FOXHOLLOW_VERSION)
    find_package(Git QUIET)
    if (GIT_FOUND)
        execute_process(COMMAND ${GIT_EXECUTABLE} describe --tags --abbrev=0 --match "v[0-9]*"
                WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
                OUTPUT_VARIABLE FOXHOLLOW_VERSION
                OUTPUT_STRIP_TRAILING_WHITESPACE
                ERROR_QUIET)
    endif ()
endif ()
if (NOT FOXHOLLOW_VERSION)
    set(FOXHOLLOW_VERSION ${PROJECT_VERSION})
endif ()
string(REGEX REPLACE "^v" "" FOXHOLLOW_VERSION "${FOXHOLLOW_VERSION}")
message(STATUS "Foxhollow version: ${FOXHOLLOW_VERSION}")
target_compile_definitions(port_shims PRIVATE FOXHOLLOW_VERSION="${FOXHOLLOW_VERSION}")
target_include_directories(port_shims PRIVATE port/src port/include extern/aurora/include game/include game)
if (FOXHOLLOW_DEBUG_SHORTCUTS)
    target_compile_definitions(port_shims PRIVATE FOXHOLLOW_DEBUG_SHORTCUTS=1)
    if (FOXHOLLOW_DEBUG_INPUT_TIMING)
        target_compile_definitions(port_shims PRIVATE FOXHOLLOW_DEBUG_INPUT_TIMING=1)
    endif ()
endif ()
target_compile_options(port_shims PRIVATE
        $<$<COMPILE_LANGUAGE:C>:${FOXHOLLOW_C_DIALECT_FLAGS}>
        $<$<COMPILE_LANGUAGE:CXX>:${FOXHOLLOW_CXX_DIALECT_FLAGS}>)
target_link_libraries(port_shims PRIVATE aurora::core borealis::crash nlohmann_json::nlohmann_json musyx)
if (WIN32)
    target_link_libraries(port_shims PRIVATE winhttp)
elseif (APPLE)
    find_library(FOXHOLLOW_FOUNDATION_FRAMEWORK Foundation REQUIRED)
    target_link_libraries(port_shims PRIVATE ${FOXHOLLOW_FOUNDATION_FRAMEWORK})
else ()
    target_link_libraries(port_shims PRIVATE CURL::libcurl)
endif ()

if (WIN32 AND TARGET game)
    find_program(FOXHOLLOW_LLVM_NM llvm-nm REQUIRED)
    set(FOXHOLLOW_EXPORTS_DEF ${CMAKE_BINARY_DIR}/foxhollow_exports.def)
    set(FOXHOLLOW_EXPORT_TARGETS game port_shims musyx
            aurora::gx aurora::os aurora::pad aurora::mtx aurora::vi
            aurora::si aurora::dvd aurora::card aurora::gd aurora::ms aurora::thp)
    set(FOXHOLLOW_EXPORT_LIB_FILES "")
    foreach (FOXHOLLOW_EXPORT_TARGET IN LISTS FOXHOLLOW_EXPORT_TARGETS)
        if (TARGET ${FOXHOLLOW_EXPORT_TARGET})
            list(APPEND FOXHOLLOW_EXPORT_LIB_FILES $<TARGET_FILE:${FOXHOLLOW_EXPORT_TARGET}>)
        endif ()
    endforeach ()
    list(JOIN FOXHOLLOW_EXPORT_LIB_FILES "," FOXHOLLOW_EXPORT_LIBS)
    add_custom_command(TARGET foxhollow PRE_LINK
            COMMAND ${CMAKE_COMMAND} -DNM=${FOXHOLLOW_LLVM_NM} "-DLIBS=${FOXHOLLOW_EXPORT_LIBS}"
                    -DOUT=${FOXHOLLOW_EXPORTS_DEF}
                    -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/GenerateWindowsExports.cmake
            COMMENT "Generating the game export list for mods"
            VERBATIM)
    target_link_options(foxhollow PRIVATE /DEF:${FOXHOLLOW_EXPORTS_DEF})
endif ()

if (TARGET game)
    add_executable(linkcheck EXCLUDE_FROM_ALL src/main.c)
    target_link_libraries(linkcheck PRIVATE
            ZLIB::ZLIB
            port_shims
            musyx
            aurora::core aurora::gx aurora::main aurora::vi
            aurora::os aurora::pad aurora::dvd aurora::card
            aurora::mtx aurora::si aurora::gd aurora::ms aurora::thp)
    foxhollow_link_whole_archive(linkcheck game)
    add_dependencies(linkcheck game)
    set_target_properties(linkcheck PROPERTIES LINK_DEPENDS $<TARGET_FILE:game>)
endif ()
