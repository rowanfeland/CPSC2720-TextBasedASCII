/**
 * @file Interior.hpp
 * @brief Walkable 3D insides of buildings: one tile map per floor, joined by
 * stairs, read from data/world/interiors/<building id>.txt.
 */
#ifndef INTERIOR_HPP_INCLUDED
#define INTERIOR_HPP_INCLUDED

#include <map>
#include <ostream>
#include <string>
#include <vector>

#include "WorldMap.hpp"

/** @brief Map letter of an inside wall. */
const char kInsideWall = 'a';
/** @brief Map letter of the door out. */
const char kInsideDoor = 'b';
/** @brief Map letter of stairs going up. */
const char kStairsUp = 'c';
/** @brief Map letter of stairs going down. */
const char kStairsDown = 'd';

/** @brief The floors of one building, ground floor first. */
struct Interior {
  std::vector<WorldMap> floors;    ///< One walkable map per storey.
  std::vector<std::string> rooms;  ///< Room for each floor ("" = the building's).
};

/**
 * @brief The text of the plain box used when a building has no interior
 * file: twice the footprint (at least 6 x 6), the door on the front wall,
 * and one floor per storey with stairs in alternating back corners.
 */
std::string defaultInteriorText(const BuildingDef& b, const Rect& footprint);

/**
 * @brief Reads an interior file. Each floor starts with a line "floor"
 * (optionally "floor <room id>" to make that floor a different room), then
 * rows of '#' wall, '.' floor, 'D' door out, '^' stairs up, 'v' stairs down
 * (other characters are floor), then optional "prop sprite x y yes|no" lines.
 * Sprites for props are copied from town.
 * @param name File name used in warnings.
 * @return false (with a warning) if there are no floors or the ground floor
 *         has no door with open floor beside it.
 */
bool parseInterior(const std::string& text, const BuildingDef& b,
                   const WorldMap& town, const std::string& name,
                   Interior& out, std::ostream& warn);

/** @brief The plain box for b, sized from its footprint on town. */
Interior defaultInterior(const BuildingDef& b, const WorldMap& town);

/**
 * @brief Reads dir/<id>.txt for every building in town, falling back to the
 * plain box (with a warning when a file exists but is unusable).
 */
std::map<std::string, Interior> loadInteriors(const WorldMap& town,
                                              const std::string& dir,
                                              std::ostream& warn);

/**
 * @brief Where to stand after arriving at a tile with this letter: the open
 * tile beside the one nearest near, facing away from it.
 * @return false if the floor has no such tile with open floor beside it.
 */
bool arrivalBeside(const WorldMap& floor, char letter, const Point2& near,
                   Point2& at, double& angle);

#endif  // INTERIOR_HPP_INCLUDED
