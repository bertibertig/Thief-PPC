cmake_minimum_required(VERSION 3.10)
project(ThiefPPC C CXX)

# Path to the user's own game data (local.env, never committed).
set(THIEF_INSTALL_DIR "" CACHE PATH "Thief Gold installation (res/, movies/, *.mis, ...)")
option(THIEF_DEBUG_BUILD "Write ThiefPPC-Debug.log" ON)
option(THIEF_PROFILE "Build the frame profiler and write THIEFPROF.csv" OFF)

if(NOT CMAKE_SYSTEM_NAME MATCHES "RetroPPC")
    message(FATAL_ERROR
        "Use a Retro68 toolchain: -DCMAKE_TOOLCHAIN_FILE=.../powerpc-apple-macos/cmake/retroppc.toolchain.cmake")
endif()

include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/SDL2Classic.cmake)

# The platform layer (from Siedler4-PPC): the Windows and DirectX APIs the
# game calls. host.c is the Linux host build's shell and stays out.
set(THIEF_PLATFORM_SOURCES
    Platform/thief_trace.c
    Platform/win32_file.c
    Platform/win32_msg.c
    Platform/win32_ini.c
    Platform/win32_misc.c
    Platform/win32_mapping.c
    Platform/gdi_text.c
    Platform/cursor.c
    Platform/sdl.c
    Platform/rave_mac.c
    Platform/thief_autotest.c
    Platform/thief_prof.c
    Platform/thief_mem.c
    Platform/sdl2_gl_stub.c
    Platform/avi.c
    Platform/msvc_qsort.c
)
set(THIEF_PLATFORM_CXX_SOURCES
    Platform/ddraw.cpp
    Platform/dsound.cpp
    Platform/thief_movie.cpp
)
# zlib 1.1.3, inflate only (namedres links zlib 1.1.2 in the original).
set(THIEF_ZLIB_SOURCES
    third_party/zlib-1.1.3/adler32.c
    third_party/zlib-1.1.3/crc32.c
    third_party/zlib-1.1.3/infblock.c
    third_party/zlib-1.1.3/infcodes.c
    third_party/zlib-1.1.3/inffast.c
    third_party/zlib-1.1.3/inflate.c
    third_party/zlib-1.1.3/inftrees.c
    third_party/zlib-1.1.3/infutil.c
    third_party/zlib-1.1.3/zutil.c
)
# FFmpeg 4.3's Indeo 5 decoder (LGPL 2.1+, third_party/indeo/README.md)
# for the movies, on Mana PPC's compatibility headers.
set(THIEF_INDEO_SOURCES
    third_party/indeo/indeo5.c
    third_party/indeo/ivi.c
    third_party/indeo/ivi_dsp.c
    third_party/indeo/indeo5_api.c
    third_party/indeo/compat/ffcompat.c
)
# The reconstructed tech libraries (x:\prj\tech\libsrc\<lib>), one file per
# original source file. C modules are C, C++ modules C++ (CodeView
# language column in re/symbols/modules.csv).
set(THIEF_TECH_C_SOURCES
    Tech/config/cfg.c
    Tech/config/config.c
    Tech/dev2d/bitmap.c
    Tech/dev2d/ipal.c
    Tech/dstruct/hash.c
    Tech/tagfile/vernum.c
    Tech/input/kbcntry.c
    Tech/sdesc/sdesc.c
    Tech/timer/tmwin32.c
)
set(THIEF_TECH_CXX_SOURCES
    Tech/appcore/appcore.cpp
    Tech/entrywin/entrywin.cpp
    Tech/comtools/genagg.cpp
    Tech/comtools/interset.cpp
    Tech/comtools/pguidset.cpp
    Tech/cpptools/dynarray.cpp
    Tech/cpptools/hashset.cpp
    Tech/cpptools/pdynarr.cpp
    Tech/darkloop/gloopcli.cpp
    Tech/darkloop/loopdisp.cpp
    Tech/darkloop/loopfact.cpp
    Tech/darkloop/loopman.cpp
    Tech/darkloop/loopmode.cpp
    Tech/darkloop/loopque.cpp
    Tech/lg/appagg.cpp
    Tech/lg/datapath.cpp
    Tech/lg/hashfns.cpp
    Tech/lg/lgassert.cpp
    Tech/lgalloc/heap.cpp
    Tech/lgalloc/membase.cpp
    Tech/lgalloc/memcore.cpp
    Tech/lgalloc/multpool.cpp
    Tech/lgalloc/poolimp.cpp
    Tech/lgalloc/primallc.cpp
    Tech/lgalloc/stdalloc.cpp
    Tech/lg/lglog.cpp
    Tech/lgd3d/d6Frame.cpp
    Tech/lgd3d/d6Intfc.cpp
    Tech/lgd3d/d6Prim_s.cpp
    Tech/lgd3d/d6Sts_s.cpp
    Tech/namedres/filestrm.cpp
    Tech/namedres/gif.cpp
    Tech/namedres/pathutil.cpp
    Tech/namedres/pcx.cpp
    Tech/namedres/resstr.cpp
    Tech/namedres/storezip.cpp
    Tech/namedres/zipstrm.cpp
    Tech/script/multparm.cpp
    Tech/script/nullsrv.cpp
    Tech/script/persist.cpp
    Tech/script/scrobj.cpp
    Tech/script/scrptman.cpp
    Tech/script/scrptmod.cpp
    Tech/script/scrptmsg.cpp
    Tech/script/smodinfo.cpp
    Tech/sdesc/sdestool.cpp
    Tech/sndsrc/imaadpcm.cpp
    Tech/tagfile/tagfile.cpp
    Tech/input/kbasctab.cpp
    Tech/inputbnd/ibmapper.cpp
    Tech/inputbnd/ibvarman.cpp
    Tech/inputbnd/inputbnd.cpp
)
# The reconstructed game (src\opt modules).
set(THIEF_GAME_C_SOURCES
    Dark/camera.c
    Dark/cfgtool.c
    Dark/command.c
    Dark/headmove.c
    Dark/phmodata.c
)
set(THIEF_GAME_SOURCES
    # Stand-ins for what is not reconstructed yet.
    # The port's test hooks (no original counterpart).
    Dark/animlgt.cpp
    Dark/bspsphr.cpp
    Dark/campaign.cpp
    Dark/dataops.cpp
    Dark/datascrs.cpp
    Dark/dbfile.cpp
    Dark/dispatch.cpp
    Dark/donorq.cpp
    Dark/drkdiff.cpp
    Dark/engfeat.cpp
    Dark/engscrpt.cpp
    Dark/fcytagdb.cpp
    Dark/filevar.cpp
    Dark/doorphys.cpp
    Dark/doorprop.cpp
    Dark/drscrpt.cpp
    Dark/drk_bind.cpp
    Dark/gen_bind.cpp
    Dark/h2ocolor.cpp
    Dark/init.cpp
    Dark/link.cpp
    Dark/linkarry.cpp
    Dark/linkboth.cpp
    Dark/linkdata.cpp
    Dark/linkdb.cpp
    Dark/linkguid.cpp
    Dark/linkman.cpp
    Dark/linkqdb.cpp
    Dark/linkscpt.cpp
    Dark/linkset.cpp
    Dark/linkstor.cpp
    Dark/litprop.cpp
    Dark/lockscpt.cpp
    Dark/lnkbyobj.cpp
    Dark/lnkquery.cpp
    Dark/main.cpp
    Dark/medmotn.cpp
    Dark/motdb.cpp
    Dark/motschem.cpp
    Dark/motset.cpp
    Dark/movie.cpp
    Dark/namemap.cpp
    Dark/nameprop.cpp
    Dark/objmodel.cpp
    Dark/objpos.cpp
    Dark/objquery.cpp
    Dark/objremap.cpp
    Dark/objloop.cpp
    Dark/objscrpt.cpp
    Dark/objsys.cpp
    Dark/collide.cpp
    Dark/collprop.cpp
    Dark/phclimb.cpp
    Dark/phcontct.cpp
    Dark/phcore.cpp
    Dark/phctrl.cpp
    Dark/phmoapi.cpp
    Dark/phmod.cpp
    Dark/phmodobb.cpp
    Dark/phmods.cpp
    Dark/phmodsph.cpp
    Dark/phmodutl.cpp
    Dark/phmotion.cpp
    Dark/phmsg.cpp
    Dark/phoprop.cpp
    Dark/phprop.cpp
    Dark/phref.cpp
    Dark/phscrpt.cpp
    Dark/phutils.cpp
    Dark/physapi.cpp
    Dark/pickgame.cpp
    Dark/plyrmode.cpp
    Dark/plyrmov.cpp
    Dark/portal.cpp
    Dark/PortDebug.cpp
    Dark/portdraw.cpp
    Dark/porthw.cpp
    Dark/portsurf.cpp
    Dark/portwatr.cpp
    Dark/property.cpp
    Dark/propface.cpp
    Dark/propguid.cpp
    Dark/propman.cpp
    Dark/propmix.cpp
    Dark/propnull.cpp
    Dark/propsave.cpp
    Dark/propscpt.cpp
    Dark/propstor.cpp
    Dark/pt_clut.cpp
    Dark/ptdrawhw.cpp
    Dark/quesloop.cpp
    Dark/quesscpt.cpp
    Dark/quest.cpp
    Dark/questprp.cpp
    Dark/querynul.cpp
    Dark/rand.cpp
    Dark/relation.cpp
    Dark/relinver.cpp
    Dark/relnull.cpp
    Dark/render.cpp
    Dark/rendobj.cpp
    Dark/room.cpp
    Dark/roomcore.cpp
    Dark/roomloop.cpp
    Dark/rooms.cpp
    Dark/roomutil.cpp
    Dark/rooscrpt.cpp
    Dark/rportal.cpp
    Dark/scrptprp.cpp
    Dark/scrptst.cpp
    Dark/sdesparm.cpp
    Dark/simtime.cpp
    Dark/simstate.cpp
    Dark/simman.cpp
    Dark/simloop.cpp
    Dark/basemode.cpp
    Dark/gamemode.cpp
    Dark/gamestr.cpp
    Dark/loopapp.cpp
    Dark/loopids.cpp
    Dark/physloop.cpp
    Dark/plyrloop.cpp
    Dark/rendloop.cpp
    Dark/scrnloop.cpp
    Dark/uiloop.cpp
    Dark/drkinit.cpp
    Dark/drkloop.cpp
    Dark/drkgame.cpp
    Dark/drksloop.cpp
    Dark/drkrloop.cpp
    Dark/drkmislp.cpp
    Dark/gameapp.cpp
    Dark/initedit.cpp
    Dark/sphrcst.cpp
    Dark/strprop.cpp
    Dark/tagdbdat.cpp
    Dark/tagdbkey.cpp
    Dark/texmem.cpp
    Dark/traisrch.cpp
    Dark/trait.cpp
    Dark/traitiid.cpp
    Dark/traitlnk.cpp
    Dark/traitman.cpp
    Dark/traitnul.cpp
    Dark/traitprp.cpp
    Dark/traitq.cpp
    Dark/trcache.cpp
    Dark/Unported.cpp
    Dark/UnportedCreatures.cpp
    Dark/UnportedGame.cpp
    Dark/UnportedInput.cpp
    Dark/UnportedMenu.cpp
    Dark/UnportedMission.cpp
    Dark/UnportedPanels.cpp
    Dark/UnportedObjProps.cpp
    Dark/UnportedProps.cpp
    Dark/UnportedSim.cpp
    Dark/wrbsp.cpp
    Dark/wrcast.cpp
    Dark/wrfunc.cpp
    Dark/wrloop.cpp
    Osm/drkscrpt.cpp
    Osm/engrootscr.cpp
    Osm/gen.cpp
    Osm/miss01.cpp
    Osm/roomscr.cpp
    Osm/scrptbas.cpp
)

# Quoted includes only for project headers (-iquote), so Mac headers never
# resolve to game headers of the same name; the Win32 stand-ins come last.
set(THIEF_INCLUDE_OPTIONS
    "-iquote;${CMAKE_CURRENT_SOURCE_DIR}/Platform"
    "-iquote;${CMAKE_CURRENT_SOURCE_DIR}/Dark"
    "-iquote;${CMAKE_CURRENT_SOURCE_DIR}/Osm"
    "-iquote;${CMAKE_CURRENT_SOURCE_DIR}/Tech/appcore"
    "-iquote;${CMAKE_CURRENT_SOURCE_DIR}/Tech/entrywin"
    "-iquote;${CMAKE_CURRENT_SOURCE_DIR}/Tech/comtools"
    "-iquote;${CMAKE_CURRENT_SOURCE_DIR}/Tech/compapis"
    "-iquote;${CMAKE_CURRENT_SOURCE_DIR}/Tech/config"
    "-iquote;${CMAKE_CURRENT_SOURCE_DIR}/Tech/cpptools"
    "-iquote;${CMAKE_CURRENT_SOURCE_DIR}/Tech/darkloop"
    "-iquote;${CMAKE_CURRENT_SOURCE_DIR}/Tech/dstruct"
    "-iquote;${CMAKE_CURRENT_SOURCE_DIR}/Tech/lg"
    "-iquote;${CMAKE_CURRENT_SOURCE_DIR}/Tech/lgalloc"
    "-iquote;${CMAKE_CURRENT_SOURCE_DIR}/Tech/lgd3d"
    "-iquote;${CMAKE_CURRENT_SOURCE_DIR}/Tech/r3d"
    "-iquote;${CMAKE_CURRENT_SOURCE_DIR}/Tech/dev2d"
    "-iquote;${CMAKE_CURRENT_SOURCE_DIR}/Tech/namedres"
    "-iquote;${CMAKE_CURRENT_SOURCE_DIR}/Tech/script"
    "-iquote;${CMAKE_CURRENT_SOURCE_DIR}/Tech/sdesc"
    "-iquote;${CMAKE_CURRENT_SOURCE_DIR}/Tech/sndsrc"
    "-iquote;${CMAKE_CURRENT_SOURCE_DIR}/Tech/tagfile"
    "-iquote;${CMAKE_CURRENT_SOURCE_DIR}/Tech/input"
    "-iquote;${CMAKE_CURRENT_SOURCE_DIR}/Tech/inputbnd"
    "-iquote;${CMAKE_CURRENT_SOURCE_DIR}/Tech/ui"
    "-iquote;${CMAKE_CURRENT_SOURCE_DIR}/Tech/timer"
    "-iquote;${CMAKE_CURRENT_SOURCE_DIR}/third_party/zlib-1.1.3"
    "-iquote;${CMAKE_CURRENT_SOURCE_DIR}/third_party/indeo"
    "-idirafter;${CMAKE_CURRENT_SOURCE_DIR}/Platform/win32-include")
set_source_files_properties(${THIEF_PLATFORM_SOURCES} PROPERTIES
    COMPILE_OPTIONS "${THIEF_INCLUDE_OPTIONS};-std=gnu99;-Wall;-Wextra;-Wno-unused-parameter")
# The COM interfaces of DirectDraw and DirectSound are C++.
set_source_files_properties(${THIEF_PLATFORM_CXX_SOURCES} PROPERTIES
    COMPILE_OPTIONS "${THIEF_INCLUDE_OPTIONS};-std=gnu++98;-Wall;-Wextra;-Wno-unused-parameter")
set_source_files_properties(${THIEF_ZLIB_SOURCES} PROPERTIES
    COMPILE_OPTIONS "-std=gnu89;-O2;-w")
set_source_files_properties(${THIEF_INDEO_SOURCES} PROPERTIES
    COMPILE_OPTIONS "-I${CMAKE_CURRENT_SOURCE_DIR}/third_party/indeo/compat;-I${CMAKE_CURRENT_SOURCE_DIR}/third_party/indeo;-iquote;${CMAKE_CURRENT_SOURCE_DIR}/Platform;-std=gnu99;-O3;-mcpu=604;-mtune=750;-w;-Wno-error=incompatible-pointer-types")
# The original is MSVC 5/6 C and C++ (Latin-1 strings, 16-bit wchar_t).
set_source_files_properties(${THIEF_TECH_C_SOURCES} ${THIEF_GAME_C_SOURCES} PROPERTIES
    COMPILE_OPTIONS "${THIEF_INCLUDE_OPTIONS};-std=gnu99;-finput-charset=ISO-8859-1;-Wall;-Wno-unused-parameter")
set_source_files_properties(${THIEF_TECH_CXX_SOURCES} ${THIEF_GAME_SOURCES} PROPERTIES
    COMPILE_OPTIONS "${THIEF_INCLUDE_OPTIONS};-std=gnu++98;-fshort-wchar;-finput-charset=ISO-8859-1;-Wall;-Wno-unused-parameter")

add_application(ThiefPPC
    ${THIEF_PLATFORM_SOURCES}
    ${THIEF_PLATFORM_CXX_SOURCES}
    ${THIEF_ZLIB_SOURCES}
    ${THIEF_INDEO_SOURCES}
    ${THIEF_TECH_C_SOURCES}
    ${THIEF_TECH_CXX_SOURCES}
    ${THIEF_GAME_C_SOURCES}
    ${THIEF_GAME_SOURCES}
    Platform/thief_mac.r
    CREATOR THFG
)
set_target_properties(ThiefPPC PROPERTIES
    COMPILE_OPTIONS "-O2;-ffunction-sections"
    LINK_FLAGS "-Wl,-gc-sections"
)
target_link_sdl2_classic(ThiefPPC)
# HideMenuBar/ShowMenuBar (MenusLib, Mac OS 8.5 and later); the Display
# Manager for display_mode=switch (DisplayLib).
target_link_libraries(ThiefPPC MenusLib DisplayLib)
# QuickDraw 3D RAVE for lgd3d (Platform/rave_mac.c), imported weakly: the
# universal import library's member renamed to "<library>__weak.o", which
# MakePEF turns into a weak import, so Macs without QuickDraw 3D start and
# use the software renderer.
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
add_dependencies(ThiefPPC ThiefRaveWeak)
target_link_libraries(ThiefPPC "${THIEF_RAVE_WEAK}")
target_compile_definitions(ThiefPPC PRIVATE THIEF_LANGUAGE_GERMAN=1)
if(THIEF_PROFILE)
    target_compile_definitions(ThiefPPC PRIVATE THIEF_PROFILE=1)
endif()
if(THIEF_DEBUG_BUILD)
    target_compile_definitions(ThiefPPC PRIVATE THIEF_DEBUG_BUILD=1)
endif()
