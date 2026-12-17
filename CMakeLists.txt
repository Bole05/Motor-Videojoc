cmake_minimum_required(VERSION 3.15)

if(NOT DEFINED CMAKE_TOOLCHAIN_FILE OR NOT EXISTS "${CMAKE_TOOLCHAIN_FILE}")
    set(VCPKG_CANDIDATES
        "$ENV{VCPKG_ROOT}"
        "$ENV{USERPROFILE}/Desktop/vcpkg"
        "$ENV{USERPROFILE}/vcpkg"
        "C:/vcpkg"
        "C:/src/vcpkg"
    )
    foreach(dir IN LISTS VCPKG_CANDIDATES)
        if(NOT dir STREQUAL "" AND EXISTS "${dir}/scripts/buildsystems/vcpkg.cmake")
            set(CMAKE_TOOLCHAIN_FILE "${dir}/scripts/buildsystems/vcpkg.cmake" CACHE FILEPATH "vcpkg toolchain" FORCE)
            break()
        endif()
    endforeach()
    if(NOT EXISTS "${CMAKE_TOOLCHAIN_FILE}")
        message(FATAL_ERROR
            "No se encuentra vcpkg. Define la variable de entorno VCPKG_ROOT con su carpeta, por ejemplo:\n"
            "  [Environment]::SetEnvironmentVariable(\"VCPKG_ROOT\", \"C:\\Users\\TU_USUARIO\\Desktop\\vcpkg\", \"User\")")
    endif()
endif()
message(STATUS "vcpkg: ${CMAKE_TOOLCHAIN_FILE}")


project(Motor)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(fmt CONFIG REQUIRED)
find_package(SDL3 CONFIG REQUIRED)
find_package(glad CONFIG REQUIRED)
find_package(DevIL REQUIRED)
find_package(assimp CONFIG REQUIRED)
find_package(imgui CONFIG REQUIRED)
find_package(glm CONFIG REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)

# Todo el código del motor está en la carpeta src/
set(MOTOR_SOURCES
    src/Main.cpp
    # --- Motor ---
    src/Engine.h
    src/Engine.cpp
    src/Window.h
    src/Window.cpp
    src/Renderer.h
    src/Renderer.cpp
    src/Geometria.h
    src/Geometria.cpp
    src/Texture.h
    src/Texture.cpp
    src/Shader.h
    src/Shader.cpp
    src/SystemInfo.h
    src/SystemInfo.cpp
    src/Log.h
    src/Log.cpp
    # --- GameObjects y Componentes ---
    src/GameObject.h
    src/GameObject.cpp
    src/Component.h
    src/ComponentTransform.h
    src/ComponentTransform.cpp
    src/ComponentMesh.h
    src/ComponentMesh.cpp
    src/ComponentTexture.h
    src/ComponentTexture.cpp
    src/ComponentCamera.h
    src/ComponentCamera.cpp
    src/Octree.h
    src/Octree.cpp
    # --- Editor (interfaz con ImGui) ---
    src/Editor.h
    src/Editor.cpp
    #---Save system --- 
    src/SceneSerializer.h
    src/SceneSerializer.cpp
    src/UndoSystem.h
    src/UndoSystem.cpp
    #---Resouce Manager --- 
    src/Resource.h
    src/Resource.cpp
    src/ResourceMesh.h
    src/ResourceMesh.cpp
    src/ResourceTexture.h
    src/ResourceTexture.cpp
    src/ResourceManager.h
    src/ResourceManager.cpp
    src/ResourceModel.h
    src/ResourceModel.cpp
    src/ModelImporter.cpp

)

add_executable(Motor ${MOTOR_SOURCES})

# Para que los #include "X.h" funcionen desde cualquier sitio
target_include_directories(Motor PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

# En Visual Studio, mostrar los ficheros dentro de la carpeta "src"
source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR}/src PREFIX "src" FILES ${MOTOR_SOURCES})

target_link_libraries(Motor PRIVATE fmt::fmt SDL3::SDL3 glad::glad DevIL::IL DevIL::ILU assimp::assimp imgui::imgui glm::glm nlohmann_json::nlohmann_json)

add_custom_command(
    TARGET Motor POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
    ${CMAKE_CURRENT_SOURCE_DIR}/assets
    $<TARGET_FILE_DIR:Motor>/assets
)
