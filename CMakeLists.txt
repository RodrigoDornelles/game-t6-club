cmake_minimum_required(VERSION 3.20)

if(DEFINED TARGET)
    set(CMAKE_TOOLCHAIN_FILE "${CMAKE_SOURCE_DIR}/cmake/zig-toolchain.cmake" CACHE STRING "zig cross compiler")
endif()

project(pingping_libretro LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
option(DEBUG "keep symbols and skip size optimizations" OFF)

include(cmake/vendor.cmake)

file(GLOB_RECURSE PINGPING_SOURCES CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/source/*.cpp")
add_library(${PROJECT_NAME} SHARED ${PINGPING_SOURCES} ${MESHOPT_SOURCES})
set_source_files_properties(${MESHOPT_SOURCES} PROPERTIES COMPILE_OPTIONS "-w")

set_target_properties(${PROJECT_NAME} PROPERTIES
    PREFIX ""
    OUTPUT_NAME "pingping_libretro"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib"
)

target_include_directories(${PROJECT_NAME} PRIVATE "${CMAKE_SOURCE_DIR}/include")
target_include_directories(${PROJECT_NAME} SYSTEM PRIVATE "${LIBRETRO_DIR}" "${CGLTF_DIR}" "${STB_DIR}" "${MESHOPT_DIR}")

target_compile_options(${PROJECT_NAME} PRIVATE
    -Wall -Wextra -Wpedantic
    -fno-exceptions -fno-rtti
    -fvisibility=hidden -fvisibility-inlines-hidden
    $<$<CXX_COMPILER_ID:Clang>:-Wno-nullability-completeness>
)

target_link_options(${PROJECT_NAME} PRIVATE
    "-Wl,--version-script=${CMAKE_SOURCE_DIR}/cmake/exports.map"
)

if(NOT DEFINED TARGET)
    target_link_options(${PROJECT_NAME} PRIVATE -static-libstdc++ -static-libgcc)
endif()

if(NOT DEBUG)
    target_compile_options(${PROJECT_NAME} PRIVATE -Os -ffunction-sections -fdata-sections)
    target_link_options(${PROJECT_NAME} PRIVATE -Wl,--gc-sections -Wl,--build-id=none -s)
endif()

target_link_libraries(${PROJECT_NAME} PRIVATE m ${CMAKE_DL_LIBS})
