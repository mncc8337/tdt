#include "Hittable.h"

Hittable::Hittable(unsigned id, const std::string name, const Material* material):
    NamedElement(id, name),
    material(material) {}

Hittable::~Hittable() {}

AABB Hittable::calculateGlobalAABB() const {
    Vec3 minp = local_aabb.minp;
    Vec3 maxp = local_aabb.maxp;

    Vec3 corners[8] = {
        {minp.x, minp.y, minp.z},
        {maxp.x, minp.y, minp.z},
        {minp.x, maxp.y, minp.z},
        {maxp.x, maxp.y, minp.z},
        {minp.x, minp.y, maxp.z},
        {maxp.x, minp.y, maxp.z},
        {minp.x, maxp.y, maxp.z},
        {maxp.x, maxp.y, maxp.z}
    };

    AABB transformed(corners[0]);

    for(int i = 0; i < 8; i++) {
        Vec3 world_corner = transform.pointApply(corners[i]);
        transformed.extend(world_corner);
    }

    return transformed;
}

void Hittable::refreshAABB() {
    local_aabb = calculateLocalAABB();
    global_aabb = calculateGlobalAABB();
}

AABB Hittable::getAABB() const {
    return global_aabb;
}

const Transform& Hittable::getTransform() const {
    return transform;
}

void Hittable::setTransform(Transform t) {
    transform = t;
    global_aabb = calculateGlobalAABB();
}

const Material* Hittable::getMaterial() const {
    return material;
}

void Hittable::setMaterial(const Material* material) {
    this->material = material;
}

AABB getNodeAABB(const std::unique_ptr<Hittable>& obj) {
    return obj->getAABB();
}
