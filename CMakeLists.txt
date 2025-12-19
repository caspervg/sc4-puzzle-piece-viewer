cmake_minimum_required(VERSION 3.20)
project(SC4PuzzlePieceViewer)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if (WIN32)
    add_compile_definitions(WIN32_LEAN_AND_MEAN NOMINMAX)
endif()

include(FetchContent)

find_package(raylib QUIET)
if (NOT raylib_FOUND)
    FetchContent_Declare(
            raylib
            GIT_REPOSITORY https://github.com/raysan5/raylib.git
            GIT_TAG 5.5
            GIT_SHALLOW 1
    )
    FetchContent_MakeAvailable(raylib)
endif()

set(IMGUI_VERSION 1.92.4-docking)
set(IMGUI_TAG e7d2d636affeeac1fc7175fb13472ca02d1bc0d1)
FetchContent_Declare(
        imgui
        GIT_REPOSITORY https://github.com/ocornut/imgui.git
        GIT_TAG ${IMGUI_TAG}
)
FetchContent_MakeAvailable(imgui)
add_library(imgui STATIC
        ${imgui_SOURCE_DIR}/imgui.cpp
        ${imgui_SOURCE_DIR}/imgui_demo.cpp
        ${imgui_SOURCE_DIR}/imgui_draw.cpp
        ${imgui_SOURCE_DIR}/imgui_tables.cpp
        ${imgui_SOURCE_DIR}/imgui_widgets.cpp)
add_library(imgui::imgui ALIAS imgui)
target_include_directories(imgui INTERFACE ${imgui_SOURCE_DIR})

set (RLIMGUI_TAG 4d8a61842903978bc42adf3347cd34f4e6524efc)
if (NOT TARGET rlimgui)
    FetchContent_Declare(
            rlimgui
            GIT_REPOSITORY https://github.com/raylib-extras/rlImGui.git
            GIT_TAG ${RLIMGUI_TAG}
    )
    FetchContent_MakeAvailable(rlimgui)
    add_library(rlimgui STATIC ${rlimgui_SOURCE_DIR}/rlImGui.cpp)
    target_include_directories(rlimgui PUBLIC ${rlimgui_SOURCE_DIR} PRIVATE ${raylib_SOURCE_DIR} ${imgui_SOURCE_DIR})
    target_link_libraries(rlimgui PUBLIC imgui raylib)
endif()

set(DBPFKit_VERSION v0.0.3)
set(DBPFKit_TAG fdf457e1aeb7c04e9083313544c0c77740fbc2bd)
FetchContent_Declare(
        DBPFKit
        GIT_REPOSITORY https://github.com/caspervg/DBPFKit
        GIT_TAG ${DBPFKit_TAG}
        GIT_SHALLOW 1
)
FetchContent_MakeAvailable(DBPFKit)

set(rlge_VERSION v0.0.2)
set(RLGE_LOCAL_SOURCE_DIR ${CMAKE_CURRENT_LIST_DIR}/../rlge)
set(RLGE_FETCH_RAYLIB OFF CACHE BOOL "" FORCE)
set(RLGE_FETCH_IMGUI OFF CACHE BOOL "" FORCE)
set(RLGE_FETCH_RLIMGUI OFF CACHE BOOL "" FORCE)
set(RLGE_TAG b6b619dc1c0f074914c705f8ee9e184ddb29215e)
FetchContent_Declare(
        rlge
        GIT_REPOSITORY https://github.com/caspervg/rlge
        GIT_TAG ${RLGE_TAG}
        GIT_SHALLOW 1
)
FetchContent_MakeAvailable(rlge)

set(tomlplusplus_TAG v3.4.0)
FetchContent_Declare(
        tomlplusplus
        GIT_REPOSITORY https://github.com/marzer/tomlplusplus
        GIT_TAG ${tomlplusplus_TAG}
        GIT_SHALLOW 1
)
FetchContent_MakeAvailable(tomlplusplus)

add_executable(SC4PuzzlePieceViewer
        src/main.cpp
        src/app/application.cpp
        src/app/events.hpp
        src/services/plugin_locator.cpp
        src/services/dbpf_index_service.cpp
        src/services/dbpf_reader_cache.cpp
        src/services/model_factory.cpp
        src/domain/piece.hpp
        src/domain/piece_colors.cpp
        src/domain/piece_model_resolver.cpp
        src/domain/rul0_repository.cpp
        src/ui/scenes/loading_scene.cpp
        src/ui/scenes/puzzle_pieces_scene.cpp
        src/ui/scenes/puzzle_piece_preview_scene.cpp
        src/util/config_loader.cpp
        src/util/mesh_builder.cpp
        src/util/texture_loader.cpp
)

target_link_libraries(SC4PuzzlePieceViewer PRIVATE raylib imgui rlimgui DBPFKitLib rlge tomlplusplus::tomlplusplus)

if (WIN32)
    target_compile_definitions(SC4PuzzlePieceViewer PRIVATE
            WIN32_LEAN_AND_MEAN
            NOMINMAX
            NOGDI
            NOUSER
            MMNOSOUND
    )

    target_link_options(SC4PuzzlePieceViewer PRIVATE
            /FORCE:MULTIPLE
            /IGNORE:4006,4221
    )
endif()
