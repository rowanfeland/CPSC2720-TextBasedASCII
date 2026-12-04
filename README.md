```
 _____ _   _ _____    _     ___ _   _ _____
|_   _| | | | ____|  | |   |_ _| \ | | ____|
  | | | |_| |  _|    | |    | ||  \| |  _|
  | | |  _  | |___   | |___ | || |\  | |___
  |_| |_| |_|_____|  |_____|___|_| \_|_____|

```

> *It doesn't hate you. You just aren't supposed to be here.*

**The Line** is a text adventure set in the old West that slowly turns into cosmic horror. You play it in a terminal, with ASCII art in the style of the games that came before graphics.

You're an outlaw riding into a dusty town on the edge of Arizona, near the Mojave. You don't remember what you did. Nobody here has heard of you yet. You take a room at the hotel, lie down, and close your eyes.

In the morning, there is a line in the sand.

---

## Features

| | |
|---|---|
| **A western that turns into cosmic horror** | It starts as a quiet frontier town. It doesn't stay that way. |
| **ASCII art that falls apart** | Every location has its own art. As the line gets closer, the art loses characters and reality gets thinner. |
| **18 locations** | Saloon, hotel, gunsmith, sheriff's office, stable, church, graveyard, telegraph office, an old mine, a dry well, and the lakebed. |
| **8 puzzles** | Dig up your own past, arm yourself, and work out what's on the other side of the line. |
| **10 random events** | They start strange and end with the town turning on itself. No two runs play the same. |
| **A real countdown** | You have seven days, and the piano player's song gets one note shorter each day. |
| **5 endings** | Only one of them is a win, and it isn't a happy one. |
| **Fights** | When the saloon breaks out in a brawl, you can throw punches. Or keep your last bullet for something worse. |

---

## Building and running

The project uses C++ and the course Makefile. Run these from the repository
root (the game reads its world from `data/`).

```bash
make play_game    # build the game
./play_game       # play it (use a terminal at least 80 x 24, full screen is best)

make test_game    # build the unit tests
./test_game       # run them

make memcheck     # check for memory leaks
make coverage     # code coverage report (coverage/index.html)
make style        # style check (cpplint)
make static       # static analysis (cppcheck)
```

---

## Basic implementation (milestone 2)

In a terminal, the town is drawn in first-person 3D in colour. The **arrow
keys** walk and turn; everything else is **typed**, then Enter. With piped
input (no terminal), the same game runs as plain text.

| Requirement | How to try it |
|---|---|
| **(b1) Move from one room to another** | Walk down Main Street with the arrow keys: the status line changes as you cross into the graveyard, the salt flats or the desert road. Type `enter` at a door to go inside, walk up the stairs to the floor above, and `leave` to go back out. In the text version, `go north`, `n`, `go hotel`, `out`. |
| **(b2) Interact with the environment** | `look` describes where you are and what is here; `look <thing>` examines something. Rooms can be locked shut until opened with the right key (`LockedRoom`, unit tested; the Evidence Room's key puzzle comes in the complete implementation); dark rooms show nothing without light; hazard rooms unsettle you. `mount` / `dismount` your horse, `wait` an hour. |
| **(b3) Interact with an object in two ways** | `take <item>` picks it up, `drop <item>` puts it down, `inventory` (or `i`) lists what you carry. Try `take tin cup` in the saloon. |

Commands available now: arrow keys, `look`, `look <thing>`, `enter`,
`leave`, `go <exit>`, `take`, `drop`, `inventory`, `mount`, `dismount`,
`wait`, `help`, `quit`. The full command list below is the finished game's
design; the rest arrive in the complete implementation.

---

## How to play

Type commands in plain English. Upper or lower case doesn't matter.

| Command | What it does | Example |
|---|---|---|
| `go <direction>` | Move north, south, east, west, up or down | `go north`, `n` |
| `look` / `look <thing>` | Look around, or examine something | `look poster` |
| `take <item>` | Pick something up | `take lantern` |
| `drop <item>` | Put something down | `drop apple` |
| `use <item>` / `use <item> on <target>` | Use an item | `use key on door` |
| `talk <person>` | Talk to someone | `talk piano player` |
| `give <item> to <person>` | Hand something over | `give apple to horse` |
| `fight <person>` | Fight someone | `fight brawler` |
| `sleep` | Rest at the hotel | `sleep` |
| `inventory` / `i` | Check what you're carrying, your health, your sanity and the day | `i` |
| `help` | List all commands | `help` |
| `quit` | Give up | `quit` |

Keep an eye on two numbers. **Health** drops when something hurts you. **Sanity** drops when you see things you shouldn't. If either reaches zero, the game is over.

---

## The town

```
   ___________________________________________
  |  HOTEL  | SALOON |GUNSMITH| SHERIFF|STABLE|
  |_________|________|________|________|______|
  ========== M A I N   S T R E E T ===========
   CHURCH   GENERAL STORE   TELEGRAPH   GRAVES
        . . . . . . . . . . . . . . . . . .
              (the desert road east)
```

People here are mostly friendly. Some of them are a little *off*. The bartender has no reflection. The preacher talks about a God who *measures*. The deputy stands at the edge of town facing the lakebed, and he never blinks.

Talk to everyone early. People don't always stay.

---

<details>
<summary><b>Spoilers: the story behind the line</b> (click to open)</summary>

<br>

Out on Soda Lake, something is correcting a map. It has no name, and nobody in town has seen it. This town was never supposed to be on it. Everything past the line is erased: no sand, no sky, only a flat white.

You're the reason it started. A railroad company paid you to dig up an old brass survey marker from the lakebed. Nobody human ever set that marker. It was the pin holding the map in place, and it's still in your saddlebag. The erasure is eating your memory too, so you'll need to find your own wanted poster to remember.

**The endings**
- **The Line Is Kept:** put the marker back. You finally see what has been drawing the line, and it draws you out of the map. The town survives, and you don't.
- **Unmapped:** on day seven the line reaches town, and you are left in the void outside existence.
- **Hollow:** the deputy gets you.
- **Unmoored:** your mind gives out.
- **The Long Ride:** leave before you ever sleep in the hotel. The road lets you go. You never notice the line following you, and half of the American Southwest is wiped off the map.

</details>

---

## Project structure

```
include/        header files (class declarations and documentation)
src/            implementation files
src/project/    main.cpp
test/           unit tests (GoogleTest); test/data holds test fixtures
data/art/       location pictures
data/world/     the 3D town: map, buildings, interiors, textures, sprites, sky
                (plain text, made to be edited: see data/world/README.md)
```

The design is built around SOLID principles and polymorphism. There's an abstract `Room` with five room types, plus abstract `Item`, `NPC`, `Command` and `IRandomEvent` hierarchies. Interfaces for input, output, the screen, the keyboard and time make the core game logic fully unit testable. The design report (UML class diagrams and method descriptions) was submitted for the design milestone.

---

## Design Phase

### Rowan Feland
* Created the game theme, story, plot and all five endings (The Line)
* Designed the world: the Room hierarchy (StandardRoom, DarkRoom, LockedRoom, HazardRoom, LoopRoom), World and WorldBuilder
* Wrote the room contents, clues and uncanny details for all 18 rooms
* Designed the ASCII art display and day based art erosion (AsciiArtLibrary, IDisplay, ConsoleDisplay)

### Zeynep Camgoz
* Designed the Character hierarchy (Player, NPC, HelperNPC, HostileNPC)
* Designed Inventory, the Item hierarchy and the IUsable interface
* Designed the random event system (EventScheduler, IRandom, IRandomEvent and the ten events)
* Drew the UML class diagrams

### Heather-May Howse
* Designed the Command hierarchy (including Sleep and Fight), CommandRegistry and CommandParser
* Designed GameState, GameEndChecker and the ILoseCondition classes
* Wrote the method description table
* Wrote the SOLID and clean code design notes

---

## Basic Implementation Phase

### Rowan Feland
* Set up the repository for the course layout (removed Placebo, style and static checks)
* (b1) Movement: the Room hierarchy's base, `World`, `Player`, the command parser and registry, `go`, `help`, `quit`, and the typed game loop
* (b2) Environment: `look`, locked, dark, hazard and loop rooms, and the full 18-room world
* The first-person 3D town and interiors (raycaster, textures, stairs, horse, day and night) and its editable world files

### Zeynep Camgoz
* (b3) Items: the `Item` and `Inventory` classes and their unit tests

### Heather-May Howse
* (b3) Item actions: the `take`, `drop` and `inventory` commands and their unit tests

---

<p align="center"><i>CPSC 2720 · University of Lethbridge · Fall 2026 · Group F</i></p>

```
 . . . . . . . . . . . . . . . . . . . . . . . .
 ________________________________________________
                 don't cross it.
```
