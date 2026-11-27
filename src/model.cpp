#include "model.h"

#include "formats/original/exe.h"
#include "games/common/survey/survey.h"
#include "import/detect.h"
#include "import/manifest.h"
#include "vfs/vfs.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <set>

namespace saveed {

namespace fs = std::filesystem;
using starspeed::core::errc;
using starspeed::core::fail;

namespace {

constexpr int columns = 10, casings_column = 10;
// How many tiers each column of components has.
constexpr std::array<int, 11> tiers{1, 3, 1, 2, 2, 1, 1, 1, 3, 2, 1};
// Which column of component each slot of each group takes.
const std::array<std::vector<int>, 5> slot_columns{{
    {4, 4, 0, 0, 7, 7, 1, 1, 1, 1},
    {5, 5, 5, 2, 2, 2, 7, 7, 7, 6, 6, 4},
    {3, 3, 3, 3, 6, 6, 6, 6, 5, 5, 5, 5, 8},
    {0, 0, 0, 0, 0, 0, 2, 2, 2, 2, 2, 2, 9},
    {6, 6, 4, 7, 0, 2, 5},
}};
// The ship's systems, by group (matched to the manual by the components each holds).
constexpr std::array<const char*, 5> group_names{"Thruster Bay", "Screen Generators", "Blaster Turret Bay",
                                                 "Spindrive", "Main Gun"};
constexpr std::array<const char*, 5> group_keys{"thruster", "screen", "blaster", "spindrive", "gun"};
constexpr std::array<const char*, 11> column_names{"TURBINE", "BURNER",    "ACCELERATOR", "BLASTER",
                                                   "SECONDARY", "RADIATOR", "LINKAGE",    "CONVERTER",
                                                   "TARGETER",  "NAVIGATOR", "DATA CASINGS"};
// The item of each spare cell (row * 11 + column), by item number.
constexpr std::array<std::size_t, 18> item_cells{0, 1, 12, 23, 2, 3, 14, 4, 15, 5, 6, 7, 8, 19, 30, 9, 20, 10};

const std::vector<choice> no_yes{{0, "no"}, {1, "yes"}};

std::string lower(std::string s) {
    for (auto& c : s)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// The names of the systems, with a number on those that share one.
std::vector<std::string> system_titles(const save_file& save) {
    std::vector<std::string> out;
    std::map<std::string, int> seen;
    for (int i = 0; i < save.systems(); ++i) {
        auto name = save.system_name(i);
        if (const int n = ++seen[name]; n > 1)
            name += " #" + std::to_string(n);
        out.push_back(name);
    }
    return out;
}

int race_count(const save_file& save) { return save.hyperspeed() ? 29 : 17; }

// A slot: 1..3 the tier fitted, 0 empty, -1 knocked out.
int slot_value(const save_file& save, int g, int s) {
    const auto ship = save.ship();
    if (const int fitted = ship.fitted_at(g, s); fitted != 0)
        return fitted;
    return ship.stamp_at(g, s) != 0 ? -1 : 0;
}

void set_slot(save_file& save, ship_systems& ship, int g, int s, int value) {
    ship.fitted_at(g, s) = static_cast<std::uint8_t>(value > 0 ? value : 0);
    ship.stamp_at(g, s) = value < 0 ? 1 : 0;
    if (value > 0)
        save.set_slot_row(g, s, value - 1);
}

// What follows a change of fittings: the count of each kind, and what works.
void settle(ship_systems& ship) {
    for (int c = 0; c < columns; ++c) {
        int n = 0;
        for (int g = 0; g < 5; ++g)
            for (int s = 0; s < ship_systems::group_size[static_cast<std::size_t>(g)]; ++s)
                n += slot_columns[static_cast<std::size_t>(g)][static_cast<std::size_t>(s)] == c &&
                     ship.fitted_at(g, s) != 0;
        ship.kind_counts[static_cast<std::size_t>(c)] = static_cast<std::uint8_t>(n);
    }
    ship.refresh();
}

int colonies(const save_file& save) {
    int n = 0;
    for (int i = 0; i < save.systems(); ++i)
        for (int k = 0; k < deposits_per_system; ++k)
            n += save.deposit(i, k) == (mined_bit | colony_site);
    return n;
}

} // namespace

std::string slug(const std::string& text) {
    std::string out;
    for (const char c : text) {
        if (std::isalnum(static_cast<unsigned char>(c)))
            out += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        else if (!out.empty() && out.back() != '-')
            out += '-';
    }
    while (!out.empty() && out.back() == '-')
        out.pop_back();
    return out;
}

std::string names::race(int r) const {
    if (r == 0)
        return "no one";
    if (r == 1)
        return "HUMAN";
    const auto i = static_cast<std::size_t>(r - 2);
    return i < races.size() ? races[i] : "race " + std::to_string(r);
}

std::string names::item(int row, int column) const {
    const auto cell = static_cast<std::size_t>(row * 11 + column);
    for (std::size_t i = 0; i < item_cells.size(); ++i)
        if (item_cells[i] == cell && i < items.size())
            return items[i];
    return std::string(column_names[static_cast<std::size_t>(column)]) + " " + std::to_string(row + 1);
}

names names::fallback(bool hyperspeed) {
    names out;
    for (std::size_t i = 0; i < item_cells.size(); ++i) {
        const auto column = item_cells[i] % 11, row = item_cells[i] / 11;
        out.items.push_back(column_names[column] +
                            (tiers[column] > 1 ? " tier " + std::to_string(row + 1) : std::string()));
    }
    for (const char* extra : {"FUEL", "RADIOACTIVE", "WATER", "ORGANIC", "METAL"})
        out.items.emplace_back(extra);
    for (int r = 2; r < (hyperspeed ? 31 : 19); ++r)
        out.races.push_back("RACE " + std::to_string(r));
    return out;
}

names names::load(bool hyperspeed, const std::vector<fs::path>& dirs) {
    namespace import = starspeed::import;
    for (const auto& dir : dirs) {
        auto source = starspeed::vfs::directory_source::open(dir);
        if (!source)
            continue;
        starspeed::vfs::vfs files;
        files.mount("game", std::move(*source));
        auto found = import::detect_game(files);
        if (!found || std::string(found->build->id).starts_with("hyperspeed") != hyperspeed)
            continue;
        auto manifest = import::shipped_manifest(found->build->id);
        auto exe = files.read(found->exe_name);
        if (!manifest || !exe)
            continue;
        auto program = starspeed::formats::build_program_image(*exe);
        if (!program)
            continue;
        auto content = import::extract_content(*program, *manifest);
        if (!content)
            continue;
        names out;
        for (int i = 0; i < 23; ++i)
            if (const auto* s = content->strings.find("item.name." + std::to_string(i)))
                out.items.push_back(*s);
        for (int i = 0; i < (hyperspeed ? 29 : 17); ++i)
            if (const auto* s = content->strings.find("race.name." + std::to_string(i)))
                out.races.push_back(*s);
        if (out.items.size() != 23 || out.races.empty())
            continue;
        out.from_game = true;
        out.source = dir.string();
        return out;
    }
    return fallback(hyperspeed);
}

std::vector<fs::path> data_dirs(const std::vector<fs::path>& given) {
    auto out = given;
    for (const char* name : {"STARSPEED_DATA_LS", "STARSPEED_DATA_HS", "STARSPEED_DATA"})
        if (const char* value = std::getenv(name)) {
            const std::string all = value;
            for (std::size_t at = 0; at <= all.size();) {
                const auto end = std::min(all.find(':', at), all.size());
                if (end > at)
                    out.emplace_back(all.substr(at, end - at));
                at = end + 1;
            }
        }
    return out;
}

std::string field::show(int value) const {
    for (const auto& c : choices)
        if (c.value == value)
            return c.name;
    return std::to_string(value);
}

std::optional<int> field::read(const std::string& text) const {
    const auto wanted = slug(text);
    if (wanted == "max") {
        if (!choices.empty())
            return choices.back().value;
        return top;
    }
    for (const auto& c : choices)
        if (slug(c.name) == wanted)
            return c.value;
    char* end = nullptr;
    const long n = std::strtol(text.c_str(), &end, 10);
    if (text.empty() || *end != '\0')
        return std::nullopt;
    if (!choices.empty()) {
        for (const auto& c : choices)
            if (c.value == n)
                return c.value;
        return std::nullopt;
    }
    if (n < min || n > max)
        return std::nullopt;
    return static_cast<int>(n);
}

const std::vector<std::string>& sections() {
    static const std::vector<std::string> list{"Supplies", "Engine room", "Spares", "Systems", "Races", "Expedition"};
    return list;
}

std::vector<field> fields_of(save_file& save, const names& n) {
    std::vector<field> out;
    save_file* s = &save;
    const auto number = [&](std::string section, std::string group, std::string key, std::string label, int max, int top,
                            std::function<int()> get, std::function<void(int)> set, std::string note = {}) {
        field f;
        f.section = std::move(section), f.group = std::move(group), f.key = std::move(key), f.label = std::move(label);
        f.max = max, f.top = top, f.get = std::move(get), f.set = std::move(set);
        if (!note.empty())
            f.note = [note] { return note; };
        out.push_back(std::move(f));
    };
    const auto pick = [&](std::string section, std::string group, std::string key, std::string label,
                          std::vector<choice> choices, std::function<int()> get, std::function<void(int)> set) -> field& {
        field f;
        f.section = std::move(section), f.group = std::move(group), f.key = std::move(key), f.label = std::move(label);
        f.choices = std::move(choices), f.get = std::move(get), f.set = std::move(set);
        out.push_back(std::move(f));
        return out.back();
    };

    // Supplies.
    number("Supplies", "Ship", "fuel", "Fuel", 500, 500, [s] { return s->get(supply::fuel); },
           [s](int v) { s->set(supply::fuel, v); }, "500 is full");
    number("Supplies", "Ship", "missiles", "Missile chassis", 99, 10, [s] { return s->get(supply::missiles); },
           [s](int v) { s->set(supply::missiles, v); }, "missiles, kamikazes and fighters; the base gives 10");
    number("Supplies", "Ship", "pods", "Mining pods", 99, 3, [s] { return s->get(supply::pods); },
           [s](int v) { s->set(supply::pods, v); }, "the base gives 3");
    if (save.has_ship())
        number("Supplies", "Ship", "casings", "Data casings", 999, 10,
               [s] { return int{s->ship().spares[casings_column]}; },
               [s](int v) {
                   auto ship = s->ship();
                   ship.spares[casings_column] = static_cast<std::int16_t>(v);
                   s->set_ship(ship);
               });
    for (int r = 0; r < resource_count; ++r) {
        const auto name = n.items[static_cast<std::size_t>(19 + r)];
        number("Supplies", "Resources in the hold", slug(name), name, 999, save.goal(),
               [s, r] { return s->resource(r); }, [s, r](int v) { s->set_resource(r, v); },
               "the expedition asks for " + std::to_string(save.goal()));
    }

    // The engine room and the spares.
    if (save.has_ship()) {
        for (int g = 0; g < 5; ++g) {
            std::map<int, int> nth;
            for (int slot = 0; slot < ship_systems::group_size[static_cast<std::size_t>(g)]; ++slot) {
                const int column = slot_columns[static_cast<std::size_t>(g)][static_cast<std::size_t>(slot)];
                std::vector<choice> choices{{-1, "damaged"}, {0, "empty"}};
                for (int t = 0; t < tiers[static_cast<std::size_t>(column)]; ++t)
                    choices.push_back({t + 1, n.item(t, column)});
                const int which = ++nth[column];
                auto& f = pick("Engine room", group_names[static_cast<std::size_t>(g)],
                               std::string("slot.") + group_keys[static_cast<std::size_t>(g)] + "." + std::to_string(slot),
                               std::string(column_names[static_cast<std::size_t>(column)]) + " " + std::to_string(which),
                               std::move(choices), [s, g, slot] { return slot_value(*s, g, slot); },
                               [s, g, slot](int v) {
                                   auto ship = s->ship();
                                   set_slot(*s, ship, g, slot, v);
                                   settle(ship);
                                   s->set_ship(ship);
                               });
                f.note = [s, g, slot] {
                    const auto ship = s->ship();
                    return std::string(ship.fitted_at(g, slot) != 0 && ship.working_at(g, slot) == 0
                                           ? "not working: something it hangs on is missing"
                                           : "");
                };
            }
        }
        auto& panels = pick("Engine room", "Panels broken by ramming", "panels", "Broken panels", {{0, "none"}},
                            [s] {
                                const auto ship = s->ship();
                                return static_cast<int>(std::count_if(ship.flash.begin(), ship.flash.end(),
                                                                      [](auto v) { return v != 0; }));
                            },
                            [s](int v) {
                                if (v != 0)
                                    return;
                                auto ship = s->ship();
                                ship.flash.fill(0);
                                s->set_ship(ship);
                            });
        panels.note = [] { return std::string("set to none to mend them"); };

        for (int column = 0; column < columns; ++column)
            for (int t = 0; t < tiers[static_cast<std::size_t>(column)]; ++t) {
                const auto name = n.item(t, column);
                const auto cell = static_cast<std::size_t>(t * 11 + column);
                number("Spares", column_names[static_cast<std::size_t>(column)], "spare." + slug(name), name, 999, 10,
                       [s, cell] { return int{s->ship().spares[cell]}; },
                       [s, cell](int v) {
                           auto ship = s->ship();
                           ship.spares[cell] = static_cast<std::int16_t>(v);
                           s->set_ship(ship);
                       });
            }
    }

    // The ship's place, and the systems.
    const auto titles = system_titles(save);
    std::vector<choice> places;
    for (int i = 0; i < save.systems(); ++i)
        places.push_back({i, titles[static_cast<std::size_t>(i)]});
    pick("Systems", "The ship", "at", "Ship is at", places, [s] { return s->current_system(); },
         [s](int v) { s->set_current_system(v); });
    pick("Systems", "The ship", "course", "Course set to", places, [s] { return s->destination(); },
         [s](int v) { s->set_destination(v); });
    for (int i = 0; i < save.systems(); ++i) {
        const auto title = titles[static_cast<std::size_t>(i)];
        const auto group = title + "  (" + n.race(save.system_race(i)) + ")";
        const auto key = "system." + slug(title);
        pick("Systems", group, key + ".surveyed", "Surveyed", no_yes, [s, i] { return int{s->surveyed(i)}; },
             [s, i](int v) { s->set_surveyed(i, v != 0); });
        for (int k = 0; k < deposits_per_system; ++k) {
            const auto d = save.deposit(i, k);
            const int type = d & 0x0f;
            if (d == no_deposit || type > colony_site)
                continue;
            const bool site = type == colony_site;
            pick("Systems", group, key + ".deposit." + std::to_string(k + 1),
                 "Body " + std::to_string(k + 1) + ": " +
                     (site ? std::string("colony site") : n.items[static_cast<std::size_t>(19 + type)]),
                 {{type, site ? "no colony" : "not mined"}, {type | mined_bit, site ? "colony founded" : "mined"}},
                 [s, i, k] { return int{s->deposit(i, k)}; },
                 [s, i, k](int v) { s->set_deposit(i, k, static_cast<std::uint8_t>(v)); });
        }
    }

    // The races.
    for (int r = 2; r < 2 + race_count(save); ++r) {
        const auto name = n.race(r);
        const auto key = "race." + slug(name);
        int here = 0;
        for (int i = 0; i < save.systems(); ++i)
            here += save.system_race(i) == r;
        const auto group = name + (here ? "  (in this cluster)" : "");
        pick("Races", group, key + ".met", "Met", no_yes, [s, r] { return s->race_byte(r, 10) != 0 ? 1 : 0; },
             [s, r](int v) { s->set_race_byte(r, 10, v); });
        pick("Races", group, key + ".treaty", "Treaty signed", no_yes,
             [s, r] { return s->race_byte(r, 8) != 0 ? 1 : 0; }, [s, r](int v) { s->set_race_byte(r, 8, v); });
        number("Races", group, key + ".standing", "Standing", 24, 12, [s, r] { return s->race_byte(r, 1); },
               [s, r](int v) { s->set_race_byte(r, 1, v); }, "1 to 24; what it means is the race's own");
    }
    // (Races that live here come first.)
    std::stable_sort(out.begin(), out.end(), [](const field& a, const field& b) {
        if (a.section != "Races" || b.section != "Races")
            return false;
        return a.group.ends_with("cluster)") && !b.group.ends_with("cluster)");
    });

    // The expedition's end.
    pick("Expedition", "Toward the ending", "congratulated", "Goals page has been read", no_yes,
         [s] { return int{s->congratulated()}; }, [s](int v) { s->set_congratulated(v != 0); });
    if (save.colony_flag() >= 0)
        pick("Expedition", "Toward the ending", "colony-flag", "A colony has been founded", no_yes,
             [s] { return s->colony_flag() != 0 ? 1 : 0; }, [s](int v) { s->set_colony_flag(v); });
    field status;
    status.section = "Expedition", status.group = "Where it stands (read only)", status.key = "goals",
    status.label = "Resource goals met";
    status.get = [s] {
        int met = 0;
        for (int r = 0; r < resource_count; ++r)
            met += s->resource(r) >= s->goal();
        return met;
    };
    status.note = [s] { return "of 4, at " + std::to_string(s->goal()) + " each"; };
    out.push_back(status);
    status.key = "colonies", status.label = "Colonies", status.get = [s] { return colonies(*s); };
    status.note = [] { return std::string("founded on a colony site"); };
    out.push_back(status);
    return out;
}

const std::vector<preset>& presets() {
    static const std::vector<preset> list{
        {"supplies", "Full supplies", "Fuel 500, missile chassis 10, at least 3 mining pods"},
        {"best", "Best ship", "Every slot holds the best component, panels mended"},
        {"repair", "Repair the ship", "Damaged slots refitted, panels mended"},
        {"spares", "Stock spares", "At least 10 of every spare and of data casings"},
        {"god", "Everything for the ship", "Full supplies, best ship and stocked spares"},
        {"survey", "Survey every system", "All systems marked surveyed"},
        {"friend", "Befriend a race", "Met, treaty signed, standing 12 (whether it trades is up to its talk)", true},
        {"ending", "Near the ending", "Resource goals met, a colony founded, a mining pod in hand"},
    };
    return list;
}

result<std::vector<std::string>> apply_preset(save_file& save, const names& n, const std::string& id, int race) {
    std::vector<std::string> said;
    const auto at_least = [&](supply what, int value) { save.set(what, std::max(save.get(what), value)); };
    const auto supplies = [&] {
        save.set(supply::fuel, 500);
        at_least(supply::missiles, 10);
        at_least(supply::pods, 3);
    };
    const auto refit = [&](bool best) {
        if (!save.has_ship()) {
            said.push_back("this save keeps no ship, so the engine room is unchanged");
            return;
        }
        auto ship = save.ship();
        for (int g = 0; g < 5; ++g)
            for (int s = 0; s < ship_systems::group_size[static_cast<std::size_t>(g)]; ++s) {
                const int column = slot_columns[static_cast<std::size_t>(g)][static_cast<std::size_t>(s)];
                if (best)
                    set_slot(save, ship, g, s, tiers[static_cast<std::size_t>(column)]);
                else if (ship.fitted_at(g, s) == 0 && ship.stamp_at(g, s) != 0)
                    set_slot(save, ship, g, s, std::clamp(save.slot_row(g, s) + 1, 1,
                                                          tiers[static_cast<std::size_t>(column)]));
            }
        ship.flash.fill(0);
        settle(ship);
        save.set_ship(ship);
    };
    const auto spares = [&] {
        if (!save.has_ship())
            return;
        auto ship = save.ship();
        for (const auto cell : item_cells)
            ship.spares[cell] = std::max<std::int16_t>(ship.spares[cell], 10);
        save.set_ship(ship);
    };

    if (id == "supplies") {
        supplies();
    } else if (id == "best") {
        refit(true);
    } else if (id == "repair") {
        refit(false);
    } else if (id == "spares") {
        spares();
    } else if (id == "god") {
        supplies(), refit(true), spares();
    } else if (id == "survey") {
        for (int i = 0; i < save.systems(); ++i)
            save.set_surveyed(i, true);
    } else if (id == "friend") {
        if (race < 2 || race >= 2 + race_count(save))
            return fail(errc::invalid, "which race?");
        save.set_race_byte(race, 10, 1);
        save.set_race_byte(race, 8, 1);
        save.set_race_byte(race, 1, 12);
        said.push_back(n.race(race) + ": met, treaty signed, standing 12");
        said.push_back("whether it offers trade is decided by its own talk, which may ask for more");
    } else if (id == "ending") {
        for (int r = 0; r < resource_count; ++r)
            save.set_resource(r, std::max(save.resource(r), save.goal()));
        at_least(supply::pods, 1);
        const auto titles = system_titles(save);
        if (colonies(save) == 0) {
            bool made = false;
            for (int i = 0; i < save.systems() && !made; ++i)
                for (int k = 0; k < deposits_per_system && !made; ++k)
                    if (save.deposit(i, k) == colony_site) {
                        save.set_deposit(i, k, mined_bit | colony_site);
                        save.set_surveyed(i, true);
                        made = true;
                    }
            if (!made)
                said.push_back("no system of this cluster has a colony site free");
        }
        save.set_colony_flag(1);
        if (!save.hyperspeed())
            save.set_congratulated(true);
        for (int i = 0; i < save.systems(); ++i)
            for (int k = 0; k < deposits_per_system; ++k)
                if (save.deposit(i, k) == (mined_bit | colony_site))
                    said.push_back("colony at " + titles[static_cast<std::size_t>(i)]);
        said.push_back(save.hyperspeed() ? "the ending is checked after the next mining: mine any deposit"
                                         : "the ending comes on arriving at a colony: travel to one");
    } else {
        return fail(errc::invalid, "no preset " + id);
    }
    return said;
}

std::optional<int> race_named(const save_file& save, const names& n, const std::string& text) {
    for (int r = 2; r < 2 + race_count(save); ++r)
        if (slug(n.race(r)) == slug(text) || std::to_string(r) == text)
            return r;
    return std::nullopt;
}

std::vector<std::string> problems(const save_file& save) {
    std::vector<std::string> out;
    if (save.get(supply::fuel) > 500)
        out.push_back("more fuel than the tanks hold");
    if (!save.has_ship()) {
        out.push_back("this save keeps no ship");
        return out;
    }
    const auto ship = save.ship();
    for (int g = 0; g < 5; ++g)
        for (int s = 0; s < ship_systems::group_size[static_cast<std::size_t>(g)]; ++s) {
            const int column = slot_columns[static_cast<std::size_t>(g)][static_cast<std::size_t>(s)];
            const auto where = std::string(group_names[static_cast<std::size_t>(g)]) + " slot " + std::to_string(s);
            if (ship.fitted_at(g, s) > tiers[static_cast<std::size_t>(column)])
                out.push_back(where + ": a tier its component does not have");
            if (const int c = save.slot_column(g, s); c >= 0 && c != column)
                out.push_back(where + ": the file says it takes another kind of component");
        }
    auto settled = ship;
    settle(settled);
    if (settled.kind_counts != ship.kind_counts)
        out.push_back("the counts of fitted components do not match the slots (any engine room change puts them right)");
    return out;
}

std::vector<std::string> differences(save_file& before, save_file& after, const names& n) {
    auto old = fields_of(before, n), now = fields_of(after, n);
    std::map<std::string, std::string> was;
    for (auto& f : old)
        was[f.key] = f.show(f.get());
    std::vector<std::string> out;
    for (auto& f : now) {
        const auto value = f.show(f.get());
        const auto it = was.find(f.key);
        if (it != was.end() && it->second != value)
            out.push_back(f.group + ", " + f.label + ": " + it->second + " -> " + value);
    }
    return out;
}

std::vector<found_save> find_saves(const std::vector<fs::path>& more) {
    std::vector<fs::path> dirs = more;
    if (const char* home = std::getenv("HOME")) {
        dirs.push_back(fs::path(home) / ".local/share/starspeed");
    }
    std::error_code ec;
    dirs.push_back(fs::current_path(ec));
    std::vector<std::pair<fs::file_time_type, found_save>> found;
    std::set<fs::path> seen;
    for (const auto& dir : dirs)
        for (const auto& entry : fs::directory_iterator(dir, ec)) {
            const auto ext = lower(entry.path().extension().string());
            if ((ext != ".sav" && ext != ".json") || !entry.is_regular_file(ec) || entry.file_size(ec) > 4u << 20)
                continue;
            if (!seen.insert(fs::weakly_canonical(entry.path(), ec)).second)
                continue;
            auto save = save_file::open(entry.path());
            if (!save)
                continue;
            const auto& s = **save;
            found.push_back({entry.last_write_time(ec),
                             {entry.path(), std::string(s.hyperspeed() ? "Hyperspeed " : "Lightspeed ") +
                                                (s.original_format() ? ".SAV" : "port") + ", at " +
                                                s.system_name(s.current_system())}});
        }
    std::sort(found.begin(), found.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    std::vector<found_save> out;
    for (auto& [when, f] : found)
        out.push_back(std::move(f));
    return out;
}

} // namespace saveed
