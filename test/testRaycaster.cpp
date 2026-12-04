#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <sstream>
#include <string>
#include <vector>

#include "Camera.hpp"
#include "FrameBuffer.hpp"
#include "Raycaster.hpp"
#include "Rgb.hpp"
#include "SkyModel.hpp"
#include "Sprite.hpp"
#include "WallTextures.hpp"
#include "WorldFiles.hpp"
#include "WorldMap.hpp"

namespace {

const double kPi = 3.14159265358979323846;

WorldMap mapFrom(const char* tiles) {
  WorldMap map;
  std::ostringstream warn;
  parseTownMap(tiles, &map);
  parseBuildings(
      "a shed \"SHED\" 1.2 planks 150,90,60 230,220,190 3,4 S shed\n", &map,
      warn);
  return map;
}

SkyState daySky() {
  SkyState s;
  s.sunVisible = false;
  s.stars = 0;
  return s;
}

int distance(const Rgb& a, const Rgb& b) {
  return std::abs(a.r - b.r) + std::abs(a.g - b.g) + std::abs(a.b - b.b);
}

}  // namespace

TEST(RaycasterTest, SkyAboveHorizon) {
  WorldMap map = mapFrom("......\n......\n..@...\n......\n");
  RenderInput in(map, Camera(2.5, 2.5, 0.0));
  in.sky = daySky();
  FrameBuffer fb(80, 40);
  std::vector<double> depth;
  renderView(in, &fb, &depth);
  EXPECT_TRUE(fb.get(0, 0) == in.sky.top);
  EXPECT_TRUE(fb.get(40, 0) == in.sky.top);
}

TEST(RaycasterTest, OpenDesertNoWall) {
  WorldMap map = mapFrom("......\n......\n..@...\n......\n");
  RenderInput in(map, Camera(2.5, 2.5, 0.0));
  in.sky = daySky();
  FrameBuffer fb(40, 20);
  std::vector<double> depth;
  renderView(in, &fb, &depth);
  ASSERT_EQ(40u * 20u, depth.size());
  for (double d : depth) {
    EXPECT_GT(d, 1e8);
  }
}

TEST(RaycasterTest, WallAhead) {
  // Shed facade on row 3; camera on row 5 looking north at it.
  WorldMap map = mapFrom(
      "........\n"
      "..aaaa..\n"
      "..aaaa..\n"
      "..aaaa..\n"
      "........\n"
      "...@....\n");
  RenderInput in(map, Camera(3.5, 5.5, -kPi / 2));
  in.sky = daySky();
  FrameBuffer fb(80, 40);
  std::vector<double> depth;
  renderView(in, &fb, &depth);
  const int horizonRow = static_cast<int>(40 * kHorizonFraction);
  EXPECT_NEAR(1.5, depth[horizonRow * 80 + 40], 0.05);
  EXPECT_FALSE(fb.get(40, horizonRow) == in.sky.horizon);
}

TEST(RaycasterTest, FogFarther) {
  const char near[] =
      "..........................\n"
      "aaaaaaaaaaaaaaaaaaaaaaaaaa\n"
      "..........................\n"
      "..........................\n"
      "...........@..............\n";
  const char far[] =
      "..........................\n"
      "aaaaaaaaaaaaaaaaaaaaaaaaaa\n"
      "..........................\n"
      "..........................\n"
      "..........................\n"
      "..........................\n"
      "..........................\n"
      "..........................\n"
      "..........................\n"
      "..........................\n"
      "..........................\n"
      "..........................\n"
      "..........................\n"
      "..........................\n"
      "..........................\n"
      "..........................\n"
      "..........................\n"
      "..........................\n"
      "..........................\n"
      "..........................\n"
      "...........@..............\n";
  WorldMap a = mapFrom(near);
  WorldMap b = mapFrom(far);
  FrameBuffer fa(80, 40);
  FrameBuffer fbuf(80, 40);
  std::vector<double> depth;
  RenderInput ina(a, Camera(a.start().x, a.start().y, -kPi / 2));
  RenderInput inb(b, Camera(b.start().x, b.start().y, -kPi / 2));
  ina.sky = daySky();
  inb.sky = daySky();
  renderView(ina, &fa, &depth);
  renderView(inb, &fbuf, &depth);
  const int row = static_cast<int>(40 * kHorizonFraction);
  EXPECT_LT(distance(fbuf.get(40, row), inb.sky.horizon),
            distance(fa.get(40, row), ina.sky.horizon));
}

TEST(RaycasterTest, DeterministicFrame) {
  WorldMap map = mapFrom("........\n..aaaa..\n........\n...@....\n");
  RenderInput in(map, Camera(3.5, 3.5, -1.0));
  FrameBuffer one(60, 30);
  FrameBuffer two(60, 30);
  std::vector<double> depth;
  renderView(in, &one, &depth);
  renderView(in, &two, &depth);
  for (int y = 0; y < 30; ++y) {
    for (int x = 0; x < 60; ++x) {
      ASSERT_TRUE(one.get(x, y) == two.get(x, y));
    }
  }
}

TEST(RaycasterTest, DarkerAtLowLight) {
  WorldMap map = mapFrom("......\n......\n..@...\n......\n");
  RenderInput in(map, Camera(2.5, 2.5, 0.0));
  in.sky = daySky();
  FrameBuffer bright(40, 20);
  FrameBuffer dark(40, 20);
  std::vector<double> depth;
  renderView(in, &bright, &depth);
  in.sky.light = 0.2;
  renderView(in, &dark, &depth);
  const Rgb b = bright.get(20, 19);
  const Rgb d = dark.get(20, 19);
  EXPECT_LT(d.r + d.g + d.b, b.r + b.g + b.b);
}

TEST(RaycasterTest, SunDrawnWhenFacingIt) {
  WorldMap map = mapFrom("......\n......\n..@...\n......\n");
  RenderInput in(map, Camera(2.5, 2.5, kPi));
  in.sky = SkyState();  // sunset: sun low in the west
  FrameBuffer fb(80, 40);
  std::vector<double> depth;
  renderView(in, &fb, &depth);
  bool sunPixel = false;
  for (int y = 0; y < 20; ++y) {
    for (int x = 30; x < 50; ++x) {
      sunPixel = sunPixel || fb.get(x, y) == kSunColour;
    }
  }
  EXPECT_TRUE(sunPixel);
}

namespace {

WorldMap mapWithPost(const char* tiles) {
  WorldMap map = mapFrom(tiles);
  Sprite post;
  std::string why;
  parseSprite("size 1.0 1.0\nR = 200 10 10\nRR\nRR\n", &post, &why);
  map.addSprite("post", post);
  std::ostringstream warn;
  parseProps("post 3.5 1.5 no\n", &map, warn);
  return map;
}

}  // namespace

TEST(RaycasterTest, SpriteVisible) {
  WorldMap map = mapWithPost("......\n......\n......\n......\n......\n");
  RenderInput in(map,
                 Camera(3.5, 4.5, -kPi / 2));  // 3 tiles south, facing north
  in.sky = daySky();
  FrameBuffer fb(80, 40);
  std::vector<double> depth;
  renderView(in, &fb, &depth);
  const int row = static_cast<int>(40 * kHorizonFraction) + 2;
  EXPECT_GT(fb.get(40, row).r, 150);
  EXPECT_LT(fb.get(40, row).g, 60);
}

TEST(RaycasterTest, SpriteHiddenBehindWall) {
  WorldMap map = mapWithPost(
      "......\n"
      "......\n"
      "..aaa.\n"
      "......\n"
      "......\n");
  RenderInput in(map, Camera(3.5, 4.5, -kPi / 2));
  in.sky = daySky();
  FrameBuffer fb(80, 40);
  std::vector<double> depth;
  renderView(in, &fb, &depth);
  const int row = static_cast<int>(40 * kHorizonFraction) + 2;
  EXPECT_FALSE(fb.get(40, row).r > 150 && fb.get(40, row).g < 60);
}

TEST(RaycasterTest, HorseDrawnWhenShown) {
  std::ostringstream warn;
  WorldMap map = loadWorld("data/world", warn);
  RenderInput in(map, Camera(50.5, 17.5, kPi));
  in.sky = daySky();
  in.showHorse = true;
  in.horse = Point2(48.0, 17.5);
  FrameBuffer with(80, 40);
  FrameBuffer without(80, 40);
  std::vector<double> depth;
  renderView(in, &with, &depth);
  in.showHorse = false;
  renderView(in, &without, &depth);
  int changed = 0;
  for (int y = 0; y < 40; ++y) {
    for (int x = 0; x < 80; ++x) {
      changed += with.get(x, y) == without.get(x, y) ? 0 : 1;
    }
  }
  EXPECT_GT(changed, 50);
}

TEST(RaycasterTest, RidingOverlayAtBottom) {
  WorldMap map = mapFrom("......\n......\n..@...\n......\n");
  RenderInput in(map, Camera(2.5, 2.5, 0.0));
  in.sky = daySky();
  FrameBuffer foot(80, 40);
  FrameBuffer riding(80, 40);
  std::vector<double> depth;
  renderView(in, &foot, &depth);
  in.riding = true;
  renderView(in, &riding, &depth);
  EXPECT_FALSE(foot.get(40, 39) == riding.get(40, 39));
  EXPECT_TRUE(foot.get(2, 2) == riding.get(2, 2));
}

TEST(RaycasterTest, NightHasStarsAndLitWindows) {
  std::ostringstream warn;
  WorldMap map = loadWorld("data/world", warn);
  // On Main Street facing the north row of buildings.
  RenderInput in(map, Camera(20.0, 18.0, -kPi * 0.70));
  SkyModel sky;
  in.sky = sky.sample(1 * 60);
  FrameBuffer fb(160, 80);
  std::vector<double> depth;
  renderView(in, &fb, &depth);
  int lamps = 0;
  int stars = 0;
  for (int y = 0; y < 80; ++y) {
    for (int x = 0; x < 160; ++x) {
      const Rgb c = fb.get(x, y);
      lamps += (c.r > 200 && c.g > 150 && c.b < 160) ? 1 : 0;
      stars += (y < 20 && c.r > 150 && c.g > 150 && c.b > 150) ? 1 : 0;
    }
  }
  EXPECT_GT(lamps, 5);
  EXPECT_GT(stars, 0);
}

TEST(WallTexturesTest, DoorAndWindowOnFacade) {
  BuildingDef b;
  b.letter = 'a';
  b.id = "shed";
  b.style = "planks";
  b.height = 1.5;
  b.base = Rgb(150, 90, 60);
  b.trim = Rgb(230, 220, 190);
  b.doorX = 3;
  b.doorY = 4;
  b.facing = 'S';
  bool glows = false;
  const Rgb door = wallTexel(b, 3.5, 0.3, true, false, &glows);
  const Rgb plank = wallTexel(b, 2.05, 0.3, true, false, &glows);
  EXPECT_FALSE(door == plank);
  const Rgb dayWindow = wallTexel(b, 2.5, 0.6, true, false, &glows);
  EXPECT_FALSE(glows);
  wallTexel(b, 2.5, 0.6, true, true, &glows);
  (void)dayWindow;
  // At night at least some windows glow.
  bool anyGlow = false;
  for (int cell = 0; cell < 12; ++cell) {
    wallTexel(b, cell + 0.5, 0.6, true, true, &glows);
    anyGlow = anyGlow || glows;
  }
  EXPECT_TRUE(anyGlow);
}

namespace {

BuildingDef tallShed(double height, bool balcony) {
  BuildingDef b;
  b.letter = 'a';
  b.id = "shed";
  b.style = "planks";
  b.height = height;
  b.base = Rgb(150, 90, 60);
  b.trim = Rgb(230, 220, 190);
  b.doorX = 99;  // door far away so it doesn't cover the test cell
  b.doorY = 99;
  b.facing = 'S';
  b.balcony = balcony;
  return b;
}

const Rgb kGlassColour(34, 44, 66);

}  // namespace

TEST(WallTexturesTest, WindowsOnEveryStorey) {
  bool glows = false;
  const BuildingDef three = tallShed(2.7, false);
  for (int storey = 0; storey < 3; ++storey) {
    const double mid = 0.38 + kStoreyHeight * storey + 0.2;
    EXPECT_TRUE(wallTexel(three, 2.5, mid, true, false, &glows) == kGlassColour)
        << "storey " << storey;
  }
  const BuildingDef two = tallShed(2.0, false);
  const double thirdMid = 0.38 + kStoreyHeight * 2 + 0.2;
  EXPECT_FALSE(wallTexel(two, 2.5, thirdMid, true, false, &glows) ==
               kGlassColour);
}

TEST(WallTexturesTest, StoreysAndBalconyHeights) {
  EXPECT_EQ(1, storeyCount(tallShed(1.3, false)));
  EXPECT_EQ(2, storeyCount(tallShed(2.0, true)));
  EXPECT_EQ(3, storeyCount(tallShed(2.7, false)));
  BuildingDef mine = tallShed(2.7, false);
  mine.style = "mine";
  EXPECT_EQ(1, storeyCount(mine));
  EXPECT_NEAR(0.88, balconyFloor(1), 1e-9);
  EXPECT_NEAR(1.58, balconyFloor(2), 1e-9);
}

TEST(WallTexturesTest, RailingHasPostsTopRailAndGaps) {
  Rgb c;
  EXPECT_TRUE(railTexel(0.01, 0.1, &c));  // a post
  EXPECT_TRUE(c == kRailColour);
  EXPECT_TRUE(railTexel(0.5, kRailHeight - 0.02, &c));   // top rail
  EXPECT_FALSE(railTexel(0.1, 0.1, &c));                 // gap between posts
  EXPECT_FALSE(railTexel(0.05, kRailHeight + 0.1, &c));  // above the railing
  EXPECT_FALSE(railTexel(0.05, -0.1, &c));
}

TEST(WallTexturesTest, InsideStyles) {
  BuildingDef b = tallShed(kRoomHeight, false);
  bool glows = false;
  b.style = "inside";
  // Front wall (facade) has windows on even cells: bright by day, dark at
  // night.
  const Rgb day = wallTexel(b, 2.5, 0.6, true, false, &glows);
  EXPECT_TRUE(glows);
  const Rgb night = wallTexel(b, 2.5, 0.6, true, true, &glows);
  EXPECT_FALSE(glows);
  EXPECT_GT(day.r, night.r);
  EXPECT_FALSE(wallTexel(b, 3.5, 0.6, true, false, &glows) == day);  // odd cell
  EXPECT_FALSE(wallTexel(b, 2.5, 0.6, false, false, &glows) ==
               day);                              // side wall
  wallTexel(b, 2.5, 0.2, false, false, &glows);   // wainscot
  wallTexel(b, 2.5, 0.02, false, false, &glows);  // skirting
  b.style = "inside_door";
  const Rgb door = wallTexel(b, 2.5, 0.4, false, false, &glows);
  EXPECT_FALSE(door == wallTexel(b, 2.05, 0.4, false, false, &glows));
  wallTexel(b, 2.68, 0.42, false, false, &glows);  // knob
  wallTexel(b, 2.5, 0.95, false, false, &glows);   // wall above the door
  // With a texture, inside walls and the wall around the door use it.
  Sprite plain;
  std::string why;
  ASSERT_TRUE(parseSprite("size 1 1\nA = 9 9 9\nA\n", &plain, &why));
  EXPECT_TRUE(wallTexel(b, 2.5, 0.95, false, false, &glows, &plain) ==
              Rgb(9, 9, 9));
  b.style = "inside";
  EXPECT_TRUE(wallTexel(b, 3.5, 0.2, false, false, &glows, &plain) ==
              Rgb(9, 9, 9));
}

TEST(WallTexturesTest, EveryStyleProducesColour) {
  const char* styles[] = {"planks", "adobe", "barn", "church", "saloon",
                          "mine",   "well",  "rock", "fence",  "unknown"};
  for (const char* style : styles) {
    BuildingDef b;
    b.letter = 'a';
    b.style = style;
    b.height = 1.5;
    b.base = Rgb(120, 100, 80);
    b.trim = Rgb(200, 190, 170);
    b.doorX = 0;
    b.doorY = 0;
    b.facing = 'E';
    bool glows = false;
    for (double v = 0.05; v < 1.5; v += 0.1) {
      wallTexel(b, 0.5, v, true, true, &glows);
      wallTexel(b, 3.5, v, false, false, &glows);
    }
  }
  SUCCEED();
}

TEST(RaycasterTest, PorchRoofOverheadAndRailingAhead) {
  WorldMap map = mapFrom("..........\n..........\n..........\n");
  const Overhang roof = {0.88, 0.06, false};
  const Overhang balcony = {0.88, 0.06, true};
  map.addOverhang(2, 1, roof);  // over the viewer and on ahead
  map.addOverhang(3, 1, roof);
  map.addOverhang(4, 1, roof);
  map.addOverhang(5, 1, balcony);
  map.addOverhang(6, 1, balcony);
  RenderInput in(map, Camera(2.5, 1.5, 0.0));
  in.sky = daySky();
  FrameBuffer fb(80, 40);
  std::vector<double> depth;
  renderView(in, &fb, &depth);
  EXPECT_FALSE(fb.get(40, 0) == in.sky.top);  // under the porch roof
  EXPECT_LT(depth[40], 1.0);

  // Standing outside, the porch edge and underside ahead hide the sky.
  RenderInput out(map, Camera(0.5, 1.5, 0.0));
  out.sky = daySky();
  renderView(out, &fb, &depth);
  bool slabSeen = false;
  for (int y = 0; y < 17; ++y) {
    const double d = depth[static_cast<std::size_t>(y) * 80 + 40];
    slabSeen = slabSeen || (d > 1.4 && d < 3.6);
  }
  EXPECT_TRUE(slabSeen);
  EXPECT_TRUE(fb.get(40, 0) == out.sky.top);  // open sky above
}

TEST(RaycasterTest, EyeAboveSlabSeesItsTop) {
  WorldMap map = mapFrom("..........\n..........\n..........\n");
  const Overhang low = {0.2, 0.06, false};
  map.addOverhang(4, 1, low);
  RenderInput in(map, Camera(2.5, 1.5, 0.0));
  in.sky = daySky();
  FrameBuffer fb(80, 40);
  std::vector<double> depth;
  renderView(in, &fb, &depth);
  bool seen = false;
  for (int y = 20; y < 40; ++y) {
    const double d = depth[static_cast<std::size_t>(y) * 80 + 40];
    seen = seen || (d > 1.4 && d < 2.6);
  }
  EXPECT_TRUE(seen);
}

TEST(RaycasterTest, SmoothingBlendsEdgesAndKeepsTexturesSharp) {
  WorldMap map = mapFrom("......\n......\n..@...\n....a.\n");
  RenderInput sharp(map, Camera(1.2, 2.2, 0.4));
  sharp.sky = daySky();
  FrameBuffer big(80, 40);
  std::vector<double> bigDepth;
  renderView(sharp, &big, &bigDepth);

  RenderInput smooth = sharp;
  smooth.smoothing = 2;
  FrameBuffer small(40, 20);
  std::vector<double> depth;
  renderView(smooth, &small, &depth);
  ASSERT_EQ(800u, depth.size());
  int blended = 0;
  int crisp = 0;
  for (int y = 0; y < 20; ++y) {
    for (int x = 0; x < 40; ++x) {
      int r = 0;
      double nearest = 1e18;
      double farthest = 0;
      for (int k = 0; k < 4; ++k) {
        r += big.get(2 * x + k % 2, 2 * y + k / 2).r;
        const double d = bigDepth[(2 * y + k / 2) * 80 + 2 * x + k % 2];
        nearest = std::min(nearest, d);
        farthest = std::max(farthest, d);
      }
      EXPECT_DOUBLE_EQ(nearest, depth[y * 40 + x]);
      const bool open = farthest >= 1e9;
      const bool edge =
          open ? nearest < 1e9 : farthest - nearest > 0.08 * nearest + 0.02;
      if (edge) {
        EXPECT_EQ((r + 2) / 4, small.get(x, y).r) << x << "," << y;
        ++blended;
      } else {
        EXPECT_TRUE(small.get(x, y) == big.get(2 * x + 1, 2 * y + 1))
            << x << "," << y;
        crisp += nearest < 1e9 ? 1 : 0;
      }
    }
  }
  EXPECT_GT(blended, 0);  // silhouette pixels are blended
  EXPECT_GT(crisp, 0);    // wall texture inside stays one sharp sample
}

TEST(RaycasterTest, SmoothingIsClamped) {
  WorldMap map = mapFrom("......\n......\n..@...\n....a.\n");
  RenderInput in(map, Camera(1.2, 2.2, 0.4));
  in.sky = daySky();
  FrameBuffer a(30, 16);
  FrameBuffer b(30, 16);
  std::vector<double> depth;
  in.smoothing = 0;
  renderView(in, &a, &depth);
  in.smoothing = 1;
  renderView(in, &b, &depth);
  EXPECT_TRUE(a.get(15, 8) == b.get(15, 8));
  in.smoothing = 99;
  renderView(in, &a, &depth);
  in.smoothing = kMaxSmoothing;
  renderView(in, &b, &depth);
  for (int y = 0; y < 16; ++y) {
    for (int x = 0; x < 30; ++x) {
      EXPECT_TRUE(a.get(x, y) == b.get(x, y));
    }
  }
}

TEST(RaycasterTest, SmoothedStarsStayBright) {
  WorldMap map = mapFrom("......\n......\n..@...\n......\n");
  RenderInput in(map, Camera(2.5, 2.5, 0.0));
  in.sky = daySky();
  in.sky.top = Rgb(0, 0, 0);
  in.sky.horizon = Rgb(0, 0, 0);
  in.sky.stars = 1.0;
  in.smoothing = 2;
  FrameBuffer fb(120, 60);
  std::vector<double> depth;
  renderView(in, &fb, &depth);
  int brightest = 0;
  for (int y = 0; y < 20; ++y) {
    for (int x = 0; x < 120; ++x) {
      brightest = std::max(brightest, static_cast<int>(fb.get(x, y).r));
    }
  }
  EXPECT_GT(brightest, 200);  // a whole output pixel, not a faint quarter
}

TEST(RaycasterTest, TallPixelsKeepTheSameShape) {
  // A frame twice as wide with pixels twice as tall shows the same scene:
  // each square-pixel column matches every other tall-pixel column.
  WorldMap map = mapFrom("......\n......\n..@...\n....a.\n");
  RenderInput square(map, Camera(1.2, 2.2, 0.4));
  square.sky = daySky();
  FrameBuffer a(40, 30);
  std::vector<double> depthA;
  renderView(square, &a, &depthA);
  RenderInput tall = square;
  tall.pixelAspect = 2.0;
  FrameBuffer b(80, 30);
  std::vector<double> depthB;
  renderView(tall, &b, &depthB);
  int same = 0;
  for (int y = 0; y < 30; ++y) {
    for (int x = 0; x < 40; ++x) {
      same += distance(a.get(x, y), b.get(2 * x, y)) < 30 ? 1 : 0;
    }
  }
  EXPECT_GT(same, 1100);  // nearly all of 1200
}

TEST(RaycasterTest, TallPixelsSunAndRiding) {
  WorldMap map = mapFrom("......\n......\n..@...\n......\n");
  RenderInput in(map, Camera(2.5, 2.5, kPi));
  in.sky = SkyState();  // sun low in the west, which we face
  in.riding = true;
  in.pixelAspect = 2.0;
  FrameBuffer fb(160, 40);
  std::vector<double> depth;
  renderView(in, &fb, &depth);
  bool sun = false;
  for (int y = 0; y < 17; ++y) {
    for (int x = 0; x < 160; ++x) {
      sun = sun || fb.get(x, y) == kSunColour;
    }
  }
  EXPECT_TRUE(sun);
  EXPECT_FALSE(fb.get(80, 39) == in.sky.horizon);  // the horse's neck
}
