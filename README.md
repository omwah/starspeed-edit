# starspeed-edit

`ss-edit` is a saved-game editor for *Lightspeed* (1990) and *Hyperspeed* (1991). It is meant for play testing:
it puts a game into the state you want to try, without playing up to it. It edits:

- the original games' `.SAV` files (both games);
- the JSON saves of `starspeed`, the modern recreation of both games (called "the port" below), of format
  version 1 or 2. A save is written back in the version it came in.

What can be changed:

- supplies: fuel, missile chassis, mining pods, data casings and the four resources in the hold;
- the engine room: what is fitted in every slot of the five ship systems, and the panels broken by ramming;
- the spares in the hold;
- where the ship is and where its course is set, and which systems are surveyed and
  which visited;
- the bodies of every system: planets and their kind, temperature and atmosphere, and the deposits and colony
  sites on them, mined or founded;
- each species: met, treaty signed, standing;
- what is carried: the philanthropy circuit, and in Hyperspeed the trade permit and the Trajans;
- the two flags that lead to the ending.

It also shows, without changing them, which species have been destroyed and what each one sells and buys.

Everything has a name, taken from your own game files. There is a full-screen editor and a command line, and
eight presets for the common cases (full supplies, best ship, near the ending and so on).

## Requirements

- Linux or another Unix-like system, and a terminal of at least 80 x 24.
- CMake 3.25 or later and a C++23 compiler (GCC 13 or later, Clang 17 or later).
- ncurses with wide characters (`libncurses-dev` on Debian and Ubuntu).
- A checkout of `starspeed`. The editor is built on its libraries, and they are built from that checkout as part
  of the editor's own build. `starspeed` does not have to be built first.
- EnTT, nlohmann/json and toml++, which `starspeed` needs. CMake uses installed copies if it finds them and
  downloads them otherwise, so the first configure needs the network unless they are installed.

SDL3 is not needed. The game files are not needed to build either; they give the names of components and species
(see "Names"), and what a saved game leaves out about the species (see "Species").

## Building

Put the `starspeed` checkout beside this folder, as `../starspeed`, or say where it is with `-DSTARSPEED_DIR`.
Then, in this folder:

    cmake -S . -B build
    cmake --build build --target ss-edit
    build/ss-edit --help

With `starspeed` somewhere else:

    cmake -S . -B build -DSTARSPEED_DIR=/path/to/starspeed

The program is `build/ss-edit`. It can be run from there, or copied or linked to a folder on your `PATH`. The
build type is `RelWithDebInfo` unless `-DCMAKE_BUILD_TYPE` says otherwise.

To configure without the network, point CMake at copies of the three libraries already on disk. A `starspeed`
checkout built with its `linux-debug` preset has them in `build/linux-debug/_deps`:

    deps=/path/to/starspeed/build/linux-debug/_deps
    cmake -S . -B build \
        -DFETCHCONTENT_SOURCE_DIR_ENTT=$deps/entt-src \
        -DFETCHCONTENT_SOURCE_DIR_NLOHMANN_JSON=$deps/nlohmann_json-src \
        -DFETCHCONTENT_SOURCE_DIR_TOMLPLUSPLUS=$deps/tomlplusplus-src

### The `ss-edit` script

The script `ss-edit` in this folder does the steps above and then runs the program with the arguments it was
given. It is a convenience and nothing depends on it:

- it takes the `starspeed` checkout from the variable `STARSPEED_DIR`, otherwise `../starspeed`;
- it uses the libraries in that checkout's `build/linux-debug/_deps` when they are there;
- it builds into `build/` on every run (which takes no time when nothing has changed), keeps the output in
  `build/last-build.log` and shows it only when the build fails.

## Starting

    build/ss-edit            pick a saved game from those found, then edit it
    build/ss-edit FILE       edit that file

With no file named, saved games are looked for in:

1. the port's folder of saves: `$XDG_DATA_HOME/starspeed`, otherwise `~/.local/share/starspeed`;
2. the game folders (see "Names");
3. the current folder.

`--saves DIR` names a folder to use in place of the port's, for example the one holding the original game's `.SAV`
files. It may be given more than once. Files ending in `.SAV` or `.json` are tried, and those that are saved games
are listed, newest first.

## Names

A saved game of the port carries the names of components, resources and species, and the resource goal of its
cluster, so the editor needs nothing else for it. A `.SAV`, or a port save made before the port wrote them (load it
and save it again), does not. For those, either name a port save of the same game:

    build/ss-edit --names-from ~/.local/share/starspeed/mygame.json OLD.SAV

or tell the editor where your game files are, in one of these ways:

- `--data DIR`, which may be given more than once:

      build/ss-edit --data /path/to/Hyperspeed FILE

- the variables `STARSPEED_DATA_LS` (Lightspeed) and `STARSPEED_DATA_HS` (Hyperspeed), or `STARSPEED_DATA`. Each
  holds one folder, or several separated by `:`:

      export STARSPEED_DATA_LS=/path/to/Lightspeed
      export STARSPEED_DATA_HS=/path/to/Hyperspeed

The resource goal is taken from the `--names-from` save too, where the `.SAV` does not hold it and both are in the
same cluster.

Each folder is the one that holds a game's program files. Folders given with `--data` are tried first, and the
first folder that holds the game of the save is used.

Without names from either, they are generic: `Burner Tier 3` for `Fast Burner`, `Species 5` for `Fel`. The
command-line keys are made from the names, so they change too: `spare.burner-tier-3`, `species.species-5.standing`.
`build/ss-edit show FILE` lists the keys as they are for you. Star systems are named in the save itself.

## The editor

Six sections, each laid out for what it holds, each with its own colour:

| | Section | Shows |
|---|---|---|
| `1` | Supplies | Gauges for fuel, missile chassis, mining pods, data casings and the four resources |
| `2` | Engine Room | A board of every slot in the five ship systems, and one system's slots as a table |
| `3` | Spares | A grid: component by tier |
| `4` | Systems | Every star system with its bodies as a strip; where the ship is, surveys and visits; each body |
| `5` | Species | Status, met, treaty and standing, this cluster's species first; what each trades |
| `6` | Expedition | What leads to the ending, what is carried, and what the game will do next |

The keys:

| Key | Does |
|---|---|
| Arrows, or `h` `j` `k` `l` | Move. They never change a value |
| `1` to `6`, `Tab`, `Shift-Tab` | Open a section |
| `+` `-` | Change a value by one step |
| `[` `]` | Change a number by ten |
| `Space` | Flip yes and no; step to the next choice |
| `Enter` | Type a number, or pick from a list |
| `m` | The most the game gives, or the best choice |
| `0` | Zero, empty, no; remove a planet or deposit |
| `r` | Back to what the file holds |
| `a` `c` | In Systems: put the ship at this system; set the course to it |
| `Enter`, `→` | In Systems: go from the list to a system's bodies, and from a body to its page |
| `t` | In Species: show what the species trades, or the table again (a window of 35 rows or more shows both) |
| `/` then `n` `N` | Find; next and previous match |
| `p` | Presets |
| `u` `U` | Undo, redo |
| `w` | Write. The changes are listed first, and nothing is written until you confirm |
| `R` | Read the file again from disk, for instance after the game has saved over it. Unwritten changes are dropped, after asking |
| `o` | Open another saved game, from the list. It asks first if there are changes not written; `q` there goes back |
| `?` | Every key and sign |
| `q` | Quit. It asks first if there are changes not written |

A `•` marks what is changed and not yet written. The line above the key bar shows the command-line key of the
field under the cursor, what the file holds and the values the field takes.

Colours follow the terminal: 256, 8 or none. `NO_COLOR` is honoured.

| Option | Variable | Does |
|---|---|---|
| `--color=256\|8\|none` | `SS_EDIT_COLOR` | Sets the number of colours |
| `--theme=dark\|light` | `SS_EDIT_THEME` | Chooses the colours for a dark or a light background |
| `--ascii` | `SS_EDIT_ASCII=1` | Plain characters only. Use it if the signs do not line up |

`docs/interface.md` shows every screen and explains every colour and sign.

## Species

A species is of the cluster you are in, or not here. One of the cluster is shown as:

| Status | Means |
|---|---|
| Alive | It has a star system that has not been taken |
| Destroyed | It has none left |
| Unknown | The save shows no system of it, and there are no game files to say whether it lived here |

This is the game's own rule. Some events remove every trace of a species from the save, and some species of a
cluster may never hold a system; the game files list who belongs to the cluster, and the game counts any of them
without a system as destroyed. Without the files, only a species the save still names as the owner of a system
can be shown as destroyed.

The trade page lists what a species sells and what it buys, with prices. A `.SAV` holds all of them. A port save
holds only the prices that have changed in play, so the rest need the game files. These are the standard prices:
some conversations offer their own, and whether a species will trade at all is up to its conversation.

Both need the game files named with `--data` or the variables (see "Names"), even when the save carries the names
itself. Status and prices cannot be edited.

## Command line

    build/ss-edit list
    build/ss-edit show FILE [supplies|engine-room|spares|systems|species|expedition]
    build/ss-edit set FILE fuel=500 pods=3 species.fel.standing=12 spare.fast-burner=20
    build/ss-edit preset FILE god ending
    build/ss-edit preset FILE friend --species fel
    build/ss-edit presets
    build/ss-edit diff FILE OTHER
    build/ss-edit check FILE

- `list` prints the saved games found, with the game, the format and where the ship is.
- `show` prints every field with its value and its key. The key is the last column.
- `set` takes any number of `KEY=VALUE`. A value is a number, a name as `show` prints it (in any case, with
  spaces or hyphens: `slot.thruster.6=fast-burner`), or `max`, `yes`, `no`.
- A body is set with the same command, from left to right, so make the planet before its deposit:
  `system.fel-colony.planet.9=terrestrial system.fel-colony.deposit.9.type=water`. The planet's key also takes
  `.temperature` and `.atmosphere`, and `system.fel-colony.deposit.9=mined` marks the deposit mined. `show` leaves
  out empty places and what a body cannot have as it is.
- `preset` applies one or more presets. `--species` takes a species' name or number.
- `diff` prints the fields that differ between two saves.
- `check` prints what is odd about a save. It ends with status 1 if anything is.
- `--dry-run` with `set` or `preset` prints the changes and writes nothing.

`set` and `preset` print each change as `Group, Label: old -> new`, then write the file.

| Exit status | Means |
|---|---|
| 0 | Done |
| 1 | `check` found something odd; or the editor found no saved game or could not open the file |
| 2 | The command line is wrong: an unknown option, key, value or preset |
| 3 | The file could not be written, or it changed on disk after it was read |
| 4 | The file cannot be read or is not a saved game this editor knows |

## Presets

| Name | In the editor | Does |
|---|---|---|
| `supplies` | Full Supplies | Fuel 500; missile chassis at least 10; mining pods at least 3 |
| `best` | Best Ship | Every slot holds the best component of its kind; broken panels mended |
| `repair` | Repair the Ship | Damaged slots are fitted again; broken panels mended |
| `spares` | Stock Spares | At least 10 of every spare and of data casings |
| `god` | Everything for the Ship | `supplies`, `best` and `spares` together |
| `survey` | Survey Every System | Every system marked surveyed |
| `friend` | Befriend a Species | The species is met, a treaty is signed, standing 12. Needs `--species` |
| `ending` | Near the Ending | Each resource raised to the goal; a colony founded if there is none; the ending's flags set; at least 1 mining pod |

`supplies`, `spares` and `ending` only raise counts, except that fuel is set to exactly 500. `friend` sets the
standing to 12 whatever it was. In the editor a preset is applied at once, its changes are listed, and `u` takes
it back; nothing is written until `w`.

## Safety

- Writing keeps the old file beside the new one as `FILE.ss-edit-TIME.bak`.
- The new file is written under another name and then takes the old one's place in one step, so a failed write
  leaves the old file whole.
- Only what you change is changed. A `.SAV` keeps every other byte. A port save keeps every other value, including
  the ones this editor does not know.
- A file that changed on disk after it was read is not overwritten. The editor asks first; the command line
  refuses.
- A file that is not a saved game of a known version is refused.

One thing the editor cannot guard against: a running game that saves to the same name before it has loaded the
edited file overwrites the edit. Load the file in the game first.

## Limits

- Trade prices and which species are destroyed can be seen but not edited.
- Only a terrestrial planet takes a temperature, an atmosphere and a deposit, as in every save examined.
  Making a planet something else removes them. A new terrestrial planet is Just Right with a Thin atmosphere.
- The star chart reaches bodies 1 to 10, so body 11 is given no new planet or deposit.
- How the original games and the port cope with bodies a game would not have made itself has not been tried by
  playing.
- The elapsed time, a system's owner and name, the cluster and the conversation stages cannot be edited.
- A port save keeps no slot tier records and no colony flag, so those exist only in `.SAV` files. It keeps only
  the trade prices that differ from the game's own.
- A port save that holds no ship has no engine room, spares or data casings to edit.
- The preset `friend` does not guarantee that a species will trade: each species' conversation decides.
- The preset `ending` sets the conditions as the port and the original's code read them. Reaching the ending
  from it has not been played through.
- Bytes of the formats whose meaning is unknown are left alone.
- There is no mouse support.

`docs/design.md` describes both formats and says exactly what each field changes in the file.

## Tests

The tests need saved games to work on. They copy each one before doing anything to it.

    cmake --build build --target ss_edit_tests ss_edit_ui_tests
    export SS_EDIT_SAVES=DIR[:DIR...]
    export STARSPEED_DATA_LS=... STARSPEED_DATA_HS=...
    build/ss_edit_tests
    build/ss_edit_ui_tests

`SS_EDIT_SAVES` names one or more folders of saved games. The copies and everything written go to the system's
temporary folder.

- `ss_edit_tests` takes each `.SAV` it finds. It checks that nothing changes unasked, applies edits and presets,
  writes the file, loads the result in the port, then edits the port's own save and loads that too. Without the
  game files the steps that need the port are left out.
- `ss_edit_ui_tests` takes each `.SAV` and `.json`. It draws every screen without a terminal at three sizes and in
  plain ASCII, checks that every field can be reached and that arrows change nothing, changes, undoes and writes
  on a copy, and presses 30,000 random keys.

Both end with status 0 only if at least one saved game was tried and nothing failed.
