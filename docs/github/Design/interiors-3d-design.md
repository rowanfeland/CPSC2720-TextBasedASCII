# Walkable 3D interiors, overhanging balconies and porch roofs

## Goal

`enter` takes you into a first-person 3D room you walk with the arrow keys,
the same way as outdoors. Every building gets at least a plain box. Buildings
with two or three storeys get upper floors joined by stairs. Outside,
`balcony` becomes a real slab sticking out over the boardwalk, with a railing.
A new `porch` word adds a porch roof on posts.

## Interiors

- Each building's interior is read from `data/world/interiors/<id>.txt`. If
  that file is missing or unusable, a plain box is built from the building's
  footprint: twice the footprint size, at least 6 x 6.
- The file format is one grid per floor, each starting with a `floor` line:
  - `#` wall, `.` floor, `D` the door out (ground floor only)
  - `^` stairs up, `v` stairs down
  - `prop <sprite> x y yes|no` lines place props on the current floor
- The default box puts the door on the front wall, matching the outdoor door.
  It adds stairs in a back corner of each floor that has a floor above,
  alternating corners. The number of floors is the building's storey count.
  The mine and the well are always one floor.
- Each floor becomes a `WorldMap`, so collision, rendering and props reuse
  the outdoor code. Wall letters are internal: `a` wall, `b` door, `c` stairs
  up, `d` stairs down. `.` becomes `:`, the floorboards ground.
- Walking into `^`, `v` or `D` acts on it:
  - `^` takes you up a floor and `v` takes you down one. You arrive on the
    open tile next to the matching stairs, nearest where you were, facing
    away from them.
  - `D` takes you outside. Typing `leave` still works anywhere inside.
- **Rendering:** `RenderInput.indoors` draws a beamed ceiling at height 1.0
  instead of the sky, sun and mountains, with dark fog. The light is
  `0.55 + 0.35 * outdoor light`. Inner front walls have windows: bright by
  day, dark at night. Walls depth-test, so far walls never overwrite the
  ceiling.
- **Text:** inside, the text area shows the status line (room name and floor),
  four message lines and the input line. The old still-picture inside mode
  is removed from the 3D game. The typed fallback game keeps the pictures.

## Overhangs (outdoors)

- `buildings.txt` takes optional trailing words `balcony` and/or `porch`.
- `addPorches(map)` adds slabs to every open tile in the row in front of a
  marked building's facade:
  - A balcony adds one slab per upper storey, at `0.38 + 0.7*s - 0.2`, with a
    railing.
  - A porch only adds one slab at 0.88, with no railing.
- Posts are invisible, generated blocking props with a generated post sprite.
  They stand at the outer edge, at both ends and every 2 tiles, and keep
  clear of the door.
- The raycaster draws each slab's underside across the tile, and its edge
  plus a see-through railing where a ray enters from a tile without that
  slab. It uses the per-pixel depth buffer.
- The painted-on balcony on the facade is removed.
