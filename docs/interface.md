# ss-edit: the new full-screen interface

Status: built (`src/ui/`). This is the design it was built from; the README describes the program. Where the two
differ, the code is right: the mockups' exact spacing was not checked screen by screen.

What the user asked for, and where it is answered:

| Asked for | Where |
|---|---|
| No names in capitals; proper case everywhere | section 6 |
| Inspired by similar tools | section 2 |
| Colour that shows the areas and the states | sections 4 and 7 |
| A layout per section | section 7 |
| Screenshots once built | section 11 |

Contents

1. Principles
2. What was taken from where
3. The frame every screen shares
4. Colour
5. Signs (glyphs) and their plain-ASCII forms
6. How names are shown: proper case
7. Screens, popups and states (mockups at 100 × 30)
8. Sizes: 80 × 24, smaller, larger, and resizing
9. Keys
10. Implementation plan
11. Verification and screenshots
12. Decisions and things left out

How to read the mockups. They are exact to the column: 100 × 30 unless marked 80 × 24. Three marks stand
for things a text file cannot show:

- `[Fast Burner]`: square brackets around a value are **reverse video** (the cell the keys will change).
  The brackets are not drawn; the value keeps its column and the bracket positions are its padding.
- `[ Ship ]` in a box's top edge: the title of the pane that has the keyboard, drawn as a reverse chip.
- `[2 Engine Room•]` in the tab row: the open section, drawn reverse in its accent colour.

Everything else in a mockup is drawn as shown.

---

## 1. Principles

1. **Nothing shouts.** Every name is in proper case (section 6). Reverse video and bold are kept for the
   few things that need the eye: the cursor, the open section, a problem.
2. **A place has a colour; a state has a colour; the two never share a spot.** Each of the six sections has
   an accent. It is used only for that section's chrome: its tab, the border and title of its focused pane,
   its cursor cell and the keys in the key bar. State colours (working, damaged, changed and so on) are
   used only inside the data. So a pink border always means "Races" and a red word always means "bad".
3. **Colour is never alone.** Every state also has a sign or a word (`▒▒□ Not Working`, `• ` for changed,
   `● Yes`). The interface is complete in one colour and in plain ASCII.
4. **Each section is laid out for its data.** Gauges for supplies, a board and a table for the engine room,
   a grid for spares, list and detail for systems, a table for races, a checklist for the expedition.
5. **One cursor, and you can see what a key will change.** The row has a pointer (`►`), the exact cell is in
   reverse video, and the line above the messages names the field, its command-line key, its range and what
   the file holds.
6. **Arrows move, they never change a value.** (A change from today; see section 9 for the reason.)
7. **The file is safe by default.** Unwritten changes are counted in the header and marked on tabs, rows
   and cells; writing shows every change first; undo, redo and "back to the file's value" are one key each.
8. **It draws from the window size alone.** No state depends on a size, so a resize just redraws.
9. **It can be tested without a terminal.** Views draw into a grid of cells; ncurses is only the last step.

---

## 2. What was taken from where

Looked at for this design: lazygit (configuration reference), btop (README), k9s (skins reference), the
NO_COLOR convention (no-color.org). From memory, not re-read: htop, Midnight Commander, ncdu, and the
trainers and save editors of DOS-era games.

| Idea | From | Used for |
|---|---|---|
| Number keys jump between panels, and the number is shown in the panel's label | lazygit | The tab row `1 Supplies … 6 Expedition` |
| Focused pane has a coloured border, others a plain one; a second colour while searching | lazygit | Pane focus; the Find line |
| The selected row keeps its own colours on a tinted background instead of full reverse | lazygit | Row tint under the cursor (256 colours) |
| A stack of side panels as an index, with the main pane following | lazygit, Midnight Commander | Engine Room and Systems: index on the left, fields on the right |
| Titled boxes; keys shown highlighted inside the chrome | btop | Boxes with titles; the key bar's coloured keys |
| Meters that change colour with their level; a low-colour and a TTY mode with fewer signs | btop, htop | Fuel gauge; the 8-colour, no-colour and ASCII modes |
| One colour per kind of change (new, modified, error, done) used everywhere | k9s | The state roles of section 4.3 |
| A one-line flash for what just happened; a header with where you are | k9s | The message line; the header bar |
| Type to narrow a list | k9s, lazygit | Popups filter as you type |
| Search that jumps and marks, with next and previous | htop (F3), less | `/`, `n`, `N` |
| A permanent bar of the keys that work right now | Midnight Commander, htop | The key bar |
| A count and a bar per row | ncdu | Supplies, spares, standing |
| A list of items with their numbers, typed over in place; "max all" in one key | DOS trainers and save editors | Number entry, `m`, presets |
| Item tiers coloured by quality | Role-playing game inventories | The three tier colours |
| The signs of code page 437 | DOS programs | The sign set of section 5 |
| `NO_COLOR` set and not empty means no colour | no-color.org | Colour detection |

---

## 3. The frame every screen shares

```text
row 0        header bar     file │ game │ format │ cluster │ where the ship is            change count
row 1        tab row        1 Supplies  2 Engine Room  3 Spares  4 Systems  5 Races  6 Expedition
rows 2..H-4  body           the section's own layout (25 rows at 100 × 30; 19 rows at 80 × 24)
row H-3      field line     command-line key │ what the file holds │ range or choices │ note
row H-2      message line   what just happened, or the Find prompt
row H-1      key bar        the keys that work here
```

- **Header bar.** Parts are separated by ` │ `. The file name is exactly as on disk (never re-cased). The
  game name is in the game's colour. On the right: `No Changes` (dim) or `• 3 Not Written` (changed
  colour). The count is the number of fields that differ from the file.
- **Tab row.** A section with unwritten changes has `•` after its name. The open section is reverse in its
  accent; the others show their digit in their own accent and their name in plain text. `p Presets` sits at
  the right when there is room (100 columns and up).
- **Body.** One or more boxes. The box that has the keyboard has its border in the section accent and its
  title as a reverse chip; other boxes have a dim border and an accent-coloured title. A box's bottom edge
  can carry a short summary at the right (`9 of 13 Working`, `1–19 of 29 ▼`).
- **The gutter.** The first two columns inside a box are the gutter: column one is the pointer (`►` in the
  pane with the keyboard, `»` in a pane without it), column two is `•` when the row's value differs from
  the file. Rows with several values (Races, Spares) put the `•` inside each cell instead.
- **Field line.** For the field under the cursor: its command-line key (so the user learns
  `ss-edit set FILE key=value` by reading), `Was …` if it differs from the file, then `0 to 99` or
  `Takes A · B · C`, then the field's note. For a row that is not a field it is a one-line summary. Parts
  that do not fit are dropped from the right.
- **Message line.** Empty most of the time. Plain for information, good colour after a write, warn colour
  for a note about the save, bad colour for an error. A message stays until the next key.
- **Key bar.** `Key Label` pairs, the key in the section accent and bold, the label dim. Each view gives its
  pairs in order of importance; pairs that do not fit are dropped from the end, but `w Write` and `q Quit`
  are always kept. `? Help` lists everything.

---

## 4. Colour

### 4.1 Modes and how they are chosen

Colour depth, first match wins:

1. `--color=256|8|none` on the command line, else the variable `SS_EDIT_COLOR` with the same values.
2. `NO_COLOR` set and not empty: none.
3. `has_colors()` false: none. `COLORS >= 256`: 256. `COLORS >= 8`: 8. Otherwise none.

Background, first match wins (it matters in 256-colour mode, and for one role in 8-colour mode):

1. `--theme=dark|light`, else `SS_EDIT_THEME`.
2. `COLORFGBG` if set: take the number after the last `;`. 0 to 6 and 8 mean dark; 7 and 9 to 15 mean light.
3. Dark.

Signs: Unicode when `nl_langinfo(CODESET)` is `UTF-8`, plain ASCII otherwise. `--ascii` or `SS_EDIT_ASCII=1`
forces ASCII.

The terminal's own background is always kept (`use_default_colors()`, background `-1`) except for the
header bar, the row tint, cursor cells, tab chips and Find marks. The terminal's default foreground is used
for ordinary text, so ordinary text is right on any background without detection.

### 4.2 Section accents

Used only for chrome (principle 2).

| Section | Role name | Dark, 256 | Light, 256 | 8 colours | Why this colour |
|---|---|---|---|---|---|
| Supplies | `acc_supplies` | 43 `#00d7af` | 30 `#008787` | cyan | Stores, cool and plain |
| Engine Room | `acc_engine` | 173 `#d7875f` | 130 `#af5f00` | yellow | Copper, machinery |
| Spares | `acc_spares` | 141 `#af87ff` | 92 `#8700d7` | magenta | |
| Systems | `acc_systems` | 75 `#5fafff` | 26 `#005fd7` | blue | Space |
| Races | `acc_races` | 211 `#ff87af` | 162 `#d70087` | red | Living things |
| Expedition | `acc_expedition` | 149 `#afd75f` | 64 `#5f8700` | green | The goal |
| Presets, file picker, other popups | `acc_plain` | 252 `#d0d0d0` | 238 `#444444` | default | Belongs to no section |

In 8-colour mode accents are always bold. In no-colour mode an accent is bold, and its reverse chip is
plain reverse video.

How an accent is applied:

| Element | 256 colours | 8 colours | No colour |
|---|---|---|---|
| Open tab | black (16) on accent, bold; on light: white (231) on accent | reverse, accent, bold | reverse, bold |
| Other tabs | digit in that tab's accent; name default | same | digit bold |
| Border of the focused box | accent | accent | default |
| Title of the focused box | chip: as the open tab | reverse, accent | reverse |
| Title of other boxes | accent text | accent text | bold |
| Border of other boxes | `faint` | `dim` | default |
| Pointer `►` | accent, bold | accent, bold | bold |
| Cursor cell (the value under the cursor) | as the open tab | reverse, accent, bold | reverse, bold |
| Keys in the key bar | accent, bold | accent, bold | bold |

### 4.3 States and other roles

Every role, with its companion sign or word (never colour alone).

| Role | Means | Dark, 256 | Light, 256 | 8 colours | No colour | Sign or word |
|---|---|---|---|---|---|---|
| `text` | Ordinary text | default | default | default | normal | |
| `dim` | Labels of lesser weight, notes, key-bar labels, read-only values | 245 | 242 | default + `A_DIM` | `A_DIM` | "Shown Only" where it is a value |
| `faint` | Unfocused borders, rules, the empty part of a gauge, a body with no deposit | 240 | 249 | default + `A_DIM` | `A_DIM` | `░`, `·`, `—` |
| `header` | Header bar | 252 on 237 | 235 on 252 | reverse | reverse | |
| `tint` | Background of the cursor's row | on 236 | on 254 | none | none | `►` |
| `good` | Working; yes; met; surveyed; goal met; written | 77 `#5fd75f` | 28 `#008700` | green | bold | `■`, `●`, "Working", "Yes", "Met" |
| `warn` | Fitted but not working; a gauge under half; a note about the save | 208 `#ff8700` | 166 `#d75f00` | yellow | bold | `▒`, "Not Working", "Note:" |
| `bad` | Damaged; a gauge under a fifth; an error; a refused value | 203 `#ff5f5f` | 160 `#d70000` | red, bold | bold, underline | `×`, "Damaged" |
| `off` | Empty slot; no; not met; not surveyed; zero count | 244 | 246 | default + `A_DIM` | `A_DIM` | `·`, `○`, "Empty", "No" |
| `changed` | Differs from the file, not yet written | 227 `#ffff5f`, bold | black (16) on 228 `#ffff87` | dark: yellow, bold. light: black on yellow | bold, underline | `•` |
| `tier1` | Tier 1, and components with one tier | 252 | 240 | default | normal | `■□□` |
| `tier2` | Tier 2 | 81 `#5fd7ff` | 25 `#005faf` | cyan | normal | `■■□` |
| `tier3` | Tier 3 | 177 `#d787ff`, bold | 127 `#af00af`, bold | magenta, bold | bold | `■■■` |
| `res_radioactive` | Resource 0 | 207 `#ff5fff` | 164 `#d700d7` | magenta | normal | `R`, the name |
| `res_water` | Resource 1 | 39 `#00afff` | 32 `#0087d7` | cyan | normal | `W` |
| `res_organic` | Resource 2 | 70 `#5faf00` | 22 `#005f00` | green | normal | `O` |
| `res_metal` | Resource 3 | 250 `#bcbcbc` | 241 `#626262` | default | normal | `M` |
| `mined` | A deposit already mined | 244 | 246 | default + `A_DIM` | `A_DIM` | lower-case letter, "Mined" |
| `colony_site` | A colony site not used | 252 | 240 | default | normal | `◊`, "No Colony" |
| `colony` | A colony founded | 220 `#ffd700`, bold | 136 `#af8700`, bold | yellow, bold | bold | `♦`, "Colony Founded" |
| `ship` | Where the ship is | 231, bold | 16, bold | default, bold | bold | `▲`, "Here" |
| `course` | Where the course is set | 75 | 26 | blue, bold | normal | `→`, "Course" |
| `stand_low` | Standing 1 to 8 | 132 `#af5f87` | 175 `#d787af` | magenta + `A_DIM` | normal | the number, bar length |
| `stand_mid` | Standing 9 to 16 | 169 `#d75faf` | 162 `#d70087` | magenta | normal | the number, bar length |
| `stand_high` | Standing 17 to 24 | 218 `#ffafd7`, bold | 89 `#87005f`, bold | magenta, bold | bold | the number, bar length |
| `match` | Text found by Find | 16 on 215 `#ffaf5f` | 16 on 215 | black on yellow | reverse, underline | (position; `n` goes there) |
| `game_ls` | Lightspeed | 81 | 25 | cyan | normal | the name |
| `game_hs` | Hyperspeed | 213 `#ff87ff` | 127 | magenta | normal | the name |
| `popup` | Popup border and title | 252, bold | 238, bold | default, bold | bold | double-line border |

Notes on the choices:

- **Standing has no good and bad end.** The model's own note says "what it means is the race's own", so a
  red-to-green scale would lie. The three roles are one hue growing stronger: more standing, more ink.
- **Tiers** follow the quality colours of inventory screens (plain, blue, purple). The pips say the same.
- **Gauges.** The filled part is: fuel `good` at half or more, `warn` under half, `bad` under a fifth; a
  resource in its resource colour; standing in its standing role; goals met `good` when all are met and
  `warn` before; every other gauge in the section accent. The empty part is `faint`.
- **Yes and no** always use `good` + `●` and `off` + `○`, whatever the field.
- **Progress** uses `off` for none, `warn` for some, `good` for done.

### 4.4 Pairs and attributes

- Each role is one foreground. In 256-colour mode it needs two ncurses pairs: on the default background
  and on the row tint. Roles with their own background (`header`, `changed` on light, `match`, the six
  accent chips, `acc_plain` chip) need one. That is about 80 pairs: keep the total under 256 so that
  `COLOR_PAIR(n)` in an `attr_t` is enough and no extended-pair calls are needed.
- In 8-colour mode there is no tint: at most 20 pairs (a terminal may have only 64).
- Build the table once in `terminal::terminal()`: `attr_t attr(role, bool on_tint)`.
- `A_DIM` is used only where `termattrs() & A_DIM` says it exists; otherwise the role is drawn normal. In
  256-colour mode `dim` and `faint` are real greys, not `A_DIM`.
- Never use `A_BLINK`, `A_ITALIC` or `A_STANDOUT`.
- Underline is used only in no-colour mode (`bad`, `changed`, `match`).

---

## 5. Signs (glyphs) and their plain-ASCII forms

Every sign is in WGL4, the set that grew out of DOS code page 437 and that Windows, macOS and Linux
monospace fonts all carry (checked here against DejaVu Sans Mono). Rounded corners, heavy lines, braille,
check marks and emoji are not in it and are not used. Each sign is one column wide.

| Use | Sign | Code point | ASCII |
|---|---|---|---|
| Box, single | `┌ ┐ └ ┘ ─ │` | U+250C 2510 2514 2518 2500 2502 | `+ + + + - \|` |
| Box, double (popups) | `╔ ╗ ╚ ╝ ═ ║` | U+2554 2557 255A 255D 2550 2551 | `+ + + + = \|` |
| Rule inside a box | `─` | U+2500 | `-` |
| Header separator | `│` | U+2502 | `\|` |
| Pointer, pane with the keyboard | `►` | U+25BA | `>` |
| Pointer, pane without it | `»` | U+00BB | `-` |
| Changed, not written | `•` | U+2022 | `*` |
| Gauge: full, half, empty | `█ ▌ ░` | U+2588 258C 2591 | `# = -` |
| Slot working; tier pip filled | `■` | U+25A0 | `#` |
| Tier pip not reached | `□` | U+25A1 | `-` |
| Slot fitted, not working | `▒` | U+2592 | `%` |
| Slot damaged | `×` | U+00D7 | `x` |
| Slot empty; body with no deposit | `·` | U+00B7 | `.` |
| Yes; no | `● ○` | U+25CF 25CB | `+ -` |
| Colony site; colony | `◊ ♦` | U+25CA 2666 | `c C` |
| Ship is here | `▲` | U+25B2 | `^` |
| Course; "becomes" in a change | `→` | U+2192 | `>` and `->` |
| More above; more below | `▲ ▼` | U+25B2 25BC | `^ v` |
| Nothing fitted; no tier | `—` | U+2014 | `-` |
| Cut short | `…` | U+2026 | `~` |
| Separator in a list of choices | `·` | U+00B7 | `.` |
| Arrows in the key bar | `↑ ↓ ← →` | U+2191 2193 2190 2192 | `^ v < >` |
| Deposits | `R W O M` / `r w o m` | letters | the same |

Rules:

- Keep the signs in one table, `glyph(id)`, returning the Unicode or the ASCII string. Layout code asks the
  table for the display width (`→` is one column, `->` is two).
- Draw with wide-character calls and literal code points. Never use the `ACS_*` macros: on a UTF-8
  terminal they can switch character sets, which `tmux capture-pane` shows as stray bytes.
- All of these are "ambiguous width" in Unicode. A terminal set to draw ambiguous characters two columns
  wide (some East Asian setups) will break the layout: `--ascii` is the answer and `? Help` says so.
- Deposit letters are the first letter of the resource's displayed name, upper case when not mined, lower
  case when mined. If two resources ever share a first letter, use the digits 1 to 4 for all four.

---

## 6. How names are shown: proper case

The user's rule: every name is in proper case, "Fast Burner", "High Energy Blaster", "Former Broodmaster
Home", "Planet 1342", "Broodmaster", "Radioactive". Not capitals, not all lower case.

### 6.1 What is in proper case, and what is not

| Kind of text | Case | Examples |
|---|---|---|
| Names from the game (components, races, resources, star systems) | Proper case, by `proper_case()` | `Fast Burner`, `Blepharisma`, `Hot System 1` |
| Our own names: sections, groups, field labels, column headings, box titles, popup titles, preset names | Proper case, written so in the source | `Engine Room`, `Resources in the Hold`, `Ship Is At`, `Repair the Ship` |
| Values that are words | Proper case | `Yes`, `No`, `Empty`, `Damaged`, `Not Mined`, `Colony Founded`, `None`, `No One` |
| Key-bar labels, header and tab text, short status words | Proper case | `By Ten`, `3 Not Written`, `9 of 13 Working` |
| Sentences: messages, notes, descriptions, help text, popup body text | Sentence case, with a full stop if a full sentence | `The base gives 10`, `Nothing to undo.` |
| File names and folders | Exactly as on disk | `PLAY1.SAV`, `slot2.json` |
| Command-line keys, options and variables | Exactly as typed | `slot.thruster.6`, `--data`, `STARSPEED_DATA_HS` |
| Format and game names | As their owners write them | `.SAV`, `Lightspeed`, `Hyperspeed` |

### 6.2 `proper_case(text)`: the exact rules

Input is a name as the game holds it (capitals) or one of our own. Output differs from the input **only in
the case of ASCII letters**: no character is added, removed or moved. That is what keeps keys working (6.4).

Split the text at spaces into words. For each word, in this order, the first rule that fits decides:

1. **A word with a digit in it.** If it is digits followed by `ST`, `ND`, `RD` or `TH` (any case), the
   letters become lower case: `2ND` → `2nd`. Otherwise it is left exactly as it came: `1342`, `#2`, `3D`,
   `X15`.
2. **A word in the fixed list** (compared without regard to case) takes the list's spelling. The list
   starts with the short forms that could turn up in file-derived or future names and must stay as written:
   `LS`, `HS`, `EGA`, `VGA`, `MCGA`, `CGA`, `DOS`, `UFO`. Nothing in either game's data needs this list
   today; it is where a future exception goes, one line each.
3. **A roman numeral.** A word that is not the first word, made only of `I`, `V` and `X`, and a well-formed
   numeral from 1 to 39 (`I`, `II`, `III`, `IV`, `V`, `VI` … `XXXIX`) stays in capitals: `COLONY III` →
   `Colony III`. A trailing full stop or comma is ignored for the test. (No English word is made only of
   these three letters except "I", which is a capital anyway.)
4. **A small word.** `a`, `an`, `and`, `as`, `at`, `but`, `by`, `for`, `from`, `in`, `into`, `of`, `on`,
   `or`, `the`, `to`, `with` are lower case, unless the word is the first or the last of the text or follows
   a colon: `RESOURCES IN THE HOLD` → `Resources in the Hold`; `SHIP IS AT` → `Ship Is At`.
5. **Any other word.** First letter upper case, the rest lower case, with these refinements inside the
   word:
   - **Hyphen and slash:** each part is capitalised by itself. `HIGH-ENERGY` → `High-Energy`.
   - **Apostrophe:** the letter after it stays lower case (`TRAJAN'S` → `Trajan's`), unless exactly one
     letter stands before the apostrophe and two or more after it (`O'NEIL` → `O'Neil`, `D'ARC` → `D'Arc`).
   - **`Mc` prefix:** a word of four or more letters starting `MC` becomes `Mc` plus a capital:
     `MCCOY` → `McCoy`. There is no rule for `Mac` (it would spoil `Machine`).
   - **Opening bracket or quote:** the first letter after `(`, `[`, `"` is the one capitalised.
     `(BROODMASTER)` → `(Broodmaster)`.
   - **Full stops:** an initial keeps its capital (`L.` → `L.`); a word with a full stop inside is
     capitalised after each stop (`E.T.` → `E.T.`).
6. Characters that are not ASCII letters are never changed (the games use code page 437 above 127).

The function gives the same result when run on its own output.

### 6.3 Every name the games and the tool hold today

| As held | As shown |
|---|---|
| `TURBINE`, `ACCELERATOR`, `RADIATOR`, `LINKAGE`, `CONVERTER` | `Turbine`, `Accelerator`, `Radiator`, `Linkage`, `Converter` |
| `NORMAL BURNER`, `MANEUVERABLE BURNER`, `FAST BURNER` | `Normal Burner`, `Maneuverable Burner`, `Fast Burner` |
| `NORMAL BLASTER`, `HIGH ENERGY BLASTER` | `Normal Blaster`, `High Energy Blaster` |
| `NORMAL SECONDARY`, `NEUTRON SECONDARY` | `Normal Secondary`, `Neutron Secondary` |
| `CODY TARGETER`, `HICKOCK TARGETER`, `OAKLEY TARGETER` | `Cody Targeter`, `Hickock Targeter`, `Oakley Targeter` |
| `VESPUCCI NAVIGATOR`, `MAGELLAN NAVIGATOR` | `Vespucci Navigator`, `Magellan Navigator` |
| `DATA CASINGS`, `FUEL` | `Data Casings`, `Fuel` |
| `RADIOACTIVE`, `WATER`, `ORGANIC`, `METAL` | `Radioactive`, `Water`, `Organic`, `Metal` |
| Slot labels `BURNER 1`, `SECONDARY 2` | `Burner 1`, `Secondary 2` |
| Without the game files: `BURNER tier 2`, `RACE 7` | `Burner Tier 2`, `Race 7` |
| `BROODMASTER`, `CICISBEO`, `FEL`, `ARCHZEVEULT`, `HUMANS` … (all 29 are one word) | `Broodmaster`, `Cicisbeo`, `Fel`, `Archzeveult`, `Humans` |
| `HUMAN`, `no one` (the model's own) | `Human`, `No One` |
| `FORMER BROODMASTER HOME`, `NEW DACIAN COLONY` | `Former Broodmaster Home`, `New Dacian Colony` |
| `BROODMASTER COLONY 3`, `HOT SYSTEM 1`, `PLANET 1342` | `Broodmaster Colony 3`, `Hot System 1`, `Planet 1342` |
| `FEL HOMEWORLD`, `ATHDALDE HUSK`, `ABANDONED ACARI WORLD` | `Fel Homeworld`, `Athdalde Husk`, `Abandoned Acari World` |
| A second system of the same name: `COLD SYSTEM 1 #2` | `Cold System 1 #2` |
| Ship systems (already so): `Thruster Bay`, `Screen Generators`, `Blaster Turret Bay`, `Spindrive`, `Main Gun` | unchanged |

Our own names, as they must be written in the source (the test in 10.6 checks that `proper_case` leaves
each of them alone):

| Now | Becomes |
|---|---|
| Section `Engine room` | `Engine Room` |
| Group `Resources in the hold` | `Resources in the Hold` |
| Group `Panels broken by ramming` | `Panels Broken by Ramming` |
| Group `The ship` | `The Ship` |
| Group `Toward the ending` | `Toward the Ending` |
| Group `Where it stands (read only)` | `Where It Stands`, with the tag `Shown Only` |
| `Missile chassis`, `Mining pods`, `Data casings` | `Missile Chassis`, `Mining Pods`, `Data Casings` |
| `Broken panels` | `Broken Panels` |
| `Ship is at`, `Course set to` | `Ship Is At`, `Course Set To` |
| `Treaty signed` | `Treaty Signed` (column heading in the table: `Treaty`) |
| `Body 3: ORGANIC`, `Body 3: colony site` | `Body 3: Organic`, `Body 3: Colony Site` |
| `Goals page has been read` | `Goals Page Has Been Read` |
| `A colony has been founded` | `A Colony Has Been Founded` |
| `Resource goals met`, `Colonies` | `Resource Goals Met`, `Colonies` |
| Values `damaged`, `empty`, `yes`, `no`, `none` | `Damaged`, `Empty`, `Yes`, `No`, `None` |
| Values `not mined`, `mined`, `no colony`, `colony founded` | `Not Mined`, `Mined`, `No Colony`, `Colony Founded` |
| Group suffix `(in this cluster)` | tag `In This Cluster` |
| Presets `Full supplies`, `Best ship`, `Repair the ship`, `Stock spares`, `Everything for the ship`, `Survey every system`, `Befriend a race`, `Near the ending` | `Full Supplies`, `Best Ship`, `Repair the Ship`, `Stock Spares`, `Everything for the Ship`, `Survey Every System`, `Befriend a Race`, `Near the Ending` |

Notes stay sentences but start with a capital: `The base gives 10`, `500 is full`.

### 6.4 Why the command line keeps working

- Keys are made with `slug()`, which lower-cases and turns everything else into hyphens. Because
  `proper_case` changes only the case of letters, `slug(proper_case(x)) == slug(x)` for every `x`. So
  `spare.fast-burner`, `race.broodmaster.standing` and `system.planet-1342.deposit.3` are the same keys
  as today.
- Values are matched by `slug` too (`field::read`), so `slot.gun.4=damaged`, `=Damaged`, `=DAMAGED`,
  `=fast-burner` and `="Fast Burner"` all work, as do `yes`, `no`, `max` and numbers.
- `show FILE engine-room` still finds the section, since `slug("Engine Room")` is `engine-room`.
- `--race fel` goes through `race_named`, which compares slugs.
- `show`, `diff` and `preset` print names in proper case from now on. Their keys column is unchanged.

---

## 7. Screens, popups and states

Sample data in the mockups is from a real Hyperspeed save, with a few values changed to show every state.

### 7.1 Supplies

Two boxes of gauge rows. One cursor runs through both; the box holding it has the keyboard.

```text
 PLAY1.SAV │ Hyperspeed │ Original .SAV │ Cluster 1 │ At Former Broodmaster Home    • 3 Not Written 
 [1 Supplies•]  2 Engine Room•   3 Spares    4 Systems    5 Races    6 Expedition         p Presets 
┌─[ Ship ]─────────────────────────────────────────────────────────────────────────────────────────┐
│  Supply              Held  Against What the Base Gives         Note                              │
│  Fuel                 500  ██████████████████████████████      500 is full                       │
│►•Missile Chassis      [10] ██████████████████████████████      The base gives 10                 │
│  Mining Pods            6  ██████████████████████████████ +3   The base gives 3                  │
│  Data Casings          13  ██████████████████████████████ +3                                     │
└──────────────────────────────────────────────────────────────────────────────────────────────────┘
┌─ Resources in the Hold ──────────────────────────────────────────────────────────────────────────┐
│  Resource            Held  Toward the Goal of 5                Goal                              │
│  Radioactive            5  ██████████████████████████████      ● Met                             │
│  Water                  7  ██████████████████████████████ +2   ● Met                             │
│  Organic                4  ████████████████████████░░░░░░      ○ Needs 1 More                    │
│  Metal                  1  ██████░░░░░░░░░░░░░░░░░░░░░░░░      ○ Needs 4 More                    │
└──────────────────────────────────────────────────────────────────────────────────────────────────┘
                                                                                                    
                                                                                                    
                                                                                                    
                                                                                                    
                                                                                                    
                                                                                                    
                                                                                                    
                                                                                                    
                                                                                                    
                                                                                                    
                                                                                                    
 missiles │ Was 2 │ 0 to 99 │ Missiles, kamikazes and fighters; the base gives 10                   
                                                                                                    
 ↑↓ Move  +/- Change  [ ] By Ten  Enter Type  m Most  0 Zero  / Find  u Undo  w Write  q Quit       
```

| Element | Role |
|---|---|
| Tab `[1 Supplies•]`, border and `[ Ship ]` chip, `►`, cursor cell `[10]`, key-bar keys | `acc_supplies` |
| `•` in the gutter, `•` on the two tabs, `• 3 Not Written` | `changed` |
| Row under the cursor | `tint` |
| Column headings, notes, `+3` | `dim` |
| Fuel gauge | `good` (half or more), `warn`, `bad` (under a fifth) |
| Other Ship gauges | `acc_supplies`; empty part `faint` |
| Resource names, their numbers and gauges | `res_radioactive`, `res_water`, `res_organic`, `res_metal` |
| `● Met` / `○ Needs 1 More` | `good` / `off` |
| Border and title of `Resources in the Hold` (no keyboard) | `faint` border, `acc_supplies` title |

Layout: gutter 2, name 18, number 7 (right-aligned, one pad each side for the cursor cell), gauge 30 (20 at
80 columns; one cell per 1/30 of the scale, half cells with `▌`), overflow 6, note to the end.

A gauge's full scale is the field's `scale` (10.2): fuel 500; chassis, casings and each spare 10 and pods 3
(what the base gives, the field's `top`); resources the expedition's goal. A value above the scale shows a
full gauge and `+N`.

Keys here: `↑ ↓` move, `+ -` one, `[ ]` ten, `Enter` type a number, `m` the most (`top`), `0` zero.

A save with no ship (an old port save) has no Data Casings row; nothing else changes.

### 7.2 Engine Room

Left: the ship's five systems as a board, one sign per slot, grouped by kind of component, with the count
of working slots. It is an index and a map of the whole ship's health at once. Right: the slots of the
system the cursor is in, as a table.

```text
 PLAY1.SAV │ Hyperspeed │ Original .SAV │ Cluster 1 │ At Former Broodmaster Home    • 3 Not Written 
  1 Supplies•  [2 Engine Room•]  3 Spares    4 Systems    5 Races    6 Expedition         p Presets 
┌─ Ship Systems ─────────────────┐┌─[ Blaster Turret Bay ]─────────────────────────────────────────┐
│ •Thruster Bay                  ││  Slot             Fitted                 Tier   State          │
│  ■■ ■■ ■■ ■■■■           10/10 ││  Blaster 1        Normal Blaster         ■□     Working        │
│                                ││  Blaster 2        Normal Blaster         ■□     Working        │
│  Screen Generators             ││  Blaster 3        Normal Blaster         ■□     Working        │
│  ■■■ ■■■ ■■■ ■■ ■        12/12 ││  Blaster 4        Normal Blaster         ■□     Working        │
│                                ││  Linkage 1        Linkage                ■      Working        │
│»•Blaster Turret Bay            ││  Linkage 2        Linkage                ■      Working        │
│  ■■■■ ■■×■ ··■■ ▒         9/13 ││►•Linkage 3       [—]                     ×      Damaged        │
│                                ││  Linkage 4        Linkage                ■      Working        │
│  Spindrive                     ││  Radiator 1       —                      ·      Empty          │
│  ■■■■■■ ■■■■■■ ■         13/13 ││  Radiator 2       —                      ·      Empty          │
│                                ││  Radiator 3       Radiator               ■      Working        │
│  Main Gun                      ││  Radiator 4       Radiator               ■      Working        │
│  ■■ ■ ■ ■ ■ ■              7/7 ││  Targeter 1       Oakley Targeter        ▒▒▒    Not Working    │
│                                ││                                                                │
│  Broken Panels            None ││                                                                │
│                                ││                                                                │
│  ■■□ Tier 2 of 3, Working      ││                                                                │
│  ▒▒□ Fitted, Not Working       ││                                                                │
│  ×   Damaged      ·  Empty     ││                                                                │
│                                ││                                                                │
│                                ││                                                                │
│                                ││                                                                │
└────────────────────────────────┘└────────────────────────────────────────────── 9 of 13 Working ─┘
 slot.blaster.6 │ Was Linkage │ Takes Damaged · Empty · Linkage                                     
                                                                                                    
 ↑↓ Move  +/- Change  Space Next  Enter Pick  m Best  0 Empty  / Find  u Undo  w Write  q Quit      
```

| Element | Role |
|---|---|
| Tab, right box border and chip, `►`, cursor cell, key-bar keys | `acc_engine` |
| Left box (no keyboard): border `faint`, title `acc_engine`, `»` `dim` | |
| Board signs and the table's Tier and State columns | `■` `good`; `▒` `warn`; `×` `bad`; `·` `off` |
| `10/10` (all working) / `9/13` | `good` / `warn`; `bad` if none work |
| Name in the Fitted column | `tier1`, `tier2` or `tier3`; `—` `off` |
| Tier pips | filled pips in the state's role (`good` or `warn`), `□` `faint` |
| State word | `good`, `warn`, `bad`, `off` |
| Slot names | `text` |
| `•` in either gutter | `changed` |
| Legend at the foot of the left box | each sign in its role, words `dim` |

The Tier column carries both tier and state: `■■□` is tier 2 of 3 and working, `▒▒□` is tier 2 of 3 fitted
but not working, `×` is damaged, `·` is empty. A component with one tier shows one pip.

Layout at 100 columns: left box 34 wide, right box 66. Right box: gutter 2, slot 16, fitted 24, tier 7,
state 11. The right box's bottom edge reads `N of M Working`.

Behaviour:

- `↑ ↓` walk every slot of the ship in order, then Broken Panels; the right box and the `»` follow. Crossing
  from the last slot of one system goes to the first of the next.
- `PgUp PgDn` go to the first slot of the previous or next system.
- `←` gives the keyboard to the board (below); `→` or `Enter` gives it back.
- `+ -` step through Damaged, Empty, then the tiers; `Space` steps forward and wraps; `Enter` opens the
  choice popup (7.9); `m` fits the best tier; `0` empties.
- Broken Panels is the board's last row. Selecting it shows a right box titled `Panels Broken by Ramming`
  with one row, `Broken Panels  3`, and the note `Set to None to mend them`. `0` or `m` sets None.
- The field line for a fitted slot that does not work ends with the model's note: `Not working: something
  it hangs on is missing`.

With the keyboard on the board:

```text
 PLAY1.SAV │ Hyperspeed │ Original .SAV │ Cluster 1 │ At Former Broodmaster Home    • 3 Not Written 
  1 Supplies•  [2 Engine Room•]  3 Spares    4 Systems    5 Races    6 Expedition         p Presets 
┌─[ Ship Systems ]───────────────┐┌─ Blaster Turret Bay ───────────────────────────────────────────┐
│ •Thruster Bay                  ││  Slot             Fitted                 Tier   State          │
│  ■■ ■■ ■■ ■■■■           10/10 ││  Blaster 1        Normal Blaster         ■□     Working        │
│                                ││  Blaster 2        Normal Blaster         ■□     Working        │
│  Screen Generators             ││  Blaster 3        Normal Blaster         ■□     Working        │
│  ■■■ ■■■ ■■■ ■■ ■        12/12 ││  Blaster 4        Normal Blaster         ■□     Working        │
│                                ││  Linkage 1        Linkage                ■      Working        │
│►•Blaster Turret Bay            ││  Linkage 2        Linkage                ■      Working        │
│  ■■■■ ■■×■ ··■■ ▒         9/13 ││ •Linkage 3        —                      ×      Damaged        │
│                                ││  Linkage 4        Linkage                ■      Working        │
│  Spindrive                     ││  Radiator 1       —                      ·      Empty          │
│  ■■■■■■ ■■■■■■ ■         13/13 ││  Radiator 2       —                      ·      Empty          │
│                                ││  Radiator 3       Radiator               ■      Working        │
│  Main Gun                      ││  Radiator 4       Radiator               ■      Working        │
│  ■■ ■ ■ ■ ■ ■              7/7 ││  Targeter 1       Oakley Targeter        ▒▒▒    Not Working    │
│                                ││                                                                │
│  Broken Panels            None ││                                                                │
│                                ││                                                                │
│  ■■□ Tier 2 of 3, Working      ││                                                                │
│  ▒▒□ Fitted, Not Working       ││                                                                │
│  ×   Damaged      ·  Empty     ││                                                                │
│                                ││                                                                │
│                                ││                                                                │
│                                ││                                                                │
└────────────────────────────────┘└────────────────────────────────────────────── 9 of 13 Working ─┘
 Blaster Turret Bay │ 13 slots: 9 working, 1 not working, 1 damaged, 2 empty                        
                                                                                                    
 ↑↓ Move   → Slots   1-6 Section   p Presets   / Find   u Undo   w Write   ? Help   q Quit          
```

Here `↑ ↓` move a system at a time, the system's name is the cursor cell, and the field line summarises the
system. There is nothing to change in this pane; it is for moving fast and for reading the ship.

A save with no ship:

```text
 PLAY1.SAV │ Hyperspeed │ Original .SAV │ Cluster 1 │ At Former Broodmaster Home         No Changes 
  1 Supplies   [2 Engine Room ]  3 Spares    4 Systems    5 Races    6 Expedition         p Presets 
┌─[ Engine Room ]──────────────────────────────────────────────────────────────────────────────────┐
│                                                                                                  │
│                                                                                                  │
│                                                                                                  │
│                                                                                                  │
│                                                                                                  │
│                                                                                                  │
│                                                                                                  │
│                                                                                                  │
│                                                                                                  │
│                             Nothing to edit here for this save.                                  │
│                                                                                                  │
│                             This port save is too old to hold a ship.                            │
│                                                                                                  │
│                                                                                                  │
│                                                                                                  │
│                                                                                                  │
│                                                                                                  │
│                                                                                                  │
│                                                                                                  │
│                                                                                                  │
│                                                                                                  │
│                                                                                                  │
│                                                                                                  │
└──────────────────────────────────────────────────────────────────────────────────────────────────┘
                                                                                                    
 Note: this save keeps no ship.                                                                     
 1-6 Section   Tab Next Section   p Presets   / Find   u Undo   w Write   ? Help   q Quit           
```

Spares shows the same notice. The warning from `problems()` is on the message line in `warn`, as now.

### 7.3 Spares

A grid: a row per kind of component, a column per tier. Seventeen cells, all in sight, each with its count
and a small bar that is full at 10 (what `m` and the Stock Spares preset give).

```text
 PLAY1.SAV │ Hyperspeed │ Original .SAV │ Cluster 1 │ At Former Broodmaster Home    • 1 Not Written 
  1 Supplies    2 Engine Room   [3 Spares•]  4 Systems    5 Races    6 Expedition         p Presets 
┌─[ Spares in the Hold ]───────────────────────────────────────────────────────────────────────────┐
│ Tier 1  ■□□                     Tier 2  ■■□                     Tier 3  ■■■                      │
│                                                                                                  │
│ Turbine               10  ████                                                                   │
│                                                                                                  │
│ Normal Burner          4  █▌░░  Maneuverable Burner    0  ░░░░ ►Fast Burner        [ •20] ████   │
│                                                                                                  │
│ Accelerator            1  ▌░░░                                                                   │
│                                                                                                  │
│ Normal Blaster         2  █░░░  High Energy Blaster    0  ░░░░                                   │
│                                                                                                  │
│ Normal Secondary       1  ▌░░░  Neutron Secondary      0  ░░░░                                   │
│                                                                                                  │
│ Radiator               0  ░░░░                                                                   │
│                                                                                                  │
│ Linkage                1  ▌░░░                                                                   │
│                                                                                                  │
│ Converter              0  ░░░░                                                                   │
│                                                                                                  │
│ Cody Targeter          0  ░░░░  Hickock Targeter       0  ░░░░  Oakley Targeter        0  ░░░░   │
│                                                                                                  │
│ Vespucci Navigator     3  █░░░  Magellan Navigator     0  ░░░░                                   │
│                                                                                                  │
│                                                                                                  │
└────────────────────────────────────────────────────────────────────────── 42 Spares of 17 Kinds ─┘
 spare.fast-burner │ Was 0 │ 0 to 999 │ m sets 10                                                   
                                                                                                    
 ↑↓←→ Move  +/- Change  [ ] By Ten  Enter Type  m Most  0 Zero  / Find  u Undo  w Write  q Quit     
```

| Element | Role |
|---|---|
| Tab, border, chip, `►`, cursor cell `[ •20]`, key-bar keys | `acc_spares` |
| Column headings `Tier 1 ■□□` … | `tier1`, `tier2`, `tier3` |
| Component names | the cell's tier role |
| Count | `text`, bold; `off` when 0 |
| `•` inside a cell | `changed` |
| Bar | `acc_spares`; empty part `faint` |
| Bottom edge summary | `dim` |

Layout at 100 columns: three cells of 32: pointer 1, name 19, number 6 (right-aligned in 4, a pad each
side), space, bar 4, space. A blank line between rows when the box has 21 or more rows inside.

Behaviour: `↑ ↓ ← →` move between cells and skip the gaps (from Turbine, `↓` goes to Normal Burner; from
Fast Burner, `↑` goes to the nearest cell to the left in the row above). `+ -`, `[ ]`, `Enter`, `m` (10),
`0` change the count.

### 7.4 Systems

Left: every star system on one line each. Right: the ship's place and course, then the chosen system's
fields. The eleven-character strip is the system's bodies 1 to 11.

```text
 PLAY1.SAV │ Hyperspeed │ Original .SAV │ Cluster 1 │ At Former Broodmaster Home    • 3 Not Written 
  1 Supplies    2 Engine Room    3 Spares   [4 Systems•]  5 Races    6 Expedition         p Presets 
┌─ Systems of Cluster 1 ────────────────────────────────────┐┌─ The Ship ──────────────────────────┐
│  System                  Owner       Ship     S Bodies     │ ▲ At     Former Broodmaster Home    │
│  New Broodmaster Colony  Broodmaster          ● ···········│•→ Course Fel Colony                 │
│  Former Broodmaster Home Broodmaster ▲ Here   ● ···········└─────────────────────────────────────┘
│  Broodmaster Colony 1    Broodmaster          ○ ···········┌─[ Fel Colony ]──────────────────────┐
│  Broodmaster Colony 2    Broodmaster          ○ ···········│  Owner     Fel                      │
│  Broodmaster Colony 3    Broodmaster          ○ ·O·········│  Ship      → Course Set Here        │
│  Cicisbeo Home           Cicisbeo             ○ ·O·········│                                     │
│  Didinium Base           Didinium             ○ W·W········│ •Surveyed            ● Yes          │
│  Fel Homeworld           Fel                  ○ ···········│                                     │
│»•Fel Colony              Fel         → Course ● ·O····Mm···│  Body Deposit        State          │
│  Lutin Home              Lutin                ○ ···········│  2    O Organic      Not Mined      │
│  Lutin Colony 1          Lutin                ○ ···········│  7    M Metal        Not Mined      │
│  Lutin Colony 2          Lutin                ○ ···········│►•8    m Metal       [Mined]         │
│  Former Stentor Base     Stentor              ● oww········│                                     │
│  Hot System 1            No One               ● rrrro······│  Bodies 1 to 11    ·O····Mm···      │
│  Hot System 2            No One               ● r··········│                                     │
│  Cold System 1           No One               ● oow··m·····│  R W O M   A deposit, not yet mined │
│  Cold System 2           No One               ● ww·········│  r w o m   A deposit, mined         │
│  Cold System 3           No One               ● ww·········│  ◊  ♦      Colony site, colony      │
│  Planet 1342             No One               ● ··♦········│  ●  ○      Surveyed, not surveyed   │
│                                                           ││  ▲  →      Ship is here, course     │
│                                                           ││                                     │
│                                                           ││                                     │
└───────────────────────────────────────────────────────────┘└─────────────────────────────────────┘
 system.fel-colony.deposit.8 │ Was Not Mined │ Takes Not Mined · Mined                              
                                                                                                    
 ↑↓ Move  ← Systems  +/- Space Change  a Ship Here  c Course  / Find  u Undo  w Write  q Quit       
```

| Element | Role |
|---|---|
| Tab, focused box border and chip (`[ Fel Colony ]`), `►`, cursor cell `[Mined]`, key-bar keys | `acc_systems` |
| Other boxes | border `faint`, title `acc_systems` |
| `»` (list has no keyboard) | `dim`; its row still has the `tint` |
| System names | `text`; `dim` if not surveyed and with no deposit known |
| Owner | `text`; `No One` `dim` |
| `▲ Here`, `▲ At` and the name after it | `ship` |
| `→ Course`, `→ Course Set Here` and the name after `→ Course` | `course` |
| `●` / `○` in column S (Surveyed) | `good` / `off` |
| Strip and Deposit letters `R W O M` | the resource roles |
| Strip letters `r w o m` and the word `Mined` | `mined` |
| `◊` / `♦` | `colony_site` / `colony` |
| `·` in the strip | `faint` |
| `Not Mined` | `text` |
| `•` in a gutter, and before `→ Course` | `changed` |
| Legend | signs in their roles, words `dim` |

Layout at 100 columns: left box 61 wide: gutter 2, name 23, owner 11, ship 8, surveyed 1, strip 11, one
space between. Right: `The Ship` box of 4 rows, then the detail box: gutter 2, body 5, deposit 14, state 16.

Only bodies that hold a deposit or a colony site are rows (they are the only fields); the strip shows all
eleven places.

Behaviour, keyboard in the list:

```text
 PLAY1.SAV │ Hyperspeed │ Original .SAV │ Cluster 1 │ At Former Broodmaster Home    • 3 Not Written 
  1 Supplies    2 Engine Room    3 Spares   [4 Systems•]  5 Races    6 Expedition         p Presets 
┌─[ Systems of Cluster 1 ]──────────────────────────────────┐┌─ The Ship ──────────────────────────┐
│  System                  Owner       Ship     S Bodies     │ ▲ At     Former Broodmaster Home    │
│  New Broodmaster Colony  Broodmaster          ● ···········│•→ Course Fel Colony                 │
│  Former Broodmaster Home Broodmaster ▲ Here   ● ···········└─────────────────────────────────────┘
│  Broodmaster Colony 1    Broodmaster          ○ ···········┌─ Fel Colony ────────────────────────┐
│  Broodmaster Colony 2    Broodmaster          ○ ···········│  Owner     Fel                      │
│  Broodmaster Colony 3    Broodmaster          ○ ·O·········│  Ship      → Course Set Here        │
│  Cicisbeo Home           Cicisbeo             ○ ·O·········│                                     │
│  Didinium Base           Didinium             ○ W·W········│ •Surveyed            ● Yes          │
│  Fel Homeworld           Fel                  ○ ···········│                                     │
│►•Fel Colony              Fel         → Course ● ·O····Mm···│  Body Deposit        State          │
│  Lutin Home              Lutin                ○ ···········│  2    O Organic      Not Mined      │
│  Lutin Colony 1          Lutin                ○ ···········│  7    M Metal        Not Mined      │
│  Lutin Colony 2          Lutin                ○ ···········│ •8    m Metal        Mined          │
│  Former Stentor Base     Stentor              ● oww········│                                     │
│  Hot System 1            No One               ● rrrro······│  Bodies 1 to 11    ·O····Mm···      │
│  Hot System 2            No One               ● r··········│                                     │
│  Cold System 1           No One               ● oow··m·····│  R W O M   A deposit, not yet mined │
│  Cold System 2           No One               ● ww·········│  r w o m   A deposit, mined         │
│  Cold System 3           No One               ● ww·········│  ◊  ♦      Colony site, colony      │
│  Planet 1342             No One               ● ··♦········│  ●  ○      Surveyed, not surveyed   │
│                                                           ││  ▲  →      Ship is here, course     │
│                                                           ││                                     │
│                                                           ││                                     │
└───────────────────────────────────────────────────────────┘└─────────────────────────────────────┘
 system.fel-colony.surveyed │ Was No │ Takes No · Yes                                               
                                                                                                    
 ↑↓ Move   → Bodies   Space Surveyed   a Ship Here   c Course   / Find   u Undo   w Write   q Quit  
```

- `↑ ↓` move a system at a time; the right side follows.
- `Space` turns Surveyed on and off for the system (its first field).
- `a` puts the ship at this system (the field `at`); `c` sets the course to it (the field `course`). Both
  can be undone and both show `•`. These two keys work in either pane.
- `→` or `Enter` gives the keyboard to the detail box; `←` or `Esc` gives it back.
- In the detail box `↑ ↓` move over Surveyed and the bodies; `Space`, `+`, `-` change; `Enter` opens the
  choice popup.
- The list is never filtered or re-ordered: it is in the save's order, as the game's own chart is.

`The Ship` box is not a place for the cursor. It reports the two fields; `a` and `c` set them.

### 7.5 Races

A table: one race a row, three cells to change. Races that live in this cluster come first, under a rule.

```text
 PLAY1.SAV │ Hyperspeed │ Original .SAV │ Cluster 1 │ At Former Broodmaster Home    • 2 Not Written 
  1 Supplies    2 Engine Room    3 Spares    4 Systems   [5 Races•]  6 Expedition         p Presets 
┌─[ Races ]────────────────────────────────────────────────────────────────────────────────────────┐
│  Race           Met       Treaty   Standing   1    ·     12    ·     24                          │
│ ── In This Cluster · 6 ───────────────────────────────────────────────────────────────────────── │
│  Broodmaster    ● Yes     ○ No        24      ████████████████████████                           │
│  Cicisbeo       ● Yes     ○ No         1      █░░░░░░░░░░░░░░░░░░░░░░░                           │
│  Didinium       ● Yes     ○ No         1      █░░░░░░░░░░░░░░░░░░░░░░░                           │
│► Fel            ● Yes    •● Yes    [ •18]     ██████████████████░░░░░░                           │
│  Lutin          ● Yes     ○ No         1      █░░░░░░░░░░░░░░░░░░░░░░░                           │
│  Stentor        ● Yes     ○ No         1      █░░░░░░░░░░░░░░░░░░░░░░░                           │
│ ── Elsewhere · 23 ────────────────────────────────────────────────────────────────────────────── │
│  Acari          ○ No      ○ No         4      ████░░░░░░░░░░░░░░░░░░░░                           │
│  Athdalde       ○ No      ○ No         1      █░░░░░░░░░░░░░░░░░░░░░░░                           │
│  Automata       ○ No      ○ No         1      █░░░░░░░░░░░░░░░░░░░░░░░                           │
│  Balathide      ○ No      ○ No         1      █░░░░░░░░░░░░░░░░░░░░░░░                           │
│  Dacians        ○ No      ○ No        16      ████████████████░░░░░░░░                           │
│  Dignee         ○ No      ○ No        12      ████████████░░░░░░░░░░░░                           │
│  Halicot        ○ No      ○ No         9      █████████░░░░░░░░░░░░░░░                           │
│  Jot            ○ No      ○ No         2      ██░░░░░░░░░░░░░░░░░░░░░░                           │
│  Monad          ○ No      ○ No         1      █░░░░░░░░░░░░░░░░░░░░░░░                           │
│  Venge          ○ No      ○ No         1      █░░░░░░░░░░░░░░░░░░░░░░░                           │
│  Vorticella     ○ No      ○ No        24      ████████████████████████                           │
│  Blepharisma    ○ No      ○ No         1      █░░░░░░░░░░░░░░░░░░░░░░░                           │
│  Humans         ○ No      ○ No         1      █░░░░░░░░░░░░░░░░░░░░░░░                           │
│  Vitagen        ○ No      ○ No         1      █░░░░░░░░░░░░░░░░░░░░░░░                           │
└─────────────────────────────────────────────────────────────────────────────────── 1–19 of 29 ▼ ─┘
 race.fel.standing │ Was 12 │ 0 to 24 │ What a standing means is the race's own                     
                                                                                                    
 ↑↓←→ Move  +/- Change  [ ] By Ten  Space Yes/No  Enter Type  / Find  u Undo  w Write  q Quit       
```

| Element | Role |
|---|---|
| Tab, border, chip, `►`, cursor cell `[ •18]`, key-bar keys | `acc_races` |
| Rules and their words (`In This Cluster · 6`) | `faint` line, `dim` words |
| Race names | `text`, bold for those in this cluster |
| `● Yes` / `○ No` | `good` / `off` |
| Standing number and bar | `stand_low` (1 to 8), `stand_mid` (9 to 16), `stand_high` (17 to 24) |
| Empty part of the bar, scale `1 · 12 · 24` | `faint`, `dim` |
| `•` inside a cell | `changed` |
| `1–19 of 29 ▼` | `dim` |

Layout: gutter 2, name 14, Met 10, Treaty 10, number 6, gap 5, bar 24 (one cell per point of standing).

Behaviour: `↑ ↓` move a race, `← →` move between Met, Treaty and Standing (the column is kept when moving
up and down). `Space` flips Met or Treaty; on Standing it does nothing. `+ -` and `[ ]` change Standing
(and flip the other two). `Enter` types a number or opens the Yes/No popup. `m` is Yes, or 12 (the field's
`top`). `0` is No, or 0. The rules are skipped by the cursor. The list scrolls; the bottom edge says where.

### 7.6 Expedition

A checklist of what leads to the ending. The top box mirrors Supplies and is shown only; the middle box has
the two fields that belong here; the bottom box says what the game will do, in sentences.

```text
 PLAY1.SAV │ Hyperspeed │ Original .SAV │ Cluster 1 │ At Former Broodmaster Home    • 1 Not Written 
  1 Supplies    2 Engine Room    3 Spares    4 Systems    5 Races   [6 Expedition•]       p Presets 
┌─ Resource Goals ─────────────────────────────────────────────────────────────────────────────────┐
│  Goals Met         2 of 4  ███████████████░░░░░░░░░░░░░░░                                        │
│                                                                                                  │
│  Resource            Held  Toward the Goal of 5                Goal                              │
│  Radioactive            5  ██████████████████████████████      ● Met                             │
│  Water                  7  ██████████████████████████████ +2   ● Met                             │
│  Organic                4  ████████████████████████░░░░░░      ○ Needs 1 More                    │
│  Metal                  1  ██████░░░░░░░░░░░░░░░░░░░░░░░░      ○ Needs 4 More                    │
│                                                                                                  │
└───────────────────────────────────────────────────────────── Shown Only: Enter Goes to Supplies ─┘
┌─[ Colonies ]─────────────────────────────────────────────────────────────────────────────────────┐
│  Colonies Founded            1   ♦ Planet 1342, Body 3                                           │
│                                                                                                  │
│► A Colony Has Been Founded  •[● Yes]                                                             │
│  Goals Page Has Been Read     ○ No                                                               │
└──────────────────────────────────────────────────────────────────────────────────────────────────┘
┌─ What Happens Next ──────────────────────────────────────────────────────────────────────────────┐
│ The ending is checked after the next mining: mine any deposit.                                   │
│ A mining pod is needed for that. You hold 6.                                                     │
│                                                                                                  │
│ Reaching the ending from these values has not been played through.                               │
└──────────────────────────────────────────────────────────────────────────────────────────────────┘
                                                                                                    
                                                                                                    
                                                                                                    
 colony-flag │ Was No │ Takes No · Yes                                                              
                                                                                                    
 ↑↓ Move   Space Yes/No   Enter Pick or Go There   / Find   u Undo   w Write   ? Help   q Quit      
```

| Element | Role |
|---|---|
| Tab, focused box (`[ Colonies ]`), `►`, cursor cell, key-bar keys | `acc_expedition` |
| `Goals Met 2 of 4` and its gauge | `warn` until 4 of 4, then `good` |
| Resource rows | as in Supplies, but names and numbers `dim` where the goal is not met |
| `Shown Only: Enter Goes to Supplies` | `dim` |
| `♦ Planet 1342, Body 3` | `colony` |
| `● Yes` / `○ No` | `good` / `off` |
| Text of `What Happens Next` | `text`; the last line `dim` |

Behaviour: `↑ ↓` visit every row of the top two boxes. On a resource row `Enter` opens Supplies with the
cursor on that resource; on `Colonies Founded`, `Enter` opens Systems on the first colony (or on the first
free colony site, if there is no colony). Change keys on a shown-only row say `This line only shows how
things stand.` on the message line. The two fields take `Space`, `+ -`, `Enter`, `m`, `0`.

`A Colony Has Been Founded` exists only where the save has that flag (a Hyperspeed `.SAV`); otherwise the
row is absent. The sentences of the bottom box are fixed text chosen by game: for Hyperspeed, `The ending
is checked after the next mining: mine any deposit.` and `A mining pod is needed for that. You hold N.`;
for Lightspeed, `The ending comes on arriving at a colony: travel to one.` The last line is always there.

### 7.7 Presets (`p`)

```text
 PLAY1.SAV │ Hyperspeed │ Original .SAV │ Cluster 1 │ At Former Broodmaster Home    • 3 Not Written 
  1 Supplies•  [2 Engine Room•]  3 Spares    4 Systems    5 Races    6 Expedition         p Presets 
┌─ Ship Systems ─────────────────┐┌─[ Blaster Turret Bay ]─────────────────────────────────────────┐
│ •Thruster Bay                  ││  Slot             Fitted                 Tier   State          │
│  ■■ ■■ ■■ ■■■■           10/10 ││  Blaster 1        Normal Blaster         ■□     Working        │
│                                ││  Blaster 2        Normal Blaster         ■□     Working        │
│  Screen Generators ╔═ Presets ══════════════════════════════════════════════╗     Working        │
│  ■■■ ■■■ ■■■ ■■ ■  ║   Preset                      Changes Sections         ║     Working        │
│                    ║                                                        ║     Working        │
│»•Blaster Turret Bay║    Full Supplies              1                        ║     Working        │
│  ■■■■ ■■×■ ··■■ ▒  ║    Best Ship                  2                        ║     Damaged        │
│                    ║    Repair the Ship            2                        ║     Working        │
│  Spindrive         ║    Stock Spares               1 3                      ║     Empty          │
│  ■■■■■■ ■■■■■■ ■   ║ ► [Everything for the Ship]   1 2 3                    ║     Empty          │
│                    ║    Survey Every System        4                        ║     Working        │
│  Main Gun          ║    Befriend a Race            5                        ║     Working        │
│  ■■ ■ ■ ■ ■ ■      ║    Near the Ending            1 4 6                    ║▒    Not Working    │
│                    ║ ────────────────────────────────────────────────────   ║                    │
│  Broken Panels     ║ Full supplies, best ship and stocked spares.           ║                    │
│                    ║                                                        ║                    │
│  ■■□ Tier 2 of 3, W║ Applied at once and shown; u takes it back.            ║                    │
│  ▒▒□ Fitted, Not Wo║ Enter Apply   Esc Back                                 ║                    │
│  ×   Damaged      ·╚════════════════════════════════════════════════════════╝                    │
│                                ││                                                                │
│                                ││                                                                │
│                                ││                                                                │
└────────────────────────────────┘└────────────────────────────────────────────── 9 of 13 Working ─┘
 slot.blaster.6 │ Was Linkage │ Takes Damaged · Empty · Linkage                                     
                                                                                                    
 ↑↓ Move  +/- Change  Space Next  Enter Pick  m Best  0 Empty  / Find  u Undo  w Write  q Quit      
```

| Element | Role |
|---|---|
| Double border, title | `popup` |
| `►`, cursor cell | `acc_plain` |
| Digits under `Changes Sections` | each digit in that section's accent |
| Description, second sentence | `text`, `dim` |
| Keys in the popup's last line | `acc_plain` bold, labels `dim` |

The list shows names only; the description of the one under the cursor is below the rule, so long
descriptions never widen the box. `Befriend a Race` then asks which race:

```text
 PLAY1.SAV │ Hyperspeed │ Original .SAV │ Cluster 1 │ At Former Broodmaster Home    • 3 Not Written 
  1 Supplies•  [2 Engine Room•]  3 Spares    4 Systems    5 Races    6 Expedition         p Presets 
┌─ Ship Systems ─────────────────┐┌─[ Blaster Turret Bay ]─────────────────────────────────────────┐
│ •Thruster Bay                  ││  Slot             Fitted                 Tier   State          │
│  ■■ ■■ ■■ ■■■■           10/10 ││  Blaster 1        Normal Blaster         ■□     Working        │
│                                ││  Blaster 2        Normal Blaster         ■□     Working        │
│  Screen Generators        ╔═ Befriend a Race: Which Race? ═══════════╗     ■□     Working        │
│  ■■■ ■■■ ■■■ ■■ ■        1║ Find: l_                                 ║     ■□     Working        │
│                           ║                                          ║     ■      Working        │
│»•Blaster Turret Bay       ║ ► [Lutin]         In This Cluster        ║     ■      Working        │
│  ■■■■ ■■×■ ··■■ ▒         ║    Fel            In This Cluster        ║     ×      Damaged        │
│                           ║    Balathide                             ║     ■      Working        │
│  Spindrive                ║    Halicot                               ║     ·      Empty          │
│  ■■■■■■ ■■■■■■ ■         1║    Blepharisma                           ║     ·      Empty          │
│                           ║    Collectors                            ║     ■      Working        │
│  Main Gun                 ║    Rill                                  ║     ■      Working        │
│  ■■ ■ ■ ■ ■ ■             ║    Zeveult                               ║     ▒▒▒    Not Working    │
│                           ║    Archzeveult                           ║                           │
│  Broken Panels            ║                                          ║                           │
│                           ║ 9 of 29                                  ║                           │
│  ■■□ Tier 2 of 3, Working ║                                          ║                           │
│  ▒▒□ Fitted, Not Working  ║ Type to Find   Enter Choose   Esc Back   ║                           │
│  ×   Damaged      ·  Empty╚══════════════════════════════════════════╝                           │
│                                ││                                                                │
│                                ││                                                                │
│                                ││                                                                │
└────────────────────────────────┘└────────────────────────────────────────────── 9 of 13 Working ─┘
 slot.blaster.6 │ Was Linkage │ Takes Damaged · Empty · Linkage                                     
                                                                                                    
 ↑↓ Move  +/- Change  Space Next  Enter Pick  m Best  0 Empty  / Find  u Undo  w Write  q Quit      
```

Typing narrows the list (any part of the name, case ignored); `Backspace` widens it again. Races of this
cluster come first and are tagged. This is the general choice popup of 7.9 with a tag column.

After a preset is applied, what it did:

```text
 PLAY1.SAV │ Hyperspeed │ Original .SAV │ Cluster 1 │ At Former Broodmaster Home    • 3 Not Written 
  1 Supplies•  [2 Engine Room•]  3 Spares    4 Systems    5 Races    6 Expedition         p Presets 
┌─ Ship Systems ─────────────────┐┌─[ Blaster Turret Bay ]─────────────────────────────────────────┐
│ •Thruster Bay                  ││  Slot             Fitted                 Tier   State          │
│  ■■ ■■ ■■ ■■■■           10/10 ││  Blaster 1        Normal Blaster         ■□     Working        │
│                                ││  Blaster 2        Normal Blaster         ■□     Working        │
│  Screen Gener╔═ Near the Ending: Applied ═════════════════════════════════════════╗orking        │
│  ■■■ ■■■ ■■■ ║ 3 values changed.                                                  ║orking        │
│              ║                                                                    ║orking        │
│»•Blaster Turr║ 1 Supplies                                                         ║orking        │
│  ■■■■ ■■×■ ··║   Resources in the Hold · Organic        4  →  5                   ║amaged        │
│              ║   Resources in the Hold · Metal          1  →  5                   ║orking        │
│  Spindrive   ║ 6 Expedition                                                       ║mpty          │
│  ■■■■■■ ■■■■■║   Toward the Ending · Goals Page Has Been Read   No  →  Yes        ║mpty          │
│              ║                                                                    ║orking        │
│  Main Gun    ║ Colony at Planet 1342.                                             ║orking        │
│  ■■ ■ ■ ■ ■ ■║ The ending is checked after the next mining: mine any deposit.     ║ot Working    │
│              ║                                                                    ║              │
│  Broken Panel║                                                                    ║              │
│              ║                                                                    ║              │
│  ■■□ Tier 2 o║                                                                    ║              │
│  ▒▒□ Fitted, ║ Enter Keep   u Undo                                                ║              │
│  ×   Damaged ╚════════════════════════════════════════════════════════════════════╝              │
│                                ││                                                                │
│                                ││                                                                │
│                                ││                                                                │
└────────────────────────────────┘└────────────────────────────────────────────── 9 of 13 Working ─┘
 slot.blaster.6 │ Was Linkage │ Takes Damaged · Empty · Linkage                                     
                                                                                                    
 ↑↓ Move  +/- Change  Space Next  Enter Pick  m Best  0 Empty  / Find  u Undo  w Write  q Quit      
```

The changes are those of this one step (not everything unwritten), grouped by section, each section's
heading in its accent, old value `dim`, `→` `faint`, new value `changed`. Below them, what
`apply_preset` said. `u` here undoes the preset and closes the popup. After `Enter` the message line reads
`Near the Ending applied. Press w to write it.`

### 7.8 Typing a number (`Enter` on a number)

```text
 PLAY1.SAV │ Hyperspeed │ Original .SAV │ Cluster 1 │ At Former Broodmaster Home    • 3 Not Written 
 [1 Supplies•]  2 Engine Room•   3 Spares    4 Systems    5 Races    6 Expedition         p Presets 
┌─[ Ship ]─────────────────────────────────────────────────────────────────────────────────────────┐
│  Supply              Held  Against What the Base Gives         Note                              │
│  Fuel                 500  ██████████████████████████████      500 is full                       │
│►•Missile Chassis      [10] ██████████████████████████████      The base gives 10                 │
│  Mining Pods            6  ██████████████████████████████ +3   The base gives 3                  │
│  Data Casings          13  ██████████████████████████████ +3                                     │
└──────────────────────────────────────────────────────────────────────────────────────────────────┘
┌─ Resources in the Hold ──────────────────────────────────────────────────────────────────────────┐
│  Resource            Hel╔═ Missile Chassis ════════════════════════════╗                         │
│  Radioactive            ║ 0 to 99.  The base gives 10 (m).             ║                         │
│  Water                  ║                                              ║                         │
│  Organic                ║   ┌──────────┐                               ║ More                    │
│  Metal                  ║   │ 25_      │   Now 10, was 2               ║ More                    │
└─────────────────────────║   └──────────┘                               ║─────────────────────────┘
                          ║                                              ║                          
                          ║ Enter Set   Esc Back   Also: max             ║                          
                          ╚══════════════════════════════════════════════╝                          
                                                                                                    
                                                                                                    
                                                                                                    
                                                                                                    
                                                                                                    
                                                                                                    
                                                                                                    
                                                                                                    
 missiles │ Was 2 │ 0 to 99 │ Missiles, kamikazes and fighters; the base gives 10                   
                                                                                                    
 ↑↓ Move  +/- Change  [ ] By Ten  Enter Type  m Most  0 Zero  / Find  u Undo  w Write  q Quit       
```

A value the field does not take turns the text and the remark to `bad`, and `Enter` does nothing until it
is put right:

```text
 PLAY1.SAV │ Hyperspeed │ Original .SAV │ Cluster 1 │ At Former Broodmaster Home    • 3 Not Written 
 [1 Supplies•]  2 Engine Room•   3 Spares    4 Systems    5 Races    6 Expedition         p Presets 
┌─[ Ship ]─────────────────────────────────────────────────────────────────────────────────────────┐
│  Supply              Held  Against What the Base Gives         Note                              │
│  Fuel                 500  ██████████████████████████████      500 is full                       │
│►•Missile Chassis      [10] ██████████████████████████████      The base gives 10                 │
│  Mining Pods            6  ██████████████████████████████ +3   The base gives 3                  │
│  Data Casings          13  ██████████████████████████████ +3                                     │
└──────────────────────────────────────────────────────────────────────────────────────────────────┘
┌─ Resources in the Hold ──────────────────────────────────────────────────────────────────────────┐
│  Resource            Hel╔═ Missile Chassis ════════════════════════════╗                         │
│  Radioactive            ║ 0 to 99.  The base gives 10 (m).             ║                         │
│  Water                  ║                                              ║                         │
│  Organic                ║   ┌──────────┐                               ║ More                    │
│  Metal                  ║   │ 250_     │   Not a value this takes      ║ More                    │
└─────────────────────────║   └──────────┘                               ║─────────────────────────┘
                          ║                                              ║                          
                          ║ Enter Set   Esc Back   Also: max             ║                          
                          ╚══════════════════════════════════════════════╝                          
                                                                                                    
                                                                                                    
                                                                                                    
                                                                                                    
                                                                                                    
                                                                                                    
                                                                                                    
                                                                                                    
 missiles │ Was 2 │ 0 to 99 │ Missiles, kamikazes and fighters; the base gives 10                   
                                                                                                    
 ↑↓ Move  +/- Change  [ ] By Ten  Enter Type  m Most  0 Zero  / Find  u Undo  w Write  q Quit       
```

The popup's first line is the range and what `m` gives. The remark beside the box is `Now N, was M` (`was`
only if it differs from the file). Digits and `max` are taken; `Backspace` deletes; `Esc` leaves the value
as it was. The border is `popup`, the title in the section accent.

### 7.9 Picking from a list (`Enter` on a choice)

```text
 PLAY1.SAV │ Hyperspeed │ Original .SAV │ Cluster 1 │ At Former Broodmaster Home    • 3 Not Written 
  1 Supplies•  [2 Engine Room•]  3 Spares    4 Systems    5 Races    6 Expedition         p Presets 
┌─ Ship Systems ─────────────────┐┌─[ Blaster Turret Bay ]─────────────────────────────────────────┐
│ •Thruster Bay                  ││  Slot             Fitted                 Tier   State          │
│  ■■ ■■ ■■ ■■■■           10/10 ││  Blaster 1        Normal Blaster         ■□     Working        │
│                                ││  Blaster 2        Normal Blaster         ■□     Working        │
│  Screen Generators             ││  Blaster 3        Normal Blaster         ■□     Working        │
│  ■■■ ■■■ ■■■ ■■ ■        12/12 ││  Blaster 4        Normal Blaster         ■□     Working        │
│                                ││  Linkage 1        Linkage                ■      Working        │
│»•Blaster Turret Bay            ││  Linkage 2        Linkage                ■      Working        │
│  ■■■■ ■■×■ ··■■ ▒      ╔═ Thruster Bay · Burner 1 ══════════════════════╗  ×      Damaged        │
│                        ║    Damaged                ×                    ║  ■      Working        │
│  Spindrive             ║    Empty                  ·                    ║  ·      Empty          │
│  ■■■■■■ ■■■■■■ ■       ║ ► [Normal Burner]         ■□□  Tier 1          ║  ·      Empty          │
│                        ║    Maneuverable Burner    ■■□  Tier 2          ║  ■      Working        │
│  Main Gun              ║    Fast Burner            ■■■  Tier 3  Was     ║  ■      Working        │
│  ■■ ■ ■ ■ ■ ■          ║                                                ║  ▒▒▒    Not Working    │
│                        ║ Type to Find   Enter Choose   Esc Back         ║                        │
│  Broken Panels         ╚════════════════════════════════════════════════╝                        │
│                                ││                                                                │
│  ■■□ Tier 2 of 3, Working      ││                                                                │
│  ▒▒□ Fitted, Not Working       ││                                                                │
│  ×   Damaged      ·  Empty     ││                                                                │
│                                ││                                                                │
│                                ││                                                                │
│                                ││                                                                │
└────────────────────────────────┘└────────────────────────────────────────────── 9 of 13 Working ─┘
 slot.blaster.6 │ Was Linkage │ Takes Damaged · Empty · Linkage                                     
                                                                                                    
 ↑↓ Move  +/- Change  Space Next  Enter Pick  m Best  0 Empty  / Find  u Undo  w Write  q Quit      
```

The cursor starts on the present value. `Was` marks the value in the file when it differs from the present
one. Tier names are in their tier roles with pips; Damaged and Empty in `bad` and `off` with their signs.
A list longer than the screen scrolls, with `▲` and `▼` in the border. Typing narrows the list as in 7.7.
The same popup serves Yes/No fields, deposits and the two ship fields if ever opened from the command bar.

### 7.10 Find (`/`)

Find marks and jumps; it does not hide rows, so every layout stays as it is.

```text
 PLAY1.SAV │ Hyperspeed │ Original .SAV │ Cluster 1 │ At Former Broodmaster Home    • 3 Not Written 
  1 Supplies•  [2 Engine Room 14•]  3 Spares 1    4 Systems    5 Races    6 Expedition              
┌─ Ship Systems ─────────────────┐┌─[ Blaster Turret Bay ]─────────────────────────────────────────┐
│ •Thruster Bay                  ││  Slot             Fitted                 Tier   State          │
│  ■■ ■■ ■■ ■■■■           10/10 ││  Blaster 1        Normal Blaster         ■□     Working        │
│                                ││  Blaster 2        Normal Blaster         ■□     Working        │
│  Screen Generators             ││  Blaster 3        Normal Blaster         ■□     Working        │
│  ■■■ ■■■ ■■■ ■■ ■        12/12 ││  Blaster 4        Normal Blaster         ■□     Working        │
│                                ││► Linkage 1       [Linkage]               ■      Working        │
│»•Blaster Turret Bay            ││  Linkage 2        Linkage                ■      Working        │
│  ■■■■ ■■×■ ··■■ ▒         9/13 ││ •Linkage 3        —                      ×      Damaged        │
│                                ││  Linkage 4        Linkage                ■      Working        │
│  Spindrive                     ││  Radiator 1       —                      ·      Empty          │
│  ■■■■■■ ■■■■■■ ■         13/13 ││  Radiator 2       —                      ·      Empty          │
│                                ││  Radiator 3       Radiator               ■      Working        │
│  Main Gun                      ││  Radiator 4       Radiator               ■      Working        │
│  ■■ ■ ■ ■ ■ ■              7/7 ││  Targeter 1       Oakley Targeter        ▒▒▒    Not Working    │
│                                ││                                                                │
│  Broken Panels            None ││                                                                │
│                                ││                                                                │
│  ■■□ Tier 2 of 3, Working      ││                                                                │
│  ▒▒□ Fitted, Not Working       ││                                                                │
│  ×   Damaged      ·  Empty     ││                                                                │
│                                ││                                                                │
│                                ││                                                                │
│                                ││                                                                │
└────────────────────────────────┘└────────────────────────────────────────────── 9 of 13 Working ─┘
 slot.blaster.4 │ Takes Damaged · Empty · Linkage                                                   
 Find: link_                Match 1 of 14 here · 1 in Spares                                        
 Type to Find   ↑↓ Next and Previous Match   Tab Next Section With a Match   Enter Keep   Esc Clear 
```

- The message line becomes the prompt. As each letter is typed the cursor goes to the first match at or
  after where it was; text that matches is drawn in `match`; rows that do not match are drawn `dim`.
- A row matches if the typed text, as a slug, is part of the slug of its group, label and present value
  (so `link` finds Linkage slots and the Linkage spare; `fel` finds a race and two systems).
- While a find is active, each tab with matches shows its count after its name (at 100 columns and up; at
  80 the counts are only on the message line). `Tab` goes to the next section that has a match.
- `Enter` keeps the find and gives the keys back: `n` and `N` go to the next and previous match, wrapping,
  and the message line shows `Find: link   Match 3 of 14 here`. `Esc` clears it. Changing section with a
  digit keeps it.
- No match anywhere: the prompt's text turns `bad` and the line says `Nothing matches.`

### 7.11 Writing (`w`)

```text
 PLAY1.SAV │ Hyperspeed │ Original .SAV │ Cluster 1 │ At Former Broodmaster Home    • 3 Not Written 
  1 Supplies•  [2 Engine Room•]  3 Spares    4 Systems    5 Races    6 Expedition         p Presets 
┌─ Ship Systems ─────────────────┐┌─[ Blaster Turret Bay ]─────────────────────────────────────────┐
│ •Thruster Bay                  ││  Slot             Fitted                 Tier   State          │
│  ■■ ■■ ■■ ■■■■           10/10 ││  Blaster 1        Normal Blaster         ■□     Working        │
│                                ││  Blaster 2        Normal Blaster         ■□     Working        │
│  Screen Generators             ││  Blaster 3        Normal Blaster         ■□     Working        │
│  ■■■ ■■■ ╔═ Write PLAY1.SAV? ═════════════════════════════════════════════════════════╗ng        │
│          ║ 3 values will change. Every other byte of the file stays as it is.         ║ng        │
│»•Blaster ║                                                                            ║ng        │
│  ■■■■ ■■×║ 1 Supplies                                                                 ║ed        │
│          ║   Ship · Missile Chassis                   2  →  10                        ║ng        │
│  Spindriv║ 2 Engine Room                                                              ║          │
│  ■■■■■■ ■║   Thruster Bay · Burner 1                  Fast Burner  →  Normal Burner   ║          │
│          ║   Blaster Turret Bay · Linkage 3           Linkage  →  Damaged             ║ng        │
│  Main Gun║                                                                            ║ng        │
│  ■■ ■ ■ ■║ The old file is kept beside it as PLAY1.SAV.ss-edit-TIME.bak.              ║orking    │
│          ║ Load it in the game before the game saves over it.                         ║          │
│  Broken P║                                                                            ║          │
│          ║                                                                            ║          │
│  ■■□ Tier║ w Write   Esc Hold Back   ↑↓ Scroll                                        ║          │
│  ▒▒□ Fitt╚════════════════════════════════════════════════════════════════════════════╝          │
│  ×   Damaged      ·  Empty     ││                                                                │
│                                ││                                                                │
│                                ││                                                                │
│                                ││                                                                │
└────────────────────────────────┘└────────────────────────────────────────────── 9 of 13 Working ─┘
 slot.blaster.6 │ Was Linkage │ Takes Damaged · Empty · Linkage                                     
                                                                                                    
 ↑↓ Move  +/- Change  Space Next  Enter Pick  m Best  0 Empty  / Find  u Undo  w Write  q Quit      
```

Every unwritten change, grouped by section in section order, heading in the section's accent, `Group ·
Label` in `text`, old value `dim`, new value `changed`. The list scrolls if long. `w` or `Enter` writes;
`Esc` holds back. (Today any line chosen writes; a plain confirm is clearer.) With nothing changed, `w`
only says `Nothing has changed.`

After a write the message line reads, in `good`: `Written. The old file is PLAY1.SAV.ss-edit-20261127-
101502.bak. Load it in the game before the game saves over it.` The header returns to `No Changes` and
every `•` goes.

If the file changed on disk since it was opened:

```text
 PLAY1.SAV │ Hyperspeed │ Original .SAV │ Cluster 1 │ At Former Broodmaster Home    • 3 Not Written 
  1 Supplies•  [2 Engine Room•]  3 Spares    4 Systems    5 Races    6 Expedition         p Presets 
┌─ Ship Systems ─────────────────┐┌─[ Blaster Turret Bay ]─────────────────────────────────────────┐
│ •Thruster Bay                  ││  Slot             Fitted                 Tier   State          │
│  ■■ ■■ ■■ ■■■■           10/10 ││  Blaster 1        Normal Blaster         ■□     Working        │
│                                ││  Blaster 2        Normal Blaster         ■□     Working        │
│  Screen Generators             ││  Blaster 3        Normal Blaster         ■□     Working        │
│  ■■■ ■■■ ■■■ ■■ ■        12/12 ││  Blaster 4        Normal Blaster         ■□     Working        │
│                                ││  Linkage 1        Linkage                ■      Working        │
│»•Blaster Turret╔═ The File Has Changed ═════════════════════════════════════════╗ Working        │
│  ■■■■ ■■×■ ··■■║ PLAY1.SAV changed on disk after it was opened here.            ║ Damaged        │
│                ║ A running game may have saved over it.                         ║ Working        │
│  Spindrive     ║                                                                ║ Empty          │
│  ■■■■■■ ■■■■■■ ║ Overwriting puts your 3 changes on top of the file as it was   ║ Empty          │
│                ║ when you opened it; what the game wrote since is kept only     ║ Working        │
│  Main Gun      ║ in the .bak copy.                                              ║ Working        │
│  ■■ ■ ■ ■ ■ ■  ║                                                                ║ Not Working    │
│                ║                                                                ║                │
│  Broken Panels ║ y Overwrite Anyway   n Hold Back (Esc)                         ║                │
│                ╚════════════════════════════════════════════════════════════════╝                │
│  ■■□ Tier 2 of 3, Working      ││                                                                │
│  ▒▒□ Fitted, Not Working       ││                                                                │
│  ×   Damaged      ·  Empty     ││                                                                │
│                                ││                                                                │
│                                ││                                                                │
│                                ││                                                                │
└────────────────────────────────┘└────────────────────────────────────────────── 9 of 13 Working ─┘
 slot.blaster.6 │ Was Linkage │ Takes Damaged · Empty · Linkage                                     
                                                                                                    
 ↑↓ Move  +/- Change  Space Next  Enter Pick  m Best  0 Empty  / Find  u Undo  w Write  q Quit      
```

`y` overwrites (as `write_save_file(…, true)` does today); anything else holds back and the message line
says `Not written. Quit and open it again to edit what is there now.` The title is in `warn`.

### 7.12 Quitting with changes (`q`)

```text
 PLAY1.SAV │ Hyperspeed │ Original .SAV │ Cluster 1 │ At Former Broodmaster Home    • 3 Not Written 
  1 Supplies•  [2 Engine Room•]  3 Spares    4 Systems    5 Races    6 Expedition         p Presets 
┌─ Ship Systems ─────────────────┐┌─[ Blaster Turret Bay ]─────────────────────────────────────────┐
│ •Thruster Bay                  ││  Slot             Fitted                 Tier   State          │
│  ■■ ■■ ■■ ■■■■           10/10 ││  Blaster 1        Normal Blaster         ■□     Working        │
│                                ││  Blaster 2        Normal Blaster         ■□     Working        │
│  Screen Generators             ││  Blaster 3        Normal Blaster         ■□     Working        │
│  ■■■ ■■■ ■■■ ■■ ■        12/12 ││  Blaster 4        Normal Blaster         ■□     Working        │
│                                ││  Linkage 1        Linkage                ■      Working        │
│»•Blaster Turret Bay            ││  Linkage 2        Linkage                ■      Working        │
│  ■■■■ ■■×■ ··■■ ▒         9/13 ││►•Linkage 3       [—]                     ×      Damaged        │
│                                ││  Linkage 4        Linkage                ■      Working        │
│  Spindrive               ╔═ Leave Without Writing? ═══════════════════╗    ·      Empty          │
│  ■■■■■■ ■■■■■■ ■         ║ 3 changes have not been written.           ║    ·      Empty          │
│                          ║                                            ║    ■      Working        │
│  Main Gun                ║                                            ║    ■      Working        │
│  ■■ ■ ■ ■ ■ ■            ║ y Leave   n Stay (Esc)   w Write First     ║    ▒▒▒    Not Working    │
│                          ╚════════════════════════════════════════════╝                          │
│  Broken Panels            None ││                                                                │
│                                ││                                                                │
│  ■■□ Tier 2 of 3, Working      ││                                                                │
│  ▒▒□ Fitted, Not Working       ││                                                                │
│  ×   Damaged      ·  Empty     ││                                                                │
│                                ││                                                                │
│                                ││                                                                │
│                                ││                                                                │
└────────────────────────────────┘└────────────────────────────────────────────── 9 of 13 Working ─┘
 slot.blaster.6 │ Was Linkage │ Takes Damaged · Empty · Linkage                                     
                                                                                                    
 ↑↓ Move  +/- Change  Space Next  Enter Pick  m Best  0 Empty  / Find  u Undo  w Write  q Quit      
```

`y` leaves, `w` opens the write popup and leaves after a successful write, anything else stays. With no
changes `q` leaves at once.

### 7.13 Help (`?`)

```text
 PLAY1.SAV │ Hyperspeed │ Original .SAV │ Cluster 1 │ At Former Broodmaster Home    • 3 Not Written 
  1 Supplies•  [2 Engine Room•]  3 Spares    4 Systems    5 Races    6 Expedition         p Presets 
┌─ Ship Systems ─────────────────┐┌─[ Blaster Turret Bay ]─────────────────────────────────────────┐
│ •Thruster Bay                  ││  Slot             Fitted                 Tier   State          │
│  ■╔═ Keys and Signs ═════════════════════════════════════════════════════════════════════════╗   │
│   ║ Move                                     Change                                          ║   │
│  S║   ↑ ↓ ← →   k j h l   Move               + -  (= _)   One step up or down                ║   │
│  ■║   PgUp PgDn           A page; a group    [ ]          Ten up or down                     ║   │
│   ║   Home End   g G      First, last        Space        Yes/no; next choice                ║   │
│»•B║   1 to 6              A section          Enter        Type a number; pick from a list    ║   │
│  ■║   Tab  Shift-Tab      Next, previous     m            The most the game gives; the best  ║   │
│   ║   / then n N          Find, next, back   0            Zero, empty, no                    ║   │
│  S║                                          r            Back to what the file holds        ║   │
│  ■║ File                                     a  c         Systems: ship here, course here    ║   │
│   ║   w   Write (shows the changes first)                                                    ║   │
│  M║   u   Undo        U   Redo               Signs                                           ║   │
│  ■║   p   Presets                              •  Changed, not yet written                   ║   │
│   ║   q   Quit        Ctrl-L  Redraw           ■ Working  ▒ Not Working  × Damaged  · Empty  ║   │
│  B║                                            ■■□  Tier 2 of 3      ● Yes   ○ No            ║   │
│   ║ Command line: every line has a key,        R W O M  Deposit    r w o m  Mined            ║   │
│  ■║ shown at the bottom left. Try              ◊ Colony Site  ♦ Colony  ▲ Ship  → Course     ║   │
│  ▒║   ss-edit set FILE fuel=500                                                              ║   │
│  ×║                                                                                          ║   │
│   ║                                                                                          ║   │
│   ║ Any Key Closes                                                                           ║   │
│   ╚══════════════════════════════════════════════════════════════════════════════════════════╝   │
└────────────────────────────────┘└────────────────────────────────────────────── 9 of 13 Working ─┘
 slot.blaster.6 │ Was Linkage │ Takes Damaged · Empty · Linkage                                     
                                                                                                    
 ↑↓ Move  +/- Change  Space Next  Enter Pick  m Best  0 Empty  / Find  u Undo  w Write  q Quit      
```

Keys in `acc_plain` bold, headings bold, signs each in their own role: the popup is also the legend for
the colours. At 80 × 24 the popup is the whole screen and scrolls with `↑ ↓`.

### 7.14 Choosing a saved game (no file named)

```text
 ss-edit │ Choose a Saved Game                                                4 Found, Newest First 
                                                                                                    
┌─[ Saved Games ]──────────────────────────────────────────────────────────────────────────────────┐
│  File            Game        Format         Ship Is At               Last Written Folder         │
│► [PLAY1.SAV]     Hyperspeed  Original .SAV  Cicisbeo Home            Today 23:31  …es/hyperspeed │
│   slot2.json     Hyperspeed  Port Save      Former Stentor Base      Today 19:02  …are/starspeed │
│   GAME3.SAV      Lightspeed  Original .SAV  Planet 1342              Yesterday    …es/lightspeed │
│   slot1.json     Lightspeed  Port Save      Fel Homeworld            2026-11-20   …are/starspeed │
│                                                                                                  │
│                                                                                                  │
│                                                                                                  │
│                                                                                                  │
│                                                                                                  │
│                                                                                                  │
│                                                                                                  │
│                                                                                                  │
│                                                                                                  │
│                                                                                                  │
│                                                                                                  │
│                                                                                                  │
│                                                                                                  │
│                                                                                                  │
│                                                                                                  │
│                                                                                                  │
│                                                                                                  │
│                                                                                                  │
└──────────────────────────────────────────────────────────────────────────────────────────────────┘
 ~/saves/hyperspeed/PLAY1.SAV                                                                       
 Names come from the game folders found. Choose the folder of saved games with --saves DIR.         
 ↑↓ Move   Enter Open   / Find   q Quit                                                             
```

| Element | Role |
|---|---|
| Border, chip, `►`, cursor cell | `acc_plain` |
| `Lightspeed` / `Hyperspeed` | `game_ls` / `game_hs` |
| Format, Last Written, Folder | `dim` |
| Ship Is At | `text` |

Newest first, as now. The folder column keeps the end of a long path (`…` at the front) and writes the home
folder as `~`; the field line gives the whole path. `/` narrows the list by file name, game or place.
`Enter` opens; `q` or `Esc` leaves. With no saves found the program ends as it does now, with `no saved
games found; name one on the command line, or give --saves DIR` on standard error.

Last Written is `Today HH:MM`, `Yesterday`, or the date as `YYYY-MM-DD`.

### 7.15 Messages kept from today

All are kept, on the message line, with these roles and wordings (sentence case, full stop):

| When | Text | Role |
|---|---|---|
| A save with something odd (`problems()`) | `Note: ` + the first problem | `warn` |
| Game files not found | `Game files not found, so names are generic. Set STARSPEED_DATA_LS / _HS or use --data.` | `warn` |
| Change key on a shown-only row | `This line only shows how things stand.` | `text` |
| A typed value is refused (command bar paths that skip the popup) | `Not a value this takes: X` | `bad` |
| `u` with nothing to undo; `U` with nothing to redo | `Nothing to undo.` / `Nothing to redo.` | `text` |
| After undo or redo | `Undone: Thruster Bay · Burner 1 is Fast Burner again.` (one field) or `Undone: 12 values.` | `text` |
| After a preset | `Best Ship applied. Press w to write it.` | `text` |
| `w` with nothing changed | `Nothing has changed.` | `text` |
| After a write | as in 7.11 | `good` |
| A write that failed | the error's own message | `bad` |

---

## 8. Sizes

### 8.1 80 × 24

The smallest size at which everything works. The body is 19 rows.

- **Header:** file, game, `At …`, change count. Format and cluster are dropped first, then `At …`.
- **Tab row:** no gaps between tabs and no `p Presets` (it is in Help and still works).
- **Key bar:** the same pairs, cut from the end as described in section 3.
- **Supplies:** gauges 20 wide; long notes are cut with `…`.
- **Engine Room:** left box 26 wide, legend dropped (it is in Help); right box: slot 13, fitted 21, tier 5,
  state 11.
- **Spares:** cells of 26, no bars, no blank lines between rows.
- **Systems:** left box 43 wide with no Owner column and the Ship column cut to its sign; no legend.
- **Races:** unchanged (it needs 71 columns).
- **Expedition:** gauges 20 wide; the three boxes are 8, 6 and 5 rows.
- **Popups:** never wider than the screen less 2, never taller than the screen less 2; their lists scroll.
  Help takes the whole screen.

```text
 PLAY1.SAV │ Hyperspeed │ At Former Broodmaster Home            • 3 Not Written 
  1 Supplies• [2 Engine Room•] 3 Spares   4 Systems   5 Races   6 Expedition    
┌─ Ship Systems ─────────┐┌─[ Blaster Turret Bay ]─────────────────────────────┐
│ •Thruster Bay          ││  Slot          Fitted              Tier State      │
│  ■■ ■■ ■■ ■■■■    10/10││  Blaster 1     Normal Blaster      ■□   Working    │
│                        ││  Blaster 2     Normal Blaster      ■□   Working    │
│  Screen Generators     ││  Blaster 3     Normal Blaster      ■□   Working    │
│  ■■■ ■■■ ■■■ ■■ ■ 12/12││  Blaster 4     Normal Blaster      ■□   Working    │
│                        ││  Linkage 1     Linkage             ■    Working    │
│»•Blaster Turret Bay    ││  Linkage 2     Linkage             ■    Working    │
│  ■■■■ ■■×■ ··■■ ▒  9/13││►•Linkage 3    [—]                  ×    Damaged    │
│                        ││  Linkage 4     Linkage             ■    Working    │
│  Spindrive             ││  Radiator 1    —                   ·    Empty      │
│  ■■■■■■ ■■■■■■ ■  13/13││  Radiator 2    —                   ·    Empty      │
│                        ││  Radiator 3    Radiator            ■    Working    │
│  Main Gun              ││  Radiator 4    Radiator            ■    Working    │
│  ■■ ■ ■ ■ ■ ■       7/7││  Targeter 1    Oakley Targeter     ▒▒▒  Not Working│
│                        ││                                                    │
│  Broken Panels     None││                                                    │
│                        ││                                                    │
└────────────────────────┘└────────────────────────────────── 9 of 13 Working ─┘
 slot.blaster.6 │ Was Linkage │ Takes Damaged · Empty · Linkage                 
                                                                                
 ↑↓ Move  +/- Change  Enter Pick  m Best  0 Empty  / Find  w Write  q Quit      
```

```text
 PLAY1.SAV │ Hyperspeed │ At Former Broodmaster Home            • 3 Not Written 
  1 Supplies   2 Engine Room   3 Spares  [4 Systems•] 5 Races   6 Expedition    
┌─ Systems of Cluster 1 ──────────────────┐┌─ The Ship ────────────────────────┐
│  System                    S Bodies     ││ ▲ At     Former Broodmaster Home  │
│  New Broodmaster Colony    ● ···········││•→ Course Fel Colony               │
│  Former Broodmaster Home ▲ ● ···········│└───────────────────────────────────┘
│  Broodmaster Colony 1      ○ ···········│┌─[ Fel Colony ]────────────────────┐
│  Broodmaster Colony 2      ○ ···········││  Owner     Fel                    │
│  Broodmaster Colony 3      ○ ·O·········││  Ship      → Course Set Here      │
│  Cicisbeo Home             ○ ·O·········││                                   │
│  Didinium Base             ○ W·W········││ •Surveyed          ● Yes          │
│  Fel Homeworld             ○ ···········││                                   │
│»•Fel Colony              → ● ·O····Mm···││  #  Deposit        State          │
│  Lutin Home                ○ ···········││  2  O Organic      Not Mined      │
│  Lutin Colony 1            ○ ···········││  7  M Metal        Not Mined      │
│  Lutin Colony 2            ○ ···········││►•8  m Metal       [Mined]         │
│  Former Stentor Base       ● oww········││                                   │
│  Hot System 1              ● rrrro······││                                   │
│  Hot System 2              ● r··········││                                   │
│  Cold System 1             ● oow··m·····││                                   │
└────────────────────────── 1–16 of 19 ▼ ─┘└───────────────────────────────────┘
 system.fel-colony.deposit.8 │ Was Not Mined │ Takes Not Mined · Mined          
                                                                                
 ↑↓ Move  ←→ Pane  Space Change  a Ship Here  c Course  / Find  w Write  q Quit 
```

```text
 PLAY1.SAV │ Hyperspeed │ At Former Broodmaster Home            • 1 Not Written 
  1 Supplies   2 Engine Room  [3 Spares•] 4 Systems   5 Races   6 Expedition    
┌─[ Spares in the Hold ]───────────────────────────────────────────────────────┐
│ Tier 1  ■□□               Tier 2  ■■□               Tier 3  ■■■              │
│                                                                              │
│ Turbine               10                                                     │
│ Normal Burner          4  Maneuverable Burner    0 ►Fast Burner        [ •20]│
│ Accelerator            1                                                     │
│ Normal Blaster         2  High Energy Blaster    0                           │
│ Normal Secondary       1  Neutron Secondary      0                           │
│ Radiator               0                                                     │
│ Linkage                1                                                     │
│ Converter              0                                                     │
│ Cody Targeter          0  Hickock Targeter       0  Oakley Targeter        0 │
│ Vespucci Navigator     3  Magellan Navigator     0                           │
│                                                                              │
│                                                                              │
│                                                                              │
│                                                                              │
│                                                                              │
└────────────────────────────────────────────────────── 42 Spares of 17 Kinds ─┘
 spare.fast-burner │ Was 0 │ 0 to 999 │ m sets 10                               
                                                                                
 ↑↓←→ Move  +/- Change  [ ] Ten  Enter Type  m Most  / Find  w Write  q Quit    
```

```text
 PLAY1.SAV │ Hyperspeed │ At Former Broodmaster Home            • 3 Not Written 
 [1 Supplies•] 2 Engine Room•  3 Spares   4 Systems   5 Races   6 Expedition    
┌─[ Ship ]─────────────────────────────────────────────────────────────────────┐
│  Supply              Held  Against What the Base Giv…Note                    │
│  Fuel                 500  ████████████████████      500 is full             │
│►•Missile Chassis      [10] ████████████████████      The base gives 10       │
│  Mining Pods            6  ████████████████████ +3   The base gives 3        │
│  Data Casings          13  ████████████████████ +3                           │
└──────────────────────────────────────────────────────────────────────────────┘
┌─ Resources in the Hold ──────────────────────────────────────────────────────┐
│  Resource            Held  Toward the Goal of 5      Goal                    │
│  Radioactive            5  ████████████████████      ● Met                   │
│  Water                  7  ████████████████████ +2   ● Met                   │
│  Organic                4  ████████████████░░░░      ○ Needs 1 More          │
│  Metal                  1  ████░░░░░░░░░░░░░░░░      ○ Needs 4 More          │
└──────────────────────────────────────────────────────────────────────────────┘
                                                                                
                                                                                
                                                                                
                                                                                
                                                                                
 missiles │ Was 2 │ 0 to 99 │ Missiles, kamikazes and fighters; the base gives  
                                                                                
 ↑↓ Move  +/- Change  [ ] Ten  Enter Type  m Most  / Find  w Write  q Quit      
```

The same Engine Room at 80 × 24 in ASCII, as on a terminal with no UTF-8 (and what `--ascii` gives):

```text
 PLAY1.SAV | Hyperspeed | At Former Broodmaster Home            * 3 Not Written 
  1 Supplies* [2 Engine Room*] 3 Spares   4 Systems   5 Races   6 Expedition    
+- Ship Systems ---------++-[ Blaster Turret Bay ]-----------------------------+
| *Thruster Bay          ||  Slot          Fitted              Tier State      |
|  ## ## ## ####    10/10||  Blaster 1     Normal Blaster      #-   Working    |
|                        ||  Blaster 2     Normal Blaster      #-   Working    |
|  Screen Generators     ||  Blaster 3     Normal Blaster      #-   Working    |
|  ### ### ### ## # 12/12||  Blaster 4     Normal Blaster      #-   Working    |
|                        ||  Linkage 1     Linkage             #    Working    |
|-*Blaster Turret Bay    ||  Linkage 2     Linkage             #    Working    |
|  #### ##x# ..## %  9/13||>*Linkage 3    [-]                  x    Damaged    |
|                        ||  Linkage 4     Linkage             #    Working    |
|  Spindrive             ||  Radiator 1    -                   .    Empty      |
|  ###### ###### #  13/13||  Radiator 2    -                   .    Empty      |
|                        ||  Radiator 3    Radiator            #    Working    |
|  Main Gun              ||  Radiator 4    Radiator            #    Working    |
|  ## # # # # #       7/7||  Targeter 1    Oakley Targeter     %%%  Not Working|
|                        ||                                                    |
|  Broken Panels     None||                                                    |
|                        ||                                                    |
+------------------------++---------------------------------- 9 of 13 Working -+
 slot.blaster.6 | Was Linkage | Takes Damaged . Empty . Linkage                 
                                                                                
 ^v Move  +/- Change  Enter Pick  m Best  0 Empty  / Find  w Write  q Quit      
```

### 8.2 Smaller than 80 × 24

The editor does not try to lay itself out. It clears the screen and shows this, centred:

```text
                                                              
                                                              
                                                              
                                                              
              The window is too small for ss-edit.             
                                                              
              Needs 80 × 24.  Now 62 × 14.                    
                                                              
              Make it larger to go on. Nothing is lost:       
              3 changes are held, not yet written.            
                                                              
              q Quit                                          
                                                              
                                                              
```

Nothing is lost: the save, the undo history, the section and the cursor are kept, and the screen comes back
when the window is 80 × 24 or more. Only `q` works (with the usual question if there are changes, asked on
one line: `3 changes not written. Leave? y/n`). The same notice covers the file picker and any open popup;
a popup's state is kept too. Reason for not having a third, tiny layout: every section was fitted to 80
columns by hand, and a further layout for each would triple the screens to test for a size nobody plays at.

### 8.3 Larger than 100 × 30

Layout is a function of the size, with these rules. The body is never wider than 140 columns; beyond that
it stays at the left and the bars still span the window.

| Section | With more width | With more height |
|---|---|---|
| Supplies | Gauge grows to 40 at 120 columns; the note column takes the rest | Nothing |
| Engine Room | Fitted and State columns widen; at 120 and up a Note column shows why a slot is not working | Nothing |
| Spares | At 112 and up cells are 36 wide with a bar of 8 | A blank line between rows from 21 inside rows |
| Systems | Name and owner columns widen to fit the longest; the detail box takes the rest | More systems in sight; legend from 30 rows |
| Races | The gap before the bar widens; the bar stays 24 | More races in sight |
| Expedition | Gauges grow to 40 | Nothing |

Between 80 and 99 columns the 80-column layouts are used with the spare width given to the widest text
column. The step to the 100-column layouts happens at exactly 100. Legends and blank lines appear from 30
rows.

### 8.4 Resizing

- `KEY_RESIZE` makes the main loop draw again; nothing else. Layout is computed from `LINES` and `COLS` on
  every draw, the scroll offset of each list is clamped so the cursor stays in sight, and popups centre
  themselves again.
- A popup is drawn over a fresh drawing of the screen beneath it on every pass (today `choose` erases the
  screen and draws only itself). So the screen behind a popup is always right after a resize.
- Text being typed (a number, a find, a filter) is kept across a resize.
- Use `erase()` and one `refresh()` per pass, as now; no partial updates, so no flicker to manage.

---

## 9. Keys

Kept from today unless marked. "Value keys" act on the cursor cell.

| Key | Does | Change from today |
|---|---|---|
| `↑ ↓` | Move | |
| `← →` | Move: between cells (Spares, Races) or panes (Engine Room, Systems); nothing elsewhere | **Was: change the value.** See below |
| `PgUp PgDn` | A page; in Engine Room, the previous or next ship system | Engine Room meaning is new |
| `Home End` | First, last | |
| `k j h l`, `g G` | The same as the arrows, Home and End | New (free letters; cost nothing) |
| `1` to `6` | Open a section | |
| `Tab`, `Shift-Tab` | Next, previous section | |
| `+` `=` / `-` `_` | Value up or down one step (next or previous choice) | `_` is new |
| `[` `]` | A number down or up by ten | |
| `Space` | Flip Yes/No; step a choice forward, wrapping; in the Systems list, flip Surveyed | New |
| `Enter` | Type a number, or pick from a list; on an index row, go into the pane; on a shown-only row of Expedition, go to where it can be changed | Last two are new |
| `m` | The most the game gives, or the best choice | |
| `0` | Zero, Empty, No | |
| `r` | Put this value back to what the file holds | New |
| `a` `c` | Systems: ship here, course here | New |
| `/` | Find | Now marks and jumps instead of hiding rows; see 7.10 |
| `n` `N` | Next, previous match | New |
| `Esc` | Clear the find; leave a pane; close a popup | |
| `p` | Presets | |
| `u` | Undo | |
| `U` | Redo | New |
| `w` | Write (shows the changes first) | Confirm is `w` or `Enter`, not "any line" |
| `?` | Help | |
| `q` | Quit (asks if there are changes) | In popups with a filter, `q` is a letter; `Esc` closes |
| `Ctrl-L` | Draw the screen again | New |

Why the arrows no longer change values:

1. Three of the six layouts are two-dimensional. `← →` must move there, and a key that moves in one
   section and edits in the next is a trap.
2. In an editor of saved games, a key used for looking around should not be able to alter anything.
3. Nothing is lost: `+` and `-` already did the same job, and `Space` is added for the commonest case.

Undo and redo:

- Every change (a value key, `r`, `a`, `c`, a preset) pushes the save's bytes before it, as now (200 deep).
- `u` pops and pushes the present bytes on a redo stack; `U` does the reverse. A new change empties the
  redo stack.
- After either, the cursor goes to the field that changed (the first, if several), opening its section.

The cursor is remembered per section, by field key, for the whole session.

---

## 10. Implementation plan

### 10.1 Files

```text
src/text.h, text.cpp        proper_case; UTF-8 to code points; display width; fit(text, width, align)
src/model.h, model.cpp      as now, plus the additions of 10.2
src/save.h, save.cpp        unchanged
src/main.cpp                prints group tags; otherwise unchanged
src/tui.h                   unchanged: int run_tui(file, data, save_dirs)
src/ui/surface.h, .cpp      a grid of cells; drawing primitives; no ncurses
src/ui/theme.h, .cpp        roles, glyphs, modes; role and glyph tables; no ncurses
src/ui/terminal.h, .cpp     ncurses: start and stop, detect modes, make pairs, present a surface, read a key
src/ui/view.h               the interface every section view implements
src/ui/view_supplies.cpp    …and view_engine, view_spares, view_systems, view_races, view_expedition
src/ui/popups.h, .cpp       pick (with filter), number, confirm, changes, help
src/ui/picker.cpp           the saved-game list
src/ui/editor.h, .cpp       state, frame, dispatch, undo, find
src/tui.cpp                 run_tui: opens the terminal, runs the picker and the editor
tests/ss_edit_test.cpp       as now, plus the name and key checks of 10.6
tests/ui_test.cpp           new: layouts drawn to a surface at several sizes (10.6)
```

`text.cpp` and the model go in `ss_edit_core`. `src/ui/surface.cpp`, `theme.cpp`, the views, `popups.cpp`
and `editor.cpp` go in a new static library `ss_edit_ui` that does not include `<curses.h>`; only
`terminal.cpp` and `tui.cpp` do, and they are compiled into the `ss-edit` program. `ui_test` links
`ss_edit_ui` without ncurses. About 1,800 lines in place of today's 480.

### 10.2 Changes to `model.h`

All additions; no member is removed and no key changes. Existing callers (`main.cpp`, the tests) compile
unchanged except where noted.

```cpp
enum class field_kind { number, yes_no, choice, slot, deposit, place, status };
enum class slot_state { empty, damaged, working, not_working };

/// What a field is about, for layouts. -1 (or 0 for the tiers) where it does not apply.
struct field_place {
    int ship_system = -1; ///< engine room: 0..4
    int slot = -1;        ///< engine room: the slot within it
    int component = -1;   ///< slots and spares: the kind of component, 0..9
    int tier = 0;         ///< spares: 1..3
    int tiers = 0;        ///< slots and spares: how many tiers the component has
    int star = -1;        ///< systems: the star system's index
    int body = -1;        ///< deposits: 0..10
    int resource = -1;    ///< resources and deposits: 0..3, or 4 for a colony site
    int race = -1;        ///< races: 2 and up
    int aspect = -1;      ///< races: 0 met, 1 treaty, 2 standing
};

struct field {
    std::string section, group, key, label;   // as now, in proper case
    std::string tag;                           // new: "In This Cluster", or a system's owner; printed after the group
    field_kind kind = field_kind::number;      // new
    field_place where;                         // new
    int scale = 0;                             // new: what a full gauge stands for; 0 for no gauge
    std::function<slot_state()> state;         // new: slots only
    // min, max, top, choices, get, set, note, show(), read(): unchanged
};
```

How each field is filled:

| Fields | `kind` | `where` | `scale` | Other |
|---|---|---|---|---|
| `fuel`, `missiles`, `pods`, `casings` | `number` | | 500, 10, 3, 10 (`top`) | |
| Resources | `number` | `resource` | `save.goal()` | |
| `slot.*` | `slot` | `ship_system`, `slot`, `component`, `tiers` | | `state`; group is the ship system's name |
| `panels` | `choice` | | | value shown as a count or `None` |
| `spare.*` | `number` | `component`, `tier`, `tiers` | 10 | group is the component's kind, in proper case |
| `at`, `course` | `place` | | | choices are the systems' titles |
| `system.*.surveyed` | `yes_no` | `star` | | group is the system's title alone; `tag` is the owner's name |
| `system.*.deposit.N` | `deposit` | `star`, `body`, `resource` | | choices `Not Mined`/`Mined` or `No Colony`/`Colony Founded` |
| `race.*.met`, `.treaty` | `yes_no` | `race`, `aspect` | | group is the race's name alone; `tag` is `In This Cluster` or empty |
| `race.*.standing` | `number` | `race`, `aspect` | 24 | |
| `congratulated`, `colony-flag` | `yes_no` | | | |
| `goals`, `colonies` | `status` | | 4, 0 | `set` empty, as now |

Further additions to `model.h`:

```cpp
std::string proper_case(const std::string& text);            // declared in text.h, used throughout the model

/// The systems' names as shown: proper case, with " #2" on a second of the same name. (Now private.)
std::vector<std::string> system_titles(const save_file& save);
/// Whether a race has a system in this cluster. (Now worked out in three places.)
bool race_here(const save_file& save, int race);
/// The colonies founded, as (star, body). (`colonies()` now only counts.)
std::vector<std::pair<int, int>> colony_places(const save_file& save);
/// The name of a ship system 0..4, and of a kind of component 0..9, in proper case.
std::string ship_system_name(int ship_system);
std::string component_kind_name(int component);

struct change {
    std::string section, group, label, key, before, after;
};
/// The fields that differ, in field order. `differences()` stays and is written with this.
std::vector<change> changes(save_file& before, save_file& after, const names& names);

struct preset {
    std::string id, title, what;
    bool wants_race = false;
    std::vector<int> touches;      // new: the sections it can change, 0..5
};

struct found_save {
    std::filesystem::path path;
    std::string about;                                  // as now, for `ss-edit list`
    bool hyperspeed = false, original = false;          // new
    std::string at;                                     // new: the system's name, proper case
    std::filesystem::file_time_type written;            // new
};
```

Changes inside `model.cpp`:

- `names::load` and `names::fallback` pass every name through `proper_case` before storing it;
  `names::race` returns `No One` and `Human`. `column_names` and the labels are written in proper case.
- Every use of `save.system_name()` for display goes through `proper_case` (`system_titles`, the header,
  `find_saves`).
- Groups lose their decorations: `NAME  (RACE)` becomes group `Name`, tag `Race`; `NAME  (in this cluster)`
  becomes group `Name`, tag `In This Cluster`. The sort that puts this cluster's races first tests
  `race_here` (captured when the field is made) instead of `group.ends_with("cluster)")`.
- `sections()` returns `Engine Room` for the second section.
- Choice names are in proper case (`Damaged`, `Empty`, `Yes`, `No`, `Not Mined` …).
- `presets()` gains the titles of 6.3 and `touches`: supplies {0}, best {1}, repair {1}, spares {0, 2},
  god {0, 1, 2}, survey {3}, friend {4}, ending {0, 3, 5}.
- `apply_preset`'s lines start with a capital and end with a full stop; names in them are proper case.
- `differences()` returns `group, label: before -> after` built from `changes()`, as now.

`main.cpp`: `show` prints `group` then, if there is a tag, two spaces and the tag in brackets, so the
output reads as today but in proper case (`Broodmaster  (In This Cluster)`). Nothing else changes.

One thing found while reading the model, not part of this design: `race.*.standing` has `min` 0 although
its note says 1 to 24, so `0` and the number popup accept 0. The interface shows what the model allows; if
1 is the true floor, set `min` in the model and the interface follows.

### 10.3 The surface and the theme

```cpp
enum class role : std::uint8_t { text, dim, faint, header, good, warn, bad, off, changed, tier1, tier2, tier3,
    res_radioactive, res_water, res_organic, res_metal, mined, colony_site, colony, ship, course,
    stand_low, stand_mid, stand_high, match, game_ls, game_hs, popup,
    acc_supplies, acc_engine, acc_spares, acc_systems, acc_races, acc_expedition, acc_plain };

struct cell {
    char32_t ch = U' ';
    role r = role::text;
    bool bold = false, chip = false, tint = false;   // chip: reverse in the role's colour; tint: the cursor's row
};

class surface {
public:
    surface(int width, int height);
    int width() const, height() const;
    void put(int y, int x, std::u32string_view text, role r, bool bold = false);   // clips at the edges
    void fit(int y, int x, int width, std::string_view utf8, role r, align a = align::left);  // pads, or cuts with …
    void chip(int y, int x, int width);          // marks cells as a reverse chip
    void tint(int y, int x, int width);          // marks cells as the cursor's row
    void box(rect where, std::string_view title, role accent, bool focused, std::string_view foot = {});
    void gauge(int y, int x, int width, int value, int scale, role r);
    const cell& at(int y, int x) const;
};

enum class glyph { pointer, pointer_idle, changed, full, half, empty, pip, pip_empty, not_working, damaged,
                   nothing, yes, no, colony_site, colony, ship, arrow, up, down, dash, ellipsis, dot, /* box parts */ };
struct theme {
    enum class depth { none, c8, c256 } colours;
    bool light = false, unicode = true;
    std::u32string_view sign(glyph g) const;      // the Unicode or the ASCII form
    role accent(std::size_t section) const;
};
```

`terminal::present(const surface&)` walks the grid and writes each cell with `mvadd_wch` and the attribute
`attr(cell.r, cell.tint)`, turned into the chip pair when `cell.chip` is set. This is the only place that
knows pairs. It also holds the tables of section 4 (role to colour number for dark, light and 8 colours)
and builds the pairs on start.

`fit` measures in display columns (`wcwidth` per code point), not bytes: today's `put` cuts strings by
bytes, which would split any character outside ASCII.

### 10.4 Views

```cpp
struct context {                     // what a view may read and ask for
    save_file& save;
    const names& names;
    std::vector<field>& fields;
    const std::map<std::string, int>& on_disk;        // key -> value in the file, for "changed" and "Was"
    const theme& theme;
    std::string_view find;                             // the active find, as a slug; empty for none
    std::function<void(field&, int)> set;              // records undo, then sets
    std::function<void(std::string)> say;              // the message line
    std::function<void(const std::string& key)> go;    // open the section holding this key, cursor on it
};

class view {
public:
    virtual ~view() = default;
    virtual void draw(surface& s, rect body, const context& c) = 0;
    virtual bool key(int k, context& c) = 0;           // true if used; false lets the editor try
    virtual field* current(context& c) = 0;            // the field under the cursor, or null
    virtual std::string summary(const context& c) const { return {}; }   // field line when current() is null
    virtual bool reveal(const std::string& key, context& c) = 0;         // put the cursor on a field
    virtual std::vector<std::string> order(const context& c) const = 0;  // field keys in cursor order (find, n, N)
    virtual std::vector<std::pair<std::string, std::string>> hints(const context& c) const = 0;  // key bar
};
```

- The editor handles the keys every section shares, in this order: popups and prompts if open; `q`, `w`,
  `u`, `U`, `p`, `?`, `/`, `n`, `N`, digits, `Tab`, `Ctrl-L`, resize; then value keys (`+ - [ ] Space Enter
  m 0 r`) on `view->current()`; everything else goes to `view->key()`. A view may take a value key first by
  handling it in `key()` (the Systems list takes `Space`, `a`, `c`; Expedition takes `Enter` on a
  shown-only row).
- Views find their fields by `kind` and `where`, once, when made: for example the Spares view builds a
  10 × 3 table of field pointers from `where.component` and `where.tier`. No view reads a key or a label
  to decide a layout.
- `on_disk` is built when the editor starts and after each write (parse `loaded_`, read every field once).
  Today the file is parsed again on every draw.
- The change count in the header is the number of keys whose value differs from `on_disk`.

### 10.5 Order of work

Each step leaves the program working.

1. `text.{h,cpp}` with `proper_case` and its tests. Apply it in the model; rename sections, groups, labels,
   values and presets. `show` and the old interface now speak proper case. Run the existing tests.
2. The model additions of 10.2 (`kind`, `where`, `scale`, `state`, `tag`, `changes`, the helper functions),
   with the key-list test of 10.6. The old interface still runs.
3. `surface`, `theme`, `terminal`; the frame (header, tabs, field line, message line, key bar) with one
   generic view that lists a section's fields as today. From here the screenshots work.
4. The six views, in this order: Supplies, Races, Spares, Engine Room, Systems, Expedition.
5. Popups: pick with filter, number, changes (write and preset), confirm, help. Then find, redo, `r`.
6. The picker; the too-small notice; the 80-column pass; ASCII, 8-colour, no-colour and light passes.
7. README: the "In the editor" paragraph and the list of sections.

### 10.6 Tests

In `tests/ss_edit_test.cpp` (they need no saved game except where marked):

- `proper_case`: the table of 6.3 and the examples of 6.2, both ways (`proper_case(proper_case(x)) ==
  proper_case(x)`).
- For every name of `names::fallback` for both games, and every name loaded from the game folders where
  they are found: `slug(proper_case(x)) == slug(x)`.
- For every field of every test save: section, group, label, tag and every choice name are unchanged by
  `proper_case`; none has two capitals in a row except words with a digit or a roman numeral.
- **The keys have not moved** (needs a save): before step 1, record `ss-edit show FILE` for one save of each
  game and format and keep column three, the keys, as a list in the test. After every step the list of
  `key` from `fields_of` must be the same, in the same order.
- Values still parse: for each field with choices, `read(lower(name))`, `read(upper(name))` and
  `read(slug(name))` all give the choice.
- `changes()` and `differences()` agree.

In the new `tests/ui_test.cpp` (no terminal; a fallback-named save made in the test, or the test saves):

- Each view drawn at 80 × 24, 100 × 30 and 140 × 40, in Unicode and in ASCII: nothing is written outside
  the body; no row's text is cut in the middle of a name that would fit; ASCII surfaces hold only bytes
  below 128.
- `order()` of each view holds every settable field of its section exactly once, and `reveal()` of each
  puts `current()` on it.
- Walking `↓` from the top of each view visits `order()` in order; `← →` in Spares and Races never land on
  a gap.

---

## 11. Verification and screenshots

The engineer drives the built program inside tmux on a socket of their own, captures the screen with its
escape codes, and turns the capture into a PNG with a small Python script (the one used for the present
screenshots is a starting point, but see 11.2: it must learn several codes).

Rules that hold throughout: work on **copies** of saved games in a scratch folder, never the user's own;
use a private tmux socket and close only your own session (`kill-session`, never `kill-server`); the
machine is busy, so build only the `ss-edit` and test targets.

### 11.1 Capturing

```sh
tmux -L ss-edit-ui -f /dev/null new-session -d -s shot -x 100 -y 30 \
     "env TERM=tmux-256color ./ss-edit COPY.SAV"
tmux -L ss-edit-ui send-keys -t shot 2          # a section
tmux -L ss-edit-ui send-keys -t shot Down Down + # and so on
tmux -L ss-edit-ui capture-pane -t shot -e -N -p > engine.ansi
tmux -L ss-edit-ui resize-window -t shot -x 80 -y 24
tmux -L ss-edit-ui kill-session -t shot
```

- `-e` keeps colours and attributes; `-N` keeps trailing spaces, so bars reach the right edge.
- Give tmux a moment after each key (`sleep 0.2`) before capturing.
- For the modes, start the program with the overrides of 4.1 instead of fighting `TERM`:
  `SS_EDIT_COLOR=8`, `SS_EDIT_COLOR=none`, `SS_EDIT_THEME=light`, `SS_EDIT_ASCII=1`. Once each, also check the
  real detection: `TERM=xterm` (8 colours), `TERM=vt100` (none), `NO_COLOR=1`, `LANG=C` (ASCII).

### 11.2 What the renderer must handle

What tmux was seen to emit here (tmux 3.6): `ESC[38;5;Nm` and `ESC[48;5;Nm` as separate sequences, `ESC[39m`
and `ESC[49m` to reset each, `ESC[7m`, `ESC[1m`, `ESC[0m`. The present script knows only 0, 1, 7, 22, 27,
30–37 and 39. It must add:

| Code | Meaning | Note |
|---|---|---|
| `38;5;N`, `48;5;N` | 256-colour foreground, background | Also when joined with others in one sequence, e.g. `1;38;5;43;48;5;236` |
| `40`–`47`, `49` | 8-colour background, default background | The script has no background support at all today |
| `90`–`97`, `100`–`107` | Bright colours | Bold in 8-colour mode may arrive this way |
| `2`, `22` | Dim, and off | Draw dim as the colour mixed half-way to the background |
| `4`, `24` | Underline, and off | Used in no-colour mode |
| `7`, `27` | Reverse | Swap after resolving defaults, so reverse of default-on-default works |
| `38;2;R;G;B`, `48;2;R;G;B` | True colour | Not used by ss-edit, but cheap to accept |

- The 256 palette: 0–15 the script's own sixteen; 16–231 the cube, `n - 16` in base 6 with levels
  0, 95, 135, 175, 215, 255; 232–255 greys of `8 + 10 × (n − 232)`.
- Take the default foreground and background as parameters so the light theme can be rendered on a light
  page (for example `#f4f4f4` with `#202020` text) and the dark on the present `#16181d`.
- Parse sequences generally (`ESC [ params m`), ignore other `ESC` sequences, and drop the bytes `0x0E` and
  `0x0F`.
- Draw box lines (U+2500–257F) and blocks (U+2580–259F) as rectangles filling the cell, not with the
  font: with a cell taller than the font's line, font-drawn lines leave gaps between rows and gauges look
  striped. The other signs of section 5 are all in DejaVu Sans Mono.
- Lay out by display column: one cell per code point (every sign used is one column).

### 11.3 What this method cannot show

- **The real colours.** A capture holds colour numbers; the PNG shows the renderer's idea of them. The
  user's terminal theme may differ, above all for colours 0–15 used in 8-colour mode.
- **Light or dark.** The capture does not record the terminal's background; the renderer must be told.
- **The font.** Whether the user's font has every sign, and draws ambiguous-width signs one column wide.
- **Dim and bold as the terminal draws them.** Some terminals ignore dim, or draw bold as bright.
- **Resizing as it happens**, and any flicker: a capture is one still frame.
- **The cursor.** It is hidden; where a text cursor is drawn (`_` in prompts) it is an ordinary character.
- **Key handling of real terminals** (`Shift-Tab`, `Home`, `End`, `Ctrl-L`, the Escape delay): `send-keys`
  goes through tmux's own encoding. Try these once by hand in a real terminal.

So, besides the PNGs, open the program once in the user's usual terminal at its usual size and look.

### 11.4 The screenshots to make

For the user, at 100 × 30, dark, 256 colours, on a copy of a Hyperspeed `.SAV` with three or four changes
made: the six sections; the Engine Room with the board focused; presets; the race picker; a choice popup;
a number popup; find active; the write popup; help; the file picker. Then:

- One section each (Engine Room and Systems) at 80 × 24.
- Engine Room in 8 colours, in no colour, in ASCII, and on the light theme.
- The too-small notice at 70 × 20.
- A Lightspeed save's Races (17 races) and Expedition (no colony-flag row).
- A port (JSON) save: Engine Room and Systems, to show fields that port saves lack are simply absent.

Checks to make on the captures, by script, not by eye: no line is longer than the window; row 0, the tab
row and the key bar are fully painted; in ASCII mode there is no byte above 127; no word of three or more
letters is all capitals except file names, `.SAV`, and the words of the fixed list in 6.2.

---

## 12. Decisions and things left out

- **Mouse: not in this build.** Reasons: turning on mouse reporting takes away the terminal's own text
  selection (people copy keys and values out of this tool); it cannot be exercised by `send-keys`, so it
  would ship untested; and every action is one or two keys already. The design leaves room: every row and
  tab has a rectangle in the view's layout, so "click selects, wheel scrolls" can be added in
  `terminal.cpp` and `view::key` later without changing a layout.
- **No third layout below 80 × 24** (8.2).
- **No themes file or user colours.** Two built-in palettes and the terminal's own 8 are enough to start.
- **No change to what can be edited.** Trade prices, unknown bytes and the rest of the README's limits are
  as they are. The only new facts shown are ones the model already has (working state, tiers, owners).
- **Find does not filter** (7.10). If a filter is missed in Races or Systems it can be added per view.
- **Tabs across the top instead of a list at the left.** It gives the body 18 more columns, which the grid
  and the two-pane layouts need at 80 columns.
- **Double-line borders only for popups.** A popup then stands off the screen beneath it in any colour mode.
