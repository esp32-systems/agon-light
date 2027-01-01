# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      CMakeLists.txt
#       Purpose :   The library, as an ESP-IDF component. Its parts are in parts.cmake.
#       Date :      11th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
set(LIBDIR ${CMAKE_CURRENT_LIST_DIR})
if (NOT EXISTS ${LIBDIR}/../shared/environment/library.cmake)
    execute_process(COMMAND git submodule update --init source/shared WORKING_DIRECTORY ${LIBDIR}/../..)
endif()
#
#       The video processor is the Agon's own firmware, in C++, with a library of ours in place of the ESP32's.
#
file(GLOB VDP_SOURCES ${CMAKE_CURRENT_LIST_DIR}/vdp/library/*.cpp)
list(APPEND LIBRARY_EXTRA_SOURCES ${VDP_SOURCES})
include(${LIBDIR}/../shared/environment/library.cmake)
if (CMAKE_BUILD_EARLY_EXPANSION)
    return()                                                                        # (ESP-IDF was only asking what it needs.)
endif()
set(MOS_FILE ${CMAKE_CURRENT_LIST_DIR}/agon/firmware/MOS.bin)
set(BASIC_FILE ${CMAKE_CURRENT_LIST_DIR}/agon/firmware/BBCBASIC.bin)
set_source_files_properties(${VDP_SOURCES} PROPERTIES COMPILE_OPTIONS "-std=gnu++20;-O2;-w;-fexceptions"
    INCLUDE_DIRECTORIES "${CMAKE_CURRENT_LIST_DIR}/vdp/library;${CMAKE_CURRENT_LIST_DIR}/vdp/firmware")
set_source_files_properties(${CMAKE_CURRENT_LIST_DIR}/agon/src/agon_rom.c PROPERTIES COMPILE_DEFINITIONS "MOS_FILE=\"${MOS_FILE}\";BASIC_FILE=\"${BASIC_FILE}\""
    OBJECT_DEPENDS "${MOS_FILE};${BASIC_FILE}")
#
#       ESP-IDF turns jump tables off, and then each of the eZ80's instructions is found by a dozen comparisons. The P4 can read
#       words at any address, and does with the last.
#
set_source_files_properties(${CMAKE_CURRENT_LIST_DIR}/agon/src/agon_machine.c PROPERTIES COMPILE_OPTIONS "-fjump-tables;-O2;-mno-strict-align")
