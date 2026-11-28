/**
 * @file WallTextures.hpp
 * @brief Procedural wall looks for buildings, rock and fences.
 */
#ifndef WALLTEXTURES_HPP_INCLUDED
#define WALLTEXTURES_HPP_INCLUDED

#include "Rgb.hpp"
#include "Sprite.hpp"
#include "WorldMap.hpp"

/** @brief Height of one storey in tiles (one row of windows each). */
const double kStoreyHeight = 0.7;
/** @brief Colour of balcony posts and rails. */
const Rgb kRailColour(92, 62, 38);
/** @brief Height of the ceiling (and every wall) inside a building. */
const double kRoomHeight = 1.0;
/** @brief Height of the low railing around stairs going down. */
const double kBannisterHeight = 0.35;
/** @brief Height of a porch roof's underside. */
const double kPorchHeight = 0.88;
/** @brief How tall a balcony railing stands above its floor. */
const double kRailHeight = 0.3;

/**
 * @brief How many storeys a building has: 1 + each upper row of windows that
 * fits under the sign. The mine and the well always have one.
 */
int storeyCount(const BuildingDef& b);

/** @brief Height of the balcony floor (underside) for upper storey s >= 1. */
double balconyFloor(int s);

/**
 * @brief Colour of a balcony railing at (u, v), v measured from the top of
 * the balcony floor. False where the railing is see-through.
 */
bool railTexel(double u, double v, Rgb& out);

/**
 * @brief Colour of one point on a wall.
 * @param b The building (or rock/fence definition) that was hit.
 * @param u Position along the wall in tiles (world x for north/south walls,
 *          world y for east/west walls).
 * @param v Height above the ground in tiles (0 = ground).
 * @param facade True when this is the building's front wall (door, windows, sign).
 * @param night True after dark: some windows glow.
 * @param glows Set true when the texel gives off its own light (lit window),
 *              so the caller should not darken it.
 * @param texture The wall's texture from data/world/textures (nullptr = the
 *                built-in look). Doors, windows and signs go on top of it.
 */
Rgb wallTexel(const BuildingDef& b, double u, double v, bool facade, bool night,
              bool& glows, const Sprite* texture = nullptr);

/** @brief Name of the texture file a wall style uses ("mine" uses "rock"). */
std::string textureName(const std::string& style);

/**
 * @brief True where the 3 x 5 pixel font draws ink for character c at
 * (col, row); col 0-2, row 0-4 from the top. Letters are upper-cased;
 * unknown characters are blank.
 */
bool fontInk(char c, int col, int row);

/** @brief Definition used for '#' rock tiles (the northern hills). */
const BuildingDef& rockWall();

/** @brief Definition used for 'F' fence tiles. */
const BuildingDef& fenceWall();

#endif  // WALLTEXTURES_HPP_INCLUDED
