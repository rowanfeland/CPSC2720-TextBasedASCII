#include <gtest/gtest.h>

#include <memory>
#include <string>

#include "CommandRegistry.hpp"
#include "CommandTestHelpers.hpp"
#include "GameState.hpp"
#include "Item.hpp"
#include "Player.hpp"
#include "Room.hpp"
#include "SceneKind.hpp"
#include "StandardRoom.hpp"

TEST(MovementCommandsTest, GoMoves) {
  StandardRoom hall("hall", "Hall", "d", SceneKind::Indoor);
  StandardRoom yard("yard", "Yard", "d", SceneKind::Outdoor);
  hall.setExit("north", &yard);
  Player p(&hall, 6);
  GameState s;
  CommandRegistry reg;
  CommandRegistry::registerDefaults(&reg);
  EXPECT_EQ("", runLine(&reg, "go north", &p, &s));
  EXPECT_EQ(&yard, p.getCurrentRoom());
}

TEST(MovementCommandsTest, GoNothing) {
  StandardRoom hall("hall", "Hall", "d", SceneKind::Indoor);
  Player p(&hall, 6);
  GameState s;
  CommandRegistry reg;
  CommandRegistry::registerDefaults(&reg);
  EXPECT_EQ("Go where?", runLine(&reg, "go", &p, &s));
  EXPECT_EQ(&hall, p.getCurrentRoom());
}

TEST(MovementCommandsTest, GoUnknownExit) {
  StandardRoom hall("hall", "Hall", "d", SceneKind::Indoor);
  StandardRoom saloon("saloon", "Saloon", "d", SceneKind::Indoor);
  hall.setExit("saloon", &saloon);
  Player p(&hall, 6);
  GameState s;
  CommandRegistry reg;
  CommandRegistry::registerDefaults(&reg);
  EXPECT_EQ("You can't go that way.", runLine(&reg, "go sal", &p, &s));
  EXPECT_EQ(&hall, p.getCurrentRoom());
}

TEST(MovementCommandsTest, QuitSetsFlag) {
  StandardRoom hall("hall", "Hall", "d", SceneKind::Indoor);
  Player p(&hall, 6);
  GameState s;
  CommandRegistry reg;
  CommandRegistry::registerDefaults(&reg);
  EXPECT_FALSE(s.quitRequested());
  runLine(&reg, "quit", &p, &s);
  EXPECT_TRUE(s.quitRequested());
}
