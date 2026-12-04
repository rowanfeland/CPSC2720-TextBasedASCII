/**
 * @file WorldMap.hpp
 * @brief The outdoor 3D world: tiles, buildings, doors and zones.
 */
#ifndef WORLDMAP_HPP_INCLUDED
#define WORLDMAP_HPP_INCLUDED

#include <map>
#include <string>
#include <vector>

#include "Geometry.hpp"
#include "Rgb.hpp"
#include "SkyModel.hpp"
#include "Sprite.hpp"

/** @brief What the ground looks like on a tile. */
enum class Ground { Sand, Street, Boardwalk, Grass, Salt };

/** @brief A position in tile units; (x + 0.5, y + 0.5) is a tile's centre. */
struct Point2 {
  double x;  ///< East-west position.
  double y;  ///< North-south position (grows southward).

  /** @brief Creates a point. */
  explicit Point2(double px = 0, double py = 0) : x(px), y(py) {}
};

/** @brief One building (or other enterable structure) from buildings.txt. */
struct BuildingDef {
  char letter = 0;     ///< Map letter marking its footprint.
  std::string id;      ///< Stable id, e.g. "saloon".
  std::string label;   ///< Sign text.
  std::string style;   ///< Wall look: planks, adobe, barn, church, ...
  std::string roomId;  ///< Location opened by "enter".
  double height = 0;   ///< Wall height in tiles.
  Rgb base;            ///< Main wall colour.
  Rgb trim;            ///< Frames, sign edges, roofline.
  int doorX = 0;       ///< Tile just outside the door.
  int doorY = 0;       ///< Tile just outside the door.
  char facing = 'S';   ///< Front wall faces 'N', 'S', 'E' or 'W'.
  bool balcony =
      false;  ///< Railed balcony over the boardwalk, each upper storey.
  bool porch = false;     ///< Porch roof on posts over the boardwalk.
  double signStart = 0;   ///< Where the front wall starts (u, in tiles).
  double signLength = 0;  ///< Front wall length; 0 = no lettering on the sign.
};

/** @brief A flat slab hanging over a tile: a porch roof or balcony floor. */
struct Overhang {
  double bottom;     ///< Height of its underside, in tiles.
  double thickness;  ///< How thick the slab is.
  bool rail;         ///< A railing stands on its outer edges.
};

/** @brief A named area of the map that counts as one location. */
struct Zone {
  std::string roomId;       ///< Room the player is "in" here.
  Rect area;                ///< Tiles covered.
  std::string description;  ///< Shown by "look".
};

/** @brief A sprite placed in the world (headstone, cactus, barrel, ...). */
struct Prop {
  std::string sprite;  ///< Sprite name: data/world/sprites/<name>.txt.
  Point2 pos;          ///< Where it stands.
  bool blocking;       ///< Whether it stops the player.
};

/** @brief Settings from world.txt: start time, night end, clock speed. */
struct WorldSettings {
  int startMinutes;             ///< When the game starts (minute of day).
  int nightEndsMinutes;         ///< The clock stops here (minute of day).
  double minutesPerRealMinute;  ///< Game minutes per real minute.
  bool quadrantPixels;          ///< 2 x 2 pixels per cell (false: 1 x 2).
  bool smoothEdges;             ///< Blend pixels on the edges of things.

  /** @brief Defaults: 17:30 start, stop at 04:00, 30x speed, sharp quadrants.
   */
  WorldSettings()
      : startMinutes(17 * 60 + 30),
        nightEndsMinutes(4 * 60),
        minutesPerRealMinute(30.0),
        quadrantPixels(true),
        smoothEdges(false) {}
};

/** @brief Blocking props stop the player within this distance. */
const double kPropRadius = 0.3;

/**
 * @brief The tile grid plus everything placed on it. Collision, zones and
 * doors come only from here, never from art.
 */
class WorldMap {
 public:
  /** @brief An empty 0 x 0 map. */
  WorldMap();

  /** @brief Columns of tiles. */
  int width() const;

  /** @brief Rows of tiles. */
  int height() const;

  /** @brief The map character at (x, y); '#' (rock) outside the map. */
  char tile(int x, int y) const;

  /** @brief Replaces the tile grid. Rows must all be the same length. */
  void setTiles(const std::vector<std::string>& rows);

  /** @brief Sets where the player starts. */
  void setStart(const Point2& p);

  /** @brief Where the player starts. */
  Point2 start() const;

  /** @brief True for rock, fences, buildings and anything off the map. */
  bool isBlocked(double x, double y) const;

  /**
   * @brief True if a square of half-width half centred at (x, y) touches a
   * blocked tile (at its corners) or overlaps a blocking prop's circle.
   */
  bool boxBlocked(double x, double y, double half) const;

  /** @brief Turns off a building's door (it can no longer be entered). */
  void disableDoor(std::size_t index);

  /** @brief Ground type under a position. */
  Ground groundAt(double x, double y) const;

  /** @brief The building occupying a tile, or nullptr. */
  const BuildingDef* buildingAt(int x, int y) const;

  /** @brief The first zone containing the position, or nullptr. */
  const Zone* zoneAt(double x, double y) const;

  /** @brief The closest building whose door is within range, or nullptr. */
  const BuildingDef* doorNear(double x, double y, double range) const;

  /** @brief Adds a building definition. */
  void addBuilding(const BuildingDef& b);

  /** @brief Adds a zone (earlier zones win where they overlap). */
  void addZone(const Zone& z);

  /** @brief All building definitions. */
  const std::vector<BuildingDef>& buildings() const;

  /** @brief All zones, in priority order. */
  const std::vector<Zone>& zones() const;

  /** @brief Places a prop. */
  void addProp(const Prop& p);

  /** @brief All placed props. */
  const std::vector<Prop>& props() const;

  /** @brief Adds or replaces a named sprite. */
  void addSprite(const std::string& name, const Sprite& s);

  /** @brief The sprite with this name, or nullptr. */
  const Sprite* sprite(const std::string& name) const;

  /** @brief Adds or replaces a named surface texture (e.g. "planks"). */
  void addTexture(const std::string& name, const Sprite& t);

  /** @brief The texture with this name, or nullptr (use the built-in look). */
  const Sprite* texture(const std::string& name) const;

  /** @brief Copies every texture from another map (used for interiors). */
  void copyTextures(const WorldMap& from);

  /** @brief Records where building i's front wall runs, for its sign text. */
  void setSignSpan(std::size_t i, double start, double length);

  /** @brief Replaces the world settings. */
  void setSettings(const WorldSettings& s);

  /** @brief Start time, night end and clock speed. */
  const WorldSettings& settings() const;

  /** @brief Replaces the sky keyframes. */
  void setSky(const SkyModel& sky);

  /** @brief Sky colours and light through the day. */
  const SkyModel& sky() const;

  /** @brief Smallest box around every tile with this letter (0 x 0 if none). */
  Rect footprint(char letter) const;

  /** @brief Hangs a slab over tile (x, y). Ignored off the map. */
  void addOverhang(int x, int y, const Overhang& o);

  /** @brief Slabs over tile (x, y); empty off the map or where there are none.
   */
  const std::vector<Overhang>& overhangsAt(int x, int y) const;

 private:
  std::vector<std::string> rows_;
  int width_;
  int height_;
  Point2 start_;
  std::vector<BuildingDef> buildings_;
  std::vector<Zone> zones_;
  std::vector<Prop> props_;
  std::map<std::string, Sprite> sprites_;
  std::map<std::string, Sprite> textures_;
  SkyModel sky_;
  WorldSettings settings_;
  std::vector<std::vector<Overhang> > overhangs_;
};

#endif  // WORLDMAP_HPP_INCLUDED
