#include "WorldMap.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <vector>

#include "Sprite.hpp"

namespace {

int cellOf(double v) { return static_cast<int>(std::floor(v)); }

const int kNoDoor = -100000;  // far off the map: never near anyone

}  // namespace

WorldMap::WorldMap() : width_(0), height_(0) {}

int WorldMap::width() const { return width_; }

int WorldMap::height() const { return height_; }

char WorldMap::tile(int x, int y) const {
  if (x < 0 || y < 0 || x >= width_ || y >= height_) {
    return '#';
  }
  return rows_[y][x];
}

void WorldMap::setTiles(const std::vector<std::string>& rows) {
  rows_ = rows;
  height_ = static_cast<int>(rows.size());
  width_ = rows.empty() ? 0 : static_cast<int>(rows[0].size());
  overhangs_.assign(
      static_cast<std::vector<Overhang>::size_type>(width_) * height_,
      std::vector<Overhang>());
}

void WorldMap::setStart(const Point2& p) { start_ = p; }

Point2 WorldMap::start() const { return start_; }

bool WorldMap::isBlocked(double x, double y) const {
  const int cx = cellOf(x);
  const int cy = cellOf(y);
  const char c = tile(cx, cy);
  if (c == '#' || c == 'F' || buildingAt(cx, cy) != nullptr) {
    return true;
  }
  for (std::vector<Prop>::size_type i = 0; i < props_.size(); ++i) {
    if (props_[i].blocking &&
        std::hypot(props_[i].pos.x - x, props_[i].pos.y - y) < kPropRadius) {
      return true;
    }
  }
  return false;
}

bool WorldMap::boxBlocked(double x, double y, double half) const {
  const Point2 corners[] = {Point2(x - half, y - half), Point2(x + half, y - half),
                            Point2(x - half, y + half), Point2(x + half, y + half)};
  const bool wall = std::any_of(
      std::begin(corners), std::end(corners), [this](const Point2& p) {
        const char c = tile(cellOf(p.x), cellOf(p.y));
        return c == '#' || c == 'F' ||
               buildingAt(cellOf(p.x), cellOf(p.y)) != nullptr;
      });
  // A prop blocks when its circle reaches the nearest point of the box.
  return wall || std::any_of(props_.begin(), props_.end(), [=](const Prop& p) {
           const double nx = std::max(x - half, std::min(p.pos.x, x + half));
           const double ny = std::max(y - half, std::min(p.pos.y, y + half));
           return p.blocking &&
                  std::hypot(p.pos.x - nx, p.pos.y - ny) < kPropRadius;
         });
}

void WorldMap::disableDoor(std::size_t index) {
  if (index < buildings_.size()) {
    buildings_[index].doorX = kNoDoor;
    buildings_[index].doorY = kNoDoor;
  }
}

Ground WorldMap::groundAt(double x, double y) const {
  const char c = tile(cellOf(x), cellOf(y));
  if (c >= 'a' && c <= 'z') {
    const BuildingDef* b = buildingAt(cellOf(x), cellOf(y));
    if (b != nullptr && b->style == "stairs_down") {
      return Ground::Stairwell;
    }
  }
  switch (c) {
    case '=':
      return Ground::Street;
    case '_':
      return Ground::Boardwalk;
    case ',':
      return Ground::Grass;
    case '~':
      return Ground::Salt;
    case ':':
      return Ground::Floor;
    default:
      return Ground::Sand;
  }
}

const BuildingDef* WorldMap::buildingAt(int x, int y) const {
  const char c = tile(x, y);
  if (c < 'a' || c > 'z') {
    return nullptr;
  }
  for (std::vector<BuildingDef>::size_type i = 0; i < buildings_.size(); ++i) {
    if (buildings_[i].letter == c) {
      return &buildings_[i];
    }
  }
  return nullptr;
}

const Zone* WorldMap::zoneAt(double x, double y) const {
  const Point p(cellOf(x), cellOf(y));
  for (std::vector<Zone>::size_type i = 0; i < zones_.size(); ++i) {
    if (zones_[i].area.contains(p)) {
      return &zones_[i];
    }
  }
  return nullptr;
}

const BuildingDef* WorldMap::doorNear(double x, double y, double range) const {
  const BuildingDef* best = nullptr;
  double bestDist = range;
  for (std::vector<BuildingDef>::size_type i = 0; i < buildings_.size(); ++i) {
    const double d = std::hypot(buildings_[i].doorX + 0.5 - x,
                                buildings_[i].doorY + 0.5 - y);
    if (d <= bestDist) {
      bestDist = d;
      best = &buildings_[i];
    }
  }
  return best;
}

void WorldMap::addBuilding(const BuildingDef& b) { buildings_.push_back(b); }

void WorldMap::addZone(const Zone& z) { zones_.push_back(z); }

const std::vector<BuildingDef>& WorldMap::buildings() const {
  return buildings_;
}

const std::vector<Zone>& WorldMap::zones() const { return zones_; }

void WorldMap::addProp(const Prop& p) { props_.push_back(p); }

const std::vector<Prop>& WorldMap::props() const { return props_; }

void WorldMap::addSprite(const std::string& name, const Sprite& s) {
  sprites_[name] = s;
}

void WorldMap::setSky(const SkyModel& sky) { sky_ = sky; }

void WorldMap::setSettings(const WorldSettings& s) { settings_ = s; }

const WorldSettings& WorldMap::settings() const { return settings_; }

const SkyModel& WorldMap::sky() const { return sky_; }

Rect WorldMap::footprint(char letter) const {
  int x0 = width_;
  int y0 = height_;
  int x1 = -1;
  int y1 = -1;
  for (int y = 0; y < height_; ++y) {
    for (int x = 0; x < width_; ++x) {
      if (rows_[y][x] == letter) {
        x0 = std::min(x0, x);
        y0 = std::min(y0, y);
        x1 = std::max(x1, x);
        y1 = std::max(y1, y);
      }
    }
  }
  return x1 < 0 ? Rect() : Rect(x0, y0, x1 - x0 + 1, y1 - y0 + 1);
}

void WorldMap::addOverhang(int x, int y, const Overhang& o) {
  if (x >= 0 && y >= 0 && x < width_ && y < height_) {
    overhangs_[static_cast<std::vector<Overhang>::size_type>(y) * width_ + x]
        .push_back(o);
  }
}

const std::vector<Overhang>& WorldMap::overhangsAt(int x, int y) const {
  static const std::vector<Overhang> none;
  if (x < 0 || y < 0 || x >= width_ || y >= height_) {
    return none;
  }
  return overhangs_[static_cast<std::vector<Overhang>::size_type>(y) * width_ +
                    x];
}

void WorldMap::addTexture(const std::string& name, const Sprite& t) {
  textures_[name] = t;
}

const Sprite* WorldMap::texture(const std::string& name) const {
  const std::map<std::string, Sprite>::const_iterator it = textures_.find(name);
  return it == textures_.end() ? nullptr : &it->second;
}

void WorldMap::copyTextures(const WorldMap& from) { textures_ = from.textures_; }

void WorldMap::setSignSpan(std::size_t i, double start, double length) {
  if (i < buildings_.size()) {
    buildings_[i].signStart = start;
    buildings_[i].signLength = length;
  }
}

const Sprite* WorldMap::sprite(const std::string& name) const {
  const std::map<std::string, Sprite>::const_iterator it = sprites_.find(name);
  return it == sprites_.end() ? nullptr : &it->second;
}
