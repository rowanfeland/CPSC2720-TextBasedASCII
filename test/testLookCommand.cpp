#include <gtest/gtest.h>

#include <memory>
#include <string>

#include "CommandRegistry.hpp"
#include "CommandTestHelpers.hpp"
#include "GameState.hpp"
#include "Item.hpp"
#include "LockedRoom.hpp"
#include "LoopRoom.hpp"
#include "Player.hpp"
#include "Room.hpp"
#include "SceneKind.hpp"
#include "StandardRoom.hpp"

TEST(EnvironmentCommandsTest, LookRoom) {
  StandardRoom hall("hall", "Hall", "A quiet hall.", SceneKind::Indoor);
  Player p(&hall, 6);
  GameState s;
  CommandRegistry reg;
  CommandRegistry::registerDefaults(&reg);
  EXPECT_NE(std::string::npos,
            runLine(&reg, "look", &p, &s).find("A quiet hall."));
}

TEST(EnvironmentCommandsTest, LookItem) {
  StandardRoom hall("hall", "Hall", "d", SceneKind::Indoor);
  hall.addItem(makeCup());
  Player p(&hall, 6);
  GameState s;
  CommandRegistry reg;
  CommandRegistry::registerDefaults(&reg);
  EXPECT_EQ("A dented tin cup.", runLine(&reg, "look cup", &p, &s));
}

TEST(EnvironmentCommandsTest, LookMissing) {
  StandardRoom hall("hall", "Hall", "d", SceneKind::Indoor);
  Player p(&hall, 6);
  GameState s;
  CommandRegistry reg;
  CommandRegistry::registerDefaults(&reg);
  EXPECT_EQ("You see no rope here.", runLine(&reg, "look rope", &p, &s));
}

TEST(EnvironmentCommandsTest, GoLockedBlocked) {
  StandardRoom hall("hall", "Hall", "d", SceneKind::Indoor);
  LockedRoom vault("vault", "Vault", "d", SceneKind::Indoor, "iron_key");
  hall.setExit("vault", &vault);
  Player p(&hall, 6);
  GameState s;
  CommandRegistry reg;
  CommandRegistry::registerDefaults(&reg);
  EXPECT_EQ("The door is locked. You need a key.",
            runLine(&reg, "enter vault", &p, &s));
  EXPECT_EQ(&hall, p.getCurrentRoom());
}

TEST(EnvironmentCommandsTest, LoopMessage) {
  LoopRoom road("desert_road", "Desert Road", "d", SceneKind::Outdoor, "east",
                "The road east shimmers.");
  Player p(&road, 6);
  GameState s;
  CommandRegistry reg;
  CommandRegistry::registerDefaults(&reg);
  EXPECT_EQ("The road east shimmers.", runLine(&reg, "go east", &p, &s));
  EXPECT_EQ(&road, p.getCurrentRoom());
}
