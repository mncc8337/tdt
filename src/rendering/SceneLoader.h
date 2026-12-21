#pragma once

#include <filesystem>

class Camera;
class Scene;

// saves and restores a Scene as one JSON file.
// the JSON stores the scene structure only (elements, ids and dependencies, camera settings).
// assets referenced by the scene (images, OBJ meshes) are copied next to the JSON
// file and referenced by paths relative to it.
class SceneLoader {
public:
    // camera is optional: files saved without one leave the camera untouched
    static bool save(
        const std::filesystem::path& path,
        const Scene& scene,
        const Camera& camera
    );

    static bool load(
        const std::filesystem::path& path,
        Scene& scene,
        Camera& camera
    );
};
