#include "SceneLoader.h"
#include "Scene.h"
#include "Camera.h"
#include "hittable/Mesh.h"
#include "hittable/Sphere.h"
#include "material/Dielectric.h"
#include "material/FineParticle.h"
#include "material/Light.h"
#include "material/Matte.h"
#include "material/Metal.h"
#include "medium/Homogeneous.h"
#include "texture/ImageTexture.h"
#include "texture/SolidTexture.h"
#include "skybox/SimpleSkybox.h"
#include "skybox/ImageSkybox.h"
#include "misc/Typename.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <optional>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace {

using json = nlohmann::json;
namespace fs = std::filesystem;

constexpr std::uint32_t SCENE_FORMAT_VERSION = 2;

json vecToJson(const Vec3& v) {
    return json::array({v.x, v.y, v.z});
}

Vec3 vecFromJson(const json& value) {
    return Vec3(
        value.at(0).get<float>(),
        value.at(1).get<float>(),
        value.at(2).get<float>()
    );
}

Vec2 vec2FromJson(const json& value) {
    return Vec2(
        value.at(0).get<float>(),
        value.at(1).get<float>()
    );
}

std::optional<unsigned> refID(const json& node, const char* key) {
    if(!node.contains(key) or node.at(key).is_null())
        return std::nullopt;
    return node.at(key).get<unsigned>();
}

bool sameContents(const fs::path& a, const fs::path& b) {
    if(!fs::is_regular_file(a) or !fs::is_regular_file(b))
        return false;
    if(fs::file_size(a) != fs::file_size(b))
        return false;

    std::ifstream fa(a, std::ios::binary);
    std::ifstream fb(b, std::ios::binary);
    return std::equal(
        std::istreambuf_iterator<char>(fa),
        std::istreambuf_iterator<char>(),
        std::istreambuf_iterator<char>(fb)
    );
}

// copies referenced assets next to the scene JSON and returns the filename
// that should be stored in the scene file. Repeated references to the same
// source file share one copied asset.
class AssetCopier {
private:
    fs::path dir;
    std::unordered_map<std::string, std::string> by_source;

    std::string uniqueName(const std::string& name) const {
        const fs::path p(name);
        const std::string stem = p.stem().string();
        const std::string ext = p.extension().string();

        for(int i = 2;; i++) {
            std::string candidate = stem + "_" + std::to_string(i) + ext;
            if(!fs::exists(dir / candidate))
                return candidate;
        }
    }

public:
    explicit AssetCopier(fs::path scene_dir): dir(std::move(scene_dir)) {}

    std::string place(const fs::path& source) {
        if(source.empty())
            throw std::runtime_error("scene save: empty asset path");

        const fs::path absolute = fs::absolute(source).lexically_normal();
        const auto found = by_source.find(absolute.string());
        if(found != by_source.end())
            return found->second;

        if(!fs::is_regular_file(absolute))
            throw std::runtime_error("scene save: missing asset " + absolute.string());

        std::string name = absolute.filename().string();
        fs::path destination = dir / name;
        if(fs::exists(destination) and !sameContents(destination, absolute))
            name = uniqueName(name);

        destination = dir / name;
        if(!fs::exists(destination))
            fs::copy_file(absolute, destination);

        by_source.emplace(absolute.string(), name);
        return name;
    }
};

fs::path sceneDirectory(const fs::path& scene_path) {
    const fs::path parent = scene_path.parent_path();
    return parent.empty() ? fs::current_path() : parent;
}

fs::path resolveAsset(const fs::path& scene_dir, const std::string& name) {
    if(name.empty())
        throw std::runtime_error("scene load: empty asset path");

    fs::path path(name);
    if(path.is_absolute())
        return path;
    return (scene_dir / path).lexically_normal();
}

// elements created before the scene commit; ids let the next stages resolve
// their dependencies (object -> material -> texture/medium)
struct StagedScene {
    std::vector<std::unique_ptr<Medium>> mediums;
    std::vector<std::unique_ptr<Texture>> textures;
    std::vector<std::unique_ptr<Material>> materials;
    std::vector<std::unique_ptr<Hittable>> objects;
    std::unordered_map<unsigned, NamedElement*> by_id;
    Medium* global_medium = nullptr;
    unsigned next_id = 0;
};

template <typename Expected>
Expected* resolve(const StagedScene& staged, const json& node, const char* key) {
    const auto id = refID(node, key);
    if(!id) return nullptr;

    const auto found = staged.by_id.find(*id);
    if(found == staged.by_id.end())
        throw std::runtime_error("scene load: dangling dependency id");

    Expected* ptr = dynamic_cast<Expected*>(found->second);
    if(!ptr)
        throw std::runtime_error("scene load: dependency has the wrong type");
    return ptr;
}

} // namespace

bool SceneLoader::save(
    const std::filesystem::path& path,
    const Scene& scene,
    const Camera& camera
) {
    const fs::path scene_dir = sceneDirectory(path);
    std::error_code dir_error;
    fs::create_directories(scene_dir, dir_error);
    if(dir_error) {
        std::cerr << "scene save: cannot create " << scene_dir << ": "
                  << dir_error.message() << '\n';
        return false;
    }

    json root;
    root["version"] = SCENE_FORMAT_VERSION;
    root["next_id"] = scene.next_id;
    root["camera"] = {
        {"focal_length", camera.getFocalLength()},
        {"focus_distance", camera.getFocusDistance()},
        {"aperture", camera.getAperture()},
        {"position", vecToJson(camera.getPosition())},
        {"direction", vecToJson(camera.getDirection())}
    };

    if(const Skybox* skybox = scene.getSkybox()) {
        json skyjs = {
            {"type", getTypeName(*skybox)},
            {"intensitive", skybox->getIntensitive()}
        };
        if(const auto* simple = dynamic_cast<const SimpleSkybox*>(skybox)) {
            const auto& colors = simple->get();
            skyjs["low"] = vecToJson(colors.first);
            skyjs["high"] = vecToJson(colors.second);
        } else if(const auto* image = dynamic_cast<const ImageSkybox*>(skybox)) {
            skyjs["texture"] = image->get() ? json(image->get()->getID()) : json(nullptr);
        } else {
            std::cerr << "scene save: unsupported skybox type\n";
            return false;
        }
        root["skybox"] = std::move(skyjs);
    } else {
        root["skybox"] = nullptr;
    }

    const Medium* owned_global = nullptr;
    for(const auto& medium : scene.mediums) {
        if(medium.get() == scene.global_medium) {
            owned_global = scene.global_medium;
            break;
        }
    }
    root["global_medium"] = owned_global ? json(owned_global->getID()) : json(nullptr);
    root["mediums"] = json::array();
    root["textures"] = json::array();
    root["materials"] = json::array();
    root["objects"] = json::array();

    AssetCopier assets(scene_dir);

    // write in dependency order so the json tree can be replayed directly:
    // mediums -> textures -> materials -> objects
    for(const auto& medium : scene.mediums) {
        json node = {
            {"id", medium->getID()},
            {"name", medium->getName()},
            {"type", getTypeName(*medium)},
        };
        if(const auto* h = dynamic_cast<const Homogeneous*>(medium.get())) {
            node["ior"] = h->getIOR();
            node["sigma_a"] = vecToJson(h->getSigmaA());
            node["sigma_s"] = vecToJson(h->getSigmaS());
            node["density"] = h->getDensity();
        }
        root["mediums"].push_back(std::move(node));
    }

    try {
        for(const auto& texture : scene.textures) {
            json node = {
                {"id", texture->getID()},
                {"name", texture->getName()},
                {"type", getTypeName(*texture)}
            };
            if(const auto* color = dynamic_cast<const ColorTexture*>(texture.get())) {
                node["color"] = vecToJson(color->getColor());
            } else if(const auto* image = dynamic_cast<const ImageTexture*>(texture.get())) {
                node["path"] = assets.place(image->getFilename());
            } else {
                std::cerr << "scene save: unsupported texture type\n";
                return false;
            }
            root["textures"].push_back(std::move(node));
        }

        for(const auto& material : scene.materials) {
            json node = {
                {"id", material->getID()},
                {"name", material->getName()},
                {"type", getTypeName(*material)},
                {"texture", material->getTexture() ? json(material->getTexture()->getID()) : json(nullptr)},
                {"medium", material->getMedium() ? json(material->getMedium()->getID()) : json(nullptr)}
            };
            if(const auto* metal = dynamic_cast<const Metal*>(material.get())) {
                node["roughness"] = metal->getRoughness();
            } else if(const auto* light = dynamic_cast<const Light*>(material.get())) {
                node["emission_strength"] = light->getEmissionStrength();
                node["color"] = vecToJson(light->getColor());
            }
            root["materials"].push_back(std::move(node));
        }

        for(const auto& object : scene.objects) {
            json transform = {
                {"translation", vecToJson(object->getTransform().getTranslation())},
                {"rotation", vecToJson(object->getTransform().getRotation())},
                {"scale", vecToJson(object->getTransform().getSize())}
            };
            json node = {
                {"id", object->getID()},
                {"name", object->getName()},
                {"type", getTypeName(*object)},
                {"material", object->getMaterial() ? json(object->getMaterial()->getID()) : json(nullptr)},
                {"transform", std::move(transform)}
            };

            if(dynamic_cast<const Sphere*>(object.get())) {
                node["geometry"] = {{"path", "none"}};
            } else if(const auto* mesh = dynamic_cast<const Mesh*>(object.get())) {
                if(mesh->getFilename().empty()) {
                    std::cerr << "scene save: mesh object has no path\n";
                    return false;
                }
                node["geometry"] = {{"path", assets.place(mesh->getFilename())}};
            } else {
                std::cerr << "scene save: unsupported object type\n";
                return false;
            }
            root["objects"].push_back(std::move(node));
        }
    } catch(const std::exception& error) {
        std::cerr << "scene save: " << error.what() << '\n';
        return false;
    }

    std::ofstream file(path);
    if(!file.is_open()) {
        std::cerr << "scene save: cannot open " << path << '\n';
        return false;
    }
    file << root.dump(2) << '\n';
    if(!file) {
        std::cerr << "scene save: failed writing " << path << '\n';
        return false;
    }
    return true;
}

bool SceneLoader::load(
    const std::filesystem::path& path,
    Scene& scene,
    Camera& camera
) {
    std::ifstream file(path);
    if(!file.is_open()) {
        std::cerr << "scene load: cannot open " << path << '\n';
        return false;
    }

    json root;
    try {
        file >> root;
    } catch(const std::exception& error) {
        std::cerr << "scene load: invalid scene json: " << error.what() << '\n';
        return false;
    }

    const fs::path scene_dir = sceneDirectory(path);
    StagedScene staged;
    std::unique_ptr<Skybox> loaded_skybox = nullptr;

    try {
        if(root.at("version").get<std::uint32_t>() != SCENE_FORMAT_VERSION)
            throw std::runtime_error("scene load: unsupported version");

        for(const auto& node : root.at("mediums")) {
            const unsigned id = node.at("id").get<unsigned>();
            const std::string name = node.at("name").get<std::string>();
            const std::string type = node.at("type").get<std::string>();

            std::unique_ptr<Medium> medium;
            if(type == "Homogeneous") {
                medium = std::make_unique<Homogeneous>(
                    id,
                    name,
                    node.value("ior", 1.0f),
                    node.contains("sigma_a") ? vecFromJson(node.at("sigma_a")) : Color(0.0f),
                    node.contains("sigma_s") ? vecFromJson(node.at("sigma_s")) : Color(0.0f),
                    node.value("density", 1.0f)
                );
            } else {
                throw std::runtime_error("scene load: unknown medium type");
            }

            if(!staged.by_id.emplace(id, medium.get()).second)
                throw std::runtime_error("scene load: duplicate element id");
            staged.mediums.push_back(std::move(medium));
        }

        for(const auto& node : root.at("textures")) {
            const unsigned id = node.at("id").get<unsigned>();
            const std::string name = node.at("name").get<std::string>();
            const std::string type = node.at("type").get<std::string>();

            std::unique_ptr<Texture> texture;
            if(type == "ColorTexture") {
                texture = std::make_unique<ColorTexture>(
                    id,
                    name,
                    node.contains("color") ? vecFromJson(node.at("color")) : Color(1.0f)
                );
            } else if(type == "ImageTexture") {
                const fs::path image_path = resolveAsset(
                    scene_dir,
                    node.at("path").get<std::string>()
                );
                if(!fs::is_regular_file(image_path))
                    throw std::runtime_error("scene load: missing image " + image_path.string());
                texture = std::make_unique<ImageTexture>(id, name, image_path);
            } else {
                throw std::runtime_error("scene load: unknown texture type");
            }

            if(!staged.by_id.emplace(id, texture.get()).second)
                throw std::runtime_error("scene load: duplicate element id");
            staged.textures.push_back(std::move(texture));
        }

        for(const auto& node : root.at("materials")) {
            const unsigned id = node.at("id").get<unsigned>();
            const std::string name = node.at("name").get<std::string>();
            const std::string type = node.at("type").get<std::string>();

            Texture* texture = resolve<Texture>(staged, node, "texture");
            Medium* medium = resolve<Medium>(staged, node, "medium");

            std::unique_ptr<Material> material;
            if(type == "Matte") {
                material = std::make_unique<Matte>(id, name, texture);
            } else if(type == "Metal") {
                material = std::make_unique<Metal>(id, name, texture, node.value("roughness", 0.0f));
            } else if(type == "Light") {
                material = std::make_unique<Light>(
                    id,
                    name,
                    texture,
                    node.value("emission_strength", 1.0f),
                    node.contains("color") ? vecFromJson(node.at("color")) : Color(1.0f)
                );
            } else if(type == "Dielectric") {
                material = std::make_unique<Dielectric>(id, name, texture, medium);
            } else if(type == "FineParticle") {
                Homogeneous* homogeneous = dynamic_cast<Homogeneous*>(medium);
                if(!homogeneous and medium)
                    throw std::runtime_error("scene load: FineParticle needs a Homogeneous medium");
                material = std::make_unique<FineParticle>(id, name, texture, homogeneous);
            } else {
                throw std::runtime_error("scene load: unknown material type");
            }

            if(!staged.by_id.emplace(id, material.get()).second)
                throw std::runtime_error("scene load: duplicate element id");
            staged.materials.push_back(std::move(material));
        }

        for(const auto& node : root.at("objects")) {
            const unsigned id = node.at("id").get<unsigned>();
            const std::string name = node.at("name").get<std::string>();
            const std::string type = node.at("type").get<std::string>();

            Material* material = resolve<Material>(staged, node, "material");

            std::unique_ptr<Hittable> object;
            if(type == "Sphere") {
                object = std::make_unique<Sphere>(id, name, material);
            } else if(type == "Mesh") {
                const auto& geometry = node.at("geometry");
                const fs::path mesh_path = resolveAsset(
                    scene_dir,
                    geometry.at("path").get<std::string>()
                );
                if(!fs::is_regular_file(mesh_path))
                    throw std::runtime_error("scene load: missing mesh " + mesh_path.string());
                object = std::make_unique<Mesh>(id, name, material, mesh_path.string());
            } else {
                throw std::runtime_error("scene load: unknown object type");
            }

            const auto& transform = node.at("transform");
            Transform t;
            t.scale(transform.contains("scale") ? vecFromJson(transform.at("scale")) : Vec3(1.0f));
            t.rotate(transform.contains("rotation") ? vecFromJson(transform.at("rotation")) : Vec3(0.0f));
            t.move(transform.contains("translation") ? vecFromJson(transform.at("translation")) : Vec3(0.0f));
            object->setTransform(t);

            if(!staged.by_id.emplace(id, object.get()).second)
                throw std::runtime_error("scene load: duplicate element id");
            staged.objects.push_back(std::move(object));
        }

        unsigned max_id = 0;
        for(const auto& [id, element] : staged.by_id) {
            (void)element;
            max_id = std::max(max_id, id);
        }
        staged.next_id = std::max(root.value("next_id", 0u), max_id + 1u);
        if(const auto global_id = refID(root, "global_medium")) {
            const auto found = staged.by_id.find(*global_id);
            if(found == staged.by_id.end())
                throw std::runtime_error("scene load: dangling global medium id");
            staged.global_medium = dynamic_cast<Medium*>(found->second);
            if(!staged.global_medium)
                throw std::runtime_error("scene load: global medium has the wrong type");
        }

        if(root.contains("skybox") && !root.at("skybox").is_null()) {
            const auto& sky = root.at("skybox");
            const std::string type = sky.at("type").get<std::string>();
            const float intensitive = sky.value("intensitive", 1.0f);

            if(type == "SimpleSkybox") {
                Color low = sky.contains("low") ? vecFromJson(sky.at("low")) : Color(1.0f);
                Color high = sky.contains("high") ? vecFromJson(sky.at("high")) : Color(0.0f, 0.0f, 1.0f);
                loaded_skybox = std::make_unique<SimpleSkybox>(intensitive, low, high);
            } else if(type == "ImageSkybox") {
                const auto texture_id = refID(sky, "texture");
                ImageTexture* texture = nullptr;
                if(texture_id) {
                    const auto found = staged.by_id.find(*texture_id);
                    if(found == staged.by_id.end())
                        throw std::runtime_error("scene load: dangling skybox texture id");
                    texture = dynamic_cast<ImageTexture*>(found->second);
                    if(!texture)
                        throw std::runtime_error("scene load: skybox texture has the wrong type");
                }
                loaded_skybox = std::make_unique<ImageSkybox>(intensitive, texture);
            } else {
                throw std::runtime_error("scene load: unknown skybox type");
            }
        }

        // restore the view only after the whole file validated, so a broken
        // scene does not move a perfectly good camera
        const auto& camjs = root.at("camera");
        const Vec3 position = camjs.contains("position")
            ? vecFromJson(camjs.at("position"))
            : camera.getPosition();
        const float focal_length = camjs.value("focal_length", camera.getFocalLength());
        camera.setFocalLength(focal_length);
        camera.setFocusDistance(camjs.value("focus_distance", focal_length));
        camera.setAperture(camjs.value("aperture", camera.getAperture()));
        // setPosition does not rebuild the orientation, so apply the
        // direction afterwards via setDirection (which does)
        camera.setPosition(position);
        if(camjs.contains("direction"))
            camera.setDirection(vecFromJson(camjs.at("direction")));
    } catch(const std::exception& error) {
        std::cerr << "scene load: " << error.what() << '\n';
        return false;
    }

    // commit only after the whole file was parsed successfully
    scene.clear();
    scene.objects = std::move(staged.objects);
    scene.materials = std::move(staged.materials);
    scene.textures = std::move(staged.textures);
    scene.mediums = std::move(staged.mediums);
    scene.next_id = staged.next_id;
    scene.global_medium = staged.global_medium;
    if(loaded_skybox) {
        scene.setSkybox(std::move(loaded_skybox));
    }

    for(const auto& object : scene.objects) {
        if(object->getMaterial() and object->getMaterial()->isEmissive())
            scene.lights.push_back(object.get());
    }
    scene.buildBVH();

    return true;
}
