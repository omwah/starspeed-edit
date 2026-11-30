# ss-edit: the saved-game formats, and what the editor changes

This document describes the two kinds of saved game that `ss-edit` opens, says where each editable value sits in
them, and explains what the editor writes when a value is changed. The README says how to use the program;
`interface.md` describes the full-screen editor.

Where this document and the source differ, the source is right.

Abbreviations:

- **LS**: Lightspeed (1990)
- **HS**: Hyperspeed (1991)
- **port**: `starspeed`, the modern recreation of both games
- **DS:xxxx**: an offset in the original program's data segment

Paths such as `engine/formats/original/sav.h` are in the `starspeed` checkout. Paths such as `src/save.cpp` are in
this repository.

Contents

1. Scope
2. The formats
3. What the editor changes
4. Names
5. How it is built
6. Presets
7. Command line
8. Safety
9. Tests
10. Known gaps and unverified points

---

## 1. Scope

The editor opens a saved game of any of these kinds:

- an original LS `.SAV` (version 1);
- an original HS `.SAV` (version 3);
- a port save (JSON) of either game, of format version 1 or 2 (§2.2).

It shows what matters to a player by name: supplies, engine-room components (with tier and working state), spares,
mining pods, resources, systems and their bodies, species (met, treaty, standing) and the conditions of the ending.
It also shows which species are destroyed and what each trades, without changing either.
These can be changed one at a time or with presets. The file is written back with everything else left exactly as
it was.

The editor does not:

- convert between the formats. The port does that itself: it loads a `.SAV` and can export one;
- change a game while it runs;
- give meanings to bytes that have not been decoded. Those are neither shown nor changed (§3.8).

---

## 2. The formats

### 2.1 Original `.SAV` (versions 1 and 3)

The game writes its state as raw blocks of memory, in a fixed order. There is no header beyond a version word and
there is no checksum. On loading, the game reads the version word first and refuses a file of another version:
1 for LS, 3 for HS. It checks nothing else.

The port's description of the layout is in `engine/formats/original/sav.h` and `sav.cpp`. The editor uses it to
find the blocks (`formats::parse_sav`, `formats::sav_field_shape`).

File layout:

```
offset 0      u16 version (1 = LS, 3 = HS)
offset 2      u16 N = number of systems
offset 4      N x 50-byte system records
              N x 36-byte system state
              N x 11-byte deposits
offset 4+97N  the blocks below, in order
```

All numbers are little-endian. The saves examined all have N = 19, which makes a version 1 file 4775 bytes and a
version 3 file 5217 bytes. The editor computes every offset from N and does not assume 19.

**Block table.** "rel" is the offset from 4+97N. "@19" is the offset in the file when N is 19. The DS columns
give the address the block is read from and written to in the original program. The "port name" column gives the
name in `original_save::field`. Several of those names are misleading; the meaning column gives the real one.

| # | port name | v1 shape | v3 shape | v1 rel / @19 | v3 rel / @19 | LS DS | HS DS | meaning |
|---|---|---|---|---|---|---|---|---|
| 0-2 | first/second/third_unknown | 2 each | same | 0 / 1847 | 0 / 1847 | 9F4B, A156, A15A | ABB2, ABB4, ABB8 | ship position x, y, z in space |
| 3 | current_system | 1 | 1 | 6 / 1853 | same | 616D | 65C9 | index of the system the ship is at |
| 4 | destination | 1 | 1 | 7 / 1854 | same | 616C | 65C8 | the chart cursor, which is the drive's destination |
| 5 | fuel | 2 | 2 | 8 / 1855 | same | B678 | C343 | fuel |
| 6 | engine_class (misnamed) | 2 | 2 | 10 / 1857 | same | B671 | C33D | **mining pods** |
| 7 | score (misnamed) | 4 | 4 | 12 / 1859 | same | 9A80 | C347 | **elapsed time** (TIME on the status page) |
| 8 | score_pending | 2 | 2 | 16 / 1863 | same | B675 | C340 | time since the last visit home, not yet added to #7 |
| 9 | stage (misnamed) | 2 | 2 | 18 / 1865 | same | 9EDC | ABB6 | index of the current or last species |
| 10 | missiles | 2 | 2 | 20 / 1867 | same | B67A | C345 | missile chassis |
| 11 | unknown_d | 2 | 2 | 22 / 1869 | same | 617E | 65E2 | unknown |
| 12 | unknown_e | 2 | 2 | 24 / 1871 | same | 9EE3 | ABBF | in-battle flag: when it is not zero the game refuses to load or save |
| 13 | unknown_f | 2 | 2 | 26 / 1873 | same | 9EE1 | ABBD | unknown |
| 14 | unknown_g | 2 | 2 | 28 / 1875 | same | 035C | 03C0 | HS: the flag that a colony has been founded, read by the ending check. LS: 0 in every save examined |
| 15 | triple | 2x3 | 2x3 | 30 / 1877 | same | 6172 | 65CE | the resource goal for each cluster index (0, 5, 10) |
| 16 | prices | 46x17 | 46x29 | 36 / 1883 | 36 / 1883 | 6950 | 6D4A | trade rows, one for each species from number 2 |
| 17 | words_14 | 2x14 | 2x14 | 818 / 2665 | 1370 / 3217 | A13A | B00D | unknown |
| 18 | resource_counts | 2x4 | 2x4 | 846 / 2693 | 1398 / 3245 | 0354 | 03B8 | resources in the hold: RADIOACTIVE, WATER, ORGANIC, METAL |
| 19 | kind_group (misnamed) | 1x11 | 1x11 | 854 / 2701 | 1406 / 3253 | 5EC8 | 6324 | the engine room's install selector: for each column, the spare row (tier−1) it fits next |
| 20 | kind_counts | 1x11 | 1x11 | 865 / 2712 | 1417 / 3264 | 5E58 | 62B4 | the number fitted of each component column |
| 21 | spares | 2x33 | 2x33 | 876 / 2723 | 1428 / 3275 | 5E64 | 62C0 | spares in the hold: 3 rows (tiers) x 11 columns |
| 22 | species_records | 29x17 | 29x29 | 942 / 2789 | 1494 / 3341 | 9F4D | far pointer at A33C | species records, from number 2 |
| 23 | species_records_b | 23x17 | 23x29 | 1435 / 3282 | 2335 / 4182 | ADE2 | far pointer at A33E, +0x349 | counters for each species since matters were last settled |
| 24-29 | byte_a..f | 1 each | same | 1826 / 3673 | 3002 / 4849 | 9ED7-9EDB, 9EDE | B045, BA0C, BC33, C33C, C33F, C342 | conversation stages and the like |
| 30-34 | ship_group_0..4 | 30, 36, 39, 39, 21 | same | 1832 / 3679 | 3008 / 4855 | 538C, 53AA, 53CE, 53F6, 541E | 57E8, 5806, 582A, 5852, 587A | engine-room slots: fitted[n], working[n], hit[n] |
| 35 | eight_words | 2x8 | 2x8 | 1997 / 3844 | 3173 / 5020 | E3CD | C35B | the 8 panels that ramming can break ("flash") |
| 36-40 | hold_a..e (misnamed) | 16x{12,13,13,7,10} | 2x{12,13,13,7,10} | 2013 / 3860 | 3189 / 5036 | 5434, 54F4, 55C4, 5694, 5704 | 589E, 595E, 5A2E, 5AFE, 5B6E | slot records of groups 1, 2, 3, 4, 0 (§3.2) |
| 41 | last_system_state (misnamed) | 2 | 2 | 2893 / 4740 | 3299 / 5146 | A172 | B043 | cluster index |
| 42 | long_a | 4 | 4 | 2895 / 4742 | 3301 / 5148 | E3C9 | F09E | a mark of the last contact with the Jot (the port's `jot.last_contact`) |
| 43-48 | long_b, word_c, long_d, word_e, long_f, word_g | 4, 2, 4, 2, 4, 2 | same | 2899 / 4746 | 3305 / 5152 | from 5102 | from 552A | unknown, except word_c: the last species spoken of |
| 49 | long_h | 4 | 4 | 2917 / 4764 | 3323 / 5170 | 802C | 87CE | a mark of the last contact with the Fel (the port's `fel.last_contact`) |
| 50 | long_i | 4 | 4 | 2921 / 4768 | 3327 / 5174 | 82AA | 8A4C | a mark the port calls `score.last` |
| 51 | byte_j | 1 | 1 | 2925 / 4772 | 3331 / 5178 | 030E | 0372 | unknown |
| 52 | congratulated | 2 | 2 | 2926 / 4773 | 3332 / 5179 | 6180 | 65E4 | the page of the goals met has been read (it gates the LS ending) |
| 53-62 | (v3 only) | none | 4, 4, 3, 3, 4, 4, 3, 3, 4, 4 | none | 3334 / 5181 | none | 8B92 to 8BB6 | the Humans' installations; every second block is what has been given to one |

The version 1 blocks end at rel 2928 and the version 3 blocks at rel 3370. With N = 19 that is 4775 and 5217
bytes, the sizes of real files.

**The system record** (50 bytes):

| bytes | contents |
|---|---|
| 0-5 | x, y, z (three i16) |
| 6-9 | reserved |
| 10 | owner: 0 no one, 1 human, 2 to 18 the species of LS, 2 to 30 those of HS |
| 11-13 | three header bytes. Byte 12 is the row of the deposit table that the original reads for this system. In every save examined the row equals the system's index |
| 14-43 | name: text ended by a NUL, then padding |
| 44-49 | six trailer bytes, below |

The padding after a name is not always the same: a system the game has renamed is padded with NULs, others with
spaces. The editor never writes a name, so the padding stays as it is.

The trailer bytes:

| byte | meaning |
|---|---|
| 0 | unknown (a small number, 0 to 6) |
| 1 | visited. The port sets it on arrival, and its chart uses it to decide whether a system is named |
| 2 | surveyed. Mining is refused with "system not yet surveyed" while it is 0 |
| 3 | taken or destroyed (the system is then named "FORMER ..."). A species is destroyed when none of its systems has 0 here (§3.6) |
| 4 | 0 in every save examined |
| 5 | kind: 2 home world, 1 colony, 255 neither |

**Deposits** (11 bytes for each system, one for each body):

- 0xFF means no deposit.
- Otherwise the low four bits are the type, and 0x10 is added once the deposit has been mined.
- Types 0 to 3 are the resources in the order of the hold: RADIOACTIVE, WATER, ORGANIC, METAL. Mining adds one of
  that resource to the hold.
- Type 4 is a colony site. **0x14 is a colony that has been founded**, which is what the ending counts.

**System state** (36 bytes for each system). The first 33 are three rows of eleven, one byte for each body:

| bytes | row | values |
|---|---|---|
| 0-10 | temperature | 0 too hot, 1 just right, 2 cold, 3 too cold; 255 none |
| 11-21 | atmosphere | 0 poison, 1 oxygen, 2 thin, 3 none; 255 none |
| 22-32 | kind of planet | 0 terrestrial, 1 asteroid belt, 2 Jovian, 3 extra star; 255 no planet |

The names are those of the program's star chart (`chart.info_names` in the manifest). In the saves examined only a
terrestrial planet has a temperature, an atmosphere and a deposit. The port's chart reads bodies 1 to 10 and no
further, though some systems hold a planet at body 11. Byte 34 is set to 255 when the species of a system has been
contacted. Bytes 33 and 35 are not known.

### 2.2 Port save (JSON)

The port writes its saves with `campaign::save_to` (`games/common/campaign/campaign_save.cpp`) on top of
`save::write_save` (`engine/save/save.cpp`).

- **Text**: the document is written with keys sorted, an indent of two spaces and no newline at the end. The
  editor writes the same way, so a file it has not changed comes out byte for byte as it went in.
- **Where the files are**: the folder given to the port with `--save-dir`, otherwise `$XDG_DATA_HOME/starspeed`,
  otherwise `~/.local/share/starspeed`. The quick save is `quicksave.json` and a named save is `<name>.json`.
  The port's own load dialog also lists the `.SAV` files in that folder.

Document shape:

```
{
  "cluster": <int, cluster index>,
  "entities": [ { "<component>": ..., ... }, ... ],
  "format": "starspeed-save",  "version": 2,
  "game": "lightspeed-1990" | "hyperspeed-1991" | "hyperspeed-gog",
  "mods": [ {"id", "version"} ],  "tick": <u64>,
  "ship": { "raw": [167 ints], "kinds": [11], "spares": [33], "flash": [8],
            "space": [3], "adrift": bool, "from": <int system index or -1> }
}
```

Components:

| component | fields |
|---|---|
| `star_system_info` | `{name, x, y, z, species, kind, header_reserved[4], header_fields[3], trailer[6], index}` |
| `system_deposits` | `[11]` |
| `system_state` | `[36]` |
| `location` | `{system: <entity index>}` |
| `variables` | `{name: int64}` |
| `player_tag` | `{}` |
| `ship_cargo` | `{components[18], resources[4], fuel, missiles}` |
| `mining_hold` | `{pods, stock[5]}` |

Notes:

- A star system is an entity with `star_system_info`, `system_deposits` and `system_state`. Its `index` is its
  place in the cluster's table, which is the order the editor shows the systems in.
- The player is the entity with `player_tag`. Its `variables` hold the game's named variables, among them:
  - `score.total` (the elapsed time), `status.congratulated` and `chart.selected`;
  - `treaty.<n>` for each species number;
  - `species.<n>.<field>` for the bytes of each species' record (§3.6);
  - `sav.<block>.<byte>` for the `.SAV` blocks the port does not use itself, kept so that it can export them again.
- The names of variables come from `games/common/world/world_fields.json`. A save written by an older port may
  hold a variable under the name `raw.<hex address>`; the editor reads and writes it under that name.
- `ship.raw` is the five slot groups as the game holds them in memory. That is the 165 bytes of blocks 30 to 34
  with one spare byte after group 2 and one after group 3.
- Components and values the editor does not know are kept and written back.

**Versions.** The document above is version 2. Version 1 differs only in names: where version 2 says "species",
version 1 says "race" (`star_system_info.race`, the variables `race.<n>.<field>`, `about.race_names`). The editor
reads both and writes a save in the version it came in, so a version 1 save stays one until the port saves over it.
To check a version 1 document with the port's reader, a copy of it is first converted with the port's own
`games::old_names::convert_version_1_save`.

---

## 3. What the editor changes

Each field has a key, used on the command line and shown in the editor. In the tables below, ".SAV" gives the
block of §2.1 and "port" the place in the JSON document. "player" is the entity with `player_tag`.

"`m` gives" is what the `m` key and the value `max` set. It is what the game itself would give, not the limit of
what the editor accepts.

### 3.1 Supplies

| Field | Key | .SAV | Port | Takes | `m` gives |
|---|---|---|---|---|---|
| Fuel | `fuel` | block 5, u16 | player `ship_cargo.fuel` | 0 to 500 | 500 |
| Missile Chassis | `missiles` | block 10, u16 | player `ship_cargo.missiles` | 0 to 99 | 10 |
| Mining Pods | `pods` | block 6, u16 | player `mining_hold.pods` | 0 to 99 | 3 |
| Data Casings | `casings` | block 21, cell 10 | `ship.spares[10]` and player `ship_cargo.components[17]` | 0 to 999 | 10 |

- The home base fills the tanks to 500 and gives 10 missile chassis and 3 mining pods.
- Missiles, kamikazes and fighters are all built on missile chassis, so there is no separate count of fighters or
  kamikazes.
- The game only asks for one mining pod or more when mining. It never gives more than 3 itself. HS has been played
  with 10 without trouble.
- Data casings are item 17 of the trade list, the disks the home base trades in. The game keeps them in the spares
  table, in the cell of row 0, column 10. (The port's code calls this cell the "armour reserve".) The home base
  adds to them on a visit.
- A port save holds the data casings twice. The editor writes both (§3.3).
- A port save with no ship has no Data Casings field.

The elapsed time (blocks 7 and 8) is not offered. The status page shows it in months: the value divided by 12,
with one decimal place.

### 3.2 Engine room: components, tiers, working and damaged

Structure:

- The ship has five groups of slots. The editor calls them by the names of the ship's systems in the manual.
- Each group holds three arrays of n bytes, one after the other: `fitted[n]`, `working[n]`, `hit[n]`.
- `fitted` is 0 when the slot is empty, otherwise the tier, 1 to 3.
- `working` is worked out from the rest. It is the fitted value, set to 0 where a part lacks the parts it hangs
  on. The rules are the port's `ship_systems::refresh` (`games/common/combat/ship_systems.cpp`). The editor runs
  them after every change to a slot.
- `hit` is 1 when the slot has been knocked out.

Each slot takes one kind of component, called its column here because it is the column of the spares table.

| group | ship system | key part | n | slot → column |
|---|---|---|---|---|
| 0 | Thruster Bay | `thruster` | 10 | 0,1 → 4 Secondary · 2,3 → 0 Turbine · 4,5 → 7 Converter · 6-9 → 1 Burner |
| 1 | Screen Generators | `screen` | 12 | 0-2 → 5 Radiator · 3-5 → 2 Accelerator · 6-8 → 7 Converter · 9,10 → 6 Linkage · 11 → 4 Secondary |
| 2 | Blaster Turret Bay | `blaster` | 13 | 0-3 → 3 Blaster · 4-7 → 6 Linkage · 8-11 → 5 Radiator · 12 → 8 Targeter |
| 3 | Spindrive | `spindrive` | 13 | 0-5 → 0 Turbine · 6-11 → 2 Accelerator · 12 → 9 Navigator |
| 4 | Main Gun | `gun` | 7 | 0,1 → 6 Linkage · 2 → 4 Secondary · 3 → 7 Converter · 4 → 0 Turbine · 5 → 2 Accelerator · 6 → 5 Radiator |

The map from slot to column was read from the slot records of real saves (below) and is the same in both games.
The names of the ship's systems are a match of the components each group holds against the manual's list of
systems; the match is an inference (§10).

**Tiers of each column:**

| column | tiers |
|---|---|
| 1 Burner | 3 (Normal, Maneuverable, Fast) |
| 3 Blaster | 2 (Normal, High Energy) |
| 4 Secondary | 2 (Normal, Neutron) |
| 8 Targeter | 3 (Cody, Hickock, Oakley) |
| 9 Navigator | 2 (Vespucci, Magellan) |
| all others | 1 |

**Slot records** (blocks 36 to 40, a `.SAV` only). There is one record for each slot, in five blocks for groups
1, 2, 3, 4, 0 in that order.

- **Version 1**: 16 bytes.
  - +0 to +7: the box on the engine-room screen that is clicked;
  - +8: unknown;
  - +10: u16, the DS address of the slot's fitted byte;
  - +12: u16, the DS address of its hit byte;
  - +14: the column;
  - +15: the spare row the fitting came from (tier−1).
- **Version 3**: 2 bytes. HS saves only bytes +14 and +15 of each record: byte 0 is the column and byte 1 is
  tier−1.

Within a group the records are not in slot order. Record i of a group belongs to this slot (`record_slot` in
`src/save.h`):

| group | slot of record 0, 1, 2 ... |
|---|---|
| 0 | 3, 2, 0, 1, 8, 9, 6, 7, 5, 4 |
| 1 | 2, 0, 1, 5, 3, 4, 8, 6, 7, 10, 9, 11 |
| 2 | 11, 10, 8, 9, 3, 0, 2, 1, 7, 6, 4, 5, 12 |
| 3 | 12, 0, 2, 1, 3, 4, 5, 6, 7, 8, 9, 10, 11 |
| 4 | 0, 1, 2, 3, 4, 5, 6 |

The column byte of a record never changes. `ss-edit check` reports a record whose column is not the one in the
table above.

**The count fitted of each column** (block 20; port `ship.kinds`): `kind_counts[c]` is the number of slots of
column c that are fitted, for c = 0 to 9. The game keeps this up to date as parts are fitted, removed and knocked
out. `kind_counts[10]` has no slots: it is 0 in LS saves and 15 in HS saves, and the editor leaves it alone.

**What the editor does.** A slot is a field with the key `slot.<system>.<n>`, n counted from 0. It takes
`Damaged`, `Empty` or one of the tiers its column has, by name.

| Set to | fitted | hit | slot record's tier byte |
|---|---|---|---|
| a tier t | t | 0 | t−1 |
| Empty | 0 | 0 | unchanged |
| Damaged | 0 | 1 | unchanged |

After any of these the editor counts the fitted slots of columns 0 to 9 again into `kind_counts`, and runs
`refresh()` to rebuild every `working` byte. So one change can alter the working state of other slots: a blaster
stops working when the linkage it hangs on is damaged.

A slot is shown as:

| State | Means |
|---|---|
| Working | fitted, and `working` is not 0 |
| Not Working | fitted, but `working` is 0: something it hangs on is missing |
| Damaged | not fitted, and `hit` is 1 |
| Empty | not fitted, and `hit` is 0 |

**Panels broken by ramming** (block 35; port `ship.flash`; 8 words, each 0 or 1). A lit place cannot be fitted in
the engine room. The field `panels` shows how many are lit and takes one value, `None`, which sets all 8 to 0.

**The install selector** (block 19) is not changed by the editor.

### 3.3 Spares in the hold

- **.SAV**: block 21, 33 words. The cell of a spare is row × 11 + column, where row is tier−1.
- **Port**: `ship.spares[33]`, indexed the same way, and also the player's `ship_cargo.components[18]`, indexed
  by item. The port copies one into the other in both directions, so the editor writes both.

The cell of each item is the same in both games (the table `trade.item_slot` in the game's data):

| item | name | cell | | item | name | cell |
|---|---|---|---|---|---|---|
| 0 | Turbine | 0 | | 9 | Radiator | 5 |
| 1 | Normal Burner | 1 | | 10 | Linkage | 6 |
| 2 | Maneuverable Burner | 12 | | 11 | Converter | 7 |
| 3 | Fast Burner | 23 | | 12 | Cody Targeter | 8 |
| 4 | Accelerator | 2 | | 13 | Hickock Targeter | 19 |
| 5 | Normal Blaster | 3 | | 14 | Oakley Targeter | 30 |
| 6 | High Energy Blaster | 14 | | 15 | Vespucci Navigator | 9 |
| 7 | Normal Secondary | 4 | | 16 | Magellan Navigator | 20 |
| 8 | Neutron Secondary | 15 | | 17 | Data Casings | 10 |

A spare is a field with the key `spare.<name>`, for example `spare.fast-burner`. It takes 0 to 999, and `m` gives
10. The cells that stand for a tier a column does not have are not fields and stay as they are.

### 3.4 Resources

| Field | Key | .SAV | Port | Takes | `m` gives |
|---|---|---|---|---|---|
| Radioactive, Water, Organic, Metal in the hold | `radioactive`, `water`, `organic`, `metal` | block 18, four u16 | player `ship_cargo.resources[4]` | 0 to 999 | the goal |

The goal is how many of each resource the expedition asks for:

- in a `.SAV`, entry number "cluster index" (block 41) of block 15, which holds 0, 5 and 10. HS asks 9 in
  cluster 3 and 4 in cluster 4 (the program's own entries, not in the file);
- in a port save, `about.resource_goal`, which the port writes. An older port save is worked out: 5 in cluster 1
  and 10 in cluster 2 (HS adds `goal.raise` there); HS asks 9 in cluster 3 and 4 in cluster 4.

A port save also holds `about.item_names` (23, by item number) and `about.species_names` (from number 2; `race_names` in version 1), which the
editor uses in place of the game files.

A port save also has `mining_hold.stock[5]`, the port's own tally of what has been mined. It is not the hold, and
the editor leaves it alone.

### 3.5 The ship's place, the star systems, surveys and bodies

| Field | Key | .SAV | Port |
|---|---|---|---|
| Ship Is At | `at` | block 3: the system's index. Blocks 0 to 2 are set to the system's x, y and z | player `location.system`: the system's entity. `ship.space` is set to its x, y, z and `ship.adrift` to false |
| Course Set To | `course` | block 4: the system's index | player variable `chart.selected`: the index plus 1 |
| Surveyed | `system.<name>.surveyed` | trailer byte 2 of the system's record | `star_system_info.trailer[2]` |
| Visited | `system.<name>.visited` | trailer byte 1 of the system's record | `star_system_info.trailer[1]` |
| Planet | `system.<name>.planet.<body>` | state byte 21 + body | `system_state[21 + body]` |
| Temperature | `system.<name>.planet.<body>.temperature` | state byte body − 1 | `system_state[body − 1]` |
| Atmosphere | `system.<name>.planet.<body>.atmosphere` | state byte 10 + body | `system_state[10 + body]` |
| Deposit | `system.<name>.deposit.<body>.type` | the low four bits of the body's deposit byte | `system_deposits[body−1]` |
| Mining or Colony | `system.<name>.deposit.<body>` | bit 0x10 of the same byte | the same |

- `at` and `course` take a system's name. The ship's position in space is moved with it; otherwise the port would
  take the ship to be adrift between systems.
- `<name>` is the system's name as the save holds it, in lower case with hyphens: `system.planet-1342.surveyed`.
  When two systems have the same name, the second is `<name>-2`.
- `<body>` is 1 to 11, and all eleven have all five fields, whether anything is there or not.
- **Planet** takes `No Planet`, `Terrestrial`, `Asteroid Belt`, `Jovian` or `Extra Star`. A change to terrestrial
  sets the temperature to Just Right and the atmosphere to Thin. A change to anything else sets both to 255 and the
  deposit byte to 0xFF.
- **Temperature** and **Atmosphere** can be set only on a terrestrial planet.
- **Deposit** takes `Nothing`, one of the four resources or `Colony Site`. Changing it writes a deposit that has not
  been mined. A deposit can be added only on a terrestrial planet; one the file holds elsewhere can be changed or
  removed.
- **Mining** takes `Not Mined` or `Mined`; for a colony site it is called **Colony** and takes `No Colony` or
  `Colony Founded`. It sets or clears the 0x10 bit, and can be set only where there is a deposit.
- Body 11 is given no planet it did not have when the file was read, and no deposit, because the port's chart stops
  at body 10.

Not offered: the other bytes of the system state, the cluster index (another cluster would need another table of systems), a system's name and owner,
and whether a system has been taken.

### 3.6 Species

A species record is 29 bytes. There is one for each species from number 2: 17 in LS (numbers 2 to 18) and 29 in HS
(numbers 2 to 30). Record r is species r+2.

| .SAV | Port |
|---|---|
| block 22, record r at r × 29 | player variables `species.<n>.<field>`, n being the species' number |

| byte | name | meaning | the editor |
|---|---|---|---|
| 0 | stage | the stage of the conversation | leaves it |
| 1 | standing | the species' standing with you. The game keeps it between 1 and 24 | `species.<name>.standing`, 0 to 24, `m` gives 12 |
| 2-4 | fights_0..2 | fights won at the home world, at a colony, in space | leaves them |
| 5 | encounters | | leaves it |
| 6 | contacts | | leaves it |
| 8 | treaty | 1 when a treaty is signed | `species.<name>.treaty`, yes or no. In a port save `treaty.<n>` is set too |
| 10 | met | 1 when the species has been met. The name of a hostile ship is shown only then | `species.<name>.met`, yes or no |
| others | | flags of single species | leaves them |

- **What a standing means is the species' own.** Each species' conversation decides what to do with it. The Fel, for
  one, offer trade at a standing of 7 to 18, refuse it at 19 to 24, and say something else at 6 or below. This is
  why the preset `friend` cannot promise trade (§6).
- **Counters** (block 23, 23 bytes for each species): not offered.
- **Trade prices** (block 16, one row of 46 bytes for each species from number 2): bytes 0 to 22 are what the species
  sells item k for (0: it does not sell it); bytes 23 to 45 are what it pays for it (0: it does not buy it). The
  items are 0 to 17 the components and data casings, 18 fuel, 19 to 22 the resources. A port save holds, under
  `prices`, the rows that differ from the program's, keyed by the species' number less 2; the others are the
  program's (`trade.price` in the manifest). Prices are shown and cannot be edited. The special prices of some
  conversations are not in either place and are not shown.
- **Status** (`species.<name>.status`, shown only): Alive when some system has the species as its owner and trailer
  byte 3 at 0. Otherwise Destroyed when some system still names it as owner, or when the program's table of who
  lives where (`ending.presence`: a byte for each cluster index, 3 in LS and 5 in HS, for each species from number 2)
  lists it for this cluster. Otherwise Not Here, or Unknown when the table was not read. This is the port's rule
  on its status page. The same test decides which species are "In This Cluster": those Alive or Destroyed.

### 3.7 The conditions of the ending

**LS.** As the port reads it, the ending starts when the ship arrives at a system that holds a founded colony
(a deposit of 0x14) while the congratulation page has been read. That page is offered on the status screen when
all four resources have reached the goal and at least one colony exists. Reading it sets `congratulated`
(block 52; port variable `status.congratulated`).

**HS.** After a mining action the game checks that:

- each of the four resources (DS:03B8) has reached the goal of the cluster (DS:65CE indexed by DS:B043), and
- the colony flag (DS:03C0, block 14) is not 0.

If both hold, the ending starts.

The fields:

| Field | Key | Where | Takes |
|---|---|---|---|
| Goals Page Has Been Read | `congratulated` | block 52; port `status.congratulated` | yes or no |
| A Colony Has Been Founded | `colony-flag` | block 14 of an HS `.SAV` only | yes or no |
| Resource Goals Met | none | worked out: how many of the four resources have reached the goal | shown only |
| Colonies | none | worked out: the number of deposits of 0x14 | shown only |

A port save keeps no colony flag: the port counts the founded colonies instead. An LS `.SAV` has block 14 too, but
the editor offers the flag only for HS.

**Carried.** What the status page lists as cargo besides mining pods is kept in bytes of species' records (§3.6),
which in a port save are variables with names of their own:

| Field | Key | Species, byte | Port | Takes | In use |
|---|---|---|---|---|---|
| Philanthropy Circuit | `circuit` | 10, 14 | `carries_item` | 0 to 255, `m` gives 1 | cluster 2 on |
| Trade Permit | `trade-permit` | 28, 13 | `hs_has_trade_permit` | yes or no | HS cluster 4 |
| Trajans Aboard | `trajans` | 23, 13 | `hs_has_trajans` | yes or no | HS clusters 3 and 4 |

The Expedition screen and `show` leave out an item that is not in use in the save's cluster and not held. `set`
takes it all the same. The circuit is a count: buying one adds 1. One conversation leaves 255, which the status
page still shows as carried. The five finished installations of HS cluster 3 are not offered: the port works them
out again from what has been handed over.

### 3.8 What is left alone

Neither shown nor changed:

- blocks 9, 11 to 13, 17, 23 to 29, 42 to 51 and 53 to 62;
- the elapsed time (blocks 7 and 8);
- the trade prices (block 16) and the install selector (block 19);
- bytes 33 to 35 of the system state, the header bytes of a system record and its trailer bytes 0, 1, 3, 4 and 5;
- `kind_counts[10]`;
- every byte of a species record other than 1, 8 and 10 and the three of what is carried (§3.7).

There is no player's score in a save. Block 7, which the port calls `score`, is the elapsed time. The PERFORMANCE
RATING of the status page is worked out when the page is drawn.

---

## 4. Names

The names of components, resources and species come from the game's own files, read when the editor starts. The
steps are the port's own (`campaign::load`):

1. open the game's folder (`vfs::directory_source::open`);
2. recognise the game and its release (`import::detect_game`);
3. build the program's image from its EXE (`formats::build_program_image`);
4. read the content the release's manifest points at (`import::shipped_manifest`, `import::extract_content`).

| names | id in the manifest | LS DS | HS DS | what they are |
|---|---|---|---|---|
| 23 items | `item.name.0` to `.22` | 6C5E | 7280 | the 17 components, DATA CASINGS, FUEL, and the 4 resources. The same in both games |
| species | `species.name.0` to `.16` (LS), `.28` (HS) | 02EA | 0336 | number 2 onward. HS has the 17 species of LS and 12 more |
| systems | none | | | the save itself: the name field of the system record, or `star_system_info.name` |

Which folders are tried is described in the README ("Names"). The first folder that holds the game of the save is
used.

The games hold names in capitals. The editor shows them in proper case (`FAST BURNER` becomes `Fast Burner`); the
rules are in `interface.md` §6. Number 0 is shown as `No One` and number 1 as `Human`.

The editor's own names:

- the kind of component of a slot or a row of spares: Turbine, Burner, Accelerator, Blaster, Secondary, Radiator,
  Linkage, Converter, Targeter, Navigator. These are the manual's words;
- the ship's systems (§3.2);
- a slot's label: the kind and a number counted within the ship system, as in `Burner 3`.

**Without the game files** the editor holds none of the games' own names. A component is then the kind with its
tier (`Burner Tier 3`), a species is `Species 5`, and the resources are Radioactive, Water, Organic and Metal.

**Keys** are made from names: lower case, with everything that is not a letter or a digit turned into a hyphen.
So keys made from the game's names are different from keys made from the generic ones. Values typed on the command
line are compared the same way, which is why `fast-burner`, `"Fast Burner"` and `FAST BURNER` all mean the same.

---

## 5. How it is built

### 5.1 `starspeed` as a library

The editor is a C++23 program that links the port's CMake targets. The port has no install rules, so it is taken
in as a subdirectory:

```cmake
set(STARSPEED_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../starspeed" CACHE PATH "starspeed checkout")
set(STARSPEED_BUILD_TESTS OFF CACHE BOOL "" FORCE)
add_subdirectory(${STARSPEED_DIR} starspeed EXCLUDE_FROM_ALL)   # only what is linked gets built
```

What comes with it:

- EnTT, nlohmann/json and toml++. The port's build takes each from `find_package` if it is installed and
  downloads it otherwise.
- To build with no network, point CMake at copies already on disk with `-DFETCHCONTENT_SOURCE_DIR_ENTT=...`,
  `..._NLOHMANN_JSON=...` and `..._TOMLPLUSPLUS=...`. The `ss-edit` script does this by itself when the
  `starspeed` checkout has a `build/linux-debug` folder.
- SDL3 is not needed. Only the port's window, sound and input use it, and the editor links none of them.

The editor builds against whatever the `starspeed` checkout holds. After updating `starspeed`, run the tests
(§9): they load edited saves in the port itself.

### 5.2 The parts

| Target | Sources | What it is |
|---|---|---|
| `ss_edit_core` | `src/save.cpp`, `src/model.cpp`, `src/text.cpp` | The two formats seen as one saved game; the fields, the presets and the checks; finding saves and names; proper case |
| `ss_edit_ui` | `src/ui/` except `terminal.cpp` | The screens. They are drawn to a grid of cells and know nothing of ncurses, so they can be tested without a terminal |
| `ss-edit` | `src/main.cpp`, `src/tui.cpp`, `src/ui/terminal.cpp` | The command line, and the one part that talks to ncurses |
| `ss_edit_tests` | `tests/ss_edit_test.cpp` | Tests of the core. Links the port's whole campaign, to load edited saves in it |
| `ss_edit_ui_tests` | `tests/ui_test.cpp` | Tests of the screens |

`ss_edit_core` links `starspeed::formats`, `save`, `import`, `vfs`, `game_world`, `game_trade`, `game_survey` and
`game_combat`. The editor itself does not link the port's campaign, screens or user interface, which would bring
in drawing, input and sound.

In the source:

- `save_file` (`src/save.h`) is a saved game in either format. It has two implementations in `src/save.cpp`:
  one keeps the bytes of a `.SAV` and changes bytes in place; the other keeps the JSON document and changes
  values in place.
- `fields_of` (`src/model.h`) lists every field of a save: its section, group, key, label, the values it takes,
  and how to read and set it. The command line and all the screens work from this one list.
- `apply_preset`, `problems` (what `check` prints) and `changes` (what `diff` and the write confirmation print)
  are in `src/model.cpp`.

### 5.3 What is used from `starspeed`

| For | From `starspeed` | Note |
|---|---|---|
| Reading a `.SAV` | `formats::parse_sav`, `formats::sav_field_shape` | Used to check the file and to find each block. The file is not written with `formats::write_sav`: the editor changes bytes in the file as it was read |
| Reading a port save | `save::read_save` with `games::world_serializers()`, into a scratch registry | Used only to check that the port would accept the document. The editor changes the JSON document itself |
| Variable names | `common::species_field`, `common::variable_address` | The names of a species' bytes, and the older `raw.<hex>` names |
| Version 1 port saves | `games::old_names::convert_version_1_save` | Only on the copy given to the reader (§2.2) |
| The ship | `combat::ship_systems`: `raw`, `kind_counts`, `spares`, `flash`, `fitted_at`, `working_at`, `stamp_at`, `refresh()` | The slot → column map, the order of the slot records and the item → cell table are not public in the port, so the editor has its own copies (`src/model.cpp`, `src/save.h`) |
| Names | `vfs`, `import::detect_game`, `formats::build_program_image`, `import::shipped_manifest`, `import::extract_content` | §4 |
| Deposits | the constants of `games/common/survey/survey.h` | |
| Loading a save as the game does | `campaign::load`, `import_original_save`, `load_from`, `save_to` | In the tests only |

---

## 6. Presets

A preset is a fixed set of changes. In the editor it is one step for undo.

| Name | Title in the editor | What it does |
|---|---|---|
| `supplies` | Full Supplies | Fuel = 500. Missile chassis raised to 10 and mining pods to 3, if they are lower |
| `best` | Best Ship | Every slot is fitted with the highest tier of its column, with `hit` 0 and the slot record's tier byte to match. All 8 panels are mended. The counts and the working bytes are rebuilt |
| `repair` | Repair the Ship | Every damaged slot (not fitted, `hit` 1) is fitted again. The tier is the one its slot record remembers; in a port save, which keeps no slot records, it is tier 1. All 8 panels are mended |
| `spares` | Stock Spares | Each of the 17 spares and the data casings is raised to 10, if it is lower |
| `god` | Everything for the Ship | `supplies`, `best` and `spares` |
| `survey` | Survey Every System | Every system is marked surveyed |
| `friend` | Befriend a Species | For the species named: met = 1, treaty = 1, standing = 12 |
| `ending` | Near the Ending | See below |

`ending` does this:

1. each resource is raised to the goal, if it is lower;
2. mining pods are raised to 1, if there are none;
3. if no colony is founded, the first free colony site in the order of the systems becomes a colony, and its
   system is marked surveyed. If the cluster has no free site, the preset says so;
4. the colony flag is set (an HS `.SAV` only);
5. for LS, `congratulated` is set.

It then says where the colonies are and what to do: for HS, mine any deposit, since the ending is checked after
mining; for LS, travel to a colony.

On a save with no ship, `best` and `repair` change nothing and say so, and `spares` changes nothing.

---

## 7. Command line

The README lists the commands. This section adds the details.

Keys:

| Key | Field |
|---|---|
| `fuel`, `missiles`, `pods`, `casings` | §3.1 |
| `radioactive`, `water`, `organic`, `metal` | §3.4. With the game files these are the game's names for the four resources, which are the same |
| `slot.<system>.<n>` | §3.2. `<system>` is `thruster`, `screen`, `blaster`, `spindrive` or `gun`; n counts from 0 |
| `panels` | §3.2 |
| `spare.<name>` | §3.3 |
| `at`, `course` | §3.5 |
| `system.<name>.surveyed`, `.visited` | §3.5 |
| `system.<name>.planet.<body>`, `.temperature`, `.atmosphere` | §3.5 |
| `system.<name>.deposit.<body>`, `.type` | §3.5 |
| `species.<name>.met`, `.treaty`, `.standing`, `.status` (shown only) | §3.6 |
| `congratulated`, `colony-flag` | §3.7 |
| `circuit`, `trade-permit`, `trajans` | §3.7 |

Values:

- a number, which must be within what the field takes;
- the name of a choice, compared as keys are (§4);
- `max`: what `m` gives, or the last of the choices;
- `yes` and `no` for the fields that take them.

A value the field does not take, or cannot take as the save stands, stops the command before anything is written.
Values are set from left to right, so a planet is made before its deposit:
`system.x.planet.3=terrestrial system.x.deposit.3.type=water`.

`show` leaves out the fields of a body that has nothing to say: `Planet` where there is no planet, and the others
where they cannot be set.

`show FILE SECTION` takes the section's name as a key: `supplies`, `engine-room`, `spares`, `systems`, `species`,
`expedition`. The two lines of the Expedition section that are shown only have no key.

`set` and `preset` read the file, make the changes in memory, print each field that now differs as
`Group, Label: old -> new`, and write the file (§8). If nothing differs they print `nothing to change` and write
nothing. With `--dry-run` they stop after printing.

`list` looks in the same places as the editor does when no file is named.

The exit statuses are in the README.

---

## 8. Safety

**Writing a file.** This is `write_save_file` in `src/save.cpp`, used by the editor and by the command line.

1. The file is read again and compared with what was read at the start. If it differs, the write is refused.
   The command line then ends with status 3. The editor asks whether to overwrite, and says that what was written
   meanwhile will be kept only in the backup.
2. The editor reads its own new text back as a saved game. If that fails, nothing is written.
3. The file as it is on disk is copied to `<file>.ss-edit-<YYYYMMDD-HHMMSS>.bak`. If that name is taken, `-2`,
   `-3` and so on is added before `.bak`. Every write makes a new backup; none is ever overwritten or removed.
4. The new text is written to `<file>.ss-edit-tmp` and forced to disk.
5. The temporary file is renamed over the saved game. The old file is replaced in one step, so a failure leaves
   either the old file or the new one, never part of each.

If the path is a symbolic link, the file it points at is the one backed up and replaced. The new file is created
with mode 0644.

**Nothing else changes.**

- A `.SAV` is kept as the bytes that were read. Each change writes only the bytes of its field (and of what goes
  with it, as §3 describes). A file opened and written with no change is the same file.
- A port save is kept as its JSON document. Each change sets values in it, and it is written the way the port
  writes it (§2.2). A port save that was not written that way, for example one edited by hand with other spacing,
  counts as changed as soon as it is opened: the editor's header says `Changes Not Written`, and writing puts the
  file into the port's layout.

**What is refused.**

- A `.SAV` whose version word is not 1 or 3, or whose size is not what its number of systems and its version
  call for, or whose ship is at a system the cluster does not have.
- A JSON file that is not a `starspeed-save` document, or is of a version other than 1 or 2, or is of another game, or
  that the port's own reader does not accept, or that has no player or no star systems.

**What `check` reports.** The game itself checks only the version word, so odd values reach it unchecked.
`ss-edit check` and the note the editor shows on opening a save report these:

- more fuel than the tanks hold;
- a save that keeps no ship;
- a slot fitted with a tier its component does not have;
- a slot record that names another kind of component than the slot takes;
- counts of fitted components that do not match the slots. Any change to a slot puts them right.

**A game saving over an edit.** Both the originals and the port write a save from the state they hold in memory.
An edit is therefore lost if the running game saves to the same name before it has loaded the edited file. The
editor says so each time it writes: load the file in the game before the game saves over it.

**The game's files** are read with the port's bounds-checked readers. Nothing in them is run.

---

## 9. Tests

Both test programs need saved games, named by `SS_EDIT_SAVES` (folders, separated by `:`). They copy each saved
game to a folder of their own in the system's temporary folder before doing anything to it. The README gives the
commands.

`ss_edit_tests`, for each `.SAV`:

1. reading changes nothing, and setting fields to the values they already have changes nothing;
2. every name of every field is in proper case, no key is used twice, and every choice can be typed in capitals,
   in lower case and as a key;
3. a set of edits to most kinds of field reads back as set, leaves a save with nothing odd about it, and can be
   undone to the file as it was;
4. every preset leaves a save with nothing odd about it;
5. writing keeps the old file as the backup, and refuses a file that has changed meanwhile;
6. with the game files: the port imports the edited `.SAV`, and the save the port then writes holds every edited
   value;
7. with the game files: the port's own save is unchanged by reading, is edited and written, is loaded by the
   port again, and the save the port writes after that holds the edits.

It also adds, changes and removes planets and deposits, checks what is refused, and gives the result to the port;
and it makes a version 1 form of the port's save, edits it, and checks that it stays version 1 and that the port
loads it.

It also checks the rules of proper case on a list of names, and that proper case moves no key.

`ss_edit_ui_tests`, for each `.SAV` and `.json`, in Unicode and in plain ASCII:

1. every section is drawn at 80 × 24, 100 × 30 and 140 × 40; nothing is drawn outside its area; in ASCII no
   character outside ASCII is drawn; no word is left in capitals;
2. every field that can be set is in the section's cursor order exactly once and can be put under the cursor,
   and the cursor is then in sight at 80 × 24;
3. the arrow, page, Home and End keys change no value, and never leave the cursor on a gap in Spares or Species;
4. the help and preset popups open, draw and close; find jumps and changes nothing;
5. on a copy: a value is typed, undone, done again and put back; writing shows the changes first and `Esc` holds
   back; a write changes the file; a file changed meanwhile is overwritten only on `y`;
6. 30,000 random keys, with the screen drawn at random sizes, leave a save with nothing odd about it.

It also draws the list of saved games at the three sizes and opens one from it.

---

## 10. Known gaps and unverified points

1. **The names of the ship's systems.** Thruster Bay, Screen Generators, Blaster Turret Bay, Spindrive and Main
   Gun for groups 0 to 4 are inferred from the components each group holds and the manual's descriptions.
2. **`refresh()` for HS.** The rules of what hangs on what are the port's rendering of the LS program. The slot
   groups of HS are laid out the same way, but that the rules are the same in every detail is inferred.
3. **Mining pods above 3.** The game never gives more than 3. HS has been played with 10. LS above 3 is untried.
4. **The LS ending in the original.** §3.7 gives the port's logic. The original program's own check was not
   traced.
5. **The HS ending.** The check of §3.7 asks only for the resources and the colony flag. Whether the game asks
   for more elsewhere before the ending can be reached is not known. Reaching the ending from the preset `ending`
   has not been played through.
6. **Standings.** Only the Fel's conversation was read for what a standing does (§3.6). The editor accepts a
   standing of 0, though the game keeps standings between 1 and 24.
7. **The resource goal of a LS cluster beyond the second.** There is none; the editor takes 10 as before.
9. **Broken panels in a port save.** Besides `ship.flash`, the port keeps a count of the panels broken in a
   variable of its own (`panels_broken`), which one conversation reads. Mending the panels in the editor clears
   `ship.flash` and leaves that count as it is.
10. **The deposit table's row.** The original finds a system's deposits by a row number in the system record
    (§2.1). The editor takes the row to be the system's index, as it is in every save examined.
11. **Trade rows.** That the row of block 16 for a species is its number less 2 follows the port. It has not been confirmed by
    changing a price and trading in the original.
12. **Meanings not known:** blocks 11, 13 and 17; blocks 43 to 48 except word_c; block 51; most of the v3-only
    blocks; trailer bytes 0 and 4; bytes 33 and 35 of the system state; `kind_counts[10]` being 15 in HS.
13. **Bodies a game would not make.** The editor keeps to the combinations seen in saves (§2.1), but a planet or
    deposit it adds has not been tried by playing either original or the port.
