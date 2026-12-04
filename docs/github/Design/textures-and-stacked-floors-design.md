# Editable textures, sign lettering, and walk-up stairs

## 1. Textures

**Goal:** every wall, floor, ground and ceiling surface takes its look from a
pixel-art file the team can redraw. The shipped files are placeholders.

- Files live in `data/world/textures/<name>.txt` and use the sprite format:
  - `size W H`: how many tiles one copy of the image covers. It repeats
    across the surface.
  - Palette lines, then pixel rows.
- A palette entry can also be `X = base 0.8` or `X = trim 1.0`: the
  building's own colour from `buildings.txt`, scaled. One `planks.txt` then
  serves the red stable and the green store.
- **Names** match the existing styles:
  - Walls: `planks`, `adobe`, `barn`, `church`, `saloon`, `rock`, `fence`,
    `well`.
  - Indoors: `inside`, `floor`, `ceiling`, `stairs`.
  - Ground: `sand`, `street`, `boardwalk`, `grass`, `salt`.
- **Fallbacks:** a missing or broken file falls back to the old procedural
  look, with a warning for broken files, so the game always runs.
- **What stays procedural:** doors, windows, lit windows at night, signs,
  roofline caps and balcony slabs are drawn on top of the texture.
- `WorldMap` holds the textures by name; `loadWorld` reads the folder.
  `textureTexel()` samples one with wrap-around and tinting.
- A placeholder banner comment heads every file. `textures/README.md` is the
  editing guide.

## 2. Sign lettering

Signs show their real text (`"HOTEL"`, `"GENERAL STORE"`) in a built-in
3x5 pixel font, centred across the front wall's sign board.

- `loadWorld` stores the facade's start and length on each building, from
  its footprint.
- Text is mirrored correctly for north- and east-facing fronts, so it reads
  left to right from the street.

## 3. Stacked floors with walk-up stairs

**Goal:** an interior is one 3D space. Floors sit `kRoomHeight` (1.0) apart.
You walk up a sloped staircase onto the floor above, and floors can have
holes you look down through.

### File format

One grid per floor, ground floor first:

| Char | Meaning |
|---|---|
| `#` | wall |
| `.` | floor |
| `D` | door out (ground floor) |
| `^` `v` `>` `<` | stairs climbing north, south, east, west |
| `o` | hole in this floor (open to the floor below; ground floor: floor) |

- **Stairs:** a line of stair tiles in the same direction is one staircase.
  It climbs one storey over its length, so longer stairs are gentler.
- **Automatic holes:** the floor directly above a staircase is cut away
  automatically, so the stairs come up through it.
- **Grids:** all floors share the same top-left corner. Smaller grids are
  padded with wall.
- **Other lines:** `floor <room id>` and `prop` lines work as before.

### Model (`Interior`)

- Cells per (x, y, level): Wall, Floor, Door, Stairs, Hole.
- Staircase data: direction, position within its run, run length.
- `surfaceBelow(x, y, z)` gives the standing height at a point: the highest
  floor or stairs surface no more than a step (0.45) above the current height
  `z`. If there is none, the point can't be stood on.
- **Walking:** `walk(camera, z, distance)` mirrors `Camera::step` (sub-steps,
  sliding along walls). It checks the centre and the four corners:
  - Each must have a surface within a step of the current height.
  - A wall at the current level blocks.
  - Holes therefore block, so you can't fall through them.
- **Level and room:** your level is `floor(z / 1.0)`, and your room comes from
  that level's `floor <room>` line.

### Renderer (`renderInterior`)

A per-column ray through tiles, front to back, with the per-pixel depth test
(`plot`). For each tile and level it draws:

- Wall faces where the ray enters a wall from open space, with windows on the
  front side.
- Floor planes at `level * 1.0`: floorboards from above, ceiling beams from
  below.
- The sloped stairs surface, solved per row in closed form, plus the stairs'
  side faces.
- Railings along hole edges, except at the top of a staircase.
- The roof ceiling above the top floor, and props, which now stand at their
  floor's height.

The ray stops at tiles that are solid on every level. Shared helpers (fog,
`plot`, billboards, supersampling) move to `RenderUtil`. The outdoor
raycaster loses its indoor and ceiling mode.

### Game

`ExteriorGame` keeps a height `z` indoors, and your eye sits at `z + 0.5`.

- **Moving:** arrow keys walk you up and down stairs smoothly.
- **The door:** walking into the door still leaves.
- **Status line:** shows your floor and that floor's room, which also updates
  `take` and `drop`.
- **No teleporting:** the old stair teleport (`climb`) and the stairs-down
  bannister are removed.
