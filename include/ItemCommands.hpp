/**
 * @file ItemCommands.hpp
 * @brief Item commands: take, drop and inventory.
 */
#ifndef ITEMCOMMANDS_HPP_INCLUDED
#define ITEMCOMMANDS_HPP_INCLUDED

#include <string>

#include "Command.hpp"

/** @brief "take <item>": picks up an item from the room. */
class TakeCommand : public Command {
 public:
  std::string execute(const ParsedCommand& cmd, Player* player,
                      GameState* state) override;
  std::string getHelp() const override;
};

/** @brief "drop <item>": puts an item from the inventory on the floor. */
class DropCommand : public Command {
 public:
  std::string execute(const ParsedCommand& cmd, Player* player,
                      GameState* state) override;
  std::string getHelp() const override;
};

/** @brief "inventory": lists what is carried, and the day. */
class InventoryCommand : public Command {
 public:
  std::string execute(const ParsedCommand& cmd, Player* player,
                      GameState* state) override;
  std::string getHelp() const override;
};

#endif  // ITEMCOMMANDS_HPP_INCLUDED
