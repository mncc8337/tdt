#include "Dielectric.h"
#include "misc/RNG.h"
#include "misc/floatcmp.h"

static float reflectance(float cosine, float ri) {
    // use Schlick's approximation for reflectance.
    float r0 = (1-ri) / (1+ri);
    r0 *= r0;
    float icos = 1 - cosine;
    return r0 + (1 - r0) * icos * icos * icos * icos * icos;
}

Dielectric::Dielectric(unsigned id, const std::string name, const Texture* texture, const Medium* medium):
    Material(id, name, texture, medium) {}

ScatterResult Dielectric::scatter(
    Ray& ray,
    Color& attenuation,
    const HitInfo& rec,
    const Medium& origin_medium
) const {
    Vec3 dir = ray.direction.normalized();

    float ior_ratio = origin_medium.getIOR() / medium->getIOR();
    if(!rec.front_face) {
        ior_ratio = 1.0f / ior_ratio;
    }

    float cos_theta = std::min(-dir.dot(rec.normal), 1.0f);
    bool reflected = ior_ratio * ior_ratio * (1.0 - cos_theta * cos_theta) > 1.0;
    // avoid calculating reflectance propability if the ray already can reflect
    if(!reflected)
        reflected = reflectance(cos_theta, ior_ratio) > RNG::uniform();

    if(!fequal(ior_ratio, 1.0f) and reflected) {
        // reflection keeps the ray in its current medium
        ray.direction = dir.reflection(rec.normal);
        ray.origin = rec.hit_point + rec.normal * RAY_ORIGIN_OFFSET;
        return ScatterResult::Scattered;
    }

    // refraction crosses the boundary
    ray.direction = dir.refraction(rec.normal, ior_ratio);
    ray.origin = rec.hit_point - rec.normal * RAY_ORIGIN_OFFSET;
    return ScatterResult::Refracted;
}

Color Dielectric::emitted(const HitInfo& rec) const {
    return Color(0, 0, 0);
}
