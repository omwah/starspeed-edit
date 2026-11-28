#pragma once
// What a player would want to change, as a list of fields with names; the presets; and finding saves and names.
#include "save.h"
#include "text.h"

#include <functional>
#include <map>
#include <optional>

namespace ss_edit {

/// The names of things, read from the player's own game files where they can be found.
struct names {
    std::vector<std::string> items;  ///< 17 components, data casings, fuel, 4 resources
    std::vector<std::string> races;  ///< from race 2
    bool from_game = false;
    std::string source;              ///< the folder or file they came from
    std::string race(int r) const;
    /// The component of a spare row and column.
    std::string item(int row, int column) const;
    static names fallback(bool hyperspeed);
    /// The names of the first of `dirs` that holds the game wanted, else the fallback.
    static names load(bool hyperspeed, const std::vector<std::filesystem::path>& dirs);
    /// The names the saved game gives, otherwise those of `other` (a save of the same game), otherwise those `load`
    /// finds.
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
enum class slot_state { empty, damaged, working, not_working };

/// What a field is about, for the screens that lay fields out. -1 (0 for tiers) where it does not apply.
struct field_place {
    int ship_system = -1; ///< engine room: 0..4
    int slot = -1;        ///< engine room: the slot within it
    int component = -1;   ///< slots and spares: the kind of component, 0..9
    int tier = 0;         ///< spares: 1..3
    int tiers = 0;        ///< slots and spares: how many tiers the component has
    int star = -1;        ///< systems: the star system
    int body = -1;        ///< deposits: 0..10
    int resource = -1;    ///< resources and deposits: 0..3, or 4 for a colony site
    int race = -1;        ///< races: 2 and up
    int aspect = -1;      ///< races: 0 met, 1 treaty, 2 standing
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

    std::string show(int value) const;
    /// A value as typed: a number, a choice's name, "max", "yes" or "no".
    std::optional<int> read(const std::string& text) const;
};

/// The sections, in the order they are shown.
const std::vector<std::string>& sections();

/// Every field of a save. The fields look into `save`, which must outlive them.
std::vector<field> fields_of(save_file& save, const names& names);

/// Lower case, spaces and the like as single hyphens: how names are written in keys.
std::string slug(const std::string& text);

struct preset {
    std::string id, title, what;
    bool wants_race = false;
    std::vector<int> touches; ///< the sections it can change
};
const std::vector<preset>& presets();
/// Applies a preset (`race` for those that want one); what it says afterwards, a line each.
result<std::vector<std::string>> apply_preset(save_file& save, const names& names, const std::string& id, int race = 0);

/// A race by its name, slug or number.
std::optional<int> race_named(const save_file& save, const names& names, const std::string& text);

/// What is odd about a save, a line each (empty: nothing).
std::vector<std::string> problems(const save_file& save);

/// The systems' names as shown: proper case, a number on a second of the same name.
std::vector<std::string> system_titles(const save_file& save);
/// Whether a race has a system in this cluster.
bool race_here(const save_file& save, int race);
/// The colonies founded, as (system, body).
std::vector<std::pair<int, int>> colony_places(const save_file& save);
std::string ship_system_name(int ship_system);
std::string component_kind_name(int component);
int race_count(const save_file& save);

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
