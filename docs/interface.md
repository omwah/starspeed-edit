# ss-edit: the full-screen editor

This document describes the full-screen editor of `ss-edit`: what every screen shows, what the colours and signs
mean, how names are written, what each key does, and how the screens change with the size of the window. The
README is the short guide; `design.md` says what each field changes in the saved game.

Where this document and the program differ, the program is right.

Contents

1. Principles
2. Where the conventions come from
3. The frame every screen shares
4. Colour
5. Signs and their plain-ASCII forms
6. How names are shown: proper case
7. Screens, popups and messages
8. Sizes
9. Keys
10. How the screens are built
11. Choices and things left out

How to read the pictures of screens. They show the program's own output, 100 × 30 unless marked 80 × 24. A text
file cannot show reverse video, so square brackets stand for it:

- `[10]`: the cell the keys will change. The brackets are not drawn on the screen; they stand in the cell's two
  padding columns, so everything keeps its place.
- `[Ship]` in a box's top edge: the title of the pane that has the keyboard.
- `[2 Engine Room•]` in the tab row: the open section.

In a pane that is an index (the board of ship systems, the list of star systems) the name under the cursor is
itself in reverse video. It has no padding, so the pictures show no brackets there; the pointer `►` marks the row.

The saved game in the pictures is a Hyperspeed `.SAV` with a few values changed to show every state.

---

## 1. Principles

1. **Nothing shouts.** Every name is in proper case (section 6). Reverse video and bold are kept for the few
   things that need the eye: the cursor, the open section, a problem.
2. **A place has a colour; a state has a colour; the two never share a spot.** Each of the six sections has an
   accent. It is used only for that section's chrome: its tab, the border and title of its focused pane, its
   cursor cell and the keys in the key bar. State colours (working, damaged, changed and so on) are used only
   inside the data. So a pink border always means "Species" and a red word always means "bad".
3. **Colour is never alone.** Every state also has a sign or a word (`▒▒□ Not Working`, `•` for changed,
   `● Yes`). The interface is complete in one colour and in plain ASCII.
4. **Each section is laid out for its data.** Gauges for supplies, a board and a table for the engine room, a
   grid for spares, list and detail for systems, a table for species, a checklist for the expedition.
5. **One cursor, and you can see what a key will change.** The row has a pointer (`►`), the exact cell is in
   reverse video, and the line above the messages names the field, its command-line key, its range and what the
   file holds.
6. **Arrows move. They never change a value.** (Section 9 gives the reasons.)
7. **The file is safe by default.** Changes not yet written are counted in the header and marked on tabs, rows
   and cells; writing shows every change first; undo, redo and "back to the file's value" are one key each.
8. **The screen is drawn from the window's size alone.** Nothing is remembered about a size, so a resize just
   draws again.
9. **The screens can be tested without a terminal.** They are drawn into a grid of cells; ncurses is only the
   last step.

---

## 2. Where the conventions come from

Most of what the editor does will be familiar from other terminal programs.

| Idea | Known from | Used for |
|---|---|---|
| Number keys jump between panels, and the number is shown in the panel's label | lazygit | The tab row `1 Supplies … 6 Expedition` |
| The focused pane has a coloured border, the others a plain one | lazygit | Pane focus |
| The selected row keeps its own colours on a tinted background instead of full reverse | lazygit | The tint under the cursor's row (256 colours) |
| A side panel as an index, with the main pane following | lazygit, Midnight Commander | Engine Room and Systems: index on the left, fields on the right |
| Titled boxes; keys shown highlighted inside the chrome | btop | Boxes with titles; the key bar's coloured keys |
| Meters that change colour with their level; modes with fewer colours and fewer signs | btop, htop | The fuel gauge; the 8-colour, no-colour and ASCII modes |
| One colour for each kind of state, used everywhere | k9s | The state roles of section 4.3 |
| A one-line flash for what just happened; a header with where you are | k9s | The message line; the header bar |
| Type to narrow a list | k9s, lazygit | Popups filter as you type |
| Search that jumps and marks, with next and previous | htop, less | `/`, `n`, `N` |
| A permanent bar of the keys that work right now | Midnight Commander, htop | The key bar |
| A count and a bar on each row | ncdu | Supplies, spares, standing |
| A list of items with their numbers, typed over in place; "max" in one key | Trainers and save editors of DOS games | Number entry, `m`, presets |
| Item tiers coloured by quality | Inventories of role-playing games | The three tier colours |
| The signs of code page 437 | DOS programs | The signs of section 5 |
| `NO_COLOR` set and not empty means no colour | no-color.org | Colour detection |

---

## 3. The frame every screen shares

```text
row 0        header bar     file │ game │ format │ cluster │ where the ship is            change count
row 1        tab row        1 Supplies  2 Engine Room  3 Spares  4 Systems  5 Species  6 Expedition
rows 2..H-4  body           the section's own layout (25 rows at 100 × 30; 19 rows at 80 × 24)
row H-3      field line     command-line key │ what the file holds │ range or choices │ note
row H-2      message line   what just happened, or the Find prompt
row H-1      key bar        the keys that work here
```

- **Header bar.** Parts are separated by ` │ `. The file name is exactly as on disk. The game's name is in the
  game's colour. The format and the cluster are shown from 100 columns. On the right: `No Changes`, or
  `• 3 Not Written` in the changed colour. The count is the number of fields that differ from the file. (If the
  file's bytes differ but no listed field does, it reads `Changes Not Written`; `design.md` §8 says when.)
- **Tab row.** A section with changes not yet written has `•` after its name. The open section is in reverse in
  its accent; the others show their digit in their own accent and their name in plain text. `p Presets` sits at
  the right from 100 columns.
- **Body.** One or more boxes. The box that has the keyboard has its border in the section's accent and its
  title in reverse; other boxes have a faint border and a title in the accent. A box's bottom edge can carry a
  short summary at the right (`8 of 13 Working`, `1–20 of 29 ▼`).
- **The gutter.** The first two columns inside a box. Column one is the pointer: `►` in the pane with the
  keyboard, `»` in a pane without it. Column two is `•` when the row's value differs from the file. Rows with
  several values (Species, Spares) put the `•` inside each cell instead.
- **Field line.** For the field under the cursor: its command-line key (the one `ss-edit set FILE key=value`
  takes), `Was …` if it differs from the file, then `0 to 99` or `Takes A · B · C`, then the field's note. A line
  that can only be read says `Shown Only`. For a row that is not a field it is a one-line summary. What does not
  fit is cut from the right.
- **Message line.** Empty most of the time. Plain for information, the good colour after a write, the warning
  colour for a note about the save, the bad colour for an error. A message stays until the next key. A message
  too long for one line takes the field line as well.
- **Key bar.** Pairs of key and label, the key bold in the section's accent, the label dim. Each screen gives its
  pairs in order of importance. Pairs that do not fit are dropped from the end, but `w Write` and `q Quit` are
  always kept. `?` lists every key.

---

## 4. Colour

### 4.1 Modes and how they are chosen

The number of colours, first match wins:

1. `--color=256|8|none` on the command line, else the variable `SS_EDIT_COLOR` with the same values.
2. `NO_COLOR` set and not empty: none.
3. What the terminal says it has: 256 or more gives 256; 8 or more gives 8; otherwise none.

A terminal with no colours gets none whatever is asked, and one with fewer than 256 gets 8 when 256 is asked.

The background, first match wins. It matters in 256-colour mode, and for one role in 8-colour mode:

1. `--theme=dark|light`, else `SS_EDIT_THEME`.
2. `COLORFGBG` if set: the number after the last `;`. 7 and 9 to 15 mean light; anything else means dark.
3. Dark.

Signs: Unicode when the locale's character set is UTF-8, plain ASCII otherwise. `--ascii` or `SS_EDIT_ASCII=1`
(any value but empty and `0`) asks for ASCII.

The terminal's own background is always kept, except in the header bar, the tint of the cursor's row, cursor
cells, tabs and Find marks. Ordinary text is in the terminal's own foreground, so it is right on any background.

### 4.2 Section accents

Used only for chrome (principle 2).

| Section | Role | Dark, 256 | Light, 256 | 8 colours |
|---|---|---|---|---|
| Supplies | `acc_supplies` | 43 `#00d7af` | 30 `#008787` | cyan |
| Engine Room | `acc_engine` | 173 `#d7875f` | 130 `#af5f00` | yellow |
| Spares | `acc_spares` | 141 `#af87ff` | 92 `#8700d7` | magenta |
| Systems | `acc_systems` | 75 `#5fafff` | 26 `#005fd7` | blue |
| Species | `acc_species` | 211 `#ff87af` | 162 `#d70087` | red |
| Expedition | `acc_expedition` | 149 `#afd75f` | 64 `#5f8700` | green |
| Presets, the list of saved games, other popups | `acc_plain` | 252 `#d0d0d0` | 238 `#444444` | default |

In 8-colour mode accents are always bold. In no-colour mode an accent is bold, and where it would be a reverse
cell it is plain reverse video.

How an accent is applied:

| Element | 256 colours | 8 colours | No colour |
|---|---|---|---|
| Open tab | black (16) on the accent, bold; on light: white (231) on the accent | reverse, accent, bold | reverse, bold |
| Other tabs | digit in that tab's accent; name default | the same | digit bold |
| Border of the focused box | accent | accent | bold |
| Title of the focused box | as the open tab | reverse, accent | reverse |
| Title of other boxes | accent | accent | bold |
| Border of other boxes | `faint` | `faint` | `faint` |
| Pointer `►` | accent, bold | accent, bold | bold |
| Cursor cell (the value under the cursor) | as the open tab | reverse, accent, bold | reverse, bold |
| Keys in the key bar | accent, bold | accent, bold | bold |

### 4.3 States and other roles

Every role, with the sign or word that goes with it (never colour alone). The numbers are colours of the
256-colour palette. "Dim" is the terminal's dim attribute, used only where the terminal has one.

| Role | Means | Dark, 256 | Light, 256 | 8 colours | No colour | Sign or word |
|---|---|---|---|---|---|---|
| `text` | Ordinary text | default | default | default | normal | |
| `dim` | Labels of lesser weight, notes, key-bar labels | 245 | 242 | default, dim | dim | |
| `faint` | Unfocused borders, rules, the empty part of a gauge, a body with no deposit | 240 | 249 | default, dim | dim | `░`, `·` |
| `header` | Header bar | 252 on 237 | 235 on 252 | reverse | reverse | |
| `tint` | Background of the cursor's row | on 236 | on 254 | none | none | `►` |
| `good` | Working; yes; met; surveyed; visited; goal met; written | 77 `#5fd75f` | 28 `#008700` | green | bold | `■`, `●`, "Working", "Yes", "Met" |
| `warn` | Fitted but not working; a fuel gauge under half; a note about the save | 208 `#ff8700` | 166 `#d75f00` | yellow | bold | `▒`, "Not Working", "Note:" |
| `bad` | Damaged; a fuel gauge under a fifth; an error; a refused value | 203 `#ff5f5f` | 160 `#d70000` | red, bold | bold, underline | `×`, "Damaged" |
| `off` | Empty slot; no; not met; not surveyed or visited; zero count | 244 | 246 | default, dim | dim | `·`, `○`, `—`, "Empty", "No" |
| `changed` | Differs from the file, not yet written | 227 `#ffff5f` | black (16) on 228 `#ffff87` | dark: yellow, bold. light: black on yellow | bold, underline | `•` |
| `tier1` | Tier 1, and components with one tier | 252 | 240 | default | normal | `■□□` |
| `tier2` | Tier 2 | 81 `#5fd7ff` | 25 `#005faf` | cyan | normal | `■■□` |
| `tier3` | Tier 3 | 177 `#d787ff` | 127 `#af00af` | magenta, bold | bold | `■■■` |
| `res_radioactive` | Resource 0 | 207 `#ff5fff` | 164 `#d700d7` | magenta | normal | `R`, the name |
| `res_water` | Resource 1 | 39 `#00afff` | 32 `#0087d7` | cyan | normal | `W` |
| `res_organic` | Resource 2 | 70 `#5faf00` | 22 `#005f00` | green | normal | `O` |
| `res_metal` | Resource 3 | 250 `#bcbcbc` | 241 `#626262` | default | normal | `M` |
| `mined` | A deposit already mined | 244 | 246 | default, dim | dim | lower-case letter, "Mined" |
| `colony_site` | A colony site not used | 252 | 240 | default | normal | `◊`, "No Colony" |
| `colony` | A colony founded | 220 `#ffd700` | 136 `#af8700` | yellow, bold | bold | `♦`, "Colony Founded" |
| `ship` | Where the ship is | 231 | 16 | default, bold | bold | `▲`, "Here" |
| `course` | Where the course is set | 75 | 26 | blue, bold | normal | `→`, "Course" |
| `stand_low` | Standing up to 8 | 132 `#af5f87` | 175 `#d787af` | magenta, dim | normal | the number, the bar's length |
| `stand_mid` | Standing 9 to 16 | 169 `#d75faf` | 162 `#d70087` | magenta | normal | the number, the bar's length |
| `stand_high` | Standing 17 to 24 | 218 `#ffafd7` | 89 `#87005f` | magenta, bold | bold | the number, the bar's length |
| `match` | A row found by Find | 16 on 215 `#ffaf5f` | 16 on 215 | black on yellow | reverse, underline | (its place; `n` goes there) |
| `game_ls` | Lightspeed | 81 | 25 | cyan | normal | the name |
| `game_hs` | Hyperspeed | 213 `#ff87ff` | 127 | magenta | normal | the name |
| `popup` | Popup border and title | 252, bold | 238, bold | default, bold | bold | double-line border |

Notes on the choices:

- **Standing has no good and bad end.** What a standing means is each species' own, so a scale from red to green
  would mislead. The three roles are one hue growing stronger: more standing, more ink.
- **Tiers** follow the quality colours of inventory screens (plain, blue, purple). The pips say the same.
- **Gauges.** The filled part is: fuel in `good` at half or more, `warn` under half, `bad` under a fifth; a
  resource in its own colour; standing in its standing role; goals met in `good` when all are met and `warn`
  before; every other gauge in the section's accent. The empty part is `faint`.
- **Counts of working slots** are `good` when all work, `bad` when none does, `warn` between.
- **Yes and no** always use `good` with `●` and `off` with `○`, whatever the field.

### 4.4 Attributes

- Blink, italic and standout are never used.
- Underline is used only in no-colour mode (`bad`, `changed`, `match`).
- In 256-colour mode `dim` and `faint` are real greys. In the other modes they are the terminal's dim attribute,
  and plain text on a terminal that has none.
- In 8-colour mode there is no tint under the cursor's row.

---

## 5. Signs and their plain-ASCII forms

Every sign is in WGL4, the set that grew out of DOS code page 437 and that monospace fonts on Windows, macOS and
Linux carry. Rounded corners, heavy lines, braille, check marks and emoji are not in it and are not used. Each
sign is one column wide.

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
| Course; "becomes" in a change | `→` | U+2192 | `->` |
| More above; more below | `▲ ▼` | U+25B2 25BC | `^ v` |
| Nothing fitted | `—` | U+2014 | `-` |
| Cut short | `…` | U+2026 | `~` |
| Separator in a list of choices | `·` | U+00B7 | `.` |
| Arrows in the key bar | `↑↓ ← →` | U+2191 2193 2190 2192 | `^v < >`, or the word `Arrows` |
| Deposits | `R W O M` / `r w o m` | letters | the same |

- All of these signs are of "ambiguous width" in Unicode. A terminal set to draw ambiguous characters two columns
  wide (some East Asian setups) will break the layout. `--ascii` is the answer, and the help says so.
- A deposit's letter is the first letter of the resource's name as shown, in upper case when not mined and in
  lower case when mined. If two resources ever shared a first letter, the digits 1 to 4 would be used for all
  four.

---

## 6. How names are shown: proper case

The games hold their names in capitals. The editor shows every name in proper case: "Fast Burner", "High Energy
Blaster", "Former Broodmaster Home", "Planet 1342", "Broodmaster", "Radioactive". Not capitals, and not all lower
case.

### 6.1 What is in proper case, and what is not

| Kind of text | Case | Examples |
|---|---|---|
| Names from the game (components, species, resources, star systems) | Proper case | `Fast Burner`, `Blepharisma`, `Hot System 1` |
| The editor's own names: sections, groups, field labels, column headings, box titles, popup titles, preset names | Proper case | `Engine Room`, `Resources in the Hold`, `Ship Is At`, `Repair the Ship` |
| Values that are words | Proper case | `Yes`, `No`, `Empty`, `Damaged`, `Not Mined`, `Colony Founded`, `None`, `No One` |
| Key-bar labels, header and tab text, short status words | Proper case | `By Ten`, `3 Not Written`, `8 of 13 Working` |
| Sentences: messages, notes, descriptions, help text, the text of popups | Sentence case | `The base gives 10`, `Nothing to undo.` |
| File names and folders | Exactly as on disk | `GAME1.SAV`, `slot2.json` |
| Command-line keys, options and variables | Exactly as typed | `slot.thruster.6`, `--data`, `STARSPEED_DATA_HS` |
| Names of formats and games | As their owners write them | `.SAV`, `Lightspeed`, `Hyperspeed` |

### 6.2 The rules

The result differs from the name as held **only in the case of ASCII letters**: no character is added, removed
or moved. That is what keeps keys the same (6.4).

The text is split at spaces into words. For each word, the first rule that fits decides:

1. **A word with a digit in it.** If it is digits followed by `ST`, `ND`, `RD` or `TH`, the letters become lower
   case: `2ND` becomes `2nd`. Otherwise it is left exactly as it came: `1342`, `#2`, `3D`, `X15`.
2. **A word in the fixed list** (compared without regard to case) takes the list's spelling: `LS`, `HS`, `EGA`,
   `VGA`, `MCGA`, `CGA`, `DOS`, `UFO`. Nothing in either game's data needs the list; it is there for names that
   come from elsewhere.
3. **A roman numeral.** A word that is not the first, and is a well-formed numeral from 1 to 39 in `I`, `V` and
   `X`, stays in capitals: `COLONY III` becomes `Colony III`. A full stop or comma after it is ignored for the
   test.
4. **A small word.** `a`, `an`, `and`, `as`, `at`, `but`, `by`, `for`, `from`, `in`, `into`, `of`, `on`, `or`,
   `the`, `to`, `with` are in lower case, unless the word is the first or the last of the text or follows a
   colon: `RESOURCES IN THE HOLD` becomes `Resources in the Hold`.
5. **Any other word.** First letter in upper case, the rest in lower case, with these refinements inside the
   word:
   - **Hyphen and slash:** each part is capitalised by itself. `HIGH-ENERGY` becomes `High-Energy`.
   - **Apostrophe:** the letter after it stays in lower case (`TRAJAN'S` becomes `Trajan's`), unless exactly one
     letter stands before the apostrophe and two or more after it (`O'NEIL` becomes `O'Neil`).
   - **`Mc`:** a word of four or more letters starting `MC` becomes `Mc` and a capital: `MCCOY` becomes `McCoy`.
     There is no rule for `Mac`, which would spoil `Machine`.
   - **Opening bracket or quote:** the first letter after `(`, `[` or `"` is the one capitalised.
     `(BROODMASTER)` becomes `(Broodmaster)`.
   - **Full stops:** the letter after a full stop inside a word is a capital: `E.T.` stays `E.T.`
6. Characters that are not ASCII letters are never changed. (The games use code page 437 above 127.)

Applying the rules to their own result changes nothing.

### 6.3 Examples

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
| `BROODMASTER`, `CICISBEO`, `FEL`, `ARCHZEVEULT`, `HUMANS` | `Broodmaster`, `Cicisbeo`, `Fel`, `Archzeveult`, `Humans` |
| `FORMER BROODMASTER HOME`, `NEW DACIAN COLONY` | `Former Broodmaster Home`, `New Dacian Colony` |
| `BROODMASTER COLONY 3`, `HOT SYSTEM 1`, `PLANET 1342` | `Broodmaster Colony 3`, `Hot System 1`, `Planet 1342` |
| `FEL HOMEWORLD`, `ATHDALDE HUSK`, `ABANDONED ACARI WORLD` | `Fel Homeworld`, `Athdalde Husk`, `Abandoned Acari World` |

Names the editor makes itself:

| What | Shown as |
|---|---|
| A slot | The kind of component and a number: `Burner 1`, `Secondary 2` |
| A second star system of the same name | The name and a number: `Cold System 1 #2` |
| The owner of a system that no species owns | `Human`, `No One` |
| The ship's systems | `Thruster Bay`, `Screen Generators`, `Blaster Turret Bay`, `Spindrive`, `Main Gun` |
| Without the game files | `Burner Tier 2`, `Species 7` |

### 6.4 Keys and typed values do not depend on case

- A key is made from a name by putting it in lower case and turning everything that is not a letter or a digit
  into a hyphen. Since proper case changes only the case of letters, the key made from `FAST BURNER` and the key
  made from `Fast Burner` are the same: `spare.fast-burner`.
- Values are compared the same way, so `slot.gun.4=damaged`, `=Damaged`, `=DAMAGED`, `=fast-burner` and
  `="Fast Burner"` all work, as do `yes`, `no`, `max` and numbers.
- `show FILE engine-room` finds the section `Engine Room`, and `--species fel` finds `Fel`, in the same way.

---

## 7. Screens, popups and messages

### 7.1 Supplies

Two boxes of gauge rows. One cursor runs through both; the box holding it has the keyboard.

```text
 GAME1.SAV │ Hyperspeed │ Original .SAV │ Cluster 1 │ At Broodmaster Home           • 3 Not Written 
 [1 Supplies•]  2 Engine Room•   3 Spares    4 Systems    5 Species    6 Expedition        p Presets
┌─[Ship]───────────────────────────────────────────────────────────────────────────────────────────┐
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
| Tab `[1 Supplies•]`, border and `[Ship]`, `►`, cursor cell `[10]`, key-bar keys | `acc_supplies` |
| `•` in the gutter, `•` on the two tabs, `• 3 Not Written` | `changed` |
| Row under the cursor | `tint` |
| Column headings, notes, `+3` | `dim` |
| Fuel gauge | `good` (half or more), `warn`, `bad` (under a fifth) |
| Other gauges of the Ship box | `acc_supplies`; the empty part `faint` |
| Resource names, their numbers and gauges | `res_radioactive`, `res_water`, `res_organic`, `res_metal` |
| `● Met` / `○ Needs 1 More` | `good` / `off` |
| Border and title of `Resources in the Hold` (no keyboard) | `faint` border, `acc_supplies` title |

A gauge is full at what the game gives: fuel at 500, missile chassis and data casings at 10, mining pods at 3
(what the home base gives), a resource at the expedition's goal. A value above that shows a full gauge and `+N`.
The gauge is 30 cells wide (20 below 100 columns, 40 from 120) and uses half cells.

Keys here: `↑ ↓` move, `+ -` one, `[ ]` ten, `Enter` types a number, `m` the most the game gives, `0` zero.

A save with no ship (an old port save) has no Data Casings row. Nothing else changes.

### 7.2 Engine Room

Left: the ship's five systems as a board, one sign for each slot, grouped by kind of component, with the count of
working slots. It is an index, and a map of the whole ship's health at once. Right: the slots of the system the
cursor is in, as a table.

```text
 GAME1.SAV │ Hyperspeed │ Original .SAV │ Cluster 1 │ At Broodmaster Home           • 3 Not Written 
  1 Supplies•  [2 Engine Room•]  3 Spares    4 Systems    5 Species    6 Expedition        p Presets
┌─ Ship Systems ─────────────────┐┌─[Blaster Turret Bay]───────────────────────────────────────────┐
│ •Thruster Bay                  ││  Slot             Fitted                 Tier   State          │
│  ■■ ■■ ■■ ■■■■           10/10 ││  Blaster 1        Normal Blaster         ■□     Working        │
│                                ││  Blaster 2        Normal Blaster         ■□     Working        │
│  Screen Generators             ││  Blaster 3        Normal Blaster         ▒□     Not Working    │
│  ■■■ ■■■ ■■■ ■■ ■        12/12 ││  Blaster 4        Normal Blaster         ■□     Working        │
│                                ││  Linkage 1        Linkage                ■      Working        │
│»•Blaster Turret Bay            ││  Linkage 2        Linkage                ■      Working        │
│  ■■▒■ ■■×■ ··▒■ ■         8/13 ││►•Linkage 3       [—]                     ×      Damaged        │
│                                ││  Linkage 4        Linkage                ■      Working        │
│  Spindrive                     ││  Radiator 1       —                      ·      Empty          │
│  ■■■■■■ ■■■■■■ ■         13/13 ││  Radiator 2       —                      ·      Empty          │
│                                ││  Radiator 3       Radiator               ▒      Not Working    │
│  Main Gun                      ││  Radiator 4       Radiator               ■      Working        │
│  ■■ ■ ■ ■ ■ ■              7/7 ││  Targeter 1       Oakley Targeter        ■■■    Working        │
│                                ││                                                                │
│  Broken Panels            None ││                                                                │
│                                ││                                                                │
│  ■■□ Tier 2 of 3, Working      ││                                                                │
│  ▒▒□ Fitted, Not Working       ││                                                                │
│  ×   Damaged    ·  Empty       ││                                                                │
│                                ││                                                                │
│                                ││                                                                │
│                                ││                                                                │
└────────────────────────────────┘└────────────────────────────────────────────── 8 of 13 Working ─┘
 slot.blaster.6 │ Was Linkage │ Takes Damaged · Empty · Linkage                                     
                                                                                                    
 ↑↓ Move  +/- Change  Space Next  Enter Pick  m Best  0 Empty  / Find  u Undo  w Write  q Quit      
```

| Element | Role |
|---|---|
| Tab, right box's border and title, `►`, cursor cell, key-bar keys | `acc_engine` |
| Left box (no keyboard) | border `faint`, title `acc_engine`, `»` `dim` |
| Signs on the board, and the Tier and State columns of the table | `■` `good`; `▒` `warn`; `×` `bad`; `·` `off` |
| `10/10` (all working) / `8/13` | `good` / `warn`; `bad` if none works |
| Name in the Fitted column | `tier1`, `tier2` or `tier3`; `—` `off` |
| Tier pips | filled pips in the state's role (`good` or `warn`), `□` `faint` |
| State word | `good`, `warn`, `bad`, `off` |
| `•` in either gutter | `changed` |
| Legend at the foot of the left box | each sign in its role, words `dim` |

The Tier column carries both tier and state: `■■□` is tier 2 of 3 and working, `▒▒□` is tier 2 of 3 fitted but
not working, `×` is damaged, `·` is empty. A component with one tier shows one pip.

In the picture, Linkage 3 has just been set to Damaged. Blaster 3 and Radiator 3 hang on it, so they are fitted
but no longer work. The working state is worked out again after every change.

Keys:

- `↑ ↓` walk every slot of the ship in order, then Broken Panels; the right box and the `»` follow. Going down
  from the last slot of one system reaches the first of the next.
- `PgUp PgDn` go to the first slot of the previous or next system.
- `←` gives the keyboard to the board (below).
- `+ -` step through Damaged, Empty, then the tiers, and stop at either end. `Space` steps forward and goes round.
  `Enter` opens the list of choices (7.9). `m` fits the best tier. `0` empties.
- The field line for a fitted slot that does not work ends with `Not working: something it hangs on is missing`.
  From 124 columns the table has a Note column that says the same.

Broken Panels is the board's last row. With the cursor on it the right box becomes:

```text
 GAME1.SAV │ Hyperspeed │ Original .SAV │ Cluster 1 │ At Broodmaster Home           • 3 Not Written 
  1 Supplies•  [2 Engine Room•]  3 Spares    4 Systems    5 Species    6 Expedition        p Presets
┌─ Ship Systems ─────────────────┐┌─[Panels Broken by Ramming]─────────────────────────────────────┐
│ •Thruster Bay                  ││                                                                │
│  ■■ ■■ ■■ ■■■■           10/10 ││► Broken Panels   [None]                                        │
│                                ││                                                                │
│  Screen Generators             ││  Set to None to mend them.                                     │
│  ■■■ ■■■ ■■■ ■■ ■        12/12 ││                                                                │
│                                ││                                                                │
│ •Blaster Turret Bay            ││                                                                │
│  ■■▒■ ■■×■ ··▒■ ■         8/13 ││                                                                │
│                                ││                                                                │
│  Spindrive                     ││                                                                │
│  ■■■■■■ ■■■■■■ ■         13/13 ││                                                                │
│                                ││                                                                │
│  Main Gun                      ││                                                                │
│  ■■ ■ ■ ■ ■ ■              7/7 ││                                                                │
│                                ││                                                                │
│» Broken Panels            None ││                                                                │
│                                ││                                                                │
│  ■■□ Tier 2 of 3, Working      ││                                                                │
│  ▒▒□ Fitted, Not Working       ││                                                                │
│  ×   Damaged    ·  Empty       ││                                                                │
│                                ││                                                                │
│                                ││                                                                │
│                                ││                                                                │
└────────────────────────────────┘└────────────────────────────────────────────────────────────────┘
 panels │ Takes None │ Set to None to mend them                                                     
                                                                                                    
 ↑↓ Move  +/- Change  Space Next  Enter Pick  m Best  0 Empty  / Find  u Undo  w Write  q Quit      
```

The value is the number of panels broken, or `None`. It can only be set to `None`, with `0`, `m` or `Enter`.

With the keyboard on the board:

```text
 GAME1.SAV │ Hyperspeed │ Original .SAV │ Cluster 1 │ At Broodmaster Home           • 3 Not Written 
  1 Supplies•  [2 Engine Room•]  3 Spares    4 Systems    5 Species    6 Expedition        p Presets
┌─[Ship Systems]─────────────────┐┌─ Blaster Turret Bay ───────────────────────────────────────────┐
│ •Thruster Bay                  ││  Slot             Fitted                 Tier   State          │
│  ■■ ■■ ■■ ■■■■           10/10 ││  Blaster 1        Normal Blaster         ■□     Working        │
│                                ││  Blaster 2        Normal Blaster         ■□     Working        │
│  Screen Generators             ││  Blaster 3        Normal Blaster         ▒□     Not Working    │
│  ■■■ ■■■ ■■■ ■■ ■        12/12 ││  Blaster 4        Normal Blaster         ■□     Working        │
│                                ││  Linkage 1        Linkage                ■      Working        │
│►•Blaster Turret Bay            ││  Linkage 2        Linkage                ■      Working        │
│  ■■▒■ ■■×■ ··▒■ ■         8/13 ││»•Linkage 3        —                      ×      Damaged        │
│                                ││  Linkage 4        Linkage                ■      Working        │
│  Spindrive                     ││  Radiator 1       —                      ·      Empty          │
│  ■■■■■■ ■■■■■■ ■         13/13 ││  Radiator 2       —                      ·      Empty          │
│                                ││  Radiator 3       Radiator               ▒      Not Working    │
│  Main Gun                      ││  Radiator 4       Radiator               ■      Working        │
│  ■■ ■ ■ ■ ■ ■              7/7 ││  Targeter 1       Oakley Targeter        ■■■    Working        │
│                                ││                                                                │
│  Broken Panels            None ││                                                                │
│                                ││                                                                │
│  ■■□ Tier 2 of 3, Working      ││                                                                │
│  ▒▒□ Fitted, Not Working       ││                                                                │
│  ×   Damaged    ·  Empty       ││                                                                │
│                                ││                                                                │
│                                ││                                                                │
│                                ││                                                                │
└────────────────────────────────┘└────────────────────────────────────────────── 8 of 13 Working ─┘
 Blaster Turret Bay │ 13 slots: 8 working, 2 not working, 1 damaged, 2 empty                        
                                                                                                    
 ↑↓ Move  → Slots  1-6 Section  p Presets  / Find  u Undo  w Write  ? Help  q Quit                  
```

Here `↑ ↓` move a system at a time, the system's name is the cursor cell, and the field line sums the system up.
There is nothing to change in this pane; it is for moving fast and for reading the ship. `→` or `Enter` gives the
keyboard back to the slots.

A save with no ship:

```text
 slot2.json │ Hyperspeed │ Port Save │ Cluster 1 │ At Broodmaster Colony 1               No Changes 
  1 Supplies   [2 Engine Room ]  3 Spares    4 Systems    5 Species    6 Expedition        p Presets
┌─[Engine Room]────────────────────────────────────────────────────────────────────────────────────┐
│                                                                                                  │
│                                                                                                  │
│                                                                                                  │
│                                                                                                  │
│                                                                                                  │
│                                                                                                  │
│                                                                                                  │
│                                                                                                  │
│                                                                                                  │
│                               Nothing to edit here for this save.                                │
│                                                                                                  │
│                            This port save is too old to hold a ship.                             │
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
                                                                                                    
                                                                                                    
 1-6 Section  Tab Next Section  p Presets  / Find  u Undo  w Write  ? Help  q Quit                  
```

When such a save is opened, the message line says `Note: this save keeps no ship` until the first key. The Spares
section then shows an empty grid.

### 7.3 Spares

A grid: a row for each kind of component, a column for each tier. Seventeen cells, all in sight, each with its
count and a small bar that is full at 10 (what `m` and the preset Stock Spares give).

```text
 GAME1.SAV │ Hyperspeed │ Original .SAV │ Cluster 1 │ At Broodmaster Home           • 1 Not Written 
  1 Supplies    2 Engine Room   [3 Spares•]  4 Systems    5 Species    6 Expedition        p Presets
┌─[Spares in the Hold]─────────────────────────────────────────────────────────────────────────────┐
│ Tier 1  ■□□                     Tier 2  ■■□                     Tier 3  ■■■                      │
│                                                                                                  │
│ Turbine               10  ████                                                                   │
│                                                                                                  │
│ Normal Burner          4  █▌░░  Maneuverable Burner    0  ░░░░ ►Fast Burner        [ •20] ████   │
│                                                                                                  │
│ Accelerator            1  ▌░░░                                                                   │
│                                                                                                  │
│ Normal Blaster         2  ▌░░░  High Energy Blaster    0  ░░░░                                   │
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
| Tab, border, title, `►`, cursor cell `[ •20]`, key-bar keys | `acc_spares` |
| Column headings `Tier 1 ■□□` … | `tier1`, `tier2`, `tier3` |
| Component names | the cell's tier role |
| Count | `text`, bold; `off` when 0 |
| `•` inside a cell | `changed` |
| Bar | `acc_spares`; the empty part `faint` |
| Summary in the bottom edge | `dim` |

Keys: `← →` move to the next cell of the row and stop at its end. `↑ ↓` move a row; where the row above or below
has no cell in the same column, the cursor goes to the nearest one to the left. `+ -`, `[ ]`, `Enter`, `m` (10)
and `0` change the count.

### 7.4 Systems

Left: every star system on a line each, in the save's order, as the game's own chart has them. Right: the ship's
place and course, then the chosen system: its owner, Surveyed, Visited, and its eleven bodies; or one body's page.
The strip of eleven characters is the system's bodies 1 to 11.

With the keyboard in the box of the system:

```text
 GAME1.SAV │ Hyperspeed │ Original .SAV │ Cluster 1 │ At Broodmaster Home           • 3 Not Written 
  1 Supplies    2 Engine Room    3 Spares   [4 Systems•]  5 Species    6 Expedition      p Presets  
┌─ Systems of Cluster 1 ─────────────────────────────────────┐┌─ The Ship ─────────────────────────┐
│  System                Owner       Ship     S V Bodies     ││ ▲ At     Broodmaster Home          │
│  Home Base             Human                ● ● ···········││•→ Course Fel Colony                │
│  Broodmaster Home      Broodmaster ▲ Here   ○ ● ···········│└────────────────────────────────────┘
│  Broodmaster Colony 1  Broodmaster          ○ ○ ···········│┌─[Fel Colony]───────────────────────┐
│  Broodmaster Colony 2  Broodmaster          ○ ○ ···········││  Owner     Fel                     │
│  Broodmaster Colony 3  Broodmaster          ○ ○ ·O·········││  Ship      → Course Set Here       │
│  Cicisbeo Home         Cicisbeo             ○ ○ ·O·········││                                    │
│  Didinium Base         Didinium             ○ ○ W·W········││ •Surveyed           ● Yes          │
│  Fel Homeworld         Fel                  ○ ○ ···········││  Visited            ● Yes          │
│»•Fel Colony            Fel         → Course ● ● ·O····Mm···││                                    │
│  Lutin Home            Lutin                ○ ○ ···········││  Body Holds         State          │
│  Lutin Colony 1        Lutin                ○ ○ ···········││  1    · Asteroid Belt              │
│  Lutin Colony 2        Lutin                ○ ○ ···········││  2    O Organic     Not Mined      │
│  Stentor Base          Stentor              ○ ○ OWW········││  3    · Terrestrial                │
│  Hot System 1          No One               ○ ○ RRRRO······││  4    · Jovian                     │
│  Hot System 2          No One               ○ ○ R··········││  5    · Jovian                     │
│  Cold System 1         No One               ○ ○ OOW··M·····││  6    · Jovian                     │
│  Cold System 2         No One               ○ ○ WW·········││  7    M Metal       Not Mined      │
│  Cold System 3         No One               ○ ○ WW·········││►•8    m Metal      [Mined]         │
│  Planet 1342           No One               ○ ○ ··◊········││  9    · No Planet                  │
│                                                            ││  10   · No Planet                  │
│                                                            ││  11   · No Planet                  │
│                                                            ││  Bodies 1 to 11     ·O····Mm···    │
└────────────────────────────────────────────────────────────┘└────────────────────────────────────┘
 system.fel-colony.deposit.8 │ Was Not Mined │ Takes Not Mined · Mined                              
                                                                                                    
 ↑↓ Move  ← Systems  Enter Body  Space Mine  a Ship Here  c Course  / Find  u Undo  w Write  q Quit 
```

| Element | Role |
|---|---|
| Tab, focused box's border and title (`[Fel Colony]`), `►`, cursor cell `[Mined]`, key-bar keys | `acc_systems` |
| Other boxes | border `faint`, title `acc_systems` |
| `»` (the list has no keyboard) | `dim`; its row still has the `tint` |
| System names | `text`; `dim` if not surveyed and with no deposit |
| Owner | `text`; `No One` `dim` |
| `▲ Here`, `▲ At` and the name after it | `ship` |
| `→ Course`, `→ Course Set Here` and the name after `→ Course` | `course` |
| `●` / `○` in columns S (Surveyed) and V (Visited) | `good` / `off` |
| Letters `R W O M` in the strip and the Holds column, with the resource's name | the resource roles |
| Letters `r w o m` and the word `Mined` | `mined` |
| `◊` / `♦` | `colony_site` / `colony` |
| What a body with no deposit is (`Terrestrial`, `Jovian`) | `dim`; `No Planet` `faint` |
| `·` in the strip | `faint` |
| `•` in a gutter, and before `→ Course` | `changed` |
| Legend | signs in their roles, words `dim` |

All eleven bodies are rows. A row shows the body's deposit and whether it is mined; a body with no deposit shows
the kind of planet. A `•` marks a body with any value changed. Where the box is too short for all eleven, they
scroll and the bottom border says which are in sight. The legend appears where there is room for it, from a window
of 37 rows.

`Enter` or `→` opens the body's page, which takes the place of the system's box:

```text
 GAME1.SAV │ Hyperspeed │ Original .SAV │ Cluster 1 │ At Broodmaster Home           • 3 Not Written 
  1 Supplies    2 Engine Room    3 Spares   [4 Systems•]  5 Species    6 Expedition      p Presets  
┌─ Systems of Cluster 1 ─────────────────────────────────────┐┌─ The Ship ─────────────────────────┐
│  System                Owner       Ship     S V Bodies     ││ ▲ At     Broodmaster Home          │
│  Home Base             Human                ● ● ···········││•→ Course Fel Colony                │
│  Broodmaster Home      Broodmaster ▲ Here   ○ ● ···········│└────────────────────────────────────┘
│  Broodmaster Colony 1  Broodmaster          ○ ○ ···········│┌─[Fel Colony · Body 8]──────────────┐
│  Broodmaster Colony 2  Broodmaster          ○ ○ ···········││                                    │
│  Broodmaster Colony 3  Broodmaster          ○ ○ ·O·········││  Planet         Terrestrial        │
│  Cicisbeo Home         Cicisbeo             ○ ○ ·O·········││  Temperature    Too Cold           │
│  Didinium Base         Didinium             ○ ○ W·W········││  Atmosphere     None               │
│  Fel Homeworld         Fel                  ○ ○ ···········││► Deposit       [Metal]             │
│»•Fel Colony            Fel         → Course ● ● ·O····Mm···││ •Mining         Mined              │
│  Lutin Home            Lutin                ○ ○ ···········││                                    │
│  Lutin Colony 1        Lutin                ○ ○ ···········││  Only a terrestrial planet has the │
│  Lutin Colony 2        Lutin                ○ ○ ···········││  rest. Removing it removes them.   │
│  Stentor Base          Stentor              ○ ○ OWW········││                                    │
│  Hot System 1          No One               ○ ○ RRRRO······││                                    │
│  Hot System 2          No One               ○ ○ R··········││                                    │
│  Cold System 1         No One               ○ ○ OOW··M·····││                                    │
│  Cold System 2         No One               ○ ○ WW·········││                                    │
│  Cold System 3         No One               ○ ○ WW·········││                                    │
│  Planet 1342           No One               ○ ○ ··◊········││                                    │
│                                                            ││                                    │
│                                                            ││                                    │
│                                                            ││                                    │
└────────────────────────────────────────────────────────────┘└────────────────────────────────────┘
 system.fel-colony.deposit.8.type │ Takes Nothing · Radioactive · Water · Organic · Metal · Colony… 
                                                                                                    
 ↑↓ Move  ← Bodies  +/- Change  Enter Pick  0 Remove  / Find  u Undo  w Write  q Quit               
```

- The five lines are the body's planet, temperature, atmosphere, deposit, and mining (called Colony for a colony
  site).
- A value that cannot be set as things are shows as `-`, and the status line says why when the cursor is on it:
  `Only a terrestrial planet has one`, `Only a terrestrial planet holds a deposit`, `There is no deposit there`.
- Making a planet anything but terrestrial removes its temperature, atmosphere and deposit. One undo brings all of
  them back.
- A new planet or deposit on body 11 is refused: `The chart goes no further than body 10.`
- `0` removes the planet or the deposit.

With the keyboard in the list:

```text
 GAME1.SAV │ Hyperspeed │ Original .SAV │ Cluster 1 │ At Broodmaster Home           • 2 Not Written 
  1 Supplies    2 Engine Room    3 Spares   [4 Systems•]  5 Species    6 Expedition      p Presets  
┌─[Systems of Cluster 1]─────────────────────────────────────┐┌─ The Ship ─────────────────────────┐
│  System                Owner       Ship     S V Bodies     ││ ▲ At     Broodmaster Home          │
│  Home Base             Human                ● ● ···········││•→ Course Fel Colony                │
│  Broodmaster Home      Broodmaster ▲ Here   ○ ● ···········│└────────────────────────────────────┘
│  Broodmaster Colony 1  Broodmaster          ○ ○ ···········│┌─ Fel Colony ───────────────────────┐
│  Broodmaster Colony 2  Broodmaster          ○ ○ ···········││  Owner     Fel                     │
│  Broodmaster Colony 3  Broodmaster          ○ ○ ·O·········││  Ship      → Course Set Here       │
│  Cicisbeo Home         Cicisbeo             ○ ○ ·O·········││                                    │
│  Didinium Base         Didinium             ○ ○ W·W········││ •Surveyed           ● Yes          │
│  Fel Homeworld         Fel                  ○ ○ ···········││  Visited            ● Yes          │
│►•Fel Colony            Fel         → Course ● ● ·O····MM···││                                    │
│  Lutin Home            Lutin                ○ ○ ···········││  Body Holds         State          │
│  Lutin Colony 1        Lutin                ○ ○ ···········││  1    · Asteroid Belt              │
│  Lutin Colony 2        Lutin                ○ ○ ···········││  2    O Organic     Not Mined      │
│  Stentor Base          Stentor              ○ ○ OWW········││  3    · Terrestrial                │
│  Hot System 1          No One               ○ ○ RRRRO······││  4    · Jovian                     │
│  Hot System 2          No One               ○ ○ R··········││  5    · Jovian                     │
│  Cold System 1         No One               ○ ○ OOW··M·····││  6    · Jovian                     │
│  Cold System 2         No One               ○ ○ WW·········││  7    M Metal       Not Mined      │
│  Cold System 3         No One               ○ ○ WW·········││  8    M Metal       Not Mined      │
│  Planet 1342           No One               ○ ○ ··◊········││  9    · No Planet                  │
│                                                            ││  10   · No Planet                  │
│                                                            ││  11   · No Planet                  │
│                                                            ││  Bodies 1 to 11     ·O····MM···    │
└────────────────────────────────────────────────────────────┘└────────────────────────────────────┘
 system.fel-colony.surveyed │ Was No │ Takes No · Yes                                               
                                                                                                    
 ↑↓ Move  → Bodies  Space Surveyed  a Ship Here  c Course  / Find  u Undo  w Write  q Quit          
```

When the section is first opened, the cursor is on the system the ship is at.

- `↑ ↓` move a system at a time, and the right side follows.
- `Space` turns Surveyed on and off for the system.
- `a` puts the ship at this system (the field `at`). `c` sets the course to it (the field `course`). Both can be
  undone and both show `•`. These two keys work wherever the keyboard is.
- `→` or `Enter` gives the keyboard to the box of the system. `←` or `Esc` gives it back. From a body's page they
  go back to the box of the system.
- In that box `↑ ↓` move over Surveyed, Visited and the bodies. `Space`, `+` and `-` change Surveyed or Visited, or
  whether the body's deposit is mined. `Enter` on a body opens its page.
- On a body's page `↑ ↓` move over the five lines; `Space`, `+` and `-` change; `Enter` opens the list of choices.
- Find jumps to a planet, a deposit or a value of one that is there, not to the empty places.
- The list is never filtered or put in another order.

The box `The Ship` is not a place for the cursor. It reports the two fields; `a` and `c` set them.

### 7.5 Species

A table: a species on each row, its status and three cells to change. The species of this cluster come first, under
a rule; the second rule says `Others` in place of `Elsewhere` when the status of some is unknown.

```text
 GAME1.SAV │ Hyperspeed │ Original .SAV │ Cluster 1 │ At Home Base                  • 1 Not Written 
  1 Supplies    2 Engine Room    3 Spares    4 Systems    5 Species•   6 Expedition      p Presets  
┌─ Species ────────────────────────────────────────────────────────────────────────────────────────┐
│  Species        Status     Met     Treaty Standing 1    ·     12    ·    24                      │
│ ── In This Cluster · 6 ───────────────────────────────────────────────────────────────────────── │
│  Broodmaster    Alive      ● Yes   ○ No       15   ███████████████░░░░░░░░░                      │
│  Cicisbeo       Alive      ○ No    ○ No       18   ██████████████████░░░░░░                      │
│  Didinium       Alive      ○ No    ○ No        0   ░░░░░░░░░░░░░░░░░░░░░░░░                      │
│► Fel            Alive      ● Yes   ○ No      •18   ██████████████████░░░░░░                      │
│  Lutin          Alive      ○ No    ○ No        0   ░░░░░░░░░░░░░░░░░░░░░░░░                      │
│  Stentor        Alive      ○ No    ○ No        0   ░░░░░░░░░░░░░░░░░░░░░░░░                      │
│ ── Elsewhere · 23 ────────────────────────────────────────────────────────────────────────────── │
│  Acari          Not Here   ○ No    ○ No        4   ████░░░░░░░░░░░░░░░░░░░░                      │
│  Athdalde       Not Here   ○ No    ○ No        0   ░░░░░░░░░░░░░░░░░░░░░░░░                      │
│  Automata       Not Here   ○ No    ○ No        0   ░░░░░░░░░░░░░░░░░░░░░░░░                      │
│  Balathide      Not Here   ○ No    ○ No        0   ░░░░░░░░░░░░░░░░░░░░░░░░                      │
│  Dacians        Not Here   ○ No    ○ No       16   ████████████████░░░░░░░░                      │
│  Dignee         Not Here   ○ No    ○ No       12   ████████████░░░░░░░░░░░░                      │
│  Halicot        Not Here   ○ No    ○ No        9   █████████░░░░░░░░░░░░░░░                      │
│  Jot            Not Here   ○ No    ○ No        2   ██░░░░░░░░░░░░░░░░░░░░░░                      │
│  Monad          Not Here   ○ No    ○ No        0   ░░░░░░░░░░░░░░░░░░░░░░░░                      │
│  Venge          Not Here   ○ No    ○ No        0   ░░░░░░░░░░░░░░░░░░░░░░░░                      │
│  Vorticella     Not Here   ○ No    ○ No       30   ████████████████████████                      │
│  Blepharisma    Not Here   ○ No    ○ No        0   ░░░░░░░░░░░░░░░░░░░░░░░░                      │
│  Humans         Not Here   ○ No    ○ No        0   ░░░░░░░░░░░░░░░░░░░░░░░░                      │
│  Vitagen        Not Here   ○ No    ○ No        0   ░░░░░░░░░░░░░░░░░░░░░░░░                      │
└─────────────────────────────────────────────────────────────────────────────────── 1–20 of 29 ▼ ─┘
 species.fel.standing │ Was 12 │ 0 to 24 │ Each species judges it differently                       
                                                                                                    
 ↑↓←→ Move  +/- Change  t Trade  Space Yes/No  Enter Type  / Find  u Undo  w Write  q Quit          
```

`t` shows what the species under the cursor sells and buys, in place of the table; `t` or `Esc` brings the table
back. `↑ ↓` still move from species to species. Nothing on this page can be changed.

```text
 GAME1.SAV │ Hyperspeed │ Original .SAV │ Cluster 1 │ At Home Base                  • 1 Not Written 
  1 Supplies    2 Engine Room    3 Spares    4 Systems    5 Species•   6 Expedition      p Presets  
┌─ Trade · Fel · Alive ────────────────────────────────────────────────────────────────────────────┐
│  Item                   Sells  Buys              Item                   Sells  Buys              │
│  Turbine                    2     1              Cody Targeter              ·     3              │
│  Normal Burner              ·     3              Hickock Targeter           ·     1              │
│  Maneuverable Burner        ·     1              Oakley Targeter            ·     1              │
│  Fast Burner                ·     1              Vespucci Navigator         ·     4              │
│  Accelerator                2     1              Magellan Navigator         ·     1              │
│  Normal Blaster             ·     2              Data Casings               ·     1              │
│  High Energy Blaster        ·     1              Fuel                       1     ·              │
│  Normal Secondary           3     1              Radioactive                ·     2              │
│  Neutron Secondary          ·     1              Water                      2     ·              │
│  Radiator                   ·     1              Organic                    ·     3              │
│  Linkage                    ·     2              Metal                      ·     2              │
│  Converter                  3     1                                                              │
│                                                                                                  │
│                                                                                                  │
│                                                                                                  │
│                                                                                                  │
│                                                                                                  │
│                                                                                                  │
│                                                                                                  │
│                                                                                                  │
│                                                                                                  │
│  Standard prices. Some talks offer their own.                                                    │
└──────────────────────────────────────────────────────────────────────────────────────────────────┘
 Trade │ Shown Only │ t Goes Back to the Table                                                      
                                                                                                    
 ↑↓ Another Species  t Table  u Undo  w Write  q Quit                                               
```

A `·` stands where the species does not sell or does not buy the item. Only the items it trades are listed. When the
prices are not known, the page says so and how to see them. From a body of 30 rows (a window of 35) the table and
the trade box are shown together, the box 16 rows at the bottom, and `t` is not needed.

| Element | Role |
|---|---|
| Tab, border, title, `►`, cursor cell `[ •18]`, key-bar keys | `acc_species` |
| Rules and their words (`In This Cluster · 6`) | `faint` line, `dim` words |
| Species names | `text`, bold for those in this cluster |
| `Alive`, `Destroyed`, `Not Here`, `Unknown` | `good`, `bad` bold, `dim`, `warn` |
| `● Yes` / `○ No` | `good` / `off` |
| Standing number and bar | `stand_low`, `stand_mid` (9 to 16), `stand_high` (17 to 24) |
| Empty part of the bar; the scale `1 · 12 · 24` | `faint`; `dim` |
| `•` inside a cell | `changed` |
| `1–20 of 29 ▼` | `dim` |
| Items and prices; `·`; headings and the note | `text`; `faint`; `dim` |

The bar has one cell for each point of standing.

Keys: `↑ ↓` move a species; `← →` move between Met, Treaty and Standing, and the column is kept when moving up and
down. `Space` flips Met or Treaty; on Standing it does nothing. `+ -` change Standing by one and flip the other
two; `[ ]` change Standing by ten. `Enter` types a number, or opens the choice of Yes and No. `m` is Yes, or 12.
`0` is No, or 0. The cursor skips the rules and the status. The list scrolls, and the bottom edge says where it is.

### 7.6 Expedition

A checklist of what leads to the ending. The top box mirrors Supplies and can only be read; the middle boxes have
the fields that belong here; the bottom box says what the game will do, in sentences.

```text
 GAME1.SAV │ Hyperspeed │ Original .SAV │ Cluster 1 │ At Broodmaster Home           • 1 Not Written 
  1 Supplies    2 Engine Room    3 Spares    4 Systems    5 Species   [6 Expedition•]      p Presets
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
┌─[Colonies]───────────────────────────────────────────────────────────────────────────────────────┐
│  Colonies Founded             1   ♦ Planet 1342, Body 3                                          │
│                                                                                                  │
│►•A Colony Has Been Founded   [● Yes]                                                             │
│  Goals Page Has Been Read     ○ No                                                               │
└──────────────────────────────────────────────────────────────────────────────────────────────────┘
┌─ What Happens Next ──────────────────────────────────────────────────────────────────────────────┐
│ The ending is checked after the next mining: mine any deposit.                                   │
│ A mining pod is needed for that. You hold 6.                                                     │
│                                                                                                  │
│ Reaching the ending from these values has not been played through.                               │
└──────────────────────────────────────────────────────────────────────────────────────────────────┘
                                                                                                    
                                                                                                    
                                                                                                    
 colony-flag │ Was No │ Takes No · Yes                                                              
                                                                                                    
 ↑↓ Move  Space Yes/No  Enter Pick or Go There  / Find  u Undo  w Write  ? Help  q Quit             
```

| Element | Role |
|---|---|
| Tab, focused box (`[Colonies]`), `►`, cursor cell, key-bar keys | `acc_expedition` |
| `Goals Met 2 of 4` and its gauge | `warn` until 4 of 4, then `good` |
| Resource rows | as in Supplies, but names and numbers `dim` where the goal is not met |
| `Shown Only: Enter Goes to Supplies` | `dim` |
| `♦ Planet 1342, Body 3` | `colony` |
| `● Yes` / `○ No`, `● 1` / `○ 0` | `good` / `off` |
| Text of `What Happens Next` | `text`; the last line `dim` |

Where the save's cluster has a use for something carried, or the ship holds it, the box `Carried` takes the right
36 columns of the middle row:

```text
┌─ Colonies ───────────────────────────────┐┌─[Carried]────────────────────────┐
│  Colonies Founded             0          ││► Philanthropy Circuit  [● 1]     │
│                                          ││  Trade Permit           ● Yes    │
│  A Colony Has Been Founded    ○ No       ││  Trajans Aboard         ○ No     │
│  Goals Page Has Been Read     ○ No       ││                                  │
└──────────────────────────────────────────┘└──────────────────────────────────┘
```

The rows are `Philanthropy Circuit` (both games, from cluster 2), `Trade Permit` (Hyperspeed, cluster 4) and
`Trajans Aboard` (Hyperspeed, clusters 3 and 4); each is also there in any cluster while it is held. With none,
there is no box and `Colonies` has the whole width. When the `Colonies` box is narrower than 70, the place of the
first colony goes on the line under the count.

Keys: `↑ ↓` visit every row of the top box, then `Colonies`, then `Carried`. `→` goes from `Colonies` to `Carried`
and `←` back. The cursor starts on the first of the fields. The circuit is a number: `+ -` step it, `Enter` types
it, `m` gives 1 and `0` none.

- On a resource row, `Enter` opens Supplies with the cursor on that resource; on `Goals Met`, on the first
  resource.
- On `Colonies Founded`, `Enter` opens Systems on the first colony, or on the first free colony site if there is
  no colony.
- A key that changes a value, pressed on a row that can only be read, says `This line only shows how things
  stand.` on the message line.
- The fields take `Space`, `+ -`, `Enter`, `m` and `0`.

`A Colony Has Been Founded` exists only where the save has that flag, which is a Hyperspeed `.SAV`. Otherwise the
row is absent. The sentences of the bottom box depend on the game. For Hyperspeed: `The ending is checked after
the next mining: mine any deposit.` and `A mining pod is needed for that. You hold N.` For Lightspeed: `The
ending comes on arriving at a colony: travel to one.` The last line is always there.

### 7.7 Presets (`p`)

```text
 GAME1.SAV │ Hyperspeed │ Original .SAV │ Cluster 1 │ At Broodmaster Home           • 3 Not Written 
  1 Supplies•  [2 Engine Room•]  3 Spares    4 Systems    5 Species    6 Expedition        p Presets
┌─ Ship Systems ─────────────────┐┌─[Blaster Turret Bay]───────────────────────────────────────────┐
│ •Thruster Bay                  ││  Slot             Fitted                 Tier   State          │
│  ■■ ■■ ■■ ■■■■           10/10 ││  Blaster 1        Normal Blaster         ■□     Working        │
│                                ││  Blaster 2        Normal Blaster         ■□     Working        │
│  Screen Gen╔═ Presets ═════════════════════════════════════════════════════════════╗t Working    │
│  ■■■ ■■■ ■■║   Preset                      Changes Sections                        ║rking        │
│            ║                                                                       ║rking        │
│»•Blaster Tu║    Full Supplies              1                                       ║rking        │
│  ■■▒■ ■■×■ ║    Best Ship                  2                                       ║maged        │
│            ║    Repair the Ship            2                                       ║rking        │
│  Spindrive ║    Stock Spares               1 3                                     ║pty          │
│  ■■■■■■ ■■■║ ► [Everything for the Ship]   1 2 3                                   ║pty          │
│            ║    Survey Every System        4                                       ║t Working    │
│  Main Gun  ║    Befriend a Species         5                                       ║rking        │
│  ■■ ■ ■ ■ ■║    Near the Ending            1 4 6                                   ║rking        │
│            ║ ───────────────────────────────────────────────────────────────────── ║             │
│  Broken Pan║ Full supplies, best ship and stocked spares.                          ║             │
│            ║ Applied at once and shown; u takes it back.                           ║             │
│  ■■□ Tier 2║                                                                       ║             │
│  ▒▒□ Fitted║ Enter Apply   Esc Back                                                ║             │
│  ×   Damage╚═══════════════════════════════════════════════════════════════════════╝             │
│                                ││                                                                │
│                                ││                                                                │
│                                ││                                                                │
└────────────────────────────────┘└────────────────────────────────────────────── 8 of 13 Working ─┘
 slot.blaster.6 │ Was Linkage │ Takes Damaged · Empty · Linkage                                     
                                                                                                    
 ↑↓ Move  +/- Change  Space Next  Enter Pick  m Best  0 Empty  / Find  u Undo  w Write  q Quit      
```

| Element | Role |
|---|---|
| Double border, title | `popup` |
| `►`, cursor cell | `acc_plain` |
| Digits under `Changes Sections` | each digit in that section's accent |
| Description; the sentence under it | `text`; `dim` |
| Keys in the popup's last line | `acc_plain` bold, labels `dim` |

The list shows names only. The description of the one under the cursor is below the rule. `Enter` applies the
preset; `Esc`, `q` or `p` closes the popup.

`Befriend a Species` then asks which species:

```text
 GAME1.SAV │ Hyperspeed │ Original .SAV │ Cluster 1 │ At Broodmaster Home           • 3 Not Written 
  1 Supplies•   2 Engine R╔═ Befriend a Species: Which Species? ═════════╗edition        p Presets  
┌─ Ship Systems ──────────║ Find: l_                                     ║─────────────────────────┐
│ •Thruster Bay           ║                                              ║   Tier   State          │
│  ■■ ■■ ■■ ■■■■          ║ ► [Fel]            In This Cluster           ║   ■□     Working        │
│                         ║    Lutin           In This Cluster           ║   ■□     Working        │
│  Screen Generators      ║    Athdalde                                  ║   ▒□     Not Working    │
│  ■■■ ■■■ ■■■ ■■ ■       ║    Balathide                                 ║   ■□     Working        │
│                         ║    Halicot                                   ║   ■      Working        │
│»•Blaster Turret Bay     ║    Vorticella                                ║   ■      Working        │
│  ■■▒■ ■■×■ ··▒■ ■       ║    Blepharisma                               ║   ×      Damaged        │
│                         ║    Collectors                                ║   ■      Working        │
│  Spindrive              ║    Rill                                      ║   ·      Empty          │
│  ■■■■■■ ■■■■■■ ■        ║    Zeveult                                   ║   ·      Empty          │
│                         ║    Archzeveult                               ║   ▒      Not Working    │
│  Main Gun               ║                                              ║   ■      Working        │
│  ■■ ■ ■ ■ ■ ■           ║                                              ║   ■■■    Working        │
│                         ║                                              ║                         │
│  Broken Panels          ║                                              ║                         │
│                         ║                                              ║                         │
│  ■■□ Tier 2 of 3, Workin║                                              ║                         │
│  ▒▒□ Fitted, Not Working║                                              ║                         │
│  ×   Damaged    ·  Empty║                                              ║                         │
│                         ║                                              ║                         │
│                         ║                                              ║                         │
│                         ║ 11 of 29                                     ║                         │
└─────────────────────────║                                              ║─────── 8 of 13 Working ─┘
 slot.blaster.6 │ Was Link║ Type to Find   Enter Choose   Esc Back       ║                          
                          ╚══════════════════════════════════════════════╝                          
 ↑↓ Move  +/- Change  Space Next  Enter Pick  m Best  0 Empty  / Find  u Undo  w Write  q Quit      
```

Typing narrows the list to the names that hold what was typed, in any case (here `l`). `Backspace` widens it
again. The species of this cluster come first and are marked.

After a preset is applied, the editor shows what it did:

```text
 GAME1.SAV │ Hyperspeed │ Original .SAV │ Cluster 1 │ At Broodmaster Home           • 6 Not Written 
  1 Supplies•  [2 Engine Room•]  3 Spares    4 Systems    5 Species    6 Expedition•       p Presets
┌─ Ship Systems ─────────────────┐┌─[Blaster Turret Bay]───────────────────────────────────────────┐
│ •Thruster Bay                  ││  Slot             Fitted                 Tier   State          │
│  ■■ ■■ ■■ ■■■■           10/10 ││  Blaster 1        Normal Blaster         ■□     Working        │
│                                ││  Blaster 2        Normal Blaster         ■□     Working        │
│  Screen Generators             ││  Blaster 3        Normal Blaster         ▒□     Not Working    │
│  ■■■ ■■■ ■■■ ■■ ■        12/12 ││  Blaster 4        Normal Blaster         ■□     Working        │
│           ╔═ Near the Ending: Applied ═══════════════════════════════════════════════╗ing        │
│»•Blaster T║ 3 values changed.                                                        ║ing        │
│  ■■▒■ ■■×■║                                                                          ║ged        │
│           ║ 1 Supplies                                                               ║ing        │
│  Spindrive║   Resources in the Hold · Organic                 4   →  5               ║y          │
│  ■■■■■■ ■■║   Resources in the Hold · Metal                   1   →  5               ║y          │
│           ║ 6 Expedition                                                             ║Working    │
│  Main Gun ║   Toward the Ending · A Colony Has Been Founded   No  →  Yes             ║ing        │
│  ■■ ■ ■ ■ ║                                                                          ║ing        │
│           ║ Colony at Planet 1342.                                                   ║           │
│  Broken Pa║ The ending is checked after the next mining: mine any deposit.           ║           │
│           ║                                                                          ║           │
│  ■■□ Tier ║ Enter Keep   u Undo                                                      ║           │
│  ▒▒□ Fitte╚══════════════════════════════════════════════════════════════════════════╝           │
│  ×   Damaged    ·  Empty       ││                                                                │
│                                ││                                                                │
│                                ││                                                                │
│                                ││                                                                │
└────────────────────────────────┘└────────────────────────────────────────────── 8 of 13 Working ─┘
 slot.blaster.6 │ Was Linkage │ Takes Damaged · Empty · Linkage                                     
                                                                                                    
 ↑↓ Move  +/- Change  Space Next  Enter Pick  m Best  0 Empty  / Find  u Undo  w Write  q Quit      
```

The changes are those of this one step, not everything that is unwritten. They are grouped by section, each
section's heading in its accent, the old value `dim`, the new value `changed`. Below them is what the preset has
to say. `u` here undoes the preset and closes the popup; `Enter` keeps it, and the message line then reads `Near
the Ending applied. Press w to write it.` A preset that finds nothing to change says `Nothing needed changing.`

### 7.8 Typing a number (`Enter` on a number)

```text
 GAME1.SAV │ Hyperspeed │ Original .SAV │ Cluster 1 │ At Broodmaster Home           • 3 Not Written 
 [1 Supplies•]  2 Engine Room•   3 Spares    4 Systems    5 Species    6 Expedition        p Presets
┌─[Ship]───────────────────────────────────────────────────────────────────────────────────────────┐
│  Supply              Held  Against What the Base Gives         Note                              │
│  Fuel                 500  ██████████████████████████████      500 is full                       │
│►•Missile Chassis      [10] ██████████████████████████████      The base gives 10                 │
│  Mining Pods            6  ██████████████████████████████ +3   The base gives 3                  │
│  Data Casings          13  ██████████████████████████████ +3                                     │
└──────────────────────────────────────────────────────────────────────────────────────────────────┘
┌─ Resources in the Hold ──────────────────────────────────────────────────────────────────────────┐
│  Resource            Hel╔═ Missile Chassis ════════════════════════════╗                         │
│  Radioactive            ║ 0 to 99.  m gives 10.                        ║                         │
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

The popup's first line is the range and what `m` gives. The remark beside the box is `Now N, was M`, with `was`
only if the value differs from the file. A number or the word `max` is taken. `Backspace` deletes. `Esc`, or
`Enter` with nothing typed, leaves the value as it was. The title is in the section's accent.

A value the field does not take turns the text and the remark to `bad`, and `Enter` does nothing until it is put
right:

```text
 GAME1.SAV │ Hyperspeed │ Original .SAV │ Cluster 1 │ At Broodmaster Home           • 3 Not Written 
 [1 Supplies•]  2 Engine Room•   3 Spares    4 Systems    5 Species    6 Expedition        p Presets
┌─[Ship]───────────────────────────────────────────────────────────────────────────────────────────┐
│  Supply              Held  Against What the Base Gives         Note                              │
│  Fuel                 500  ██████████████████████████████      500 is full                       │
│►•Missile Chassis      [10] ██████████████████████████████      The base gives 10                 │
│  Mining Pods            6  ██████████████████████████████ +3   The base gives 3                  │
│  Data Casings          13  ██████████████████████████████ +3                                     │
└──────────────────────────────────────────────────────────────────────────────────────────────────┘
┌─ Resources in the Hold ──────────────────────────────────────────────────────────────────────────┐
│  Resource            Hel╔═ Missile Chassis ════════════════════════════╗                         │
│  Radioactive            ║ 0 to 99.  m gives 10.                        ║                         │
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

### 7.9 Picking from a list (`Enter` on a choice)

```text
 GAME1.SAV │ Hyperspeed │ Original .SAV │ Cluster 1 │ At Broodmaster Home           • 3 Not Written 
  1 Supplies•  [2 Engine Room•]  3 Spares    4 Systems    5 Species    6 Expedition        p Presets
┌─ Ship Systems ─────────────────┐┌─[Thruster Bay]─────────────────────────────────────────────────┐
│»•Thruster Bay                  ││  Slot             Fitted                 Tier   State          │
│  ■■ ■■ ■■ ■■■■           10/10 ││  Secondary 1      Normal Secondary       ■□     Working        │
│                                ││  Secondary 2      Normal Secondary       ■□     Working        │
│  Screen Generators             ││  Turbine 1        Turbine                ■      Working        │
│  ■■■ ■■■ ■■■ ■■ ■        12/12 ││  Turbine 2        Turbine                ■      Working        │
│                                ││  Converter 1      Converter              ■      Working        │
│ •Blaster Turret Bay            ││  Converter 2      Converter              ■      Working        │
│  ■■▒■ ■■×■ ··▒■ ■       ╔═ Thruster Bay · Burner 1 ════════════════════╗   ■□□    Working        │
│                         ║    Damaged                 ×                 ║   ■□□    Working        │
│  Spindrive              ║    Empty                   ·                 ║   ■□□    Working        │
│  ■■■■■■ ■■■■■■ ■        ║ ► [Normal Burner]          ■□□  Tier 1       ║   ■■□    Working        │
│                         ║    Maneuverable Burner     ■■□  Tier 2       ║                         │
│  Main Gun               ║    Fast Burner             ■■■  Tier 3  Was  ║                         │
│  ■■ ■ ■ ■ ■ ■           ║                                              ║                         │
│                         ║ Type to Find   Enter Choose   Esc Back       ║                         │
│  Broken Panels          ╚══════════════════════════════════════════════╝                         │
│                                ││                                                                │
│  ■■□ Tier 2 of 3, Working      ││                                                                │
│  ▒▒□ Fitted, Not Working       ││                                                                │
│  ×   Damaged    ·  Empty       ││                                                                │
│                                ││                                                                │
│                                ││                                                                │
│                                ││                                                                │
└────────────────────────────────┘└───────────────────────────────────────────── 10 of 10 Working ─┘
 slot.thruster.6 │ Was Fast Burner │ Takes Damaged · Empty · Normal Burner · Maneuverable Burner ·… 
                                                                                                    
 ↑↓ Move  +/- Change  Space Next  Enter Pick  m Best  0 Empty  / Find  u Undo  w Write  q Quit      
```

The cursor starts on the present value. `Was` marks the value in the file when it differs from the present one.
For a slot, tier names are in their tier roles with pips, and Damaged and Empty are in `bad` and `off` with their
signs. A list longer than the screen scrolls, with `▲` and `▼` in the border. Typing narrows the list as in 7.7;
so `q` is a letter here, and `Esc` closes the popup. The same popup serves Yes and No, and deposits.

### 7.10 Find (`/`)

Find marks and jumps. It does not hide rows, so every layout stays as it is.

```text
 GAME1.SAV │ Hyperspeed │ Original .SAV │ Cluster 1 │ At Broodmaster Home           • 3 Not Written 
  1 Supplies•  [2 Engine Room 8•]  3 Spares 1    4 Systems    5 Species    6 Expedition             
┌─ Ship Systems ─────────────────┐┌─[Blaster Turret Bay]───────────────────────────────────────────┐
│ •Thruster Bay                  ││  Slot             Fitted                 Tier   State          │
│  ■■ ■■ ■■ ■■■■           10/10 ││  Blaster 1        Normal Blaster         ■□     Working        │
│                                ││  Blaster 2        Normal Blaster         ■□     Working        │
│  Screen Generators             ││  Blaster 3        Normal Blaster         ▒□     Not Working    │
│  ■■■ ■■■ ■■■ ■■ ■        12/12 ││  Blaster 4        Normal Blaster         ■□     Working        │
│                                ││  Linkage 1        Linkage                ■      Working        │
│»•Blaster Turret Bay            ││  Linkage 2        Linkage                ■      Working        │
│  ■■▒■ ■■×■ ··▒■ ■         8/13 ││►•Linkage 3       [—]                     ×      Damaged        │
│                                ││  Linkage 4        Linkage                ■      Working        │
│  Spindrive                     ││  Radiator 1       —                      ·      Empty          │
│  ■■■■■■ ■■■■■■ ■         13/13 ││  Radiator 2       —                      ·      Empty          │
│                                ││  Radiator 3       Radiator               ▒      Not Working    │
│  Main Gun                      ││  Radiator 4       Radiator               ■      Working        │
│  ■■ ■ ■ ■ ■ ■              7/7 ││  Targeter 1       Oakley Targeter        ■■■    Working        │
│                                ││                                                                │
│  Broken Panels            None ││                                                                │
│                                ││                                                                │
│  ■■□ Tier 2 of 3, Working      ││                                                                │
│  ▒▒□ Fitted, Not Working       ││                                                                │
│  ×   Damaged    ·  Empty       ││                                                                │
│                                ││                                                                │
│                                ││                                                                │
│                                ││                                                                │
└────────────────────────────────┘└────────────────────────────────────────────── 8 of 13 Working ─┘
 slot.blaster.6 │ Was Linkage │ Takes Damaged · Empty · Linkage                                     
 Find: link_    Match 5 of 8 here; 1 in Spares                                                      
 Type to Find  ↑↓ Next and Previous Match  Tab Next Section With a Match  Enter Keep  Esc Clear     
```

- The message line becomes the prompt. As each letter is typed the cursor goes to the first match at or after
  the place where the search began. The label of every row that matches is drawn in `match`; rows that do not
  match are drawn `dim`.
- A row matches if the typed text is part of its group, label or present value, compared as keys are (6.4). So
  `link` finds the Linkage slots and the Linkage spare, and `fel` finds a species and two systems.
- While a find is active, each tab with matches shows their number after its name (from 100 columns; the message
  line has the numbers at any width). `Tab` goes to the next section that has a match. `↑ ↓` go to the previous
  and next match.
- `Enter` keeps the find and gives the keys back. `n` and `N` then go to the next and previous match, going
  round, and the message line shows `Find: link   Match 6 of 8 here; 1 in Spares`. Opening another section keeps
  the find. `Esc` clears it.
- `Esc` while typing clears the find and puts the cursor back where the search began.
- If nothing matches anywhere, the prompt turns `bad` and the line says `Nothing matches.`

### 7.11 Writing (`w`)

```text
 GAME1.SAV │ Hyperspeed │ Original .SAV │ Cluster 1 │ At Broodmaster Home           • 3 Not Written 
  1 Supplies•  [2 Engine Room•]  3 Spares    4 Systems    5 Species    6 Expedition        p Presets
┌─ Ship Systems ─────────────────┐┌─[Blaster Turret Bay]───────────────────────────────────────────┐
│ •Thruster Bay                  ││  Slot             Fitted                 Tier   State          │
│  ■■ ■■ ■■ ■■■■           10/10 ││  Blaster 1        Normal Blaster         ■□     Working        │
│                                ││  Blaster 2        Normal Blaster         ■□     Working        │
│  Screen Generators             ││  Blaster 3        Normal Blaster         ▒□     Not Working    │
│  ■■■ ■■■ ■■■ ■■ ■        12/12 ││  Blaster 4        Normal Blaster         ■□     Working        │
│         ╔═ Write GAME1.SAV? ═══════════════════════════════════════════════════════════╗g        │
│»•Blaster║ 3 values will change. Every other byte of the file stays as it is.           ║g        │
│  ■■▒■ ■■║                                                                              ║d        │
│         ║ 1 Supplies                                                                   ║g        │
│  Spindri║   Ship · Missile Chassis           2            →  10                        ║         │
│  ■■■■■■ ║ 2 Engine Room                                                                ║         │
│         ║   Thruster Bay · Burner 1          Fast Burner  →  Normal Burner             ║rking    │
│  Main Gu║   Blaster Turret Bay · Linkage 3   Linkage      →  Damaged                   ║g        │
│  ■■ ■ ■ ║                                                                              ║g        │
│         ║ The old file is kept beside it as GAME1.SAV.ss-edit-TIME.bak.                ║         │
│  Broken ║ Load it in the game before the game saves over it.                           ║         │
│         ║                                                                              ║         │
│  ■■□ Tie║ w Write   Esc Hold Back                                                      ║         │
│  ▒▒□ Fit╚══════════════════════════════════════════════════════════════════════════════╝         │
│  ×   Damaged    ·  Empty       ││                                                                │
│                                ││                                                                │
│                                ││                                                                │
│                                ││                                                                │
└────────────────────────────────┘└────────────────────────────────────────────── 8 of 13 Working ─┘
 slot.blaster.6 │ Was Linkage │ Takes Damaged · Empty · Linkage                                     
                                                                                                    
 ↑↓ Move  +/- Change  Space Next  Enter Pick  m Best  0 Empty  / Find  u Undo  w Write  q Quit      
```

Every change not yet written is listed, grouped by section in the order of the sections, the heading in the
section's accent, the old value `dim`, the new value `changed`. A long list scrolls with `↑ ↓`. `w` or `Enter`
writes. `Esc`, `q` or `n` holds back, and the message line says `Not written.` With nothing changed, `w` only says
`Nothing has changed.`

After a write the message reads, in `good`: `Written. Load it in the game before the game saves over it. Old
file: GAME1.SAV.ss-edit-20261127-104336.bak`. The header returns to `No Changes` and every `•` goes.

If the file changed on disk after it was opened:

```text
 GAME1.SAV │ Hyperspeed │ Original .SAV │ Cluster 1 │ At Broodmaster Home           • 3 Not Written 
  1 Supplies•  [2 Engine Room•]  3 Spares    4 Systems    5 Species    6 Expedition        p Presets
┌─ Ship Systems ─────────────────┐┌─[Blaster Turret Bay]───────────────────────────────────────────┐
│ •Thruster Bay                  ││  Slot             Fitted                 Tier   State          │
│  ■■ ■■ ■■ ■■■■           10/10 ││  Blaster 1        Normal Blaster         ■□     Working        │
│                                ││  Blaster 2        Normal Blaster         ■□     Working        │
│  Screen Generators             ││  Blaster 3        Normal Blaster         ▒□     Not Working    │
│  ■■■ ■■■ ■■■ ■■ ■        12/12 ││  Blaster 4        Normal Blaster         ■□     Working        │
│                                ││  Linkage 1        Linkage                ■      Working        │
│»•Blaster Turret Bay            ││  Linkage 2        Linkage                ■      Working        │
│  ■■▒■ ■■×■ ··▒■╔═ The File Has Changed ═════════════════════════════════════════╗ Damaged        │
│                ║ GAME1.SAV changed on disk after it was opened here.            ║ Working        │
│  Spindrive     ║ A running game may have saved over it.                         ║ Empty          │
│  ■■■■■■ ■■■■■■ ║                                                                ║ Empty          │
│                ║ Overwriting puts your version in its place: the file as it was ║ Not Working    │
│  Main Gun      ║ when you opened it, with your changes. What was written since  ║ Working        │
│  ■■ ■ ■ ■ ■ ■  ║ is kept only in the .bak copy.                                 ║ Working        │
│                ║                                                                ║                │
│  Broken Panels ║ y Overwrite Anyway   n Hold Back (Esc)                         ║                │
│                ╚════════════════════════════════════════════════════════════════╝                │
│  ■■□ Tier 2 of 3, Working      ││                                                                │
│  ▒▒□ Fitted, Not Working       ││                                                                │
│  ×   Damaged    ·  Empty       ││                                                                │
│                                ││                                                                │
│                                ││                                                                │
│                                ││                                                                │
└────────────────────────────────┘└────────────────────────────────────────────── 8 of 13 Working ─┘
 slot.blaster.6 │ Was Linkage │ Takes Damaged · Empty · Linkage                                     
                                                                                                    
 ↑↓ Move  +/- Change  Space Next  Enter Pick  m Best  0 Empty  / Find  u Undo  w Write  q Quit      
```

`y` overwrites. Any other key holds back, and the message line says `Not written. Quit and open it again to edit
what is there now.` The title is in `warn`.

### 7.12 Quitting with changes (`q`)

```text
 GAME1.SAV │ Hyperspeed │ Original .SAV │ Cluster 1 │ At Broodmaster Home           • 3 Not Written 
  1 Supplies•  [2 Engine Room•]  3 Spares    4 Systems    5 Species    6 Expedition        p Presets
┌─ Ship Systems ─────────────────┐┌─[Blaster Turret Bay]───────────────────────────────────────────┐
│ •Thruster Bay                  ││  Slot             Fitted                 Tier   State          │
│  ■■ ■■ ■■ ■■■■           10/10 ││  Blaster 1        Normal Blaster         ■□     Working        │
│                                ││  Blaster 2        Normal Blaster         ■□     Working        │
│  Screen Generators             ││  Blaster 3        Normal Blaster         ▒□     Not Working    │
│  ■■■ ■■■ ■■■ ■■ ■        12/12 ││  Blaster 4        Normal Blaster         ■□     Working        │
│                                ││  Linkage 1        Linkage                ■      Working        │
│»•Blaster Turret Bay            ││  Linkage 2        Linkage                ■      Working        │
│  ■■▒■ ■■×■ ··▒■ ■         8/13 ││►•Linkage 3       [—]                     ×      Damaged        │
│                                ││  Linkage 4        Linkage                ■      Working        │
│  Spindrive                 ╔═ Leave Without Writing? ═══════════════╗      ·      Empty          │
│  ■■■■■■ ■■■■■■ ■         13║ 3 changes have not been written.       ║      ·      Empty          │
│                            ║                                        ║      ▒      Not Working    │
│  Main Gun                  ║                                        ║      ■      Working        │
│  ■■ ■ ■ ■ ■ ■              ║ y Leave   n Stay (Esc)   w Write First ║      ■■■    Working        │
│                            ╚════════════════════════════════════════╝                            │
│  Broken Panels            None ││                                                                │
│                                ││                                                                │
│  ■■□ Tier 2 of 3, Working      ││                                                                │
│  ▒▒□ Fitted, Not Working       ││                                                                │
│  ×   Damaged    ·  Empty       ││                                                                │
│                                ││                                                                │
│                                ││                                                                │
│                                ││                                                                │
└────────────────────────────────┘└────────────────────────────────────────────── 8 of 13 Working ─┘
 slot.blaster.6 │ Was Linkage │ Takes Damaged · Empty · Linkage                                     
                                                                                                    
 ↑↓ Move  +/- Change  Space Next  Enter Pick  m Best  0 Empty  / Find  u Undo  w Write  q Quit      
```

`y` leaves. `w` opens the write popup and leaves after the file is written. Any other key stays. With no changes,
`q` leaves at once.

`o` asks the same under the title `Open Another Without Writing?`, with `y Open Another`, and goes to the list of
saved games (7.14) in place of leaving.

### 7.13 Help (`?`)

```text
 GAME1.SAV │ Hyperspeed │ Original .SAV │ Cluster 1 │ At Broodmaster Home           • 3 Not Written 
  1 Supplies╔═ Keys and Signs ═════════════════════════════════════════════════════════╗ p Presets  
┌─ Ship Syst║ Move                                                                     ║───────────┐
│ •Thruster ║   ↑ ↓ ← →   k j h l   Move; between cells and panes                      ║e          │
│  ■■ ■■ ■■ ║   PgUp PgDn           A page; a group                                    ║ing        │
│           ║   Home End   g G      First, last                                        ║ing        │
│  Screen Ge║   1 to 6              A section                                          ║Working    │
│  ■■■ ■■■ ■║   Tab  Shift-Tab      Next, previous section                             ║ing        │
│           ║   /  then n N         Find, next, back                                   ║ing        │
│»•Blaster T║                                                                          ║ing        │
│  ■■▒■ ■■×■║ Change                                                                   ║ged        │
│           ║   + -   (= _)         One step up or down                                ║ing        │
│  Spindrive║   [ ]                 Ten up or down                                     ║y          │
│  ■■■■■■ ■■║   Space               Yes/No; the next choice                            ║y          │
│           ║   Enter               Type a number; pick from a list                    ║Working    │
│  Main Gun ║   m                   The most the game gives; the best                  ║ing        │
│  ■■ ■ ■ ■ ║   0                   Zero, empty, no                                    ║ing        │
│           ║   r                   Back to what the file holds                        ║           │
│  Broken Pa║   a  c                Systems: ship here, course here                    ║           │
│           ║   t                   Species: what it trades                            ║           │
│  ■■□ Tier ║                                                                          ║           │
│  ▒▒□ Fitte║ File                                                                     ║           │
│  ×   Damag║   w                   Write (shows the changes first)                    ║           │
│           ║   R                   Read the file again from disk                      ║           │
│           ║   o                   Open another saved game                            ║           │
│           ║   u   U               Undo, redo                                         ║           │
│           ║   p                   Presets                                            ║           │
└───────────║   q                   Quit                                               ║3 Working ─┘
 slot.blaste║ Up/Down Scroll   Esc Close                                               ║            
            ╚═══════════════════════════════════════════════════════════════════════▼══╝            
 ↑↓ Move  +/- Change  Space Next  Enter Pick  m Best  0 Empty  / Find  u Undo  w Write  q Quit      
```

The list goes on with the signs, each in its own role, so the popup is also the legend of the colours. `↑ ↓`,
`PgUp` and `PgDn` scroll it; any other key closes it.

### 7.14 Choosing a saved game (no file named, or `o`)

```text
 ss-edit │ Choose a Saved Game                                                4 Found, Newest First 
                                                                                                    
┌─[Saved Games]────────────────────────────────────────────────────────────────────────────────────┐
│  File            Game        Format         Ship Is At               Last Written Folder         │
│►[GAME1.SAV]      Hyperspeed  Original .SAV  Broodmaster Home         Today 08:43  …es/hyperspeed │
│  slot2.json      Hyperspeed  Port Save      Broodmaster Colony 1     Today 05:43  …are/starspeed │
│  GAME3.SAV       Lightspeed  Original .SAV  Home Base                Yesterday    …es/lightspeed │
│  slot1.json      Lightspeed  Port Save      Broodmaster Colony 1     2026-11-20   …are/starspeed │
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
 ~/saves/hyperspeed/GAME1.SAV                                                                       
 Choose the folder of saved games with --saves DIR.                                                 
 ↑↓ Move   Enter Open   / Find   q Quit                                                             
```

| Element | Role |
|---|---|
| Border, title, `►`, cursor cell | `acc_plain` |
| `Lightspeed` / `Hyperspeed` | `game_ls` / `game_hs` |
| Format, Last Written, Folder | `dim` |
| Ship Is At | `text` |

Newest first. The Folder column keeps the end of a long path, with `…` at the front, and writes the home folder
as `~`. The line under the box gives the whole path. Last Written is `Today HH:MM`, `Yesterday`, or the date as
`YYYY-MM-DD`. Below 100 columns the Format column is left out.

`↑ ↓` move and `Enter` opens. `/` narrows the list by file name, game or place as you type; `Esc` then clears
what was typed. `q` or `Esc` leaves. With no saved game found the program ends at once, with `no saved games
found; name one on the command line, or give --saves DIR`.

Reached with `o`, the list is looked for again and also takes in the folder of the file that is open. The key bar
says `q Back`: `q` or `Esc` returns to that file as it was left, changes, cursor and undo included. `Enter` opens
the chosen file afresh in its place. A file that cannot be read leaves the first one open, with the reason on the
message line.

### 7.15 Messages

All of these are on the message line.

| When | Text | Role |
|---|---|---|
| A save with something odd is opened | `Note: ` and the first thing found | `warn` |
| The game files were not found | `Game files not found, so names are generic. Set STARSPEED_DATA_LS / _HS or use --data.` | `warn` |
| A key that changes a value, on a row that can only be read | `This line only shows how things stand.` | `text` |
| `u` with nothing to undo; `U` with nothing to redo | `Nothing to undo.` / `Nothing to redo.` | `text` |
| After undo or redo of one field | `Undone: Thruster Bay · Burner 1 is Fast Burner again.` / `Redone: Thruster Bay · Burner 1 is Normal Burner.` | `text` |
| After undo or redo of several | `Undone: 12 values.` | `text` |
| After a preset | `Best Ship applied. Press w to write it.` | `text` |
| `n` or `N` with a find kept | `Find: link   Match 6 of 8 here; 1 in Spares` | `text` |
| `Enter` on Colonies Founded in a cluster with no colony site | `No system of this cluster has a colony site.` | `text` |
| `w` with nothing changed | `Nothing has changed.` | `text` |
| Holding back in the write popup | `Not written.` | `text` |
| After a write | as in 7.11 | `good` |
| Holding back when the file has changed on disk | as in 7.11 | `warn` |
| A write that failed | the error's own words | `bad` |

---

## 8. Sizes

### 8.1 80 × 24

The smallest size at which the editor works. The body is 19 rows.

- **Header:** the file, the game, `At …` and the change count. The format and the cluster are left out.
- **Tab row:** no gaps between tabs and no `p Presets` (the key still works).
- **Key bar:** the same pairs, dropped from the end as section 3 describes.
- **Supplies:** gauges 20 wide; a heading or note too long is cut with `…`.
- **Engine Room:** the left box is 26 wide and has no legend (it is in the help); the columns of the right box
  are narrower.
- **Spares:** cells of 26 with no bars, and no blank lines between rows.
- **Systems:** the left box is 43 wide with no Owner column and only the sign in the Ship column; no legend; eight
  bodies in sight at a time; the list scrolls.
- **Species:** unchanged; `t` shows the trade page.
- **Expedition:** gauges 20 wide; the three boxes are 8, 6 and 5 rows.
- **Popups:** never wider or taller than the screen less 2; their lists scroll.

```text
 GAME1.SAV │ Hyperspeed │ At Broodmaster Home                   • 3 Not Written 
  1 Supplies• [2 Engine Room•] 3 Spares   4 Systems   5 Species   6 Expedition  
┌─ Ship Systems ─────────┐┌─[Blaster Turret Bay]───────────────────────────────┐
│ •Thruster Bay          ││  Slot          Fitted              Tier State      │
│  ■■ ■■ ■■ ■■■■    10/10││  Blaster 1     Normal Blaster      ■□   Working    │
│                        ││  Blaster 2     Normal Blaster      ■□   Working    │
│  Screen Generators     ││  Blaster 3     Normal Blaster      ▒□   Not Working│
│  ■■■ ■■■ ■■■ ■■ ■ 12/12││  Blaster 4     Normal Blaster      ■□   Working    │
│                        ││  Linkage 1     Linkage             ■    Working    │
│»•Blaster Turret Bay    ││  Linkage 2     Linkage             ■    Working    │
│  ■■▒■ ■■×■ ··▒■ ■  8/13││►•Linkage 3    [—]                  ×    Damaged    │
│                        ││  Linkage 4     Linkage             ■    Working    │
│  Spindrive             ││  Radiator 1    —                   ·    Empty      │
│  ■■■■■■ ■■■■■■ ■  13/13││  Radiator 2    —                   ·    Empty      │
│                        ││  Radiator 3    Radiator            ▒    Not Working│
│  Main Gun              ││  Radiator 4    Radiator            ■    Working    │
│  ■■ ■ ■ ■ ■ ■       7/7││  Targeter 1    Oakley Targeter     ■■■  Working    │
│                        ││                                                    │
│  Broken Panels     None││                                                    │
│                        ││                                                    │
└────────────────────────┘└────────────────────────────────── 8 of 13 Working ─┘
 slot.blaster.6 │ Was Linkage │ Takes Damaged · Empty · Linkage                 
                                                                                
 ↑↓ Move  +/- Change  Space Next  Enter Pick  m Best  0 Empty  w Write  q Quit  
```

```text
 GAME1.SAV │ Hyperspeed │ At Broodmaster Home                   • 3 Not Written 
  1 Supplies   2 Engine Room   3 Spares  [4 Systems•] 5 Species   6 Expedition  
┌─ Systems of Cluster 1 ──────────────────┐┌─ The Ship ────────────────────────┐
│  System                  S V Bodies     ││ ▲ At     Broodmaster Home         │
│  Home Base               ● ● ···········││•→ Course Fel Colony               │
│  Broodmaster Home      ▲ ○ ● ···········│└───────────────────────────────────┘
│  Broodmaster Colony 1    ○ ○ ···········│┌─[Fel Colony]──────────────────────┐
│  Broodmaster Colony 2    ○ ○ ···········││  Owner     Fel                    │
│  Broodmaster Colony 3    ○ ○ ·O·········││  Ship      → Course Set Here      │
│  Cicisbeo Home           ○ ○ ·O·········││ •Surveyed           ● Yes         │
│  Didinium Base           ○ ○ W·W········││  Visited            ● Yes         │
│  Fel Homeworld           ○ ○ ···········││  #    Holds         State         │
│»•Fel Colony            → ● ● ·O····Mm···││  1    · Asteroid Belt             │
│  Lutin Home              ○ ○ ···········││  2    O Organic     Not Mined     │
│  Lutin Colony 1          ○ ○ ···········││  3    · Terrestrial               │
│  Lutin Colony 2          ○ ○ ···········││  4    · Jovian                    │
│  Stentor Base            ○ ○ OWW········││  5    · Jovian                    │
│  Hot System 1            ○ ○ RRRRO······││  6    · Jovian                    │
│  Hot System 2            ○ ○ R··········││  7    M Metal       Not Mined     │
│  Cold System 1           ○ ○ OOW··M·····││►•8    m Metal      [Mined]        │
└────────────────────────── 1–16 of 19 ▼ ─┘└───────────────────── 1–8 of 11 ▼ ─┘
 system.fel-colony.deposit.8 │ Was Not Mined │ Takes Not Mined · Mined          
                                                                                
 ↑↓ Move  ← Systems  Enter Body  Space Mine  a Ship Here  w Write  q Quit       
```

```text
 GAME1.SAV │ Hyperspeed │ At Broodmaster Home                   • 1 Not Written 
  1 Supplies   2 Engine Room  [3 Spares•] 4 Systems   5 Species   6 Expedition  
┌─[Spares in the Hold]─────────────────────────────────────────────────────────┐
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
                                                                                
 ↑↓←→ Move  +/- Change  [ ] By Ten  Enter Type  m Most  0 Zero  w Write  q Quit 
```

```text
 GAME1.SAV │ Hyperspeed │ At Broodmaster Home                   • 3 Not Written 
 [1 Supplies•] 2 Engine Room•  3 Spares   4 Systems   5 Species   6 Expedition  
┌─[Ship]───────────────────────────────────────────────────────────────────────┐
│  Supply              Held  Against What the Base Gi… Note                    │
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
                                                                                
                                                                                
                                                                                
                                                                                
                                                                                
 missiles │ Was 2 │ 0 to 99 │ Missiles, kamikazes and fighters; the base gives… 
                                                                                
 ↑↓ Move  +/- Change  [ ] By Ten  Enter Type  m Most  0 Zero  w Write  q Quit   
```

The same Engine Room at 80 × 24 in ASCII, as on a terminal without UTF-8, and what `--ascii` gives:

```text
 GAME1.SAV | Hyperspeed | At Broodmaster Home                   * 3 Not Written 
  1 Supplies* [2 Engine Room*] 3 Spares   4 Systems   5 Species   6 Expedition  
+- Ship Systems ---------++-[Blaster Turret Bay]-------------------------------+
| *Thruster Bay          ||  Slot          Fitted              Tier State      |
|  ## ## ## ####    10/10||  Blaster 1     Normal Blaster      #-   Working    |
|                        ||  Blaster 2     Normal Blaster      #-   Working    |
|  Screen Generators     ||  Blaster 3     Normal Blaster      %-   Not Working|
|  ### ### ### ## # 12/12||  Blaster 4     Normal Blaster      #-   Working    |
|                        ||  Linkage 1     Linkage             #    Working    |
|-*Blaster Turret Bay    ||  Linkage 2     Linkage             #    Working    |
|  ##%# ##x# ..%# #  8/13||>*Linkage 3    [-]                  x    Damaged    |
|                        ||  Linkage 4     Linkage             #    Working    |
|  Spindrive             ||  Radiator 1    -                   .    Empty      |
|  ###### ###### #  13/13||  Radiator 2    -                   .    Empty      |
|                        ||  Radiator 3    Radiator            %    Not Working|
|  Main Gun              ||  Radiator 4    Radiator            #    Working    |
|  ## # # # # #       7/7||  Targeter 1    Oakley Targeter     ###  Working    |
|                        ||                                                    |
|  Broken Panels     None||                                                    |
|                        ||                                                    |
+------------------------++---------------------------------- 8 of 13 Working -+
 slot.blaster.6 | Was Linkage | Takes Damaged . Empty . Linkage                 
                                                                                
 ^v Move  +/- Change  Space Next  Enter Pick  m Best  0 Empty  w Write  q Quit  
```

### 8.2 Smaller than 80 × 24

The editor does not try to lay itself out. It shows this instead:

```text
                                                              
                                                              
                                                              
                                                              
             The window is too small for ss-edit.             
                                                              
                 Needs 80 x 24.  Now 62 x 14.                 
                                                              
          Make it larger to go on. Nothing is lost:           
             3 changes are held, not yet written.             
                                                              
                            q Quit                            
                                                              
                                                              
```

Nothing is lost: the save, the undo history, the section and the cursor are kept, and the screen comes back when
the window is 80 × 24 or more. An open popup is kept too. Only `q` works. If there are changes it asks on one
line, `Changes not written. Leave? y/n`; `y` leaves and any other key goes back to the notice. The list of saved
games shows the same notice.

### 8.3 Larger than 100 × 30

The layout follows the size. The body is never wider than 140 columns; beyond that it stays at the left, and the
header bar still spans the window.

| Section | With more width | With more height |
|---|---|---|
| Supplies | The gauge is 40 wide from 120 columns; the note column takes the rest | Nothing |
| Engine Room | The right box widens; from 124 columns it has a Note column that says why a slot is not working | The legend under the board from 28 rows |
| Spares | From 112 columns the cells are 36 wide with a bar of 8 | A blank line between rows from 28 rows |
| Systems | The list widens up to 72 columns (at 110); beyond that the right side takes the rest | More systems in sight; the legend when the system's box has room for it |
| Species | Nothing | More species in sight; from 35 rows the trade box below the table |
| Expedition | Gauges are 40 wide from 120 columns | The top and bottom boxes are a row or two taller from 28 rows |

Between 80 and 99 columns the 80-column layouts are used. The step to the 100-column layouts happens at exactly
100.

### 8.4 Resizing

- A resize makes the editor draw again, and nothing else. The layout is worked out from the window's size on
  every draw, each list is scrolled so that the cursor stays in sight, and popups centre themselves again.
- A popup is drawn over a fresh drawing of the screen beneath it, so the screen behind a popup is right after a
  resize.
- Text being typed (a number, a find, a filter) is kept across a resize.
- `Ctrl-L` draws the screen again from nothing, for a terminal that something else has written on.

---

## 9. Keys

"Value keys" act on the cell under the cursor.

| Key | Does |
|---|---|
| `↑ ↓` | Move |
| `← →` | Move: between cells (Spares, Species) or panes (Engine Room, Systems); nothing elsewhere |
| `PgUp PgDn` | A page; in Engine Room, the previous or next ship system |
| `Home End` | First, last |
| `k j h l`, `g G` | The same as the arrows, Home and End |
| `1` to `6` | Open a section |
| `Tab`, `Shift-Tab` | Next, previous section |
| `+` or `=`, `-` or `_` | A number up or down by one; the next or previous choice; Yes and No flipped |
| `[` `]` | A number down or up by ten |
| `Space` | Flip Yes and No; step a choice forward, going round; in the Systems list, flip Surveyed |
| `Enter` | Type a number, or pick from a list; on an index row, go into the pane; on a row of Expedition that can only be read, go to where it can be changed |
| `m` | The most the game gives, or the best choice |
| `0` | Zero, Empty, No; No Planet or Nothing for a body; Not Mined or No Colony |
| `r` | Put this value back to what the file holds |
| `a` `c` | Systems: ship here, course here |
| `t` | Species: the trade page, or the table again |
| `/` | Find (7.10) |
| `n` `N` | Next, previous match |
| `Esc` | Clear the find; leave a body's page or a system's box; close a popup |
| `p` | Presets |
| `u` | Undo |
| `U` | Redo |
| `w` | Write (shows the changes first) |
| `R` | Read the file again from disk (asks first if there are changes). The cursor stays on its line; undo is emptied |
| `o` | Open another saved game from the list (asks first if there are changes) |
| `?` | Help |
| `q` | Quit (asks if there are changes). In a popup that filters as you type, `q` is a letter and `Esc` closes |
| `Ctrl-L` | Draw the screen again |

A number stepped with `+ -` or `[ ]` stops at the ends of its range.

Why the arrows do not change values:

1. Three of the six layouts have two dimensions. `← →` must move there, and a key that moves in one section and
   edits in the next would be a trap.
2. In an editor of saved games, a key used for looking around should not be able to alter anything.
3. Nothing is lost: `+` and `-` do the job, and `Space` covers the commonest case.

Undo and redo:

- Every change (a value key, `r`, `a`, `c`, a preset) is one step. The last 200 steps are kept.
- `u` takes the last step back and `U` makes it again. A new change empties what `U` could bring back.
- After either, the cursor goes to the field that changed (the first, if several), opening its section.
- Writing the file does not empty the history, so a step written to the file can still be taken back and
  written again.

Each section remembers where its cursor was for as long as the editor runs.

---

## 10. How the screens are built

```text
src/text.h, text.cpp        proper case; UTF-8 to code points
src/model.h, model.cpp      the fields of a save, the presets, the checks (design.md §5)
src/tui.h, tui.cpp          opens the terminal, then runs the list of saved games and the editor
src/ui/surface.h, .cpp      a grid of cells and the shapes drawn on it: text, boxes, popups, gauges
src/ui/theme.h, .cpp        the roles of section 4 and the signs of section 5, with their ASCII forms
src/ui/terminal.h, .cpp     ncurses: starts and stops it, finds the modes, puts a grid on the screen, reads a key
src/ui/view.h, view.cpp     what a section's screen must do, and what the screens share
src/ui/view_*.cpp           the six sections
src/ui/popups.h, .cpp       a message with keys, a list to pick from, a number to type, the presets
src/ui/picker.h, .cpp       the list of saved games
src/ui/editor.h, .cpp       the frame, the keys every section shares, undo, find, writing
```

- Every screen is drawn into a `surface`, a grid of cells. A cell holds a character, a role, and whether it is
  bold, in reverse or on a tinted background. Nothing in a screen names a colour.
- `terminal.cpp` is the only file that uses ncurses. It holds the table that turns a role into a colour for each
  mode, and writes the grid to the terminal with wide-character calls. The line-drawing characters are written as
  themselves, not through the terminal's alternate character set.
- Because of this the screens are tested with no terminal: `tests/ui_test.cpp` draws them at several sizes,
  reads the cells back and presses keys (`design.md` §9).
- A section's screen finds its fields by their kind and by what they are about (the ship system and slot, the
  component and tier, the star and body, the species), never by reading a key or a label.
- The editor handles the keys every section shares. Any other key goes first to the section's screen, and then,
  if the screen does not use it, to the field under the cursor as a value key.

---

## 11. Choices and things left out

- **No mouse.** Turning on mouse reporting takes away the terminal's own selection of text, and people copy keys
  and values out of this program. Every action is one or two keys already.
- **No layout below 80 × 24** (8.2). A third layout for each section would be a great deal more to keep right,
  for a size nobody plays at.
- **No file of themes and no colours of your own.** There are two built-in palettes and the terminal's own 8.
- **Find does not filter** (7.10).
- **Tabs across the top instead of a list at the left.** It gives the body 18 more columns, which the grid and
  the layouts with two panes need at 80 columns.
- **Double-line borders only for popups.** A popup then stands off the screen beneath it in any colour mode.
- **The interface does not decide what can be edited.** It shows the fields the model has, and the limits in the
  README apply to it as they do to the command line.
