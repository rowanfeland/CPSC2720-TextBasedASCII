#include "InteriorRenderer.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "Camera.hpp"
#include "FrameBuffer.hpp"
#include "Interior.hpp"
#include "Raycaster.hpp"
#include "RenderUtil.hpp"
#include "Rgb.hpp"
#include "Sprite.hpp"
#include "WallTextures.hpp"

namespace {

const int kMaxRaySteps = 96;
const double kSideShade = 0.72;
const double kMinDist = 0.02;
const double kSlabThickness = 0.04;  // drawn on the edge of a hole
const Rgb kFloorColour(118, 82, 52);
const Rgb kCeilingColour(78, 56, 38);
const Rgb kStairsColour(124, 88, 56);
const Rgb kSlabEdge(70, 48, 30);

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

bool solid(Cell c) { return c == Cell::Wall || c == Cell::Door; }

/** Everything that stays the same for a whole frame. */
struct Scene {
  const InteriorView* v;
  const Interior* in;
  BuildingDef wall;  // inside walls (windows face the street)
  BuildingDef door;  // the way out
  const Sprite* wallTex;
  const Sprite* floorTex;
  const Sprite* ceilingTex;
  const Sprite* stairsTex;
  double horizon;
  double focal;   // vertical
  double focalX;  // horizontal
};

/** One screen column's ray. */
struct Ray {
  int x;
  double rdx;
  double rdy;
};

Rgb sample(const Sprite* t, double u, double v, const BuildingDef& b,
           const Rgb& fallback) {
  Rgb c;
  if (t != nullptr && textureTexel(*t, u, v, b.base, b.trim, &c)) {
    return c;
  }
  return fallback;
}

Rgb shade(const Scene& s, const Rgb& c, double dist) {
  return mix(scale(c, s.v->sky.light), s.v->sky.horizon, fogAmount(dist));
}

/** Screen row where height h appears at distance d. */
double rowAt(const Scene& s, double h, double d) {
  return s.horizon + (s.v->eyeZ - h) * s.focal / std::max(d, kMinDist);
}

/** A level plane at height h across the tile from near to far. */
void drawPlane(const Scene& s, FrameBuffer* f, std::vector<double>* depth,
               const Ray& r, double h, double near, double far, bool roof) {
  const double eye = s.v->eyeZ;
  if (std::fabs(eye - h) < 1e-6) {
    return;
  }
  const bool fromAbove = eye > h && !roof;
  const double k = (eye - h) * s.focal;
  const double a = rowAt(s, h, near);
  const double b = rowAt(s, h, far);
  const int from =
      std::max(0, static_cast<int>(std::ceil(std::min(a, b) - 0.5)));
  const int to =
      std::min(f->height(), static_cast<int>(std::ceil(std::max(a, b) - 0.5)));
  for (int y = from; y < to; ++y) {
    const double dist = k / (y + 0.5 - s.horizon);
    if (dist <= 0) {
      continue;
    }
    const double wx = s.v->cam.x() + dist * r.rdx;
    const double wy = s.v->cam.y() + dist * r.rdy;
    const Rgb c =
        fromAbove
            ? sample(s.floorTex, wx, wy, s.in->building(), kFloorColour)
            : sample(s.ceilingTex, wx, wy, s.in->building(), kCeilingColour);
    plot(f, depth, r.x, y, dist, shade(s, c, dist));
  }
}

/** A wall or door face where the ray enters the tile, on one level. */
void drawFace(const Scene& s, FrameBuffer* f, std::vector<double>* depth,
              const Ray& r, const BuildingDef& def, int level, double near,
              int side) {
  const double base = level * kRoomHeight;
  const double u =
      side == 0 ? s.v->cam.y() + near * r.rdy : s.v->cam.x() + near * r.rdx;
  const bool facade = facesToward(def.facing, side, r.rdx, r.rdy);
  const double line = s.focal / std::max(near, kMinDist);
  const int from = std::max(
      0, static_cast<int>(std::ceil(rowAt(s, base + kRoomHeight, near) - 0.5)));
  const int to = std::min(
      f->height(), static_cast<int>(std::ceil(rowAt(s, base, near) - 0.5)));
  for (int y = from; y < to; ++y) {
    const double v = s.v->eyeZ - (y + 0.5 - s.horizon) / line - base;
    bool glows = false;
    Rgb c = wallTexel(def, u, v, facade, s.v->night, &glows, s.wallTex);
    if (!facade) {
      c = scale(c, kSideShade);
    }
    plot(f, depth, r.x, y, near, glows ? c : shade(s, c, near));
  }
}

/** The sloped top of a staircase tile, solved row by row. */
void drawStairs(const Scene& s, FrameBuffer* f, std::vector<double>* depth,
                const Ray& r, int tx, int ty, int level, double near,
                double far) {
  StairStep step;
  s.in->stairs(tx, ty, level, &step);
  const double cx = s.v->cam.x();
  const double cy = s.v->cam.y();
  const double hn =
      s.in->stairsHeight(tx, ty, level, cx + near * r.rdx, cy + near * r.rdy);
  const double hf =
      s.in->stairsHeight(tx, ty, level, cx + far * r.rdx, cy + far * r.rdy);
  const double slope =
      far > near ? (hf - hn) / (far - near) : 0;  // h = a + slope * d
  const double a = hn - slope * near;
  const double ya = rowAt(s, hn, near);
  const double yb = rowAt(s, hf, far);
  const int from =
      std::max(0, static_cast<int>(std::ceil(std::min(ya, yb) - 0.5)));
  const int to = std::min(f->height(),
                          static_cast<int>(std::ceil(std::max(ya, yb) - 0.5)));
  for (int y = from; y < to; ++y) {
    const double denom = y + 0.5 - s.horizon + slope * s.focal;
    if (std::fabs(denom) < 1e-9) {
      continue;
    }
    const double d = (s.v->eyeZ - a) * s.focal / denom;
    if (d <= 0 || d < near - 1e-6 || d > far + 1e-6) {
      continue;
    }
    const double wx = cx + d * r.rdx;
    const double wy = cy + d * r.rdy;
    const double along = wx * step.dx + wy * step.dy - step.lowEdge;
    const double across = step.dx != 0 ? wy : wx;
    Rgb fallback = kStairsColour;
    if (along * 4 - std::floor(along * 4) < 0.2) {
      fallback = scale(kStairsColour, 1.25);  // tread nosing
    }
    plot(
        f, depth, r.x, y, d,
        shade(s, sample(s.stairsTex, across, along, s.in->building(), fallback),
              d));
  }
}

/** The side (or back) of a staircase where the ray enters its tile. */
void drawStairsSide(const Scene& s, FrameBuffer* f, std::vector<double>* depth,
                    const Ray& r, int tx, int ty, int level, double near,
                    int side) {
  const double base = level * kRoomHeight;
  const double top = s.in->stairsHeight(
      tx, ty, level, s.v->cam.x() + near * r.rdx, s.v->cam.y() + near * r.rdy);
  const double u =
      side == 0 ? s.v->cam.y() + near * r.rdy : s.v->cam.x() + near * r.rdx;
  const double line = s.focal / std::max(near, kMinDist);
  const int from =
      std::max(0, static_cast<int>(std::ceil(rowAt(s, top, near) - 0.5)));
  const int to = std::min(
      f->height(), static_cast<int>(std::ceil(rowAt(s, base, near) - 0.5)));
  for (int y = from; y < to; ++y) {
    const double v = s.v->eyeZ - (y + 0.5 - s.horizon) / line;
    const Rgb c =
        scale(sample(s.wallTex, u, v, s.in->building(), kStairsColour), 0.6);
    plot(f, depth, r.x, y, near, shade(s, c, near));
  }
}

/** A railing (and the slab edge) along the edge of a hole, see-through. */
void drawRailing(const Scene& s, FrameBuffer* f, std::vector<double>* depth,
                 const Ray& r, int level, double near, int side) {
  const double base = level * kRoomHeight;
  const double u =
      side == 0 ? s.v->cam.y() + near * r.rdy : s.v->cam.x() + near * r.rdx;
  const double line = s.focal / std::max(near, kMinDist);
  const int from = std::max(
      0, static_cast<int>(std::ceil(rowAt(s, base + kRailHeight, near) - 0.5)));
  const int to = std::min(
      f->height(),
      static_cast<int>(std::ceil(rowAt(s, base - kSlabThickness, near) - 0.5)));
  for (int y = from; y < to; ++y) {
    const double v = s.v->eyeZ - (y + 0.5 - s.horizon) / line - base;
    Rgb c = kSlabEdge;
    if (v >= 0 && !railTexel(u, v, &c)) {
      continue;  // see through between the balusters
    }
    plot(f, depth, r.x, y, near, shade(s, c, near));
  }
}

/** True if the edge from hole tile (hx, hy) to (fx, fy) is the top of stairs.
 */
bool stairsTop(const Interior& in, int hx, int hy, int fx, int fy, int level) {
  StairStep step;
  return in.stairs(hx, hy, level - 1, &step) && hx + step.dx == fx &&
         hy + step.dy == fy;
}

/** Everything in tile (tx, ty), which the ray crosses from near to far. */
void drawTile(const Scene& s, FrameBuffer* f, std::vector<double>* depth,
              const Ray& r, int tx, int ty, int px, int py, bool hasPrev,
              double near, double far, int side) {
  const Interior& in = *s.in;
  for (int level = 0; level < in.levels(); ++level) {
    const Cell c = in.cell(tx, ty, level);
    const Cell before = hasPrev ? in.cell(px, py, level) : c;
    if (solid(c)) {
      if (hasPrev && !solid(before)) {
        drawFace(s, f, depth, r, c == Cell::Door ? s.door : s.wall, level, near,
                 side);
      }
      if (in.cell(tx, ty, level + 1) == Cell::Hole) {
        // The top of a wall seen through a hole in the floor above.
        drawPlane(s, f, depth, r, (level + 1) * kRoomHeight, near, far, false);
      }
      continue;
    }
    if (c == Cell::Floor) {
      drawPlane(s, f, depth, r, level * kRoomHeight, near, far, false);
    }
    if (c == Cell::Stairs) {
      drawStairs(s, f, depth, r, tx, ty, level, near, far);
      StairStep here;
      StairStep prev;
      in.stairs(tx, ty, level, &here);
      const bool sameRun = in.stairs(px, py, level, &prev) &&
                           prev.dx == here.dx && prev.dy == here.dy;
      if (hasPrev && !sameRun) {
        drawStairsSide(s, f, depth, r, tx, ty, level, near, side);
      }
    }
    if (level > 0 && hasPrev && !solid(before) && before != Cell::Stairs &&
        c != Cell::Stairs && (c == Cell::Hole) != (before == Cell::Hole)) {
      const bool top = c == Cell::Hole ? stairsTop(in, tx, ty, px, py, level)
                                       : stairsTop(in, px, py, tx, ty, level);
      if (!top) {
        drawRailing(s, f, depth, r, level, near, side);
      }
    }
  }
  if (!solid(in.cell(tx, ty, in.levels() - 1))) {
    drawPlane(s, f, depth, r, in.levels() * kRoomHeight, near, far, true);
  }
}

bool allSolid(const Interior& in, int x, int y) {
  for (int level = 0; level < in.levels(); ++level) {
    if (!solid(in.cell(x, y, level))) {
      return false;
    }
  }
  return true;
}

void drawColumn(const Scene& s, FrameBuffer* f, std::vector<double>* depth,
                int x) {
  const Camera& cam = s.v->cam;
  const double cx = 2.0 * x / f->width() - 1.0;
  const Ray r = {x, cam.dirX() + cam.planeX() * cx,
                 cam.dirY() + cam.planeY() * cx};
  int mx = static_cast<int>(std::floor(cam.x()));
  int my = static_cast<int>(std::floor(cam.y()));
  const double ddx = r.rdx == 0 ? 1e30 : std::fabs(1 / r.rdx);
  const double ddy = r.rdy == 0 ? 1e30 : std::fabs(1 / r.rdy);
  const int sx = r.rdx < 0 ? -1 : 1;
  const int sy = r.rdy < 0 ? -1 : 1;
  double sdx = r.rdx < 0 ? (cam.x() - mx) * ddx : (mx + 1 - cam.x()) * ddx;
  double sdy = r.rdy < 0 ? (cam.y() - my) * ddy : (my + 1 - cam.y()) * ddy;
  double near = 0;
  int side = -1;
  int px = mx;
  int py = my;
  bool hasPrev = false;
  for (int step = 0; step < kMaxRaySteps; ++step) {
    const double far = std::min(sdx, sdy);
    drawTile(s, f, depth, r, mx, my, px, py, hasPrev, near, far, side);
    if (hasPrev && allSolid(*s.in, mx, my)) {
      return;
    }
    px = mx;
    py = my;
    hasPrev = true;
    if (sdx < sdy) {
      near = sdx;
      sdx += ddx;
      mx += sx;
      side = 0;
    } else {
      near = sdy;
      sdy += ddy;
      my += sy;
      side = 1;
    }
    if (mx < 0 || my < 0 || mx >= s.in->width() || my >= s.in->height()) {
      return;
    }
  }
}

void drawProps(const Scene& s, FrameBuffer* f, std::vector<double>* depth) {
  const BillboardView view = {&s.v->cam,        s.v->eyeZ, s.v->sky.light,
                              s.v->sky.horizon, s.horizon, s.focal,
                              s.focalX};
  const std::vector<InteriorProp>& props = s.in->props();
  for (std::vector<InteriorProp>::size_type i = 0; i < props.size(); ++i) {
    const Sprite* sprite = s.in->sprite(props[i].prop.sprite);
    if (sprite != nullptr) {
      drawBillboard(view, f, depth, *sprite, props[i].prop.pos,
                    props[i].level * kRoomHeight);
    }
  }
}

const Sprite* lookUp(const WorldMap* look, const std::string& name) {
  return look == nullptr ? nullptr : look->texture(name);
}

void renderOnce(const InteriorView& v, FrameBuffer* frame,
                std::vector<double>* depth) {
  const int w = frame->width();
  const int h = frame->height();
  depth->assign(static_cast<std::vector<double>::size_type>(w) * h, kNoWall);
  frame->fill(v.sky.horizon);
  if (v.interior == nullptr || v.interior->levels() == 0) {
    return;
  }
  const Interior& in = *v.interior;
  const BuildingDef& b = in.building();
  const bool mine = b.style == "mine";
  Scene s = {&v,
             &in,
             b,
             b,
             nullptr,
             nullptr,
             nullptr,
             nullptr,
             h * kHorizonFraction,
             w * 0.5 / v.pixelAspect,
             w * 0.5};
  s.wall.style = mine ? "rock" : (b.style == "well" ? "well" : "inside");
  s.wall.height = kRoomHeight;
  s.wall.facing = opposite(b.facing);  // the inner face of the front wall
  s.wall.doorX = -1000;
  s.wall.doorY = -1000;
  s.door = s.wall;
  s.door.style = "inside_door";
  s.wallTex = lookUp(v.look, textureName(s.wall.style));
  s.floorTex =
      lookUp(v.look, mine ? "street" : (b.style == "well" ? "sand" : "floor"));
  s.ceilingTex = lookUp(v.look, mine ? "rock" : "ceiling");
  s.stairsTex = lookUp(v.look, "stairs");
  for (int x = 0; x < w; ++x) {
    drawColumn(s, frame, depth, x);
  }
  drawProps(s, frame, depth);
}

}  // namespace

InteriorView::InteriorView(const Interior& in, const Camera& camera)
    : interior(&in),
      look(nullptr),
      cam(camera),
      eyeZ(0.5),
      night(false),
      smoothing(1),
      pixelAspect(1.0) {
  sky.light = 0.9;
  sky.horizon = Rgb(26, 19, 14);
}

void renderInterior(const InteriorView& v, FrameBuffer* frame,
                    std::vector<double>* depth) {
  const int w = frame->width();
  const int h = frame->height();
  depth->assign(static_cast<std::vector<double>::size_type>(w) * h, kNoWall);
  if (w == 0 || h == 0) {
    return;
  }
  const int s = std::max(1, std::min(v.smoothing, kMaxSmoothing));
  supersample(s, frame, depth,
              [&v](FrameBuffer* f, std::vector<double>* d, int) {
                renderOnce(v, f, d);
              });
}
