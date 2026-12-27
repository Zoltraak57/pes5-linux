# Pro Evolution Soccer 5 (original Xbox), statically recompiled, running natively on Linux x86-64. The x86 code is
# recompiled on the PC first (build.sh), this build takes generated/ as it is, with the SDK's portable Linux runtime,
# the game's sources in src, the Linux host in linux/ and the Vulkan renderer moved from the Android build into
# src/d3d/vulkan_linux.cpp.

cmake_minimum_required(VERSION 3.25)
project(pes5_linux LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

get_filename_component(REPO ${CMAKE_CURRENT_SOURCE_DIR}/.. ABSOLUTE)
set(LINUX ${CMAKE_CURRENT_SOURCE_DIR})
set(GAME ${REPO}/src)
set(SDK ${REPO}/sdk)

if(NOT EXISTS ${SDK}/runtime/gpu/backend.h)
    message(FATAL_ERROR "The SDK is missing from ${SDK}")
endif()

# the recompiled code and the xbe it came from
set(XBE_GENERATED ${REPO}/generated/game CACHE PATH "the recompiled code of default.xbe")
set(XBE_IMAGE ${REPO}/assets/default.xbe CACHE FILEPATH "the xbe it was recompiled from")
set(GEN ${XBE_GENERATED})
set(XBE ${XBE_IMAGE})
if(NOT EXISTS ${GEN}/x86_func_mapping.cpp OR NOT EXISTS ${XBE})
    message(FATAL_ERROR "No recompiled code: put the game in assets/ and run build.sh, it writes generated/game")
endif()
file(STRINGS ${REPO}/config/game.toml GAME_PARTITIONS REGEX "^partitions *=")
string(REGEX MATCH "[0-9]+" GAME_PARTITIONS "${GAME_PARTITIONS}")
math(EXPR last "${GAME_PARTITIONS} - 1")
set(GEN_SOURCES ${GEN}/x86_func_mapping.cpp)
foreach(i RANGE ${last})
    list(APPEND GEN_SOURCES ${GEN}/x86_recomp.${i}.cpp)
endforeach()
file(SHA1 ${XBE} xbe_sha1)
file(CONFIGURE OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/image_sha1.cpp
     CONTENT "extern const char kImageSha1[] = \"${xbe_sha1}\";\n")

# the system's SDL3, Vulkan, glslang and toml++; ImGui and VMA fetched unless a checkout is in third_party/
find_package(SDL3 CONFIG REQUIRED)
find_package(Vulkan REQUIRED)
find_package(Threads REQUIRED)
find_package(glslang CONFIG REQUIRED)
find_package(tomlplusplus CONFIG REQUIRED)
# glslang's Arch package keeps its headers under include/glslang, which its target does not add
find_path(GLSLANG_INCLUDE_DIR SPIRV/GlslangToSpv.h PATH_SUFFIXES glslang)
if(NOT GLSLANG_INCLUDE_DIR)
    message(FATAL_ERROR "glslang headers not found (SPIRV/GlslangToSpv.h)")
endif()

include(FetchContent)
FetchContent_Declare(imgui GIT_REPOSITORY https://github.com/ocornut/imgui.git GIT_TAG v1.91.0 GIT_SHALLOW TRUE)
FetchContent_Declare(vma GIT_REPOSITORY https://github.com/GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator.git
                     GIT_TAG v3.1.0 GIT_SHALLOW TRUE SOURCE_SUBDIR none)
foreach(dep imgui vma)
    string(TOUPPER ${dep} DEP)
    if(EXISTS ${REPO}/third_party/${dep}/CMakeLists.txt OR EXISTS ${REPO}/third_party/${dep}/imgui.h
       OR EXISTS ${REPO}/third_party/${dep}/include/vk_mem_alloc.h)
        set(FETCHCONTENT_SOURCE_DIR_${DEP} ${REPO}/third_party/${dep})
    endif()
endforeach()
FetchContent_MakeAvailable(imgui vma)

# the SDK's Linux runtime: *_linux.cpp hosts and the portable kernel, GPU state and XDK layer
file(GLOB RUNTIME_SOURCES ${SDK}/runtime/*/*.cpp)
list(FILTER RUNTIME_SOURCES EXCLUDE REGEX
     "/runtime/app/(main|splash|system_info|game_code|handover)\\.cpp$|/runtime/gpu/(d3d12|render_thread|texturedumper)\\.cpp$|/runtime/audio/xaudio2\\.cpp$")
# the game's sources: its Linux Vulkan renderer (src/d3d/vulkan_linux.cpp), render thread and common code
file(GLOB GAME_SOURCES CONFIGURE_DEPENDS ${GAME}/*/*.cpp)
file(GLOB LINUX_SOURCES CONFIGURE_DEPENDS ${LINUX}/*.cpp)
set(IMGUI_SOURCES ${imgui_SOURCE_DIR}/imgui.cpp ${imgui_SOURCE_DIR}/imgui_draw.cpp ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp ${imgui_SOURCE_DIR}/backends/imgui_impl_vulkan.cpp)
# the renderer loads the UI's Vulkan entry points itself (ImGui_ImplVulkan_LoadFunctions)
set_source_files_properties(${imgui_SOURCE_DIR}/backends/imgui_impl_vulkan.cpp PROPERTIES
    COMPILE_DEFINITIONS IMGUI_IMPL_VULKAN_NO_PROTOTYPES)
# glslang's HLSL front end is behind ENABLE_HLSL, which the renderer's shader translator needs
set_source_files_properties(${GAME}/d3d/vk_shader.cpp PROPERTIES COMPILE_DEFINITIONS ENABLE_HLSL)

add_executable(pes5 ${RUNTIME_SOURCES} ${GAME_SOURCES} ${LINUX_SOURCES} ${GEN_SOURCES} ${IMGUI_SOURCES}
               ${CMAKE_CURRENT_BINARY_DIR}/image_sha1.cpp)
target_include_directories(pes5 PRIVATE ${LINUX} ${GAME} ${SDK}/runtime ${GEN} ${CMAKE_CURRENT_BINARY_DIR})
target_include_directories(pes5 SYSTEM PRIVATE ${GLSLANG_INCLUDE_DIR} ${imgui_SOURCE_DIR} ${vma_SOURCE_DIR}/include)
# x86 chars are signed, as the game's code and the runtime were written for; -march=x86-64-v2 as the SDK builds it
target_compile_options(pes5 PRIVATE -march=x86-64-v2 -fno-strict-aliasing -fsigned-char)
set_source_files_properties(${GEN_SOURCES} PROPERTIES COMPILE_OPTIONS "-O2;-g0;-w;-fno-strict-aliasing;-fsigned-char")
target_link_libraries(pes5 PRIVATE SDL3::SDL3 tomlplusplus::tomlplusplus Vulkan::Vulkan glslang::glslang glslang::SPIRV
                      glslang::glslang-default-resource-limits Threads::Threads ${CMAKE_DL_LIBS})

# Automated checks of keyboard and controller mappings, dead zones and their settings file round trip: they need no
# game files, window or controller.
enable_testing()
add_executable(controls_test ${REPO}/tests/controls_test.cpp ${GAME}/common/controls.cpp)
target_include_directories(controls_test PRIVATE ${GAME} ${SDK}/runtime)
target_compile_options(controls_test PRIVATE -march=x86-64-v2 -fno-strict-aliasing -fsigned-char)
target_link_libraries(controls_test PRIVATE tomlplusplus::tomlplusplus)
add_test(NAME controls COMMAND controls_test)
