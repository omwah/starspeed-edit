# saveed: a saved-game editor for Lightspeed, Hyperspeed and the starspeed port

Status: the research and design the tool was built from. The tool is smaller than this in places (no raw hex view,
no trade price editing, no redo). Where they differ, the source is right. The mining pod bug (S4) is fixed in starspeed.
Written before the build: The implementer can work from this document without redoing
the research behind it. Every fact has a source, given as `file:line` or as "verified on file X". Paths are
relative to `~/Devel` unless they start with `~` or `/`.

Abbreviations:
- **LS**: Lightspeed (1990)
- **HS**: Hyperspeed (1991)
- **port**: `starspeed`
- **DS:xxxx**: an offset in the original program's data segment

Contents

1. Goal and scope
2. How it was done by hand before (2026-10-30)
3. The formats
4. Catalogue of editable aspects
5. Names, so the user never types an id
6. Technology: a C++ tool built on the starspeed library
7. TUI screens, keys and presets
8. Command-line mode
9. Safety
10. Test plan
11. Small starspeed changes that would help (not made)
12. Open questions and unverified items

---

## 1. Goal and scope

The tool speeds up play testing. It opens a saved game of any of these kinds:
- an original LS `.SAV` (version 1);
- an original HS `.SAV` (version 3);
- a port JSON save of either game.

It shows what matters to a player by name: supplies, engine-room components (with tier and working state),
spares, mining pods, resources, systems and deposits, races (treaty, met, standing) and the ending
conditions. The user can change these by hand or with one-key presets. The tool writes the file back with
every byte it did not mean to change left exactly as it was.

The tool does not:
- convert between formats (the port already does: `campaign::export_original_save` / `import_original_save`,
  `games/common/campaign/campaign_save.cpp:170`, `:301`);
- edit the translated game's memory while it runs;
- invent meanings for bytes nobody has decoded. Those are shown as raw bytes, read-only by default.

Where the tool lives: a new, separate repository (suggested name `starspeed-saveed`, next to the others in
`~/Devel`). It builds against the `starspeed` checkout, the way `starspeed-oracle` does
(`starspeed-oracle/CMakeLists.txt:11-21`).

---

## 2. How it was done by hand before (2026-10-30)

Source: `starspeed-re/docs/hyperspeed/PLAY_FINDINGS.md:494-520`. The actual commands are in the session
record `~/.claude/projects/-home-mcduffie-Devel-starspeed-re/cc13ff2a-30b8-4071-b147-514544d790ac.jsonl`,
at JSONL lines 2558-2938.

The user played HS, saving to `PLAY1.SAV`. Between sessions, the
assistant patched the file with inline Python using `struct.pack_into` at fixed offsets (19 systems, file
size 5217). Each patch was preceded by `cp -p PLAY1.SAV PLAY1.SAV.bakN`; those are the `.bak` to `.bak6`
files still there.

What was edited:

- **fuel**: file offset 1855, set to 500.
- **mining pods**: offset 1857. The session called them "mining colonies", after the variable name
  `hs_mining_colonies`; the game shows "MINING PODS". Set to 3, then 10.
- **missile chassis**: offset 1867, set to 10.
- **components**: the five slot groups at 4855-5019, plus the per-type installed counts at 3264.
  - A destroyed part was repaired by setting installed=1, working=1 and hit=0.
  - Later, every slot was set to its type's top tier. The fitted and working bytes became the tier, and the
    HS 2-byte slot record at 5036+2k had its second byte set to tier-1.
- **spares**: 3275 + 2*(row*11 + column) set to at least 10, and the "selector" bytes at 3253 set to the top
  row.
- **metal**: 3251, from 3 to 5.

The helper `hssave.py` (JSONL line 2739) built the slot→type map from a RAM dump
(`starspeed-re/re/hyperspeed/states/cockpit.ram`). It used each slot record's word at +10 (the DS address of
the slot's fitted byte) and byte +14 (the type).

Lessons the design keeps:
1. A slot has four linked pieces: fitted, working, hit, and the 2-byte (HS) or 16-byte (LS) slot record.
   The per-type count must also stay equal to the number of fitted slots of that type.
   - The bak3 edit broke this: it repaired two slots without raising the count. The count for column 5 read
     4 while 6 were fitted (verified on `PLAY1.SAV.bak3`).
   - The tool recomputes these together (§4.2).
2. The user kept playing between edits, so each edit had to be made on the newest file. The tool re-reads the
   file before writing and refuses if it changed since it was loaded (§9).
3. The session wrongly indexed the trade price rows by race number. The port indexes them by race−2
   (`games/lightspeed/manifest.toml`, "trade.price": "one 46-byte price row per trading race (race number −
   2)"; `campaign_save.cpp:223-227`). The tool follows the port.

---

## 3. The formats

### 3.1 Original `.SAV` (versions 1 and 3)

The authoritative writer and reader is `ov04_084a`:
- LS: `ov04.cpp:398-478`
- HS: `ov05.cpp:401-500`

It writes raw memory blocks, in order, with no header beyond the version and no checksum. Loading reads the
version word first and refuses a different version (LS `ov04.cpp:402-404`: `0x97cc == 1`; HS `ov05.cpp:405`:
`0xa84a == 3`).

The port's mirror of the layout is `starspeed/engine/formats/original/sav.h:21-97` and `sav.cpp:115-144`
(shapes), `sav.cpp:160-195` (parse) and `sav.cpp:197-219` (write).

File layout:

```
offset 0      u16 version (1 = LS, 3 = HS)
offset 2      u16 N = number of systems
offset 4      N x 50-byte system records    (cluster.h:282-290, cluster.cpp:305-344)
              N x 36-byte system state
              N x 11-byte deposits
offset 4+97N  the blocks below, in order
```

Real files have N = 19. They are 4775 bytes for v1 and 5217 for v3. Verified on
`starspeed-oracle/saves/{ls,hs}/*.SAV` and `PLAY1.SAV`. The tool must compute offsets from N, not assume 19.

**Block table.** "rel" is the offset from 4+97N; "@N=19" is the absolute file offset when N is 19. DS
addresses come from the `callFar` lists cited above. The names in the "port enum" column are
`original_save::field` (`sav.h:29-66`). Several of those names are wrong; the meaning column gives the real
one, with its evidence in §4.

| # | port enum | v1 shape | v3 shape | v1 rel / @19 | v3 rel / @19 | LS DS | HS DS | meaning |
|---|---|---|---|---|---|---|---|---|
| 0-2 | first/second/third_unknown | 2 each | same | 0 / 1847 | 0 / 1847 | 9F4B, A156, A15A | ABB2, ABB4, ABB8 | ship position x, y, z in space (`campaign_save.cpp:407-413`) |
| 3 | current_system | 1 | 1 | 6 / 1853 | same | 616D | 65C9 | index of the system the ship is at |
| 4 | destination | 1 | 1 | 7 / 1854 | same | 616C | 65C8 | the chart cursor / drive destination |
| 5 | fuel | 2 | 2 | 8 / 1855 | same | B678 | C343 | fuel |
| 6 | engine_class (misnamed) | 2 | 2 | 10 / 1857 | same | B671 | C33D | **mining pods** |
| 7 | score (misnamed) | 4 | 4 | 12 / 1859 | same | 9A80 | C347 | **elapsed time** (status page TIME) |
| 8 | score_pending | 2 | 2 | 16 / 1863 | same | B675 | C340 | time since the last home visit, not yet added to #7 |
| 9 | stage (misnamed) | 2 | 2 | 18 / 1865 | same | 9EDC | ABB6 | current/last race index (not "stage"); do not edit |
| 10 | missiles | 2 | 2 | 20 / 1867 | same | B67A | C345 | missile chassis |
| 11 | unknown_d | 2 | 2 | 22 / 1869 | same | 617E | 65E2 | unknown |
| 12 | unknown_e | 2 | 2 | 24 / 1871 | same | 9EE3 | ABBF | in-battle flag: non-zero refuses load/save |
| 13 | unknown_f | 2 | 2 | 26 / 1873 | same | 9EE1 | ABBD | unknown |
| 14 | unknown_g | 2 | 2 | 28 / 1875 | same | 035C | 03C0 | HS: colony founded flag (ending check); LS: same address role, 0 in all LS samples |
| 15 | triple | 2x3 | 2x3 | 30 / 1877 | same | 6172 | 65CE | resource goal per cluster index (0, 5, 10) |
| 16 | prices | 46x17 | 46x29 | 36 / 1883 | 36 / 1883 | 6950 | 6D4A | trade rows, one per race (race−2) |
| 17 | words_14 | 2x14 | 2x14 | 818 / 2665 | 1370 / 3217 | A13A | B00D | unknown |
| 18 | resource_counts | 2x4 | 2x4 | 846 / 2693 | 1398 / 3245 | 0354 | 03B8 | resources in hold: RADIOACTIVE, WATER, ORGANIC, METAL |
| 19 | kind_group (misnamed) | 1x11 | 1x11 | 854 / 2701 | 1406 / 3253 | 5EC8 | 6324 | engine room's install selector: spare row (tier−1) per column |
| 20 | kind_counts | 1x11 | 1x11 | 865 / 2712 | 1417 / 3264 | 5E58 | 62B4 | fitted count per component column |
| 21 | spares | 2x33 | 2x33 | 876 / 2723 | 1428 / 3275 | 5E64 | 62C0 | spares in hold: 3 rows (tier) x 11 columns |
| 22 | race_records | 29x17 | 29x29 | 942 / 2789 | 1494 / 3341 | 9F4D | far ptr A33C | race records, races 2.. |
| 23 | race_records_b | 23x17 | 23x29 | 1435 / 3282 | 2335 / 4182 | ADE2 | far A33E+0x349 | per-race counters since last settled |
| 24-29 | byte_a..f | 1 each | same | 1826 / 3673 | 3002 / 4849 | 9ED7-9EDB, 9EDE | B045, BA0C, BC33, C33C, C33F, C342 | conversation stage bytes etc. (`campaign_save.cpp:142-150`); do not edit |
| 30-34 | ship_group_0..4 | 30, 36, 39, 39, 21 | same | 1832 / 3679 | 3008 / 4855 | 538C, 53AA, 53CE, 53F6, 541E | 57E8, 5806, 582A, 5852, 587A | engine-room slots: fitted[n], working[n], hit[n] |
| 35 | eight_words | 2x8 | 2x8 | 1997 / 3844 | 3173 / 5020 | E3CD | C35B | the 8 "flash" (ram-broken) places |
| 36-40 | hold_a..e (misnamed) | 16x{12,13,13,7,10} | 2x{12,13,13,7,10} | 2013 / 3860 | 3189 / 5036 | 5434, 54F4, 55C4, 5694, 5704 | 589E/595E/5A2E/5AFE/5B6E + 16i | slot records of groups 1, 2, 3, 4, 0 (see §4.2) |
| 41 | last_system_state (misnamed) | 2 | 2 | 2893 / 4740 | 3299 / 5146 | A172 | B043 | cluster index |
| 42 | long_a | 4 | 4 | 2895 / 4742 | 3301 / 5148 | E3C9 | F09E | Jot last-contact mark (`campaign_save.cpp:136-140`) |
| 43-48 | long_b..word_g | 4,4,2,4,2,4,2 | same | 2899.. | 3305.. | 5102.. | 552A.. | unknown / last race spoken of (word_c) |
| 49 | long_h | 4 | 4 | 2917 / 4764 | 3323 / 5170 | 802C | 87CE | Fel last-contact mark |
| 50 | long_i | 4 | 4 | 2921 / 4768 | 3327 / 5174 | 82AA | 8A4C | score.last mark |
| 51 | byte_j | 1 | 1 | 2925 / 4772 | 3331 / 5178 | 030E | 0372 | unknown |
| 52 | congratulated | 2 | 2 | 2926 / 4773 | 3332 / 5179 | 6180 | 65E4 | goals page read (gate for LS ending) |
| 53-62 | (v3 extra) | — | 4,4,3,3,4,4,3,3,4,4 | — | 3334 / 5181 | — | 8B92..8BB6 | Humans' installations: odd blocks are "given" (`campaign_save.cpp:278-283`, `:384-389`); do not edit |

The v1 file ends at rel 2928 and the v3 file at rel 3370. These match 4775 and 5217 at N=19 (computed by
`scratchpad/saveed/parse.py` against all eight oracle saves and the seven PLAY1 files).

**The system record** (50 bytes, `cluster.cpp:322-344`; content struct `engine/content/cluster.h:11-33`):

| bytes | contents |
|---|---|
| 0-5 | x, y, z (i16) |
| 6-9 | reserved |
| 10 | race (0 none, 1 human, 2..18 LS / 2..30 HS) |
| 11-13 | `header_fields`. Byte 12 is the row of the deposit table the original reads (HS mine code `ov13.cpp:1192-1196`: `0xBA0D + row*11`). In every sample, row == index. |
| 14-43 | name: NUL-terminated, then padding |
| 44-49 | `trailer[0..5]`, below |

The trailer bytes:

| byte | meaning | source |
|---|---|---|
| `trailer[0]` | unknown (a small number 0..6) | — |
| `trailer[1]` | unknown; 1 on all visited systems in PLAY1 | inferred |
| `trailer[2]` | surveyed. Mining refuses with "system not yet surveyed" when it is 0. | HS `ov13.cpp:1194` reads `+0x2e`; port `campaign_chart.cpp:475` `minable = trailer[2] != 0`; `games/hyperspeed/manifest.toml` comment at "more mining colonies, system not yet surveyed, ..." |
| `trailer[3]` | taken / destroyed ("FORMER ..."); a race is eliminated when none of its systems has 0 here | `campaign_chart.cpp:17-23`; `hyperspeed_extension.cpp:20-21` |
| `trailer[4]` | 0 in all samples | — |
| `trailer[5]` | kind: 2 home world, 1 colony, 255 none | `content/cluster.h:29`, values seen in the samples |

**Deposits** (11 bytes per system):
- 0xFF means no deposit.
- Otherwise the low nibble is the type and +0x10 means mined (`games/common/survey/survey.h:11-22`).
- Types 0..3 are the resources in hold order (RADIOACTIVE, WATER, ORGANIC, METAL): mining adds 1 to
  `resources[type]` (`campaign_chart.cpp:478-485`).
- Type 4 is a colony site. **0x14 = a colony established**, which is what the ending counts
  (`campaign_chart.cpp:43-46`, `campaign_events.cpp:481-486`).

**System state** (36 bytes): undecoded. Show it raw and read-only.

### 3.2 Port JSON save

- **Writer**: `campaign::save_to` (`games/common/campaign/campaign_save.cpp:60-90`) on top of
  `save::write_save` (`engine/save/save.cpp:120-160`).
- **Reader**: `campaign::load_from` (`campaign_save.cpp:421-460`) and `save::read_save` (`save.cpp:162-215`).
- **Text**: `document.dump(2)` (`save.cpp:217-219`). nlohmann's object is a `std::map`, so keys come out
  sorted, with a 2-space indent and no trailing newline.
- **Where the files are**:
  - `--save-dir`, otherwise `$XDG_DATA_HOME/starspeed`, otherwise `~/.local/share/starspeed`
    (`app/starspeed/main.cpp:72-80`).
  - The quick save is `quicksave.json` (`campaign.h:194`). Named saves are `<name>.json`, and the dialog
    also lists `*.SAV` in the same folder (`campaign_save.cpp:7-56`).
  - No port JSON exists on this machine yet: `~/.local/share/starspeed` is missing. The JSON shapes below
    are from the code only.

Document shape:

```
{
  "cluster": <int, cluster index>,                         campaign_save.cpp:65
  "entities": [ { "<component>": ..., ... }, ... ],        save.cpp:143-158
  "format": "starspeed-save",  "version": 1,               save.cpp:134-135, save.h:89
  "game": "lightspeed-1990" | "hyperspeed-1991" | "hyperspeed-gog",   detect.cpp:17-34
  "mods": [ {"id","version"} ],  "tick": <u64>,
  "ship": { "raw": [167 ints], "kinds": [11], "spares": [33], "flash": [8],
            "space": [3], "adrift": bool, "from": <int system index or -1> }  campaign_save.cpp:73-81
}
```

Components (serializer names):

| component | fields | source |
|---|---|---|
| `star_system_info` | `{name, x, y, z, race, kind, header_reserved[4], header_fields[3], trailer[6], index}` | `world_save.cpp:32-57` |
| `system_deposits` | `[11]` | `world_save.cpp:58-61` |
| `system_state` | `[36]` | `world_save.cpp:62-65` |
| `location` | `{system: <entity index>}` | `world_save.cpp:66-73` |
| `variables` | `{name: int64}` | `world_save.cpp:74-84` |
| `player_tag` | `{}` | `world_save.cpp:85-87` |
| `ship_cargo` | `{components[18], resources[4], fuel, missiles}` | `games/common/trade/trade_components.cpp:9-28` |
| `mining_hold` | `{pods, stock[5]}` | `games/common/survey/survey.cpp:33-47` |

Notes:
- Components the build does not know are kept and written back (`save.cpp:150-155`, `:202-205`).
- The player is the entity with `player_tag`. Its `variables` hold the named world variables:
  - `score.total` (time), `status.congratulated` and `chart.selected` (`games/common/campaign/world_vars.h:12,15`);
  - `treaty.<race>`;
  - `race.<race>.<field>` (§4.6);
  - `sav.<block>.<byte>` for .SAV blocks the port does not use (`campaign_save.cpp:152-167`).
- Variable names come from `games/common/world/world_fields.json` via `variable_name` / `variable_address`
  (`world_fields.cpp`; declared in `world_fields.h:12-21`).

---

## 4. Catalogue of editable aspects

Conventions:
- "v1@" and "v3@" are block numbers from the §3.1 table. The tool always computes byte offsets as
  4 + 97N + rel.
- "JSON" gives the path in the port document. "player.vars" means the `variables` of the `player_tag`
  entity.

Confidence:
- **V-code**: read in the original or port code (cited).
- **V-file**: confirmed on the real saves.
- **Played**: changed in the 2026-10-30 hand edits and then played without trouble.
- **Inferred**: not verified; say so in the UI.

### 4.1 Supplies

| aspect (in-game name) | .SAV | JSON | type, range | update together | confidence |
|---|---|---|---|---|---|
| Fuel ("Fuel Onboard", manual "up to 500 units") | block 5, u16 | `ship_cargo.fuel` | 0..500 | — | V-code (refill to 500: LS `seg_1000.cpp:343`, HS `ov16.cpp:667`), Played |
| Missile chassis (manual §2.1.2, "max 10") | block 10, u16 | `ship_cargo.missiles` | 0..10 | — | V-code (`seg_1000.cpp:345`), Played |
| Mining pods (status page " MINING POD(S)"; manual "planetary mining complexes") | block 6, u16 | `mining_hold.pods` | 0..3 as the game sets it (home refill 3: `seg_1000.cpp:344`); the mining check only needs ≥1 (`ov11.cpp:1110`, HS `ov13.cpp:1190`) | — | V-code; 10 Played in HS. Allow 0..99 and warn above 3. |
| Data casings (item 17; the home base's trade disks) | spares cell 10 (row 0, column 10), u16 | `ship.spares[10]` **and** `ship_cargo.components[17]` | 0..9999 | the two JSON copies must be equal (§4.3) | V-code: item_slot table puts item 17 at (0,10) (verified via game data); home visit adds pending/50 capped 15 at DS:5E78 = cell 10 (`seg_1000.cpp:351-356`). The port calls this cell "armour reserve" (`ship_systems.h:54`). |

Leave alone: elapsed time and time-since-home (blocks 7 and 8). The status page shows months = value/12 as
tenths (`status_screen.cpp:177-179`). Offer them read-only with an "advanced" unlock. The port merges them on
import (`campaign_save.cpp:353-354`).

### 4.2 Engine room: components, tiers, working/damaged

Structure:
- The ship has five slot groups. Each group stores three byte arrays of n slots in a row: `fitted[n]`,
  `working[n]`, `hit[n]` (`ship_systems.h:11-19`, `ship_systems.cpp:9-17`).
- `fitted` is 0 when the slot is empty, otherwise the tier, 1..3. See the Stentor gift with 3s
  (`ship_systems.cpp:44-47`) and the engine room fitting `row + 1` (`engine_room.cpp:345`).
- `working` is derived. It is the fitted value, cleared where a part lacks the parts it hangs on. The rules
  are in `ship_systems::refresh` (`ship_systems.cpp:75-139`), and the tool must re-run them after any edit.
- `hit` is 1 when the slot was knocked out (`ship_systems.cpp:62-73`, damage code `:193-388`).

Each slot accepts one component **column** (type). The map below was **verified** two ways:
- against the 16-byte records of `saves/ls/travel.SAV`, where each record's word at +10 is the DS address of
  the slot's fitted byte and byte +14 is the column;
- against `PLAY1.SAV`'s 2-byte HS records (byte 0 equals the LS column for every slot).

The record order within a group is the port's `pick_slot` table (`engine_room.cpp:121-127`).

| group (manual system) | n | slot → column |
|---|---|---|
| 0 (Thruster Bay) | 10 | 0,1→4 SECONDARY · 2,3→0 TURBINE · 4,5→7 CONVERTER · 6-9→1 BURNER |
| 1 (Screen Generators) | 12 | 0-2→5 RADIATOR · 3-5→2 ACCELERATOR · 6-8→7 CONVERTER · 9,10→6 LINKAGE · 11→4 SECONDARY |
| 2 (Blaster Turret Bay) | 13 | 0-3→3 BLASTER · 4-7→6 LINKAGE · 8-11→5 RADIATOR · 12→8 TARGETER |
| 3 (Spindrive) | 13 | 0-5→0 TURBINE · 6-11→2 ACCELERATOR · 12→9 NAVIGATOR |
| 4 (Main Gun) | 7 | 0,1→6 LINKAGE · 2→4 SECONDARY · 3→7 CONVERTER · 4→0 TURBINE · 5→2 ACCELERATOR · 6→5 RADIATOR |

The system names come from the manual (§2.4 headings, `starspeed-re/analysis/manuals/Lightspeed_Manual.md:391-548`),
matched by component types against the manual's §2.5 list (`:586-600`). This match is **Inferred**; the
column map itself is V-file.

**Tiers per column** (from the item list, §5):

| column | tiers |
|---|---|
| BURNER | 3 (NORMAL, MANEUVERABLE, FAST) |
| BLASTER | 2 (NORMAL, HIGH ENERGY) |
| SECONDARY | 2 (NORMAL, NEUTRON) |
| TARGETER | 3 (CODY, HICKOCK, OAKLEY) |
| NAVIGATOR | 2 (VESPUCCI, MAGELLAN) |
| all others | 1 |

This matches the HS session's `MAXV = {1:3, 8:3, 3:2, 4:2, 9:2}`.

**Slot records** (blocks 36-40, groups in order 1, 2, 3, 4, 0; index i = position in that group's
`pick_slot` list):

- **v1**: 16 bytes.
  - +0..7: the click box.
  - +8: unknown.
  - +10: u16 DS address of the fitted byte.
  - +12: u16 DS address of the hit byte.
  - +14: column.
  - +15: the spare row the fitting came from (tier−1).
  - The tool uses +10 to map each record to its slot (LS group bases `ship_systems.cpp:13-17`) and checks it
    against `pick_slot`.
- **v3**: 2 bytes per record. The original saves only bytes +14 and +15: it writes record base 0x5890+16i
  starting at +0xE (`ov05.cpp:463-487` writes `0x589e + i*16`, length 2).
  - Byte 0 = column.
  - Byte 1 = tier−1. The hand edit set it to tier−1 (session line 2750). PLAY1 shows 1 for tier-2 slots
    and 2 for tier-3 slots.
- The column byte never needs changing. The tool treats a column that disagrees with the table above as a
  corrupt file and refuses to edit components.

**Per-column fitted count** (block 20; JSON `ship.kinds`): `kind_counts[c]` == the number of slots with
column c and fitted != 0, for c = 0..9.
- Verified on all 8 oracle saves and on PLAY1, bak, bak2, bak4, bak5 and bak6. bak3 is the broken hand edit.
- `kind_counts[10]` is 0 in LS and 15 in HS saves, and has no slots. Leave it untouched.
- Source of the invariant: the engine room changes the count with each fit or unfit (`engine_room.cpp:323`,
  `:345`); `lose()` decrements it on a hit (`ship_systems.cpp:141-148`).

**Edit operations.** Each one is a single transaction that updates every dependent byte.

- **Set slot (g, s) to tier t (1..max) or empty (0):**
  - `fitted = t`; `hit = 0`; slot record tier byte = t−1 (leave it when t = 0);
  - recompute `kind_counts[col]`;
  - run `refresh()` to rebuild every `working` byte.
- **Repair slot:** `hit = 0`, and `fitted = previous tier or 1`; then as above. This matches what the game's
  repair does (`ship_systems.cpp:446-464` `restore`).
- **Mark damaged** (for testing damage screens): `fitted = 0`, `hit = 1`; recompute and refresh. This
  matches a hit (`ship_systems.cpp:466-476`).
- **Panels broken by ramming** ("flash", block 35 / JSON `ship.flash`, 8 words, 0 or 1):
  - A lit place cannot be fitted (`engine_room.cpp:327-332`).
  - "Mend panels" sets all 8 to 0 (`ship_systems.h:115-118`).
  - In JSON also set `player.vars["panels_broken"]` to 0 if present (`campaign_events.cpp:507-513`). The
    `.SAV` has no separate count (`ship_systems.h:119-120` keeps it outside the save). Inferred.
- **Install selector** (block 19; not in JSON): per column, the spare row the engine room fits next
  (0..tiers−1). Values outside 0..tiers−1 must be refused.

Confidence:
- **V-file** for the layout and invariants.
- **Played** for the HS "all top tier" edit.
- `refresh()` is the port's translation of the original's clean-up pair. It is the same class for both
  games, since the HS group offsets equal LS's (verified: HS bases 57E8 / 5806 / 582A / 5852 / 587A have the
  same deltas as LS's 538C / 53AA / 53CE / 53F6 / 541E). Whether HS's clean-up rules are byte-for-byte LS's
  is **Inferred**. There is an HS engine-room oracle test: `starspeed-oracle/tests/hyperspeed_engine_room_oracle_test.cpp`.

### 4.3 Spares in hold (components for repair and trade)

- **.SAV**: block 21, u16[33], cell = row*11 + column, where row = tier−1.
- **JSON**:
  - `ship.spares[33]` (same indexing);
  - also `ship_cargo.components[18]`, where `components[item] == spares[cell(item)]`.
  - The port copies one into the other in both directions (`campaign_talk.cpp:634-646`). The editor writes
    both.
- **item → cell**: from the game's `trade.item_slot` table. LS: `games/lightspeed/manifest.toml`
  "trade.item_slot", DS:692C. HS: `games/hyperspeed/manifest.toml:626-631`, DS:6D26. The port builds
  `spare_cell_` from it (`campaign.cpp:51-60`).
- The table, read from both games' data (identical):

  | items | cell |
  |---|---|
  | TURBINE | 0 |
  | NORMAL / MANEUVERABLE / FAST BURNER | 1 / 12 / 23 |
  | ACCELERATOR | 2 |
  | NORMAL / HIGH ENERGY BLASTER | 3 / 14 |
  | NORMAL / NEUTRON SECONDARY | 4 / 15 |
  | RADIATOR | 5 |
  | LINKAGE | 6 |
  | CONVERTER | 7 |
  | CODY / HICKOCK / OAKLEY TARGETER | 8 / 19 / 30 |
  | VESPUCCI / MAGELLAN NAVIGATOR | 9 / 20 |
  | DATA CASINGS | 10 |

  The same cells are hard-coded in `ship_systems.cpp:523-524` for items 0..16.
- Cells (1,10), (2,10) and tier rows that a column lacks (for example (1,0)) must stay 0, and the UI hides
  them.
- Range: 0..999, with a warning above 99. The game treats these as i16.
- Confidence: V-code, V-file, Played.

### 4.4 Resources (raw materials) and the colony

| aspect | .SAV | JSON | range | notes | confidence |
|---|---|---|---|---|---|
| RADIOACTIVE, WATER, ORGANIC, METAL in hold | block 18, u16[4] | `ship_cargo.resources[4]` | 0..99 | The goal is `goals[cluster]` (block 15 indexed by block 41: 0/5/10). The port uses 5 / 10 for LS cluster 1 / 2 (`campaign_chart.cpp:424`); HS takes it from game data (`hyperspeed_extension.cpp:107-110`) plus `goal.raise`. | V-code, V-file, Played (metal 3→5) |
| Colony founded (HS flag) | block 14, u16 | not stored; the port counts deposits == 0x14 (`campaign_chart.cpp:43-46`) | 0/1 | HS ending check needs it ≠ 0 (`ov13.cpp:1056-1061`) | V-code |
| `mining_hold.stock[5]` | — | JSON only | — | Port-only tally of mined ore. Keep it as is; it is not the hold (the hold is `ship_cargo.resources`). | V-code |

### 4.5 Location, cluster, star systems, surveys and deposits

| aspect | .SAV | JSON | range | update together | confidence |
|---|---|---|---|---|---|
| Ship at system | block 3 (u8 index in file order) | `location.system` of player (entity index of that system) | 0..N−1 | Also set the position (blocks 0-2 / `ship.space`) to that system's x, y, z and `ship.adrift=false`; otherwise the port treats the ship as adrift (`campaign_save.cpp:407-413`). | V-code (oracle test `save_places_oracle_test.cpp:91-100` moves it the same way) |
| Drive destination / chart cursor | block 4 | `player.vars["chart.selected"]` = index+1 (`campaign_save.cpp:192-197`, `:350-351`) | 0..N−1 | — | V-code |
| Cluster index | block 41 | top-level `"cluster"` | as saved | **Read-only.** Changing it would need a different cluster table. | V-code |
| System surveyed | `trailer[2]` | `star_system_info.trailer[2]` | 0/1 | — | V-code |
| System taken ("FORMER") | `trailer[3]` | same | 0/1 | **Read-only by default.** The name, race standing and ending logic go with it (`campaign.h:126-128` `take_system`). | V-code |
| Deposit slot k of system i | deposits[i][k] (row = header byte 12) | `system_deposits[k]` | 0xFF, 0..4, 0x10..0x14 | Mark mined / unmined; "found colony" = set a type-4 slot to 0x14. | V-code |
| System name | name field | `star_system_info.name` | ≤29 chars | **Read-only** (see §9 on byte-exact names) | — |
| System race | byte 10 | `race` | — | **Read-only** | — |

### 4.6 Races: treaty, met, standing and gates

Race record: 29 bytes per race, races 2..18 (LS) or 2..30 (HS). Record r is race r+2.

| .SAV location | JSON |
|---|---|
| block 22, record r at r*29 | player.vars `race.<race>.<field>`, with names from `world_fields.json` (region "race", base 40781, stride 29) |

The decoder is `campaign_save.cpp:361-376`.

| byte | name | meaning | range | confidence |
|---|---|---|---|---|
| 0 | stage | conversation stage | 0..? | V-code (name only) |
| 1 | standing | Fel: talks offer TRADE at 7..18, refuse at 19..24, other text at ≤6 (`games/lightspeed/dialog/fel.json` start rules and states s1-s5). Every race is clamped 1..24 (`races.cpp:62-68`, `races.h:61-62`). New-game values: `races.cpp:33-46`. | 1..24 | V-code |
| 2-4 | fights_0..2 | won fights at home world / colony / space | 0..255 | V-code (`races.cpp:49-59`) |
| 5 | encounters | | | V-code |
| 6 | contacts | | | V-code |
| 8 | treaty | 1 = treaty signed. The port also mirrors it to `treaty.<race>` (`campaign_save.cpp:370-374`). | 0/1 | V-code, V-file |
| 10 | met | 1 = race met (a hostile ship's name needs it, `campaign_save.cpp:374-375`) | 0/1 | V-code, V-file |
| others | per-race flags (`world_fields.json` `by_index`, e.g. 5/9 `told_cicisbeo_of_fel`) | | | names only; raw, read-only |

- **Counters** (block 23, 23 bytes per race): read-only raw. The port's views are `race_bytes::counter`
  (`races.cpp:26-31`) and `tally.<race>.<n>` / `row.<n>.<k>` (`world_fields.json`).
- **Trade prices** (block 16, one row per race−2, 46 bytes): bytes 0..22 are what the race sells item k for
  (0 = not sold); bytes 23..45 are what it pays (0 = not bought). Items are 0..17 components, 18 fuel and
  19..22 resources. Sources: the manifest comment "trade.price", `trade.h:15-43`, manual values 1..4
  (`Lightspeed_Manual.md:191-193`).
  - Editable in `.SAV` only. The port JSON has no prices: `prices_` is a campaign member that `save_to` does
    not write, and loading resets it from the program (`campaign.h` `prices_`, `campaign_chart.cpp:116-121`).
- **Trade availability** is decided per race by its conversation graph, not by one flag. The tool can
  evaluate a race's start rules with the library's dialog module (§6.4) to find standings that reach a
  state offering "trade". When a rule reads a derived input (e.g. `race.2.standing.band6m1`, made by the
  campaign's private `fill_world_inputs`), the tool says "cannot tell" instead of guessing.

### 4.7 Ending conditions (as the code reads them)

**LS**: the ending starts when the ship arrives at a system holding a deposit 0x14 while
`status.congratulated` is set (`campaign_events.cpp:481-486`, used at `campaign_chart.cpp:744`). The
congratulation page is offered when:
- all four resources ≥ goal (5 in cluster 1, 10 in cluster 2), and
- at least one colony exists (`campaign_chart.cpp:422-449`, `:455-464`).

Reading that page sets `congratulated`. In `.SAV` it is block 52 (`campaign_save.cpp:206`, `:360`).
Confidence: V-code (port). The original LS equivalent was not traced.

**HS**: after a mining action, `ov13.cpp:1056-1061` checks:
- each of the 4 resources (DS:03B8) ≥ `goals[cluster]` (DS:65CE[B043]), and
- DS:03C0 ≠ 0 (block 14).

If both hold, it calls `ov11_1ae4`. The user reports reaching the end of HS after such an edit
(PLAY_FINDINGS.md:496-520). The user also said "you pretty much have to destroy the Fel to win" (session
summary, JSONL line 3813). That is **unverified**: it is not seen in code.

### 4.8 Fields left out on purpose

These are shown only in the raw hex view, read-only unless "unlock raw" is used:
- blocks 9, 11-13, 17, 24-29, 42-51, 53-62;
- system state;
- trailer bytes 0, 1, 4;
- header bytes;
- the race counters;
- `kind_counts[10]`;
- the elapsed time.

Weapons and craft: there is no separate count of fighters or kamikazes. The manual says missiles, kamikazes
and fighters are all built on missile chassis (`Lightspeed_Manual.md:249`, `:268-270`), so "missile
chassis" covers all three.

"Score": the save has no player score. Block 7, which the port calls `score`, is the elapsed time. The status
page's PERFORMANCE RATING is computed, not stored (`campaign_chart.cpp:446-447`).

---

## 5. Names, so the user never types an id

Primary source: the user's own game data, read at run time with the starspeed library. The flow is the same
as `campaign::load` (`campaign.cpp:10-40`):

1. Mount the data directory with `vfs::directory_source::open`.
2. `import::detect_game` (`engine/import/detect.h:43`).
3. `formats::build_program_image` (`engine/formats/original/exe.h:72`).
4. `import::shipped_manifest(build->id)` and `import::extract_content` (`engine/import/manifest.h:84-90`).

String arrays come back as `strings.find("<id>.<i>")` (`manifest.cpp:229`). Tables are
`content.tables[...]` and blobs are `content.blobs[...]` (`engine/content/tables.h:50-54`).

| names | id (manifest) | LS DS | HS DS | values read from the data |
|---|---|---|---|---|
| 23 items (17 components, DATA CASINGS, FUEL, 4 resources) | `item.name` | 6C5E | 7280 | TURBINE, NORMAL BURNER, MANEUVERABLE BURNER, FAST BURNER, ACCELERATOR, NORMAL BLASTER, HIGH ENERGY BLASTER, NORMAL SECONDARY, NEUTRON SECONDARY, RADIATOR, LINKAGE, CONVERTER, CODY TARGETER, HICKOCK TARGETER, OAKLEY TARGETER, VESPUCCI NAVIGATOR, MAGELLAN NAVIGATOR, DATA CASINGS, FUEL, RADIOACTIVE, WATER, ORGANIC, METAL (same in both games) |
| item → (tier row, column) | `trade.item_slot` | 692C | 6D26 | §4.3 |
| races (race−2) | `race.name` | 02EA (17) | 0336 (29) | BROODMASTER, CICISBEO, DIDINIUM, FEL, LUTIN, STENTOR, ACARI, ATHDALDE, AUTOMATA, BALATHIDE, DACIANS, DIGNEE, HALICOT, JOT, MONAD, VENGE, VORTICELLA; HS adds BLEPHARISMA, HUMANS, VITAGEN, THOTH, TRAJAN, VORC, ZOR, COLLECTORS, MOONCHI, RILL, ZEVEULT, ARCHZEVEULT. Race 0 = "NONE", 1 = "HUMAN" (`screens.cpp:52-60`). |
| status labels (TIME, MONTHS, MINING POD, RADIOACTVS ...) | `status.words` | 6403 | 686D | " MINING POD"+"S", "TIME", " MONTHS" |
| engine-room spare listing words | `engine.ui.words` | 5ED6 | 6332 | lower-case tier names |
| system names | the save itself | — | — | name field / `star_system_info.name` |

These values were read with the existing `build/linux-debug/tools/starspeed-inspect <dir> dump` on the data
in `starspeed-oracle/tools/oracle.env` (`STARSPEED_DATA_LS` = `starspeed-re/games/expanded/Lightspeed_(Microprose_Software_Inc)`,
`STARSPEED_DATA_HS` = `.../Hyperspe`), using `scratchpad/saveed/names.py`.

Each column's name is the tier-1 item name without "NORMAL", "CODY" or "VESPUCCI" (TURBINE, BURNER,
ACCELERATOR, BLASTER, SECONDARY, RADIATOR, LINKAGE, CONVERTER, TARGETER, NAVIGATOR, DATA CASINGS). These
generic words are the manual's own (`Lightspeed_Manual.md:590-599`). System names follow §4.2.

**Fallback without game data:** generic labels from the manual (TURBINE, BURNER tier 2, ...; races as
"race 7"). Whether the tool repo may embed the game's own strings is an open question (§12): the starspeed
manifests deliberately hold only locations (`games/lightspeed/manifest.toml:1-3`). Finding the data:
- `--data DIR`, else `$STARSPEED_DATA_LS` / `_HS` (the version word, or the JSON `game` field, picks which),
  else a `~/.config/saveed.toml` setting.

---

## 6. Technology: a C++ tool built on the starspeed library

The user asked to "use starspeed as a library". The recommendation is a C++23 tool that links starspeed's
CMake targets, with **ncursesw** for the TUI. Python and textual are dropped.

### 6.1 How a separate repo consumes starspeed

- starspeed has **no install or export rules**: `grep install(` finds nothing outside `third_party`. So
  `find_package(starspeed)` is impossible.
- The working, proven pattern is the oracle's `add_subdirectory(${STARSPEED_DIR} starspeed)`
  (`starspeed-oracle/CMakeLists.txt:11`, `:21`).
- FetchContent with `SOURCE_DIR` pointed at the checkout is the same thing in other clothes. Use
  `add_subdirectory`.

```cmake
cmake_minimum_required(VERSION 3.25)
project(starspeed-saveed CXX)
set(CMAKE_CXX_STANDARD 23)
set(STARSPEED_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../starspeed" CACHE PATH "starspeed checkout")
set(STARSPEED_BUILD_TESTS OFF CACHE BOOL "" FORCE)      # no GoogleTest fetch (CMakeLists.txt:8, deps.cmake:22-31)
add_subdirectory(${STARSPEED_DIR} starspeed EXCLUDE_FROM_ALL)   # app/ and tools/ are then built only if linked
set(CURSES_NEED_WIDE TRUE)
find_package(Curses REQUIRED)                           # ncursesw 6.6 installed: /usr/include/ncursesw, pkg-config 6.6.20251231
add_library(saveed_core STATIC src/core/...)
target_link_libraries(saveed_core PUBLIC starspeed::formats starspeed::save starspeed::import starspeed::vfs
  starspeed::game_world starspeed::game_trade starspeed::game_survey starspeed::game_combat starspeed::game_dialog
  starspeed::game_dialog_data)
add_executable(saveed src/main.cpp src/tui/...)
target_link_libraries(saveed PRIVATE saveed_core ${CURSES_LIBRARIES})
target_include_directories(saveed PRIVATE ${CURSES_INCLUDE_DIRS})
```

Dependencies that come along (`starspeed/cmake/deps.cmake`):
- EnTT v3.14.0, nlohmann_json v3.11.3 and tomlplusplus v3.4.0. Each is taken from `find_package` if
  present, otherwise **fetched from GitHub** (`deps.cmake:6-20`).
- On this machine they are not installed system-wide (`EnTT_DIR-NOTFOUND` etc. in
  `starspeed/build/linux-debug/CMakeCache.txt`).
- To build offline, point FetchContent at the copies starspeed already fetched:
  `-DFETCHCONTENT_SOURCE_DIR_ENTT=$HOME/Devel/starspeed/build/linux-debug/_deps/entt-src`, and likewise
  `..._TOMLPLUSPLUS` and `..._NLOHMANN_JSON`.
- SDL3 is optional and only reaches `starspeed::platform` / the app (`deps.cmake:33-34`). The targets listed
  above do not pull it in:
  - `game_combat` → core, game_flight, game_space3d (formats);
  - `game_dialog` → content, core, json;
  - `game_world` → content, save, EnTT, json (`games/CMakeLists.txt`).
- **Do not link** `game_campaign`, `game_screens` or `game_ui` in the editor. They bring render, input,
  audio and the whole game.

Coupling: the tool builds against whatever the starspeed checkout holds. Pin a commit in the README and run
the round-trip tests (§10) after updating starspeed.

### 6.2 TUI library

- **ncursesw** (installed, no download, C API, stable): recommended.
- **FTXUI** (nicer widgets, would need FetchContent from GitHub): not recommended. It is not on this machine,
  and the build would depend on the network.

Wrap curses in a thin `tui/` layer: windows, a list widget, a number field and a status line. The editing
model stays independent of it, and the command-line mode (§8) shares it.

### 6.3 Module layout of the new repo

```
starspeed-saveed/
  CMakeLists.txt            (above)
  README.md                 build, STARSPEED_DIR, offline deps, usage
  src/main.cpp              argument parsing: TUI or command mode
  src/core/sav_file.{h,cpp}     .SAV: bytes + formats::parse_sav for decoding; byte patching for writing (§9)
  src/core/json_file.{h,cpp}    port JSON: nlohmann document; validation through save::read_save
  src/core/model.{h,cpp}        the editable game model (§4) over either file kind; one change = one transaction
  src/core/ship.{h,cpp}         slot map (§4.2 table), fit/repair/damage ops on combat::ship_systems
  src/core/names.{h,cpp}        game-data names via import::extract_content; fallback labels
  src/core/presets.{h,cpp}      the presets of §7.3, as lists of model changes
  src/core/validate.{h,cpp}     invariants (§9.3)
  src/core/trade_gate.{h,cpp}   dialog start-rule evaluation for "willing to trade" (§4.6)
  src/tui/...                   curses screens
  src/cli/...                   command mode
  tests/                        GoogleTest or doctest; fixtures copied (not linked) from the oracle saves at test time
```

### 6.4 Library API per aspect

| aspect | starspeed API | gap and fallback |
|---|---|---|
| .SAV parse | `formats::parse_sav` (`engine/formats/original/sav.h:86`), `original_save::word/byte/dword` (`:75-77`), `sav_field_shape` (`:84`), `ship_bytes` (`:80`) | — |
| .SAV write | `formats::write_sav` (`sav.h:91`) | **Not byte-exact** on real saves: `write_cluster` rewrites each name as text+NUL+spaces (`cluster.cpp:369-372`), but the game pads renamed systems with NULs. Verified: `PLAY1.SAV` has 10 such names, and bak..bak6 have 1-10. Fallback: patch bytes in the original buffer at offsets computed from `sav_field_shape`. Starspeed change S1 in §11. |
| cluster tables | `formats::parse_cluster` (`cluster.h:291`), `content::star_system` (`content/cluster.h:11-33`) | read-only use |
| JSON parse/validate | `save::parse_text`, `save::read_save` (`engine/save/save.h:99-104`) with `world_serializers()` (`world_save.h`), `trade::add_cargo_serializer` (`trade_components.h:16`), `survey::add_mining_serializer` (`survey.h:54`) into a scratch `entt::registry` | Use for validation only; edit the `nlohmann::json` document itself (§9.2) |
| JSON write | `nlohmann::json::dump(2)`, the same call as `save::to_text` (`save.cpp:217`) | Do **not** rebuild the document with `write_save`: it drops `cluster` and `ship` (`campaign_save.cpp:64-81` adds them outside it). It also renames legacy `raw.<hex>` variables (`world_save.cpp:78-81`), so the text changes. |
| variable names | `common::variable_name/variable_address/race_field/record_address` (`world_fields.h:12-21`) | — |
| ship slots, working rules | `combat::ship_systems` public members `raw`, `kind_counts`, `spares`, `flash`, `fitted_at/working_at/stamp_at`, `refresh()` (`ship_systems.h:49-79`) | The group sizes are public (`:26`). The slot→column map and `pick_slot` order are private to `engine_room.cpp:121-127` (anonymous namespace), so the tool duplicates the §4.2 table, citing the source. Alternative at run time: the `engine.ui.hits_0..4` blobs (column at byte +14, `campaign.cpp:301-310`). Mapping the five .SAV groups into `raw` (skipping the 2 pad bytes) is private to campaign export/import (`campaign_save.cpp:229-236`, `sav.cpp:262-271`); the tool repeats those 8 lines. |
| item names, races, item→cell | `import::detect_game`, `formats::build_program_image`, `import::shipped_manifest`, `import::extract_content` (§5) | `screens::race_name` lives in `game_screens` (heavy); the tool repeats its 6 lines (`screens.cpp:52-60`) |
| trade rows | `trade::price_row::from_bytes` (`trade.h:43`), constants `trade.h:15-29` | — |
| deposits | `survey::is_mined/deposit_type/no_deposit/mined_marker` (`survey.h:11-22`) | — |
| standing clamp | `common::clamp_standings` (`games/common/campaign/races.h:61-62`) | Lives in `game_campaign` (heavy). Duplicate the clamp to 1..24. |
| trade gate | `dialog::parse_conversation` (`dialog.h:298`), `dialog::holds` (`dialog.h:152`), the shipped graphs `dialogs::shipped(key)` (target `game_dialog_data`; used at `game_internal.h:62-69`) | Derived inputs need campaign code; report "cannot tell" |
| ending checks | none public: `colony_ship_waits` and `congratulate_if_met` are campaign members | Re-implement the two checks of §4.7 as read-only indicators |
| campaign load as an end-to-end check | `campaign::load` + `load_from` / `import_original_save` (`campaign.h:52-53`, `:180-184`, `:191`) | Needs the full game data and builds screens. Use it only in tests (§10), as `journey_screens_oracle_test.cpp:427-438` does. |

---

## 7. TUI screens, keys and presets

Layout: 80x24 minimum.
- Top line: the file and its kind ("PLAY1.SAV · Hyperspeed v3 · 19 systems · cluster 1").
- Left column: section tabs.
- Body: the section.
- Bottom line: key help and the "modified" marker.

### 7.1 Screens

```
┌ saveed ─ PLAY1.SAV · Hyperspeed .SAV v3 · Cerberus? (cluster 1) · 19 systems ──────── [modified] ┐
│ 1 Supplies      │  SUPPLIES                                     value   max   game sets          │
│ 2 Engine room   │ > Fuel                                         242   500   500 at home base    │
│ 3 Hold & spares │   Missile chassis                               10    10   10 at home base     │
│ 4 Resources     │   Mining pods                                    7     3*  3 at home base      │
│ 5 Systems       │   Data casings                                   9     -   +time/50 at home    │
│ 6 Races         │                                                                                │
│ 7 Ending        │   * above what the game itself sets: allowed, warned                           │
│ 8 Raw           │                                                                                │
│ P Presets       │                                                                                │
├─────────────────┴────────────────────────────────────────────────────────────────────────────────┤
│ ↑↓ move  ←→ −/+1  PgUp/PgDn ±10  Enter type value  m max  0 zero  u undo  w write  q quit  ? help│
└──────────────────────────────────────────────────────────────────────────────────────────────────┘
```

```
 ENGINE ROOM                         fitted        working  hit
 Thruster Bay (group 0)
 > slot 0  SECONDARY                NEUTRON (2/2)    yes     -
   slot 1  SECONDARY                NEUTRON (2/2)    yes     -
   slot 2  TURBINE                  TURBINE (1/1)    yes     -
   ...
   slot 6  BURNER                   FAST (3/3)       yes     -
 Screen Generators (group 1)
   slot 11 SECONDARY                — empty —         no     HIT
 ...
 Panels broken by ramming: 0 of 8        counts per type: consistent ✓
 ←/→ tier   e empty   r repair   d damage   R repair all   T all top tier   M mend panels
```

```
 HOLD & SPARES        tier 1   tier 2   tier 3   selector
 > TURBINE              42        ·        ·      tier 1
   BURNER               26        0        9      tier 3
   ACCELERATOR           8        ·        ·      tier 1
   BLASTER              11       10        ·      tier 2
   ...
   DATA CASINGS          9        ·        ·        —
 ←→ column   +/- count   Enter type   s set selector   F fill all to 10
```

```
 SYSTEMS   (current ◆, destination →)              surveyed taken  deposits
 ◆ 5 CICISBEO HOME            CICISBEO              yes      no    ORGANIC
   8 FEL COLONY               FEL                   yes      no    ORGANIC, METAL, METAL
  18 PLANET 1342              —                     yes      no    COLONY ✓
 Enter: open system (deposits: m mined/unmined, c found colony)   g go here   t set destination
```

```
 RACES                       met  treaty  standing  trades at (from graph)
 > FEL                        ✓     ✓       12       7..18 ✓
   CICISBEO                   ✓     ✓        1       cannot tell
   LUTIN                      ✓     -        1       ...
 space toggle met   t toggle treaty   ←→ standing (1..24)   Enter details (raw record, counters, prices)
```

```
 ENDING (Hyperspeed, read from code: ov13.cpp:1056-1061)
   RADIOACTIVE 5/5 ✓   WATER 5/5 ✓   ORGANIC 5/5 ✓   METAL 5/5 ✓
   Colony founded flag: 1 ✓
   → The ending check runs after the next mining action.
```

- **Raw** shows a hex view per block, with the block name, the DS address and the file offset. Edits there
  need `U` (unlock) and a confirmation.
- **Diff** (`D` from anywhere) lists every byte that will change, grouped by field, before writing.

### 7.2 Keys and navigation

| keys | action |
|---|---|
| 1-8 and `P` | sections |
| Tab / Shift-Tab | cycle sections |
| ↑ ↓ | move |
| ← → | change by one step |
| PgUp / PgDn | ±10 |
| Enter | type a number |
| `u` / Ctrl-R | undo / redo (the transaction log) |
| `w` | write: shows the diff, asks y/n, makes the backup, writes atomically |
| `q` | quit; asks when modified |
| `?` | help |
| `/` | search names in the list |

### 7.3 Presets

Each preset is one transaction, so `u` undoes it all.

- **F, Full supplies**: fuel = 500, missile chassis = 10, mining pods = 3 (Shift-F: 10).
- **C, Best components, all working**:
  - every slot fitted = its column's max tier, hit = 0;
  - slot records' tier byte = tier−1;
  - recompute `kind_counts[0..9]`, then `refresh()`;
  - flash all 0;
  - selector[c] = max tier − 1;
  - this is the 2026-10-30 edit.
- **R, Repair only**:
  - every slot with hit = 1 → fitted = its record's tier byte + 1 (or 1), hit = 0;
  - recount, refresh, mend panels.
- **S, Spares**: each existing (tier, column) cell raised to at least 10, never lowered; data casings at
  least 10.
- **T, Race willing to trade** (asks for a race):
  - met = 1;
  - standing = the middle of a band where its graph offers "trade" (Fel: 12);
  - if the graph cannot tell, standing = unchanged and the tool says so;
  - optional `--treaty` sets treaty = 1 (and `treaty.<race>` in JSON);
  - in `.SAV` only, optional "make it sell X": price row buys/sells byte = 1.
- **E, Ending nearly reached**:
  - resources = `goals[cluster]` (HS) or 5 / 10 (LS);
  - HS: block 14 = 1. LS: one type-4 deposit set to 0x14 (the user picks the system; the default is the
    first system with a type-4 deposit) and `congratulated` = 1 (so arriving there ends the game);
  - HS also: mining pods ≥ 1, and the current system has an unmined deposit, so the next mining action runs
    the check. Warn if it has none.
- **A, Survey everything**: `trailer[2]` = 1 on all systems.
- **X, All of F + C + S**: the "god mode" for testing.

---

## 8. Command-line mode

Same model and presets, no curses:

```
saveed show  FILE [--json]                      # everything of §4 as text or JSON
saveed set   FILE fuel=500 missiles=10 pods=3 resources.metal=5 race.fel.treaty=1 race.fel.standing=12 \
             slot.thruster.6=3 spare.burner.3=10 system."PLANET 1342".deposit.3=colony
saveed preset FILE full-supplies best-components spares [--race FEL] [--system "PLANET 1342"]
saveed diff  FILE OTHER                         # field-level differences
saveed check FILE                               # validation only; exit 1 on problems
common: --data DIR, --dry-run (print diff, write nothing), --backup-dir DIR, --force (written-since-load)
```

- Names are matched case-insensitively against the §5 names. Numeric ids are accepted too.
- Exit codes:

  | code | meaning |
  |---|---|
  | 0 | ok |
  | 1 | validation failed |
  | 2 | usage |
  | 3 | file changed since read |
  | 4 | unknown format |

---

## 9. Safety

1. **Never destroy a save.**
   - Before the first write of a session, copy the file to `<file>.saveed-<YYYYmmdd-HHMMSS>.bak` with mode
     and mtime kept. Do not reuse the `.bakN` names: those are the user's from 2026-10-30.
   - Write to a temp file in the same directory, `fsync` it, then `rename` it over the target, then `fsync`
     the directory.
   - Refuse to follow symlinks out of the directory.
2. **Byte-exact for everything untouched.**
   - **.SAV**: keep the original bytes. Each edit is a patch (offset, old bytes, new bytes), checked against
     the old bytes before it is applied. Use `parse_sav` only to decode and locate. Never use `write_sav` to
     produce the file, because of the name-padding problem (§6.4).
   - Test: load, then write with no edits, must give identical bytes for every sample save.
   - **JSON**: parse with nlohmann into an ordered (std::map) document; change only the edited values; dump
     with `dump(2)`, no trailing newline.
   - Check on load whether `dump(2)` of the parsed document equals the file. If it does not (a hand-edited
     file), say so and offer to write in the port's canonical form; the user must confirm.
3. **Validation before writing** (and `check`):
   - `version ∈ {1,3}`;
   - the size equals `2 + 2 + 97N + Σ blocks` (`sav.cpp:192-193`);
   - current and destination < N;
   - every value within the §4 ranges;
   - fitted ≤ max tier of its column;
   - kind_counts equal fitted counts;
   - working equals `refresh()` of fitted;
   - the slot-record column matches §4.2;
   - in JSON: `components[item] == spares[cell]`, `location.system` is a system entity,
     `chart.selected` is in 1..N, standings are 1..24, and `save::read_save` succeeds on a scratch registry.
   - The game itself checks only the version word. Bad values would reach game code unchecked, so validation
     is the tool's job.
4. **Refuse unknown formats.**
   - Any version word other than 1 or 3.
   - JSON without `"format": "starspeed-save"`, or with `version` > 1 (`save.cpp:164-174`).
   - JSON with a `game` that is not one of the three build ids.
   - A file whose blocks do not add up to its size.
   - When the file has mods (`mods` not empty), allow editing but warn that mod components are kept, not
     shown.
5. **The game saving over an edited slot.**
   - The originals write the whole state from memory. The port's `save_to` overwrites too, but
     `export_original_save` refuses to overwrite an existing `.SAV` (`campaign_save.cpp:172-173`).
   - So an edit is lost if the running game saves to the same name before it loads the edited file.
   - The TUI shows this warning on every write ("load this file in the game before saving to it").
   - It also records the file's mtime, size and SHA-256 at load. When writing, it refuses if they changed,
     unless `--force`; then it offers to reload and re-apply the pending transactions by field.
6. Read only, by default, on files outside the save folders: `~/.local/share/starspeed`
   and `--save-dir`. Writing elsewhere needs `--allow-anywhere`. This protects the
   oracle corpus `starspeed-oracle/saves/`.
7. Game data is untrusted input. Use the library's bounds-checked readers (`manifest.h:86-88`). Never
   execute it.

---

## 10. Test plan

Unit tests in the tool repo (no game data needed):
1. **Round trip, .SAV**: for each of the 8 oracle saves and copies of `PLAY1.SAV*`, load and save with no
   edits must give identical bytes. Copy the fixtures to a temp dir at test time; never write to the
   originals.
2. **Round trip, JSON**: build a JSON with the port's serializers in the test (`save::write_save` + the
   `ship`/`cluster` keys, like `starspeed/tests/unit/save_test.cpp:60-80`). Load and save with no edits
   must be identical. Add a document with an unknown component and a legacy `raw.9f4e` variable; both must
   survive unchanged.
3. **Offsets**:
   - v1 N=19: fuel at 1855, spares at 2723, groups at 3679, records at 3860, cluster index at 4740.
   - v3: 1855, 3275, 4855, 5036, 5146.
   - Compute the expected values independently of the code under test (the §3.1 table).
4. **Invariants**: after each preset, on each sample:
   - kind_counts equal fitted counts;
   - working equals `refresh()`;
   - JSON components equal spares;
   - the diff touches only the fields the preset names.
5. **Regression on the 2026-10-30 edit**: applying "best components" to `PLAY1.SAV.bak3` must give the
   same component bytes the hand edit gave in `PLAY1.SAV.bak4`, apart from fields the user changed by play.
   Compare the component blocks only.

Acceptance by the real code, without modifying the other repos (manual or scripted; a long job, so start it
in the evening per the user's preference):

6. **Port**: `starspeed --data $STARSPEED_DATA_LS --save-dir <tmp> --import-sav <edited>.SAV`
   (`app/starspeed/main.cpp:89`, `:123-124`). Headless: add `--keys ... --shot out.png`
   (`main.cpp:139-157`). For JSON, put `<tmp>/quicksave.json` in place and load through the menu keys.
   - Better, a small GoogleTest in the tool repo that links `starspeed::game_campaign` (test-only) and calls
     `campaign::load` + `import_original_save` / `load_from`, then reads back the world. This mirrors
     `starspeed-oracle/tests/journey_screens_oracle_test.cpp:427-438`.
7. **Original code**: use the oracle's existing journey probe and corpus script, exactly as
   `journey_screens_oracle_test.cpp:404-477` does:
   1. Copy the edited file to `<tmp>/C.SAV`.
   2. Run `starspeed-oracle/build/tests/journey_probe "$STARSPEED_DATA_LS" starspeed-oracle/tools/journey/ls_corpus.txt <tmp> 200000`.
      For HS use `build-hs/tests/journey_probe`, `$STARSPEED_DATA_HS` and `hs_corpus.txt`.
      Use `SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy`, as in `tools/journey/reached.py:50-52`.
   3. The script loads C and saves D (`ls_corpus.txt` lines 6-11).
   4. Pass: `<tmp>/D.SAV` exists and every block other than score / score_pending equals the edited file's.
   - Running the existing binaries writes only to `<tmp>`, so no repository is modified. Do not rebuild them
     while a coverage run is going.
8. **In-game spot checks** (by the user):
   - after "C": the engine room shows every part animated, and the cockpit's ship-systems display shows
     everything bright;
   - after "E": the status page congratulation and the ending.

---

## 11. Small starspeed changes that would help (not made)

| # | change | where | benefit |
|---|---|---|---|
| S1 | keep each system's raw 30-byte name field and write it back unchanged unless the name changed | `content/cluster.h` star_system; `cluster.cpp:333-344`, `:369-372` | makes `write_sav` byte-exact on real saves; the tool could then use it directly |
| S2 | rename misleading `original_save::field` names: `engine_class`→`mining_pods`, `score`→`elapsed_time`, `stage`→`current_race`, `unknown_g`→`colony_flag` (HS), `triple`→`resource_goals`, `kind_group`→`spare_selector`, `hold_a..e`→`slot_records_g1..g4,g0`, `last_system_state`→`cluster_index`, `unknown_e`→`in_battle` | `sav.h:29-66` | clarity |
| S3 | public helpers `ship_from_sav(original_save) → ship_systems` / `ship_into_sav` and the slot→column + record-order table | `formats` or `combat` | removes duplication in the tool and in campaign_save.cpp |
| S4 | **port bug**: .SAV import ignores mining pods (block 6 goes to `sav.6.*` variables, while `mining_hold` keeps 3), and export writes them back from those variables, not from `mining_hold` | `campaign_save.cpp:156`, `:243`, `:340-348` | without it, editing pods in a .SAV has no effect in the port |
| S5 | **port gap**: the slot records' tier/source byte (v1 +15, v3 byte 1) is not imported; export writes new-game constants | `campaign_save.cpp:258-283` | port→.SAV export loses tiers |
| S6 | **port gap**: JSON saves keep no trade price rows (`prices_`) and no `mods` in the header | `campaign_save.cpp:60-82` | trade-price edits are possible only in .SAV |
| S7 | a public "player state" API on campaign (set/get ship, cargo) so a headless check need not use `#define private public` as oracle tests do | `campaign.h` | test convenience |

---

## 12. Open questions and unverified items

1. **System names in the UI**: Thruster Bay, Screen Generators, Blaster Turret Bay, Spindrive and Main Gun
   for groups 0..4 are inferred from component types and the manual. They could be checked against
   `engine.ui.zone_text` (`campaign.cpp:316-318`), whose layout was not decoded here.
2. **`refresh()` for HS**: the dependency rules are taken from the LS translation. That they hold
   byte-for-byte for HS is inferred.
3. **Mining pods above 3**: the game never sets more than 3. 10 was played in HS without trouble. LS above 3
   is untested.
4. **LS ending in the original**: only the port's logic was read (`campaign_events.cpp:481`). The
   original LS check was not traced.
5. **HS "destroy the Fel to win"** (user remark): not seen in `ov13.cpp:1056-1061`.
6. **Standing direction for all races**: only the Fel graph was read. Other races' bands come from their
   graphs at run time, and rules on derived inputs stay "cannot tell".
7. **Meanings not known**: blocks 11 and 13, 17 (14 words), 43-48, 51; the HS extra blocks except
   "given"; trailer bytes 0, 1, 4; the 36-byte system state; `kind_counts[10]` = 15 in HS. All of these are
   left out.
8. **HS cluster index 3** (fourth cluster): the goals block has only 3 entries; behaviour there is unknown.
9. **Embedding names**: may the tool repo embed the 23 item names and the race names as a fallback, or must
   names always come from the user's data? The starspeed manifests avoid shipping data. Needs the user's
   decision.
10. **Port JSON**: no real file exists on this machine, so the JSON shapes and the byte-exact claim rest on
    the code (`save.cpp`, `campaign_save.cpp`) and on round-trip tests still to be written.
11. **Hand-edited JSON** with non-UTF-8 names would make `dump` throw (nlohmann's strict UTF-8). Not
    expected, but handle it as "unknown format".
12. The HS trade-row mapping in the 2026-10-30 session (row = race) contradicts the port (row = race−2).
    The design follows the port; confirm with one in-game trade after editing a price.

Scratch scripts used for this research (read-only on all saves):
- `parse.py`, `recs.py`, `counts.py`, `sys.py`, `names.py`, `extract.py`
- in `/tmp/claude-1026/-home-mcduffie-Devel-starspeed/521a3345-f2cc-4f91-9995-208464f379f9/scratchpad/saveed/`
