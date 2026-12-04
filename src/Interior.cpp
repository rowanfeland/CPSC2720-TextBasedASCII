#include "Interior.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <map>
#include <ostream>
#include <sstream>
#include <string>
#include <vector>

#include "Camera.hpp"
#include "Geometry.hpp"
#include "WallTextures.hpp"
#include "WorldFiles.hpp"
#include "WorldMap.hpp"

// Standing this close below a floor counts as on it.
static const double kLevelSlack = 0.05;
const int kMinRoom = 6;  // smallest box, walls included

int clampInt(int v, int lo, int hi) { return std::max(lo, std::min(v, hi)); }

bool readText(const std::string& path, std::string& out) {
  std::ifstream in(path.c_str(), std::ios::binary);

  namespace {

  const double kTwoPi = 6.283185307179586;
  const double kRadius = 0.2;    // half-width of the space you take up
  const double kSubStep = 0.25;  // longest move checked at once
  const double kMinMove = 1e-6;
  if (!in) {
    return false;
  }
  std::ostringstream buffer;
  buffer << in.rdbuf();
  out = buffer.str();
  return true;
  }  // namespace

  /** One floor as written in the file. */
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

  bool stairChar(char c, int& dx, int& dy) {
    dx = 0;
    dy = 0;
    switch (c) {
      case '^':
        dy = -1;
        return true;
      case 'v':
        dy = 1;
        return true;
      case '>':
        dx = 1;
        return true;
      case '<':
        dx = -1;
        return true;
      default:
        return false;
    }
  }

  /** Turns a stairs character for a grid rotated so local south faces `facing`.
   */
  char turnStairs(char c, char facing) {
    const std::string from = "^>v<";  // clockwise order
    const std::string::size_type at = from.find(c);
    if (at == std::string::npos) {
      return c;
    }
    int turns = 0;  // quarter turns clockwise
    switch (facing) {
      case 'W':
        turns = 1;
        break;
      case 'N':
        turns = 2;
        break;
      case 'E':
        turns = 3;
        break;
      default:
        break;
    }
    return from[(at + turns) % 4];
  }

  /** Rotates a local grid (front wall at the bottom) to face the real way. */
  std::vector<std::string> turnGrid(const std::vector<std::string>& local,
                                    char facing) {
    const int w = static_cast<int>(local[0].size());
    const int h = static_cast<int>(local.size());
    std::vector<std::string> out;
    if (facing == 'N') {
      out.assign(h, std::string(w, '#'));
      for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
          out[h - 1 - y][w - 1 - x] = turnStairs(local[y][x], facing);
        }
      }
    } else if (facing == 'E' || facing == 'W') {
      out.assign(w, std::string(h, '#'));
      for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
          const int wx = facing == 'E' ? y : h - 1 - y;
          const int wy = facing == 'E' ? w - 1 - x : x;
          out[wy][wx] = turnStairs(local[y][x], facing);
        }
      }
    } else {
      out = local;
    }
    return out;
  }

}  // namespace

Interior::Interior()
    : width_(0), height_(0), levels_(0), entry_(0.5, 0.5), entryAngle_(0) {}

int Interior::width() const { return width_; }

int Interior::height() const { return height_; }

int Interior::levels() const { return levels_; }

std::vector<Cell>::size_type Interior::index(int x, int y, int level) const {
  return (static_cast<std::vector<Cell>::size_type>(level) * height_ + y) *
             width_ +
         x;
}

Cell Interior::cell(int x, int y, int level) const {
  if (x < 0 || y < 0 || x >= width_ || y >= height_ || level < 0 ||
      level >= levels_) {
    return Cell::Wall;
  }
  return cells_[index(x, y, level)];
}

bool Interior::stairs(int x, int y, int level, StairStep& out) const {
  if (cell(x, y, level) != Cell::Stairs) {
    return false;
  }
  out = stairs_.at(index(x, y, level));
  return true;
}

double Interior::stairsHeight(int x, int y, int level, double px,
                              double py) const {
  StairStep s;
  if (!stairs(x, y, level, s)) {
    return level * kRoomHeight;
  }
  const double along = (px * s.dx + py * s.dy - s.lowEdge) / s.length;
  return (level + std::max(0.0, std::min(1.0, along))) * kRoomHeight;
}

bool Interior::surfaceAt(double x, double y, double z, double& out) const {
  const int cx = static_cast<int>(std::floor(x));
  const int cy = static_cast<int>(std::floor(y));
  bool found = false;
  double best = 0;
  for (int level = 0; level < levels_; ++level) {
    double h = 0;
    const Cell c = cell(cx, cy, level);
    if (c == Cell::Floor) {
      h = level * kRoomHeight;
    } else if (c == Cell::Stairs) {
      h = stairsHeight(cx, cy, level, x, y);
    } else {
      continue;
    }
    if (h <= z + kStepHeight + 1e-9 && (!found || h > best)) {
      best = h;
      found = true;
    }
  }
  if (!found || best < z - kStepHeight - 1e-9) {
    return false;
  }
  out = best;
  return true;
}

bool Interior::canStand(double x, double y, double z, double& newZ) const {
  double centre = 0;
  if (!surfaceAt(x, y, z, centre)) {
    return false;
  }
  const double cx[] = {-kRadius, kRadius, -kRadius, kRadius};
  const double cy[] = {-kRadius, -kRadius, kRadius, kRadius};
  for (int k = 0; k < 4; ++k) {
    double h = 0;
    if (!surfaceAt(x + cx[k], y + cy[k], centre, h)) {
      return false;
    }
  }
  const int level = levelAt(centre);
  for (std::vector<InteriorProp>::size_type i = 0; i < props_.size(); ++i) {
    const Prop& p = props_[i].prop;
    if (!p.blocking || props_[i].level != level) {
      continue;
    }
    const double nx = std::max(x - kRadius, std::min(p.pos.x, x + kRadius));
    const double ny = std::max(y - kRadius, std::min(p.pos.y, y + kRadius));
    if (std::hypot(p.pos.x - nx, p.pos.y - ny) < kPropRadius) {
      return false;
    }
  }
  newZ = centre;
  return true;
}

bool Interior::walk(Camera& cam, double& z, double distance) const {
  const double startX = cam.x();
  const double startY = cam.y();
  double x = startX;
  double y = startY;
  const int pieces =
      std::max(1, static_cast<int>(std::ceil(std::fabs(distance) / kSubStep)));
  const double piece = distance / pieces;
  for (int i = 0; i < pieces; ++i) {
    double nz = z;
    const double nx = x + cam.dirX() * piece;
    if (canStand(nx, y, z, nz)) {
      x = nx;
      z = nz;
    }
    const double ny = y + cam.dirY() * piece;
    if (canStand(x, ny, z, nz)) {
      y = ny;
      z = nz;
    }
  }
  cam.setPosition(x, y);
  return std::hypot(x - startX, y - startY) > kMinMove;
}

int Interior::levelAt(double z) const {
  const int level =
      static_cast<int>(std::floor((z + kLevelSlack) / kRoomHeight));
  return std::max(0, std::min(level, levels_ - 1));
}

const std::string& Interior::room(int level) const {
  static const std::string none;
  if (level < 0 || level >= static_cast<int>(rooms_.size())) {
    return none;
  }
  return rooms_[static_cast<std::vector<std::string>::size_type>(level)];
}

Point2 Interior::entry() const { return entry_; }

double Interior::entryAngle() const { return entryAngle_; }

const std::vector<InteriorProp>& Interior::props() const { return props_; }

const Sprite* Interior::sprite(const std::string& name) const {
  const std::map<std::string, Sprite>::const_iterator it = sprites_.find(name);
  return it == sprites_.end() ? nullptr : &it->second;
}

const BuildingDef& Interior::building() const { return building_; }

void Interior::addProp(const InteriorProp& p, const Sprite* sprite) {
  props_.push_back(p);
  if (sprite != nullptr) {
    sprites_[p.prop.sprite] = *sprite;
  }
}

void Interior::setEntry(const Point2& at, double angle) {
  entry_ = at;
  entryAngle_ = angle;
}

void Interior::build(const BuildingDef& b,
                     const std::vector<std::vector<std::string> >& grids,
                     const std::vector<std::string>& rooms, std::ostream& warn,
                     const std::string& name) {
  building_ = b;
  rooms_ = rooms;
  levels_ = static_cast<int>(grids.size());
  width_ = 0;
  height_ = 0;
  for (std::vector<std::vector<std::string> >::size_type l = 0;
       l < grids.size(); ++l) {
    height_ = std::max(height_, static_cast<int>(grids[l].size()));
    for (std::vector<std::string>::size_type r = 0; r < grids[l].size(); ++r) {
      width_ = std::max(width_, static_cast<int>(grids[l][r].size()));
    }
  }
  cells_.assign(
      static_cast<std::vector<Cell>::size_type>(levels_) * width_ * height_,
      Cell::Wall);
  stairs_.clear();
  std::map<std::vector<Cell>::size_type, StairStep> dirs;
  for (int l = 0; l < levels_; ++l) {
    const std::vector<std::string>& rows =
        grids[static_cast<std::vector<std::vector<std::string> >::size_type>(
            l)];
    for (int y = 0; y < static_cast<int>(rows.size()); ++y) {
      const std::string& row =
          rows[static_cast<std::vector<std::string>::size_type>(y)];
      for (int x = 0; x < static_cast<int>(row.size()); ++x) {
        const char c = row[static_cast<std::string::size_type>(x)];
        Cell& out = cells_[index(x, y, l)];
        StairStep step = {0, 0, 0, 1};
        if (c == '#') {
          out = Cell::Wall;
        } else if (c == 'D') {
          if (l > 0) {
            warn << name << " floor " << (l + 1)
                 << ": a door (D) only works on the ground floor; it is a wall "
                    "here.\n";
          }
          out = l == 0 ? Cell::Door : Cell::Wall;
        } else if (stairChar(c, step.dx, step.dy)) {
          if (l + 1 >= levels_) {
            warn << name << " floor " << (l + 1)
                 << ": stairs on the top floor have nowhere to go; they are "
                    "floor here.\n";
            out = Cell::Floor;
          } else {
            out = Cell::Stairs;
            dirs[index(x, y, l)] = step;
          }
        } else if (c == 'o' && l > 0) {
          out = Cell::Hole;
        } else {
          out = Cell::Floor;
        }
      }
    }
  }
  stairs_ = dirs;
  measureStairs(warn, name);
}

void Interior::measureStairs(std::ostream& warn, const std::string& name) {
  for (int l = 0; l < levels_; ++l) {
    for (int y = 0; y < height_; ++y) {
      for (int x = 0; x < width_; ++x) {
        if (cell(x, y, l) != Cell::Stairs) {
          continue;
        }
        StairStep& s = stairs_[index(x, y, l)];
        const auto sameRun = [&](int k) {
          StairStep o;
          return stairs(x + k * s.dx, y + k * s.dy, l, o) && o.dx == s.dx &&
                 o.dy == s.dy;
        };
        int back = 0;
        while (sameRun(-(back + 1))) {
          ++back;
        }
        int ahead = 0;
        while (sameRun(ahead + 1)) {
          ++ahead;
        }
        s.length = back + 1 + ahead;
        const int footX = x - back * s.dx;
        const int footY = y - back * s.dy;
        s.lowEdge = s.dx != 0 ? s.dx * (footX + (s.dx < 0 ? 1 : 0))
                              : s.dy * (footY + (s.dy < 0 ? 1 : 0));
        // The floor above is cut away so the stairs come up through it.
        cells_[index(x, y, l + 1)] = Cell::Hole;
        if (ahead == 0) {
          const int topX = x + s.dx;
          const int topY = y + s.dy;
          const Cell landing = cell(topX, topY, l + 1);
          if (landing != Cell::Floor && landing != Cell::Hole) {
            warn << name << " floor " << (l + 1) << ": the stairs at " << x
                 << "," << y << " have no floor to step onto at the top.\n";
          }
        }
      }
    }
  }
}

std::string defaultInteriorText(const BuildingDef& b, const Rect& footprint) {
  const bool alongX = b.facing == 'N' || b.facing == 'S';
  const int along = alongX ? footprint.width : footprint.height;
  const int deep = alongX ? footprint.height : footprint.width;
  const int w = std::max(kMinRoom, 2 * along);
  const int h = std::max(kMinRoom, 2 * deep);
  int offset = 0;  // door position along the front, from the local left
  switch (b.facing) {
    case 'N':
      offset = footprint.x + footprint.width - 1 - b.doorX;
      break;
    case 'E':
      offset = footprint.y + footprint.height - 1 - b.doorY;
      break;
    case 'W':
      offset = b.doorY - footprint.y;
      break;
    default:
      offset = b.doorX - footprint.x;
      break;
  }
  const int doorCol = clampInt(2 * offset + 1, 1, w - 2);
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
      rows[h - 1][doorCol] = 'D';
    }
    if (f + 1 < floors) {
      const int row = f % 2 == 0 ? 1 : 3;  // alternate rows so runs don't meet
      rows[row][2] = '>';
      rows[row][3] = '>';
    }
    out += "floor\n";
    const std::vector<std::string> turned = turnGrid(rows, b.facing);
    for (std::vector<std::string>::size_type y = 0; y < turned.size(); ++y) {
      out += turned[y] + "\n";
    }
  }
  return out;
}

bool parseInterior(const std::string& text, const BuildingDef& b,
                   const WorldMap& town, const std::string& name, Interior& out,
                   std::ostream& warn) {
  const std::vector<FloorText> floors = splitFloors(text);
  std::vector<std::vector<std::string> > grids;
  std::vector<std::string> rooms;
  std::vector<std::string> props;
  for (std::vector<FloorText>::size_type i = 0; i < floors.size(); ++i) {
    if (floors[i].rows.empty()) {
      warn << name << " floor " << (i + 1) << " has no rows; skipped.\n";
      continue;
    }
    grids.push_back(floors[i].rows);
    rooms.push_back(floors[i].room);
    props.push_back(floors[i].props);
  }
  if (grids.empty()) {
    warn << name << ": no floors.\n";
    return false;
  }
  Interior result;
  result.build(b, grids, rooms, warn, name);
  for (std::vector<std::string>::size_type l = 0; l < props.size(); ++l) {
    WorldMap scratch;
    std::ostringstream propWarnings;
    parseProps(props[l], scratch, propWarnings);
    if (!propWarnings.str().empty()) {
      warn << name << " floor " << (l + 1)
           << ": a prop line was skipped (expected prop sprite x y yes|no).\n";
    }
    for (std::vector<Prop>::size_type i = 0; i < scratch.props().size(); ++i) {
      const InteriorProp p = {scratch.props()[i], static_cast<int>(l)};
      result.addProp(p, town.sprite(p.prop.sprite));
    }
  }
  static const int dx[] = {0, 0, 1, -1};
  static const int dy[] = {-1, 1, 0, 0};
  for (int y = 0; y < result.height(); ++y) {
    for (int x = 0; x < result.width(); ++x) {
      if (result.cell(x, y, 0) != Cell::Door) {
        continue;
      }
      for (int k = 0; k < 4; ++k) {
        double z = 0;
        if (result.canStand(x + dx[k] + 0.5, y + dy[k] + 0.5, 0, z) && z == 0) {
          double angle = std::atan2(static_cast<double>(dy[k]),
                                    static_cast<double>(dx[k]));
          if (angle < 0) {
            angle += kTwoPi;
          }
          result.setEntry(Point2(x + dx[k] + 0.5, y + dy[k] + 0.5), angle);
          out = result;
          return true;
        }
      }
    }
  }
  warn << name
       << ": the ground floor needs a door (D) with open floor beside it.\n";
  return false;
}

Interior defaultInterior(const BuildingDef& b, const WorldMap& town) {
  Interior out;
  std::ostringstream ignored;
  parseInterior(defaultInteriorText(b, town.footprint(b.letter)), b, town, b.id,
                out, ignored);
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
    if (!readText(path, text) ||
        !parseInterior(text, b, town, path, inside, warn)) {
      inside = defaultInterior(b, town);
    }
    all[b.id] = inside;
  }
  return all;
}
