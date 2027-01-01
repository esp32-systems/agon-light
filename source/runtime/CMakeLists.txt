# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      CMakeLists.txt
#       Purpose :   The PC version : source/shared/runtime, with SDL 3.
#       Date :      11th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       A file in source/ here is used instead of the one with its name there, or as well.
#
cmake_minimum_required(VERSION 3.13)
project(runtime C CXX)
set(WINDOW_TITLE "AGON")
if (NOT EXISTS ${ROOTDIR}/shared/environment/parts.cmake)
    execute_process(COMMAND git submodule update --init source/shared WORKING_DIRECTORY ${ROOTDIR}/..)
endif()
set(RUNTIME_WARNINGS $<$<COMPILE_LANGUAGE:C>:-Wall> $<$<COMPILE_LANGUAGE:C>:-Wno-unused-variable> $<$<COMPILE_LANGUAGE:C>:-Wno-unused-function>
                    $<$<COMPILE_LANGUAGE:C>:-Werror> $<$<COMPILE_LANGUAGE:C>:-Wno-char-subscripts>)
include(${ROOTDIR}/shared/runtime/runtime.cmake)
#
#       The video processor is the Agon's own firmware, in C++, with a library of ours in place of the ESP32's.
#
file(GLOB VDP_SOURCES "${LIBDIR}/vdp/library/*.cpp")
set_source_files_properties(${VDP_SOURCES} PROPERTIES COMPILE_OPTIONS "-std=gnu++20;-w"
    INCLUDE_DIRECTORIES "${LIBDIR}/vdp/library;${LIBDIR}/vdp/library/pc;${LIBDIR}/vdp/firmware")
set_source_files_properties(${LIBDIR}/agon/src/agon_rom.c PROPERTIES COMPILE_DEFINITIONS "MOS_FILE=\"${LIBDIR}/agon/firmware/MOS.bin\";BASIC_FILE=\"${LIBDIR}/agon/firmware/BBCBASIC.bin\""
    OBJECT_DEPENDS "${LIBDIR}/agon/firmware/MOS.bin;${LIBDIR}/agon/firmware/BBCBASIC.bin")
target_sources(shared PRIVATE ${VDP_SOURCES})
