# =========================
# Daley Game
# =========================

# Require C++17
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Gather all game sources (Framework/Windows and Framework/WASM compile to nothing on the wrong platform)
file(GLOB_RECURSE GAME_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/*.h"
)

# Create executable
add_executable(Daley ${GAME_SOURCES})

# Include game headers (Game/...)
target_include_directories(Daley PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/.."
)

# Link Engine static library
target_link_libraries(Daley PRIVATE Engine)

# Emscripten settings
if(EMSCRIPTEN)
    set(DALEY_RUN_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../Run")
    set(DALEY_SHELL_FILE "${CMAKE_CURRENT_SOURCE_DIR}/Framework/WASM/shell.html")
    set(DALEY_PRE_JS "${CMAKE_CURRENT_SOURCE_DIR}/Framework/WASM/pre.js")

    # For hosts that can't send the cross-origin isolation headers, like GitHub Pages (see shell.html)
    configure_file("${CMAKE_CURRENT_SOURCE_DIR}/Framework/WASM/coi-sw.js" "${CMAKE_CURRENT_BINARY_DIR}/coi-sw.js" COPYONLY)

    set_target_properties(Daley PROPERTIES SUFFIX ".html")
    target_compile_options(Daley PRIVATE -pthread)

    # Only Data/ is packaged: never Save/ or Logs/. Save/ lives on IndexedDB instead (pre.js)
    target_link_options(Daley PRIVATE
        -pthread
        "SHELL:-s PTHREAD_POOL_SIZE=navigator.hardwareConcurrency"
        "SHELL:-s USE_WEBGL2=1"
        "SHELL:-s MIN_WEBGL_VERSION=2"
        "SHELL:-s MAX_WEBGL_VERSION=2"
        "SHELL:-s FULL_ES3=1"
        "SHELL:-s ALLOW_MEMORY_GROWTH=1"
        "SHELL:-s INITIAL_MEMORY=268435456"
        "SHELL:-s STACK_SIZE=4194304"
        "SHELL:-s DEFAULT_PTHREAD_STACK_SIZE=2097152"
        "SHELL:-s EXPORTED_RUNTIME_METHODS=['FS']"
        "SHELL:--preload-file \"${DALEY_RUN_DIR}/Data@/Data\""
        "SHELL:--exclude-file *IceCream.png" # Only the dev console background uses it, and web builds leave that out (Game.cpp)
        "SHELL:--shell-file \"${DALEY_SHELL_FILE}\""
        "SHELL:--pre-js \"${DALEY_PRE_JS}\""
        -lidbfs.js
    )
    # Relink (repackage Data) when the shell page or any data file changes. The build script reconfigures every time, which picks up new files.
    file(GLOB_RECURSE DALEY_DATA_FILES "${DALEY_RUN_DIR}/Data/*")
    set_property(TARGET Daley APPEND PROPERTY LINK_DEPENDS "${DALEY_SHELL_FILE}" "${DALEY_PRE_JS}" ${DALEY_DATA_FILES})
endif()
