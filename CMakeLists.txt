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
        if(WIN32)
            set(WITH_SSL SCHANNEL CACHE STRING "" FORCE)
            set(WITH_UNIT_TESTS OFF CACHE BOOL "" FORCE)
            set(WITH_CURL OFF CACHE BOOL "" FORCE)
            set(WITH_EXTERNAL_ZLIB OFF CACHE BOOL "" FORCE)
            FetchContent_Declare(mariadb_connector
                GIT_REPOSITORY https://github.com/mariadb-corporation/mariadb-connector-c.git
                GIT_TAG v3.4.5
                GIT_SHALLOW TRUE
                GIT_SUBMODULES_RECURSE TRUE)
            if(CMAKE_VERSION VERSION_GREATER_EQUAL "4.0")
                set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
            endif()
            set(INSTALL_PLUGINDIR "lib/mariadb/plugin" CACHE STRING "MariaDB authentication plugin directory" FORCE)
            set(INSTALL_LAYOUT DEFAULT CACHE STRING "MariaDB installation layout" FORCE)
            add_compile_definitions(WIN32_LEAN_AND_MEAN)
            FetchContent_MakeAvailable(mariadb_connector)
            if(MSVC AND TARGET mariadb_obj)
                target_compile_options(mariadb_obj PRIVATE /FIwinsock2.h)
            endif()
            set(MARIADB_INCLUDE_DIR "${mariadb_connector_SOURCE_DIR}/include;${mariadb_connector_BINARY_DIR}/include")
            set(MARIADB_LIBRARY libmariadb)
            set(MARIADB_FROM_SOURCE TRUE)
        else()
            message(FATAL_ERROR "Install MariaDB Connector/C development package.")
        endif()
    endif()
    target_include_directories(legacystrike_server PRIVATE ${MARIADB_INCLUDE_DIR})
    target_link_libraries(legacystrike_server PRIVATE legacy_shared enet ${MARIADB_LIBRARY})
    if(WIN32 AND MARIADB_FROM_SOURCE)
        add_custom_command(TARGET legacystrike_server POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:libmariadb>" "$<TARGET_FILE_DIR:legacystrike_server>")
        foreach(plugin dialog client_ed25519 caching_sha2_password sha256_password parsec auth_gssapi_client mysql_clear_password pvio_shmem)
            if(TARGET ${plugin})
                get_target_property(plugin_type ${plugin} TYPE)
                if(plugin_type STREQUAL "MODULE_LIBRARY" OR plugin_type STREQUAL "SHARED_LIBRARY")
                    add_dependencies(legacystrike_server ${plugin})
                    add_custom_command(TARGET legacystrike_server POST_BUILD
                        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:legacystrike_server>/plugins"
                        COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:${plugin}>" "$<TARGET_FILE_DIR:legacystrike_server>/plugins")
                endif()
            endif()
        endforeach()
    elseif(WIN32)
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
        target_link_libraries(legacystrike_client PRIVATE winmm ws2_32 windowscodecs ole32)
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
