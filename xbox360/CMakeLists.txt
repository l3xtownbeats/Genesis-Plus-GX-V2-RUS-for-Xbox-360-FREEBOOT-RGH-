cmake_minimum_required(VERSION 3.25)
project(genesis_pro_xbox360 LANGUAGES C CXX)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS ON)

set(GENESIS_PRO_IMGUI_DIR "" CACHE PATH "Path to imgui-xenon checkout on branch xenon")

set(GENESIS_PLUS_GX_SOURCE_DIR
    "${CMAKE_CURRENT_LIST_DIR}/../third_party/Genesis-Plus-GX"
    CACHE PATH "Pinned Genesis Plus GX source tree")
set(GENESIS_PLUS_GX_CORE_LIB
    "${GENESIS_PLUS_GX_SOURCE_DIR}/genesis_plus_gx_libretro_xenon360.a"
    CACHE FILEPATH "Statically built Genesis Plus GX Xenon archive")

if(NOT EXISTS "${GENESIS_PLUS_GX_SOURCE_DIR}/libretro/libretro-common/include/libretro.h")
    message(FATAL_ERROR "Genesis Plus GX submodule is missing; initialize submodules recursively")
endif()
if(NOT EXISTS "${GENESIS_PLUS_GX_CORE_LIB}")
    message(FATAL_ERROR "Static Genesis Plus GX Xenon archive is missing: ${GENESIS_PLUS_GX_CORE_LIB}")
endif()

add_library(genesis_plus_gx_core STATIC IMPORTED GLOBAL)
set_target_properties(genesis_plus_gx_core PROPERTIES
    IMPORTED_LOCATION "${GENESIS_PLUS_GX_CORE_LIB}")
if(NOT EXISTS "${GENESIS_PRO_IMGUI_DIR}/backends/imgui_impl_xsdk.cpp")
    message(FATAL_ERROR "Set GENESIS_PRO_IMGUI_DIR to the imgui-xenon checkout")
endif()

add_library(genesis_pro_imgui STATIC
    "${GENESIS_PRO_IMGUI_DIR}/imgui.cpp"
    "${GENESIS_PRO_IMGUI_DIR}/imgui_demo.cpp"
    "${GENESIS_PRO_IMGUI_DIR}/imgui_draw.cpp"
    "${GENESIS_PRO_IMGUI_DIR}/imgui_tables.cpp"
    "${GENESIS_PRO_IMGUI_DIR}/imgui_widgets.cpp"
)
target_include_directories(genesis_pro_imgui PUBLIC
    "${GENESIS_PRO_IMGUI_DIR}"
    "${GENESIS_PRO_IMGUI_DIR}/backends")
target_compile_definitions(genesis_pro_imgui PUBLIC IMGUI_DISABLE_DEFAULT_SHELL_FUNCTIONS)

add_executable(genesis_pro
    ../src/platform/xbox360/main.cpp
    ../src/core/genesis_plus_gx_static.cpp
    ../src/core/genesis_plus_gx_host.cpp
    ../src/platform/xbox360/background_dds.cpp
    ../src/menu/library_menu.c
    ../src/menu/library_menu_imgui.cpp
    ../src/library/rom_scanner.c
    "${GENESIS_PRO_IMGUI_DIR}/backends/imgui_impl_xsdk.cpp"
)
target_include_directories(genesis_pro PRIVATE
    ../src
    "${GENESIS_PRO_IMGUI_DIR}"
    "${GENESIS_PRO_IMGUI_DIR}/backends"
    "${GENESIS_PLUS_GX_SOURCE_DIR}/libretro/libretro-common/include")
target_link_libraries(genesis_pro PRIVATE genesis_pro_imgui genesis_plus_gx_core)
target_compile_options(genesis_pro PRIVATE -Wall -Wextra)

# Only compile shaders that fit the Xenos pixel-register budget.
# Heavy CRT-Royale / Mega Bezel source files stay experimental until
# optimized and measured below the hardware's 64-register limit.
xsdk_add_shaders(genesis_pro
    shaders/fullscreen.vert
    shaders/crt_light_single.frag
    shaders/bilinear_pre.frag
)

xsdk_add_xex(genesis_pro TITLE_ID 0x4750524F NAME "GENESIS PRO" VERSION 0.1.0.0)

# Copy runtime assets beside the generated XEX. Optional files are
# not required while the frontend uses its fallback background.
set(GENESIS_PRO_ASSET_SOURCE "${CMAKE_CURRENT_LIST_DIR}/../assets")
add_custom_command(TARGET genesis_pro POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${GENESIS_PRO_ASSET_SOURCE}"
            "$<TARGET_FILE_DIR:genesis_pro>/assets"
    COMMAND ${CMAKE_COMMAND} -E make_directory
            "$<TARGET_FILE_DIR:genesis_pro>/source"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${GENESIS_PLUS_GX_SOURCE_DIR}"
            "$<TARGET_FILE_DIR:genesis_pro>/source/Genesis-Plus-GX"
    COMMENT "Copy GENESIS PRO runtime assets and complete core source beside XEX"
)
