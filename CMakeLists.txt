cmake_minimum_required(VERSION 3.14)

if (NOT DEFINED ENV{VITASDK} AND NOT DEFINED CMAKE_TOOLCHAIN_FILE)
  message(FATAL_ERROR "Please define VITASDK env var to point to your SDK path or set CMAKE_TOOLCHAIN_FILE.")
endif ()

set(CMAKE_TOOLCHAIN_FILE "$ENV{VITASDK}/share/vita.toolchain.cmake" CACHE PATH "Toolchain file")

project(dqv C CXX)

include("${VITASDK}/share/vita.cmake" REQUIRED)

# Vita application configuration
set(VITA_APP_NAME "Dragon Quest V")
set(VITA_TITLEID "DQVV00001")
set(VITA_VPKNAME "dqv")
set(VITA_VERSION "01.00")
set(VITA_MKSFOEX_FLAGS "-d ATTRIBUTE2=12")

# Optional: used for "send" and "dump" targets
set(PSVITAIP "192.168.0.25" CACHE STRING "PSVita IP (for FTP access)")

# Game-specific definitions. DATA_PATH is the single root for everything the loader reads;
# every other path is derived from it in source/config.h (keep them there).
set(DATA_PATH "ux0:data/dqv/") # Path to data (with trailing /)
add_definitions(-DDATA_PATH="${DATA_PATH}")

# FalsoNDK (ALooper/AInput/ASensor/pseudo pipes). Unity 4 still talks to the NDK input/looper API.
add_definitions(-DNDK_PORT)

option(USE_SCELIBC_IO "Use SceLibcBridge for IO and some other std functions" ON)
if (USE_SCELIBC_IO)
  add_definitions(-DUSE_SCELIBC_IO)
endif()

set(SHADER_FORMAT "GLSL") # Preferred shader format (one of 'GLSL', 'CG', 'GXP')
if (${SHADER_FORMAT} STREQUAL "GLSL")
  add_definitions(-DUSE_GLSL_SHADERS)
elseif (${SHADER_FORMAT} STREQUAL "CG")
  add_definitions(-DUSE_CG_SHADERS)
elseif (${SHADER_FORMAT} STREQUAL "GXP")
  add_definitions(-DUSE_GXP_SHADERS)
else()
  message(FATAL_ERROR "SHADER_FORMAT option can only be one of: 'GLSL', 'CG', 'GXP'")
endif()

# Unique debug definition for loader's logging to not interfere with anything.
# Debug builds: l_debug/l_info/l_warn/l_success are compiled in (l_error/l_fatal always are).
if (CMAKE_BUILD_TYPE STREQUAL "Debug")
  add_definitions(-DDEBUG_SOLOADER)
  add_definitions(-DFALSOJNI_DEBUGLEVEL=1)   # FalsoJNI: INFO (0 = everything)
  #add_definitions(-DSO_UTIL_VERBOSE=1)
endif()

# Debug: log every import resolved against another game module (rather than our dynlib table).
option(DQV_TRACE_LINK "Debug: log cross-module symbol resolution" OFF)
if (DQV_TRACE_LINK)
  add_definitions(-DDQV_TRACE_LINK)
endif()

# Debug: log every call of a stubbed/unimplemented import (otherwise: once per symbol).
option(DQV_TRACE_IO "Debug: log every fread/fseek on game FILEs" OFF)
if (DQV_TRACE_IO)
  add_definitions(-DDQV_TRACE_IO)
endif()

option(DQV_TRACE_GL "Debug: per-draw / uniform / texture traces in reimpl/egl.c" OFF)
if (DQV_TRACE_GL)
  add_definitions(-DDQV_TRACE_GL)
endif()

option(DQV_AUTOTAP "Debug: inject a touch tap at the screen centre every 6 s" OFF)
if (DQV_AUTOTAP)
  add_definitions(-DDQV_AUTOTAP)
endif()

option(DQV_SHOTS "Debug: ask Vita3K for screenshots at fixed frame numbers" OFF)
if (DQV_SHOTS)
  add_definitions(-DDQV_SHOTS)
endif()

option(DQV_TRACE_STUBS "Debug: log every call to stubbed imports" OFF)
if (DQV_TRACE_STUBS)
  add_definitions(-DDQV_TRACE_STUBS)
endif()

# vitaGL is built from lib/vitaGL (submodule). NO_DEBUG strips vitaGL's error handling.
set(VITAGL_DIR ${CMAKE_SOURCE_DIR}/lib/vitaGL)
set(VITAGL_LIB ${VITAGL_DIR}/libvitaGL.a)
set(VITAGL_FLAGS NO_DEBUG=1)
if (CMAKE_GENERATOR MATCHES "Make")
  set(VITAGL_MAKE $(MAKE))      # share the parent jobserver (a forced -jN breaks sibling sub-makes)
else()
  include(ProcessorCount)
  ProcessorCount(NPROC)
  set(VITAGL_MAKE make -j${NPROC})
endif()
add_custom_target(vitaGL_build
                  COMMAND ${VITAGL_MAKE} -C ${VITAGL_DIR} ${VITAGL_FLAGS}
                  BYPRODUCTS ${VITAGL_LIB}
                  COMMENT "Building vitaGL")

# makes sincos, sincosf, etc. visible
add_definitions(-D_GNU_SOURCE -D__POSIX_VISIBLE=999999)

set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -Wl,-q -mfloat-abi=hard -std=gnu11 -Wno-deprecated")
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wl,-q -mfloat-abi=hard -std=gnu++20 -Wno-write-strings -Wno-psabi")

if (CMAKE_BUILD_TYPE STREQUAL "Debug")
    set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -O1 -g3")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -O1 -g3")
else ()
    set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -O3 -g0")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -O3 -g0")
endif()

set(SOURCES
    source/main.c
    source/loader.c
    source/dynlib.cpp
    source/java.c
    source/patch.c
    source/mono_glue.c
    source/input.c
    source/unity_boot.c
    source/reimpl/bits/_ctype.c
    source/reimpl/asset_manager.c
    source/reimpl/cxa.c
    source/reimpl/egl.c
    source/reimpl/errno.c
    source/reimpl/fmt.c
    source/reimpl/vsig.c
    source/reimpl/gl_stubs.c
    source/reimpl/io.c
    source/reimpl/log.c
    source/reimpl/mem.c
    source/reimpl/misc.c
    source/reimpl/pthr.c
    source/reimpl/stubs.c
    source/reimpl/sys.c
    source/utils/dialog.c
    source/utils/glutil.c
    source/utils/init.c
    source/utils/logger.c
    source/utils/settings.c
    source/utils/utils.c
    lib/falso_jni/FalsoJNI.c
    lib/falso_jni/FalsoJNI_ImplBridge.c
    lib/falso_jni/FalsoJNI_Logger.c
    lib/falso_jni/converter.c
    lib/sha1/sha1.c
    lib/so_util/so_util.c)

add_executable(${CMAKE_PROJECT_NAME} ${SOURCES})

add_subdirectory(lib/libc_bridge)
add_dependencies(${CMAKE_PROJECT_NAME} SceLibcBridge)

add_subdirectory(lib/falso_ndk)
add_dependencies(${CMAKE_PROJECT_NAME} FalsoNDK)

target_include_directories(${CMAKE_PROJECT_NAME} BEFORE
                           PUBLIC ${VITAGL_DIR}/source
                           )
add_dependencies(${CMAKE_PROJECT_NAME} vitaGL_build)

target_include_directories(${CMAKE_PROJECT_NAME} SYSTEM
                           PUBLIC ${CMAKE_SOURCE_DIR}/lib
                           )

target_include_directories(${CMAKE_PROJECT_NAME}
                           PUBLIC ${CMAKE_SOURCE_DIR}/source
                           )

target_link_libraries(${CMAKE_PROJECT_NAME}
                      FalsoNDK
                      -Wl,--whole-archive pthread -Wl,--no-whole-archive
                      OpenSLES
                      sndfile
                      mp3lame
                      mpg123
                      opus
                      vorbis
                      ogg
                      vorbisenc
                      vorbisfile
                      FLAC
                      stdc++
                      ${VITAGL_LIB}
                      vitashark
                      SceShaccCgExt
                      taihen_stub
                      SceShaccCg_stub
                      z
                      m
                      ScePgf_stub
                      mathneon
                      kubridge_stub
                      ${CMAKE_BINARY_DIR}/lib/libc_bridge/stubs/libSceLibcBridge_stub.a
                      SceHid_stub
                      SceTouch_stub
                      SceMotion_stub
                      SceAppMgr_stub
                      SceAppUtil_stub
                      SceAudio_stub
                      SceAudioIn_stub
                      SceCommonDialog_stub
                      SceDisplay_stub
                      SceKernelDmacMgr_stub
                      SceFios2_stub
                      SceCtrl_stub
                      SceGxm_stub
                      ScePower_stub
                      SceTouch_stub
                      SceVshBridge_stub
                      SceNet_stub
                      SceNetCtl_stub
                      )

vita_create_self(eboot.bin ${CMAKE_PROJECT_NAME} UNSAFE NOASLR)
vita_create_vpk(${VITA_VPKNAME}.vpk ${VITA_TITLEID} eboot.bin
                VERSION ${VITA_VERSION}
                NAME ${VITA_APP_NAME}
                FILE ${CMAKE_SOURCE_DIR}/extras/cpuinfo cpuinfo
                ${CMAKE_SOURCE_DIR}/extras/cpu_present cpu_present
                ${CMAKE_SOURCE_DIR}/extras/meminfo meminfo
                ${CMAKE_SOURCE_DIR}/extras/urandom urandom
                ${CMAKE_SOURCE_DIR}/extras/livearea/icon0.png sce_sys/icon0.png
                ${CMAKE_SOURCE_DIR}/extras/livearea/pic0.png sce_sys/pic0.png
                ${CMAKE_SOURCE_DIR}/extras/livearea/startup.png sce_sys/livearea/contents/startup.png
                ${CMAKE_SOURCE_DIR}/extras/livearea/bg0.png sce_sys/livearea/contents/bg0.png
                ${CMAKE_SOURCE_DIR}/extras/livearea/template.xml sce_sys/livearea/contents/template.xml
                )

add_custom_target(send
                  COMMAND echo destroy | nc ${PSVITAIP} 1338
                  COMMAND echo destroy | nc ${PSVITAIP} 1338
                  COMMAND curl -T eboot.bin ftp://${PSVITAIP}:1337/ux0:/app/${VITA_TITLEID}/
                  COMMAND echo launch ${VITA_TITLEID} | nc ${PSVITAIP} 1338
                  DEPENDS ${VITA_VPKNAME}.vpk-vpk
                  )

add_custom_target(reboot
                  COMMAND echo reboot | nc ${PSVITAIP} 1338
                  )
