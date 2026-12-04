/**
 * @file Interior.hpp
 * @brief The inside of a building as one 3D space: floors stacked
 * kRoomHeight apart, joined by staircases you walk up, with holes cut in
 * upper floors. Read from data/world/interiors/<building id>.txt.
 */
#ifndef INTERIOR_HPP_INCLUDED
#define INTERIOR_HPP_INCLUDED

#include <map>
#include <ostream>
#include <string>
#include <vector>

#include "Camera.hpp"
#include "Geometry.hpp"
#include "Sprite.hpp"
#include "WorldMap.hpp"

/** @brief Highest rise (in tiles) you can step up or down in one move. */
const double kStepHeight = 0.45;

/** @brief What fills one tile on one floor. */
enum class Cell { Wall, Floor, Door, Stairs, Hole };

/** @brief One staircase tile: which way it climbs and where its run starts. */
struct StairStep {
  int dx;          ///< Climbing direction, x part (-1, 0 or 1).
  int dy;          ///< Climbing direction, y part (-1, 0 or 1).
  double lowEdge;  ///< (x, y) . (dx, dy) at the foot of the whole run.
  int length;      ///< Tiles in the run: it climbs one floor over this.
};

/** @brief A prop standing on one floor of an interior. */
struct InteriorProp {
  Prop prop;  ///< Sprite name, position and whether it blocks.
  int level;  ///< Floor it stands on (0 = ground floor).
};

/**
 * @brief Floors of one building. Collision, standing height and rendering
 * all come from the cells here.
 */
class Interior {
 public:
  /** @brief No floors (not usable until built by parseInterior). */
  Interior();

  /** @brief Tiles across. */
  int width() const;

  /** @brief Tiles down. */
  int height() const;

  /** @brief Number of floors. */
  int levels() const;

  /** @brief The cell at (x, y) on a floor; Wall off the grid or the floors. */
  Cell cell(int x, int y, int level) const;

  /** @brief Staircase details for a Stairs cell (false for other cells). */
  bool stairs(int x, int y, int level, StairStep& out) const;

  /** @brief Height of the stairs surface at (px, py) on a Stairs cell. */
  double stairsHeight(int x, int y, int level, double px, double py) const;

  /**
   * @brief The surface you would stand on at (x, y) coming from height z:
   * the highest floor or stairs surface no more than kStepHeight above z.
   * @return false if there is none within kStepHeight of z (a wall, a hole
   *         or a drop).
   */
  bool surfaceAt(double x, double y, double z, double& out) const;

  /**
   * @brief True if someone at height z fits at (x, y): the centre and the
   * four corners of a 0.4-wide box all have a surface within a step, and no
   * blocking prop on that floor is in the way. newZ is the standing height.
   */
  bool canStand(double x, double y, double z, double& newZ) const;

  /**
   * @brief Walks the camera forward (or back) like Camera::step, climbing
   * stairs smoothly. z is the standing height, updated as you go.
   * @return true if the position changed.
   */
  bool walk(Camera& cam, double& z, double distance) const;

  /** @brief Which floor height z is on. */
  int levelAt(double z) const;

  /** @brief The room id for a floor ("" = the building's own room). */
  const std::string& room(int level) const;

  /** @brief Where you stand after coming in, and which way you face. */
  Point2 entry() const;

  /** @brief Facing (radians) after coming in: away from the door. */
  double entryAngle() const;

  /** @brief Props on every floor. */
  const std::vector<InteriorProp>& props() const;

  /** @brief A prop's sprite, or nullptr. */
  const Sprite* sprite(const std::string& name) const;

  /** @brief The building this is the inside of (colours, style). */
  const BuildingDef& building() const;

  /** @brief Builds the floors from character grids (used by the parser). */
  void build(const BuildingDef& b,
             const std::vector<std::vector<std::string> >& grids,
             const std::vector<std::string>& rooms, std::ostream& warn,
             const std::string& name);

  /** @brief Adds a prop on a floor (its sprite is looked up in town). */
  void addProp(const InteriorProp& p, const Sprite* sprite);

  /** @brief Sets where you appear when you come in. */
  void setEntry(const Point2& at, double angle);

 private:
  std::vector<Cell>::size_type index(int x, int y, int level) const;
  void measureStairs(std::ostream& warn, const std::string& name);

  int width_;
  int height_;
  int levels_;
  BuildingDef building_;
  std::vector<Cell> cells_;
  std::map<std::vector<Cell>::size_type, StairStep> stairs_;
  std::vector<std::string> rooms_;
  std::vector<InteriorProp> props_;
  std::map<std::string, Sprite> sprites_;
  Point2 entry_;
  double entryAngle_;
};

/**
 * @brief Text of the plain box used when a building has no interior file:
 * twice the footprint (at least 6 x 6), the door in the front wall, one floor
 * per storey, and a two-step staircase along the back wall up to each floor.
 */
std::string defaultInteriorText(const BuildingDef& b, const Rect& footprint);

/**
 * @brief Reads an interior file. Each floor starts with "floor" (or
 * "floor <room id>"), then rows: '#' wall, '.' floor, 'D' door (ground
 * floor), '^' 'v' '>' '<' stairs climbing north/south/east/west, 'o' a hole
 * in this floor. "prop sprite x y yes|no" lines put props on the floor.
 * Comment lines start with "# ". The floor above stairs is cut away.
 * @return false (with a warning) if there are no floors or the ground floor
 *         has no door with floor beside it.
 */
bool parseInterior(const std::string& text, const BuildingDef& b,
                   const WorldMap& town, const std::string& name, Interior& out,
                   std::ostream& warn);

/** @brief The plain box for b, sized from its footprint on town. */
Interior defaultInterior(const BuildingDef& b, const WorldMap& town);

/**
 * @brief Reads dir/<id>.txt for every building in town, falling back to the
 * plain box (with a warning when a file exists but is unusable).
 */
std::map<std::string, Interior> loadInteriors(const WorldMap& town,
                                              const std::string& dir,
                                              std::ostream& warn);

#endif  // INTERIOR_HPP_INCLUDED
