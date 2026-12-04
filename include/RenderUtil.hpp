/**
 * @file RenderUtil.hpp
 * @brief Pieces shared by the outdoor and indoor renderers: haze, the
 * per-pixel depth test, standing sprites and edge smoothing.
 */
#ifndef RENDERUTIL_HPP_INCLUDED
#define RENDERUTIL_HPP_INCLUDED

#include <functional>
#include <vector>

#include "Camera.hpp"
#include "FrameBuffer.hpp"
#include "Rgb.hpp"
#include "Sprite.hpp"
#include "WorldMap.hpp"

/** @brief Depth stored where nothing solid was drawn (sky, open ground). */
const double kNoWall = 1e9;

/** @brief How much distance haze to mix in at this distance (0 to 0.75). */
double fogAmount(double dist);

/** @brief Sets pixel (x, y) to c if nothing nearer than dist is there yet. */
void plot(FrameBuffer* f, std::vector<double>* depth, int x, int y, double dist,
          const Rgb& c);

/**
 * @brief True if a ray (rdx, rdy) that crossed a grid line on `side`
 * (0 = a vertical line, 1 = a horizontal line) sees the face of a tile that
 * looks toward `facing` ('N', 'S', 'E' or 'W').
 */
bool facesToward(char facing, int side, double rdx, double rdy);

/** @brief How a standing sprite is lit and where the eye is. */
struct BillboardView {
  const Camera* cam;  ///< The eye (not owned).
  double eye;         ///< Eye height above the ground, in tiles.
  double light;       ///< 1 = daylight; colours are scaled by this.
  Rgb haze;           ///< Distance haze colour.
  double horizon;     ///< Horizon row.
  double focal;       ///< Vertical focal length in pixels.
  double focalX;      ///< Horizontal focal length (differs for tall pixels).
};

/**
 * @brief Draws a sprite standing at `at` with its feet at height z, hidden
 * behind anything nearer (depth test), and records its depth.
 */
void drawBillboard(const BillboardView& view, FrameBuffer* f,
                   std::vector<double>* depth, const Sprite& sprite,
                   const Point2& at, double z);

/**
 * @brief Renders smoothed: draw() paints a frame `samples` times bigger
 * (and is told the factor); blocks on a depth edge are averaged, the rest
 * keep one sharp sample. samples 1 draws straight into frame.
 */
void supersample(
    int samples, FrameBuffer* frame, std::vector<double>* depth,
    const std::function<void(FrameBuffer*, std::vector<double>*, int)>& draw);

#endif  // RENDERUTIL_HPP_INCLUDED
