# starspeed-saveed

A saved-game editor for Lightspeed and Hyperspeed, for play testing. It edits:

- the original game's `.SAV` files (both games);
- the port's own JSON saves (both games).

## Use

    ./saveed                 pick a saved game from those found, then edit it
    ./saveed FILE            edit that file

The first run builds the tool (it needs the `starspeed` checkout beside this one, CMake, a C++23 compiler and
`libncurses-dev`). Component and race names are read from your game files: the folders in `STARSPEED_DATA_LS` and
`STARSPEED_DATA_HS`, or `--data DIR`, or those set in `../starspeed-oracle/tools/oracle.env`. Without them the names
are generic.

## The editor

Six sections, each laid out for what it holds, each with its own colour:

| | Section | Shows |
|---|---|---|
| `1` | Supplies | Gauges for fuel, missile chassis, mining pods, data casings and the four resources |
| `2` | Engine Room | A board of every slot in the five ship systems, and one system's slots as a table |
| `3` | Spares | A grid: component by tier |
| `4` | Systems | Every star system with its bodies as a strip; where the ship is, surveys, deposits, colonies |
| `5` | Races | Met, treaty and standing, this cluster's races first |
| `6` | Expedition | What leads to the ending, and what the game will do next |

Arrows (or `h j k l`) only move. `+` and `-` change a value, `[` `]` by ten, `Space` flips or steps, `Enter` types a
number or picks from a list, `m` the most or the best, `0` zero or empty, `r` back to what the file holds. In
Systems, `a` puts the ship at a system and `c` sets the course. `/` finds (then `n`, `N`), `p` presets, `u` undo,
`U` redo, `w` write (the changes are shown first), `?` every key and sign, `q` quit. A `•` marks what is not yet
written. The window must be at least 80 x 24.

Colours follow the terminal: 256, 8 or none (`NO_COLOR` is honoured). `--color=256|8|none`, `--theme=light` for a
light background, `--ascii` if the signs do not line up.

## Command line

    ./saveed list
    ./saveed show FILE [supplies|engine-room|spares|systems|races|expedition]
    ./saveed set FILE fuel=500 pods=3 race.fel.standing=12 spare.fast-burner=20
    ./saveed preset FILE god ending
    ./saveed preset FILE friend --race fel
    ./saveed diff FILE OTHER
    ./saveed check FILE

`--dry-run` shows the changes without writing. Keys are the last column of `show`. Presets: `./saveed presets`.

## Safety

- Writing keeps the old file as `FILE.saveed-TIME.bak`.
- Only what you change is changed: a `.SAV` keeps every other byte.
- A file that changed on disk since it was read is not overwritten unasked.
- A running game that saves to the same name before loading it overwrites the edit.

## Limits

- The preset "friend" does not guarantee a race will trade: each race's conversation decides.
- The preset "ending" sets the conditions as the port and the original's code read them; reaching the ending from
  it has not been played through.
- A port save keeps no slot tier records, colony flag or trade prices, so those exist only for `.SAV` files.
- Trade prices cannot be edited.
- Bytes of the formats whose meaning is unknown are left alone.

## Tests

    cmake --build build -j6 --target saveed_tests saveed_ui_tests
    export SAVEED_SAVES=DIR[:DIR...] STARSPEED_DATA_LS=... STARSPEED_DATA_HS=...
    build/saveed_tests
    build/saveed_ui_tests

`saveed_tests` copies each `.SAV` it finds, checks that nothing changes unasked, applies edits and presets, loads the
result in the port, then edits the port's own save and loads that too. `saveed_ui_tests` draws every screen without
a terminal at three sizes and in plain ASCII, checks that every field can be reached and that arrows change nothing,
writes and undoes on copies, and presses 30,000 random keys on each save.
