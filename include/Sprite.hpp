/**
 * @file Sprite.hpp
 * @brief Pixel-art pictures for things standing in the world (horse, props).
 */
#ifndef SPRITE_HPP_INCLUDED
#define SPRITE_HPP_INCLUDED

#include <map>
#include <string>
#include <vector>

#include "Rgb.hpp"

/** @brief A palette entry that uses a building's own colour, scaled. */
struct Tint {
  bool trim;     ///< true: the trim colour; false: the base (wall) colour.
  double scale;  ///< Brightness: 1 = the colour itself, 0.8 = darker.
};

/**
 * @brief A small picture with a size in world tiles. Each row is a string of
 * palette letters; '.' and any letter missing from the palette are see-through.
 */
struct Sprite {
  double width;                   ///< Width in tiles.
  double height;                  ///< Height in tiles.
  std::vector<std::string> rows;  ///< Pixel rows, all the same length.
  std::map<char, Rgb> palette;    ///< Letter to colour.
  std::map<char, Tint> tints;     ///< Letters that take the building's colour.

  /** @brief An empty 0 x 0 sprite. */
  Sprite();

  /** @brief Pixel columns. */
  int columns() const;

  /** @brief Pixel rows. */
  int rowCount() const;

  /** @brief Colour at (col, row); false where see-through or outside. */
  bool pixel(int col, int row, Rgb* out) const;
};

/**
 * @brief Reads a sprite file: "size W H", then "X = r g b" palette lines,
 * then pixel rows. Lines starting with '#' are comments. A palette line may
 * also be "X = base 0.8" or "X = trim 1.0" (the building's colour, scaled).
 * @param why Set to the reason when the text is rejected.
 */
bool parseSprite(const std::string& text, Sprite* out, std::string* why);

/**
 * @brief Samples a texture that repeats across a surface.
 * @param u Position across the surface in tiles (wraps every t.width).
 * @param v Position up the surface in tiles (wraps every t.height; the
 *          bottom row of the picture sits at v = 0).
 * @param base Colour used by "base" palette entries.
 * @param trim Colour used by "trim" palette entries.
 * @return false where the pixel is see-through.
 */
bool textureTexel(const Sprite& t, double u, double v, const Rgb& base,
                  const Rgb& trim, Rgb* out);

#endif  // SPRITE_HPP_INCLUDED
