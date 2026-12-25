cmake_minimum_required(VERSION 3.21)
project(LegacyStrike VERSION 0.4.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# Prevent <Windows.h> from defining min/max macros, which collide with
# std::min/std::max in the game code when building with MSVC.
if(WIN32)
    add_compile_definitions(NOMINMAX)
endif()

option(LEGACYSTRIKE_BUILD_CLIENT "Build the graphical game client" ON)
option(LEGACYSTRIKE_BUILD_SERVER "Build the dedicated server" ON)

include(FetchContent)

set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
    glfw
    GIT_REPOSITORY https://github.com/glfw/glfw.git
    GIT_TAG 3.4
    GIT_SHALLOW TRUE
)

FetchContent_Declare(
    glm
    GIT_REPOSITORY https://github.com/g-truc/glm.git
    GIT_TAG 1.0.1
    GIT_SHALLOW TRUE
)

set(ENET_BUILD_TESTS OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
    enet
    GIT_REPOSITORY https://github.com/lsalzman/enet.git
    GIT_TAG v1.3.18
    GIT_SHALLOW TRUE
)

FetchContent_Declare(
    imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.90.9
    GIT_SHALLOW TRUE
)

FetchContent_MakeAvailable(glm enet)

# ENet 1.3.18 uses a directory-wide include_directories() in its own
# CMake project, which is not propagated to targets that link against ENet
# through FetchContent. Expose the public headers explicitly so
# <enet/enet.h> works in LegacyStrike client/server targets.
target_include_directories(enet PUBLIC
    ${enet_SOURCE_DIR}/include
)

if(WIN32)
    # ENet 1.3.18 still uses a couple of legacy Winsock lookup functions.
    # They are valid for this dependency; suppress MSVC's deprecation noise.
    target_compile_definitions(enet PRIVATE _WINSOCK_DEPRECATED_NO_WARNINGS)
endif()

if(LEGACYSTRIKE_BUILD_CLIENT)
    find_package(OpenGL REQUIRED)
    FetchContent_MakeAvailable(glfw imgui)
    FetchContent_Declare(nanosvg
        GIT_REPOSITORY https://github.com/memononen/nanosvg.git
        GIT_TAG master
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(nanosvg)

    add_library(imgui_lib STATIC
        ${imgui_SOURCE_DIR}/imgui.cpp
        ${imgui_SOURCE_DIR}/imgui_draw.cpp
        ${imgui_SOURCE_DIR}/imgui_tables.cpp
        ${imgui_SOURCE_DIR}/imgui_widgets.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
    )
    target_include_directories(imgui_lib PUBLIC
        ${imgui_SOURCE_DIR}
        ${imgui_SOURCE_DIR}/backends
    )
    target_link_libraries(imgui_lib PUBLIC glfw OpenGL::GL)
endif()


add_library(legacy_engine STATIC
    engine/src/ModelAsset.cpp
    engine/src/GoldSrcMdl.cpp
)
target_include_directories(legacy_engine PUBLIC engine/include)
target_link_libraries(legacy_engine PUBLIC glm::glm)

add_library(legacy_shared STATIC
    shared/src/Map.cpp
    shared/src/Movement.cpp
    shared/src/Ballistics.cpp
)
target_include_directories(legacy_shared PUBLIC shared/include)
target_link_libraries(legacy_shared PUBLIC glm::glm legacy_engine)
target_compile_definitions(legacy_shared PUBLIC
    LEGACYSTRIKE_ASSET_DIR="${CMAKE_SOURCE_DIR}/assets"
)

if(MSVC)
    target_compile_options(legacy_shared PRIVATE /W4 /permissive-)
else()
    target_compile_options(legacy_shared PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(LEGACYSTRIKE_BUILD_SERVER)
    set(LEGACYSTRIKE_SERVER_SOURCES
        server/src/main.cpp
        server/src/app/DedicatedServer.cpp
        server/src/app/DedicatedServer.hpp
    )
    add_executable(legacystrike_server ${LEGACYSTRIKE_SERVER_SOURCES})
    source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}/server/src" PREFIX "server" FILES
        "${CMAKE_CURRENT_SOURCE_DIR}/server/src/main.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/server/src/app/DedicatedServer.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/server/src/app/DedicatedServer.hpp"
    )
    target_include_directories(legacystrike_server PRIVATE server/src)
    find_path(MARIADB_INCLUDE_DIR mysql.h HINTS "$ENV{ProgramFiles}/MariaDB/MariaDB Connector C" "$ENV{ProgramFiles}/MariaDB Connector C" PATH_SUFFIXES include include/mariadb mariadb)
    find_library(MARIADB_LIBRARY NAMES libmariadb mariadb HINTS "$ENV{ProgramFiles}/MariaDB/MariaDB Connector C" "$ENV{ProgramFiles}/MariaDB Connector C" PATH_SUFFIXES lib lib/mariadb)
    if(NOT MARIADB_INCLUDE_DIR OR NOT MARIADB_LIBRARY)
        if(WIN32 AND CMAKE_SIZEOF_VOID_P EQUAL 8)
            set(MARIADB_PACKAGE_DIR "${CMAKE_BINARY_DIR}/_deps/mariadb-connector")
            file(MAKE_DIRECTORY "${MARIADB_PACKAGE_DIR}")
            set(MARIADB_ARCHIVE "${MARIADB_PACKAGE_DIR}/connector.zip")
            if(NOT EXISTS "${MARIADB_PACKAGE_DIR}/mariadb-connector-c-3.4.5-win64/include/mysql.h")
                file(DOWNLOAD
                    "https://archive.mariadb.org/connector-c-3.4.5/mariadb-connector-c-3.4.5-win64.zip"
                    "${MARIADB_ARCHIVE}" TLS_VERIFY ON STATUS MARIADB_DOWNLOAD_STATUS SHOW_PROGRESS)
                list(GET MARIADB_DOWNLOAD_STATUS 0 MARIADB_DOWNLOAD_CODE)
                if(NOT MARIADB_DOWNLOAD_CODE EQUAL 0)
                    file(REMOVE "${MARIADB_ARCHIVE}")
                    message(FATAL_ERROR "MariaDB Connector/C download failed: ${MARIADB_DOWNLOAD_STATUS}")
                endif()
                file(ARCHIVE_EXTRACT INPUT "${MARIADB_ARCHIVE}" DESTINATION "${MARIADB_PACKAGE_DIR}")
            endif()
            file(GLOB_RECURSE MARIADB_HEADERS "${MARIADB_PACKAGE_DIR}/mysql.h")
            file(GLOB_RECURSE MARIADB_LIBRARIES "${MARIADB_PACKAGE_DIR}/libmariadb.lib")
            file(GLOB_RECURSE MARIADB_DLLS "${MARIADB_PACKAGE_DIR}/libmariadb.dll")
            if(NOT MARIADB_HEADERS OR NOT MARIADB_LIBRARIES OR NOT MARIADB_DLLS)
                message(FATAL_ERROR "MariaDB Connector/C archive is missing required files.")
            endif()
            list(GET MARIADB_HEADERS 0 MARIADB_HEADER)
            get_filename_component(MARIADB_INCLUDE_DIR "${MARIADB_HEADER}" DIRECTORY)
            list(GET MARIADB_LIBRARIES 0 MARIADB_LIBRARY)
            list(GET MARIADB_DLLS 0 MARIADB_DLL)
        else()
            message(FATAL_ERROR "Install MariaDB Connector/C development package.")
        endif()
    endif()
    target_include_directories(legacystrike_server PRIVATE ${MARIADB_INCLUDE_DIR})
    target_link_libraries(legacystrike_server PRIVATE legacy_shared enet ${MARIADB_LIBRARY})
    if(WIN32)
        get_filename_component(MARIADB_LIB_DIR "${MARIADB_LIBRARY}" DIRECTORY)
        find_file(MARIADB_DLL libmariadb.dll HINTS "${MARIADB_LIB_DIR}" "${MARIADB_LIB_DIR}/../bin")
        if(MARIADB_DLL)
            add_custom_command(TARGET legacystrike_server POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different "${MARIADB_DLL}" "$<TARGET_FILE_DIR:legacystrike_server>")
        endif()
    endif()
    if(WIN32)
        target_link_libraries(legacystrike_server PRIVATE winmm ws2_32)
    endif()
endif()

if(LEGACYSTRIKE_BUILD_CLIENT)
    set(LEGACYSTRIKE_CLIENT_SOURCES
        client/src/main.cpp
        client/src/app/GameClient.cpp
        client/src/app/GameClient.hpp
        client/src/audio/SoundSystem.cpp
        client/src/audio/SoundSystem.hpp
        client/src/config/ClientConfig.cpp
        client/src/config/ClientConfig.hpp
        client/src/debug/DebugOverlay.cpp
        client/src/debug/DebugOverlay.hpp
        client/src/effects/EffectsSystem.cpp
        client/src/effects/EffectsSystem.hpp
        client/src/game/PlayerAudioController.cpp
        client/src/game/PlayerAudioController.hpp
        client/src/game/WeaponController.cpp
        client/src/game/WeaponController.hpp
        client/src/game/WeaponTypes.hpp
        client/src/network/NetworkClient.cpp
        client/src/network/NetworkClient.hpp
        client/src/network/ServerBrowser.cpp
        client/src/network/ServerBrowser.hpp
        client/src/rendering/Renderer.cpp
        client/src/rendering/Renderer.hpp
        client/src/ui/ChatOverlay.cpp
        client/src/ui/ConsoleOverlay.cpp
        client/src/ui/ConsoleOverlay.hpp
        client/src/ui/ChatOverlay.hpp
        client/src/ui/HudRenderer.cpp
        client/src/ui/HudRenderer.hpp
        client/src/ui/KillFeed.cpp
        client/src/ui/KillFeed.hpp
        client/src/ui/MenuController.cpp
        client/src/ui/MenuController.hpp
        client/src/ui/GameMenus.cpp
        client/src/ui/GameMenus.hpp
        client/src/ui/RadarOverlay.cpp
        client/src/ui/RadarOverlay.hpp
        client/src/ui/NotificationCenter.cpp
        client/src/ui/NotificationCenter.hpp
    )
    add_executable(legacystrike_client ${LEGACYSTRIKE_CLIENT_SOURCES})
    source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}/client/src" PREFIX "client" FILES ${LEGACYSTRIKE_CLIENT_SOURCES})
    target_include_directories(legacystrike_client PRIVATE client/src ${nanosvg_SOURCE_DIR}/src)
    target_link_libraries(legacystrike_client PRIVATE
        legacy_shared
        enet
        glfw
        imgui_lib
        OpenGL::GL
    )
    if(WIN32)
        target_link_libraries(legacystrike_client PRIVATE winmm ws2_32)
        set_target_properties(legacystrike_client PROPERTIES WIN32_EXECUTABLE ON)
    endif()
endif()

add_custom_target(copy_assets ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_SOURCE_DIR}/assets
            ${CMAKE_BINARY_DIR}/assets
    COMMENT "Copying LegacyStrike assets"
)
if(TARGET legacystrike_client)
    add_dependencies(legacystrike_client copy_assets)
endif()
if(TARGET legacystrike_server)
    add_dependencies(legacystrike_server copy_assets)
endif()
