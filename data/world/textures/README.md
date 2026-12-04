# Textures

> **Placeholder art.** Every texture in this folder is provisional and was
> generated to have *something* on the walls. Redraw any of them; nothing
> else needs to change. Each file starts with a `# PLACEHOLDER` banner. Delete
> the banner once you've drawn the real one.

A texture is a small pixel picture repeated across a surface. To change how
something looks:

1. Edit its `.txt` file here.
2. Save.
3. Run `./playGame` again.

There's nothing to rebuild.

| File | Where it shows |
|---|---|
| `planks.txt` | Walls of buildings with style `planks` (hotel, gunsmith, store, telegraph) |
| `saloon.txt` | The saloon (style `saloon`) |
| `adobe.txt` | The sheriff's office (style `adobe`) |
| `barn.txt` | The stable (style `barn`) |
| `church.txt` | The church (style `church`) |
| `rock.txt` | The hills and the old mine (style `rock` and `mine`), and mine walls inside |
| `well.txt` | The dry well |
| `fence.txt` | Graveyard fences (`F` in `town.map`) |
| `sand.txt` `street.txt` `boardwalk.txt` `grass.txt` `salt.txt` | The ground outside |
| `inside.txt` | Walls inside buildings |
| `floor.txt` | Floors inside buildings |
| `ceiling.txt` | Ceilings, and the underside of upper floors |
| `stairs.txt` | The steps of staircases |

The style comes from `buildings.txt`. A style with no texture file here
falls back to the old built-in look, so you can delete a file to compare.

Doors, windows (and the lamps lit in them at night), the sign with the
building's name, the roofline and balconies are drawn **on top** of the
texture. Only the wall surface comes from here.

## The format

It's the same as `../sprites/`:

```
# comments start with #
size 1.0 1.0          <- how many tiles one copy covers: across, then up
A = base 1.0          <- palette: a letter, then a colour
B = base 0.9
D = base 0.62
N = 40 34 30
DDDDDDDDDDDDDDDD      <- pixel rows, top to bottom
AABBDAAAAAAAAAAA
...
```

- **Size:** `size W H` says how big one copy of the picture is in the world.
  `1.0 1.0` covers one tile; `2.0 1.0` stretches it over two tiles across.
  For scale, a one-storey building is 1.3 tiles tall, each storey above
  adds 0.7, and a door is about half a tile wide.
- **Detail:** more pixels in the same `size` give finer detail. 16 pixels per
  tile looks good in a full-screen terminal; up to about 32 still shows.
- **Repeating:** the picture repeats in both directions, so make the left
  edge match the right edge and the top match the bottom, or you'll see seams.
- **Walls:** the bottom row sits on the ground.
- **Ground and floors:** these lie flat. "Up" in the file is north on the map.

### Colours

| Palette line | Colour |
|---|---|
| `X = 120 84 52` | A fixed colour: red, green, blue, each 0-255 |
| `X = base 1.0` | The building's own wall colour from `buildings.txt` |
| `X = base 0.6` | The same colour, darker (any number: 0.5 = half as bright, 1.2 = a bit brighter) |
| `X = trim 1.0` | The building's trim colour from `buildings.txt` |

Use `base` and `trim` for anything that should follow the building's paint.
That's how one `planks.txt` makes a red hotel and a green general store.
Ground, floor, ceiling and stair textures should use fixed colours.

Lighting and distance haze are added by the game, so draw everything as it
looks in plain daylight.

### Mistakes

If a file can't be read (no `size` line, a bad colour line, no pixel rows),
the game prints a warning naming the file when it starts. That surface then
falls back to the built-in look. A letter missing from the palette is
see-through, which on a wall means it falls back to the built-in look for
that pixel.
