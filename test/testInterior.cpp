#include <gtest/gtest.h>

#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "Camera.hpp"
#include "Geometry.hpp"
#include "Interior.hpp"
#include "Sprite.hpp"
#include "WallTextures.hpp"
#include "WorldFiles.hpp"
#include "WorldMap.hpp"

static const char kStairs[] =
    "floor\n"
    "#######\n"
    "#.>>>.#\n"
    "#.....#\n"
    "###D###\n"
    "floor upstairs\n"
    "#######\n"
    "#.....#\n"
    "#.oo..#\n"
    "#######\n";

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

Interior parsed(const std::string& text, std::ostream& warn,
                double height = 2.0) {
  Interior in;
  EXPECT_TRUE(parseInterior(text, building('S', height, "planks"), WorldMap(),
                            "x.txt", &in, warn));
  return in;
}

// Stairs climbing east over three tiles, from x 2 to x 5.

}  // namespace

TEST(InteriorTest, DefaultBoxIsTwiceTheFootprint) {
  const std::string text =
      defaultInteriorText(building('S', 1.3, "planks"), Rect(1, 1, 4, 3));
  const std::vector<std::string> rows = floorRows(text, 0);
  ASSERT_EQ(6u, rows.size());     // 2 * 3
  EXPECT_EQ(8u, rows[0].size());  // 2 * 4
  EXPECT_EQ("########", rows[0]);
  EXPECT_EQ('D', rows[5][3]);  // 2 * (2 - 1) + 1, in the south wall
  EXPECT_EQ(std::string::npos, text.find('>'));
  EXPECT_TRUE(floorRows(text, 1).empty());  // one storey
}

TEST(InteriorTest, DefaultStairsClimbAlongTheBackWall) {
  const std::string text =
      defaultInteriorText(building('S', 2.7, "planks"), Rect(0, 0, 4, 4));
  const std::vector<std::string> ground = floorRows(text, 0);
  const std::vector<std::string> middle = floorRows(text, 1);
  const std::vector<std::string> top = floorRows(text, 2);
  ASSERT_FALSE(top.empty());
  EXPECT_EQ(">>", ground[1].substr(2, 2));
  EXPECT_EQ(">>", middle[3].substr(2, 2));  // alternate rows
  EXPECT_EQ(std::string::npos, top[1].find('>'));
  EXPECT_EQ(std::string::npos, middle[7].find('D'));
}

TEST(InteriorTest, DefaultBoxTurnsToFaceTheStreet) {
  // North: the door is in the top row and the stairs climb west.
  const std::vector<std::string> north = floorRows(
      defaultInteriorText(building('N', 2.0, "planks"), Rect(0, 0, 3, 3)), 0);
  EXPECT_NE(std::string::npos, north[0].find('D'));
  EXPECT_EQ("<<", north[4].substr(2, 2));
  // East: the door is in the right column and the stairs climb north.
  const std::vector<std::string> east = floorRows(
      defaultInteriorText(building('E', 2.0, "planks"), Rect(0, 0, 3, 3)), 0);
  bool doorEast = false;
  for (const std::string& row : east) {
    doorEast = doorEast || row[row.size() - 1] == 'D';
  }
  EXPECT_TRUE(doorEast);
  EXPECT_EQ('^', east[3][1]);
  EXPECT_EQ('^', east[2][1]);
  // West: the door is in the left column and the stairs climb south.
  const std::vector<std::string> west = floorRows(
      defaultInteriorText(building('W', 2.0, "planks"), Rect(0, 0, 3, 3)), 0);
  bool doorWest = false;
  for (const std::string& row : west) {
    doorWest = doorWest || row[0] == 'D';
  }
  EXPECT_TRUE(doorWest);
  EXPECT_EQ('v', west[2][4]);
}

TEST(InteriorTest, EveryDefaultBoxCanBeEntered) {
  const char facings[] = {'N', 'S', 'E', 'W'};
  for (char f : facings) {
    WorldMap town;
    parseTownMap(".....\n.aaa.\n.aaa.\n.....\n", &town);
    BuildingDef b = building(f, 2.7, "planks");
    b.doorX = 2;
    b.doorY = 2;
    const Interior in = defaultInterior(b, town);
    EXPECT_EQ(3, in.levels()) << f;
    double z = 0;
    EXPECT_TRUE(in.canStand(in.entry().x, in.entry().y, 0, &z)) << f;
  }
}

TEST(InteriorTest, ParsesCellsRoomsAndHoles) {
  std::ostringstream warn;
  const Interior in = parsed(kStairs, warn);
  EXPECT_EQ("", warn.str());
  ASSERT_EQ(2, in.levels());
  EXPECT_EQ(7, in.width());
  EXPECT_EQ(4, in.height());
  EXPECT_TRUE(in.cell(0, 0, 0) == Cell::Wall);
  EXPECT_TRUE(in.cell(1, 1, 0) == Cell::Floor);
  EXPECT_TRUE(in.cell(2, 1, 0) == Cell::Stairs);
  EXPECT_TRUE(in.cell(3, 3, 0) == Cell::Door);
  EXPECT_TRUE(in.cell(2, 1, 1) == Cell::Hole);  // cut above the stairs
  EXPECT_TRUE(in.cell(4, 1, 1) == Cell::Hole);
  EXPECT_TRUE(in.cell(5, 1, 1) == Cell::Floor);  // the landing
  EXPECT_TRUE(in.cell(2, 2, 1) == Cell::Hole);   // written as o
  EXPECT_TRUE(in.cell(-1, 0, 0) == Cell::Wall);
  EXPECT_TRUE(in.cell(1, 1, 2) == Cell::Wall);
  EXPECT_EQ("", in.room(0));
  EXPECT_EQ("upstairs", in.room(1));
  EXPECT_EQ("", in.room(5));
  EXPECT_NEAR(3.5, in.entry().x, 1e-9);
  EXPECT_NEAR(2.5, in.entry().y, 1e-9);
  EXPECT_NEAR(1.5 * kPi, in.entryAngle(), 1e-9);  // facing north, inward
}

TEST(InteriorTest, StairsClimbOneFloorOverTheirLength) {
  std::ostringstream warn;
  const Interior in = parsed(kStairs, warn);
  StairStep step;
  ASSERT_TRUE(in.stairs(3, 1, 0, &step));
  EXPECT_EQ(1, step.dx);
  EXPECT_EQ(0, step.dy);
  EXPECT_EQ(3, step.length);
  EXPECT_NEAR(0.0, in.stairsHeight(2, 1, 0, 2.0, 1.5), 1e-9);
  EXPECT_NEAR(0.5, in.stairsHeight(3, 1, 0, 3.5, 1.5), 1e-9);
  EXPECT_NEAR(1.0, in.stairsHeight(4, 1, 0, 5.0, 1.5), 1e-9);
  EXPECT_FALSE(in.stairs(1, 1, 0, &step));
  EXPECT_NEAR(1.0, in.stairsHeight(1, 1, 1, 1.5, 1.5), 1e-9);  // not stairs
}

TEST(InteriorTest, StairsInEveryDirection) {
  const char* grids[] = {
      "floor\n#####\n#...#\n#.^.#\n#.^.#\n#...#\n##D##\nfloor\n#####\n#...#\n#."
      "..#\n#...#\n#...#\n#####\n",
      "floor\n#####\n#...#\n#.v.#\n#.v.#\n#...#\n##D##\nfloor\n#####\n#...#\n#."
      "..#\n#...#\n#...#\n#####\n",
      "floor\n######\n#....#\n#.<<.#\n#....#\n##D###\nfloor\n######\n#....#\n#."
      "...#\n#....#\n######\n"};
  // Foot and top of each staircase, as (x, y) points.
  const double foot[][2] = {{2.5, 4.0}, {2.5, 2.0}, {4.0, 2.5}};
  const double top[][2] = {{2.5, 2.0}, {2.5, 4.0}, {2.0, 2.5}};
  for (int i = 0; i < 3; ++i) {
    std::ostringstream warn;
    const Interior in = parsed(grids[i], warn);
    double z = -1;
    ASSERT_TRUE(in.surfaceAt(
        foot[i][0] + (i == 2 ? -0.01 : 0),
        foot[i][1] + (i == 0 ? -0.01 : (i == 1 ? 0.01 : 0)), 0, &z))
        << i;
    EXPECT_NEAR(0.0, z, 0.02) << i;
    ASSERT_TRUE(in.surfaceAt(top[i][0] + (i == 2 ? 0.01 : 0),
                             top[i][1] + (i == 0 ? 0.01 : (i == 1 ? -0.01 : 0)),
                             0.9, &z))
        << i;
    EXPECT_NEAR(1.0, z, 0.02) << i;
  }
}

TEST(InteriorTest, SurfacesWithinAStep) {
  std::ostringstream warn;
  const Interior in = parsed(kStairs, warn);
  double z = 0;
  ASSERT_TRUE(in.surfaceAt(1.5, 2.5, 0, &z));
  EXPECT_DOUBLE_EQ(0, z);
  EXPECT_FALSE(in.surfaceAt(0.5, 0.5, 0, &z));  // wall
  ASSERT_TRUE(
      in.surfaceAt(1.5, 2.5, 0.0, &z));  // can't jump up to the floor above
  EXPECT_DOUBLE_EQ(0, z);
  ASSERT_TRUE(in.surfaceAt(5.5, 1.5, 0.9, &z));  // landing upstairs
  EXPECT_DOUBLE_EQ(1.0, z);
  ASSERT_TRUE(in.surfaceAt(5.5, 1.5, 0.0, &z));  // from below: the floor there
  EXPECT_DOUBLE_EQ(0.0, z);
  EXPECT_FALSE(in.surfaceAt(2.5, 2.5, 1.0, &z));  // hole upstairs: a drop
}

TEST(InteriorTest, WalkUpAndDownTheStairs) {
  std::ostringstream warn;
  const Interior in = parsed(kStairs, warn);
  Camera cam(1.5, 1.5, 0.0);  // facing east, at the foot of the stairs
  double z = 0;
  for (int i = 0; i < 10; ++i) {
    in.walk(&cam, &z, kWalkStep);
  }
  EXPECT_NEAR(1.0, z, 1e-9);
  EXPECT_EQ(1, in.levelAt(z));
  EXPECT_GT(cam.x(), 5.0);  // on the landing
  for (int i = 0; i < 10; ++i) {
    in.walk(&cam, &z, -kWalkStep);
  }
  EXPECT_NEAR(0.0, z, 1e-9);
  EXPECT_EQ(0, in.levelAt(z));
  EXPECT_FALSE(in.walk(&cam, &z, -kWalkStep));  // backed into the west wall
}

TEST(InteriorTest, HolesAndWallsBlockUpstairs) {
  std::ostringstream warn;
  const Interior in = parsed(kStairs, warn);
  Camera cam(5.5, 1.5, kPi * 0.5);  // on the landing facing south
  double z = 1.0;
  double nz = 0;
  EXPECT_FALSE(in.canStand(2.5, 2.5, 1.0, &nz));  // in the o hole
  EXPECT_FALSE(in.canStand(4.1, 2.5, 1.0, &nz));  // corner pokes over the hole
  EXPECT_TRUE(in.canStand(4.5, 2.5, 1.0, &nz));
  in.walk(&cam, &z, 2.0);
  EXPECT_NEAR(2.75, cam.y(), 0.05);  // stopped short of the south wall
  EXPECT_NEAR(1.0, z, 1e-9);
}

TEST(InteriorTest, PropsBlockOnlyTheirOwnFloor) {
  WorldMap town;
  Sprite barrel;
  barrel.width = 0.5;
  barrel.height = 0.5;
  barrel.rows.push_back("B");
  barrel.palette['B'] = Rgb(1, 2, 3);
  town.addSprite("barrel", barrel);
  std::string text = kStairs;
  text.insert(text.find("floor upstairs"), "prop barrel 1.5 2.5 yes\n");
  text += "prop barrel 4.5 2.5 no\n";
  Interior in;
  std::ostringstream warn;
  ASSERT_TRUE(parseInterior(text, building('S', 2.0, "planks"), town, "p.txt",
                            &in, warn));
  ASSERT_EQ(2u, in.props().size());
  EXPECT_EQ(0, in.props()[0].level);
  EXPECT_EQ(1, in.props()[1].level);
  EXPECT_NE(nullptr, in.sprite("barrel"));
  EXPECT_EQ(nullptr, in.sprite("cactus"));
  double z = 0;
  EXPECT_FALSE(in.canStand(1.5, 2.5, 0, &z));
  EXPECT_TRUE(in.canStand(5.5, 2.5, 1.0, &z));
}

TEST(InteriorTest, WarnsAboutMistakes) {
  std::ostringstream warn;
  const Interior in = parsed(
      "# a comment\n"
      "floor\n"
      "#####\n"
      "#.^o#\n"  // o on the ground floor is just floor
      "#...#\n"
      "##D##\n"
      "prop barrel x y maybe\n"
      "floor\n"
      "#####\n"
      "#D.##\n"  // door upstairs; stairs come up under a wall at the top
      "#..^#\n"  // stairs on the top floor
      "\n",
      warn);
  EXPECT_TRUE(in.cell(3, 1, 0) == Cell::Floor);
  EXPECT_TRUE(in.cell(1, 1, 1) == Cell::Wall);
  EXPECT_TRUE(in.cell(3, 2, 1) == Cell::Floor);
  EXPECT_TRUE(in.cell(1, 3, 1) == Cell::Wall);  // padded with wall
  const std::string w = warn.str();
  EXPECT_NE(std::string::npos, w.find("only works on the ground floor"));
  EXPECT_NE(std::string::npos, w.find("nowhere to go"));
  EXPECT_NE(std::string::npos, w.find("no floor to step onto"));
  EXPECT_NE(std::string::npos,
            w.find("x.txt floor 1: a prop line was skipped"));
}

TEST(InteriorTest, RejectsMissingDoorOrFloors) {
  Interior in;
  std::ostringstream warn;
  EXPECT_FALSE(parseInterior("floor\n###\n#.#\n###\n",
                             building('S', 1.3, "planks"), WorldMap(),
                             "bad.txt", &in, warn));
  EXPECT_NE(std::string::npos, warn.str().find("needs a door"));
  std::ostringstream none;
  EXPECT_FALSE(parseInterior("floor\nfloor\n", building('S', 1.3, "planks"),
                             WorldMap(), "empty.txt", &in, none));
  EXPECT_NE(std::string::npos, none.str().find("no rows"));
  EXPECT_NE(std::string::npos, none.str().find("no floors"));
  EXPECT_EQ(0, Interior().levels());
}

TEST(InteriorTest, MineIsOneFloor) {
  WorldMap town;
  parseTownMap("aaa\naaa\n...\n", &town);
  BuildingDef b = building('S', 1.6, "mine");
  b.doorX = 1;
  b.doorY = 2;
  const Interior in = defaultInterior(b, town);
  EXPECT_EQ(1, in.levels());
  EXPECT_EQ("mine", in.building().style);
}

TEST(InteriorTest, LoadsFilesAndFallsBack) {
  WorldMap town;
  std::ostringstream quiet;
  parseTownMap("aab.c\naab.c\n.....\n", &town);
  parseBuildings(
      "a shed \"SHED\" 1.3 planks 1,1,1 2,2,2 0,2 S shed\n"
      "b broken \"BROKEN\" 1.3 planks 1,1,1 2,2,2 2,2 S broken\n"
      "c plain \"PLAIN\" 2.0 planks 1,1,1 2,2,2 4,2 S plain\n",
      &town, quiet);
  std::ostringstream warn;
  const std::map<std::string, Interior> all =
      loadInteriors(town, "test/data/interiors", warn);
  ASSERT_EQ(3u, all.size());
  EXPECT_EQ(9, all.at("shed").width());    // from shed.txt
  EXPECT_EQ(6, all.at("broken").width());  // fallback box
  EXPECT_EQ(2, all.at("plain").levels());  // no file: default box
  EXPECT_NE(std::string::npos, warn.str().find("broken.txt"));
  EXPECT_EQ(std::string::npos, warn.str().find("plain"));
}

TEST(InteriorTest, ShippedHotelLoads) {
  std::ostringstream warn;
  const WorldMap town = loadWorld("data/world", warn);
  const std::map<std::string, Interior> all =
      loadInteriors(town, "data/world/interiors", warn);
  EXPECT_EQ("", warn.str());
  const Interior& hotel = all.at("hotel");
  EXPECT_EQ(2, hotel.levels());
  EXPECT_EQ("hotel_room", hotel.room(1));
  StairStep step;
  EXPECT_TRUE(hotel.stairs(2, 1, 0, &step));
  EXPECT_EQ(3, step.length);
}
