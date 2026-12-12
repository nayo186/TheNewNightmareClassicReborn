# The program, by layers (bottom to top): util -> platform -> core -> scripts
# (the game's script language) -> app.
# A layer never includes a header of a layer above it. Every .cpp and .h of
# these folders is compiled (re-run CMake after adding or removing a file).

set(LAYERS util platform core scripts app)

set(SOURCES "")
foreach(layer ${LAYERS})
    file(GLOB_RECURSE layer_files CONFIGURE_DEPENDS "${layer}/*.cpp" "${layer}/*.h")
    source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}" FILES ${layer_files})
    list(APPEND SOURCES ${layer_files})
endforeach()

# Shaders: each .sc of platform/shaders is compiled by bgfx's shaderc into a
# header in the build folder (Direct3D on Windows, Metal on macOS, OpenGL
# 3.2+ on Linux, and Vulkan versions), read by platform/embeddedShaders.cpp.
# Android has no shaderc: its headers (OpenGL ES and Vulkan) are made on the
# PC beforehand and kept in platform/shaders/android (tools/makeAndroidShaders.py)
set(SHADER_DIR "${CMAKE_CURRENT_SOURCE_DIR}/platform/shaders")
set(SHADER_OUT "${CMAKE_CURRENT_BINARY_DIR}/shaders")
set(SHADER_HEADERS "")
macro(add_shader_program vs ps varying)
    if(NOT ANDROID)
        bgfx_compile_shaders(SHADERS "${SHADER_DIR}/${vs}.sc" TYPE VERTEX AS_HEADERS
            VARYING_DEF "${SHADER_DIR}/${varying}.sc" INCLUDE_DIRS "${BGFX_DIR}/src" "${SHADER_DIR}"
            OUTPUT_DIR "${SHADER_OUT}" OUT_FILES_VAR vs_out)
        bgfx_compile_shaders(SHADERS "${SHADER_DIR}/${ps}.sc" TYPE FRAGMENT AS_HEADERS
            VARYING_DEF "${SHADER_DIR}/${varying}.sc" INCLUDE_DIRS "${BGFX_DIR}/src" "${SHADER_DIR}"
            OUTPUT_DIR "${SHADER_OUT}" OUT_FILES_VAR ps_out)
        list(APPEND SHADER_HEADERS ${vs_out} ${ps_out})
        if(UNIX AND NOT APPLE)
            # bgfx's own rule makes OpenGL 2.1 (profile 120): ours, GLSL 1.50 (OpenGL 3.2 and later)
            foreach(part vs ps)
                if(part STREQUAL "vs")
                    set(shader_name ${vs})
                    set(shader_type vertex)
                else()
                    set(shader_name ${ps})
                    set(shader_type fragment)
                endif()
                set(shader_header "${SHADER_OUT}/glsl150/${shader_name}.sc.bin.h")
                add_custom_command(OUTPUT "${shader_header}"
                    COMMAND ${CMAKE_COMMAND} -E make_directory "${SHADER_OUT}/glsl150"
                    COMMAND bgfx::shaderc -f "${SHADER_DIR}/${shader_name}.sc" -i "${BGFX_DIR}/src" -i "${SHADER_DIR}"
                        -o "${shader_header}" --bin2c ${shader_name}_glsl --platform linux --type ${shader_type}
                        --varyingdef "${SHADER_DIR}/${varying}.sc" --profile 150 -O 3 --Werror
                    MAIN_DEPENDENCY "${SHADER_DIR}/${shader_name}.sc"
                    DEPENDS "${SHADER_DIR}/${varying}.sc")
                list(APPEND SHADER_HEADERS "${shader_header}")
            endforeach()
        endif()
    endif()
    list(APPEND SOURCES "${SHADER_DIR}/${vs}.sc" "${SHADER_DIR}/${ps}.sc" "${SHADER_DIR}/${varying}.sc")
endmacro()

add_shader_program(picture_vs picture_ps picture.varying.def)
add_shader_program(foreground_vs foreground_ps scene.varying.def)
add_shader_program(model_vs model_ps scene.varying.def)
add_shader_program(overlay_vs overlay_ps overlay.varying.def)
add_shader_program(beam_vs beam_ps scene.varying.def)
add_shader_program(shadow_vs shadow_ps overlay.varying.def)
add_shader_program(grain_vs grain_ps overlay.varying.def)
add_shader_program(air_vs air_ps overlay.varying.def)
# Pieces shared by several shaders: changing one compiles the shaders again
# (shaderc's rule only knows the .sc and its varying file)
file(GLOB SHADER_INCLUDES CONFIGURE_DEPENDS "${SHADER_DIR}/*.sh")
list(APPEND SOURCES ${SHADER_INCLUDES})
foreach(header ${SHADER_HEADERS})
    add_custom_command(OUTPUT "${header}" APPEND DEPENDS ${SHADER_INCLUDES})
endforeach()

source_group("platform/shaders" FILES ${SHADER_HEADERS})

# Our own menus (F1) are drawn with Dear ImGui in the launcher's look: its
# Inter font compiled into the game too (toolsAssets.h), and the pad's
# picture of Controller Setup (assets/controller.png)
set(TOOLS_ASSETS "${CMAKE_CURRENT_SOURCE_DIR}/launcher/assets/fonts/Inter-Regular.ttf"
                 "${CMAKE_CURRENT_SOURCE_DIR}/launcher/assets/fonts/Inter-SemiBold.ttf"
                 "${CMAKE_CURRENT_SOURCE_DIR}/assets/controller.png")
string(REPLACE ";" "," TOOLS_ASSET_LIST "${TOOLS_ASSETS}")
set(TOOLS_ASSET_CODE "${CMAKE_CURRENT_BINARY_DIR}/toolsAssets.cpp")
add_custom_command(
    OUTPUT "${TOOLS_ASSET_CODE}"
    COMMAND ${CMAKE_COMMAND} "-DFILES=${TOOLS_ASSET_LIST}" "-DOUTPUT=${TOOLS_ASSET_CODE}"
            -DHEADER=toolsAssets.h -DFUNCTION=toolsAsset -DTYPE=ToolsAsset
            -P "${CMAKE_CURRENT_SOURCE_DIR}/launcher/embedFiles.cmake"
    DEPENDS ${TOOLS_ASSETS} "${CMAKE_CURRENT_SOURCE_DIR}/launcher/embedFiles.cmake"
    COMMENT "Embedding the fonts of the game's own menus")
set(GAME_IMGUI_DIR "${THIRD_PARTY}/imgui")

# The launcher's files, pictures and fonts (launcher/assets), compiled in
set(LAUNCHER_DIR "${CMAKE_CURRENT_SOURCE_DIR}/launcher")
set(LAUNCHER_ASSETS "${LAUNCHER_DIR}/assets/cover.jpg" "${LAUNCHER_DIR}/assets/banner.jpg"
                    "${LAUNCHER_DIR}/assets/fonts/Inter-Regular.ttf" "${LAUNCHER_DIR}/assets/fonts/Inter-SemiBold.ttf")
string(REPLACE ";" "," LAUNCHER_ASSET_LIST "${LAUNCHER_ASSETS}")
set(LAUNCHER_ASSET_CODE "${CMAKE_CURRENT_BINARY_DIR}/launcherAssets.cpp")
add_custom_command(
    OUTPUT "${LAUNCHER_ASSET_CODE}"
    COMMAND ${CMAKE_COMMAND} "-DFILES=${LAUNCHER_ASSET_LIST}" "-DOUTPUT=${LAUNCHER_ASSET_CODE}"
            -P "${LAUNCHER_DIR}/embedFiles.cmake"
    DEPENDS ${LAUNCHER_ASSETS} "${LAUNCHER_DIR}/embedFiles.cmake"
    COMMENT "Embedding the launcher's pictures and fonts")
file(GLOB LAUNCHER_SOURCES CONFIGURE_DEPENDS "${LAUNCHER_DIR}/*.cpp" "${LAUNCHER_DIR}/*.h")
# The version of this build, shown by the launcher and written in the game's
# play log (tools/makeRelease.py sets it)
set(NEWNIGHTMARE_VERSION "dev" CACHE STRING "Version of this build (release tag without v)")

set(GAME_IMGUI_SOURCES "${GAME_IMGUI_DIR}/imgui.cpp" "${GAME_IMGUI_DIR}/imgui_draw.cpp"
    "${GAME_IMGUI_DIR}/imgui_tables.cpp" "${GAME_IMGUI_DIR}/imgui_widgets.cpp")
if(ANDROID)
    # Android runs one program per app: the game and the launcher in one
    # library, libmain.so, which SDL's Java side loads and starts (the
    # launcher's screen first, app/main.cpp). The launcher's own files, without
    # what the game already has
    add_library(NewNightmare SHARED ${SOURCES} ${LAUNCHER_SOURCES} "${LAUNCHER_DIR}/knownFiles.inc"
        "${LAUNCHER_ASSET_CODE}" "${TOOLS_ASSET_CODE}" ${GAME_IMGUI_SOURCES}
        "${GAME_IMGUI_DIR}/backends/imgui_impl_sdl3.cpp" "${GAME_IMGUI_DIR}/backends/imgui_impl_sdlrenderer3.cpp")
    set_target_properties(NewNightmare PROPERTIES OUTPUT_NAME main)
    target_include_directories(NewNightmare PRIVATE ${LAYERS} launcher "${SHADER_DIR}/android"
        "${THIRD_PARTY}/bgfx.cmake/bimg/3rdparty/stb" "${GAME_IMGUI_DIR}" "${GAME_IMGUI_DIR}/backends")
else()
    add_executable(NewNightmare ${SOURCES} ${SHADER_HEADERS} "${TOOLS_ASSET_CODE}" ${GAME_IMGUI_SOURCES})
    target_include_directories(NewNightmare PRIVATE ${LAYERS} "${SHADER_OUT}"
        "${THIRD_PARTY}/bgfx.cmake/bimg/3rdparty/stb" "${GAME_IMGUI_DIR}")
endif()
target_link_libraries(NewNightmare PRIVATE bgfx bx SDL3-static zlibstatic)
if(ANDROID)
    # Android's own: OpenGL ES and its window (EGL), the app's window and its log
    target_link_libraries(NewNightmare PRIVATE EGL GLESv3 android log)
endif()
if(NEWNIGHTMARE_VIDEO)
    target_link_libraries(NewNightmare PRIVATE ffmpeg)
    target_compile_definitions(NewNightmare PRIVATE NEWNIGHTMARE_VIDEO=1)
    # Its DLLs next to the program (on Android Gradle puts them in the app)
    if(NOT ANDROID)
        add_custom_command(TARGET NewNightmare POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different ${FFMPEG_DLLS} "$<TARGET_FILE_DIR:NewNightmare>")
    endif()
    if(ANDROID)
        # Android finds them among the app's libraries
    elseif(APPLE)
        # macOS looks for them next to the program, as Windows does
        set_target_properties(NewNightmare PROPERTIES BUILD_RPATH "@executable_path" INSTALL_RPATH "@executable_path")
    elseif(NOT WIN32)
        # Linux looks for them next to the program, as Windows does
        set_target_properties(NewNightmare PROPERTIES BUILD_RPATH "$ORIGIN" INSTALL_RPATH "$ORIGIN")
    endif()
endif()
# Tools for development (viewer keys: cameras, levels, light, characters,
# hands, animations, actors, sounds, renderer; --level and --camera; the
# window title with what is shown). Off for players' builds:
#   cmake ... -DNEWNIGHTMARE_DEV_TOOLS=OFF
option(NEWNIGHTMARE_DEV_TOOLS "Viewer keys and options for development" ON)
if(NEWNIGHTMARE_DEV_TOOLS)
    target_compile_definitions(NewNightmare PRIVATE NEWNIGHTMARE_DEV_TOOLS=1)
else()
    target_compile_definitions(NewNightmare PRIVATE NEWNIGHTMARE_DEV_TOOLS=0)
endif()
if(MSVC)
    target_compile_options(NewNightmare PRIVATE /W4 /Zc:__cplusplus /Zc:preprocessor /utf-8)
    target_compile_definitions(NewNightmare PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()

set_target_properties(NewNightmare PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<CONFIG>"
    VS_DEBUGGER_WORKING_DIRECTORY "$<TARGET_FILE_DIR:NewNightmare>"
    # No console window (not even in Debug: the program writes nothing to it)
    WIN32_EXECUTABLE TRUE)

# Folder of the game given to the program when Visual Studio starts it (F5):
#   cmake ... -DNEWNIGHTMARE_DATA="C:/Games/Alone in the Dark - The New Nightmare"
set(NEWNIGHTMARE_DATA "" CACHE PATH "Game data folder passed with --data when started from Visual Studio")
if(NEWNIGHTMARE_DATA)
    set_target_properties(NewNightmare PROPERTIES VS_DEBUGGER_COMMAND_ARGUMENTS "--data \"${NEWNIGHTMARE_DATA}\"")
endif()

# The game too: its play log says which version wrote it
target_compile_definitions(NewNightmare PRIVATE NEWNIGHTMARE_VERSION="${NEWNIGHTMARE_VERSION}")

# Launcher.exe: the window before the game (finds the game's folder, checks
# its files against GOG's, starts NewNightmare.exe). Dear ImGui drawn with
# SDL's renderer. On Android it is inside the game's library (above)
if(NOT ANDROID)
    set(IMGUI_DIR "${THIRD_PARTY}/imgui")
    add_executable(Launcher ${LAUNCHER_SOURCES} "${LAUNCHER_DIR}/knownFiles.inc" "${LAUNCHER_ASSET_CODE}"
        platform/gameFolder.cpp platform/userData.cpp util/gamePath.cpp util/cdImage.cpp util/discSet.cpp
        util/installShieldCab.cpp
        "${IMGUI_DIR}/imgui.cpp" "${IMGUI_DIR}/imgui_draw.cpp" "${IMGUI_DIR}/imgui_tables.cpp"
        "${IMGUI_DIR}/imgui_widgets.cpp" "${IMGUI_DIR}/backends/imgui_impl_sdl3.cpp"
        "${IMGUI_DIR}/backends/imgui_impl_sdlrenderer3.cpp")
    target_include_directories(Launcher PRIVATE launcher platform util "${IMGUI_DIR}" "${IMGUI_DIR}/backends"
        "${THIRD_PARTY}/bgfx.cmake/bimg/3rdparty/stb")
    target_link_libraries(Launcher PRIVATE SDL3-static zlibstatic)
    target_compile_definitions(Launcher PRIVATE NEWNIGHTMARE_VERSION="${NEWNIGHTMARE_VERSION}")
    if(MSVC)
        target_compile_options(Launcher PRIVATE /utf-8)
        target_compile_definitions(Launcher PRIVATE _CRT_SECURE_NO_WARNINGS)
    endif()
    set_target_properties(Launcher PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<CONFIG>"
        VS_DEBUGGER_WORKING_DIRECTORY "$<TARGET_FILE_DIR:Launcher>"
        WIN32_EXECUTABLE TRUE)
    # The project's icon and the programs' names and version, for Explorer
    # (src/assets/newNightmare.ico, drawn by tools/makeIcon.py)
    if(WIN32)
        target_sources(NewNightmare PRIVATE app/newNightmare.rc)
        target_sources(Launcher PRIVATE launcher/launcher.rc)
    endif()
    # Building it builds the game next to it, so F5 always starts the game as it is
    add_dependencies(Launcher NewNightmare)
    if(NEWNIGHTMARE_DATA)
        set_target_properties(Launcher PROPERTIES VS_DEBUGGER_COMMAND_ARGUMENTS "--data \"${NEWNIGHTMARE_DATA}\"")
    endif()
endif()
