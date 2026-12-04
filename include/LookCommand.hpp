/**
 * @file LookCommand.hpp
 * @brief Looking at the environment: describe the room or examine a thing.
 */
#ifndef LOOKCOMMAND_HPP_INCLUDED
#define LOOKCOMMAND_HPP_INCLUDED

#include <string>

#include "Command.hpp"

/** @brief "look" or "look <thing>": describes the room or examines an item. */
class LookCommand : public Command {
 public:
  std::string execute(const ParsedCommand& cmd, Player& player,
                      GameState& state) override;
  std::string getHelp() const override;
};

#endif  // LOOKCOMMAND_HPP_INCLUDED
