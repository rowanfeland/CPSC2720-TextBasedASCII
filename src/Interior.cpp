#include "Interior.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <map>
#include <ostream>
#include <sstream>
#include <string>
#include <vector>

#include "Geometry.hpp"
#include "WallTextures.hpp"
#include "WorldFiles.hpp"
#include "WorldMap.hpp"

namespace {

const double kTwoPi = 6.283185307179586;
const int kMinRoom = 6;  // smallest box, walls included

char opposite(char facing) {
  switch (facing) {
    case 'N':
      return 'S';
    case 'S':
      return 'N';
    case 'E':
      return 'W';
    default:
      return 'E';
  }
}

int clampInt(int v, int lo, int hi) { return std::max(lo, std::min(v, hi)); }

BuildingDef insidePart(const BuildingDef& b, char letter,
                       const std::string& style, double height) {
  BuildingDef d = b;
  d.letter = letter;
  d.id = b.id + "_" + style;
  d.style = style;
  d.height = height;
  d.doorX = -1000;  // never matches a wall cell: no outdoor door is painted
  d.doorY = -1000;
  d.facing = opposite(b.facing);  // the inner face of the front wall
  d.balcony = false;
  d.porch = false;
  return d;
}

std::string wallStyle(const BuildingDef& b) {
  if (b.style == "mine") {
    return "rock";
  }
  return b.style == "well" ? "well" : "inside";
}

bool readText(const std::string& path, std::string& out) {
  std::ifstream in(path.c_str(), std::ios::binary);
  if (!in) {
    return false;
  }
  std::ostringstream buffer;
  buffer << in.rdbuf();
  out = buffer.str();
  return true;
}

/** One floor as written in the file, before it becomes a map. */
struct FloorText {
  std::vector<std::string> rows;
  std::string props;
  std::string room;
};

bool isComment(const std::string& line) {
  return line == "#" || line.compare(0, 2, "# ") == 0;
}

std::vector<FloorText> splitFloors(const std::string& text) {
  std::vector<FloorText> floors;
  std::istringstream in(text);
  std::string line;
  while (std::getline(in, line)) {
    if (!line.empty() && line[line.size() - 1] == '\r') {
      line.erase(line.size() - 1);
    }
    const std::string::size_type first = line.find_first_not_of(" \t");
    if (first == std::string::npos || isComment(line)) {
      continue;
    }
    const std::string trimmed = line.substr(first);
    if (trimmed == "floor" || trimmed.compare(0, 6, "floor ") == 0) {
      floors.push_back(FloorText());
      std::istringstream words(trimmed.substr(5));
      words >> floors.back().room;
      continue;
    }
    if (floors.empty()) {
      floors.push_back(FloorText());  // rows before any "floor" line
    }
    if (trimmed.compare(0, 5, "prop ") == 0) {
      floors.back().props += trimmed.substr(5) + "\n";
    } else {
      floors.back().rows.push_back(trimmed);
    }
  }
  return floors;
}

WorldMap buildFloor(const FloorText& text, const BuildingDef& b,
                    const WorldMap& town, bool ground, const std::string& name,
                    int number, std::ostream& warn) {
  std::string::size_type width = 0;
  for (std::vector<std::string>::size_type i = 0; i < text.rows.size(); ++i) {
    width = std::max(width, text.rows[i].size());
  }
  const char floorChar = b.style == "mine" ? '.' : ':';
  std::vector<std::string> rows = text.rows;
  bool strayDoor = false;
  for (std::vector<std::string>::size_type y = 0; y < rows.size(); ++y) {
    rows[y].resize(width, '#');
    for (std::string::size_type x = 0; x < width; ++x) {
      char& c = rows[y][x];
      if (c == '#') {
        c = kInsideWall;
      } else if (c == 'D') {
        strayDoor = strayDoor || !ground;
        c = ground ? kInsideDoor : kInsideWall;
      } else if (c == '^') {
        c = kStairsUp;
      } else if (c == 'v') {
        c = kStairsDown;
      } else {
        c = floorChar;
      }
    }
  }
  if (strayDoor) {
    warn << name << " floor " << number
         << ": a door (D) only works on the ground floor; it is a wall here.\n";
  }
  WorldMap map;
  map.setTiles(rows);
  map.addBuilding(insidePart(b, kInsideWall, wallStyle(b), kRoomHeight));
  map.addBuilding(insidePart(b, kInsideDoor, "inside_door", kRoomHeight));
  map.addBuilding(insidePart(b, kStairsUp, "stairs_up", kRoomHeight));
  map.addBuilding(insidePart(b, kStairsDown, "stairs_down", kBannisterHeight));
  std::ostringstream propWarnings;
  parseProps(text.props, map, propWarnings);
  if (!propWarnings.str().empty()) {
    warn << name << " floor " << number
         << ": a prop line was skipped (expected prop sprite x y yes|no).\n";
  }
  for (std::vector<Prop>::size_type i = 0; i < map.props().size(); ++i) {
    const Sprite* s = town.sprite(map.props()[i].sprite);
    if (s != nullptr) {
      map.addSprite(map.props()[i].sprite, *s);
    }
  }
  return map;
}

bool hasTile(const WorldMap& map, char letter) {
  for (int y = 0; y < map.height(); ++y) {
    for (int x = 0; x < map.width(); ++x) {
      if (map.tile(x, y) == letter) {
        return true;
      }
    }
  }
  return false;
}

}  // namespace

std::string defaultInteriorText(const BuildingDef& b, const Rect& footprint) {
  const int w = std::max(kMinRoom, 2 * footprint.width);
  const int h = std::max(kMinRoom, 2 * footprint.height);
  int doorX = clampInt(2 * (b.doorX - footprint.x) + 1, 1, w - 2);
  int doorY = clampInt(2 * (b.doorY - footprint.y) + 1, 1, h - 2);
  Point corner[2];
  switch (b.facing) {
    case 'N':
      doorY = 0;
      corner[0] = Point(1, h - 2);
      corner[1] = Point(w - 2, h - 2);
      break;
    case 'E':
      doorX = w - 1;
      corner[0] = Point(1, 1);
      corner[1] = Point(1, h - 2);
      break;
    case 'W':
      doorX = 0;
      corner[0] = Point(w - 2, 1);
      corner[1] = Point(w - 2, h - 2);
      break;
    default:
      doorY = h - 1;
      corner[0] = Point(1, 1);
      corner[1] = Point(w - 2, 1);
      break;
  }
  const int floors = storeyCount(b);
  std::string out;
  for (int f = 0; f < floors; ++f) {
    std::vector<std::string> rows(h, std::string(w, '.'));
    for (int y = 0; y < h; ++y) {
      for (int x = 0; x < w; ++x) {
        if (x == 0 || y == 0 || x == w - 1 || y == h - 1) {
          rows[y][x] = '#';
        }
      }
    }
    if (f == 0) {
      rows[doorY][doorX] = 'D';
    }
    if (f + 1 < floors) {
      rows[corner[f % 2].y][corner[f % 2].x] = '^';
    }
    if (f > 0) {
      rows[corner[(f - 1) % 2].y][corner[(f - 1) % 2].x] = 'v';
    }
    out += "floor\n";
    for (int y = 0; y < h; ++y) {
      out += rows[y] + "\n";
    }
  }
  return out;
}

bool parseInterior(const std::string& text, const BuildingDef& b,
                   const WorldMap& town, const std::string& name,
                   Interior& out, std::ostream& warn) {
  const std::vector<FloorText> floors = splitFloors(text);
  Interior result;
  for (std::vector<FloorText>::size_type i = 0; i < floors.size(); ++i) {
    if (floors[i].rows.empty()) {
      warn << name << " floor " << (i + 1) << " has no rows; skipped.\n";
      continue;
    }
    result.floors.push_back(buildFloor(floors[i], b, town, result.floors.empty(),
                                       name, static_cast<int>(i + 1), warn));
    result.rooms.push_back(floors[i].room);
  }
  Point2 at;
  double angle = 0;
  if (result.floors.empty() ||
      !arrivalBeside(result.floors[0], kInsideDoor, Point2(), at, angle)) {
    warn << name
         << ": the ground floor needs a door (D) with open floor beside it.\n";
    return false;
  }
  result.floors[0].setStart(at);
  for (std::vector<WorldMap>::size_type f = 0; f < result.floors.size(); ++f) {
    const bool up = hasTile(result.floors[f], kStairsUp);
    const bool above = f + 1 < result.floors.size() &&
                       arrivalBeside(result.floors[f + 1], kStairsDown,
                                     Point2(), at, angle);
    if (up && !above) {
      warn << name << " floor " << (f + 1)
           << ": stairs up (^) need stairs down (v) on the floor above.\n";
    }
  }
  out = result;
  return true;
}

Interior defaultInterior(const BuildingDef& b, const WorldMap& town) {
  Interior out;
  std::ostringstream ignored;
  parseInterior(defaultInteriorText(b, town.footprint(b.letter)), b, town,
                b.id, out, ignored);
  return out;
}

std::map<std::string, Interior> loadInteriors(const WorldMap& town,
                                              const std::string& dir,
                                              std::ostream& warn) {
  std::map<std::string, Interior> all;
  const std::vector<BuildingDef>& buildings = town.buildings();
  for (std::vector<BuildingDef>::size_type i = 0; i < buildings.size(); ++i) {
    const BuildingDef& b = buildings[i];
    const std::string path = dir + "/" + b.id + ".txt";
    std::string text;
    Interior inside;
    if (!readText(path, text) || !parseInterior(text, b, town, path, inside, warn)) {
      inside = defaultInterior(b, town);
    }
    all[b.id] = inside;
  }
  return all;
}

bool arrivalBeside(const WorldMap& floor, char letter, const Point2& near,
                   Point2& at, double& angle) {
  static const int dx[] = {1, -1, 0, 0};
  static const int dy[] = {0, 0, 1, -1};
  double best = 1e18;
  for (int y = 0; y < floor.height(); ++y) {
    for (int x = 0; x < floor.width(); ++x) {
      if (floor.tile(x, y) != letter) {
        continue;
      }
      const double toTile = std::hypot(x + 0.5 - near.x, y + 0.5 - near.y);
      for (int k = 0; k < 4; ++k) {
        const double nx = x + dx[k] + 0.5;
        const double ny = y + dy[k] + 0.5;
        if (floor.boxBlocked(nx, ny, 0.2)) {
          continue;
        }
        const double score = toTile * 1000 + std::hypot(nx - near.x, ny - near.y);
        if (score < best) {
          best = score;
          at = Point2(nx, ny);
          angle = std::atan2(static_cast<double>(dy[k]), static_cast<double>(dx[k]));
          if (angle < 0) {
            angle += kTwoPi;
          }
        }
      }
    }
  }
  return best < 1e18;
}
