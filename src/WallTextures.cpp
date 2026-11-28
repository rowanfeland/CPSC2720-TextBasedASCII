#include "WallTextures.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <string>

#include "Rgb.hpp"
#include "Sprite.hpp"
#include "WorldMap.hpp"

namespace {

const Rgb kGlass(34, 44, 66);
const Rgb kGlint(150, 170, 190);
const Rgb kLamp(255, 204, 120);
const Rgb kDoor(70, 42, 28);
const Rgb kDark(34, 22, 16);
const Rgb kSignBoard(226, 206, 158);
const Rgb kSignInk(52, 34, 24);
const Rgb kBeam(60, 40, 25);
const double kWindowBottom = 0.38;  // ground-floor window, from the ground
const double kWindowTop = 0.8;
const double kSignSpace = 0.4;      // wall kept clear for the sign
const double kBalconyDrop = 0.2;    // balcony floor sits this far below a window

/** True if storey s has room for its row of windows. */
bool storeyFits(const BuildingDef& b, int s) {
  return kWindowTop + kStoreyHeight * s <= b.height - kSignSpace;
}

unsigned hash3(int a, int b, int c) {
  unsigned n = static_cast<unsigned>(a) * 374761393u +
               static_cast<unsigned>(b) * 668265263u +
               static_cast<unsigned>(c) * 2147483647u;
  n = (n ^ (n >> 13)) * 1274126177u;
  return n ^ (n >> 16);
}

double noise(int a, int b) { return (hash3(a, b, 7) % 100) / 100.0; }

double frac(double v) { return v - std::floor(v); }

BuildingDef makeDef(const std::string& style, double height, const Rgb& base,
                    const Rgb& trim) {
  BuildingDef d;
  d.letter = '#';
  d.id = style;
  d.style = style;
  d.height = height;
  d.base = base;
  d.trim = trim;
  d.doorX = -1000;
  d.doorY = -1000;
  d.facing = 'S';
  return d;
}

int doorCell(const BuildingDef& b) {
  return (b.facing == 'E' || b.facing == 'W') ? b.doorY : b.doorX;
}

Rgb rockTexel(const BuildingDef& b, double u, double v) {
  const double n = noise(static_cast<int>(std::floor(u * 3)),
                         static_cast<int>(std::floor(v * 3)));
  Rgb c = scale(b.base, 0.72 + 0.36 * n);
  if (frac(u * 3 + v * 1.7) < 0.08) {
    c = scale(c, 0.7);  // cracks
  }
  return c;
}

Rgb fenceTexel(const BuildingDef& b, double u, double v) {
  const bool picket = frac(u * 5) < 0.55;
  if (v > b.height - 0.12 && !picket) {
    return Rgb(40, 36, 30);
  }
  return picket ? b.base : Rgb(54, 46, 38);
}

Rgb plankBase(const BuildingDef& b, double u, double v) {
  const int cell = static_cast<int>(std::floor(u));
  if (b.style == "adobe" || b.style == "church") {
    return scale(b.base, 0.92 + 0.08 * noise(static_cast<int>(u * 9),
                                             static_cast<int>(v * 9)));
  }
  if (b.style == "well") {
    const int row = static_cast<int>(v * 6);
    const int brick = static_cast<int>(u * 3 + (row % 2) * 0.5);
    Rgb c = scale(b.base, 0.8 + 0.25 * noise(brick, row));
    if (frac(v * 6) < 0.15 || frac(u * 3 + (row % 2) * 0.5) < 0.08) {
      c = scale(c, 0.6);
    }
    return c;
  }
  const int row = static_cast<int>(v * 9);
  Rgb c = scale(b.base, 0.86 + 0.14 * noise(row, cell));
  if (frac(v * 9) < 0.13) {
    c = scale(c, 0.72);
  }
  if (b.style == "barn" && frac(u * 6) < 0.08) {
    c = scale(c, 0.7);
  }
  return c;
}

/** 3 x 5 glyphs: each row is 3 bits, top row first ('#' = ink). */
struct Glyph {
  char c;
  const char* rows[5];
};

const Glyph kFont[] = {
    {'A', {".#.", "#.#", "###", "#.#", "#.#"}},
    {'B', {"##.", "#.#", "##.", "#.#", "##."}},
    {'C', {".##", "#..", "#..", "#..", ".##"}},
    {'D', {"##.", "#.#", "#.#", "#.#", "##."}},
    {'E', {"###", "#..", "##.", "#..", "###"}},
    {'F', {"###", "#..", "##.", "#..", "#.."}},
    {'G', {".##", "#..", "#.#", "#.#", ".##"}},
    {'H', {"#.#", "#.#", "###", "#.#", "#.#"}},
    {'I', {"###", ".#.", ".#.", ".#.", "###"}},
    {'J', {"..#", "..#", "..#", "#.#", ".#."}},
    {'K', {"#.#", "#.#", "##.", "#.#", "#.#"}},
    {'L', {"#..", "#..", "#..", "#..", "###"}},
    {'M', {"#.#", "###", "###", "#.#", "#.#"}},
    {'N', {"##.", "#.#", "#.#", "#.#", "#.#"}},
    {'O', {".#.", "#.#", "#.#", "#.#", ".#."}},
    {'P', {"##.", "#.#", "##.", "#..", "#.."}},
    {'Q', {".#.", "#.#", "#.#", "##.", ".##"}},
    {'R', {"##.", "#.#", "##.", "#.#", "#.#"}},
    {'S', {".##", "#..", ".#.", "..#", "##."}},
    {'T', {"###", ".#.", ".#.", ".#.", ".#."}},
    {'U', {"#.#", "#.#", "#.#", "#.#", "###"}},
    {'V', {"#.#", "#.#", "#.#", "#.#", ".#."}},
    {'W', {"#.#", "#.#", "###", "###", "#.#"}},
    {'X', {"#.#", "#.#", ".#.", "#.#", "#.#"}},
    {'Y', {"#.#", "#.#", ".#.", ".#.", ".#."}},
    {'Z', {"###", "..#", ".#.", "#..", "###"}},
    {'0', {"###", "#.#", "#.#", "#.#", "###"}},
    {'1', {".#.", "##.", ".#.", ".#.", "###"}},
    {'2', {"##.", "..#", ".#.", "#..", "###"}},
    {'3', {"##.", "..#", ".#.", "..#", "##."}},
    {'4', {"#.#", "#.#", "###", "..#", "..#"}},
    {'5', {"###", "#..", "##.", "..#", "##."}},
    {'6', {".##", "#..", "###", "#.#", "###"}},
    {'7', {"###", "..#", ".#.", ".#.", ".#."}},
    {'8', {"###", "#.#", "###", "#.#", "###"}},
    {'9', {"###", "#.#", "###", "..#", "##."}},
    {'\'', {".#.", ".#.", "...", "...", "..."}},
    {'.', {"...", "...", "...", "...", ".#."}},
    {'-', {"...", "...", "###", "...", "..."}},
    {'&', {".#.", "#.#", ".#.", "#.#", ".##"}},
};

const double kSignTop = 0.12;     // sign board: from the roofline down by this
const double kSignBottom = 0.38;  // ... to this
const double kSignMaxFill = 0.8;  // text fills at most this much of the board

/** Sign board with the building's name lettered across the front wall. */
Rgb signTexel(const BuildingDef& b, double u, double v) {
  const int n = static_cast<int>(b.label.size());
  if (b.signLength <= 0 || n == 0) {
    return kSignBoard;
  }
  const double pixH = (kSignBottom - kSignTop) / 7;  // 5 rows + a margin each side
  const double pixW = std::min(pixH * 1.6, kSignMaxFill * b.signLength / (n * 4 - 1));
  const double textWidth = (n * 4 - 1) * pixW;
  double along = u - b.signStart;
  if (b.facing == 'N' || b.facing == 'E') {
    along = b.signLength - along;  // read left to right from the street
  }
  const double x = along - (b.signLength - textWidth) / 2;
  const int row = static_cast<int>(std::floor((b.height - kSignTop - v) / pixH)) - 1;
  if (x < 0 || x >= textWidth || row < 0 || row > 4) {
    return kSignBoard;
  }
  const int cell = static_cast<int>(x / pixW);
  return fontInk(b.label[static_cast<std::string::size_type>(cell / 4)], cell % 4,
                 row)
             ? kSignInk
             : kSignBoard;
}

/** The texture's colour at (u, v), or fallback where there is none. */
Rgb surface(const BuildingDef& b, const Sprite* texture, double u, double v,
            const Rgb& fallback) {
  Rgb c;
  if (texture != nullptr && textureTexel(*texture, u, v, b.base, b.trim, c)) {
    return c;
  }
  return fallback;
}

bool inSign(const BuildingDef& b, double v) {
  return b.style != "church" && b.style != "well" && b.style != "mine" &&
         v > b.height - kSignBottom && v < b.height - kSignTop;
}

Rgb doorTexel(const BuildingDef& b, double fu, double v) {
  if (b.style == "saloon" && !(v > 0.22 && v < 0.62)) {
    return kDark;  // swinging half-doors
  }
  if (b.style == "barn") {
    const double across = (fu - 0.22) / 0.56;
    const double up = v / 0.82;
    const bool brace = std::fabs(across - up) < 0.06 ||
                       std::fabs(across - (1 - up)) < 0.06;
    return brace ? b.trim : Rgb(120, 46, 36);
  }
  if (b.style == "mine") {
    return (fu < 0.3 || fu > 0.7 || v > 0.75) ? Rgb(92, 64, 38) : Rgb(8, 6, 6);
  }
  if (fu < 0.27 || fu > 0.73 || v > 0.77) {
    return b.trim;
  }
  return kDoor;
}

/** Window texel, or false when (u, v) is not on a window. */
bool windowTexel(const BuildingDef& b, double u, double v, bool night,
                 Rgb& out, bool& glows) {
  if (b.style == "mine" || b.style == "well") {
    return false;
  }
  const double fu = frac(u);
  for (int i = 0; storeyFits(b, i); ++i) {
    double lo = kWindowBottom + kStoreyHeight * i;
    double hi = kWindowTop + kStoreyHeight * i;
    if (b.style == "church" && i >= 1) {
      if (i > 1 || b.height - kSignSpace < 1.9) {
        break;  // one tall upper window on a church
      }
      lo = 1.2;
      hi = 1.9;
    }
    if (!(fu > 0.26 && fu < 0.74 && v > lo && v < hi)) {
      continue;
    }
    if (fu < 0.31 || fu > 0.69 || v < lo + 0.05 || v > hi - 0.05) {
      out = b.trim;
      return true;
    }
    if (night && hash3(static_cast<int>(std::floor(u)), i, b.letter) % 3 != 0) {
      out = kLamp;
      glows = true;
      return true;
    }
    const double glint = (fu - 0.31) + (v - lo) * 0.6;
    out = (glint > 0.18 && glint < 0.24) ? kGlint : kGlass;
    return true;
  }
  return false;
}

/** Inside walls: upright boards over a dark wainscot, windows on the front. */
Rgb insideTexel(const BuildingDef& b, double u, double v, bool facade,
                bool night, bool& glows) {
  const double fu = frac(u);
  if (facade && static_cast<int>(std::floor(u)) % 2 == 0 && fu > 0.25 &&
      fu < 0.75 && v > 0.4 && v < 0.78) {
    if (fu < 0.3 || fu > 0.7 || v < 0.45 || v > 0.73) {
      return b.trim;
    }
    glows = !night;  // daylight through the glass
    return night ? Rgb(22, 28, 48) : Rgb(214, 222, 228);
  }
  if (v < 0.05 || v > kRoomHeight - 0.05) {
    return kBeam;  // skirting board and cornice
  }
  const Rgb wood = mix(b.base, Rgb(120, 84, 54), 0.45);
  if (v < 0.32) {
    const Rgb panel = scale(wood, 0.62);
    return frac(u * 3) < 0.06 || (v > 0.29) ? scale(panel, 0.7) : panel;
  }
  Rgb c = scale(wood, 0.88 + 0.12 * noise(static_cast<int>(u * 5), 3));
  if (frac(u * 5) < 0.07) {
    c = scale(c, 0.7);
  }
  return c;
}

/** The way out, seen from inside: a framed door. */
Rgb exitTexel(const BuildingDef& b, double u, double v) {
  const double fu = frac(u);
  if (v < 0.86 && fu > 0.2 && fu < 0.8) {
    if (fu < 0.25 || fu > 0.75 || v > 0.81) {
      return b.trim;
    }
    return std::fabs(fu - 0.68) < 0.03 && std::fabs(v - 0.42) < 0.03
               ? Rgb(200, 170, 90)  // door knob
               : kDoor;
  }
  bool unused = false;
  return insideTexel(b, u, v, false, false, unused);
}

/** Stairs going up: eight treads climbing to the ceiling between two posts. */
Rgb stairsUpTexel(const BuildingDef& b, double u, double v) {
  const double fu = frac(u);
  if (fu < 0.06 || fu > 0.94) {
    return kRailColour;  // newel posts at the sides
  }
  const Rgb wood = mix(b.base, Rgb(132, 92, 58), 0.5);
  const double t = frac(v * 8);
  if (t > 0.82) {
    return scale(wood, 1.2);  // the lit edge of a tread
  }
  return scale(wood, 0.55 + 0.25 * t);  // riser, shading up to the tread
}

/** The low railing around stairs going down. */
Rgb bannisterTexel(double u, double v) {
  if (v > kBannisterHeight - 0.06 || frac(u * 5) < 0.16) {
    return kRailColour;
  }
  return scale(kRailColour, 0.55);
}

}  // namespace

int storeyCount(const BuildingDef& b) {
  if (b.style == "mine" || b.style == "well") {
    return 1;
  }
  int n = 1;
  while (storeyFits(b, n)) {
    ++n;
  }
  return n;
}

double balconyFloor(int s) {
  return kWindowBottom + kStoreyHeight * s - kBalconyDrop;
}

bool railTexel(double u, double v, Rgb& out) {
  if (v < 0 || v >= kRailHeight) {
    return false;
  }
  if (v >= kRailHeight - 0.05 || frac(u * 6) < 0.16) {
    out = kRailColour;
    return true;
  }
  return false;
}

const BuildingDef& rockWall() {
  static const BuildingDef def =
      makeDef("rock", 2.6, Rgb(124, 100, 82), Rgb(90, 72, 60));
  return def;
}

const BuildingDef& fenceWall() {
  static const BuildingDef def =
      makeDef("fence", 0.38, Rgb(232, 230, 220), Rgb(60, 55, 50));
  return def;
}

std::string textureName(const std::string& style) {
  return style == "mine" ? "rock" : style;
}

bool fontInk(char c, int col, int row) {
  if (col < 0 || col > 2 || row < 0 || row > 4) {
    return false;
  }
  const char up = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  for (std::size_t i = 0; i < sizeof(kFont) / sizeof(kFont[0]); ++i) {
    if (kFont[i].c == up) {
      return kFont[i].rows[row][col] == '#';
    }
  }
  return false;
}

Rgb wallTexel(const BuildingDef& b, double u, double v, bool facade, bool night,
              bool& glows, const Sprite* texture) {
  glows = false;
  if (b.style == "rock") {
    return surface(b, texture, u, v, rockTexel(b, u, v));
  }
  if (b.style == "fence") {
    return surface(b, texture, u, v, fenceTexel(b, u, v));
  }
  if (b.style == "inside") {
    return insideTexel(b, u, v, facade, night, glows);
  }
  if (b.style == "inside_door") {
    return exitTexel(b, u, v);
  }
  if (b.style == "stairs_up") {
    return stairsUpTexel(b, u, v);
  }
  if (b.style == "stairs_down") {
    return bannisterTexel(u, v);
  }
  if (v > b.height - 0.07) {
    return scale(b.trim, 0.55);  // roofline cap
  }
  if (b.style == "mine") {
    if (facade && static_cast<int>(std::floor(u)) == doorCell(b) && v < 1.1) {
      return doorTexel(b, frac(u), v);
    }
    return surface(b, texture, u, v, rockTexel(b, u, v));
  }
  if (facade && inSign(b, v)) {
    return signTexel(b, u, v);
  }
  const Rgb base = surface(b, texture, u, v, plankBase(b, u, v));
  if (!facade) {
    return base;
  }
  if (static_cast<int>(std::floor(u)) == doorCell(b) && frac(u) > 0.22 &&
      frac(u) < 0.78 && v < 0.82) {
    return doorTexel(b, frac(u), v);
  }
  Rgb window;
  if (windowTexel(b, u, v, night, window, glows)) {
    return window;
  }
  if (v < 0.1) {
    return scale(base, 0.6);  // shadow under the boardwalk roof
  }
  return base;
}
