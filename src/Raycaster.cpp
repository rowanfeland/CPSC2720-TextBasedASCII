#include "Raycaster.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

#include "Camera.hpp"
#include "FrameBuffer.hpp"
#include "RenderUtil.hpp"
#include "Rgb.hpp"
#include "Sprite.hpp"
#include "WallTextures.hpp"
#include "WorldMap.hpp"

namespace {

const double kPi = 3.14159265358979323846;
const double kSideShade = 0.72;
const double kFov = 0.66;
const int kMaxRaySteps = 160;
const int kMaxHits = 8;
const Rgb kMountain(124, 86, 116);
const Rgb kStar(250, 250, 235);

unsigned hash2(int a, int b) {
  unsigned n = static_cast<unsigned>(a) * 374761393u +
               static_cast<unsigned>(b) * 668265263u;
  n = (n ^ (n >> 13)) * 1274126177u;
  return n ^ (n >> 16);
}

double wrapAngle(double a) {
  while (a > kPi) {
    a -= 2 * kPi;
  }
  while (a < -kPi) {
    a += 2 * kPi;
  }
  return a;
}

/** World angle seen through screen column x. */
double columnAngle(const Camera& cam, int x, int width) {
  const double cx = 2.0 * x / width - 1.0;
  return cam.angle() + std::atan(cx * kFov);
}

Rgb groundColour(Ground g, double wx, double wy) {
  const double n = (hash2(static_cast<int>(std::floor(wx * 6)),
                          static_cast<int>(std::floor(wy * 6))) %
                    100) /
                   100.0;
  switch (g) {
    case Ground::Street:
      return scale(Rgb(178, 132, 86), 0.95 + 0.06 * n);
    case Ground::Boardwalk: {
      const Rgb c(128, 88, 54);
      return (wx * 3 - std::floor(wx * 3)) < 0.12 ? scale(c, 0.65) : c;
    }
    case Ground::Grass:
      return scale(Rgb(150, 138, 78), 0.85 + 0.25 * n);
    case Ground::Salt:
      return scale(Rgb(236, 232, 220), 0.96 + 0.04 * n);
    default:
      return scale(Rgb(214, 178, 126), 0.95 + 0.05 * n);
  }
}

/**
 * Sky gradient and stars. samples is the smoothing factor: stars are placed
 * on the final (output) pixel grid so each one stays a full, bright pixel.
 */
void drawSky(const RenderInput& in, FrameBuffer* f, double horizon,
             int samples) {
  const int w = f->width();
  for (int y = 0; y < horizon && y < f->height(); ++y) {
    const Rgb row = mix(in.sky.top, in.sky.horizon, std::pow(y / horizon, 1.6));
    for (int x = 0; x < w; ++x) {
      Rgb c = row;
      if (in.sky.stars > 0) {
        const double a = columnAngle(in.cam, x, w);
        const int sx = static_cast<int>(std::floor(a * (w / samples) * 0.8));
        if (hash2(sx, y / samples) % 1000 < in.sky.stars * 8) {
          c = mix(c, kStar, 0.85);
        }
      }
      f->set(x, y, c);
    }
  }
}

void drawSunOrMoon(const RenderInput& in, FrameBuffer* f, double horizon) {
  if (!in.sky.sunVisible) {
    return;
  }
  const double diff = wrapAngle(in.sky.sunAzimuth - in.cam.angle());
  if (std::fabs(diff) >= kPi / 2) {
    return;
  }
  const int w = f->width();
  const double cx = w / 2.0 * (1 + std::tan(diff) / kFov);
  const double cy = horizon - in.sky.sunElevation * horizon * 0.9;
  const double radius = f->height() * 0.075;
  const double aspect = in.pixelAspect;
  const Rgb disc = in.sky.moon ? kMoonColour : kSunColour;
  for (int y = 0; y < horizon; ++y) {
    for (int x = 0; x < w; ++x) {
      const double d = std::hypot((x - cx) / aspect, y - cy);
      if (d < radius) {
        f->set(x, y, disc);
      } else if (d < radius * 1.7) {
        f->set(x, y,
               mix(f->get(x, y), disc, (radius * 1.7 - d) / (radius * 1.4)));
      }
    }
  }
}

void drawMountains(const RenderInput& in, FrameBuffer* f, double horizon) {
  const double k = f->height() / 80.0;
  const double shade = 0.5 + 0.5 * in.sky.light;
  for (int x = 0; x < f->width(); ++x) {
    const double a = columnAngle(in.cam, x, f->width());
    const double ridge =
        horizon - k * (5 + 3.5 * std::sin(a * 6 + 0.4) +
                       2.2 * std::sin(a * 17 + 2) + 1.2 * std::sin(a * 41));
    for (int y = std::max(0, static_cast<int>(ridge)); y < horizon; ++y) {
      const double t = 0.35 + 0.25 * (y - ridge) / (8 * k);
      f->set(x, y, mix(scale(kMountain, shade), in.sky.horizon, t));
    }
  }
}

/** Ground textures by Ground value (nullptr = the built-in look). */
struct GroundTextures {
  const Sprite* byKind[5];

  explicit GroundTextures(const WorldMap& map) {
    static const char* names[] = {"sand", "street", "boardwalk", "grass",
                                  "salt"};
    for (int i = 0; i < 5; ++i) {
      byKind[i] = map.texture(names[i]);
    }
  }

  Rgb colour(Ground g, double wx, double wy) const {
    const Sprite* t = byKind[static_cast<int>(g)];
    Rgb c;
    if (t != nullptr && textureTexel(*t, wx, wy, Rgb(), Rgb(), &c)) {
      return c;
    }
    return groundColour(g, wx, wy);
  }
};

void drawGround(const RenderInput& in, FrameBuffer* f, double horizon,
                double focal) {
  const int w = f->width();
  const GroundTextures textures(*in.map);
  for (int y = static_cast<int>(horizon); y < f->height(); ++y) {
    const double dist = in.eyeHeight * focal / (y - horizon + 0.5);
    for (int x = 0; x < w; ++x) {
      const double cx = 2.0 * x / w - 1.0;
      const double wx =
          in.cam.x() + dist * (in.cam.dirX() + in.cam.planeX() * cx);
      const double wy =
          in.cam.y() + dist * (in.cam.dirY() + in.cam.planeY() * cx);
      const Rgb c = scale(textures.colour(in.map->groundAt(wx, wy), wx, wy),
                          in.sky.light);
      f->set(x, y, mix(c, in.sky.horizon, fogAmount(dist)));
    }
  }
}

/** Shared per-column ray facts used by the slab drawing. */
struct Ray {
  int x;       // screen column
  double rdx;  // ray direction
  double rdy;
  double horizon;
  double focal;
};

/** True if list holds a slab at the same height as o. */
bool hasSlab(const std::vector<Overhang>& list, const Overhang& o) {
  return std::any_of(list.begin(), list.end(), [&o](const Overhang& p) {
    return std::fabs(p.bottom - o.bottom) < 1e-6;
  });
}

/**
 * One slab over the tile the ray crosses from distance near to far: its
 * underside and, where the ray came in from a tile without it, its edge and
 * railing. side is the grid side crossed on the way in (-1 = ray starts here).
 */
void drawSlab(const RenderInput& in, FrameBuffer* f, std::vector<double>* depth,
              const Ray& r, const Overhang& o, bool edge, double near,
              double far, int side) {
  const double eye = in.eyeHeight;
  const double plane = eye < o.bottom ? o.bottom : o.bottom + o.thickness;
  if (std::fabs(eye - plane) > 1e-6) {
    // Underside (or top): rows between where the plane meets near and far.
    const double k = (eye - plane) * r.focal;
    const double yNear = r.horizon + k / std::max(near, 0.02);
    const double yFar = r.horizon + k / far;
    const int from =
        std::max(0, static_cast<int>(std::ceil(std::min(yNear, yFar))));
    const int to = std::min(f->height(),
                            static_cast<int>(std::ceil(std::max(yNear, yFar))));
    for (int y = from; y < to; ++y) {
      const double dist = k / (y + 0.5 - r.horizon);
      if (dist <= 0) {
        continue;
      }
      const double wx = in.cam.x() + dist * r.rdx;
      const double wy = in.cam.y() + dist * r.rdy;
      const double grain = (wx + wy) * 3 - std::floor((wx + wy) * 3);
      const Rgb c = grain < 0.12 ? Rgb(58, 40, 26) : Rgb(96, 68, 44);
      plot(f, depth, r.x, y, dist,
           mix(scale(c, in.sky.light * 0.8), in.sky.horizon, fogAmount(dist)));
    }
  }
  if (!edge || side < 0) {
    return;
  }
  // Edge and railing: a vertical face where the ray entered the tile.
  const double u =
      side == 0 ? in.cam.y() + near * r.rdy : in.cam.x() + near * r.rdx;
  const double line = r.focal / near;
  const double top = o.bottom + o.thickness + (o.rail ? kRailHeight : 0);
  const int from =
      std::max(0, static_cast<int>(std::ceil(r.horizon + (eye - top) * line)));
  const int to = std::min(
      f->height(),
      static_cast<int>(std::ceil(r.horizon + (eye - o.bottom) * line)));
  const double fog = fogAmount(near);
  for (int y = from; y < to; ++y) {
    const double v = eye - (y + 0.5 - r.horizon) / line;
    Rgb c;
    if (v < o.bottom + o.thickness) {
      c = Rgb(70, 48, 30);
    } else if (!railTexel(u, v - o.bottom - o.thickness, &c)) {
      continue;  // see through the railing
    }
    plot(f, depth, r.x, y, near,
         mix(scale(c, in.sky.light), in.sky.horizon, fog));
  }
}

void drawSlabs(const RenderInput& in, FrameBuffer* f,
               std::vector<double>* depth, const Ray& r,
               const std::vector<Overhang>& here,
               const std::vector<Overhang>& before, double near, double far,
               int side) {
  for (std::vector<Overhang>::size_type i = 0; i < here.size(); ++i) {
    drawSlab(in, f, depth, r, here[i], !hasSlab(before, here[i]), near, far,
             side);
  }
}

const BuildingDef* wallAt(const WorldMap& map, int x, int y) {
  const BuildingDef* b = map.buildingAt(x, y);
  if (b != nullptr) {
    return b;
  }
  const char c = map.tile(x, y);
  if (c == '#') {
    return &rockWall();
  }
  if (c == 'F') {
    return &fenceWall();
  }
  return nullptr;
}

bool isFacade(const BuildingDef& b, int side, double rdx, double rdy) {
  return b.style == "fence" || facesToward(b.facing, side, rdx, rdy);
}

void drawWallColumn(const RenderInput& in, FrameBuffer* f,
                    std::vector<double>* depth, int x, double horizon,
                    double focal) {
  const WorldMap& map = *in.map;
  const int w = f->width();
  const double cx = 2.0 * x / w - 1.0;
  const double rdx = in.cam.dirX() + in.cam.planeX() * cx;
  const double rdy = in.cam.dirY() + in.cam.planeY() * cx;
  const double px = in.cam.x();
  const double py = in.cam.y();
  int mx = static_cast<int>(std::floor(px));
  int my = static_cast<int>(std::floor(py));
  const double ddx = rdx == 0 ? 1e30 : std::fabs(1 / rdx);
  const double ddy = rdy == 0 ? 1e30 : std::fabs(1 / rdy);
  const int sx = rdx < 0 ? -1 : 1;
  const int sy = rdy < 0 ? -1 : 1;
  double sdx = rdx < 0 ? (px - mx) * ddx : (mx + 1 - px) * ddx;
  double sdy = rdy < 0 ? (py - my) * ddy : (my + 1 - py) * ddy;
  const bool night = in.sky.light < 0.45;
  double clipBottom = f->height();
  const BuildingDef* previous = nullptr;
  int hits = 0;
  const Ray ray = {x, rdx, rdy, horizon, focal};
  double enteredAt = 0;  // distance where the ray entered tile (mx, my)
  int enteredSide = -1;  // -1: the ray starts in this tile
  const std::vector<Overhang>* before = &map.overhangsAt(-1, -1);

  for (int step = 0; step < kMaxRaySteps && hits < kMaxHits; ++step) {
    const std::vector<Overhang>& here = map.overhangsAt(mx, my);
    if (!here.empty()) {
      drawSlabs(in, f, depth, ray, here, *before, enteredAt, std::min(sdx, sdy),
                enteredSide);
    }
    before = &here;
    int side = 0;
    if (sdx < sdy) {
      sdx += ddx;
      mx += sx;
    } else {
      sdy += ddy;
      my += sy;
      side = 1;
    }
    if (mx < 0 || my < 0 || mx >= map.width() || my >= map.height()) {
      return;
    }
    enteredAt = side == 0 ? sdx - ddx : sdy - ddy;
    enteredSide = side;
    const BuildingDef* hit = wallAt(map, mx, my);
    if (hit == nullptr || hit == previous) {
      previous = hit;
      continue;
    }
    previous = hit;
    ++hits;
    const double perp = std::max(0.05, side == 0 ? sdx - ddx : sdy - ddy);
    const double line = focal / perp;
    const double bottom = horizon + in.eyeHeight * line;
    const double top = bottom - hit->height * line;
    const double u = side == 0 ? py + perp * rdy : px + perp * rdx;
    const bool facade = isFacade(*hit, side, rdx, rdy);
    const Sprite* texture = map.texture(textureName(hit->style));
    const double fog = fogAmount(perp);
    const int from = std::max(0, static_cast<int>(std::ceil(top)));
    const int to = std::min(static_cast<int>(clipBottom),
                            static_cast<int>(std::ceil(bottom)));
    for (int y = from; y < to; ++y) {
      if ((*depth)[static_cast<std::vector<double>::size_type>(y) * w + x] <=
          perp) {
        continue;  // a ceiling or slab nearer than this wall
      }
      const double v = (bottom - y - 0.5) / line;
      bool glows = false;
      Rgb c = wallTexel(*hit, u, v, facade, night, &glows, texture);
      if (!facade) {
        c = scale(c, kSideShade);
      }
      if (!glows) {
        c = scale(c, in.sky.light);
      }
      f->set(x, y, mix(c, in.sky.horizon, fog));
      (*depth)[static_cast<std::vector<double>::size_type>(y) * w + x] = perp;
    }
    clipBottom = std::min(clipBottom, std::max(0.0, top));
    if (clipBottom <= 0) {
      return;
    }
  }
}

void drawSprites(const RenderInput& in, FrameBuffer* f,
                 std::vector<double>* depth, double horizon, double focal) {
  const BillboardView view = {
      &in.cam, in.eyeHeight, in.sky.light,          in.sky.horizon,
      horizon, focal,        focal * in.pixelAspect};
  const std::vector<Prop>& props = in.map->props();
  for (std::vector<Prop>::size_type i = 0; i < props.size(); ++i) {
    const Sprite* s = in.map->sprite(props[i].sprite);
    if (s != nullptr) {
      drawBillboard(view, f, depth, *s, props[i].pos, 0);
    }
  }
  const Sprite* horse = in.map->sprite("horse");
  if (in.showHorse && horse != nullptr) {
    drawBillboard(view, f, depth, *horse, in.horse, 0);
  }
}

/** Ears, mane, neck and reins of the horse you are riding. */
void drawRidingOverlay(const RenderInput& in, FrameBuffer* f) {
  const double u = f->height() / 80.0;
  const double ux = u * in.pixelAspect;  // the same size, across
  const int w = f->width();
  const double cx = w / 2.0;
  const int baseY = static_cast<int>(f->height() - 26 * u);
  const Rgb coat = scale(Rgb(122, 74, 40), in.sky.light);
  const Rgb mane = scale(Rgb(34, 24, 18), in.sky.light);
  const Rgb ear = scale(Rgb(96, 58, 32), in.sky.light);
  const Rgb rein = scale(Rgb(44, 30, 20), in.sky.light);
  for (int y = baseY; y < f->height(); ++y) {
    const double k = (y - baseY) / u;
    const double half = (5 + k * 0.62) * ux;
    for (int x = static_cast<int>(cx - half); x <= static_cast<int>(cx + half);
         ++x) {
      const double edge = std::fabs(x - cx) / half;
      Rgb c = scale(coat, 1.08 - 0.45 * edge * edge);
      if (std::fabs(x - cx) < 2.2 * ux && k < 20) {
        c = mane;
      }
      f->set(x, y, c);
    }
  }
  for (int side = -1; side <= 1; side += 2) {
    const double earX = cx + side * 5 * ux;
    for (int k = 0; k < static_cast<int>(6 * u); ++k) {
      const double half = (6 * u - k) / 2.5 * in.pixelAspect;
      for (int x = static_cast<int>(earX - half);
           x <= static_cast<int>(earX + half); ++x) {
        f->set(x, static_cast<int>(baseY - 6 * u + k), ear);
      }
    }
    for (int k = 0; k < static_cast<int>(28 * u); ++k) {
      const double at = cx + side * (6 * ux + k * 1.9 * in.pixelAspect);
      for (int dx = 0; dx < static_cast<int>(std::ceil(in.pixelAspect)); ++dx) {
        f->set(static_cast<int>(at) + side * dx,
               static_cast<int>(baseY + 6 * u + k * 0.75), rein);
      }
    }
  }
}

}  // namespace

SkyState::SkyState()
    : top(38, 62, 128),
      horizon(244, 176, 112),
      light(1.0),
      sunAzimuth(kPi),
      sunElevation(0.35),
      sunVisible(true),
      moon(false),
      stars(0.0) {}

RenderInput::RenderInput(const WorldMap& world, const Camera& camera)
    : map(&world),
      cam(camera),
      eyeHeight(0.5),
      riding(false),
      showHorse(false),
      horse(0, 0),
      smoothing(1),
      pixelAspect(1.0) {}

namespace {

/** Draws the whole view at the frame's own size, one sample per pixel. */
void renderOnce(const RenderInput& in, FrameBuffer* frame,
                std::vector<double>* depth, int samples) {
  const int w = frame->width();
  const int h = frame->height();
  depth->assign(static_cast<std::vector<double>::size_type>(w) * h, kNoWall);
  const double horizon = h * kHorizonFraction;
  const double focal = w * 0.5 / in.pixelAspect;  // vertical
  drawSky(in, frame, horizon, samples);
  drawSunOrMoon(in, frame, horizon);
  drawMountains(in, frame, horizon);
  drawGround(in, frame, horizon, focal);
  for (int x = 0; x < w; ++x) {
    drawWallColumn(in, frame, depth, x, horizon, focal);
  }
  drawSprites(in, frame, depth, horizon, focal);
  if (in.riding) {
    drawRidingOverlay(in, frame);
  }
}

}  // namespace

void renderView(const RenderInput& in, FrameBuffer* frame,
                std::vector<double>* depth) {
  const int w = frame->width();
  const int h = frame->height();
  depth->assign(static_cast<std::vector<double>::size_type>(w) * h, kNoWall);
  if (w == 0 || h == 0) {
    return;
  }
  const int s = std::max(1, std::min(in.smoothing, kMaxSmoothing));
  supersample(s, frame, depth,
              [&in](FrameBuffer* f, std::vector<double>* d, int samples) {
                renderOnce(in, f, d, samples);
              });
}
