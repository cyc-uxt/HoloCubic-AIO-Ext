# HoloCubic DeepSeek LVGL 8.3 PC simulator (SDL2, Windows host)
#
# Build:
#   cmake -S pcsim -B pcsim/build -G "MinGW Makefiles" ^
#         -DCMAKE_C_COMPILER=E:/MSYS2/mingw64/bin/gcc.exe ^
#         -DCMAKE_MAKE_PROGRAM=E:/mingw64/bin/mingw32-make.exe
#   cmake --build pcsim/build -j 8
#
# The real firmware GUI sources (src/app/deepseek) are compiled unchanged;
# only pcsim/lv_conf.h, the SDL2 entry point and the state stub live here.

cmake_minimum_required(VERSION 3.20)
project(holocubic_deepseek_pcsim C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)

get_filename_component(ROOT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
set(LVGL_DIR "${ROOT_DIR}/lib/lvgl-v8.3")
set(APP_DIR  ${ROOT_DIR}/src/app/deepseek)
set(SYSINFO_DIR ${ROOT_DIR}/src/app/sysinfo)
set(OTA_DIR ${ROOT_DIR}/src/app/ota_app)

# MSYS2 mingw64 toolchain/sysroot. Override with -DMINGW_ROOT=... if needed.
set(MINGW_ROOT "E:/MSYS2/mingw64" CACHE PATH "MSYS2 mingw64 root")
set(SDL2_INCLUDE_DIR "${MINGW_ROOT}/include/SDL2" CACHE PATH "SDL2 headers")
set(SDL2_LIBRARY     "${MINGW_ROOT}/lib/libSDL2.dll.a" CACHE FILEPATH "SDL2 import library")
set(ZLIB_LIBRARY     "${MINGW_ROOT}/lib/libz.a" CACHE FILEPATH "zlib static library")

if(NOT EXISTS "${LVGL_DIR}/lvgl.h")
  message(FATAL_ERROR "LVGL not found at ${LVGL_DIR}")
endif()
if(NOT EXISTS "${SDL2_LIBRARY}")
  message(FATAL_ERROR "SDL2 import library not found at ${SDL2_LIBRARY}")
endif()
if(NOT EXISTS "${ZLIB_LIBRARY}")
  message(FATAL_ERROR "zlib not found at ${ZLIB_LIBRARY}")
endif()

file(GLOB_RECURSE LVGL_SOURCES CONFIGURE_DEPENDS "${LVGL_DIR}/src/*.c")
list(LENGTH LVGL_SOURCES LVGL_SOURCE_COUNT)
message(STATUS "LVGL source files: ${LVGL_SOURCE_COUNT}")

add_executable(pcsim
  "${CMAKE_CURRENT_SOURCE_DIR}/main.c"
  "${CMAKE_CURRENT_SOURCE_DIR}/png_write.c"
  "${CMAKE_CURRENT_SOURCE_DIR}/ds_state_stub.c"
  "${APP_DIR}/deepseek_gui.c"
  "${APP_DIR}/font_zh18.c"
  "${APP_DIR}/font_zh24.c"
  "${APP_DIR}/font_zh40.c"
  "${SYSINFO_DIR}/sysinfo_gui.c"
  "${OTA_DIR}/ota_app_gui.c"
  ${LVGL_SOURCES}
)

# pcsim/ must come first so lv_conf_internal.h picks up pcsim/lv_conf.h.
target_include_directories(pcsim PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}"
  "${LVGL_DIR}"
  "${APP_DIR}"
  "${SYSINFO_DIR}"
  "${OTA_DIR}"
  "${SDL2_INCLUDE_DIR}"
)

target_compile_definitions(pcsim PRIVATE
  LV_CONF_INCLUDE_SIMPLE
  LV_LVGL_H_INCLUDE_SIMPLE
  SDL_MAIN_HANDLED
)

target_compile_options(pcsim PRIVATE
  -O2
  -g
  -Wall
  -Wno-unused-variable
  -Wno-unused-function
  -Wno-sign-compare
  -Wno-format
  -Wno-stringop-overflow
  -Wno-maybe-uninitialized
)

target_link_libraries(pcsim PRIVATE
  "${SDL2_LIBRARY}"
  "${ZLIB_LIBRARY}"
  mingw32
  user32
  gdi32
  winmm
  imm32
  ole32
  oleaut32
  version
  setupapi
  shell32
  uuid
  advapi32
)

# Keep the runtime dependency list tiny: only SDL2.dll should be needed next
# to pcsim.exe.
target_link_options(pcsim PRIVATE -static-libgcc)

set_target_properties(pcsim PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
)
