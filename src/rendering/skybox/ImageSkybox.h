#pragma once

#include "rendering/Skybox.h"
#include "rendering/texture/ImageTexture.h"

class ImageSkybox: public Skybox {
private:
    const ImageTexture* texture;

public:
    ImageSkybox(const float intensitive, const ImageTexture* texture);

    Color get(const Vec3& direction) const override;

    const ImageTexture* get() const;
    void set(const ImageTexture* texture);
};
