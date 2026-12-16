cmake_minimum_required(VERSION 3.21)

project(MotorAlbert LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# --- Dependencias ---
# Resueltas via vcpkg en modo manifest (vcpkg.json), a traves del
# toolchain file configurado en CMakePresets.json.
find_package(SDL3 CONFIG REQUIRED)
find_package(OpenGL REQUIRED)
find_package(glm CONFIG REQUIRED)
find_package(assimp CONFIG REQUIRED)
find_package(imgui CONFIG REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)
find_package(glad CONFIG REQUIRED)
find_package(Stb REQUIRED)   # stb es solo de cabeceras: da la carpeta Stb_INCLUDE_DIR, no un target

add_executable(MotorAlbert
    src/main.cpp
    src/Camera.cpp
    src/Camera.h
    src/Geometry.cpp
    src/Geometry.h
    src/JsonHelpers.cpp
    src/JsonHelpers.h
    src/Logger.cpp
    src/Logger.h
    src/BinaryFile.cpp
    src/BinaryFile.h
    src/Mesh.cpp
    src/Mesh.h
    src/MeshImporter.cpp
    src/MeshImporter.h
    src/ModelImporter.cpp
    src/ModelImporter.h
    src/Octree.cpp
    src/Octree.h
    src/Primitives.cpp
    src/Primitives.h
    src/Scene.cpp
    src/Scene.h
    src/Shaders.cpp
    src/Shaders.h
    src/SystemInfo.cpp
    src/SystemInfo.h
    src/Texture.cpp
    src/Texture.h
    src/TextureImporter.cpp
    src/TextureImporter.h
    src/UndoHistory.cpp
    src/UndoHistory.h
    src/DdsLoader.cpp
    src/DdsLoader.h
    src/Editor.cpp
    src/Editor.h
    src/EditorCamera.cpp
    src/EditorSceneFile.cpp
    src/PanelAssets.cpp
    src/PanelConfiguration.cpp
    src/PanelHierarchy.cpp
    src/PanelInspector.cpp
    src/PanelResources.cpp
    src/PanelViewport.cpp
    src/FrameTiming.cpp
    src/FrameTiming.h
    src/Renderer.cpp
    src/Renderer.h
    src/Resource.cpp
    src/Resource.h
    src/ResourceMesh.cpp
    src/ResourceMesh.h
    src/ResourceModel.cpp
    src/ResourceModel.h
    src/ResourceTexture.cpp
    src/ResourceTexture.h
    src/ResourceManager.cpp
    src/ResourceManager.h
    src/SceneSerializer.cpp
    src/SceneSerializer.h
    src/Simulation.cpp
    src/Simulation.h
    src/TimeManager.cpp
    src/TimeManager.h
    src/Uid.h
    src/GameObject.cpp
    src/GameObject.h
    src/Component.cpp
    src/Component.h
    src/ComponentCamera.cpp
    src/ComponentCamera.h
    src/ComponentMaterial.cpp
    src/ComponentMaterial.h
    src/ComponentMesh.cpp
    src/ComponentMesh.h
    src/ComponentRotator.cpp
    src/ComponentRotator.h
    src/ComponentTransform.cpp
    src/ComponentTransform.h
)

target_include_directories(MotorAlbert PRIVATE src)
# SYSTEM: stb_image.h es codigo externo y no debe dar avisos con /W4.
target_include_directories(MotorAlbert SYSTEM PRIVATE ${Stb_INCLUDE_DIR})

# Las extensiones gtx de GLM (euler_angles en ComponentTransform.cpp y ResourceManager.cpp) exigen esta macro antes de incluirlas;
# definirla aqui evita depender del orden de los #include.
target_compile_definitions(MotorAlbert PRIVATE GLM_ENABLE_EXPERIMENTAL)

target_link_libraries(MotorAlbert PRIVATE
    SDL3::SDL3
    OpenGL::GL
    glm::glm
    assimp::assimp
    imgui::imgui
    nlohmann_json::nlohmann_json
    glad::glad
)

if(WIN32)
    target_link_libraries(MotorAlbert PRIVATE psapi)   # GetProcessMemoryInfo
endif()

# Avisos del compilador al nivel 4 (MSVC usa el 1 por defecto con este generador): solo para el codigo
# del motor. Las librerias de vcpkg ya se incluyen como externas (/external:W0) y no generan avisos.
if(MSVC)
    target_compile_options(MotorAlbert PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/W4>)
endif()

# Assets/ se copia junto al ejecutable: el motor la busca ahi (SDL_GetBasePath), tanto en
# build/ como en la carpeta de entrega, y crea Library/ a su lado al arrancar (no se copia: se
# genera). Es un target propio (y no un POST_BUILD del ejecutable) para que se copie tambien
# cuando solo cambian los assets y el .exe no se vuelve a enlazar. cmake/CopyAssets.cmake solo
# copia lo que ha cambiado y no pisa los .meta que ya hay junto al exe (ver el script).
add_custom_target(CopyResources ALL
    COMMAND ${CMAKE_COMMAND} -DSRC=${CMAKE_SOURCE_DIR}/Assets -DDST=$<TARGET_FILE_DIR:MotorAlbert>/Assets
        -P ${CMAKE_SOURCE_DIR}/cmake/CopyAssets.cmake
    COMMENT "Copiando Assets junto al ejecutable"
    VERBATIM
)
add_dependencies(CopyResources MotorAlbert)
