// What the editor must never get wrong, tried on real saved games: untouched files stay as they are, edits arrive in
// the port as made, and the port's own saves can be edited and loaded again. Saved games are copied before anything
// is done to them. SS_EDIT_SAVES names the folders of .SAV files (colon separated); STARSPEED_DATA_LS and _HS the
// games.
#include "model.h"

#include "games/common/campaign/campaign.h"
#include "games/hyperspeed/hyperspeed_game.h"
#include "vfs/vfs.h"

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
    // A race, and a system.
    save.set_race_byte(5, 1, 17);
    save.set_race_byte(5, 8, 1);
    save.set_surveyed(3, true);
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
        for (const auto* list : {&n.items, &n.races})
            for (const auto& name : *list)
                CHECK(proper_case(name) == name, name);
    }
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
    // It names things without the game's files, as the game does.
    const auto told = names::of(**own, {});
    CHECK(told.from_game && told.items == n.items && told.races == n.races, context);
    CHECK((*own)->goal() == save.goal(), context);
    const auto borrowed = names::of(save, {}, own->get());
    CHECK(borrowed.from_game && borrowed.items == n.items && borrowed.races == n.races, context);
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
    CHECK(apply_preset(**own, n, "god").has_value(), context);
    (*own)->set(supply::fuel, 123);
    (*own)->set(supply::pods, 4);
    (*own)->set_race_byte(5, 1, 9);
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
