#include <gtest/gtest.h>

#include <sstream>
#include <string>

#include "Rgb.hpp"
#include "Sprite.hpp"
#include "WallTextures.hpp"
#include "WorldFiles.hpp"
#include "WorldMap.hpp"

namespace {

Sprite twoByTwo() {
  Sprite t;
  std::string why;
  parseSprite(
      "size 1.0 1.0\n"
      "A = 10 20 30\n"
      "B = base 0.5\n"
      "C = trim 1.0\n"
      "AB\n"
      "C.\n",
      &t, &why);
  return t;
}

BuildingDef shed() {
  BuildingDef b;
  b.letter = 'a';
  b.id = "shed";
  b.label = "HI";
  b.style = "planks";
  b.height = 1.3;
  b.base = Rgb(200, 100, 40);
  b.trim = Rgb(1, 2, 3);
  b.doorX = 99;
  b.doorY = 99;
  b.facing = 'S';
  return b;
}

}  // namespace

TEST(TextureTest, ParsesTints) {
  const Sprite t = twoByTwo();
  ASSERT_EQ(2u, t.tints.size());
  EXPECT_FALSE(t.tints.at('B').trim);
  EXPECT_DOUBLE_EQ(0.5, t.tints.at('B').scale);
  EXPECT_TRUE(t.tints.at('C').trim);
  Sprite bad;
  std::string why;
  EXPECT_FALSE(parseSprite("size 1 1\nB = base\nB\n", &bad, &why));
  EXPECT_NE(std::string::npos, why.find("base 0.8"));
  EXPECT_FALSE(parseSprite("size 1 1\nB = trim -1\nB\n", &bad, &why));
}

TEST(TextureTest, SamplesWrapAndTint) {
  const Sprite t = twoByTwo();
  const Rgb base(200, 100, 40);
  const Rgb trim(7, 8, 9);
  Rgb c;
  // Bottom row of the picture ("C.") sits at v = 0.
  ASSERT_TRUE(textureTexel(t, 0.25, 0.25, base, trim, &c));
  EXPECT_TRUE(c == trim);
  EXPECT_FALSE(textureTexel(t, 0.75, 0.25, base, trim, &c));  // '.'
  ASSERT_TRUE(textureTexel(t, 0.25, 0.75, base, trim, &c));
  EXPECT_TRUE(c == Rgb(10, 20, 30));
  ASSERT_TRUE(textureTexel(t, 0.75, 0.75, base, trim, &c));
  EXPECT_TRUE(c == Rgb(100, 50, 20));  // base at half brightness
  // Repeats every size in both directions, including negative positions.
  ASSERT_TRUE(textureTexel(t, 3.25, 5.75, base, trim, &c));
  EXPECT_TRUE(c == Rgb(10, 20, 30));
  ASSERT_TRUE(textureTexel(t, -0.75, -0.25, base, trim, &c));
  EXPECT_TRUE(c == Rgb(10, 20, 30));
  EXPECT_FALSE(textureTexel(Sprite(), 0.5, 0.5, base, trim, &c));
}

TEST(TextureTest, WallUsesTextureUnderDoorsAndWindows) {
  const Sprite t = twoByTwo();
  BuildingDef b = shed();
  bool glows = false;
  // A side wall is all texture.
  EXPECT_TRUE(wallTexel(b, 0.25, 0.75, false, false, &glows, &t) ==
              Rgb(10, 20, 30));
  // A see-through texture pixel falls back to the built-in look.
  EXPECT_FALSE(wallTexel(b, 0.75, 0.25, false, false, &glows, &t) ==
               Rgb(10, 20, 30));
  // Rock and fence use their texture too.
  EXPECT_TRUE(wallTexel(rockWall(), 0.25, 0.75, false, false, &glows, &t) ==
              Rgb(10, 20, 30));
  EXPECT_TRUE(wallTexel(fenceWall(), 0.25, 0.75, true, false, &glows, &t) ==
              Rgb(10, 20, 30));
  b.style = "mine";
  EXPECT_TRUE(wallTexel(b, 0.25, 0.75, false, false, &glows, &t) ==
              Rgb(10, 20, 30));
  EXPECT_EQ("rock", textureName("mine"));
  EXPECT_EQ("planks", textureName("planks"));
}

TEST(TextureTest, FontHasLettersDigitsAndBlanks) {
  // 'H': ink down both sides, bar across the middle.
  EXPECT_TRUE(fontInk('H', 0, 0));
  EXPECT_FALSE(fontInk('H', 1, 0));
  EXPECT_TRUE(fontInk('H', 1, 2));
  EXPECT_TRUE(fontInk('h', 1, 2));  // lower case is upper-cased
  EXPECT_TRUE(fontInk('7', 0, 0));
  EXPECT_FALSE(fontInk(' ', 1, 2));
  EXPECT_FALSE(fontInk('?', 1, 2));
  EXPECT_FALSE(fontInk('H', 3, 0));
  EXPECT_FALSE(fontInk('H', 0, 5));
  EXPECT_FALSE(fontInk('H', -1, 0));
}

TEST(TextureTest, SignSpellsTheLabel) {
  BuildingDef b = shed();
  b.signStart = 0;
  b.signLength = 4;
  bool glows = false;
  const Rgb ink = Rgb(52, 34, 24);
  // Count ink pixels across the sign band; a blank label has none.
  int inked = 0;
  for (double u = 0.01; u < 4; u += 0.01) {
    for (double v = b.height - 0.37; v < b.height - 0.13; v += 0.01) {
      inked += wallTexel(b, u, v, true, false, &glows) == ink ? 1 : 0;
    }
  }
  EXPECT_GT(inked, 50);
  b.label = "";
  int blank = 0;
  for (double u = 0.01; u < 4; u += 0.05) {
    blank +=
        wallTexel(b, u, b.height - 0.25, true, false, &glows) == ink ? 1 : 0;
  }
  EXPECT_EQ(0, blank);
  // North-facing signs are mirrored so they read left to right from outside.
  BuildingDef north = shed();
  north.signStart = 0;
  north.signLength = 4;
  north.facing = 'N';
  north.label = "L";  // not symmetric
  BuildingDef south = north;
  south.facing = 'S';
  for (double u = 0.01; u < 4; u += 0.02) {
    for (double v = b.height - 0.37; v < b.height - 0.13; v += 0.02) {
      EXPECT_TRUE(wallTexel(north, u, v, true, false, &glows) ==
                  wallTexel(south, 4 - u, v, true, false, &glows));
    }
  }
}

TEST(TextureTest, MapStoresAndCopiesTextures) {
  WorldMap a;
  a.addTexture("planks", twoByTwo());
  EXPECT_NE(nullptr, a.texture("planks"));
  EXPECT_EQ(nullptr, a.texture("adobe"));
  WorldMap b;
  b.copyTextures(a);
  EXPECT_NE(nullptr, b.texture("planks"));
}

TEST(TextureTest, ShippedTexturesLoadAndSignsAreMeasured) {
  std::ostringstream warn;
  const WorldMap map = loadWorld("data/world", warn);
  EXPECT_EQ("", warn.str());
  const char* names[] = {"planks",    "saloon", "adobe", "barn",   "church",
                         "rock",      "well",   "fence", "sand",   "street",
                         "boardwalk", "grass",  "salt",  "inside", "floor",
                         "ceiling",   "stairs"};
  for (const char* n : names) {
    EXPECT_NE(nullptr, map.texture(n)) << n;
  }
  const BuildingDef* hotel = map.buildingAt(4, 11);
  ASSERT_NE(nullptr, hotel);
  EXPECT_DOUBLE_EQ(4, hotel->signStart);
  EXPECT_DOUBLE_EQ(6, hotel->signLength);
  const BuildingDef* well = map.buildingAt(2, 17);
  ASSERT_NE(nullptr, well);
  EXPECT_DOUBLE_EQ(17, well->signStart);  // faces east: measured along y
  EXPECT_DOUBLE_EQ(1, well->signLength);
}

TEST(TextureTest, BrokenTextureFileWarns) {
  std::ostringstream warn;
  const WorldMap map = loadWorld("test/data/badtextures", warn);
  EXPECT_NE(std::string::npos, warn.str().find("textures/broken.txt skipped"));
  EXPECT_EQ(nullptr, map.texture("broken"));
}
