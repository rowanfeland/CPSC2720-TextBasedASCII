#include <gtest/gtest.h>

#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "Geometry.hpp"
#include "Interior.hpp"
#include "Sprite.hpp"
#include "WallTextures.hpp"
#include "WorldFiles.hpp"
#include "WorldMap.hpp"

namespace {

const double kPi = 3.14159265358979323846;

BuildingDef building(char facing, double height, const std::string& style) {
  BuildingDef b;
  b.letter = 'a';
  b.id = "shed";
  b.label = "SHED";
  b.style = style;
  b.roomId = "shed";
  b.height = height;
  b.base = Rgb(150, 90, 60);
  b.trim = Rgb(230, 220, 190);
  b.doorX = 2;
  b.doorY = 4;
  b.facing = facing;
  return b;
}

std::vector<std::string> floorRows(const std::string& text, int floor) {
  std::vector<std::string> rows;
  std::istringstream in(text);
  std::string line;
  int at = -1;
  while (std::getline(in, line)) {
    if (line == "floor") {
      ++at;
    } else if (at == floor) {
      rows.push_back(line);
    }
  }
  return rows;
}

int count(const std::vector<std::string>& rows, char c) {
  int n = 0;
  for (const std::string& r : rows) {
    for (char ch : r) {
      n += ch == c ? 1 : 0;
    }
  }
  return n;
}

}  // namespace

TEST(InteriorTest, DefaultBoxIsTwiceTheFootprint) {
  const std::string text =
      defaultInteriorText(building('S', 1.3, "planks"), Rect(1, 1, 4, 3));
  const std::vector<std::string> rows = floorRows(text, 0);
  ASSERT_EQ(6u, rows.size());       // 2 * 3 = 6
  EXPECT_EQ(8u, rows[0].size());    // 2 * 4 = 8
  EXPECT_EQ("########", rows[0]);
  EXPECT_EQ('D', rows[5][3]);       // door at 2 * (2 - 1) + 1, front (south) wall
  EXPECT_EQ(0, count(rows, '^'));
  EXPECT_TRUE(floorRows(text, 1).empty());  // one storey
}

TEST(InteriorTest, DefaultBoxHasMinimumSize) {
  const std::vector<std::string> rows = floorRows(
      defaultInteriorText(building('E', 0.6, "well"), Rect(3, 4, 1, 1)), 0);
  ASSERT_EQ(6u, rows.size());
  EXPECT_EQ(6u, rows[0].size());
  EXPECT_EQ('D', rows[1][5]);  // east wall, row clamped to 1
}

TEST(InteriorTest, TwoStoreysGetStairs) {
  const std::string text =
      defaultInteriorText(building('N', 2.0, "planks"), Rect(0, 0, 4, 4));
  const std::vector<std::string> ground = floorRows(text, 0);
  const std::vector<std::string> upstairs = floorRows(text, 1);
  ASSERT_FALSE(upstairs.empty());
  EXPECT_TRUE(floorRows(text, 2).empty());
  EXPECT_EQ('D', ground[0][5]);      // north wall
  EXPECT_EQ('^', ground[6][1]);      // back (south) corner
  EXPECT_EQ('v', upstairs[6][1]);    // same place upstairs
  EXPECT_EQ(0, count(upstairs, 'D'));
  EXPECT_EQ(0, count(upstairs, '^'));
}

TEST(InteriorTest, ThreeStoreysAlternateCorners) {
  const std::string text =
      defaultInteriorText(building('W', 2.7, "planks"), Rect(0, 0, 3, 3));
  const std::vector<std::string> middle = floorRows(text, 1);
  const std::vector<std::string> top = floorRows(text, 2);
  ASSERT_FALSE(top.empty());
  EXPECT_EQ('D', floorRows(text, 0)[4][0]);  // west wall, row clamped to 4
  EXPECT_EQ('v', middle[1][4]);
  EXPECT_EQ('^', middle[4][4]);
  EXPECT_EQ('v', top[4][4]);
}

TEST(InteriorTest, ParsesFloorsRoomsAndProps) {
  WorldMap town;
  Sprite barrel;
  barrel.width = 0.5;
  barrel.height = 0.5;
  barrel.rows.push_back("B");
  barrel.palette['B'] = Rgb(1, 2, 3);
  town.addSprite("barrel", barrel);
  const char text[] =
      "# a comment line\n"
      "floor\n"
      "#####\n"
      "#.^.#\n"
      "#...#\n"
      "##D##\n"
      "prop barrel 1.5 2.5 yes\n"
      "\n"
      "floor hotel_room\n"
      "#####\n"
      "#.v.#\n"
      "#D..\n";  // short row padded with wall; upper door becomes wall
  Interior in;
  std::ostringstream warn;
  ASSERT_TRUE(parseInterior(text, building('S', 2.0, "planks"), town, "x.txt",
                            in, warn));
  ASSERT_EQ(2u, in.floors.size());
  ASSERT_EQ(2u, in.rooms.size());
  EXPECT_EQ("", in.rooms[0]);
  EXPECT_EQ("hotel_room", in.rooms[1]);
  const WorldMap& ground = in.floors[0];
  EXPECT_EQ(kInsideWall, ground.tile(0, 0));
  EXPECT_EQ(kStairsUp, ground.tile(2, 1));
  EXPECT_EQ(kInsideDoor, ground.tile(2, 3));
  EXPECT_EQ(':', ground.tile(1, 1));
  EXPECT_TRUE(ground.groundAt(1.5, 1.5) == Ground::Floor);
  EXPECT_NEAR(2.5, ground.start().x, 1e-9);
  EXPECT_NEAR(2.5, ground.start().y, 1e-9);
  ASSERT_EQ(1u, ground.props().size());
  EXPECT_NE(nullptr, ground.sprite("barrel"));
  EXPECT_TRUE(ground.isBlocked(1.5, 2.5));
  const WorldMap& up = in.floors[1];
  EXPECT_EQ(kStairsDown, up.tile(2, 1));
  EXPECT_EQ(kInsideWall, up.tile(1, 2));  // D upstairs is a wall
  EXPECT_EQ(kInsideWall, up.tile(4, 2));  // padding
  EXPECT_TRUE(up.groundAt(2.5, 1.5) == Ground::Stairwell);
  EXPECT_NE(std::string::npos, warn.str().find("only works on the ground floor"));
  EXPECT_EQ(std::string::npos, warn.str().find("stairs up"));
  // Wall heights: full walls, low railing around stairs going down.
  EXPECT_DOUBLE_EQ(kRoomHeight, up.buildingAt(0, 0)->height);
  EXPECT_DOUBLE_EQ(kBannisterHeight, up.buildingAt(2, 1)->height);
  EXPECT_EQ('N', up.buildingAt(0, 0)->facing);  // inner face of the front wall
}

TEST(InteriorTest, MineIsRockWithDirtFloor) {
  Interior in;
  std::ostringstream warn;
  ASSERT_TRUE(parseInterior("###\n#.#\n#D#\n", building('S', 1.6, "mine"),
                            WorldMap(), "mine.txt", in, warn));
  EXPECT_EQ("rock", in.floors[0].buildingAt(0, 0)->style);
  EXPECT_TRUE(in.floors[0].groundAt(1.5, 1.5) == Ground::Sand);
}

TEST(InteriorTest, RejectsMissingDoorAndWarnsAboutStairs) {
  Interior in;
  std::ostringstream warn;
  EXPECT_FALSE(parseInterior("floor\n###\n#.#\n###\n", building('S', 1.3, "planks"),
                             WorldMap(), "bad.txt", in, warn));
  EXPECT_NE(std::string::npos, warn.str().find("needs a door"));
  std::ostringstream none;
  EXPECT_FALSE(parseInterior("", building('S', 1.3, "planks"), WorldMap(),
                             "empty.txt", in, none));
  std::ostringstream stairs;
  EXPECT_TRUE(parseInterior("floor\n#####\n#^..#\n#...#\n##D##\nfloor\nfloor\n"
                            "prop nonsense\n",
                            building('S', 1.3, "planks"), WorldMap(), "s.txt",
                            in, stairs));
  EXPECT_NE(std::string::npos, stairs.str().find("no rows"));
  EXPECT_NE(std::string::npos, stairs.str().find("stairs up"));
}

TEST(InteriorTest, PropWarningsNameTheFile) {
  Interior in;
  std::ostringstream warn;
  EXPECT_TRUE(parseInterior("###\n#.#\n#D#\nprop barrel x y maybe\n",
                            building('S', 1.3, "planks"), WorldMap(), "p.txt",
                            in, warn));
  EXPECT_NE(std::string::npos, warn.str().find("p.txt floor 1"));
}

TEST(InteriorTest, ArrivalFacesAwayFromTheTile) {
  Interior in;
  std::ostringstream warn;
  ASSERT_TRUE(parseInterior("#####\n#...#\n#.^.#\n#...#\n##D##\n",
                            building('S', 1.3, "planks"), WorldMap(), "a.txt",
                            in, warn));
  Point2 at;
  double angle = 0;
  ASSERT_TRUE(arrivalBeside(in.floors[0], kStairsUp, Point2(3.6, 2.5), at, angle));
  EXPECT_NEAR(3.5, at.x, 1e-9);  // east of the stairs, nearest to (3.6, 2.5)
  EXPECT_NEAR(2.5, at.y, 1e-9);
  EXPECT_NEAR(0.0, angle, 1e-9);  // facing east, away from them
  ASSERT_TRUE(arrivalBeside(in.floors[0], kStairsUp, Point2(2.5, 0.9), at, angle));
  EXPECT_NEAR(1.5, at.y, 1e-9);
  EXPECT_NEAR(1.5 * kPi, angle, 1e-9);  // north
  EXPECT_FALSE(arrivalBeside(in.floors[0], kStairsDown, Point2(), at, angle));
}

TEST(InteriorTest, DefaultInteriorUsesFootprint) {
  WorldMap town;
  parseTownMap("aaa\naaa\n...\n", town);
  BuildingDef b = building('S', 2.0, "planks");
  b.doorX = 1;
  b.doorY = 2;
  const Interior in = defaultInterior(b, town);
  ASSERT_EQ(2u, in.floors.size());
  EXPECT_EQ(6, in.floors[0].width());
  EXPECT_EQ(6, in.floors[0].height());
}

TEST(InteriorTest, LoadsFilesAndFallsBack) {
  WorldMap town;
  std::ostringstream quiet;
  parseTownMap("aab.c\naab.c\n.....\n", town);
  parseBuildings(
      "a shed \"SHED\" 1.3 planks 1,1,1 2,2,2 0,2 S shed\n"
      "b broken \"BROKEN\" 1.3 planks 1,1,1 2,2,2 2,2 S broken\n"
      "c plain \"PLAIN\" 2.0 planks 1,1,1 2,2,2 4,2 S plain\n",
      town, quiet);
  std::ostringstream warn;
  const std::map<std::string, Interior> all =
      loadInteriors(town, "test/data/interiors", warn);
  ASSERT_EQ(3u, all.size());
  EXPECT_EQ(9, all.at("shed").floors[0].width());   // from shed.txt
  EXPECT_EQ(6, all.at("broken").floors[0].width());  // fallback box
  EXPECT_EQ(2u, all.at("plain").floors.size());      // no file: default box
  EXPECT_NE(std::string::npos, warn.str().find("broken.txt"));
  EXPECT_EQ(std::string::npos, warn.str().find("plain"));
}
