#pragma once

#include "Gui.h"
#include "imgui.h"
#include "misc/NamedElement.h"
#include "misc/Typename.h"

#include <map>
#include <cstdio>
#include <filesystem>
#include <utility>

#include "nfd.hpp"
#include "rendering/hittable/Mesh.h"
#include "rendering/hittable/Sphere.h"
#include "rendering/material/Dielectric.h"
#include "rendering/material/FineParticle.h"
#include "rendering/material/Light.h"
#include "rendering/material/Matte.h"
#include "rendering/material/Metal.h"
#include "rendering/medium/Homogeneous.h"
#include "rendering/texture/ImageTexture.h"
#include "rendering/texture/SolidTexture.h"

template <typename Item, typename OnChanged>
void Gui::drawResourceCombo(
    const char* label,
    const std::vector<std::unique_ptr<Item>>& items,
    const Item* current,
    OnChanged&& onChanged
) {
    if(items.empty()) {
        ImGui::TextDisabled("No %s available.", label);
        return;
    }

    // ids keep duplicate names distinguishable in the combo
    std::vector<std::string> labels;
    labels.reserve(items.size());
    for(const auto& item : items) {
        labels.push_back(
            std::string(item->getName()) + " #" + std::to_string(item->getID())
        );
    }

    int selected = 0;
    for(size_t i = 0; i < items.size(); i++) {
        if(items[i].get() == current) {
            selected = (int)i;
            break;
        }
    }

    auto itemGetter = [](void* data, int index, const char** out) {
        const auto& strings = *static_cast<const std::vector<std::string>*>(data);
        *out = strings[index].c_str();
        return true;
    };

    if(ImGui::Combo(
        label,
        &selected,
        itemGetter,
        &labels,
        (int)labels.size()
    )) {
        onChanged(items[selected].get());
    }
}

static inline std::string toLower(std::string text) {
    std::transform(
        text.begin(),
        text.end(),
        text.begin(),
        [](unsigned char c) { return (char)std::tolower(c); }
    );
    return text;
}

// NFD::UniquePath/nfdfilteritem_t use the UTF-8 API (nfdchar_t), which is
// char on every platform. nfdnchar_t is wchar_t on Windows, so passing it to
// the UTF-8 dialog overloads breaks MSVC builds.
static inline std::string dialogDefaultPath(const std::filesystem::path& directory) {
    if(directory.empty())
        return {};

    const std::u8string utf8 = directory.u8string();
    return std::string(reinterpret_cast<const char*>(utf8.data()), utf8.size());
}

template <typename Type>
void Gui::drawCreateField(const char* label, const char* const kinds[], int arr_size) {
    ImGui::Text("%s", label);
    static int selected = 0;
    ImGui::SetNextItemWidth(-120.0f);
    ImGui::Combo("##", &selected, kinds, arr_size);
    ImGui::SameLine();
    if(ImGui::Button("Create")) create(static_cast<Type>(selected));
}

template <typename ItemType, typename Setter>
void Gui::drawListing(
    const std::string& calling,
    const std::vector<std::unique_ptr<ItemType>>& items,
    ItemType* selected_item,
    Setter&& selectedItemSetter
) {
    static char filter[128] = "";
    ImGui::SetNextItemWidth(-ImGui::GetFrameHeight());
    ImGui::InputTextWithHint("##filter", "Filter ...", filter, sizeof(filter));
    ImGui::SameLine();
    if(ImGui::Button("X", ImVec2(ImGui::GetFrameHeight(), 0.0f))) {
        filter[0] = '\0';
    }

    ImGui::Separator();

    if(filter[0] == '\0') {
        ImGui::TextDisabled("%zu %s(s)", items.size(), calling.c_str());
    }

    std::string needle = toLower(filter);
    auto matches = [&needle](const std::string& name) {
        return needle.empty() || toLower(name).find(needle) != std::string::npos;
    };

    std::map<std::string, std::vector<std::pair<size_t, ItemType*>>> groups;
    for(size_t i = 0; i < items.size(); i++) {
        ItemType& item = *items[i];
        groups[getTypeName(typeid(item))].push_back({i, items[i].get()});
    }

    for(auto& [type, entries] : groups) {
        bool has_visible_entry = false;
        for(const auto& [index, item] : entries) {
            if(matches(item->getName())) {
                has_visible_entry = true;
                break;
            }
        }
        if(!has_visible_entry) continue;

        ImGui::PushID(type.c_str());
        char type_label[160];
        std::snprintf(type_label, sizeof(type_label), "%s (%zu)", type.c_str(), entries.size());

        if(ImGui::TreeNodeEx(
            type_label,
            ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_SpanAvailWidth
        )) {
            for(const auto& [index, item] : entries) {
                if(!matches(item->getName())) continue;

                char label[160];
                std::snprintf(
                    label,
                    sizeof(label),
                    "[%zu] %s",
                    index,
                    item->getName().c_str()
                );

                if(ImGui::Selectable(label, item == selected_item)) {
                    selectedItemSetter(item, true);
                }
            }
            ImGui::TreePop();
        }
        ImGui::PopID();
    }
}

template <typename ItemType>
void Gui::drawRenameField(ItemType* selected_item) {
    if(!selected_item)
        return;

    NamedElement* named = static_cast<NamedElement*>(selected_item);
    static char item_name[128];
    const std::string& current_name = named->getName();
    std::snprintf(item_name, sizeof(item_name), "%s", current_name.c_str());

    if(ImGui::InputText(
        "##name",
        item_name,
        sizeof(item_name),
        ImGuiInputTextFlags_EnterReturnsTrue
    )) {
        std::string new_name(item_name);
        if(new_name != current_name) {
            postNonResetAction([named, new_name]() {
                named->setName(new_name);
            });
        }
    }
    if(ImGui::IsItemDeactivatedAfterEdit()) {
        std::string new_name(item_name);
        if(new_name != current_name) {
            postNonResetAction([named, new_name]() {
                named->setName(new_name);
            });
        }
    }

    ImGui::SameLine();

    if(ImGui::Button("Delete item")) {
        postAction([this, selected_item]() {
            scene.remove(selected_item);
            resetSelection();
        });
    }
}

template <typename T>
void Gui::create() {
    static_assert(sizeof(T) == 0, "Gui::create is not implemented for this type");
}

template <>
inline void Gui::create<Sphere>() {
    postAction([this]() {
        // should always succeed since there is a fallback material created by the gui
        const Hittable& sphere = scene.add<Sphere>("Sphere", getFirstMaterial());
        // place at origin
        Transform t = sphere.getTransform();
        t.move(camera.getDirection() * 3 + camera.getPosition());
        scene.set_transform(&sphere, t);
        // set_transform already called scene.buildBVH()
        // so we dont need to call it again
        setSelectedObject(&sphere);
    });
}

template <>
inline void Gui::create<Mesh>() {
    NFD::Guard nfdGuard;
    NFD::UniquePath inPath;
    nfdfilteritem_t filterItem[] = {{"OBJ mesh", "obj"}, {"All files", "*"}};
    const std::string default_path = dialogDefaultPath(scene_directory);

    nfdresult_t result = NFD::OpenDialog(inPath, filterItem, 1, default_path.empty() ? nullptr : default_path.c_str());
    if(result == NFD_OKAY) {
        std::filesystem::path p(inPath.get());
        postAction([this, p]() {
            try {
                const Hittable& mesh = scene.add<Mesh>(
                    p.stem().string(),
                    getFirstMaterial(),
                    p.string()
                );
                Transform t = mesh.getTransform();
                t.move(camera.getDirection() * 3 + camera.getPosition());
                scene.set_transform(&mesh, t);
                // set_transform already called scene.buildBVH()
                // so we dont need to call it again
                setSelectedObject(&mesh);
            } catch (const std::exception& e) {
                printf("Failed to load mesh: %s\n", e.what());
            }
        });
    } else if(result == NFD_CANCEL) {
        // do nothing
    } else {
        printf("Error: %s\n", NFD::GetError());
    }
}

template <>
inline void Gui::create<Matte>() {
    postAction([this]() {
        Material& m = scene.add<Matte>("Matte", getFirstTexture());
        setSelectedMaterial(&m);
    });
}

template <>
inline void Gui::create<Light>() {
    postAction([this]() {
        Material& m = scene.add<Light>("Light", getFirstTexture(), 1.0f, Color(1.0f));
        setSelectedMaterial(&m);
    });
}

template <>
inline void Gui::create<Metal>() {
    postAction([this]() {
        Material& m = scene.add<Metal>("Metal", getFirstTexture(), 0.1f);
        setSelectedMaterial(&m);
    });
}

template <>
inline void Gui::create<Dielectric>() {
    postAction([this]() {
        Material& m = scene.add<Dielectric>("Dielectric", getFirstTexture(), getFirstMedium());
        setSelectedMaterial(&m);
    });
}

template <>
inline void Gui::create<FineParticle>() {
    postAction([this]() {
        const Homogeneous* medium = dynamic_cast<const Homogeneous*>(getFirstMedium());
        if(!medium) medium = &scene.add<Homogeneous>("Medium", 1.0f, Color(0.0f), Color(0.0f), 1.0f);
        Material& m = scene.add<FineParticle>("FineParticle", getFirstTexture(), medium);
        setSelectedMaterial(&m);
    });
}

template <>
inline void Gui::create<ColorTexture>() {
    postAction([this]() {
        Texture& t = scene.add<ColorTexture>("Color", Color(1.0f));
        setSelectedTexture(&t);
    });
}

template <>
inline void Gui::create<ImageTexture>() {
    NFD::Guard nfdGuard;
    NFD::UniquePath inPath;
    nfdfilteritem_t filterItem[] = {
        {"Image", "png,jpg,jpeg,bmp,tga,gif,psd,hdr,pic,pnm,ppm,pgm,pbm"},
        {"All files", "*"}
    };
    const std::string default_path = dialogDefaultPath(scene_directory);

    nfdresult_t result = NFD::OpenDialog(inPath, filterItem, 1, default_path.empty() ? nullptr : default_path.c_str());
    if(result == NFD_OKAY) {
        std::filesystem::path p(inPath.get());
        postAction([this, p]() {
            try {
                Texture& t = scene.add<ImageTexture>(p.stem().string(), p.string());
                setSelectedTexture(&t);
            } catch (const std::exception& e) {
                printf("Failed to load image texture: %s\n", e.what());
            }
        });
    } else if(result == NFD_CANCEL) {
        // do nothing
    } else {
        printf("Error: %s\n", NFD::GetError());
    }
}

template <>
inline void Gui::create<Homogeneous>() {
    postAction([this]() {
        Medium& m = scene.add<Homogeneous>("Medium", 1.0f, Color(0.0f), Color(0.0f), 1.0f);
        setSelectedMedium(&m);
    });
}
