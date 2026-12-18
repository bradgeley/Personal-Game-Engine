# =========================
# Engine library
# =========================

# Require C++17
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(ENGINE_THIRD_PARTY_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../ThirdParty")

# Gather all Engine sources (platform-specific files compile to nothing on the wrong platform)
file(GLOB_RECURSE ENGINE_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/*.h"
)

# Add tinyxml2 source only
list(APPEND ENGINE_SOURCES
    "${ENGINE_THIRD_PARTY_DIR}/tinyxml2/tinyxml2.cpp"
)

# Create the static library
add_library(Engine STATIC ${ENGINE_SOURCES})

# Include directories
target_include_directories(Engine PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}"                    # Engine/Code/Engine
    "${CMAKE_CURRENT_SOURCE_DIR}/.."                 # Engine/Code
    "${CMAKE_SOURCE_DIR}/${GAME}/Code"               # Game headers (EngineBuildPreferences.h)
    "${ENGINE_THIRD_PARTY_DIR}/tinyxml2"
    "${ENGINE_THIRD_PARTY_DIR}/miniaudio"
    "${ENGINE_THIRD_PARTY_DIR}/stb"
)

# Desktop vs Web setup
if(NOT EMSCRIPTEN)
    message(STATUS "Building Engine for Native Desktop")
    find_package(SDL2 CONFIG REQUIRED)
    target_include_directories(Engine PRIVATE ${SDL2_INCLUDE_DIRS})
    target_link_libraries(Engine PRIVATE SDL2::SDL2 SDL2::SDL2main)

    # Vulkan headers only: the backend loads vulkan-1.dll at runtime, and is only built when a game's
    # EngineBuildPreferences.h finds <vulkan/vulkan.h>
    if(DEFINED ENV{VULKAN_SDK})
        target_include_directories(Engine PUBLIC "$ENV{VULKAN_SDK}/Include")
    endif()
else()
    message(STATUS "Building Engine for Emscripten (WASM)")
    target_compile_options(Engine PUBLIC -pthread)
endif()
