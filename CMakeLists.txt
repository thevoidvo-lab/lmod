cmake_minimum_required(VERSION 3.22)

project(lmod LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(NOT ANDROID)
    message(FATAL_ERROR
            "lmod is an Android native mod. Configure with the Android NDK "
            "toolchain (see .github/workflows/build.yml).")
endif()

if(NOT CMAKE_ANDROID_ARCH_ABI STREQUAL "arm64-v8a")
    message(FATAL_ERROR
            "lmod currently supports arm64-v8a only, got: ${CMAKE_ANDROID_ARCH_ABI}")
endif()

set(MOD_ID "lmod" CACHE STRING "LeviLauncher mod package directory name")
set(MOD_NAME "Hello Log" CACHE STRING "LeviLauncher mod display name")
set(MOD_AUTHOR "thevoidvo-lab" CACHE STRING "LeviLauncher mod author")
set(MOD_VERSION "0.1.0" CACHE STRING "LeviLauncher mod version")
set(MOD_LIBRARY_NAME "lmod" CACHE STRING "Native library name without lib prefix or .so suffix")
set(MOD_MINECRAFT_VERSIONS "[\"1.26.*\"]" CACHE STRING "Raw JSON array for manifest minecraft_versions")

include(FetchContent)

# Preloader SDK for Android (lifecycle + logger API used by this mod).
# The preloader project FetchContent's nlohmann_json, boost::pfr, magic_enum,
# fmt and lunasvg itself; fmt::fmt is propagated to us via its PUBLIC link.
FetchContent_Declare(
    preloader_android
    GIT_REPOSITORY https://github.com/LiteLDev/preloader-android.git
    GIT_TAG 0.2.2
)
FetchContent_MakeAvailable(preloader_android)

# Minsa native hooking SDK (inline/PLT/GOT hooks, signatures, logger, ...).
# The repository ships headers + prebuilt libminsa.so and has NO CMake build,
# so we only populate the sources instead of add_subdirectory. Its bundled
# CMake config points at a path that does not exist in the repo, hence the
# imported target below. Pinned to a commit SHA: the repo has no tags.
FetchContent_Declare(
    minsa
    GIT_REPOSITORY https://github.com/nexcaise/minsa.git
    GIT_TAG f1966b88d18725d6a5ffedbba901532771aadc5d
)
FetchContent_Populate(minsa)

set(MINSA_ANDROID_LIB_DIR "${minsa_SOURCE_DIR}/libs/android/arm64-v8a")
if(NOT EXISTS "${MINSA_ANDROID_LIB_DIR}/libminsa.so")
    message(FATAL_ERROR
            "libminsa.so for arm64-v8a not found in the Minsa checkout: "
            "${MINSA_ANDROID_LIB_DIR}")
endif()

# LeviLauncher's .levipack validation (FileHandler.isValidZipModPackage)
# accepts exactly ONE *.so entry per package, so the bundled Minsa runtime
# must not ship under a *.so name. Patch its SONAME to "libminsa" and ship it
# under that name; liblmod.so links against the patched copy so its DT_NEEDED
# matches, and the dynamic linker finds it via RPATH $ORIGIN.
find_program(PYTHON3_EXECUTABLE python3)
if(NOT PYTHON3_EXECUTABLE)
    message(FATAL_ERROR "python3 is required to patch the Minsa SONAME")
endif()
set(MINSA_PATCHED_LIB "${CMAKE_CURRENT_BINARY_DIR}/minsa-patched/libminsa.so")
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/minsa-patched")
execute_process(
    COMMAND "${PYTHON3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/scripts/patch-minsa-soname.py"
            "${MINSA_ANDROID_LIB_DIR}/libminsa.so" "${MINSA_PATCHED_LIB}"
    RESULT_VARIABLE MINSA_PATCH_RESULT
)
if(NOT MINSA_PATCH_RESULT EQUAL 0)
    message(FATAL_ERROR "Failed to patch the Minsa SONAME")
endif()

add_library(minsa_prebuilt SHARED IMPORTED)
set_target_properties(minsa_prebuilt PROPERTIES
    IMPORTED_LOCATION "${MINSA_PATCHED_LIB}"
    IMPORTED_SONAME "libminsa"
    INTERFACE_INCLUDE_DIRECTORIES "${minsa_SOURCE_DIR}/include"
    INTERFACE_COMPILE_FEATURES "cxx_std_20"
)

add_library(${MOD_LIBRARY_NAME} SHARED
    src/main.cpp
    src/mod/MyMod.cpp
)

set_target_properties(${MOD_LIBRARY_NAME} PROPERTIES
    OUTPUT_NAME "${MOD_LIBRARY_NAME}"
)

target_include_directories(${MOD_LIBRARY_NAME}
    PRIVATE
        src
        "${preloader_android_SOURCE_DIR}/include"
)

target_compile_options(${MOD_LIBRARY_NAME}
    PRIVATE
        $<$<COMPILE_LANG_AND_ID:CXX,Clang,GNU>:-fvisibility=hidden -fvisibility-inlines-hidden>
)

# 16 KiB page alignment (required by modern Android devices) plus an $ORIGIN
# rpath so libminsa.so is found next to liblmod.so inside the mod folder at
# runtime.
target_link_options(${MOD_LIBRARY_NAME}
    PRIVATE
        "-Wl,-z,max-page-size=16384"
        "-Wl,-rpath,\$ORIGIN"
)

find_library(log-lib log REQUIRED)
target_link_libraries(${MOD_LIBRARY_NAME} PRIVATE
    preloader
    minsa_prebuilt
    ${log-lib}
)

if(NOT CMAKE_STRIP)
    message(FATAL_ERROR "CMAKE_STRIP is required to strip the generated library.")
endif()

add_custom_command(TARGET ${MOD_LIBRARY_NAME} POST_BUILD
    COMMAND "${CMAKE_STRIP}" --strip-unneeded "$<TARGET_FILE:${MOD_LIBRARY_NAME}>"
    COMMENT "Stripping symbols from $<TARGET_FILE_NAME:${MOD_LIBRARY_NAME}>"
    VERBATIM
)

configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/manifest.json.in"
    "${CMAKE_CURRENT_BINARY_DIR}/manifest.json"
    @ONLY
)

# Package the .levipack: a ZIP containing <MOD_ID>/ with manifest.json,
# lib<MOD_LIBRARY_NAME>.so, libminsa and config/.
set(LEVI_PACKAGE_ROOT "${CMAKE_CURRENT_BINARY_DIR}/package")
set(LEVI_PACKAGE_MOD_DIR "${LEVI_PACKAGE_ROOT}/${MOD_ID}")
set(LEVI_PACKAGE_FILE "${CMAKE_CURRENT_BINARY_DIR}/${MOD_ID}-${MOD_VERSION}-${CMAKE_ANDROID_ARCH_ABI}.levipack")

add_custom_target(${MOD_ID}_package
    COMMAND "${CMAKE_COMMAND}" -E rm -rf "${LEVI_PACKAGE_ROOT}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${LEVI_PACKAGE_MOD_DIR}"
    COMMAND "${CMAKE_COMMAND}" -E copy "$<TARGET_FILE:${MOD_LIBRARY_NAME}>" "${LEVI_PACKAGE_MOD_DIR}/lib${MOD_LIBRARY_NAME}.so"
    COMMAND "${CMAKE_COMMAND}" -E copy "${MINSA_PATCHED_LIB}" "${LEVI_PACKAGE_MOD_DIR}/libminsa"
    COMMAND "${CMAKE_STRIP}" --strip-unneeded "${LEVI_PACKAGE_MOD_DIR}/libminsa"
    COMMAND "${CMAKE_COMMAND}" -E copy "${CMAKE_CURRENT_BINARY_DIR}/manifest.json" "${LEVI_PACKAGE_MOD_DIR}/manifest.json"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/config" "${LEVI_PACKAGE_MOD_DIR}/config"
    COMMAND "${CMAKE_COMMAND}" -E chdir "${LEVI_PACKAGE_ROOT}" "${CMAKE_COMMAND}" -E tar "cf" "${LEVI_PACKAGE_FILE}" --format=zip "${MOD_ID}"
    WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    DEPENDS ${MOD_LIBRARY_NAME}
    COMMENT "Packaging ${MOD_ID} for LeviLauncher"
    VERBATIM
)
