#include <gtest/gtest.h>

#include <memory>
#include <string>

#include "Item.hpp"
#include "Room.hpp"
#include "SceneKind.hpp"
#include "StandardRoom.hpp"

TEST(StandardRoomTest, DescribeListsItemsAndExits) {
  StandardRoom room("saloon", "Saloon", "Smoke and sawdust.",
                    SceneKind::Indoor);
  room.addItem(std::unique_ptr<Item>(new Item("tin cup", "A dented tin cup.")));
  Room* street = nullptr;
  StandardRoom other("street", "Main Street", "Dust.", SceneKind::Outdoor);
  street = &other;
  room.setExit("out", street);
  const std::string text = room.describe();
  EXPECT_NE(std::string::npos, text.find("Smoke and sawdust."));
  EXPECT_NE(std::string::npos, text.find("You see a tin cup."));
  EXPECT_NE(std::string::npos, text.find("Exits: out."));
}

TEST(StandardRoomTest, ExitLookupNormalized) {
  StandardRoom a("a", "A", "d", SceneKind::Indoor);
  StandardRoom b("b", "B", "d", SceneKind::Indoor);
  a.setExit("Out", &b);
  EXPECT_EQ(&b, a.getExit("  OUT "));
  EXPECT_EQ(nullptr, a.getExit("up"));
}

TEST(StandardRoomTest, DefaultsAllowEntryAndExitMessage) {
  StandardRoom a("a", "A", "d", SceneKind::Indoor);
  std::string why;
  EXPECT_TRUE(a.canEnter(&why));
  EXPECT_EQ("You can't go that way.", a.noExitMessage("north"));
  EXPECT_EQ(SceneKind::Indoor, a.sceneKind());
  EXPECT_TRUE(a.itemsVisible());
}

TEST(StandardRoomTest, ItemRemoveAndFind) {
  StandardRoom a("a", "A", "d", SceneKind::Indoor);
  a.addItem(std::unique_ptr<Item>(new Item("tin cup", "d")));
  ASSERT_NE(nullptr, a.findItem("cup"));
  std::unique_ptr<Item> cup = a.removeItem("cup");
  ASSERT_NE(nullptr, cup.get());
  EXPECT_EQ(nullptr, a.findItem("cup"));
  EXPECT_EQ(nullptr, a.removeItem("cup").get());
}
