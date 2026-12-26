# The game and the N64 runtime, as a library for the Vita (vita/).
# Needs generated/<version>, from tools/generate.sh.
set(SNAP_VERSION fr CACHE STRING "fr (European cartridge, 50 Hz) or us")
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(GENERATED ${CMAKE_CURRENT_SOURCE_DIR}/../generated/${SNAP_VERSION})
set(RUNTIME ${CMAKE_CURRENT_SOURCE_DIR}/../upstream/N64ModernRuntime)

set(DEFINITIONS LIBRECOMP_STATIC_ONLY=1)
if(SNAP_VERSION STREQUAL fr)
  list(APPEND DEFINITIONS SNAP_FR N64_VI_HZ=50)
endif()
add_compile_definitions(${DEFINITIONS})  # for the runtime below; the host gets them from snap_game
set(N64RECOMP_ENABLE_LIVE_RECOMP OFF CACHE BOOL "" FORCE)
add_subdirectory(${RUNTIME} runtime EXCLUDE_FROM_ALL)

file(GLOB GAME_C CONFIGURE_DEPENDS ${GENERATED}/funcs/funcs_*.c)
add_library(snap_game STATIC snap_game.cpp ${GAME_C} ${GENERATED}/funcs/lookup.cpp ${GENERATED}/rsp/aspMain.cpp)
target_include_directories(snap_game PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${GENERATED}/funcs
  ${RUNTIME}/librecomp/include ${RUNTIME}/ultramodern/include ${RUNTIME}/N64Recomp/include
  ${RUNTIME}/thirdparty ${RUNTIME}/thirdparty/concurrentqueue ${RUNTIME}/thirdparty/sse2neon)
# -fexceptions: the runtime ends N64 threads by throwing through the generated C.
target_compile_options(snap_game PRIVATE -fno-strict-aliasing -fexceptions $<$<COMPILE_LANGUAGE:C>:-w>)
target_compile_definitions(snap_game PUBLIC ${DEFINITIONS})
target_compile_features(snap_game PUBLIC cxx_std_20)
target_link_libraries(snap_game PUBLIC librecomp ultramodern)

# Display, on top of the host's OpenGL ES 2: the host provides vitaGL.h and links the GL library.
set(GSBALL ${CMAKE_CURRENT_SOURCE_DIR}/../upstream/GSBall/vita/src)
add_library(snap_gl STATIC gl_renderer.cpp ${GSBALL}/gles/n64_renderer.cpp)
target_include_directories(snap_gl PRIVATE ${GSBALL} ${RUNTIME}/thirdparty/xxHash)
target_link_libraries(snap_gl PUBLIC snap_game)
