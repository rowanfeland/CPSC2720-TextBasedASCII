#include "ItemCommands.hpp"

#include <memory>
#include <string>
#include <utility>

#include "Command.hpp"
#include "Item.hpp"
#include "Room.hpp"

namespace {

std::string prefixed(const std::string& text, const std::string& ending) {
  return text + ending;
}

}  // namespace

std::string TakeCommand::execute(const ParsedCommand& cmd, Player* player,
                                 GameState* state) {
  (void)state;
  if (cmd.noun.empty()) {
    return "Take what?";
  }
  Room* here = player->getCurrentRoom();
  if (!here->itemsVisible()) {
    return "It's too dark to find anything.";
  }
  if (here->findItem(cmd.noun) == nullptr) {
    return "There is no " + cmd.noun + " here.";
  }
  if (player->getInventory().isFull()) {
    return "You can't carry any more.";
  }
  std::unique_ptr<Item> item = here->removeItem(cmd.noun);
  const std::string name = item->getName();
  player->getInventory().add(std::move(item));
  return "Taken: " + name + ".";
}

std::string TakeCommand::getHelp() const {
  return "take <item>  (pick something up)";
}

std::string DropCommand::execute(const ParsedCommand& cmd, Player* player,
                                 GameState* state) {
  (void)state;
  if (cmd.noun.empty()) {
    return "Drop what?";
  }
  std::unique_ptr<Item> item = player->getInventory().remove(cmd.noun);
  if (item == nullptr) {
    return "You aren't carrying " + cmd.noun + ".";
  }
  const std::string name = item->getName();
  player->getCurrentRoom()->addItem(std::move(item));
  return "Dropped: " + name + ".";
}

std::string DropCommand::getHelp() const {
  return "drop <item>  (put something down)";
}

std::string InventoryCommand::execute(const ParsedCommand& cmd, Player* player,
                                      GameState* state) {
  (void)cmd;
  return prefixed(player->getInventory().list(),
                  "\nDay " + std::to_string(state->getDay()) + ".");
}

std::string InventoryCommand::getHelp() const {
  return "inventory  (check what you carry and the day)";
}
