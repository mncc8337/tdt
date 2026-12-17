#pragma once

#include "Texture.h"
// TODO: make a universal image loader class
#include <SFML/Graphics/Image.hpp>
#include <SFML/Graphics/Texture.hpp>

class ImageTexture: public Texture {
private:
    sf::Image image;
    mutable sf::Texture preview_texture; // lazily loaded if called getSFTexture()
    // kept for scene serialization
    std::filesystem::path filename;

public:
    ImageTexture(unsigned id, const std::string name, const std::filesystem::path &filename);

    const std::filesystem::path& getFilename() const;
    const sf::Texture& getSFTexture() const;

    Color get(const HitInfo& rec) const override;
};

