cmake_minimum_required(VERSION 3.20)
project(NppChineseConverter VERSION 1.0.0 LANGUAGES C CXX OBJCXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OBJCXX_STANDARD 17)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0")
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64")

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

# ---- bundled OpenCC (static) ----------------------------------------------
# OpenCC's data/CMakeLists.txt still calls the removed find_package(PythonInterp)
# (CMP0148). CMake 4+ dropped that module, so restore the OLD policy and feed it
# an explicit interpreter. Must be set BEFORE add_subdirectory(OpenCC).
set(CMAKE_POLICY_DEFAULT_CMP0148 OLD)
find_package(Python3 COMPONENTS Interpreter REQUIRED)
set(PYTHON_EXECUTABLE "${Python3_EXECUTABLE}" CACHE FILEPATH "OpenCC dict tools" FORCE)

# Build OpenCC + its vendored marisa as static libs, no tests/docs/shared.
set(ENABLE_TESTING       OFF CACHE BOOL "" FORCE)
set(ENABLE_DOCUMENTATION OFF CACHE BOOL "" FORCE)
set(USE_SYSTEM_MARISA    OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS    OFF CACHE BOOL "" FORCE)
add_subdirectory(deps/OpenCC EXCLUDE_FROM_ALL)

# ---- host plugin interface + Scintilla (read-only, no host changes) -------
set(NPP_MACOS_DIR      "${CMAKE_SOURCE_DIR}/../../notepad-plus-plus-macos")
set(NPP_PLUGIN_INCLUDE "${NPP_MACOS_DIR}/src")
set(SCINTILLA_INCLUDE  "${NPP_MACOS_DIR}/scintilla/include")

# ---- plugin ---------------------------------------------------------------
add_library(NppChineseConverter SHARED src/NppChineseConverter.mm)
target_include_directories(NppChineseConverter PRIVATE
    ${NPP_PLUGIN_INCLUDE}
    ${SCINTILLA_INCLUDE}
    "${CMAKE_SOURCE_DIR}/deps/OpenCC/src")
target_compile_definitions(NppChineseConverter PRIVATE Opencc_BUILT_AS_STATIC)
target_link_libraries(NppChineseConverter PRIVATE
    libopencc
    "-framework Cocoa")
target_compile_options(NppChineseConverter PRIVATE
    -Wall -Wno-unused-parameter -fvisibility=hidden
    $<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>)
set_target_properties(NppChineseConverter PROPERTIES PREFIX "" SUFFIX ".dylib")
# Stamp version into the dylib Mach-O current_version (Plugins Admin reads it).
target_link_options(NppChineseConverter PRIVATE "-Wl,-current_version,${PROJECT_VERSION}")

# ---- install --------------------------------------------------------------
set(PLUGIN_INSTALL_DIR "$ENV{HOME}/Library/Application Support/Nextpad++/plugins/NppChineseConverter")
install(TARGETS NppChineseConverter DESTINATION "${PLUGIN_INSTALL_DIR}")
install(DIRECTORY resources/ DESTINATION "${PLUGIN_INSTALL_DIR}/resources"
    PATTERN ".DS_Store" EXCLUDE PATTERN ".gitignore" EXCLUDE)
