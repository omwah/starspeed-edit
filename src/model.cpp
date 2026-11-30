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

namespace ss_edit {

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
constexpr std::array<const char*, 11> column_names{"Turbine", "Burner",    "Accelerator", "Blaster",
                                                   "Secondary", "Radiator", "Linkage",    "Converter",
                                                   "Targeter",  "Navigator", "Data Casings"};
// The item of each spare cell (row * 11 + column), by item number.
constexpr std::array<std::size_t, 18> item_cells{0, 1, 12, 23, 2, 3, 14, 4, 15, 5, 6, 7, 8, 19, 30, 9, 20, 10};

const std::vector<choice> no_yes{{0, "No"}, {1, "Yes"}};

constexpr std::array<const char*, 4> planet_names{"Terrestrial", "Asteroid Belt", "Jovian", "Extra Star"};
constexpr std::array<const char*, 4> temperature_names{"Too Hot", "Just Right", "Cold", "Too Cold"};
constexpr std::array<const char*, 4> atmosphere_names{"Poison", "Oxygen", "Thin", "None"};
// What a new terrestrial planet is given: just right, and thin.
constexpr std::uint8_t new_temperature = 1, new_atmosphere = 2;
// The last body: the games' saves can hold a planet there, but the port's chart goes no further than the tenth.
constexpr int unreached_body = deposits_per_system - 1;

std::vector<choice> four(const std::array<const char*, 4>& names) {
    std::vector<choice> out;
    for (int i = 0; i < 4; ++i)
        out.push_back({i, names[static_cast<std::size_t>(i)]});
    return out;
}

// Changes a body's planet, keeping to what the games' own saves show: only a terrestrial planet has a temperature,
// an atmosphere and a deposit.
void set_planet(save_file& save, int i, int k, std::uint8_t kind) {
    if (save.state(i, state_planet + k) == kind)
        return;
    save.set_state(i, state_planet + k, kind);
    save.set_state(i, state_temperature + k, kind == terrestrial ? new_temperature : no_planet);
    save.set_state(i, state_atmosphere + k, kind == terrestrial ? new_atmosphere : no_planet);
    if (kind != terrestrial)
        save.set_deposit(i, k, no_deposit);
}

std::string lower(std::string s) {
    for (auto& c : s)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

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

int colony_count(const save_file& save) { return static_cast<int>(colony_places(save).size()); }

} // namespace

std::vector<std::string> system_titles(const save_file& save) {
    std::vector<std::string> out;
    // The keys the names make by themselves: a number given to a second of a name must make none of them.
    std::set<std::string> taken;
    for (int i = 0; i < save.systems(); ++i)
        taken.insert(slug(save.system_name(i)));
    std::set<std::string> seen;
    for (int i = 0; i < save.systems(); ++i) {
        const auto name = proper_case(save.system_name(i));
        auto title = name;
        if (!seen.insert(slug(name)).second)
            for (int n = 2;; ++n) {
                title = name + " #" + std::to_string(n);
                if (taken.insert(slug(title)).second)
                    break;
            }
        out.push_back(title);
    }
    return out;
}

int species_count(const save_file& save) { return save.hyperspeed() ? 29 : 17; }

species_state state_of(const save_file& save, const names& n, int species) {
    bool held = false;
    for (int i = 0; i < save.systems(); ++i)
        if (save.system_species(i) == species) {
            if (!save.system_taken(i))
                return species_state::alive;
            held = true;
        }
    // (A species can lose its last system without trace: only the program's table then says it lived here.)
    const int clusters = save.hyperspeed() ? 5 : 3, cluster = save.cluster();
    const auto at = static_cast<std::size_t>((species - 2) * clusters + cluster);
    const bool listed = cluster >= 0 && cluster < clusters && at < n.tables.presence.size();
    if (held || (listed && n.tables.presence[at] != 0))
        return species_state::destroyed;
    return listed ? species_state::elsewhere : species_state::unknown;
}

bool species_here(const save_file& save, const names& n, int species) {
    const auto state = state_of(save, n, species);
    return state == species_state::alive || state == species_state::destroyed;
}

trade_offer trade_of(const save_file& save, const names& n, int species) {
    auto row = save.prices(species);
    const auto i = static_cast<std::size_t>(species - 2);
    if (!row && i < n.tables.prices.size())
        row = n.tables.prices[i];
    trade_offer out;
    if (!row)
        return out;
    out.known = true;
    for (std::size_t item = 0; item < row->sells.size() && item < n.items.size(); ++item)
        if (row->sells[item] != 0 || row->buys[item] != 0)
            out.items.push_back({n.items[item], row->sells[item], row->buys[item]});
    return out;
}

std::vector<std::pair<int, int>> colony_places(const save_file& save) {
    std::vector<std::pair<int, int>> out;
    for (int i = 0; i < save.systems(); ++i)
        for (int k = 0; k < deposits_per_system; ++k)
            if (save.deposit(i, k) == (mined_bit | colony_site))
                out.emplace_back(i, k);
    return out;
}

std::string ship_system_name(int g) { return group_names[static_cast<std::size_t>(g)]; }
std::string component_kind_name(int c) { return column_names[static_cast<std::size_t>(c)]; }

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

std::string names::species_name(int r) const {
    if (r == 0)
        return "No One";
    if (r == 1)
        return "Human";
    const auto i = static_cast<std::size_t>(r - 2);
    return i < species_list.size() ? species_list[i] : "Species " + std::to_string(r);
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
                            (tiers[column] > 1 ? " Tier " + std::to_string(row + 1) : std::string()));
    }
    for (const char* extra : {"Fuel", "Radioactive", "Water", "Organic", "Metal"})
        out.items.emplace_back(extra);
    for (int r = 2; r < (hyperspeed ? 31 : 19); ++r)
        out.species_list.push_back("Species " + std::to_string(r));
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
                out.items.push_back(proper_case(*s));
        for (int i = 0; i < (hyperspeed ? 29 : 17); ++i)
            if (const auto* s = content->strings.find("species.name." + std::to_string(i)))
                out.species_list.push_back(proper_case(*s));
        if (out.items.size() != 23 || out.species_list.empty())
            continue;
        if (const auto it = content->blobs.find("ending.presence");
            it != content->blobs.end() && !it->second.empty())
            out.tables.presence = it->second.front();
        if (const auto it = content->blobs.find("trade.price"); it != content->blobs.end())
            for (const auto& bytes : it->second) {
                auto row = price_row::from_bytes(bytes);
                if (!row) {
                    out.tables.prices.clear();
                    break;
                }
                out.tables.prices.push_back(*row);
            }
        out.from_game = true;
        out.source = dir.string();
        return out;
    }
    return fallback(hyperspeed);
}

names names::of(const save_file& save, const std::vector<fs::path>& dirs, const save_file* other) {
    if (other && other->hyperspeed() != save.hyperspeed())
        other = nullptr;
    for (const save_file* from : {&save, other}) {
        if (!from)
            continue;
        const auto items = from->item_names(), species = from->species_names();
        if (items.size() != 23 || species.empty())
            continue;
        names out;
        for (const auto& s : items)
            out.items.push_back(proper_case(s));
        for (const auto& s : species)
            out.species_list.push_back(proper_case(s));
        out.from_game = true;
        out.source = from == &save ? "the saved game" : "another saved game";
        out.tables = load(save.hyperspeed(), dirs).tables;
        return out;
    }
    return load(save.hyperspeed(), dirs);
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

std::string planet_name(int kind) {
    return kind >= 0 && kind < 4 ? planet_names[static_cast<std::size_t>(kind)] : "No Planet";
}
std::string temperature_name(int t) {
    return t >= 0 && t < 4 ? temperature_names[static_cast<std::size_t>(t)] : "-";
}
std::string atmosphere_name(int a) { return a >= 0 && a < 4 ? atmosphere_names[static_cast<std::size_t>(a)] : "-"; }

void refresh_fields(std::vector<field>& fields) {
    for (auto& f : fields)
        if (f.refresh)
            f.refresh(f);
}

std::string field::why_not(int value) const {
    if (value == get())
        return {};
    if (closed)
        if (auto why = closed(); !why.empty())
            return why;
    return refuses ? refuses(value) : std::string();
}

std::string field::show(int value) const {
    if (closed && !closed().empty())
        return "-";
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
    static const std::vector<std::string> list{"Supplies", "Engine Room", "Spares", "Systems", "Species", "Expedition"};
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
        f.scale = top;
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

    // (What the screens need to know of the field just made.)
    const auto last = [&]() -> field& { return out.back(); };

    // Supplies.
    number("Supplies", "Ship", "fuel", "Fuel", 500, 500, [s] { return s->get(supply::fuel); },
           [s](int v) { s->set(supply::fuel, v); }, "500 is full");
    last().scale = 500;
    number("Supplies", "Ship", "missiles", "Missile Chassis", 99, 10, [s] { return s->get(supply::missiles); },
           [s](int v) { s->set(supply::missiles, v); }, "Missiles, kamikazes and fighters; the base gives 10");
    number("Supplies", "Ship", "pods", "Mining Pods", 99, 3, [s] { return s->get(supply::pods); },
           [s](int v) { s->set(supply::pods, v); }, "The base gives 3");
    if (save.has_ship())
        number("Supplies", "Ship", "casings", "Data Casings", 999, 10,
               [s] { return int{s->ship().spares[casings_column]}; },
               [s](int v) {
                   auto ship = s->ship();
                   ship.spares[casings_column] = static_cast<std::int16_t>(v);
                   s->set_ship(ship);
               });
    for (int r = 0; r < resource_count; ++r) {
        const auto name = n.items[static_cast<std::size_t>(19 + r)];
        number("Supplies", "Resources in the Hold", slug(name), name, 999, save.goal(),
               [s, r] { return s->resource(r); }, [s, r](int v) { s->set_resource(r, v); },
               "The expedition asks for " + std::to_string(save.goal()));
        last().scale = save.goal();
        last().where.resource = r;
    }

    // The engine room and the spares.
    if (save.has_ship()) {
        for (int g = 0; g < 5; ++g) {
            std::map<int, int> nth;
            for (int slot = 0; slot < ship_systems::group_size[static_cast<std::size_t>(g)]; ++slot) {
                const int column = slot_columns[static_cast<std::size_t>(g)][static_cast<std::size_t>(slot)];
                std::vector<choice> choices{{-1, "Damaged"}, {0, "Empty"}};
                for (int t = 0; t < tiers[static_cast<std::size_t>(column)]; ++t)
                    choices.push_back({t + 1, n.item(t, column)});
                const int which = ++nth[column];
                auto& f = pick("Engine Room", group_names[static_cast<std::size_t>(g)],
                               std::string("slot.") + group_keys[static_cast<std::size_t>(g)] + "." + std::to_string(slot),
                               std::string(column_names[static_cast<std::size_t>(column)]) + " " + std::to_string(which),
                               std::move(choices), [s, g, slot] { return slot_value(*s, g, slot); },
                               [s, g, slot](int v) {
                                   auto ship = s->ship();
                                   set_slot(*s, ship, g, slot, v);
                                   settle(ship);
                                   s->set_ship(ship);
                               });
                f.kind = field_kind::slot;
                f.where.ship_system = g, f.where.slot = slot, f.where.component = column;
                f.where.tiers = tiers[static_cast<std::size_t>(column)];
                f.state = [s, g, slot] {
                    const auto ship = s->ship();
                    if (ship.fitted_at(g, slot) == 0)
                        return ship.stamp_at(g, slot) != 0 ? slot_state::damaged : slot_state::empty;
                    return ship.working_at(g, slot) != 0 ? slot_state::working : slot_state::not_working;
                };
                f.note = [s, g, slot] {
                    const auto ship = s->ship();
                    return std::string(ship.fitted_at(g, slot) != 0 && ship.working_at(g, slot) == 0
                                           ? "Not working: something it hangs on is missing"
                                           : "");
                };
            }
        }
        auto& panels = pick("Engine Room", "Panels Broken by Ramming", "panels", "Broken Panels", {{0, "None"}},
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
        panels.note = [] { return std::string("Set to None to mend them"); };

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
                last().where.component = column, last().where.tier = t + 1;
                last().where.tiers = tiers[static_cast<std::size_t>(column)];
            }
    }

    // The ship's place, and the systems.
    const auto titles = system_titles(save);
    std::vector<choice> places;
    for (int i = 0; i < save.systems(); ++i)
        places.push_back({i, titles[static_cast<std::size_t>(i)]});
    pick("Systems", "The Ship", "at", "Ship Is At", places, [s] { return s->current_system(); },
         [s](int v) { s->set_current_system(v); })
        .kind = field_kind::place;
    pick("Systems", "The Ship", "course", "Course Set To", places, [s] { return s->destination(); },
         [s](int v) { s->set_destination(v); })
        .kind = field_kind::place;
    for (int i = 0; i < save.systems(); ++i) {
        const auto title = titles[static_cast<std::size_t>(i)];
        const auto owner = n.species_name(save.system_species(i));
        const auto key = "system." + slug(title);
        auto& surveyed = pick("Systems", title, key + ".surveyed", "Surveyed", no_yes,
                              [s, i] { return int{s->surveyed(i)}; }, [s, i](int v) { s->set_surveyed(i, v != 0); });
        surveyed.kind = field_kind::yes_no, surveyed.where.star = i, surveyed.tag = owner;
        auto& visited = pick("Systems", title, key + ".visited", "Visited", no_yes,
                             [s, i] { return int{s->visited(i)}; }, [s, i](int v) { s->set_visited(i, v != 0); });
        visited.kind = field_kind::yes_no, visited.where.star = i, visited.tag = owner;
        for (int k = 0; k < deposits_per_system; ++k) {
            const auto body = "Body " + std::to_string(k + 1) + " ";
            const auto number = std::to_string(k + 1);
            const auto about = [&](body_part part, field_kind kind) -> field& {
                auto& f = out.back();
                f.tag = owner, f.kind = kind, f.where.star = i, f.where.body = k, f.where.part = part;
                return f;
            };
            const auto planet = [s, i, k] { return int{s->state(i, state_planet + k)}; };

            std::vector<choice> kinds{{no_planet, "No Planet"}};
            for (const auto& c : four(planet_names))
                kinds.push_back(c);
            pick("Systems", title, key + ".planet." + number, body + "Planet", kinds, planet,
                 [s, i, k](int v) { set_planet(*s, i, k, static_cast<std::uint8_t>(v)); });
            auto& p = about(body_part::planet, field_kind::choice);
            p.idle = [planet] { return planet() == no_planet; };
            // (A planet the file had there may come and go; a new one would be out of the chart's reach.)
            const bool had = planet() != no_planet;
            if (k == unreached_body && !had)
                p.refuses = [](int) { return std::string("The chart goes no further than body 10"); };

            for (const bool temperature : {true, false}) {
                const int at = (temperature ? state_temperature : state_atmosphere) + k;
                pick("Systems", title, key + ".planet." + number + (temperature ? ".temperature" : ".atmosphere"),
                     body + (temperature ? "Temperature" : "Atmosphere"),
                     four(temperature ? temperature_names : atmosphere_names), [s, i, at] { return int{s->state(i, at)}; },
                     [s, i, at](int v) { s->set_state(i, at, static_cast<std::uint8_t>(v)); });
                auto& f = about(temperature ? body_part::temperature : body_part::atmosphere, field_kind::choice);
                f.closed = [planet] {
                    return std::string(planet() == terrestrial ? "" : "Only a terrestrial planet has one");
                };
                f.idle = [planet] { return planet() != terrestrial; };
            }

            std::vector<choice> types{{no_deposit, "Nothing"}};
            for (int r = 0; r < resource_count; ++r)
                types.push_back({r, n.items[static_cast<std::size_t>(19 + r)]});
            types.push_back({colony_site, "Colony Site"});
            if (const int d = save.deposit(i, k); d != no_deposit && (d & 0x0f) > colony_site)
                types.push_back({d & 0x0f, "Type " + std::to_string(d & 0x0f)});
            const auto type = [s, i, k] {
                const int d = s->deposit(i, k);
                return d == no_deposit ? int{no_deposit} : d & 0x0f;
            };
            pick("Systems", title, key + ".deposit." + number + ".type", body + "Deposit", types, type,
                 [s, i, k, type](int v) {
                     // (A deposit changed is a new one, not yet mined.)
                     if (v != type())
                         s->set_deposit(i, k, static_cast<std::uint8_t>(v));
                 });
            auto& d = about(body_part::deposit, field_kind::choice);
            d.closed = [planet, type] {
                return std::string(planet() == terrestrial || type() != no_deposit
                                       ? ""
                                       : "Only a terrestrial planet holds a deposit");
            };
            d.idle = [type] { return type() == no_deposit; };
            if (k == unreached_body && type() == no_deposit)
                d.refuses = [](int) { return std::string("The chart goes no further than body 10"); };

            pick("Systems", title, key + ".deposit." + number, body + "Mining", {{0, "Not Mined"}, {1, "Mined"}},
                 [s, i, k] {
                     const int value = s->deposit(i, k);
                     return value != no_deposit && (value & mined_bit) != 0 ? 1 : 0;
                 },
                 [s, i, k](int v) {
                     const int value = s->deposit(i, k);
                     if (value != no_deposit)
                         s->set_deposit(i, k, static_cast<std::uint8_t>(v ? value | mined_bit : value & ~mined_bit));
                 });
            auto& m = about(body_part::mining, field_kind::deposit);
            m.closed = [type] { return std::string(type() == no_deposit ? "There is no deposit there" : ""); };
            m.idle = [type] { return type() == no_deposit; };
            m.refresh = [type, body](field& f) {
                const bool site = type() == colony_site;
                f.label = body + (site ? "Colony" : "Mining");
                f.choices = {{0, site ? "No Colony" : "Not Mined"}, {1, site ? "Colony Founded" : "Mined"}};
            };
        }
    }

    // The species, those of this cluster first.
    for (const bool wanted : {true, false})
        for (int r = 2; r < 2 + species_count(save); ++r) {
            if (species_here(save, n, r) != wanted)
                continue;
            const auto name = n.species_name(r);
            const auto key = "species." + slug(name);
            const auto about = [&](int aspect, field_kind kind) {
                out.back().tag = wanted ? "In This Cluster" : "";
                out.back().kind = kind, out.back().where.species = r, out.back().where.aspect = aspect;
            };
            pick("Species", name, key + ".met", "Met", no_yes, [s, r] { return s->species_byte(r, 10) != 0 ? 1 : 0; },
                 [s, r](int v) { s->set_species_byte(r, 10, v); });
            about(0, field_kind::yes_no);
            pick("Species", name, key + ".treaty", "Treaty Signed", no_yes,
                 [s, r] { return s->species_byte(r, 8) != 0 ? 1 : 0; }, [s, r](int v) { s->set_species_byte(r, 8, v); });
            about(1, field_kind::yes_no);
            number("Species", name, key + ".standing", "Standing", 24, 12, [s, r] { return s->species_byte(r, 1); },
                   [s, r](int v) { s->set_species_byte(r, 1, v); }, "Each species judges it differently");
            out.back().scale = 24;
            about(2, field_kind::number);
            field state;
            state.section = "Species", state.group = name, state.key = key + ".status", state.label = "Status";
            state.kind = field_kind::status;
            state.choices = {{0, "Alive"}, {1, "Destroyed"}, {2, "Not Here"}, {3, "Unknown"}};
            state.get = [s, &n, r] { return static_cast<int>(state_of(*s, n, r)); };
            out.push_back(std::move(state));
            about(3, field_kind::status);
        }

    // The expedition's end.
    pick("Expedition", "Toward the Ending", "congratulated", "Goals Page Has Been Read", no_yes,
         [s] { return int{s->congratulated()}; }, [s](int v) { s->set_congratulated(v != 0); });
    if (save.colony_flag() >= 0)
        pick("Expedition", "Toward the Ending", "colony-flag", "A Colony Has Been Founded", no_yes,
             [s] { return s->colony_flag() != 0 ? 1 : 0; }, [s](int v) { s->set_colony_flag(v); });
    // What is carried besides the supplies: each a byte of one species's record. One the cluster has no use for, and
    // that is not held, is idle.
    const auto carried = [&](const char* key, const char* label, int species, int offset, bool in_use, bool counted,
                             const char* note) {
        const auto get = [s, species, offset] { return s->species_byte(species, offset); };
        const auto set = [s, species, offset](int v) { s->set_species_byte(species, offset, v); };
        if (counted)
            number("Expedition", "Carried", key, label, 255, 1, get, set, note);
        else {
            pick("Expedition", "Carried", key, label, no_yes, [get] { return get() != 0 ? 1 : 0; }, set);
            last().kind = field_kind::yes_no;
            last().note = [note] { return std::string(note); };
        }
        const bool idle = !in_use && get() == 0;
        last().idle = [idle] { return idle; };
    };
    const int cluster = save.cluster();
    carried("circuit", "Philanthropy Circuit", 10, 14, cluster >= 2, true, "Bought from one species for another");
    if (save.hyperspeed()) {
        carried("trade-permit", "Trade Permit", 28, 13, cluster == 4, false, "Given up where it is asked for");
        carried("trajans", "Trajans Aboard", 23, 13, cluster == 3 || cluster == 4, false, "Passengers to be landed");
    }
    field status;
    status.section = "Expedition", status.group = "Where It Stands", status.tag = "Shown Only", status.key = "goals",
    status.label = "Resource Goals Met";
    status.kind = field_kind::status, status.scale = 4;
    status.get = [s] {
        int met = 0;
        for (int r = 0; r < resource_count; ++r)
            met += s->resource(r) >= s->goal();
        return met;
    };
    status.note = [s] { return "Of 4, at " + std::to_string(s->goal()) + " each"; };
    out.push_back(status);
    status.key = "colonies", status.label = "Colonies", status.scale = 0, status.get = [s] { return colony_count(*s); };
    status.note = [] { return std::string("Founded on a colony site"); };
    out.push_back(status);
    refresh_fields(out);
    return out;
}

const std::vector<preset>& presets() {
    static const std::vector<preset> list{
        {"supplies", "Full Supplies", "Fuel 500, missile chassis 10, at least 3 mining pods.", false, {0}},
        {"best", "Best Ship", "Every slot holds the best component, panels mended.", false, {1}},
        {"repair", "Repair the Ship", "Damaged slots refitted, panels mended.", false, {1}},
        {"spares", "Stock Spares", "At least 10 of every spare and of data casings.", false, {0, 2}},
        {"god", "Everything for the Ship", "Full supplies, best ship and stocked spares.", false, {0, 1, 2}},
        {"survey", "Survey Every System", "All systems marked surveyed.", false, {3}},
        {"friend", "Befriend a Species",
         "Met, treaty signed, standing 12. Whether it trades is up to its talk.", true, {4}},
        {"ending", "Near the Ending", "Resource goals met, a colony founded, a mining pod in hand.", false, {0, 3, 5}},
    };
    return list;
}

result<std::vector<std::string>> apply_preset(save_file& save, const names& n, const std::string& id, int species) {
    std::vector<std::string> said;
    const auto at_least = [&](supply what, int value) { save.set(what, std::max(save.get(what), value)); };
    const auto supplies = [&] {
        save.set(supply::fuel, 500);
        at_least(supply::missiles, 10);
        at_least(supply::pods, 3);
    };
    const auto refit = [&](bool best) {
        if (!save.has_ship()) {
            said.push_back("This save keeps no ship, so the engine room is unchanged.");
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
        if (species < 2 || species >= 2 + species_count(save))
            return fail(errc::invalid, "which species?");
        save.set_species_byte(species, 10, 1);
        save.set_species_byte(species, 8, 1);
        save.set_species_byte(species, 1, 12);
        said.push_back(n.species_name(species) + ": met, treaty signed, standing 12.");
        said.push_back("Whether it offers trade is decided by its own talk, which may ask for more.");
    } else if (id == "ending") {
        for (int r = 0; r < resource_count; ++r)
            save.set_resource(r, std::max(save.resource(r), save.goal()));
        at_least(supply::pods, 1);
        const auto titles = system_titles(save);
        if (colony_places(save).empty()) {
            bool made = false;
            for (int i = 0; i < save.systems() && !made; ++i)
                for (int k = 0; k < deposits_per_system && !made; ++k)
                    if (save.deposit(i, k) == colony_site) {
                        save.set_deposit(i, k, mined_bit | colony_site);
                        save.set_surveyed(i, true);
                        made = true;
                    }
            if (!made)
                said.push_back("No system of this cluster has a colony site free.");
        }
        save.set_colony_flag(1);
        if (!save.hyperspeed())
            save.set_congratulated(true);
        for (int i = 0; i < save.systems(); ++i)
            for (int k = 0; k < deposits_per_system; ++k)
                if (save.deposit(i, k) == (mined_bit | colony_site))
                    said.push_back("Colony at " + titles[static_cast<std::size_t>(i)] + ".");
        said.push_back(save.hyperspeed() ? "The ending is checked after the next mining: mine any deposit."
                                         : "The ending comes on arriving at a colony: travel to one.");
    } else {
        return fail(errc::invalid, "no preset " + id);
    }
    return said;
}

std::optional<int> species_named(const save_file& save, const names& n, const std::string& text) {
    for (int r = 2; r < 2 + species_count(save); ++r)
        if (slug(n.species_name(r)) == slug(text) || std::to_string(r) == text)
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

std::vector<change> changes(save_file& before, save_file& after, const names& n) {
    auto old = fields_of(before, n), now = fields_of(after, n);
    std::map<std::string, std::string> was;
    for (auto& f : old)
        was[f.key] = f.show(f.get());
    std::vector<change> out;
    for (auto& f : now) {
        const auto value = f.show(f.get());
        const auto it = was.find(f.key);
        if (it != was.end() && it->second != value)
            out.push_back({f.section, f.group, f.label, f.key, it->second, value});
    }
    return out;
}

std::vector<std::string> differences(save_file& before, save_file& after, const names& n) {
    std::vector<std::string> out;
    for (const auto& c : changes(before, after, n))
        out.push_back(c.group + ", " + c.label + ": " + c.before + " -> " + c.after);
    return out;
}

namespace {

/// Where the port keeps its saves unless told otherwise; empty if the environment does not say.
fs::path port_save_dir() {
    if (const char* xdg = std::getenv("XDG_DATA_HOME"); xdg && *xdg)
        return fs::path(xdg) / "starspeed";
    if (const char* home = std::getenv("HOME"))
        return fs::path(home) / ".local/share/starspeed";
    return {};
}

} // namespace

std::vector<found_save> find_saves(const std::vector<fs::path>& save_dirs, const std::vector<fs::path>& more) {
    std::vector<fs::path> dirs = save_dirs;
    if (dirs.empty())
        dirs.push_back(port_save_dir());
    dirs.insert(dirs.end(), more.begin(), more.end());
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
            const auto place = proper_case(s.system_name(s.current_system()));
            found_save f;
            f.path = entry.path();
            f.about = std::string(s.hyperspeed() ? "Hyperspeed " : "Lightspeed ") +
                      (s.original_format() ? ".SAV" : "port") + ", at " + place;
            f.hyperspeed = s.hyperspeed(), f.original = s.original_format(), f.at = place;
            f.written = entry.last_write_time(ec);
            found.push_back({f.written, std::move(f)});
        }
    std::sort(found.begin(), found.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    std::vector<found_save> out;
    for (auto& [when, f] : found)
        out.push_back(std::move(f));
    return out;
}

} // namespace ss_edit
