target_sources(tdt
  PRIVATE 
    LightSample.cpp
    Scene.cpp
    SceneLoader.cpp
    Camera.cpp
    HitInfo.cpp
    Material.cpp
    Medium.cpp
    Texture.cpp
    Hittable.cpp
    Skybox.cpp
    RayTracer.cpp
)

target_include_directories(tdt PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

add_subdirectory(hittable)
add_subdirectory(material)
add_subdirectory(medium)
add_subdirectory(texture)
add_subdirectory(skybox)
