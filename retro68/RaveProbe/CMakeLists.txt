cmake_minimum_required(VERSION 3.10)
project(ThiefRaveProbe C)

# Phase 0 RAVE probe (rave_probe.c). Build:
#   cmake -S retro68/RaveProbe -B retro68/build-raveprobe \
#     -DCMAKE_TOOLCHAIN_FILE=$RETRO68_TOOLCHAIN/powerpc-apple-macos/cmake/retroppc.toolchain.cmake
#   cmake --build retro68/build-raveprobe

add_application(ThiefRaveProbe rave_probe.c CREATOR TRAV)
set_target_properties(ThiefRaveProbe PROPERTIES COMPILE_OPTIONS "-O2;-std=gnu99;-Wall")

# QuickDraw 3D RAVE imported weakly, as in Siedler4-PPC: the import
# library's member renamed to "<library>__weak.o", which MakePEF turns into
# a weak import, so the probe starts and reports on Macs without RAVE.
find_library(THIEF_RAVE_IMPORT QuickDraw3DRAVELib)
set(THIEF_RAVE_WEAK "${CMAKE_CURRENT_BINARY_DIR}/rave-weak/libQuickDraw3DRAVEWeak.a")
add_custom_command(OUTPUT "${THIEF_RAVE_WEAK}"
    COMMAND ${CMAKE_COMMAND} -E remove_directory "${CMAKE_CURRENT_BINARY_DIR}/rave-weak"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/rave-weak"
    COMMAND sh -c "cd rave-weak && \"$0\" x \"$1\" && for f in *.o; do mv \"$f\" \"\${f%.o}__weak.o\"; done && \"$0\" rcs libQuickDraw3DRAVEWeak.a *__weak.o"
            "${CMAKE_AR}" "${THIEF_RAVE_IMPORT}"
    DEPENDS "${THIEF_RAVE_IMPORT}"
    WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    VERBATIM)
add_custom_target(ThiefRaveWeak DEPENDS "${THIEF_RAVE_WEAK}")
add_dependencies(ThiefRaveProbe ThiefRaveWeak)
target_link_libraries(ThiefRaveProbe "${THIEF_RAVE_WEAK}" m)
