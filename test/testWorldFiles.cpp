#include <gtest/gtest.h>

#include <sstream>
#include <string>

#include "WorldFiles.hpp"
#include "WorldMap.hpp"

TEST(WorldFilesTest, ParsesBuildingLine) {
  WorldMap map;
  std::ostringstream warn;
  parseTownMap("aa\n..\n", map);
  ASSERT_EQ(1, parseBuildings(
                   "a store \"GENERAL STORE\" 1.5 planks 104,132,94 "
                   "235,225,195 1,1 N general_store\n",
                   map, warn));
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

TEST(WorldFilesTest, OptionalBalcony) {
  WorldMap map;
  std::ostringstream warn;
  parseTownMap("ab\n..\n", map);
  EXPECT_EQ(1, parseBuildings(
                   "a hotel \"HOTEL\" 2.0 planks 1,2,3 4,5,6 0,1 S hotel balcony\n"
                   "b shed \"SHED\" 1.0 planks 1,2,3 4,5,6 1,1 S shed porch\n",
                   map, warn));
  ASSERT_NE(nullptr, map.buildingAt(0, 0));
  EXPECT_TRUE(map.buildingAt(0, 0)->balcony);
  EXPECT_NE(std::string::npos, warn.str().find("line 2"));
}

TEST(WorldFilesTest, MalformedBuildingSkipped) {
  WorldMap map;
  std::ostringstream warn;
  const char text[] =
      "a shed \"SHED\" tall planks 1,2,3 4,5,6 1,1 S room\n"    // bad height
      "b shed \"SHED\" 1 planks 1,2 4,5,6 1,1 S room\n"         // bad colour
      "c shed \"SHED\" 1 planks 1,2,3 4,5,6 1 S room\n"         // bad door
      "d shed \"SHED\" 1 planks 1,2,3 4,5,6 1,1 Q room\n"       // bad facing
      "ee shed \"SHED\" 1 planks 1,2,3 4,5,6 1,1 S room\n"      // bad letter
      "f shed \"SHED 1 planks 1,2,3 4,5,6 1,1 S room\n"         // open quote
      "g shed\n";                                                // too short
  EXPECT_EQ(0, parseBuildings(text, map, warn));
  EXPECT_NE(std::string::npos, warn.str().find("line 1"));
  EXPECT_NE(std::string::npos, warn.str().find("line 7"));
}

TEST(WorldFilesTest, MalformedZoneSkipped) {
  WorldMap map;
  std::ostringstream warn;
  EXPECT_EQ(1, parseZones("good 0 0 1 1 Fine.\nbad x 0 1 1 Nope.\nshort 1 2\n",
                          map, warn));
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
  parseTownMap("....\n.aa.\n.aa.\n.@..\n", map);
  parseBuildings("a shed \"SHED\" 1 planks 1,1,1 2,2,2 1,1 S shed\n", map, warn);
  validateWorld(map, warn);
  EXPECT_NE(std::string::npos, warn.str().find("shed"));
  EXPECT_EQ(nullptr, map.doorNear(1.5, 1.5, 3.0));
}

TEST(WorldFilesTest, GoodDoorKept) {
  WorldMap map;
  std::ostringstream warn;
  parseTownMap("....\n.aa.\n.aa.\n.@..\n", map);
  parseBuildings("a shed \"SHED\" 1 planks 1,1,1 2,2,2 1,3 S shed\n", map, warn);
  validateWorld(map, warn);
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
                             map, warn));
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
                             map, warn));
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
}

TEST(WorldFilesTest, MissingDirFallsBack) {
  std::ostringstream warn;
  WorldMap map = loadWorld("test/data/no-such-world", warn);
  EXPECT_NE(std::string::npos, warn.str().find("test/data/no-such-world"));
  EXPECT_GT(map.width(), 0);
  EXPECT_FALSE(map.isBlocked(map.start().x, map.start().y));
  ASSERT_NE(nullptr, map.zoneAt(map.start().x, map.start().y));
}
