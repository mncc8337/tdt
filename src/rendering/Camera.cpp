#include "Camera.h"
#include "floatcmp.h"
#include "misc/RNG.h"

Camera::Camera(
    float focal_length,
    Vec3 position,
    Vec3 lookat
):
    focal_length(focal_length),
    position(position),
    lookat(lookat) {
    computeOrientation();
}

void Camera::computeOrientation() {
    w = (lookat - position).normalized();
    u = (Vec3(0, 1, 0).cross(w)).normalized();
    v = w.cross(u).normalized();
}

Ray Camera::getRayAt(Vec2 uv, bool jitter) const {
    // point on the focal plane (at distance focal_length along the view axis)
    Vec3 target = position + focal_length * w + uv.x * u + uv.y * v;

    Ray ray;
    ray.origin = position;

    if(jitter and !fequal0(aperture)) {
        // offset ray origin for defocus (thin lens); direction is re-aimed at
        // the same focal-plane point so objects at focal_length stay sharp
        Vec2 defocus_jitter = RNG::pointInCircle(aperture / 2.0f);
        ray.origin += u * defocus_jitter.x + v * defocus_jitter.y;
    }

    ray.direction = (target - ray.origin).normalized();
    return ray;
}

const float& Camera::getFocalLength() const {
    return focal_length;
}

void Camera::setFocalLength(const float f) {
    focal_length = f;
}

const float& Camera::getAperture() const {
    return aperture;
}

void Camera::setAperture(const float a) {
    aperture = a;
}

const Vec3& Camera::getPosition() const {
    return position;
}

void Camera::setPosition(const Vec3 new_pos) {
    position = new_pos;
}

const Vec3& Camera::getDirection() const {
    return w;
}

void Camera::setDirection(const Vec3 new_dir) {
    lookat = position + new_dir;
    computeOrientation();
}

const Vec3& Camera::getRight() const {
    return u;
}

const Vec3& Camera::getUp() const {
    return v;
}

void Camera::lookAt(const Vec3& l) {
    lookat = l;
    computeOrientation();
}
