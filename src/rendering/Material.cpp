#include "Material.h"

Material::Material(unsigned id, const std::string name, const Texture* texture, const Medium* medium):
    NamedElement(id, name),
    texture(texture),
    medium(medium) {}

ScatterResult Material::scatter(
    Ray& ray,
    Color& attenuation,
    const HitInfo& rec,
    const Medium& origin_medium
) const {
    return ScatterResult::Terminated;
}

Color Material::emitted(const HitInfo& rec) const {
    return Color(0);
}

bool Material::isEmissive() const {
    return false;
}

bool Material::hasNEE() const {
    return false;
}

Color Material::BRDF(const Vec3& in_dir, const Vec3& out_dir, const HitInfo& rec) const {
    return Vec3(0.0f);
}

const Texture* Material::getTexture() const {
    return texture;
}

void Material::setTexture(const Texture* texture) {
    this->texture = texture;
}

const Medium* Material::getMedium() const {
    return medium;
}

void Material::setMedium(const Medium* medium) {
    this->medium = medium;
}
