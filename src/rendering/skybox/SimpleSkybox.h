#pragma once

#include "rendering/Skybox.h"
#include <utility>

class SimpleSkybox: public Skybox {
private:
    std::pair<Color, Color> sky;

public:
    SimpleSkybox(const float intensitive, const Color sky_low, const Color sky_high);

    Color get(const Vec3& direction) const override;

    const std::pair<Color, Color>& get() const;
    void set(std::pair<Color, Color> new_colors);
};
