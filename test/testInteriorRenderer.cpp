#include <gtest/gtest.h>

#include <cmath>
#include <sstream>
#include <string>
#include <vector>

#include "Camera.hpp"
#include "FrameBuffer.hpp"
#include "Interior.hpp"
#include "InteriorRenderer.hpp"
#include "RenderUtil.hpp"
#include "Sprite.hpp"
#include "WallTextures.hpp"
#include "WorldFiles.hpp"
#include "WorldMap.hpp"

static const char kHall[] =
    "floor\n"
    "##########\n"
    "#..>>>...#\n"
    "#........#\n"
    "#........#\n"
    "####D#####\n"
    "floor\n"
    "##########\n"
    "#........#\n"
    "#.....oo.#\n"
    "#.....oo.#\n"
    "##########\n";

namespace {

const double kPi = 3.14159265358979323846;
const int kW = 80;
const int kH = 40;

BuildingDef shed(const std::string& style) {
  BuildingDef b;
  b.letter = 'a';
  b.id = "shed";
  b.style = style;
  b.height = 2.0;
  b.base = Rgb(150, 90, 60);
  b.trim = Rgb(230, 220, 190);
  b.doorX = 0;
  b.doorY = 0;
  b.facing = 'S';
  return b;
}

Interior build(const std::string& text, const std::string& style = "planks",
               const WorldMap& town = WorldMap()) {
  Interior in;
  std::ostringstream warn;
  EXPECT_TRUE(parseInterior(text, shed(style), town, "t.txt", &in, warn));
  return in;
}

// A long room with stairs climbing east, a landing, and a hole upstairs.

double depthAt(const std::vector<double>& depth, int x, int y) {
  return depth[static_cast<std::size_t>(y) * kW + x];
}

}  // namespace

TEST(InteriorRendererTest, WallsFloorAndCeilingAreDrawn) {
  const Interior in = build(kHall);
  InteriorView v(in, Camera(1.5, 3.5, 0.0));  // facing east down the room
  FrameBuffer fb(kW, kH);
  std::vector<double> depth;
  renderInterior(v, &fb, &depth);
  ASSERT_EQ(static_cast<std::size_t>(kW * kH), depth.size());
  // Far east wall across the middle, about 7.3 tiles away.
  EXPECT_NEAR(7.3, depthAt(depth, kW / 2, kH * 43 / 100), 0.3);
  // Ceiling at the top and floor at the bottom are nearer and drawn.
  EXPECT_LT(depthAt(depth, kW / 2, 0), 3.0);
  EXPECT_LT(depthAt(depth, kW / 2, kH - 1), 3.0);
  EXPECT_FALSE(fb.get(kW / 2, 0) == v.sky.horizon);
}

TEST(InteriorRendererTest, StairsRiseInFrontOfYou) {
  const Interior in = build(kHall);
  // Standing west of the stairs, looking east up them.
  InteriorView v(in, Camera(1.5, 1.5, 0.0));
  FrameBuffer fb(kW, kH);
  std::vector<double> depth;
  renderInterior(v, &fb, &depth);
  // Just below the horizon the stairs come up to meet the view, much nearer
  // than the far wall would be.
  const int row = kH * 43 / 100 + 2;
  EXPECT_LT(depthAt(depth, kW / 2, row), 4.5);
}

TEST(InteriorRendererTest, LookDownThroughAHole) {
  const Interior in = build(kHall);
  // Upstairs, facing east toward the hole at x 6-7.
  InteriorView v(in, Camera(4.5, 2.5, 0.0));
  v.eyeZ = 1.5;
  FrameBuffer fb(kW, kH);
  std::vector<double> depth;
  renderInterior(v, &fb, &depth);
  // Over the hole you see the floor below: farther than an upstairs floor
  // at the same screen row would be.
  // (Scan a few columns: some line up with a railing baluster.)
  bool deeper = false;
  bool rail = false;
  for (int x = kW / 2 - 4; x <= kW / 2 + 4; ++x) {
    for (int y = kH / 2; y < kH; ++y) {
      const double d = depthAt(depth, x, y);
      const double flat = 0.5 * (kW * 0.5) / (y + 0.5 - kH * 0.43);
      deeper = deeper || d > flat * 1.5;
      rail =
          rail || std::fabs(d - 1.5) < 0.1;  // the railing at the hole's edge
    }
  }
  EXPECT_TRUE(deeper);
  EXPECT_TRUE(rail);
}

TEST(InteriorRendererTest, NoRailingAtTheTopOfTheStairs) {
  const Interior in = build(kHall);
  // Upstairs on the landing (x 6), looking west over the stairwell.
  InteriorView v(in, Camera(6.5, 1.5, kPi));
  v.eyeZ = 1.5;
  FrameBuffer fb(kW, kH);
  std::vector<double> depth;
  renderInterior(v, &fb, &depth);
  bool edge = false;
  for (int y = 0; y < kH; ++y) {
    edge = edge || std::fabs(depthAt(depth, kW / 2, y) - 0.5) < 0.02;
  }
  EXPECT_FALSE(edge);  // nothing stands at the top step
}

TEST(InteriorRendererTest, TexturesDoorsWindowsAndNight) {
  WorldMap look;
  Sprite plain;
  std::string why;
  ASSERT_TRUE(parseSprite("size 1 1\nA = 200 10 10\nA\n", &plain, &why));
  look.addTexture("floor", plain);
  look.addTexture("inside", plain);
  look.addTexture("ceiling", plain);
  look.addTexture("stairs", plain);
  const Interior in = build(kHall);
  InteriorView v(in, Camera(4.5, 2.5, kPi * 0.5));  // facing south, the door
  v.look = &look;
  v.sky.light = 1.0;
  FrameBuffer day(kW, kH);
  std::vector<double> depth;
  renderInterior(v, &day, &depth);
  EXPECT_NEAR(200, day.get(2, kH - 1).r, 10);  // textured floor (a little haze)
  EXPECT_LT(day.get(2, kH - 1).g, 40);
  v.night = true;
  v.smoothing = 2;
  FrameBuffer night(kW, kH);
  renderInterior(v, &night, &depth);
  EXPECT_EQ(static_cast<std::size_t>(kW * kH), depth.size());
}

TEST(InteriorRendererTest, PropsStandOnTheirFloor) {
  WorldMap town;
  Sprite barrel;
  std::string why;
  ASSERT_TRUE(parseSprite("size 0.6 0.6\nB = 0 0 255\nB\n", &barrel, &why));
  town.addSprite("barrel", barrel);
  std::string text = kHall;
  text += "prop barrel 3.5 3.5 yes\n";  // upstairs
  const Interior in = build(text, "planks", town);
  InteriorView v(in, Camera(1.5, 3.5, 0.0));
  v.eyeZ = 1.5;
  v.sky.light = 1.0;
  FrameBuffer fb(kW, kH);
  std::vector<double> depth;
  renderInterior(v, &fb, &depth);
  bool blue = false;
  for (int y = 0; y < kH; ++y) {
    blue = blue || fb.get(kW / 2, y).b > 200;
  }
  EXPECT_TRUE(blue);
}

TEST(InteriorRendererTest, MineWellAndEmpty) {
  const Interior mine = build("####\n#..#\n#D##\n", "mine");
  InteriorView v(mine, Camera(1.5, 1.5, 0.0));
  FrameBuffer fb(kW, kH);
  std::vector<double> depth;
  renderInterior(v, &fb, &depth);
  EXPECT_LT(depthAt(depth, kW / 2, kH / 2), 2.0);
  const Interior well = build("####\n#..#\n#D##\n", "well");
  InteriorView w(well, Camera(1.5, 1.5, 0.0));
  renderInterior(w, &fb, &depth);
  const Interior none;
  InteriorView e(none, Camera(1.5, 1.5, 0.0));
  renderInterior(e, &fb, &depth);
  EXPECT_TRUE(fb.get(0, 0) == e.sky.horizon);
  FrameBuffer empty(0, 0);
  renderInterior(e, &empty, &depth);
  EXPECT_TRUE(depth.empty());
}

TEST(InteriorRendererTest, WallTopSeenThroughAHole) {
  // A wall on the ground floor under a hole upstairs shows its top.
  const Interior in = build(
      "floor\n######\n#....#\n#..#.#\n#....#\n##D###\n"
      "floor\n######\n#....#\n#..o.#\n#....#\n######\n");
  InteriorView v(in, Camera(1.5, 2.5, 0.0));
  v.eyeZ = 1.5;
  FrameBuffer fb(kW, kH);
  std::vector<double> depth;
  renderInterior(v, &fb, &depth);
  bool top = false;
  for (int y = kH / 2; y < kH; ++y) {
    const double d = depthAt(depth, kW / 2, y);
    top = top || (d > 1.4 && d < 2.6);
  }
  EXPECT_TRUE(top);
}

TEST(InteriorRendererTest, TallPixelsMatchSquarePixels) {
  const Interior in = build(kHall);
  InteriorView square(in, Camera(1.5, 3.5, 0.0));
  FrameBuffer a(kW, kH);
  std::vector<double> depthA;
  renderInterior(square, &a, &depthA);
  InteriorView tall = square;
  tall.pixelAspect = 2.0;
  FrameBuffer b(kW * 2, kH);
  std::vector<double> depthB;
  renderInterior(tall, &b, &depthB);
  int same = 0;
  for (int y = 0; y < kH; ++y) {
    for (int x = 0; x < kW; ++x) {
      same +=
          std::fabs(depthA[static_cast<std::size_t>(y) * kW + x] -
                    depthB[static_cast<std::size_t>(y) * kW * 2 + 2 * x]) < 0.2
              ? 1
              : 0;
    }
  }
  EXPECT_GT(same, kW * kH * 9 / 10);
}
