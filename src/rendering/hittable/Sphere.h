#pragma once
 
#include "Hittable.h"
 
 
class Sphere : public Hittable {
private:
    AABB calculateLocalAABB() const override;

public:
    Sphere(
        unsigned id,
        const std::string name,
        const Material* material
    );

    HitInfo hit(const Ray& ray) const override;
    Vec2 getUV(const HitInfo& rec) const override;
    bool samplePoint(const Vec3& viewpoint, SurfaceSample& sample) const override;

    static Vec2 getUV(Vec3 normal);
};
