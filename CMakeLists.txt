cmake_minimum_required(VERSION 3.14)
project(igeo7_extension CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# ─────────────────────────────────────────────────────────────────────────────
# Produces igeo7.duckdb_extension with the required metadata footer.
# DuckDB ≥ v1.2 only accepts files named *.duckdb_extension with a valid
# metadata block; plain .so/.dylib files are rejected at LOAD time.
# ─────────────────────────────────────────────────────────────────────────────

# Version written into the extension metadata footer — must match the DuckDB
# build you are linking against (DUCKDB_DIR/build/release/duckdb --version).
set(IGEO7_DUCKDB_VERSION "v1.5.1" CACHE STRING "DuckDB version for metadata footer")

# Find DuckDB — user must set DUCKDB_DIR or have duckdb installed
# For development, point this to your DuckDB source checkout or install prefix
if(NOT DEFINED DUCKDB_DIR)
    # Try to find via pkg-config or system paths
    find_path(DUCKDB_INCLUDE_DIR duckdb.hpp
        HINTS
            ${CMAKE_PREFIX_PATH}/include
            /usr/local/include
            /usr/include
            $ENV{HOME}/duckdb/src/include
    )
    find_library(DUCKDB_LIBRARY duckdb
        HINTS
            ${CMAKE_PREFIX_PATH}/lib
            /usr/local/lib
            /usr/lib
            $ENV{HOME}/duckdb/build/release/src
    )
else()
    # Convert to absolute path so it works from the build directory
    get_filename_component(DUCKDB_DIR_ABS ${DUCKDB_DIR} ABSOLUTE BASE_DIR ${CMAKE_SOURCE_DIR})
    set(DUCKDB_INCLUDE_DIR ${DUCKDB_DIR_ABS}/src/include)
    find_library(DUCKDB_LIBRARY duckdb
        HINTS ${DUCKDB_DIR_ABS}/build/release/src
    )
endif()

if(NOT DUCKDB_INCLUDE_DIR)
    message(FATAL_ERROR
        "Could not find duckdb.hpp. Set -DDUCKDB_DIR=/path/to/duckdb or install DuckDB.\n"
        "See README.md for build instructions.")
endif()

message(STATUS "DuckDB include: ${DUCKDB_INCLUDE_DIR}")
message(STATUS "DuckDB library: ${DUCKDB_LIBRARY}")

# ─────────────────────────────────────────────────────────────────────────────
# Z7 and Auth core libraries
# ─────────────────────────────────────────────────────────────────────────────
add_library(z7_core STATIC
    src/z7/library.cpp
    src/auth/authalic.cpp
    src/auth/geo_auth.cpp
)
target_include_directories(z7_core PUBLIC 
    ${CMAKE_SOURCE_DIR}/src/z7
    ${CMAKE_SOURCE_DIR}/src/auth
    ${DUCKDB_INCLUDE_DIR}
)

target_compile_options(z7_core PRIVATE
    $<$<CXX_COMPILER_ID:MSVC>:/Zc:__cplusplus>
)

# ─────────────────────────────────────────────────────────────────────────────
# DuckDB extension shared library
# ─────────────────────────────────────────────────────────────────────────────
add_library(igeo7 SHARED
    src/igeo7_extension.cpp
)

target_link_libraries(igeo7 PRIVATE z7_core)

target_include_directories(igeo7 PRIVATE
    ${DUCKDB_INCLUDE_DIR}
    ${CMAKE_SOURCE_DIR}/src
    src
)

target_compile_definitions(igeo7 PRIVATE
    DUCKDB_EXTENSION_MAIN
)

# Link against DuckDB if we found it (not needed for all platforms)
if(DUCKDB_LIBRARY)
    target_link_libraries(igeo7 PRIVATE ${DUCKDB_LIBRARY})
endif()

# On macOS, allow undefined symbols (DuckDB provides them at load time)
if(APPLE)
    target_link_options(igeo7 PRIVATE -undefined dynamic_lookup)
endif()

# On Linux, allow undefined symbols too
if(UNIX AND NOT APPLE)
    target_link_options(igeo7 PRIVATE -Wl,--allow-shlib-undefined)
endif()

# Output as igeo7.duckdb_extension (required by DuckDB ≥ v1.2)
set_target_properties(igeo7 PROPERTIES
    PREFIX ""
    OUTPUT_NAME "igeo7"
    SUFFIX ".duckdb_extension"
)

# ─────────────────────────────────────────────────────────────────────────────
# Append the binary metadata footer that DuckDB validates on LOAD/INSTALL.
# Requires: DUCKDB_DIR_ABS (set when -DDUCKDB_DIR=... is passed to cmake).
# ─────────────────────────────────────────────────────────────────────────────
if(DEFINED DUCKDB_DIR_ABS)
    set(IGEO7_PLATFORM_FILE  ${DUCKDB_DIR_ABS}/build/release/duckdb_platform_out)
    set(IGEO7_NULL_FILE      ${DUCKDB_DIR_ABS}/scripts/null.txt)
    set(IGEO7_METADATA_SCRIPT ${DUCKDB_DIR_ABS}/scripts/append_metadata.cmake)

    if(EXISTS ${IGEO7_PLATFORM_FILE} AND EXISTS ${IGEO7_NULL_FILE} AND EXISTS ${IGEO7_METADATA_SCRIPT})
        add_custom_command(
            TARGET igeo7
            POST_BUILD
            COMMAND ${CMAKE_COMMAND}
                -DABI_TYPE=CPP
                -DEXTENSION=$<TARGET_FILE:igeo7>
                -DPLATFORM_FILE=${IGEO7_PLATFORM_FILE}
                -DVERSION_FIELD=${IGEO7_DUCKDB_VERSION}
                -DEXTENSION_VERSION=v0.1.0
                -DNULL_FILE=${IGEO7_NULL_FILE}
                -P ${IGEO7_METADATA_SCRIPT}
            COMMENT "Appending DuckDB extension metadata to igeo7.duckdb_extension"
        )
        message(STATUS "Extension metadata: will append CPP/osx footer (${IGEO7_DUCKDB_VERSION})")
    else()
        message(WARNING
            "DuckDB metadata scripts not found under ${DUCKDB_DIR_ABS}. "
            "The extension will build but LOAD/INSTALL will fail metadata validation. "
            "Make sure the DuckDB source tree is fully built.")
    endif()
else()
    message(WARNING
        "DUCKDB_DIR not set — skipping metadata footer. "
        "Pass -DDUCKDB_DIR=/absolute/path/to/duckdb to enable LOAD/INSTALL support.")
endif()

# ─────────────────────────────────────────────────────────────────────────────
# Optional: standalone test binary (doesn't need DuckDB)
# ─────────────────────────────────────────────────────────────────────────────
option(BUILD_TESTS "Build standalone Z7 tests" OFF)
if(BUILD_TESTS)
    add_executable(igeo7_test test/test_z7.cpp)
    target_link_libraries(igeo7_test PRIVATE z7_core)
    target_include_directories(igeo7_test PRIVATE src/z7)

    add_executable(auth_test test/test_auth.cpp)
    target_link_libraries(auth_test PRIVATE z7_core)
    target_include_directories(auth_test PRIVATE src/auth)
endif()
