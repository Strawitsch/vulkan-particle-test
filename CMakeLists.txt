cmake_minimum_required(VERSION 3.16)
project(ParticleVulkan LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

# ---------------------------------------------------------------------
# Зависимости: Vulkan SDK, GLFW, Volk (опц.), VMA (через FetchContent)
# ---------------------------------------------------------------------
# ---------------------------------------------------------------------
# Windows: подсказка для поиска Vulkan SDK (Vulkan SDK Installer задаёт
# переменную окружения $VULKAN_SDK). CMake find_package(Vulkan) её использует,
# но на всякий случай добавляем явный путь.
# ---------------------------------------------------------------------
if(WIN32 AND DEFINED ENV{VULKAN_SDK})
    list(APPEND CMAKE_PREFIX_PATH "$ENV{VULKAN_SDK}")
endif()

find_package(Vulkan REQUIRED)
find_package(glfw3 QUIET)
find_package(Threads REQUIRED)

include(FetchContent)

FetchContent_Declare(
    vkma
    GIT_REPOSITORY https://github.com/GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator.git
    GIT_TAG        v3.0.13
)
FetchContent_MakeAvailable(vkma)


set(GLFW_TARGET "")
if(WIN32)
    FetchContent_Declare(
        glfw
        GIT_REPOSITORY https://github.com/glfw/glfw.git
        GIT_TAG        3.4
    )
    set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)   
    set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(glfw)
    set(GLFW_TARGET glfw)
else()
    if(NOT glfw3_FOUND)

        FetchContent_Declare(
            glfw
            GIT_REPOSITORY https://github.com/glfw/glfw.git
            GIT_TAG        3.4
        )
        set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
        set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
        set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
        FetchContent_MakeAvailable(glfw)
    endif()
    set(GLFW_TARGET glfw)
endif()

find_program(GLSLANG_VALIDATOR NAMES glslangValidator glslc)

if(WIN32 AND NOT GLSLANG_VALIDATOR AND DEFINED ENV{VULKAN_SDK})
    find_program(GLSLANG_VALIDATOR NAMES glslangValidator.exe glslc.exe
                 HINTS "$ENV{VULKAN_SDK}/Bin")
endif()

set(SHADER_SOURCES
    ${CMAKE_SOURCE_DIR}/shaders/particle.vert
    ${CMAKE_SOURCE_DIR}/shaders/particle.frag
    ${CMAKE_SOURCE_DIR}/shaders/mesh.vert
    ${CMAKE_SOURCE_DIR}/shaders/mesh.frag
)

set(COMPILED_SHADERS "")
foreach(src ${SHADER_SOURCES})
    get_filename_component(name ${src} NAME)
    set(out ${CMAKE_BINARY_DIR}/shaders/${name}.spv)
    if(GLSLANG_VALIDATOR)
        add_custom_command(
            OUTPUT ${out}
            COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_BINARY_DIR}/shaders
            COMMAND ${GLSLANG_VALIDATOR} -V --target-env vulkan1.2 ${src} -o ${out}
            DEPENDS ${src}
            COMMENT "Compiling shader ${name}"
        )
        list(APPEND COMPILED_SHADERS ${out})
    endif()
endforeach()

add_executable(${PROJECT_NAME}
    src/main.cpp
    src/core/VulkanContext.cpp
    src/app/ParticleSystem.cpp
    src/app/Commands.cpp
    src/app/Renderer.cpp
    src/app/Application.cpp
)

target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${vkma_SOURCE_DIR}/include
    ${Vulkan_INCLUDE_DIRS}
)

target_link_libraries(${PROJECT_NAME} PRIVATE
    ${Vulkan_LIBRARIES}
    ${GLFW_TARGET}
    Threads::Threads
)

target_compile_features(${PROJECT_NAME} PRIVATE cxx_std_17)

if(WIN32)
    target_link_libraries(${PROJECT_NAME} PRIVATE ws2_32)
    set_property(TARGET ${PROJECT_NAME} PROPERTY
                 MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    if(MSVC)
        target_compile_options(${PROJECT_NAME} PRIVATE /utf-8 /W3)
        target_compile_definitions(${PROJECT_NAME} PRIVATE
            _CRT_SECURE_NO_WARNINGS NOMINMAX WIN32_LEAN_AND_MEAN)
    endif()
endif()

if(COMPILED_SHADERS)
    add_dependencies(${PROJECT_NAME} ${COMPILED_SHADERS})
    add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_BINARY_DIR}/shaders $<TARGET_FILE_DIR:${PROJECT_NAME}>/shaders
    )
else()
    message(WARNING
        "glslangValidator/glslc not found: SPIR-V shaders will NOT be compiled. "
        "Install the Vulkan SDK and make sure its Bin directory is in PATH "
        "(on Windows: %VULKAN_SDK%\\Bin).")
endif()

enable_testing()
