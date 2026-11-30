// What the editor must never get wrong, tried on real saved games: untouched files stay as they are, edits arrive in
// the port as made, and the port's own saves can be edited and loaded again. Saved games are copied before anything
// is done to them. SS_EDIT_SAVES names the folders of .SAV files (colon separated); STARSPEED_DATA_LS and _HS the
// games.
#include "model.h"

#include "games/common/campaign/campaign.h"
#include "games/hyperspeed/hyperspeed_extension.h"
#include "games/hyperspeed/hyperspeed_game.h"
#include "vfs/vfs.h"

#include <nlohmann/json.hpp>

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>

using namespace ss_edit;
namespace fs = std::filesystem;
namespace common = starspeed::games::common;

namespace {

int failures = 0;
#define CHECK(what, context)                                                                                           \
    do {                                                                                                               \
        if (!(what)) {                                                                                                 \
            ++failures;                                                                                                \
            std::printf("FAIL %s:%d %s [%s]\n", __FILE__, __LINE__, #what, std::string(context).c_str());              \
        }                                                                                                              \
    } while (false)

std::map<std::string, std::string> values(save_file& save, const names& n) {
    std::map<std::string, std::string> out;
    for (auto& f : fields_of(save, n))
        out[f.key] = f.show(f.get());
    return out;
}

void spit(const fs::path& path, const std::string& text) {
    std::FILE* f = std::fopen(path.c_str(), "wb");
    std::fwrite(text.data(), 1, text.size(), f);
    std::fclose(f);
}

// A change to most kinds of field.
const std::vector<std::pair<std::string, std::string>> edits{
    {"fuel", "321"},   {"missiles", "7"}, {"pods", "9"},     {"casings", "44"},
    {"metal", "6"},    {"water", "8"},    {"panels", "0"},   {"slot.thruster.6", "empty"},
    {"slot.gun.4", "damaged"}};

void apply(save_file& save, const names& n, const std::string& context) {
    for (const auto& [key, text] : edits) {
        bool found = false;
        for (auto& f : fields_of(save, n))
            if (f.key == key) {
                const auto value = f.read(text);
                CHECK(value.has_value(), context + " " + key);
                if (value)
                    f.set(*value);
                found = true;
                break;
            }
        CHECK(found, context + " " + key);
    }
    // A species, and a system.
    save.set_species_byte(5, 1, 17);
    save.set_species_byte(5, 8, 1);
    // What is carried.
    save.set_species_byte(10, 14, 2);
    if (save.hyperspeed())
        save.set_species_byte(28, 13, 1), save.set_species_byte(23, 13, 1);
    save.set_surveyed(3, true);
    save.set_visited(4, true);
    save.set_current_system(2);
}

struct port {
    starspeed::vfs::vfs files;
    std::unique_ptr<common::campaign> first;
    std::unique_ptr<starspeed::games::hyperspeed::hyperspeed_game> second;
    common::campaign* game = nullptr;
    bool open(bool hyperspeed, const fs::path& data, const fs::path& dir) {
        auto source = starspeed::vfs::directory_source::open(data);
        if (!source)
            return false;
        files.mount("game", std::move(*source));
        if (hyperspeed) {
            auto g = starspeed::games::hyperspeed::hyperspeed_game::load(files, dir);
            if (!g)
                return false;
            second = std::move(*g);
            game = second->engine();
        } else {
            auto g = common::campaign::load(files, dir);
            if (!g)
                return false;
            first = std::move(*g);
            game = first.get();
        }
        return true;
    }
};

// Proper case, and that it moves no key.
void check_names() {
    const std::vector<std::pair<std::string, std::string>> cases{
        {"FAST BURNER", "Fast Burner"},
        {"HIGH ENERGY BLASTER", "High Energy Blaster"},
        {"FORMER BROODMASTER HOME", "Former Broodmaster Home"},
        {"PLANET 1342", "Planet 1342"},
        {"COLD SYSTEM 1 #2", "Cold System 1 #2"},
        {"RESOURCES IN THE HOLD", "Resources in the Hold"},
        {"SHIP IS AT", "Ship Is At"},
        {"TRAJAN'S 2ND COLONY III", "Trajan's 2nd Colony III"},
        {"O'NEIL MCCOY (BROODMASTER)", "O'Neil McCoy (Broodmaster)"},
        {"HIGH-ENERGY", "High-Energy"}};
    for (const auto& [in, out] : cases) {
        CHECK(proper_case(in) == out, in + " -> " + proper_case(in));
        CHECK(proper_case(out) == out, out);
        CHECK(slug(proper_case(in)) == slug(in), in);
    }
    for (const bool hs : {false, true}) {
        const char* data = std::getenv(hs ? "STARSPEED_DATA_HS" : "STARSPEED_DATA_LS");
        const auto n = names::load(hs, data ? std::vector<fs::path>{data} : std::vector<fs::path>{});
        for (const auto* list : {&n.items, &n.species_list})
            for (const auto& name : *list)
                CHECK(proper_case(name) == name, name);
    }
}

bool same_trade(const trade_offer& a, const trade_offer& b) {
    if (a.known != b.known || a.items.size() != b.items.size())
        return false;
    for (std::size_t i = 0; i < a.items.size(); ++i)
        if (a.items[i].name != b.items[i].name || a.items[i].sells != b.items[i].sells ||
            a.items[i].buys != b.items[i].buys)
            return false;
    return true;
}

// Two species lose every system, one keeping its name on them and one leaving no trace, and a price is changed: the port
// must agree on who is destroyed, and keep the price.
void check_species(const std::string& original, const names& n, port& p, const fs::path& dir) {
    const std::string context = "species";
    auto first = save_file::parse(original);
    CHECK(first.has_value(), context);
    std::vector<int> living;
    for (int r = 2; r < 2 + species_count(**first); ++r)
        if (state_of(**first, n, r) == species_state::alive)
            living.push_back(r);
    CHECK(living.size() >= 2, context);
    if (living.size() < 2)
        return;
    const int taken = living[0], gone = living[1];
    std::string bytes = original;
    for (int i = 0; i < (*first)->systems(); ++i) {
        const auto record = 4 + 50u * static_cast<std::size_t>(i);
        const int owner = (*first)->system_species(i);
        if (owner == taken || owner == gone)
            bytes[record + 47] = 1;
        if (owner == gone)
            bytes[record + 10] = 0;
    }
    std::string row;
    const auto prices = (*first)->prices(taken);
    CHECK(prices.has_value(), context);
    row.append(prices->sells.begin(), prices->sells.end());
    row.append(prices->buys.begin(), prices->buys.end());
    const auto at = bytes.find(row);
    CHECK(at != std::string::npos, context);
    bytes[at + 18] = 77; // (what it charges for fuel)

    auto edited = save_file::parse(bytes);
    CHECK(edited.has_value(), context);
    CHECK(state_of(**edited, n, taken) == species_state::destroyed, context);
    CHECK(state_of(**edited, n, gone) == species_state::destroyed, context);
    CHECK((*edited)->prices(taken)->sells[18] == 77, context);
    // Without the game's tables, a species gone without trace is not guessed at.
    auto bare = n;
    bare.tables = {};
    CHECK(state_of(**edited, bare, taken) == species_state::destroyed, context);
    CHECK(state_of(**edited, bare, gone) == species_state::unknown, context);

    const auto copy = dir / "GONE.SAV", json = dir / "gone.json";
    spit(copy, bytes);
    CHECK(p.game->import_original_save(copy).has_value() && p.game->save_to(json).has_value(), context);
    auto own = save_file::open(json);
    CHECK(own.has_value(), context);
    if (!own)
        return;
    CHECK(n.tables.presence == p.game->ending_presence(), context);
    CHECK((*own)->prices(taken).has_value() && (*own)->prices(taken)->sells[18] == 77, context);
    CHECK(!trade_of(**own, bare, gone).known, context);
    for (int r = 2; r < 2 + species_count(**own); ++r) {
        CHECK(state_of(**own, n, r) == state_of(**edited, n, r), context + " " + n.species_name(r));
        CHECK(trade_of(**own, n, r).known && same_trade(trade_of(**own, n, r), trade_of(**edited, n, r)),
              context + " " + n.species_name(r));
    }
    // (Only the later game's account of how things stand is open to a test.)
    if ((*own)->hyperspeed()) {
        const auto theirs = starspeed::games::hyperspeed::hyperspeed_extension::ending_state_of_world(*p.game);
        for (int r = 2; r < 31; ++r) {
            const auto i = static_cast<std::size_t>(r - 2);
            const auto state = state_of(**own, n, r);
            if (theirs.in_cluster[i])
                CHECK((state == species_state::destroyed) == theirs.expedition.destroyed[i], context + " " + n.species_name(r));
        }
    }
}

// A port save as format version 1 spelled it.
std::string as_version_1(const std::string& text) {
    auto doc = nlohmann::json::parse(text);
    const auto old = [](std::string name) {
        for (auto at = name.find("species"); at != std::string::npos; at = name.find("species", at))
            name.replace(at, 7, "race");
        return name;
    };
    const auto move = [&](nlohmann::json& object, const std::string& key) {
        if (object.contains(key)) {
            object[old(key)] = object[key];
            object.erase(key);
        }
    };
    doc["version"] = 1;
    if (doc.contains("about"))
        move(doc["about"], "species_names");
    for (auto& e : doc["entities"]) {
        if (e.contains("star_system_info"))
            move(e["star_system_info"], "species");
        if (e.contains("variables")) {
            auto out = nlohmann::json::object();
            for (auto& [name, value] : e["variables"].items())
                out[old(name)] = value;
            e["variables"] = out;
        }
    }
    return doc.dump(2);
}

// A save of the earlier format reads as the present one does, is written back in its own format, and loads.
void check_version_1(const std::string& present, const names& n, port& p, const fs::path& dir) {
    const std::string context = "version 1";
    const auto text = as_version_1(present);
    auto old = save_file::parse(text);
    auto now = save_file::parse(present);
    CHECK(old.has_value() && now.has_value(), context);
    if (!old || !now)
        return;
    CHECK((*old)->bytes() == text, context);
    CHECK(values(**old, n) == values(**now, n), context);
    CHECK((*old)->species_names() == (*now)->species_names() && !(*old)->species_names().empty(), context);
    (*old)->set_species_byte(5, 1, 11);
    (*old)->set_species_byte(5, 8, 1);
    (*old)->set_species_byte(5, 10, 1);
    const auto wanted = values(**old, n);
    const auto doc = nlohmann::json::parse((*old)->bytes());
    CHECK(doc["version"] == 1 && doc.dump().find("species") == std::string::npos, context);
    const auto file = dir / "old.json", resaved = dir / "old-again.json";
    spit(file, (*old)->bytes());
    CHECK(p.game->load_from(file).has_value() && p.game->save_to(resaved).has_value(), context);
    auto last = save_file::open(resaved);
    CHECK(last.has_value(), context);
    if (!last)
        return;
    const auto got = values(**last, n);
    for (const auto& [key, value] : wanted)
        CHECK(got.contains(key) && got.at(key) == value, context + " " + key);
}

// Sets a field as the command line does; why not, if it will not.
std::string put(save_file& save, const names& n, const std::string& key, const std::string& text) {
    for (auto& f : fields_of(save, n))
        if (f.key == key) {
            const auto value = f.read(text);
            if (!value)
                return "does not take " + text;
            if (auto why = f.why_not(*value); !why.empty())
                return why;
            f.set(*value);
            return {};
        }
    return "no field";
}

// Planets and deposits are added, changed and taken away, within the rules, and the port reads the result.
void check_bodies(const std::string& original, const names& n, port& p, const fs::path& dir) {
    const std::string context = "bodies";
    auto opened = save_file::parse(original);
    CHECK(opened.has_value(), context);
    save_file& save = **opened;
    // A system with a body free among the first ten, and one with a deposit.
    int star = -1, free = -1, other = -1, held = -1;
    for (int i = 0; i < save.systems(); ++i)
        for (int k = 0; k < 10; ++k) {
            if (free < 0 && save.state(i, state_planet + k) == no_planet)
                star = i, free = k;
            if (held < 0 && save.deposit(i, k) != no_deposit)
                other = i, held = k;
        }
    CHECK(free >= 0 && held >= 0, context);
    if (free < 0 || held < 0)
        return;
    const auto body = [&](int i, int k, const char* what) {
        return "system." + slug(system_titles(save)[static_cast<std::size_t>(i)]) + "." + what + "." +
               std::to_string(k + 1);
    };
    const auto planet = body(star, free, "planet"), deposit = body(star, free, "deposit");

    // What is not there cannot be set.
    CHECK(!put(save, n, planet + ".temperature", "cold").empty(), context);
    CHECK(!put(save, n, deposit + ".type", "water").empty(), context);
    CHECK(!put(save, n, deposit, "mined").empty(), context);
    CHECK(save.bytes() == original, context);

    CHECK(put(save, n, planet, "terrestrial").empty(), context);
    CHECK(save.state(star, state_temperature + free) == 1 && save.state(star, state_atmosphere + free) == 2, context);
    CHECK(put(save, n, planet + ".temperature", "too-cold").empty(), context);
    CHECK(put(save, n, planet + ".atmosphere", "oxygen").empty(), context);
    CHECK(put(save, n, deposit + ".type", "colony-site").empty(), context);
    CHECK(save.deposit(star, free) == colony_site, context);
    CHECK(put(save, n, deposit, "colony-founded").empty(), context);
    CHECK(save.deposit(star, free) == (mined_bit | colony_site), context);
    CHECK(put(save, n, deposit + ".type", "colony-site").empty() &&
              save.deposit(star, free) == (mined_bit | colony_site),
          context);
    CHECK(put(save, n, deposit + ".type", "metal").empty() && save.deposit(star, free) == 3, context);
    CHECK(put(save, n, deposit, "mined").empty() && save.deposit(star, free) == (mined_bit | 3), context);

    // A planet that is not terrestrial keeps nothing of the rest.
    CHECK(put(save, n, body(other, held, "planet"), "jovian").empty(), context);
    CHECK(save.deposit(other, held) == no_deposit && save.state(other, state_temperature + held) == no_planet &&
              save.state(other, state_atmosphere + held) == no_planet,
          context);
    CHECK(!put(save, n, body(other, held, "deposit") + ".type", "water").empty(), context);
    CHECK(put(save, n, body(other, held, "planet"), "no-planet").empty(), context);
    CHECK(save.state(other, state_planet + held) == no_planet, context);

    // No new planet or deposit beyond the chart's reach.
    for (int i = 0; i < save.systems(); ++i) {
        if (save.state(i, state_planet + 10) == no_planet)
            CHECK(!put(save, n, body(i, 10, "planet"), "jovian").empty(), context);
        if (save.state(i, state_planet + 10) == terrestrial && save.deposit(i, 10) == no_deposit)
            CHECK(!put(save, n, body(i, 10, "deposit") + ".type", "water").empty(), context);
    }

    const auto copy = dir / "BODY.SAV", json = dir / "body.json";
    spit(copy, save.bytes());
    CHECK(p.game->import_original_save(copy).has_value() && p.game->save_to(json).has_value(), context);
    auto own = save_file::open(json);
    CHECK(own.has_value(), context);
    if (!own)
        return;
    for (int i = 0; i < save.systems(); ++i) {
        for (int at = 0; at < 36; ++at)
            CHECK((*own)->state(i, at) == save.state(i, at), context + " state " + std::to_string(i));
        for (int k = 0; k < deposits_per_system; ++k)
            CHECK((*own)->deposit(i, k) == save.deposit(i, k), context + " deposit " + std::to_string(i));
    }
    // The port's own save takes the same edits, and the port keeps them.
    CHECK(put(**own, n, planet, "extra-star").empty() && put(**own, n, body(other, held, "planet"), "terrestrial").empty() &&
              put(**own, n, body(other, held, "deposit") + ".type", "organic").empty(),
          context);
    const auto edited = dir / "body-edited.json", again = dir / "body-again.json";
    spit(edited, (*own)->bytes());
    CHECK(p.game->load_from(edited).has_value() && p.game->save_to(again).has_value(), context);
    auto last = save_file::open(again);
    CHECK(last.has_value() && values(**last, n) == values(**own, n), context);
}

// Every name of a save's fields is in proper case, and its values can still be typed in any case.
void check_fields(save_file& save, const names& n, const std::string& context) {
    std::set<std::string> keys;
    for (auto& f : fields_of(save, n)) {
        CHECK(keys.insert(f.key).second, context + " twice: " + f.key);
        for (const auto* text : {&f.section, &f.group, &f.label, &f.tag})
            CHECK(proper_case(*text) == *text, context + " " + *text);
        for (const auto& c : f.choices) {
            CHECK(proper_case(c.name) == c.name, context + " " + c.name);
            std::string upper = c.name, lower = c.name;
            for (auto& ch : upper)
                ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
            for (auto& ch : lower)
                ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
            // (Names shared by two choices give the first; a number is read as a number.)
            for (const auto& typed : {upper, lower, slug(c.name)})
                CHECK(f.read(typed).has_value(), context + " " + f.key + " " + typed);
        }
    }
}

void try_save(const fs::path& original, const fs::path& dir) {
    const std::string context = original.string();
    const auto text = read_file(original);
    CHECK(text.has_value(), context);
    auto opened = save_file::parse(*text);
    CHECK(opened.has_value(), context);
    if (!opened)
        return;
    save_file& save = **opened;
    const bool hs = save.hyperspeed();
    const char* data = std::getenv(hs ? "STARSPEED_DATA_HS" : "STARSPEED_DATA_LS");
    const auto n = names::load(hs, data ? std::vector<fs::path>{data} : std::vector<fs::path>{});

    // Nothing changes unless something is changed: not on reading, not on setting each field to what it holds.
    CHECK(save.bytes() == *text, context);
    for (auto& f : fields_of(save, n))
        if (f.set && !f.key.starts_with("slot.") && f.key != "at" && f.key != "course")
            f.set(f.get());
    CHECK(save.bytes() == *text, context);

    check_fields(save, n, context);

    // Edits read back, and undo gives the file back.
    apply(save, n, context);
    CHECK(save.get(supply::fuel) == 321 && save.get(supply::pods) == 9 && save.resource(3) == 6, context);
    CHECK(problems(save).empty() || !save.has_ship(), context);
    const auto edited = save.bytes();
    CHECK(save.restore(*text).has_value() && save.bytes() == *text, context);
    CHECK(save.restore(edited).has_value(), context);

    // Presets leave a sound save.
    for (const auto& p : presets()) {
        CHECK(apply_preset(save, n, p.id, 5).has_value(), context + " " + p.id);
        CHECK(problems(save).empty(), context + " " + p.id);
    }
    CHECK(save.restore(edited).has_value(), context);

    // Writing keeps the old file, and refuses a file that has changed meanwhile.
    const auto copy = dir / "EDIT.SAV";
    spit(copy, *text);
    CHECK(!write_save_file(save, copy, "something else").has_value(), context);
    const auto backup = write_save_file(save, copy, *text);
    CHECK(backup.has_value(), context);
    if (backup)
        CHECK(*read_file(*backup) == *text && *read_file(copy) == edited, context);

    if (!data) {
        std::puts("(no game data: the port was not tried)");
        return;
    }
    // The port reads the edited file, and what it then saves says what was set.
    port p;
    CHECK(p.open(hs, data, dir), context);
    if (!p.game)
        return;
    auto screen = p.game->import_original_save(copy);
    CHECK(screen.has_value(), context);
    if (!screen)
        return;
    const auto json = dir / "port.json";
    CHECK(p.game->save_to(json).has_value(), context);
    auto own = save_file::open(json);
    CHECK(own.has_value(), context);
    if (!own)
        return;
    check_species(*text, n, p, dir);
    check_bodies(*text, n, p, dir);
    // It names things without the game's files, as the game does.
    const auto told = names::of(**own, {});
    CHECK(told.from_game && told.items == n.items && told.species_list == n.species_list, context);
    CHECK((*own)->goal() == save.goal(), context);
    const auto borrowed = names::of(save, {}, own->get());
    CHECK(borrowed.from_game && borrowed.items == n.items && borrowed.species_list == n.species_list, context);
    const auto in_sav = values(save, n), in_port = values(**own, n);
    for (const auto& [key, value] : in_sav) {
        // (The port keeps no colony flag, and counts no panel the file lit without a ramming.)
        if (key == "colony-flag")
            continue;
        const auto it = in_port.find(key);
        CHECK(it != in_port.end() && it->second == value,
              context + " " + key + " " + value + " / " + (it == in_port.end() ? "-" : it->second));
    }

    // The port's own save: unchanged on reading, editable, and loaded again with the edits.
    const auto port_text = *read_file(json);
    CHECK((*own)->bytes() == port_text, context);
    check_version_1(port_text, n, p, dir);
    CHECK(apply_preset(**own, n, "god").has_value(), context);
    (*own)->set(supply::fuel, 123);
    (*own)->set(supply::pods, 4);
    (*own)->set_species_byte(5, 1, 9);
    const auto wanted = values(**own, n);
    CHECK(write_save_file(**own, json, port_text).has_value(), context);
    auto again = p.game->load_from(json);
    CHECK(again.has_value(), context);
    if (!again)
        return;
    const auto resaved = dir / "again.json";
    CHECK(p.game->save_to(resaved).has_value(), context);
    auto last = save_file::open(resaved);
    CHECK(last.has_value(), context);
    if (!last)
        return;
    const auto got = values(**last, n);
    for (const auto& [key, value] : wanted)
        CHECK(got.contains(key) && got.at(key) == value, context + " port " + key);
}

} // namespace

int main() {
    check_names();
    const char* folders = std::getenv("SS_EDIT_SAVES");
    if (!folders) {
        std::puts("SS_EDIT_SAVES is not set");
        return 2;
    }
    const auto dir = fs::temp_directory_path() / "ss_edit_tests";
    int tried = 0;
    const std::string all = folders;
    for (std::size_t at = 0; at <= all.size();) {
        const auto end = std::min(all.find(':', at), all.size());
        std::error_code ec;
        for (const auto& entry : fs::directory_iterator(all.substr(at, end - at), ec)) {
            if (!entry.path().filename().string().contains(".SAV"))
                continue;
            fs::remove_all(dir);
            fs::create_directories(dir);
            try_save(entry.path(), dir);
            ++tried;
        }
        at = end + 1;
    }
    std::printf("%d saved games tried, %d failures\n", tried, failures);
    return tried > 0 && failures == 0 ? 0 : 1;
}
