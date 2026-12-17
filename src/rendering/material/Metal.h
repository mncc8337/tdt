#pragma once

#include "Material.h"

class Metal: public Material {
private:
    float roughness;

public:
    Metal(unsigned id, const std::string name, const Texture* texture, float roughness);

    const float& getRoughness() const;
    void setRoughness(float r);

    ScatterResult scatter(
        Ray& ray,
        Color& attenuation,
        const HitInfo& rec,
        const Medium& origin_medium
    ) const override;

    Color emitted(const HitInfo& rec) const override;
};
