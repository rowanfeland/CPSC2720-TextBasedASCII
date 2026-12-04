#include "LookCommand.hpp"

#include <string>

#include "Command.hpp"
#include "Item.hpp"
#include "Room.hpp"

std::string LookCommand::execute(const ParsedCommand& cmd, Player* player,
                                 GameState* state) {
  (void)state;
  const Room* here = player->getCurrentRoom();
  if (cmd.noun.empty()) {
    return here->describe();
  }
  if (here->itemsVisible()) {
    const Item* item = here->findItem(cmd.noun);
    if (item != nullptr) {
      return item->examine();
    }
  }
  const Item* carried = player->getInventory().find(cmd.noun);
  if (carried != nullptr) {
    return carried->examine();
  }
  return "You see no " + cmd.noun + " here.";
}

std::string LookCommand::getHelp() const {
  return "look [thing]  (look around, or examine something)";
}
