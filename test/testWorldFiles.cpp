#include <gtest/gtest.h>

#include <sstream>
#include <string>
#include <vector>

#include "WallTextures.hpp"
#include "WorldFiles.hpp"
#include "WorldMap.hpp"

TEST(WorldFilesTest, ParsesBuildingLine) {
  WorldMap map;
  std::ostringstream warn;
  parseTownMap("aa\n..\n", &map);
  ASSERT_EQ(1, parseBuildings("a store \"GENERAL STORE\" 1.5 planks 104,132,94 "
                              "235,225,195 1,1 N general_store\n",
                              &map, warn));
  const BuildingDef* b = map.buildingAt(0, 0);
  ASSERT_NE(nullptr, b);
  EXPECT_EQ('a', b->letter);
  EXPECT_EQ("store", b->id);
  EXPECT_EQ("GENERAL STORE", b->label);
  EXPECT_DOUBLE_EQ(1.5, b->height);
  EXPECT_EQ("planks", b->style);
  EXPECT_TRUE(b->base == Rgb(104, 132, 94));
  EXPECT_TRUE(b->trim == Rgb(235, 225, 195));
  EXPECT_EQ(1, b->doorX);
  EXPECT_EQ(1, b->doorY);
  EXPECT_EQ('N', b->facing);
  EXPECT_EQ("general_store", b->roomId);
  EXPECT_EQ("", warn.str());
}

TEST(WorldFilesTest, OptionalBalconyAndPorch) {
  WorldMap map;
  std::ostringstream warn;
  parseTownMap("abcd\n....\n", &map);
  EXPECT_EQ(3,
            parseBuildings(
                "a hotel \"HOTEL\" 2.0 planks 1,2,3 4,5,6 0,1 S hotel balcony\n"
                "b shed \"SHED\" 1.0 planks 1,2,3 4,5,6 1,1 S shed porch\n"
                "c inn \"INN\" 2.0 planks 1,2,3 4,5,6 2,1 S inn porch balcony\n"
                "d hut \"HUT\" 1.0 planks 1,2,3 4,5,6 3,1 S hut garage\n",
                &map, warn));
  EXPECT_TRUE(map.buildingAt(0, 0)->balcony);
  EXPECT_FALSE(map.buildingAt(0, 0)->porch);
  EXPECT_TRUE(map.buildingAt(1, 0)->porch);
  EXPECT_FALSE(map.buildingAt(1, 0)->balcony);
  EXPECT_TRUE(map.buildingAt(2, 0)->porch && map.buildingAt(2, 0)->balcony);
  EXPECT_EQ(nullptr, map.buildingAt(3, 0));
  EXPECT_NE(std::string::npos, warn.str().find("line 4"));
}

TEST(WorldFilesTest, MalformedBuildingSkipped) {
  WorldMap map;
  std::ostringstream warn;
  const char text[] =
      "a shed \"SHED\" tall planks 1,2,3 4,5,6 1,1 S room\n"  // bad height
      "b shed \"SHED\" 1 planks 1,2 4,5,6 1,1 S room\n"       // bad colour
      "c shed \"SHED\" 1 planks 1,2,3 4,5,6 1 S room\n"       // bad door
      "d shed \"SHED\" 1 planks 1,2,3 4,5,6 1,1 Q room\n"     // bad facing
      "ee shed \"SHED\" 1 planks 1,2,3 4,5,6 1,1 S room\n"    // bad letter
      "f shed \"SHED 1 planks 1,2,3 4,5,6 1,1 S room\n"       // open quote
      "g shed\n";                                             // too short
  EXPECT_EQ(0, parseBuildings(text, &map, warn));
  EXPECT_NE(std::string::npos, warn.str().find("line 1"));
  EXPECT_NE(std::string::npos, warn.str().find("line 7"));
}

TEST(WorldFilesTest, MalformedZoneSkipped) {
  WorldMap map;
  std::ostringstream warn;
  EXPECT_EQ(1, parseZones("good 0 0 1 1 Fine.\nbad x 0 1 1 Nope.\nshort 1 2\n",
                          &map, warn));
  EXPECT_NE(std::string::npos, warn.str().find("line 2"));
  EXPECT_NE(std::string::npos, warn.str().find("line 3"));
}

TEST(WorldFilesTest, LoadsShippedWorld) {
  std::ostringstream warn;
  WorldMap map = loadWorld("data/world", warn);
  EXPECT_EQ("", warn.str());
  EXPECT_EQ(64, map.width());
  EXPECT_EQ(40, map.height());
  EXPECT_EQ(10u, map.buildings().size());
  EXPECT_EQ(5u, map.zones().size());
  EXPECT_FALSE(map.isBlocked(map.start().x, map.start().y));
  ASSERT_NE(nullptr, map.zoneAt(map.start().x, map.start().y));
  EXPECT_EQ("desert_road", map.zoneAt(map.start().x, map.start().y)->roomId);
  for (const BuildingDef& b : map.buildings()) {
    EXPECT_FALSE(map.isBlocked(b.doorX + 0.5, b.doorY + 0.5)) << b.id;
  }
}

TEST(WorldFilesTest, BlockedDoorDisabledWithWarning) {
  WorldMap map;
  std::ostringstream warn;
  parseTownMap("....\n.aa.\n.aa.\n.@..\n", &map);
  parseBuildings("a shed \"SHED\" 1 planks 1,1,1 2,2,2 1,1 S shed\n", &map,
                 warn);
  validateWorld(&map, warn);
  EXPECT_NE(std::string::npos, warn.str().find("shed"));
  EXPECT_EQ(nullptr, map.doorNear(1.5, 1.5, 3.0));
}

TEST(WorldFilesTest, GoodDoorKept) {
  WorldMap map;
  std::ostringstream warn;
  parseTownMap("....\n.aa.\n.aa.\n.@..\n", &map);
  parseBuildings("a shed \"SHED\" 1 planks 1,1,1 2,2,2 1,3 S shed\n", &map,
                 warn);
  validateWorld(&map, warn);
  EXPECT_EQ("", warn.str());
  EXPECT_NE(nullptr, map.doorNear(1.5, 3.5, 1.0));
}

TEST(WorldFilesTest, BlockedStartFallsBack) {
  std::ostringstream warn;
  WorldMap map = loadWorld("test/data/walled-world", warn);
  EXPECT_NE(std::string::npos, warn.str().find("start"));
  EXPECT_FALSE(map.isBlocked(map.start().x, map.start().y));
}

TEST(WorldFilesTest, ParsesSettings) {
  WorldMap map;
  std::ostringstream warn;
  EXPECT_EQ(3, parseSettings("# comment\n"
                             "start_time 06:15\n"
                             "night_ends 03:30\n"
                             "minutes_per_real_minute 45\n",
                             &map, warn));
  EXPECT_EQ("", warn.str());
  EXPECT_EQ(6 * 60 + 15, map.settings().startMinutes);
  EXPECT_EQ(3 * 60 + 30, map.settings().nightEndsMinutes);
  EXPECT_DOUBLE_EQ(45.0, map.settings().minutesPerRealMinute);
}

TEST(WorldFilesTest, MalformedSettingSkipped) {
  WorldMap map;
  std::ostringstream warn;
  EXPECT_EQ(0, parseSettings("start_time 7pm\n"
                             "minutes_per_real_minute fast\n"
                             "minutes_per_real_minute -5\n"
                             "colour blue\n",
                             &map, warn));
  EXPECT_NE(std::string::npos, warn.str().find("line 4"));
  EXPECT_EQ(17 * 60 + 30, map.settings().startMinutes);  // defaults kept
  EXPECT_DOUBLE_EQ(30.0, map.settings().minutesPerRealMinute);
}

TEST(WorldFilesTest, ShippedSettings) {
  std::ostringstream warn;
  WorldMap map = loadWorld("data/world", warn);
  EXPECT_EQ("", warn.str());
  EXPECT_DOUBLE_EQ(30.0, map.settings().minutesPerRealMinute);
  EXPECT_EQ(4 * 60, map.settings().nightEndsMinutes);
  EXPECT_TRUE(map.settings().quadrantPixels);
  EXPECT_FALSE(map.settings().smoothEdges);
}

TEST(WorldFilesTest, PixelAndSmoothingSettings) {
  WorldMap map;
  std::ostringstream warn;
  EXPECT_EQ(2, parseSettings("pixels half\nsmooth_edges yes\n", &map, warn));
  EXPECT_FALSE(map.settings().quadrantPixels);
  EXPECT_TRUE(map.settings().smoothEdges);
  EXPECT_EQ(2, parseSettings("pixels quadrant\nsmooth_edges no\n", &map, warn));
  EXPECT_TRUE(map.settings().quadrantPixels);
  EXPECT_FALSE(map.settings().smoothEdges);
  EXPECT_EQ(0, parseSettings("pixels tiny\nsmooth_edges maybe\n", &map, warn));
  EXPECT_NE(std::string::npos, warn.str().find("pixels quadrant|half"));
}

TEST(WorldFilesTest, MissingDirFallsBack) {
  std::ostringstream warn;
  WorldMap map = loadWorld("test/data/no-such-world", warn);
  EXPECT_NE(std::string::npos, warn.str().find("test/data/no-such-world"));
  EXPECT_GT(map.width(), 0);
  EXPECT_FALSE(map.isBlocked(map.start().x, map.start().y));
  ASSERT_NE(nullptr, map.zoneAt(map.start().x, map.start().y));
}

TEST(WorldFilesTest, PorchRoofAndPostsInFrontOfFacade) {
  WorldMap map;
  std::ostringstream warn;
  parseTownMap("aaaaaa\n......\n", &map);
  parseBuildings("a store \"STORE\" 1.3 planks 1,1,1 2,2,2 2,1 S store porch\n",
                 &map, warn);
  addPorches(&map);
  for (int x = 0; x < 6; ++x) {
    ASSERT_EQ(1u, map.overhangsAt(x, 1).size()) << x;
    EXPECT_NEAR(kPorchHeight, map.overhangsAt(x, 1)[0].bottom, 1e-9);
    EXPECT_FALSE(map.overhangsAt(x, 1)[0].rail);
  }
  EXPECT_TRUE(map.overhangsAt(0, 0).empty());  // not over the building
  ASSERT_NE(nullptr, map.sprite("porch_post_a"));
  EXPECT_NEAR(kPorchHeight, map.sprite("porch_post_a")->height, 1e-9);
  // Posts at x 0.1, 4.0 and 5.9 along y 1.9; the one at 2.0 is too near the
  // door.
  ASSERT_EQ(3u, map.props().size());
  EXPECT_NEAR(0.1, map.props()[0].pos.x, 1e-9);
  EXPECT_NEAR(1.9, map.props()[0].pos.y, 1e-9);
  EXPECT_NEAR(4.0, map.props()[1].pos.x, 1e-9);
  EXPECT_NEAR(5.9, map.props()[2].pos.x, 1e-9);
  EXPECT_TRUE(map.props()[0].blocking);
}

TEST(WorldFilesTest, BalconyPerUpperStoreyEveryFacing) {
  const char* lines[] = {
      "a inn \"INN\" 2.7 planks 1,1,1 2,2,2 1,4 N inn balcony porch\n",
      "a inn \"INN\" 2.0 planks 1,1,1 2,2,2 4,2 E inn balcony\n",
      "a inn \"INN\" 2.0 planks 1,1,1 2,2,2 0,2 W inn balcony\n"};
  const int frontX[] = {2, 4, 0};
  const int frontY[] = {0, 2, 2};
  const unsigned slabs[] = {2u, 1u, 1u};
  for (int i = 0; i < 3; ++i) {
    WorldMap map;
    std::ostringstream warn;
    parseTownMap(".....\n.aaa.\n.aaa.\n.aaa.\n.....\n", &map);
    parseBuildings(lines[i], &map, warn);
    addPorches(&map);
    const std::vector<Overhang>& o = map.overhangsAt(frontX[i], frontY[i]);
    ASSERT_EQ(slabs[i], o.size()) << i;
    EXPECT_TRUE(o[0].rail);
    EXPECT_NEAR(balconyFloor(1), o[0].bottom, 1e-9);
    EXPECT_FALSE(map.props().empty());
  }
}

TEST(WorldFilesTest, NoPorchWhereTheFrontIsBlocked) {
  WorldMap map;
  std::ostringstream warn;
  parseTownMap("aaa\n###\n", &map);
  parseBuildings(
      "a shed \"SHED\" 1.3 planks 1,1,1 2,2,2 1,1 S shed porch\n"
      "b ghost \"GHOST\" 1.3 planks 1,1,1 2,2,2 1,1 S ghost porch\n",
      &map, warn);
  addPorches(&map);
  EXPECT_TRUE(map.overhangsAt(1, 1).empty());
  EXPECT_TRUE(map.props().empty());
}
