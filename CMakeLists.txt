cmake_minimum_required(VERSION 3.20)
project(smas_gba C ASM)

# The engine: the GBA port with no game data. tools/make_cartridge.py
# appends the games from the player's own Super Mario All-Stars ROM.
set(SMAS_TRACE OFF CACHE BOOL "Log the joypad and a RAM hash every frame")
set(SMAS_CART_TIMING_TEST_FAIL OFF CACHE BOOL
    "Test build: the cart timing test fails, as on a slow flash cart (gba/cartbus.iwram.c)")
set(SMAS_BRICK_FIX OFF CACHE BOOL
    "A separate build with the brick fix: Mario stops rising when he breaks a brick")

# The games' code is snesrev's (https://github.com/snesrev/smw, MIT), not in
# this repository: it's fetched at this commit and patches/smw-gba.patch
# applied to it (once; the stamp file says it's done). Its line endings are
# made LF first, as the patch's are.
set(SMW_REPOSITORY https://github.com/snesrev/smw.git CACHE STRING "snesrev's smw repository")
set(SMW_COMMIT eae20c65c58930c8b62c76188d259579ad4130f1)
find_package(Git REQUIRED)
include(FetchContent)
FetchContent_Declare(smw
  GIT_REPOSITORY ${SMW_REPOSITORY}
  GIT_TAG ${SMW_COMMIT}
  UPDATE_DISCONNECTED TRUE
  SOURCE_SUBDIR no-cmake-project)   # fetched only, nothing of it is built by CMake
FetchContent_MakeAvailable(smw)
set(SMW_DIR ${smw_SOURCE_DIR})
set(SMW_PATCHED_FILES smb1/smb1_00.c smb1/smb1_01.c smb1/smb1_spc_player.c smbll/smbll_00.c
    smbll/smbll_01.c src/types.h)
file(SHA256 ${CMAKE_SOURCE_DIR}/patches/smw-gba.patch SMW_PATCH_HASH)
set(SMW_STAMP ${SMW_DIR}/.smas-gba-patched)
set(SMW_STAMP_HASH "")
if(EXISTS ${SMW_STAMP})
  file(READ ${SMW_STAMP} SMW_STAMP_HASH)
endif()
if(NOT SMW_STAMP_HASH STREQUAL SMW_PATCH_HASH)
  if(EXISTS ${SMW_STAMP})
    # An older patch was applied: back to the fetched files first.
    execute_process(COMMAND ${GIT_EXECUTABLE} checkout -- ${SMW_PATCHED_FILES}
                    WORKING_DIRECTORY ${SMW_DIR} RESULT_VARIABLE SMW_RESULT)
    if(SMW_RESULT)
      message(FATAL_ERROR "Could not restore ${SMW_DIR} to re-apply patches/smw-gba.patch")
    endif()
  endif()
  foreach(f ${SMW_PATCHED_FILES})
    file(READ ${SMW_DIR}/${f} SMW_TEXT)
    string(REPLACE "\r\n" "\n" SMW_TEXT "${SMW_TEXT}")
    file(WRITE ${SMW_DIR}/${f} "${SMW_TEXT}")
  endforeach()
  execute_process(COMMAND ${GIT_EXECUTABLE} apply --whitespace=nowarn ${CMAKE_SOURCE_DIR}/patches/smw-gba.patch
                  WORKING_DIRECTORY ${SMW_DIR} RESULT_VARIABLE SMW_RESULT)
  if(SMW_RESULT)
    message(FATAL_ERROR "patches/smw-gba.patch did not apply to ${SMW_DIR}")
  endif()
  file(WRITE ${SMW_STAMP} "${SMW_PATCH_HASH}")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/patches/smw-gba.patch)
# The deltas that make the two games' ROM images from the All-Stars ROM,
# next to the engine for tools/make_cartridge.py.
foreach(z smb1.zst smbll.zst)
  configure_file(${SMW_DIR}/other/${z} ${CMAKE_BINARY_DIR}/${z} COPYONLY)
endforeach()

set(GAME_SRCS
  ${SMW_DIR}/smb1/smb1_00.c ${SMW_DIR}/smb1/smb1_01.c ${SMW_DIR}/smb1/smb1_02.c
  ${SMW_DIR}/smb1/smb1_08.c ${SMW_DIR}/smbll/smbll_00.c ${SMW_DIR}/smbll/smbll_01.c
  ${SMW_DIR}/smbll/smbll_02.c ${SMW_DIR}/smbll/smbll_08.c ${SMW_DIR}/smbll/smbll_0b.c)
set(GBA_SRCS
  gba/crt0.S gba/aeabi.S
  gba/libc/string.iwram.c gba/libc/misc.c
  gba/main.c gba/menu.c gba/irq.c gba/game.c gba/cart.c gba/rtl.c gba/snes_hw.iwram.c
  gba/render.iwram.c gba/cartbus.iwram.c)
list(APPEND GBA_SRCS gba/audio.c gba/mixer.iwram.c gba/mixer_asm.S ${SMW_DIR}/smb1/smb1_spc_player.c)

add_executable(smas.elf ${GBA_SRCS} ${GAME_SRCS})
target_include_directories(smas.elf PRIVATE gba/libc/include gba ${SMW_DIR}/src)
target_compile_definitions(smas.elf PRIVATE SMAS_GBA=1)
if(SMAS_TRACE)
  target_compile_definitions(smas.elf PRIVATE SMAS_TRACE=1)
endif()
if(SMAS_CART_TIMING_TEST_FAIL)
  target_compile_definitions(smas.elf PRIVATE SMAS_CART_TIMING_TEST_FAIL=1)
endif()
if(SMAS_BRICK_FIX)
  target_compile_definitions(smas.elf PRIVATE SMAS_BRICK_FIX=1)
endif()
target_compile_options(smas.elf PRIVATE
  $<$<COMPILE_LANGUAGE:C>:-O2 -g -std=gnu11 -fno-strict-aliasing -ffunction-sections -fdata-sections
  -Wall -Wno-unused-variable -Wno-unused-but-set-variable -Wno-unknown-pragmas
  -Wno-parentheses -Wno-unused-function -Wno-missing-braces -Wno-pointer-sign
  -Wno-char-subscripts -Wno-unused-value -Wno-misleading-indentation>)

# The sound driver's own structs are aligned; see smb1_spc_player.c.
set_source_files_properties(${SMW_DIR}/smb1/smb1_spc_player.c PROPERTIES
  COMPILE_DEFINITIONS SMAS_GBA_ALIGNED_TYPES=1)

# Thumb for everything in ROM, ARM for the hot code in IWRAM (*.iwram.c).
foreach(src ${GBA_SRCS} ${GAME_SRCS})
  if(src MATCHES "\\.iwram\\.c$")
    set_source_files_properties(${src} PROPERTIES COMPILE_OPTIONS "-marm")
  elseif(src MATCHES "\\.c$")
    set_source_files_properties(${src} PROPERTIES COMPILE_OPTIONS "-mthumb")
  endif()
endforeach()

target_link_options(smas.elf PRIVATE -T ${CMAKE_SOURCE_DIR}/gba/gba.ld
  -Wl,--gc-sections -Wl,-Map=${CMAKE_BINARY_DIR}/smas.map)
set_target_properties(smas.elf PROPERTIES LINK_DEPENDS ${CMAKE_SOURCE_DIR}/gba/gba.ld)

add_custom_command(TARGET smas.elf POST_BUILD
  COMMAND ${GBA_OBJCOPY} -O binary smas.elf smas-engine.gba
  COMMENT "Making smas-engine.gba")
