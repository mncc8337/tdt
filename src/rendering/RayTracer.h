#pragma once

#include <utility>
#include <vector>

#include "Camera.h"
#include "Scene.h"

class RayTracer {
private:
    unsigned viewport_width;
    unsigned viewport_height;

    unsigned max_bounces = 10;
    unsigned samples_per_pixel = 4;

    unsigned pass = 0;

    bool lazy = false;

    std::pair<Color, Color> sky = std::make_pair(Color(1), Color(0, 0, 1));

    std::vector<Color> buffer;

public:
    RayTracer(
        unsigned viewport_width,
        unsigned viewport_height
    );

    const unsigned& getPass() const;

    const unsigned& getViewportWidth() const;
    void setViewportWidth(unsigned vw);

    const unsigned& getViewportHeight() const;
    void setViewportHeight(unsigned vh);

    const unsigned& getMaxBounces() const;
    void setMaxBounces(unsigned mb);

    const unsigned& getSamplesPerPixel() const;
    void setSamplesPerPixel(unsigned spp);

    const bool& getLazy() const;
    const void setLazy(bool l);

    const std::pair<Color, Color>& getSky() const;
    void setSky(Color skyl, Color skyh);

    const std::vector<Color>& getBuffer() const;

    const Color trace(Ray ray, const Scene& scene) const;

    void reset();

    void render(const Camera& camera, const Scene& scene);
};
