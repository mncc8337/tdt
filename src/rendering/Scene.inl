#pragma once
#include "Scene.h"
#include <utility>
#include <algorithm>
#include "skybox/ImageSkybox.h"

inline unsigned Scene::nextID() {
    return next_id++;
}

inline void Scene::reserveID(unsigned id) {
    next_id = std::max(next_id, id + 1u);
}

template <typename T, typename... Args>
T& Scene::add(Args&&... args) {
    return add<T>(nextID(), std::forward<Args>(args)...);
}

template <typename T, typename... Args>
T& Scene::add(unsigned id, Args&&... args) {
    static_assert(
        std::is_base_of_v<Hittable, T> ||
        std::is_base_of_v<Material, T> ||
        std::is_base_of_v<Texture, T> ||
        std::is_base_of_v<Medium, T>,
        "Scene::add is not implemented for this type"
    );

    auto ptr = std::make_unique<T>(id, std::forward<Args>(args)...);
    T& ref = *ptr;
    reserveID(id);

    if constexpr(std::is_base_of_v<Hittable, T>) {
        objects.push_back(std::move(ptr));
        if(ref.getMaterial() and ref.getMaterial()->isEmissive()) {
            lights.push_back(&ref);
        }
    } else if constexpr(std::is_base_of_v<Material, T>) {
        materials.push_back(std::move(ptr));
    } else if constexpr(std::is_base_of_v<Texture, T>) {
        textures.push_back(std::move(ptr));
    } else if constexpr(std::is_base_of_v<Medium, T>) {
        mediums.push_back(std::move(ptr));
    }

    return ref;
}

template <typename T>
T* Scene::findOwned(const std::vector<std::unique_ptr<T>>& items, const T* item) {
    if(!item) return nullptr;

    const auto found = std::find_if(
        items.begin(),
        items.end(),
        [item](const std::unique_ptr<T>& owned) { return owned.get() == item; }
    );
    return found == items.end() ? nullptr : found->get();
}

template <typename T, typename Predicate>
void Scene::eraseOwnedIf(std::vector<std::unique_ptr<T>>& items, Predicate&& predicate) {
    items.erase(
        std::remove_if(
            items.begin(),
            items.end(),
            [&predicate](const std::unique_ptr<T>& owned) {
                return predicate(owned.get());
            }
        ),
        items.end()
    );
}

template <typename T>
void Scene::remove(const T* item) {
    static_assert(
        std::is_base_of_v<Hittable, T> ||
        std::is_base_of_v<Material, T> ||
        std::is_base_of_v<Texture, T> ||
        std::is_base_of_v<Medium, T>,
        "Scene::remove is not implemented for this type"
    );

    if constexpr(std::is_base_of_v<Hittable, T>) {
        Hittable* target = findOwned(objects, item);
        if(!target) return;

        std::erase(lights, target);
        eraseOwnedIf(objects, [target](Hittable* owned) { return owned == target; });
        buildBVH();
    } else if constexpr(std::is_base_of_v<Material, T>) {
        Material* target = findOwned(materials, item);
        if(!target) return;

        // FIXME:
        // throw an exception when the material is used by an object
        // for now just silently drop the request
        for(const auto& object : objects) {
            if(object->getMaterial() == target)
                return;
        }

        eraseOwnedIf(materials, [target](Material* owned) { return owned == target; });
    } else if constexpr(std::is_base_of_v<Texture, T>) {
        Texture* target = findOwned(textures, item);
        if(!target) return;

        // FIXME:
        // throw an exception when the texture is used by a material
        // for now just silently drop the request
        for(const auto& material : materials) {
            if(material->getTexture() == target)
                return;
        }

        // the skybox may own the texture if it is an ImageSkybox
        if(const auto* img = dynamic_cast<ImageSkybox*>(skybox.get())) {
            if(target == img->get()) return;
        }

        eraseOwnedIf(textures, [target](Texture* owned) { return owned == target; });
    } else if constexpr(std::is_base_of_v<Medium, T>) {
        Medium* target = findOwned(mediums, item);
        if(!target) return;

        // FIXME:
        // throw an exception when the medium is used by a material
        // for now just silently drop the request
        for(const auto& material : materials) {
            if(material->getMedium() == target)
                return;
        }

        // FIXME:
        // throw an exception when trying to delete the global medium
        if(global_medium == target)
            return;

        eraseOwnedIf(mediums, [target](Medium* owned) { return owned == target; });
    }
}
