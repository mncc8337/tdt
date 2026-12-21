#include "rendering/skybox/ImageSkybox.h"
#include "rendering/hittable/Sphere.h"

ImageSkybox::ImageSkybox(const float intensitive, const ImageTexture* texture):
    Skybox(intensitive),
    texture(texture) {}

Color ImageSkybox::get(const Vec3& direction) const {
    if(!texture) return Color(0);
    // Texture::get only needed rec.tri_uv to work
    // and rec.hittable->getUV if tri_uv is invalid.
    // here we provide a valid tri_uv so rec.hittable
    // is left untouched.
    HitInfo rec;
    rec.tri_uv = Sphere::getUV(direction);
    return texture->get(rec) * intensitive;
}

const ImageTexture* ImageSkybox::get() const {
    return texture;
}

void ImageSkybox::set(const ImageTexture* tex) {
    texture = tex;
}
