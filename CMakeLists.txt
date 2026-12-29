cmake_minimum_required(VERSION 3.21)

include(qpm_defines.cmake)
project(${COMPILE_ID})

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

file(GLOB_RECURSE sources CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp)
add_library(${COMPILE_ID} SHARED ${sources})

target_include_directories(${COMPILE_ID} PRIVATE include)
target_compile_options(${COMPILE_ID} PRIVATE -O3 -frtti -fexceptions -fvisibility=hidden -fvisibility-inlines-hidden -ffunction-sections -fdata-sections -Wno-c23-extensions)
target_compile_definitions(${COMPILE_ID} PRIVATE VERSION="${MOD_VERSION}" MOD_ID="${MOD_ID}" SUPPORTED_GAME_VERSION="1.45.3" LEVELS_FILE="/sdcard/ModData/com.beatgames.beatsaber/Mods/CampaignExtended/levels.json")
# refuse to build a library with symbols that no dependency provides
target_link_options(${COMPILE_ID} PRIVATE -Wl,--gc-sections -Wl,--no-undefined -Wl,-z,max-page-size=16384)
target_link_libraries(${COMPILE_ID} PRIVATE log)
include(extern.cmake)

# keep the full symbols for reading crash logs, ship a stripped copy
add_custom_command(
    TARGET ${COMPILE_ID} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory debug
    COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:${COMPILE_ID}> debug/
    COMMAND ${CMAKE_STRIP} --strip-all $<TARGET_FILE:${COMPILE_ID}>
)
