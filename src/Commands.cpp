#include "Commands.hpp"

#include <string>

#include "Command.hpp"
#include "CommandRegistry.hpp"
#include "Room.hpp"

std::string GoCommand::execute(const ParsedCommand& cmd, Player* player,
                               GameState* state) {
  (void)state;
  if (cmd.noun.empty()) {
    return "Go where?";
  }
  const Room* here = player->getCurrentRoom();
  Room* next = here->getExit(cmd.noun);
  if (next == nullptr) {
    return here->noExitMessage(cmd.noun);
  }
  std::string why;
  if (!next->canEnter(&why)) {
    return why;
  }
  player->moveTo(next);
  return "";
}

std::string GoCommand::getHelp() const {
  return "go <exit>  (or n, s, e, w, enter <place>, leave)";
}

HelpCommand::HelpCommand(const CommandRegistry& registry)
    : registry_(registry) {}

std::string HelpCommand::execute(const ParsedCommand& cmd, Player* player,
                                 GameState* state) {
  (void)cmd;
  (void)player;
  (void)state;
  return registry_.helpText();
}

std::string HelpCommand::getHelp() const { return "help  (list all commands)"; }

std::string QuitCommand::execute(const ParsedCommand& cmd, Player* player,
                                 GameState* state) {
  (void)cmd;
  (void)player;
  state->requestQuit();
  return "You turn your horse around.";
}

std::string QuitCommand::getHelp() const { return "quit  (give up and leave)"; }
