#include "Skybox.h"

Skybox::Skybox(const float intensitive):
    intensitive(intensitive) {}

Skybox::~Skybox() {}

float Skybox::getIntensitive() const {
    return intensitive;
}

void Skybox::setIntensitive(float value) {
    intensitive = value;
}
