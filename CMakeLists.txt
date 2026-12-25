cmake_minimum_required(VERSION 3.18)
project(cadiback LANGUAGES CXX)

option(BUILD_SHARED_LIBS "Build the shared library" ON)
option(X86_EXTENSIONS "Use POPCNT and SSE4.2 on x86 (not in the x86-64 baseline)" ON)

# ---- Compiler flags (only added if the compiler accepts them) ----
include(CheckCXXCompilerFlag)
macro(add_cxx_flag_if_supported flagname)
  check_cxx_compiler_flag("${flagname}" HAVE_FLAG_${flagname})

  if(HAVE_FLAG_${flagname})
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} ${flagname}")
  endif()
endmacro()

if(NOT WIN32)
    if(NOT ENABLE_TESTING AND NOT BUILD_SHARED_LIBS AND ${CMAKE_SYSTEM_NAME} MATCHES "Linux")
        add_cxx_flag_if_supported("-fvisibility=hidden")
    endif()

    if(X86_EXTENSIONS)
        add_cxx_flag_if_supported("-mpopcnt")
        add_cxx_flag_if_supported("-msse4.2")
    endif()
    if(CMAKE_BUILD_TYPE STREQUAL "Release")
        # add_cxx_flag_if_supported("-flto")
        # add_link_flag_if_supported("-flto")
    else()
        add_cxx_flag_if_supported("-Wall")
        add_cxx_flag_if_supported("-Wextra")
        add_cxx_flag_if_supported("-Wunused")
        add_cxx_flag_if_supported("-Wsign-compare")
        add_cxx_flag_if_supported("-fno-omit-frame-pointer")
        add_cxx_flag_if_supported("-ggdb3")
        add_cxx_flag_if_supported("-Wtype-limits")
        add_cxx_flag_if_supported("-Wuninitialized")
        add_cxx_flag_if_supported("-Wno-deprecated")
        add_cxx_flag_if_supported("-Wno-extra-semi")
        add_cxx_flag_if_supported("-Wstrict-aliasing")
        add_cxx_flag_if_supported("-Wpointer-arith")
        add_cxx_flag_if_supported("-Wheader-guard")
        add_cxx_flag_if_supported("-Wformat-nonliteral")
        add_cxx_flag_if_supported("-Winit-self")
        add_cxx_flag_if_supported("-Wparentheses")
        add_cxx_flag_if_supported("-Wunreachable-code")
    endif()
endif()

# Generate config.hpp (VERSION, GITID, BUILD) into the build directory.
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" CADIBACK_VERSION)
string(STRIP "${CADIBACK_VERSION}" CADIBACK_VERSION)

include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/GetGitSHA1.cmake")
get_git_sha1(CADIBACK_GITID)
set(CADIBACK_BUILD "${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}")

configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/config.hpp.in"
    "${CMAKE_CURRENT_BINARY_DIR}/config.hpp")

# ---- CaDiCaL (cmake-based) ----
set(cadical_DIR "" CACHE PATH "cadical install/build prefix (contains lib/cmake/cadical/). Auto-resolved if empty.")

include(FetchContent)
if(NOT TARGET cadical)
    if(cadical_DIR)
        find_package(cadical CONFIG REQUIRED HINTS "${cadical_DIR}")
        message(STATUS "CaDiCaL: using pre-built at ${cadical_DIR}")
    else()
        FetchContent_Declare(cadical
            GIT_REPOSITORY https://github.com/meelgroup/cadical
            GIT_TAG        rel-3.0.1-meel.2
            GIT_SHALLOW    TRUE)
        FetchContent_MakeAvailable(cadical)
        message(STATUS "CaDiCaL: fetched from GitHub")
    endif()
endif()

add_library(cadiback cadiback.cpp)

string(REGEX MATCH "^[0-9]+" CADIBACK_VERSION_MAJOR "${CADIBACK_VERSION}")
set_target_properties(cadiback PROPERTIES
    POSITION_INDEPENDENT_CODE ON
    VERSION ${CADIBACK_VERSION}
    SOVERSION ${CADIBACK_VERSION_MAJOR})

# Public API header is in include/; config.hpp is in the build directory.
target_include_directories(cadiback
    PUBLIC  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
            $<INSTALL_INTERFACE:include/cadiback>
    PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")

target_compile_features(cadiback PUBLIC cxx_std_17)

target_compile_definitions(cadiback PRIVATE
    $<$<NOT:$<CONFIG:Debug>>:NDEBUG>)

# Linking cadical PUBLIC gives cadiback (and its users) access to cadical's
# public headers (cadical.hpp, resources.hpp, version.hpp from src/).
target_link_libraries(cadiback PUBLIC cadical)

add_executable(cadiback-cli main.cpp)
target_link_libraries(cadiback-cli PRIVATE cadiback)
target_compile_features(cadiback-cli PRIVATE cxx_std_17)

option(ENABLE_TESTING "Build the tests, for ctest" OFF)
if(ENABLE_TESTING AND CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    enable_testing()
    add_executable(cadiback-proof-test test/proof.cpp)
    target_link_libraries(cadiback-proof-test PRIVATE cadiback)
    target_compile_features(cadiback-proof-test PRIVATE cxx_std_17)
    foreach(seed 1 1001 2001 3001)
        add_test(NAME proof_${seed} COMMAND cadiback-proof-test ${seed} 250)
    endforeach()
endif()

# ---- Install / cmake package export ----
include(GNUInstallDirs)
install(TARGETS cadiback EXPORT cadibackTargets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

# Export for build-tree usage (lets dependents point CMAKE_PREFIX_PATH at build/)
# Use export(TARGETS ...) rather than export(EXPORT ...) so the file is written
# immediately at configure time (export(EXPORT) defers to the generate phase).
export(TARGETS cadiback
    FILE "${CMAKE_CURRENT_BINARY_DIR}/cadibackTargets.cmake")
install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/include/"
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/cadiback"
    FILES_MATCHING PATTERN "*.h" PATTERN "*.hpp")
install(EXPORT cadibackTargets
    FILE cadibackTargets.cmake
    DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/cadiback")
# Minimal Config file — just imports the targets
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/cadibackConfig.cmake"
    "include(\"\${CMAKE_CURRENT_LIST_DIR}/cadibackTargets.cmake\")\n")
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/cadibackConfig.cmake"
    DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/cadiback")
