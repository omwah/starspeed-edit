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

In the editor: `1`-`6` sections, arrows move and change, `Enter` types a number or picks from a list, `m` the most,
`p` presets, `/` search, `u` undo, `w` write, `?` all keys.

Sections: supplies (fuel, missile chassis, mining pods, data casings, resources), engine room (every slot by name),
spares, systems (where the ship is, surveys, deposits, colonies), races (met, treaty, standing), expedition (what
leads to the ending).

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

    cmake --build build -j6 --target saveed_tests
    SAVEED_SAVES=DIR[:DIR...] STARSPEED_DATA_LS=... STARSPEED_DATA_HS=... build/saveed_tests

The test copies each `.SAV` it finds, checks that nothing changes unasked, applies edits and presets, loads the
result in the port, then edits the port's own save and loads that too.
