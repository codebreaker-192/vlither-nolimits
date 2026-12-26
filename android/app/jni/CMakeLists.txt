cmake_minimum_required(VERSION 3.22.1)
project(vlither_nolimits LANGUAGES C CXX)

# Maximum optimization for every build type (including the debug APK).
set(VLITHER_OPT_FLAGS -O3 -DNDEBUG -ffast-math)

set(ROOT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../..")

# Thermite static library
file(GLOB_RECURSE THERMITE_SOURCES CONFIGURE_DEPENDS
    "${ROOT_DIR}/thermite/src/*.c"
    "${ROOT_DIR}/thermite/src/*.cpp"
)

# Android-native backend: GameActivity provides the app glue.
add_compile_definitions(VLITHER_GAMEACTIVITY)
add_compile_definitions(
    $<$<CONFIG:Debug>:VLITHER_DEBUG_LOGS=1>
    $<$<NOT:$<CONFIG:Debug>>:VLITHER_DEBUG_LOGS=0>
)
find_package(game-activity REQUIRED CONFIG)

# The desktop window backend is replaced by the Android-native one: filter the
# sources before add_library so the static library never contains it.
list(FILTER THERMITE_SOURCES EXCLUDE REGEX ".*/framework/twindow\\.c$")

add_library(thermite STATIC ${THERMITE_SOURCES})
# Headers + glue for the Android-native backend live in the AAR.
target_link_libraries(thermite PUBLIC game-activity::game-activity_static)
target_include_directories(thermite PUBLIC
    "${ROOT_DIR}/thermite/include"
    "${ROOT_DIR}/thermite/src"
)
target_compile_definitions(thermite PUBLIC
    CGLM_FORCE_DEPTH_ZERO_TO_ONE
)
target_compile_options(thermite PRIVATE ${VLITHER_OPT_FLAGS})
target_link_libraries(thermite PUBLIC
    vulkan
)

# Vlither app
file(GLOB_RECURSE APP_SOURCES CONFIGURE_DEPENDS
    "${ROOT_DIR}/app/src/*.c"
    "${ROOT_DIR}/app/src/*.cpp"
)

add_library(main SHARED ${APP_SOURCES})

# Unused-code warnings only for project sources, not for vendored code.
function(vlither_strict_warnings sources)
  foreach(src ${sources})
    if(src MATCHES "/external/" OR src MATCHES "/cimgui/")
      continue()
    endif()
    set_source_files_properties(${src} PROPERTIES
      COMPILE_OPTIONS "-Wunused-function;-Wunused-variable")
  endforeach()
endfunction()
vlither_strict_warnings(${THERMITE_SOURCES})
vlither_strict_warnings(${APP_SOURCES})

target_include_directories(main PRIVATE
    "${ROOT_DIR}/thermite/include"
    "${ROOT_DIR}/thermite/src"
    "${ROOT_DIR}/app/src"
)
target_compile_definitions(main PRIVATE
    CGLM_FORCE_DEPTH_ZERO_TO_ONE
    CIMGUI_NO_EXPORT
    APP_VERSION="2.6.7"
    SETTINGS_VERSION="1.7"
)
target_compile_options(main PRIVATE ${VLITHER_OPT_FLAGS})
# Release: strip symbols so the shipped binary is harder to inspect.
target_link_options(main PRIVATE $<$<CONFIG:Release>:-s>)
target_link_libraries(main PRIVATE
    thermite
    vulkan
    android
    log
    m)
# Force the GameActivity JNI entry point in: it has no C reference, so the
# linker would drop it.
target_link_libraries(main PRIVATE
    -Wl,-u,Java_com_google_androidgamesdk_GameActivity_initializeNativeCode
    game-activity::game-activity_static)
