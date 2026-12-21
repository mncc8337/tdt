#pragma once

#include "math/Vec3.h"

class Skybox {
protected:
    float intensitive;

public:
    Skybox(const float intensitive);
    virtual ~Skybox();

    virtual Color get(const Vec3& direction) const = 0;

    float getIntensitive() const;
    void setIntensitive(float value);
};
