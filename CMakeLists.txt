cmake_minimum_required(VERSION 3.28)

include(${CMAKE_CURRENT_LIST_DIR}/tools/rp6502.cmake)

project(MusicTime C CXX ASM)

find_package(Python3 REQUIRED COMPONENTS Interpreter)

option(USE_NATIVE_OPL2 "The RIA's own OPL2; OFF for the FPGA sound card" ON)

add_executable(MusicTime)

# The names in src/xram.h must be even addresses.
rp6502_align(MusicTime "XRAM_.*")

# Made by tools/gen_art.py
rp6502_asset(MusicTime XRAM(XRAM_TITLE_FONT) images/title_font.bin)
rp6502_asset(MusicTime XRAM(XRAM_UI_FONT) images/ui_font.bin)
rp6502_asset(MusicTime XRAM(XRAM_PIANO) images/piano.bin)

rp6502_asset(MusicTime help src/help.txt)

rp6502_executable(MusicTime DATA default RESET default)

target_sources(MusicTime PRIVATE
    src/main.c
    src/clock.c
    src/folder.c
    src/input.c
    src/opl.c
    src/player.c
    src/stage.c
    src/text.c
    src/ui.c
    src/vgm.c
)

# Small, but for what the music needs. -O2 for everything doesn't fit.
target_compile_options(MusicTime PRIVATE -Oz -Wall -Wextra)
set_source_files_properties(src/vgm.c src/opl.c PROPERTIES COMPILE_OPTIONS -O2)
if(USE_NATIVE_OPL2)
    target_compile_definitions(MusicTime PRIVATE USE_NATIVE_OPL2)
endif()

# Tests, for ctest. Each runs the ROM in the emulator.
foreach(name play browse seek files steady)
    rp6502_test(NAME ${name}
        COMMAND tests/${name}.py $<TARGET_PROPERTY:MusicTime,RP6502_ROM>)
endforeach()
add_test(NAME compiler COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_flags.py
    $<TARGET_FILE:MusicTime>.elf ${CMAKE_OBJDUMP})
