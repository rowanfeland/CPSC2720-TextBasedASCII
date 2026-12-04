#include "WorldFiles.hpp"

#include <dirent.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <ostream>
#include <sstream>
#include <string>
#include <vector>

#include "Geometry.hpp"
#include "Rgb.hpp"
#include "Sprite.hpp"
#include "WallTextures.hpp"
#include "WorldMap.hpp"

static const char kDefaultMap[] =
    "############\n"
    "#..........#\n"
    "#===@======#\n"
    "#..........#\n"
    "############\n";

namespace {

std::vector<std::string> splitLines(const std::string& text) {
  std::vector<std::string> lines;
  std::istringstream in(text);
  std::string line;
  while (std::getline(in, line)) {
    if (!line.empty() && line[line.size() - 1] == '\r') {
      line.erase(line.size() - 1);
    }
    lines.push_back(line);
  }
  return lines;
}

bool isSkippable(const std::string& line) {
  const std::string::size_type first = line.find_first_not_of(" \t");
  return first == std::string::npos || line[first] == '#';
}

/** Splits on whitespace; "double quoted" text is one token. */
bool tokenize(const std::string& line, std::vector<std::string>* out) {
  std::string::size_type i = 0;
  while (i < line.size()) {
    if (std::isspace(static_cast<unsigned char>(line[i]))) {
      ++i;
    } else if (line[i] == '"') {
      const std::string::size_type close = line.find('"', i + 1);
      if (close == std::string::npos) {
        return false;
      }
      out->push_back(line.substr(i + 1, close - i - 1));
      i = close + 1;
    } else {
      std::string::size_type end = i;
      while (end < line.size() &&
             !std::isspace(static_cast<unsigned char>(line[end]))) {
        ++end;
      }
      out->push_back(line.substr(i, end - i));
      i = end;
    }
  }
  return true;
}

bool toInt(const std::string& s, int* out) {
  std::istringstream in(s);
  in >> *out;
  return !in.fail() && in.eof();
}

bool toDouble(const std::string& s, double* out) {
  std::istringstream in(s);
  in >> *out;
  return !in.fail() && in.eof();
}

bool toInts(const std::string& s, std::vector<int>* out, std::size_t count) {
  std::istringstream in(s);
  std::string part;
  out->clear();
  while (std::getline(in, part, ',')) {
    int v = 0;
    if (!toInt(part, &v)) {
      return false;
    }
    out->push_back(v);
  }
  return out->size() == count;
}

bool toRgb(const std::string& s, Rgb* out) {
  std::vector<int> v;
  if (!toInts(s, &v, 3)) {
    return false;
  }
  *out = Rgb(v[0], v[1], v[2]);
  return true;
}

bool parseBuildingLine(const std::string& line, BuildingDef* b,
                       std::string* why) {
  std::vector<std::string> t;
  if (!tokenize(line, &t)) {
    *why = "unclosed quote";
    return false;
  }
  bool extrasOk = t.size() >= 10 && t.size() <= 12;
  for (std::vector<std::string>::size_type i = 10; extrasOk && i < t.size();
       ++i) {
    if (t[i] == "balcony") {
      b->balcony = true;
    } else if (t[i] == "porch") {
      b->porch = true;
    } else {
      extrasOk = false;
    }
  }
  if (!extrasOk) {
    *why = "expected 10 fields, optionally followed by: balcony, porch";
    return false;
  }
  if (t[0].size() != 1 || t[0][0] < 'a' || t[0][0] > 'z') {
    *why = "letter must be one lower-case letter";
    return false;
  }
  std::vector<int> door;
  if (!toDouble(t[3], &b->height) || b->height <= 0) {
    *why = "bad height";
    return false;
  }
  if (!toRgb(t[5], &b->base) || !toRgb(t[6], &b->trim)) {
    *why = "colours must look like 150,88,62";
    return false;
  }
  if (!toInts(t[7], &door, 2)) {
    *why = "door must look like 6,15";
    return false;
  }
  if (t[8].size() != 1 ||
      std::string("NSEW").find(t[8][0]) == std::string::npos) {
    *why = "facing must be N, S, E or W";
    return false;
  }
  b->letter = t[0][0];
  b->id = t[1];
  b->label = t[2];
  b->style = t[4];
  b->doorX = door[0];
  b->doorY = door[1];
  b->facing = t[8][0];
  b->roomId = t[9];
  return true;
}

bool parseZoneLine(const std::string& line, Zone* z) {
  std::istringstream in(line);
  std::string id;
  std::string n[4];
  if (!(in >> id >> n[0] >> n[1] >> n[2] >> n[3])) {
    return false;
  }
  int v[4];
  for (int i = 0; i < 4; ++i) {
    if (!toInt(n[i], &v[i])) {
      return false;
    }
  }
  std::string rest;
  std::getline(in, rest);
  const std::string::size_type first = rest.find_first_not_of(" \t");
  z->roomId = id;
  z->area = Rect(v[0], v[1], v[2] - v[0] + 1, v[3] - v[1] + 1);
  z->description = first == std::string::npos ? "" : rest.substr(first);
  return true;
}

bool parsePropLine(const std::string& line, Prop* p) {
  std::istringstream in(line);
  std::string name;
  std::string x;
  std::string y;
  std::string blocking;
  std::string extra;
  if (!(in >> name >> x >> y >> blocking) || (in >> extra)) {
    return false;
  }
  if (!toDouble(x, &p->pos.x) || !toDouble(y, &p->pos.y)) {
    return false;
  }
  if (blocking != "yes" && blocking != "no") {
    return false;
  }
  p->sprite = name;
  p->blocking = blocking == "yes";
  return true;
}

bool readFile(const std::string& path, std::string* out) {
  std::ifstream in(path.c_str(), std::ios::binary);
  if (!in) {
    return false;
  }
  std::ostringstream buffer;
  buffer << in.rdbuf();
  *out = buffer.str();
  return true;
}

}  // namespace

bool parseTownMap(const std::string& text, WorldMap* map) {
  std::vector<std::string> rows = splitLines(text);
  while (!rows.empty() && rows.back().empty()) {
    rows.pop_back();
  }
  if (rows.empty()) {
    return false;
  }
  std::string::size_type width = 0;
  for (std::vector<std::string>::size_type i = 0; i < rows.size(); ++i) {
    width = std::max(width, rows[i].size());
  }
  bool found = false;
  Point2 firstOpen(0.5, 0.5);
  bool haveOpen = false;
  for (std::vector<std::string>::size_type y = 0; y < rows.size(); ++y) {
    rows[y].resize(width, '.');
    for (std::string::size_type x = 0; x < width; ++x) {
      const char c = rows[y][x];
      if (c == '@') {
        map->setStart(Point2(x + 0.5, y + 0.5));
        found = true;
      }
      const bool open = c != '#' && c != 'F' && !(c >= 'a' && c <= 'z');
      if (open && !haveOpen) {
        firstOpen = Point2(x + 0.5, y + 0.5);
        haveOpen = true;
      }
    }
  }
  map->setTiles(rows);
  if (!found) {
    map->setStart(firstOpen);
  }
  return true;
}

int parseBuildings(const std::string& text, WorldMap* map, std::ostream& warn) {
  const std::vector<std::string> lines = splitLines(text);
  int added = 0;
  for (std::vector<std::string>::size_type i = 0; i < lines.size(); ++i) {
    if (isSkippable(lines[i])) {
      continue;
    }
    BuildingDef b;
    std::string why;
    if (parseBuildingLine(lines[i], &b, &why)) {
      map->addBuilding(b);
      ++added;
    } else {
      warn << "buildings.txt line " << (i + 1) << " skipped: " << why << "\n";
    }
  }
  return added;
}

int parseZones(const std::string& text, WorldMap* map, std::ostream& warn) {
  const std::vector<std::string> lines = splitLines(text);
  int added = 0;
  for (std::vector<std::string>::size_type i = 0; i < lines.size(); ++i) {
    if (isSkippable(lines[i])) {
      continue;
    }
    Zone z;
    if (parseZoneLine(lines[i], &z)) {
      map->addZone(z);
      ++added;
    } else {
      warn << "zones.txt line " << (i + 1)
           << " skipped: expected id x0 y0 x1 y1 description\n";
    }
  }
  return added;
}

int parseProps(const std::string& text, WorldMap* map, std::ostream& warn) {
  const std::vector<std::string> lines = splitLines(text);
  int added = 0;
  for (std::vector<std::string>::size_type i = 0; i < lines.size(); ++i) {
    if (isSkippable(lines[i])) {
      continue;
    }
    Prop p;
    if (parsePropLine(lines[i], &p)) {
      map->addProp(p);
      ++added;
    } else {
      warn << "props.txt line " << (i + 1)
           << " skipped: expected sprite x y yes|no\n";
    }
  }
  return added;
}

namespace {

/** Reads every .txt picture in dir as a sprite (or, if textures, a texture). */
void loadPictures(const std::string& dir, const std::string& label,
                  bool textures, WorldMap* map, std::ostream& warn) {
  DIR* folder = opendir(dir.c_str());
  if (folder == nullptr) {
    warn << "Missing " << label << " folder " << dir << "\n";
    return;
  }
  const std::string ext = ".txt";
  for (const dirent* e = readdir(folder); e != nullptr; e = readdir(folder)) {
    const std::string file(e->d_name);
    if (file.size() <= ext.size() ||
        file.compare(file.size() - ext.size(), ext.size(), ext) != 0) {
      continue;
    }
    std::string text;
    Sprite sprite;
    std::string why;
    const std::string name = file.substr(0, file.size() - ext.size());
    if (readFile(dir + "/" + file, &text) && parseSprite(text, &sprite, &why)) {
      if (textures) {
        map->addTexture(name, sprite);
      } else {
        map->addSprite(name, sprite);
      }
    } else {
      warn << label << "/" << file << " skipped: " << why << "\n";
    }
  }
  closedir(folder);
}

}  // namespace

namespace {

bool toClockTime(const std::string& s, int* out) {
  if (s.size() != 5 || s[2] != ':') {
    return false;
  }
  int h = 0;
  int m = 0;
  if (!toInt(s.substr(0, 2), &h) || !toInt(s.substr(3, 2), &m) || h < 0 ||
      h > 23 || m < 0 || m > 59) {
    return false;
  }
  *out = h * 60 + m;
  return true;
}

bool applySetting(const std::string& line, WorldSettings* s) {
  std::istringstream in(line);
  std::string name;
  std::string value;
  std::string extra;
  if (!(in >> name >> value) || (in >> extra)) {
    return false;
  }
  if (name == "start_time") {
    return toClockTime(value, &s->startMinutes);
  }
  if (name == "night_ends") {
    return toClockTime(value, &s->nightEndsMinutes);
  }
  if (name == "pixels" && (value == "quadrant" || value == "half")) {
    s->quadrantPixels = value == "quadrant";
    return true;
  }
  if (name == "smooth_edges" && (value == "yes" || value == "no")) {
    s->smoothEdges = value == "yes";
    return true;
  }
  if (name == "minutes_per_real_minute") {
    double speed = 0;
    if (!toDouble(value, &speed) || speed <= 0) {
      return false;
    }
    s->minutesPerRealMinute = speed;
    return true;
  }
  return false;
}

}  // namespace

int parseSettings(const std::string& text, WorldMap* map, std::ostream& warn) {
  const std::vector<std::string> lines = splitLines(text);
  WorldSettings settings = map->settings();
  int applied = 0;
  for (std::vector<std::string>::size_type i = 0; i < lines.size(); ++i) {
    if (isSkippable(lines[i])) {
      continue;
    }
    WorldSettings attempt = settings;
    if (applySetting(lines[i], &attempt)) {
      settings = attempt;
      ++applied;
    } else {
      warn << "world.txt line " << (i + 1)
           << " skipped: expected start_time HH:MM, night_ends HH:MM, "
              "minutes_per_real_minute N, pixels quadrant|half or "
              "smooth_edges yes|no\n";
    }
  }
  map->setSettings(settings);
  return applied;
}

void validateWorld(WorldMap* map, std::ostream& warn) {
  const std::vector<BuildingDef>& buildings = map->buildings();
  for (std::vector<BuildingDef>::size_type i = 0; i < buildings.size(); ++i) {
    const BuildingDef& b = buildings[i];
    if (map->isBlocked(b.doorX + 0.5, b.doorY + 0.5)) {
      warn << "buildings.txt: the door of " << b.id << " (" << b.doorX << ","
           << b.doorY << ") is on a blocked tile, so it can't be entered.\n";
      map->disableDoor(i);
    }
  }
}

namespace {

const double kPostInset = 0.1;      // posts stand this far in from the edge
const double kPostSpacing = 2.0;    // tiles between posts
const double kDoorClearance = 0.8;  // no post this close to the door

bool openTile(const WorldMap& map, int x, int y) {
  const char c = map.tile(x, y);
  return c != '#' && c != 'F' && map.buildingAt(x, y) == nullptr;
}

/** Slabs for one tile in front of b. Returns the highest slab's underside. */
double hangSlabs(WorldMap* map, const BuildingDef& b, int x, int y) {
  double highest = 0;
  if (b.balcony) {
    for (int s = 1; s < storeyCount(b); ++s) {
      const Overhang o = {balconyFloor(s), 0.06, true};
      map->addOverhang(x, y, o);
      highest = std::max(highest, o.bottom);
    }
  }
  if (b.porch && highest == 0) {
    const Overhang o = {kPorchHeight, 0.06, false};
    map->addOverhang(x, y, o);
    highest = o.bottom;
  }
  return highest;
}

}  // namespace

void addPorches(WorldMap* map) {
  const std::vector<BuildingDef> buildings = map->buildings();
  for (std::vector<BuildingDef>::size_type i = 0; i < buildings.size(); ++i) {
    const BuildingDef& b = buildings[i];
    const Rect fp = map->footprint(b.letter);
    if (!(b.porch || b.balcony) || fp.width == 0) {
      continue;
    }
    const bool alongX = b.facing == 'N' || b.facing == 'S';
    const int start = alongX ? fp.x : fp.y;
    const int length = alongX ? fp.width : fp.height;
    int row = 0;      // the row (or column) in front of the facade
    double edge = 0;  // where posts stand across it
    switch (b.facing) {
      case 'S':
        row = fp.y + fp.height;
        edge = row + 1 - kPostInset;
        break;
      case 'N':
        row = fp.y - 1;
        edge = row + kPostInset;
        break;
      case 'E':
        row = fp.x + fp.width;
        edge = row + 1 - kPostInset;
        break;
      default:
        row = fp.x - 1;
        edge = row + kPostInset;
        break;
    }
    double highest = 0;
    for (int a = start; a < start + length; ++a) {
      const int x = alongX ? a : row;
      const int y = alongX ? row : a;
      if (openTile(*map, x, y)) {
        highest = std::max(highest, hangSlabs(map, b, x, y));
      }
    }
    if (highest == 0) {
      continue;
    }
    Sprite post;
    post.width = 0.1;
    post.height = highest;
    post.rows.push_back("P");
    post.palette['P'] = kRailColour;
    const std::string name = std::string("porch_post_") + b.letter;
    map->addSprite(name, post);
    const double door = (alongX ? b.doorX : b.doorY) + 0.5;
    std::vector<double> spots;
    spots.push_back(start + kPostInset);
    for (double s = start + kPostSpacing; s < start + length - 1;
         s += kPostSpacing) {
      spots.push_back(s);
    }
    spots.push_back(start + length - kPostInset);
    for (std::vector<double>::size_type k = 0; k < spots.size(); ++k) {
      const int cell = static_cast<int>(std::floor(spots[k]));
      const bool onSlab =
          alongX ? openTile(*map, cell, row) : openTile(*map, row, cell);
      if (!onSlab || std::fabs(spots[k] - door) < kDoorClearance) {
        continue;
      }
      Prop p;
      p.sprite = name;
      p.pos = alongX ? Point2(spots[k], edge) : Point2(edge, spots[k]);
      p.blocking = true;
      map->addProp(p);
    }
  }
}

void measureSigns(WorldMap* map) {
  const std::vector<BuildingDef>& buildings = map->buildings();
  for (std::vector<BuildingDef>::size_type i = 0; i < buildings.size(); ++i) {
    const Rect fp = map->footprint(buildings[i].letter);
    const bool alongX =
        buildings[i].facing == 'N' || buildings[i].facing == 'S';
    map->setSignSpan(i, alongX ? fp.x : fp.y, alongX ? fp.width : fp.height);
  }
}

WorldMap loadWorld(const std::string& dir, std::ostream& warn) {
  WorldMap map;
  std::string text;
  if (!readFile(dir + "/town.map", &text) || !parseTownMap(text, &map)) {
    warn << "World files not found in " << dir
         << "; using a small built-in street.\n";
    return defaultWorld();
  }
  if (readFile(dir + "/buildings.txt", &text)) {
    parseBuildings(text, &map, warn);
  } else {
    warn << "Missing " << dir << "/buildings.txt\n";
  }
  if (readFile(dir + "/zones.txt", &text)) {
    parseZones(text, &map, warn);
  } else {
    warn << "Missing " << dir << "/zones.txt\n";
  }
  if (readFile(dir + "/props.txt", &text)) {
    parseProps(text, &map, warn);
  } else {
    warn << "Missing " << dir << "/props.txt\n";
  }
  loadPictures(dir + "/sprites", "sprites", false, &map, warn);
  loadPictures(dir + "/textures", "textures", true, &map, warn);
  validateWorld(&map, warn);
  addPorches(&map);
  measureSigns(&map);
  if (map.isBlocked(map.start().x, map.start().y)) {
    warn << "The start in " << dir
         << "/town.map is blocked; using a small built-in street.\n";
    return defaultWorld();
  }
  if (readFile(dir + "/world.txt", &text)) {
    parseSettings(text, &map, warn);
  } else {
    warn << "Missing " << dir << "/world.txt\n";
  }
  SkyModel sky;
  if (sky.load(dir + "/sky.txt", warn)) {
    map.setSky(sky);
  } else {
    warn << "Missing " << dir << "/sky.txt\n";
  }
  return map;
}

WorldMap defaultWorld() {
  WorldMap map;
  parseTownMap(kDefaultMap, &map);
  Zone street;
  street.roomId = "main_street";
  street.area = Rect(0, 0, map.width(), map.height());
  street.description = "A short dusty street.";
  map.addZone(street);
  return map;
}
