/**
 * @file CommandTestHelpers.hpp
 * @brief Shared helpers for the command unit tests.
 */
#ifndef COMMANDTESTHELPERS_HPP_INCLUDED
#define COMMANDTESTHELPERS_HPP_INCLUDED

#include <memory>
#include <string>

#include "Command.hpp"
#include "CommandParser.hpp"
#include "CommandRegistry.hpp"
#include "GameState.hpp"
#include "Item.hpp"
#include "Player.hpp"

/** Runs one typed line through the registry; "?" if the verb is unknown. */
inline std::string runLine(CommandRegistry* reg, const std::string& line,
                           Player* p, GameState* s) {
  ParsedCommand c = CommandParser::parse(reg->expand(line));
  Command* cmd = reg->find(c.verb);
  return cmd == nullptr ? std::string("?") : cmd->execute(c, p, s);
}

/** A tin cup to put in rooms and inventories. */
inline std::unique_ptr<Item> makeCup() {
  return std::unique_ptr<Item>(new Item("tin cup", "A dented tin cup."));
}

#endif  // COMMANDTESTHELPERS_HPP_INCLUDED
