#pragma once

#include "Material.h"

class Dielectric: public Material {
private:

public:
    Dielectric(unsigned id, const std::string name, const Texture* texture, const Medium* medium);

    ScatterResult scatter(
        Ray& ray,
        Color& attenuation,
        const HitInfo& rec,
        const Medium& origin_medium
    ) const override;

    Color emitted(const HitInfo& rec) const override;
};

