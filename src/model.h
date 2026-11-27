#pragma once
// What a player would want to change, as a list of fields with names; the presets; and finding saves and names.
#include "save.h"

#include <functional>
#include <map>
#include <optional>

namespace saveed {

/// The names of things, read from the player's own game files where they can be found.
struct names {
    std::vector<std::string> items;  ///< 17 components, data casings, fuel, 4 resources
    std::vector<std::string> races;  ///< from race 2
    bool from_game = false;
    std::string source;              ///< the folder they came from
    std::string race(int r) const;
    /// The component of a spare row and column.
    std::string item(int row, int column) const;
    static names fallback(bool hyperspeed);
    /// The names of the first of `dirs` that holds the game wanted, else the fallback.
    static names load(bool hyperspeed, const std::vector<std::filesystem::path>& dirs);
};

/// The folders given, then those the environment names (STARSPEED_DATA_LS, STARSPEED_DATA_HS, STARSPEED_DATA).
std::vector<std::filesystem::path> data_dirs(const std::vector<std::filesystem::path>& given);

struct choice {
    int value;
    std::string name;
};

struct field {
    std::string section, group, key, label;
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
};
const std::vector<preset>& presets();
/// Applies a preset (`race` for those that want one); what it says afterwards, a line each.
result<std::vector<std::string>> apply_preset(save_file& save, const names& names, const std::string& id, int race = 0);

/// A race by its name, slug or number.
std::optional<int> race_named(const save_file& save, const names& names, const std::string& text);

/// What is odd about a save, a line each (empty: nothing).
std::vector<std::string> problems(const save_file& save);

/// The fields that differ, as "label: old -> new".
std::vector<std::string> differences(save_file& before, save_file& after, const names& names);

struct found_save {
    std::filesystem::path path;
    std::string about;
};
/// The saved games in the usual places (and `more`), newest first.
std::vector<found_save> find_saves(const std::vector<std::filesystem::path>& more);

} // namespace saveed
