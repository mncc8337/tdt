#include "SimpleSkybox.h"

SimpleSkybox::SimpleSkybox(const float intensitive, const Color sky_low, const Color sky_high):
    Skybox(intensitive),
    sky(std::make_pair(sky_low, sky_high)) {}

Color SimpleSkybox::get(const Vec3& direction) const {
    float ncos = (direction.dot(Vec3(0, 1, 0)) + 1.0f) / 2.0f;
    return intensitive * sky.first.lerp(sky.second, ncos);
}

const std::pair<Color, Color>& SimpleSkybox::get() const {
    return sky;
}

void SimpleSkybox::set(std::pair<Color, Color> new_prop) {
    sky = new_prop;
}
