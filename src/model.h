#pragma once
// What a player would want to change, as a list of fields with names; the presets; and finding saves and names.
#include "save.h"
#include "text.h"

#include <functional>
#include <map>
#include <optional>

namespace ss_edit {

/// What else is read from the game files: tables of the program that no saved game holds whole.
struct game_tables {
    /// Which species live in which cluster: a byte for each cluster, for each species from species 2. Empty if not read.
    std::vector<std::uint8_t> presence;
    /// What each species sells and buys in a new game, from species 2. Empty if not read.
    std::vector<price_row> prices;
};

/// The names of things, read from the player's own game files where they can be found.
struct names {
    std::vector<std::string> items;  ///< 17 components, data casings, fuel, 4 resources
    std::vector<std::string> species_list; ///< from number 2
    bool from_game = false;
    std::string source;              ///< the folder or file they came from
    game_tables tables;              ///< from the game files, wherever the names came from
    std::string species_name(int number) const;
    /// The component of a spare row and column.
    std::string item(int row, int column) const;
    static names fallback(bool hyperspeed);
    /// The names of the first of `dirs` that holds the game wanted, else the fallback.
    static names load(bool hyperspeed, const std::vector<std::filesystem::path>& dirs);
    /// The names the saved game gives, otherwise those of `other` (a save of the same game), otherwise those `load`
    /// finds. The tables come from `dirs` in every case.
    static names of(const save_file& save, const std::vector<std::filesystem::path>& dirs,
                    const save_file* other = nullptr);
};

/// The folders given, then those the environment names (STARSPEED_DATA_LS, STARSPEED_DATA_HS, STARSPEED_DATA).
std::vector<std::filesystem::path> data_dirs(const std::vector<std::filesystem::path>& given);

struct choice {
    int value;
    std::string name;
};

enum class field_kind { number, yes_no, choice, slot, deposit, place, status };
/// What of a body a field of a system is.
enum class body_part { planet, temperature, atmosphere, deposit, mining };
constexpr int body_parts = 5;
enum class slot_state { empty, damaged, working, not_working };

/// What a field is about, for the screens that lay fields out. -1 (0 for tiers) where it does not apply.
struct field_place {
    int ship_system = -1; ///< engine room: 0..4
    int slot = -1;        ///< engine room: the slot within it
    int component = -1;   ///< slots and spares: the kind of component, 0..9
    int tier = 0;         ///< spares: 1..3
    int tiers = 0;        ///< slots and spares: how many tiers the component has
    int star = -1;        ///< systems: the star system
    int body = -1;        ///< bodies: 0..10
    body_part part{};     ///< bodies: which of the body's fields
    int resource = -1;    ///< resources: 0..3
    int species = -1;        ///< species: 2 and up
    int aspect = -1;      ///< species: 0 met, 1 treaty, 2 standing, 3 status
};

struct field {
    std::string section, group, key, label;
    std::string tag; ///< "In This Cluster", or a system's owner
    field_kind kind = field_kind::number;
    field_place where{};
    int scale = 0;                     ///< what a full gauge stands for; 0 for none
    std::function<slot_state()> state; ///< slots only
    int min = 0, max = 0;
    int top = 0;                  ///< what "max" sets: what the game itself would set, or the most there is room for
    std::vector<choice> choices;  ///< where given, the values it takes (a number otherwise)
    std::function<int()> get;
    std::function<void(int)> set; ///< empty: shown only
    std::function<std::string()> note;
    std::function<std::string()> closed;     ///< why it cannot be set as things are (empty: it can)
    std::function<std::string(int)> refuses; ///< why it cannot take a value (empty: it can)
    std::function<bool()> idle;              ///< true: it stands for nothing there, so Find passes it by
    std::function<void(field&)> refresh;     ///< brings the label and choices up to date with the save

    /// Why the field cannot be changed to `value`; empty if it can, or already holds it.
    std::string why_not(int value) const;
    std::string show(int value) const;
    /// A value as typed: a number, a choice's name, "max", "yes" or "no".
    std::optional<int> read(const std::string& text) const;
};

/// The sections, in the order they are shown.
const std::vector<std::string>& sections();

/// Every field of a save. The fields look into `save`, which must outlive them.
std::vector<field> fields_of(save_file& save, const names& names);

/// Brings every field's label and choices up to date; wanted after the save has changed.
void refresh_fields(std::vector<field>& fields);

/// The games' words for a kind of planet (0..3), a temperature (0..3) and an atmosphere (0..3).
std::string planet_name(int kind);
std::string temperature_name(int temperature);
std::string atmosphere_name(int atmosphere);

/// Lower case, spaces and the like as single hyphens: how names are written in keys.
std::string slug(const std::string& text);

struct preset {
    std::string id, title, what;
    bool wants_species = false;
    std::vector<int> touches; ///< the sections it can change
};
const std::vector<preset>& presets();
/// Applies a preset (`species` for those that want one); what it says afterwards, a line each.
result<std::vector<std::string>> apply_preset(save_file& save, const names& names, const std::string& id, int species = 0);

/// A species by its name, slug or number.
std::optional<int> species_named(const save_file& save, const names& names, const std::string& text);

/// What is odd about a save, a line each (empty: nothing).
std::vector<std::string> problems(const save_file& save);

/// The systems' names as shown: proper case, a number on a second of the same name.
std::vector<std::string> system_titles(const save_file& save);
/// How a species fares in this cluster. It is alive while it has a system not taken. `unknown` is for a species the save
/// shows no system of, when the game files are not there to say whether it ever lived here.
enum class species_state { alive, destroyed, elsewhere, unknown };
species_state state_of(const save_file& save, const names& names, int species);
/// Whether a species is of this cluster: alive or destroyed in it.
bool species_here(const save_file& save, const names& names, int species);

struct trade_item {
    std::string name;
    int sells = 0; ///< what the species charges for its own; 0: it does not sell it
    int buys = 0;  ///< what it pays for the player's; 0: it does not buy it
};
/// What a species sells and buys, by the standard prices (some talks offer their own).
struct trade_offer {
    bool known = false;            ///< false: the save lacks the prices and the game files were not read
    std::vector<trade_item> items; ///< those it sells or buys, in the game's order
};
trade_offer trade_of(const save_file& save, const names& names, int species);
/// The colonies founded, as (system, body).
std::vector<std::pair<int, int>> colony_places(const save_file& save);
std::string ship_system_name(int ship_system);
std::string component_kind_name(int component);
int species_count(const save_file& save);

struct change {
    std::string section, group, label, key, before, after;
};
/// The fields that differ, in field order.
std::vector<change> changes(save_file& before, save_file& after, const names& names);

/// The fields that differ, as "label: old -> new".
std::vector<std::string> differences(save_file& before, save_file& after, const names& names);

struct found_save {
    std::filesystem::path path;
    std::string about;
    bool hyperspeed = false, original = false;
    std::string at; ///< the system the ship is at
    std::filesystem::file_time_type written{};
};
/// The saved games in `save_dirs` (the port's folder if there are none), `more` and the current folder, newest first.
std::vector<found_save> find_saves(const std::vector<std::filesystem::path>& save_dirs,
                                   const std::vector<std::filesystem::path>& more);

} // namespace ss_edit
