#include "ExteriorGame.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "Camera.hpp"
#include "Command.hpp"
#include "CommandParser.hpp"
#include "Horse.hpp"
#include "Interior.hpp"
#include "InteriorRenderer.hpp"
#include "Raycaster.hpp"
#include "Room.hpp"
#include "TerminalPainter.hpp"
#include "TextUtil.hpp"

static const char kInsideHelp[] =
    "Arrow keys walk, up and down stairs too. Walk into the door to leave.\n"
    "Commands: look, look <thing>, take, drop, inventory, wait, leave, help, "
    "quit";
static const char kHelp[] =
    "Arrow keys walk and turn. Type a command, then press Enter.\n"
    "Commands: look, look <thing>, mount, dismount, wait, take, drop, "
    "inventory, help, quit";

namespace {

const double kPi = 3.14159265358979323846;
const char kTooSmall[] = "Make the terminal bigger (80 x 24 or more).";
const char kLate[] = "It's 4 a.m. You should get some sleep.";
const double kProbe = 0.45;  // how far ahead walking checks for the door
const Rgb kIndoorGloom(26, 19, 14);
const double kLampLight = 0.45;  // below this outdoor light it is night
const int kSmoothSamples = 2;    // smooth_edges: 2 x 2 samples per pixel
const double kQuadAspect = 2.0;  // quadrant pixels are twice as tall as wide

std::string upper(const std::string& s) {
  std::string out = s;
  for (std::string::size_type i = 0; i < out.size(); ++i) {
    out[i] =
        static_cast<char>(std::toupper(static_cast<unsigned char>(out[i])));
  }
  return out;
}

std::string compass(double angle) {
  static const char* names[] = {"east", "south-east", "south", "south-west",
                                "west", "north-west", "north", "north-east"};
  const int index = static_cast<int>(std::floor(angle / (kPi / 4) + 0.5)) % 8;
  return names[index];
}

std::string moveTo(int row) {
  char buf[32];
  std::snprintf(buf, sizeof(buf), "\033[%d;1H\033[0m\033[2K", row);
  return buf;
}

double facingAway(char facing) {
  switch (facing) {
    case 'N':
      return kPi * 1.5;
    case 'E':
      return 0.0;
    case 'W':
      return kPi;
    default:
      return kPi / 2;
  }
}

bool namesDoor(const BuildingDef& b, const std::string& place) {
  const std::string label = normalize(b.label);
  return place == b.id || place == b.roomId || label == place ||
         b.id.compare(0, place.size(), place) == 0 ||
         label.find(place) != std::string::npos;
}

std::string floorName(int floor, int floors) {
  if (floors < 2) {
    return "";
  }
  if (floor == 0) {
    return "   ground floor";
  }
  return floor == 1 ? "   upstairs" : "   floor " + std::to_string(floor + 1);
}

std::vector<std::string> wrap(const std::string& text,
                              std::string::size_type width) {
  std::vector<std::string> lines;
  std::istringstream in(text);
  std::string paragraph;
  while (std::getline(in, paragraph)) {
    while (paragraph.size() > width) {
      std::string::size_type cut = paragraph.rfind(' ', width);
      if (cut == std::string::npos || cut == 0) {
        cut = width;
      }
      lines.push_back(paragraph.substr(0, cut));
      paragraph = paragraph.substr(cut);
      if (!paragraph.empty() && paragraph[0] == ' ') {
        paragraph.erase(0, 1);
      }
    }
    lines.push_back(paragraph);
  }
  return lines;
}

}  // namespace

ExteriorGame::ExteriorGame(const WorldMap& map, World* world, Player* player,
                           GameState* state, CommandRegistry* registry,
                           IKeyInput* keys, IScreen* screen, bool plain)
    : map_(map),
      world_(*world),
      player_(*player),
      state_(*state),
      registry_(*registry),
      keys_(*keys),
      screen_(*screen),
      plain_(plain),
      camera_(map.start().x, map.start().y, kPi),
      horse_(map.start(), true),
      clock_(map.settings().startMinutes, map.settings().nightEndsMinutes),
      inside_(false),
      tooSmall_(false),
      time_(nullptr),
      timeStarted_(false),
      lastSeconds_(0),
      carryMinutes_(0),
      entry_(nullptr),
      interior_(nullptr),
      z_(0),
      previous_(0, 0) {
  for (std::vector<BuildingDef>::size_type i = 0; i < map.buildings().size();
       ++i) {
    const BuildingDef& b = map.buildings()[i];
    interiors_[b.id] = defaultInterior(b, map);
  }
  updateRoom();
}

void ExteriorGame::setInteriors(
    const std::map<std::string, Interior>& interiors) {
  for (std::map<std::string, Interior>::const_iterator it = interiors.begin();
       it != interiors.end(); ++it) {
    if (it->second.levels() > 0) {
      interiors_[it->first] = it->second;
    }
  }
}

void ExteriorGame::run() {
  tick();
  draw();
  while (handleKey(keys_.readKey())) {
    tick();
    draw();
  }
}

void ExteriorGame::setTimeSource(ITimeSource* time) {
  time_ = time;
  timeStarted_ = false;
}

void ExteriorGame::tick() {
  if (time_ == nullptr) {
    return;
  }
  const double now = time_->seconds();
  if (timeStarted_) {
    carryMinutes_ +=
        (now - lastSeconds_) * map_.settings().minutesPerRealMinute / 60.0;
    const int whole = static_cast<int>(carryMinutes_);
    carryMinutes_ -= whole;
    passTime(whole);
  }
  lastSeconds_ = now;
  timeStarted_ = true;
}

bool ExteriorGame::handleKey(const Key& key) {
  const bool arrow = key.type == KeyType::Up || key.type == KeyType::Down ||
                     key.type == KeyType::Left || key.type == KeyType::Right;
  if (tooSmall_ && arrow) {
    return true;  // can't see: don't move blind
  }
  switch (key.type) {
    case KeyType::Up:
      walk(1.0);
      break;
    case KeyType::Down:
      walk(-1.0);
      break;
    case KeyType::Left:
      camera_.turn(-kTurnStep);
      break;
    case KeyType::Right:
      camera_.turn(kTurnStep);
      break;
    case KeyType::Char:
      if (input_.size() < kMaxInput) {
        input_ += key.ch;
      }
      break;
    case KeyType::Backspace:
      if (!input_.empty()) {
        input_.erase(input_.size() - 1);
      }
      break;
    case KeyType::Enter:
      message_ = runCommand(input_);
      input_.clear();
      return !state_.quitRequested();
    case KeyType::Eof:
      return false;
    default:
      break;
  }
  return true;
}

std::string ExteriorGame::runCommand(const std::string& line) {
  const std::string typed = normalize(line);
  if (typed.empty()) {
    return "Type a command, or help.";
  }
  if (inside_) {
    return runInside(typed);
  }
  const ParsedCommand cmd = CommandParser::parse(registry_.expand(typed));
  const ParsedCommand raw = CommandParser::parse(typed);
  if (raw.verb == "enter") {
    return enterDoor(raw.noun);
  }
  if (cmd.verb == "look" && cmd.noun.empty()) {
    return describeHere();
  }
  if (cmd.verb == "help") {
    return kHelp;
  }
  if (cmd.verb == "go") {
    return "Use the arrow keys to walk.";
  }
  const std::string first = CommandParser::parse(typed).verb;
  if (first == "wait") {
    return waitAnHour();
  }
  if (first == "mount" || first == "ride" || first == "dismount") {
    const Point2 spot(camera_.x(), camera_.y());
    return first == "dismount" ? horse_.dismount(map_, spot, camera_.angle())
                               : horse_.mount(spot);
  }
  if (cmd.verb == "quit") {
    state_.requestQuit();
    return "You turn your horse around.";
  }
  Command* command = registry_.find(cmd.verb);
  if (command == nullptr) {
    return "I don't understand \"" + typed + "\". Type help.";
  }
  return command->execute(cmd, &player_, &state_);
}

void ExteriorGame::draw() {
  int cols = kMinCols;
  int rows = kMinRows;
  screen_.size(&cols, &rows);
  tooSmall_ = cols < kMinCols || rows < kMinRows;
  if (tooSmall_) {
    previous_ = FrameBuffer(0, 0);
    screen_.write(std::string("\033[0m\033[2J\033[H") + kTooSmall);
    return;
  }
  const int textRows = inside_ ? kInsideTextRows : kTextRows;
  const bool quad = map_.settings().quadrantPixels && !plain_;
  const int smoothing = map_.settings().smoothEdges ? kSmoothSamples : 1;
  const double aspect = quad ? kQuadAspect : 1.0;
  FrameBuffer frame(quad ? cols * 2 : cols, (rows - textRows) * 2);
  const SkyState sky = map_.sky().sample(clock_.minutes());
  if (inside_) {
    InteriorView view(*interior_, camera_);
    view.look = &map_;
    view.eyeZ = z_ + kWalkingEyeHeight;
    view.sky = sky;
    view.night = sky.light < kLampLight;
    view.sky.light = 0.55 + 0.35 * sky.light;  // lamps by night
    view.sky.horizon = kIndoorGloom;
    view.smoothing = smoothing;
    view.pixelAspect = aspect;
    renderInterior(view, &frame, &depth_);
  } else {
    RenderInput in(map_, camera_);
    in.sky = sky;
    in.smoothing = smoothing;
    in.pixelAspect = aspect;
    in.eyeHeight = horse_.eyeHeight();
    in.riding = horse_.isMounted();
    in.showHorse = !horse_.isMounted();
    in.horse = horse_.position();
    renderView(in, &frame, &depth_);
  }
  std::string out;
  if (plain_) {
    out = "\033[H" + TerminalPainter::paintPlain(frame);
  } else {
    out = quad ? TerminalPainter::paintQuadDiff(previous_, frame, 1)
               : TerminalPainter::paintDiff(previous_, frame, 1);
  }
  out += textArea(cols, rows, textRows);
  screen_.write(out);
  previous_ = frame;
}

const Camera& ExteriorGame::camera() const { return camera_; }

const Horse& ExteriorGame::horse() const { return horse_; }

const GameClock& ExteriorGame::clock() const { return clock_; }

bool ExteriorGame::isInside() const { return inside_; }

int ExteriorGame::floor() const { return inside_ ? interior_->levelAt(z_) : 0; }

double ExteriorGame::standingHeight() const { return z_; }

Room* ExteriorGame::roomOnFloor(int level) const {
  const std::string& id = interior_->room(level);
  Room* room = world_.getRoom(id.empty() ? entry_->roomId : id);
  return room != nullptr ? room : world_.getRoom(entry_->roomId);
}

std::string ExteriorGame::enterDoor(const std::string& place) {
  if (horse_.isMounted()) {
    return "Dismount first.";
  }
  const BuildingDef* door =
      map_.doorNear(camera_.x(), camera_.y(), kEnterRange);
  if (door == nullptr) {
    return "There's no door here.";
  }
  if (!place.empty() && !namesDoor(*door, place)) {
    return "You're not at the " + place + ".";
  }
  Room* room = world_.getRoom(door->roomId);
  if (room == nullptr) {
    return "That door won't open.";
  }
  std::string why;
  if (!room->canEnter(&why)) {
    return why;
  }
  const std::map<std::string, Interior>::const_iterator inside =
      interiors_.find(door->id);
  if (inside == interiors_.end() || inside->second.levels() == 0) {
    return "That door won't open.";
  }
  player_.moveTo(room);
  inside_ = true;
  entry_ = door;
  interior_ = &inside->second;
  z_ = 0;
  camera_.setPosition(interior_->entry().x, interior_->entry().y);
  camera_.setAngle(interior_->entryAngle());
  previous_ = FrameBuffer(0, 0);
  return room->describe();
}

std::string ExteriorGame::leaveBuilding() {
  inside_ = false;
  interior_ = nullptr;
  z_ = 0;
  if (entry_ != nullptr) {
    camera_.setPosition(entry_->doorX + 0.5, entry_->doorY + 0.5);
    camera_.setAngle(facingAway(entry_->facing));
  }
  previous_ = FrameBuffer(0, 0);
  updateRoom();
  return "You step back outside.";
}

bool ExteriorGame::isOutdoorRoom(const Room* room) const {
  return room != nullptr &&
         std::any_of(
             map_.zones().begin(), map_.zones().end(),
             [room](const Zone& z) { return z.roomId == room->getId(); });
}

std::string ExteriorGame::runInside(const std::string& typed) {
  const std::string first = CommandParser::parse(typed).verb;
  if (first == "leave" || first == "exit" || first == "out") {
    return leaveBuilding();
  }
  if (first == "wait") {
    return waitAnHour();
  }
  if (first == "mount" || first == "ride" || first == "dismount") {
    return "Your horse is waiting outside.";
  }
  const ParsedCommand cmd = CommandParser::parse(registry_.expand(typed));
  if (cmd.verb == "help") {
    return kInsideHelp;
  }
  if (cmd.verb == "quit") {
    state_.requestQuit();
    return "You turn your horse around.";
  }
  Command* command = registry_.find(cmd.verb);
  if (command == nullptr) {
    return "I don't understand \"" + typed + "\". Type help.";
  }
  const Room* before = player_.getCurrentRoom();
  const std::string result = command->execute(cmd, &player_, &state_);
  if (player_.getCurrentRoom() != before &&
      isOutdoorRoom(player_.getCurrentRoom())) {
    return leaveBuilding();
  }
  return result;
}

void ExteriorGame::walk(double direction) {
  if (inside_) {
    walkInside(direction);
    return;
  }
  camera_.step(map_, direction * kWalkStep * horse_.speedFactor());
  horse_.follow(Point2(camera_.x(), camera_.y()));
  updateRoom();
}

void ExteriorGame::walkInside(double direction) {
  const Interior& in = *interior_;
  const double oldX = camera_.x();
  const double oldY = camera_.y();
  const double oldZ = z_;
  const int before = in.levelAt(z_);
  in.walk(&camera_, &z_, direction * kWalkStep);
  const int after = in.levelAt(z_);
  if (after != before) {
    changedFloor(before, after, oldX, oldY, oldZ);
    return;
  }
  const double ahead = direction > 0 ? kProbe : -kProbe;
  const int fx =
      static_cast<int>(std::floor(camera_.x() + camera_.dirX() * ahead));
  const int fy =
      static_cast<int>(std::floor(camera_.y() + camera_.dirY() * ahead));
  if (after == 0 && in.cell(fx, fy, 0) == Cell::Door) {
    message_ = leaveBuilding();
  }
}

void ExteriorGame::changedFloor(int from, int to, double oldX, double oldY,
                                double oldZ) {
  Room* room = roomOnFloor(to);
  if (room != player_.getCurrentRoom()) {
    std::string why;
    if (!room->canEnter(&why)) {
      camera_.setPosition(oldX, oldY);  // step back down off the landing
      z_ = oldZ;
      message_ = why;
      return;
    }
    player_.moveTo(room);
    message_ = room->describe();
    return;
  }
  message_ = to > from ? "You climb to the floor above."
                       : "You go down to the floor below.";
}

void ExteriorGame::passTime(int minutes) {
  if (minutes <= 0 || clock_.atLimit()) {
    return;
  }
  const int midnights = clock_.advance(minutes);
  state_.setDay(state_.getDay() + midnights);
  if (clock_.atLimit()) {
    message_ = kLate;
  }
}

std::string ExteriorGame::waitAnHour() {
  passTime(kWaitMinutes);
  return clock_.atLimit() ? kLate : "You wait. Time passes.";
}

const std::string& ExteriorGame::inputLine() const { return input_; }

const std::string& ExteriorGame::lastMessage() const { return message_; }

void ExteriorGame::updateRoom() {
  const Zone* zone = map_.zoneAt(camera_.x(), camera_.y());
  if (zone == nullptr) {
    return;
  }
  Room* room = world_.getRoom(zone->roomId);
  if (room != nullptr) {
    player_.moveTo(room);
  }
}

std::string ExteriorGame::describeHere() const {
  const Zone* zone = map_.zoneAt(camera_.x(), camera_.y());
  std::string text = zone == nullptr ? "Open desert." : zone->description;
  return text + "\nYou are facing " + compass(camera_.angle()) + ".";
}

std::string ExteriorGame::statusLine() const {
  if (inside_) {
    return upper(player_.getCurrentRoom()->getName()) +
           floorName(floor(), interior_->levels()) + "   " + clock_.format() +
           "   on foot";
  }
  const Zone* zone = map_.zoneAt(camera_.x(), camera_.y());
  std::string place = "OPEN DESERT";
  if (zone != nullptr) {
    const Room* room = world_.getRoom(zone->roomId);
    place = upper(room != nullptr ? room->getName() : zone->roomId);
  }
  return place + "   " + clock_.format() +
         (horse_.isMounted() ? "   riding" : "   on foot");
}

std::string ExteriorGame::textArea(int cols, int rows, int textRows) const {
  const std::string::size_type width =
      static_cast<std::string::size_type>(cols - 1);
  std::vector<std::string> lines = wrap(message_, width);
  std::string out = moveTo(rows - textRows + 1) + statusLine().substr(0, width);
  for (int i = 0; i < textRows - 2; ++i) {
    out += moveTo(rows - textRows + 2 + i);
    if (static_cast<std::vector<std::string>::size_type>(i) < lines.size()) {
      out += lines[i].substr(0, width);
    }
  }
  out += moveTo(rows) + ("> " + input_ + "_").substr(0, width);
  return out;
}
