cmake_minimum_required(VERSION 3.16)
set(CMAKE_TOOLCHAIN_FILE "$ENV{VITASDK}/share/vita.toolchain.cmake" CACHE PATH "toolchain")
project(snap_vita C CXX)
include("$ENV{VITASDK}/share/vita.cmake" REQUIRED)

# vitaGL and its companions as GSBall builds them, from build_libs.sh.
set(GL_LIBS ${CMAKE_BINARY_DIR}/gl)
include_directories(${GL_LIBS}/vitaGL/source ${GL_LIBS}/vitaShaRK/source ${GL_LIBS}/math-neon/source ${GL_LIBS}/stage/include)
link_directories(${GL_LIBS}/vitaGL ${GL_LIBS}/vitaShaRK ${GL_LIBS}/math-neon ${GL_LIBS}/stage/lib)
set(GL vitaGL vitashark SceShaccCgExt mathneon taihen_stub SceShaccCg_stub SceKernelDmacMgr_stub
  SceAppMgr_stub SceAppUtil_stub SceCtrl_stub SceTouch_stub SceCommonDialog_stub SceGxm_stub
  SceDisplay_stub SceSysmodule_stub ScePower_stub)

# A function, because vita_create_vpk adds up the FILE lists of successive calls in one scope.
function(snap_vpk vpk title_id self name)
  set(files)
  foreach(f icon0.png pic0.png livearea/contents/bg.png livearea/contents/startup.png livearea/contents/template.xml)
    # Pictures of your own in build/art replace the plain ones.
    set(from ${CMAKE_SOURCE_DIR}/../build/art/${f})
    if(NOT EXISTS ${from})
      set(from ${CMAKE_SOURCE_DIR}/sce_sys/${f})
    endif()
    list(APPEND files FILE ${from} sce_sys/${f})
  endforeach()
  list(APPEND files ${ARGN})
  vita_create_vpk(${vpk} ${title_id} ${self} VERSION "00.90" NAME ${name} ${files})
endfunction()

# The game itself, once tools/generate.sh has produced its code.
if(NOT EXISTS ${CMAKE_SOURCE_DIR}/../generated/fr/funcs/lookup.cpp)
  message(STATUS "No generated game code: PokemonSnap.vpk is skipped")
  return()
endif()
# PSR_VITA_DIAGNOSTICS: the renderer times one list in 16 and writes a line every 128.
add_compile_definitions(__vita__=1 _POSIX_C_SOURCE=200809L PSR_VITA_DIAGNOSTICS)
add_compile_options(-mcpu=cortex-a9)
add_subdirectory(../recomp game)

set(SAMPLES $ENV{VITASDK}/share/gcc-arm-vita-eabi/samples/common)
foreach(program snap)
add_executable(${program} snap.cpp trophies.cpp ${SAMPLES}/debugScreen.c ../upstream/GSBall/vita/src/printf_compat.c)
target_include_directories(${program} PRIVATE ${SAMPLES})
# All of libpthread, or its weak references stay at address 0. newlib's printf lacks %zu.
target_link_options(${program} PRIVATE LINKER:--whole-archive,-lpthread,--no-whole-archive
  LINKER:--wrap=printf,--wrap=fprintf,--wrap=sprintf,--wrap=snprintf
  LINKER:--wrap=_gettimeofday_r,--wrap=clock_gettime
  LINKER:--wrap=vprintf,--wrap=vfprintf,--wrap=vsprintf,--wrap=vsnprintf)
target_link_libraries(${program} snap_gl ${GL} SceAudio_stub SceLibKernel_stub SceKernelThreadMgr_stub SceSysmem_stub SceMotion_stub ScePhotoExport_stub SceNpTrophy_stub SceSysmodule_stub png16 z m)
endforeach()
# As GSBall: vita-elf-create puts its tables between the code and the data, which the usual linker script only
# separates up to the next 64 KiB. The same script, with 32 KiB kept free.
execute_process(COMMAND ${CMAKE_CXX_COMPILER} -Wl,-q -Wl,--verbose OUTPUT_VARIABLE LINKER_SCRIPT ERROR_QUIET)
string(REGEX REPLACE "^.*\n=====+\n(.*)\n=====+.*$" "\\1" LINKER_SCRIPT "${LINKER_SCRIPT}")
string(REPLACE ". = DATA_SEGMENT_ALIGN (" ". += 0x8000;\n  . = DATA_SEGMENT_ALIGN (" ROOMY_SCRIPT "${LINKER_SCRIPT}")
if(ROOMY_SCRIPT STREQUAL LINKER_SCRIPT)
  message(FATAL_ERROR "The linker script does not look as expected")
endif()
file(CONFIGURE OUTPUT ${CMAKE_BINARY_DIR}/room.ld CONTENT "${ROOMY_SCRIPT}" @ONLY)
foreach(program snap)
  target_link_options(${program} PRIVATE LINKER:-T,${CMAKE_BINARY_DIR}/room.ld)
  vita_create_self(${program}.self ${program})
endforeach()
if(EXISTS ${CMAKE_SOURCE_DIR}/../build/art/loading.bin)
  set(LOADING FILE ${CMAKE_SOURCE_DIR}/../build/art/loading.bin loading.bin)
endif()
# tools/make_trophies.py, outside Git.
if(EXISTS ${CMAKE_SOURCE_DIR}/../build/trophies/TROPHY.TRP)
  set(TROPHIES FILE ${CMAKE_SOURCE_DIR}/../build/trophies/TROPHY.TRP sce_sys/trophy/SNAP00002_00/TROPHY.TRP)
  set(VITA_MKSFOEX_FLAGS "${VITA_MKSFOEX_FLAGS} -d ATTRIBUTE2=12")  # as packages with trophies have
endif()
snap_vpk(PokemonSnap.vpk SNAP00002 snap.self "Pokémon Snap"
  FILE ${CMAKE_SOURCE_DIR}/shaders.txt shaders.txt ${LOADING}
  FILE ${CMAKE_SOURCE_DIR}/messages.bin messages.bin ${TROPHIES})
