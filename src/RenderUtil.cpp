#include "RenderUtil.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <vector>

#include "Camera.hpp"
#include "FrameBuffer.hpp"
#include "Rgb.hpp"
#include "Sprite.hpp"

namespace {

const double kFogDistance = 34.0;
const double kFogMax = 0.75;

/**
 * True when samples nearest..farthest away belong to different surfaces:
 * something solid against open sky or ground, or one surface in front of
 * another (more than about 8% apart).
 */
bool isEdge(double nearest, double farthest) {
  if (farthest >= kNoWall) {
    return nearest < kNoWall;
  }
  return farthest - nearest > 0.08 * nearest + 0.02;
}

std::vector<double>::size_type cellIndex(int x, int y, int width) {
  return static_cast<std::vector<double>::size_type>(y) * width + x;
}

}  // namespace

double fogAmount(double dist) {
  return std::pow(std::min(1.0, dist / kFogDistance), 1.1) * kFogMax;
}

bool facesToward(char facing, int side, double rdx, double rdy) {
  switch (facing) {
    case 'S':
      return side == 1 && rdy < 0;
    case 'N':
      return side == 1 && rdy > 0;
    case 'E':
      return side == 0 && rdx < 0;
    default:
      return side == 0 && rdx > 0;
  }
}

void plot(FrameBuffer* f, std::vector<double>* depth, int x, int y, double dist,
          const Rgb& c) {
  const std::vector<double>::size_type at = cellIndex(x, y, f->width());
  if ((*depth)[at] > dist) {
    f->set(x, y, c);
    (*depth)[at] = dist;
  }
}

void drawBillboard(const BillboardView& view, FrameBuffer* f,
                   std::vector<double>* depth, const Sprite& sprite,
                   const Point2& at, double z) {
  const Camera& cam = *view.cam;
  const double sx = at.x - cam.x();
  const double sy = at.y - cam.y();
  const double inv =
      1.0 / (cam.planeX() * cam.dirY() - cam.dirX() * cam.planeY());
  const double tx = inv * (cam.dirY() * sx - cam.dirX() * sy);
  const double ty = inv * (-cam.planeY() * sx + cam.planeX() * sy);
  if (ty <= 0.1 || sprite.columns() == 0) {
    return;
  }
  const int w = f->width();
  const double scaleBy = view.focal / ty;
  const double sw = sprite.width * view.focalX / ty;
  const double sh = sprite.height * scaleBy;
  const double bottom = view.horizon + (view.eye - z) * scaleBy;
  const double top = bottom - sh;
  const double left = w / 2.0 * (1 + tx / ty) - sw / 2;
  const double fog = fogAmount(ty);
  const int x0 = std::max(0, static_cast<int>(std::floor(left)));
  const int x1 = std::min(w, static_cast<int>(std::ceil(left + sw)));
  const int y0 = std::max(0, static_cast<int>(std::floor(top)));
  const int y1 = std::min(f->height(), static_cast<int>(std::ceil(bottom)));
  for (int x = x0; x < x1; ++x) {
    const int col = static_cast<int>((x + 0.5 - left) / sw * sprite.columns());
    for (int y = y0; y < y1; ++y) {
      const int row =
          static_cast<int>((y + 0.5 - top) / sh * sprite.rowCount());
      Rgb c;
      if (sprite.pixel(col, row, &c)) {
        plot(f, depth, x, y, ty, mix(scale(c, view.light), view.haze, fog));
      }
    }
  }
}

void supersample(
    int samples, FrameBuffer* frame, std::vector<double>* depth,
    const std::function<void(FrameBuffer*, std::vector<double>*, int)>& draw) {
  const int w = frame->width();
  const int h = frame->height();
  if (samples <= 1) {
    draw(frame, depth, 1);
    return;
  }
  const int s = samples;
  FrameBuffer big(w * s, h * s);
  std::vector<double> bigDepth;
  draw(&big, &bigDepth, s);
  depth->assign(static_cast<std::vector<double>::size_type>(w) * h, kNoWall);
  const int n = s * s;
  for (int y = 0; y < h; ++y) {
    for (int x = 0; x < w; ++x) {
      int r = 0;
      int g = 0;
      int b = 0;
      double nearest = kNoWall;
      double farthest = 0;
      for (int dy = 0; dy < s; ++dy) {
        for (int dx = 0; dx < s; ++dx) {
          const Rgb c = big.get(x * s + dx, y * s + dy);
          r += c.r;
          g += c.g;
          b += c.b;
          const double d = bigDepth[cellIndex(x * s + dx, y * s + dy, w * s)];
          nearest = std::min(nearest, d);
          farthest = std::max(farthest, d);
        }
      }
      if (isEdge(nearest, farthest)) {
        frame->set(x, y,
                   Rgb((r + n / 2) / n, (g + n / 2) / n, (b + n / 2) / n));
      } else {
        frame->set(x, y, big.get(x * s + s / 2, y * s + s / 2));
      }
      (*depth)[cellIndex(x, y, w)] = nearest;
    }
  }
}
