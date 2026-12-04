#include <gtest/gtest.h>

#include <memory>
#include <string>

#include "CommandRegistry.hpp"
#include "CommandTestHelpers.hpp"
#include "DarkRoom.hpp"
#include "GameState.hpp"
#include "Item.hpp"
#include "Player.hpp"
#include "Room.hpp"
#include "SceneKind.hpp"
#include "StandardRoom.hpp"

TEST(ItemCommandsTest, TakeAndDrop) {
  StandardRoom hall("hall", "Hall", "d", SceneKind::Indoor);
  hall.addItem(makeCup());
  Player p(&hall, 6);
  GameState s;
  CommandRegistry reg;
  CommandRegistry::registerDefaults(&reg);
  EXPECT_EQ("Taken: tin cup.", runLine(&reg, "take cup", &p, &s));
  EXPECT_EQ(1, p.getInventory().size());
  EXPECT_EQ(nullptr, hall.findItem("cup"));
  EXPECT_EQ("Dropped: tin cup.", runLine(&reg, "drop cup", &p, &s));
  EXPECT_EQ(0, p.getInventory().size());
  EXPECT_NE(nullptr, hall.findItem("cup"));
}

TEST(ItemCommandsTest, TakeInDarkRoom) {
  DarkRoom cellar("cellar", "Cellar", "d", SceneKind::Indoor);
  cellar.addItem(makeCup());
  Player p(&cellar, 6);
  GameState s;
  CommandRegistry reg;
  CommandRegistry::registerDefaults(&reg);
  EXPECT_EQ("It's too dark to find anything.",
            runLine(&reg, "take cup", &p, &s));
  EXPECT_NE(nullptr, cellar.findItem("cup"));
  EXPECT_EQ(0, p.getInventory().size());
}

TEST(ItemCommandsTest, TakeWhenFull) {
  StandardRoom hall("hall", "Hall", "d", SceneKind::Indoor);
  hall.addItem(makeCup());
  Player p(&hall, 0);
  GameState s;
  CommandRegistry reg;
  CommandRegistry::registerDefaults(&reg);
  EXPECT_EQ("You can't carry any more.", runLine(&reg, "take cup", &p, &s));
  EXPECT_NE(nullptr, hall.findItem("cup"));
}

TEST(ItemCommandsTest, TakeWithoutNoun) {
  StandardRoom hall("hall", "Hall", "d", SceneKind::Indoor);
  Player p(&hall, 6);
  GameState s;
  CommandRegistry reg;
  CommandRegistry::registerDefaults(&reg);
  EXPECT_EQ("Take what?", runLine(&reg, "take", &p, &s));
  EXPECT_EQ("There is no rope here.", runLine(&reg, "take rope", &p, &s));
}

TEST(ItemCommandsTest, DropMissing) {
  StandardRoom hall("hall", "Hall", "d", SceneKind::Indoor);
  Player p(&hall, 6);
  GameState s;
  CommandRegistry reg;
  CommandRegistry::registerDefaults(&reg);
  EXPECT_EQ("You aren't carrying rope.", runLine(&reg, "drop rope", &p, &s));
  EXPECT_EQ("Drop what?", runLine(&reg, "drop", &p, &s));
}

TEST(ItemCommandsTest, InventoryShowsDay) {
  StandardRoom hall("hall", "Hall", "d", SceneKind::Indoor);
  Player p(&hall, 6);
  GameState s;
  s.setDay(3);
  CommandRegistry reg;
  CommandRegistry::registerDefaults(&reg);
  const std::string out = runLine(&reg, "i", &p, &s);
  EXPECT_NE(std::string::npos, out.find("You are carrying nothing."));
  EXPECT_NE(std::string::npos, out.find("Day 3."));
}
