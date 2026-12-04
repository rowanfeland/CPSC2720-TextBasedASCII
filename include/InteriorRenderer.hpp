/**
 * @file InteriorRenderer.hpp
 * @brief Draws the first-person view inside a building: every floor, the
 * stairs between them, holes, railings and props, in one 3D space.
 */
#ifndef INTERIORRENDERER_HPP_INCLUDED
#define INTERIORRENDERER_HPP_INCLUDED

#include <vector>

#include "Camera.hpp"
#include "FrameBuffer.hpp"
#include "Interior.hpp"
#include "SkyState.hpp"
#include "WorldMap.hpp"

/** @brief What to draw indoors and from where. */
struct InteriorView {
  const Interior* interior;  ///< The building's floors (not owned).
  const WorldMap* look;      ///< Textures (nullptr = built-in colours).
  Camera cam;                ///< Eye position and facing.
  double eyeZ;               ///< Eye height above the ground floor, in tiles.
  SkyState sky;              ///< light = lamp level, horizon = gloom colour.
  bool night;                ///< Windows show night outside.
  int smoothing;             ///< 1 = sharp, 2 = smoothed edges (as outdoors).
  double pixelAspect;        ///< Pixel height / width (2 for quadrant cells).

  /** @brief Standing on the ground floor, by day, no textures. */
  InteriorView(const Interior& in, const Camera& camera);
};

/**
 * @brief Draws the view. Pure: the same input always gives the same pixels.
 * @param depth Resized to width x height; distance per pixel.
 */
void renderInterior(const InteriorView& v, FrameBuffer* frame,
                    std::vector<double>* depth);

#endif  // INTERIORRENDERER_HPP_INCLUDED
