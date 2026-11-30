#include <fstream>
// The screens, drawn without a terminal: at several sizes and in plain ASCII; every field reachable; the keys that
// change, take back and write; and a long run of random keys. SS_EDIT_SAVES names the folders of saved games (they
// are copied first).
#include "editor.h"
#include "picker.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <set>

using namespace ss_edit;
namespace fs = std::filesystem;
namespace key = ss_edit::ui::key;

namespace {

int failures = 0;
#define CHECK(what, context)                                                                                           \
    do {                                                                                                               \
        if (!(what)) {                                                                                                 \
            ++failures;                                                                                                \
            std::printf("FAIL %s:%d %s [%s]\n", __FILE__, __LINE__, #what, std::string(context).c_str());              \
        }                                                                                                              \
    } while (false)

constexpr std::pair<int, int> sizes[]{{80, 24}, {100, 30}, {140, 40}};

// No cell outside ASCII in plain mode, and no name left in capitals.
void check_screen(const ui::surface& s, const std::string& context) {
    for (int y = 0; y < s.height(); ++y) {
        if (!s.look().unicode)
            for (int x = 0; x < s.width(); ++x)
                CHECK(s.at(y, x).ch < 128, context + " row " + std::to_string(y) + ": " + s.row(y));
        const auto row = s.row(y);
        for (std::size_t at = 0; at < row.size();) {
            const auto end = std::min(row.find(' ', at), row.size());
            const auto word = row.substr(at, end - at);
            const bool shouting = word.size() >= 3 && std::all_of(word.begin(), word.end(), [](char c) {
                                      return c >= 'A' && c <= 'Z';
                                  });
            CHECK(!shouting, context + " " + word);
            at = end + 1;
        }
    }
}

ui::editor make(const fs::path& file, const ui::theme& look) {
    auto save = save_file::open(file);
    const bool hs = (*save)->hyperspeed();
    const char* data = std::getenv(hs ? "STARSPEED_DATA_HS" : "STARSPEED_DATA_LS");
    auto n = names::load(hs, data ? std::vector<fs::path>{data} : std::vector<fs::path>{});
    return ui::editor(std::move(*save), file, std::move(n), look);
}

void draw_at(ui::editor& e, const ui::theme& look, const std::string& context) {
    for (const auto& [w, h] : sizes) {
        ui::surface s(w, h, look);
        e.draw(s);
        check_screen(s, context + " " + std::to_string(w) + "x" + std::to_string(h));
    }
}

void every_view(const fs::path& file) {
    for (const bool unicode : {true, false}) {
        ui::theme look;
        look.unicode = unicode;
        auto e = make(file, look);
        auto& c = e.state();
        for (std::size_t section = 0; section < sections().size(); ++section) {
            const auto context = file.string() + " " + sections()[section];
            e.key('1' + static_cast<int>(section));
            auto& v = e.screen(section);
            draw_at(e, look, context);
            // Nothing is drawn outside the body.
            for (const auto& [w, h] : sizes) {
                ui::surface s(w, h, look);
                const ui::rect body{2, 0, h - 5, std::min(w, 140)};
                v.draw(s, body, c);
                for (int y = 0; y < h; ++y)
                    for (int x = 0; x < w; ++x)
                        if (y < body.y || y >= body.y + body.h || x >= body.x + body.w)
                            CHECK(s.at(y, x).ch == U' ', context + " outside at " + std::to_string(y));
            }
            // Every field that can be set is in the order, once, and can be put under the cursor.
            const auto order = v.order(c);
            const std::set<std::string> listed(order.begin(), order.end());
            CHECK(listed.size() == order.size(), context);
            for (const auto& f : c.fields) {
                if (f.section != sections()[section] || !f.set || f.kind == field_kind::place)
                    continue;
                if (f.section == "Expedition" && f.idle && f.idle())
                    continue;
                CHECK(listed.contains(f.key), context + " " + f.key);
                CHECK(v.reveal(f.key, c), context + " " + f.key);
                const auto* now = v.current(c);
                CHECK(now && now->key == f.key, context + " " + f.key);
                ui::surface s(80, 24, look);
                e.draw(s);
                // The cursor is in sight.
                bool pointer = false;
                for (int y = 2; y < 21; ++y)
                    for (int x = 0; x < 80; ++x)
                        pointer |= s.at(y, x).chip && y > 2;
                CHECK(pointer, context + " no cursor for " + f.key);
            }
            // Arrows never change anything.
            for (const int k : {key::up, key::down, key::left, key::right, key::page_down, key::page_up, key::end,
                                key::home})
                for (int i = 0; i < 40; ++i) {
                    e.key(k);
                    if (section == 2 || section == 4)
                        CHECK(v.current(c) != nullptr, context + " cursor on a gap");
                }
            for (const auto& f : c.fields)
                CHECK(!c.changed(f), context + " an arrow changed " + f.key);
        }
        // The popups.
        for (const int k : {'?', 'p'}) {
            e.key(k);
            CHECK(e.popup_open(), file.string());
            draw_at(e, look, file.string() + " popup");
            e.key(key::escape);
            CHECK(!e.popup_open(), file.string());
        }
        // Find marks and jumps, and changes nothing.
        e.key('1');
        for (const char k : std::string("/water"))
            e.key(k);
        draw_at(e, look, file.string() + " find");
        e.key(key::enter), e.key('n'), e.key('N'), e.key(key::escape);
        const auto* on = e.screen(e.section()).current(e.state());
        CHECK(on != nullptr, file.string());
    }
}

void change_undo_write(const fs::path& original, const fs::path& dir) {
    const ui::theme look;
    const auto copy = dir / "EDIT.SAV";
    fs::copy_file(original, copy, fs::copy_options::overwrite_existing);
    const auto before = *read_file(copy);
    auto e = make(copy, look);
    auto& c = e.state();
    auto* fuel = c.by_key("fuel");
    const int was = fuel->get(), other = was == 0 ? 1 : 0;
    e.key('1'), e.key(key::home);
    e.key(key::enter);
    for (const char k : std::to_string(other))
        e.key(k);
    e.key(key::enter);
    CHECK(fuel->get() == other && c.changed(*fuel), original.string());
    e.key('u');
    CHECK(fuel->get() == was, original.string());
    e.key('U');
    CHECK(fuel->get() == other, original.string());
    e.key('r');
    CHECK(fuel->get() == was, original.string());
    e.key('u');
    // Writing shows the changes first; Esc holds back.
    e.key('w');
    CHECK(e.popup_open(), original.string());
    draw_at(e, look, original.string() + " write");
    e.key(key::escape);
    CHECK(*read_file(copy) == before, original.string());
    e.key('w'), e.key('w');
    CHECK(*read_file(copy) != before, original.string());
    auto written = save_file::open(copy);
    CHECK(written && (*written)->get(supply::fuel) == other, original.string());
    // A file changed meanwhile is only overwritten on "y".
    e.key('1'), e.key(key::down), e.key('+');
    if (auto* f = c.by_key("missiles"); f && c.changed(*f)) {
        if (std::FILE* out = std::fopen(copy.c_str(), "ab")) {
            std::fputc(0, out);
            std::fclose(out);
        }
        const auto meanwhile = *read_file(copy);
        e.key('w'), e.key('w');
        CHECK(e.popup_open(), original.string());
        e.key('n');
        CHECK(*read_file(copy) == meanwhile, original.string());
        e.key('w'), e.key('w'), e.key('y');
        CHECK(*read_file(copy) != meanwhile, original.string());
    }
    e.key('q');
    CHECK(e.done(), original.string());
}

void spit(const fs::path& file, const std::string& bytes) {
    std::ofstream(file, std::ios::binary) << bytes;
}

// What is carried is on the Expedition screen once it is held, whatever the cluster, and can be put down again.
void carried_items(const fs::path& original, const fs::path& dir) {
    const auto context = original.string() + " carried";
    const auto file = dir / ("carried" + original.extension().string());
    auto save = save_file::open(original);
    const bool second = (*save)->hyperspeed();
    (*save)->set_species_byte(10, 14, 1);
    if (second)
        (*save)->set_species_byte(28, 13, 1), (*save)->set_species_byte(23, 13, 1);
    spit(file, (*save)->bytes());
    const ui::theme look{};
    auto e = make(file, look);
    auto& c = e.state();
    const auto current = [&] { return e.screen(5).current(c); };
    e.key('6');
    CHECK(e.screen(5).reveal("circuit", c), context);
    draw_at(e, look, context);
    e.key('0');
    CHECK(c.by_key("circuit")->get() == 0, context);
    draw_at(e, look, context);
    if (second) {
        e.key(key::down), e.key(' ');
        CHECK(current() && current()->key == "trade-permit" && current()->get() == 0, context);
        e.key(key::down), e.key(' ');
        CHECK(current() && current()->key == "trajans" && current()->get() == 0, context);
    }
    e.key(key::left);
    CHECK(!current() || current()->key == "goals" || current()->section != "Expedition" ||
              current()->group != "Carried",
          context);
    e.key(key::right);
    CHECK(current() && current()->key == "circuit", context);
}

// o goes to the list of saved games, asking first if something is unwritten; going back finds everything as it was.
void open_another(const fs::path& original, const fs::path& dir) {
    const auto context = original.string() + " another";
    const auto file = dir / ("another" + original.extension().string());
    fs::copy_file(original, file, fs::copy_options::overwrite_existing);
    const ui::theme look{};
    auto e = make(file, look);
    e.key('o');
    CHECK(e.wants_another() && e.path() == file, context);
    e.resume();
    CHECK(!e.done() && !e.wants_another(), context);
    e.key('1'), e.key(key::down), e.key('+');
    const auto held = e.state().save.bytes();
    e.key('o');
    CHECK(e.popup_open() && !e.done(), context);
    draw_at(e, look, context);
    e.key('n');
    CHECK(!e.popup_open() && !e.done(), context);
    e.key('o'), e.key('y');
    CHECK(e.wants_another(), context);
    e.resume("could not be read");
    CHECK(!e.done() && e.message() == "could not be read" && e.state().save.bytes() == held, context);
    // Writing first goes on to the list; quitting afterwards quits.
    e.key('o'), e.key('w'), e.key('w');
    CHECK(e.wants_another() && *read_file(file) == held, context);
    e.resume();
    e.key('q');
    CHECK(e.done() && !e.wants_another(), context);
}

// R reads what is on disk now, asking first if something would be lost.
void read_again(const fs::path& original, const fs::path& dir) {
    const auto context = original.string() + " reload";
    const auto file = dir / ("again" + original.extension().string());
    fs::copy_file(original, file, fs::copy_options::overwrite_existing);
    const ui::theme look{};
    auto e = make(file, look);
    const auto fuel = [&] { return e.state().by_key("fuel")->get(); };
    const auto write_fuel = [&](int value) {
        auto other = save_file::open(file);
        (*other)->set(supply::fuel, value);
        spit(file, (*other)->bytes());
    };
    write_fuel(111);
    e.key('R');
    CHECK(!e.popup_open() && fuel() == 111, context);
    e.state().set(*e.state().by_key("fuel"), 222);
    write_fuel(333);
    e.key('R');
    CHECK(e.popup_open(), context);
    e.key('n');
    CHECK(fuel() == 222, context);
    e.key('R');
    e.key('y');
    CHECK(!e.popup_open() && fuel() == 333, context);
    e.key('u');
    CHECK(fuel() == 333, context);
    spit(file, "not a saved game");
    e.key('R');
    CHECK(fuel() == 333, context);
    draw_at(e, look, context);
}

// Into a system, into a body, a planet changed and taken back; the list of bodies changes only the mining.
void body_pages(const fs::path& original, const fs::path& dir) {
    const auto context = original.string() + " bodies";
    const auto file = dir / ("bodies" + original.extension().string());
    fs::copy_file(original, file, fs::copy_options::overwrite_existing);
    const ui::theme look{};
    auto e = make(file, look);
    auto& c = e.state();
    const auto current = [&] { return e.screen(3).current(c); };
    e.key('4'), e.key(key::right), e.key(key::down), e.key(key::down);
    const auto* in_list = current();
    CHECK(!in_list || in_list->where.part == body_part::mining, context);
    e.key(key::enter);
    auto* planet = current();
    CHECK(planet && planet->where.part == body_part::planet && planet->where.body == 0, context);
    if (!planet)
        return;
    const auto before = c.save.bytes();
    e.key('0');
    CHECK(planet->get() == no_planet, context);
    e.key('+');
    CHECK(planet->get() == terrestrial, context);
    e.key(key::down), e.key(key::down), e.key(key::down), e.key('+'), e.key(key::down);
    CHECK(current() && current()->where.part == body_part::mining, context);
    e.key(' ');
    draw_at(e, look, context);
    e.key(key::left);
    CHECK(current() && current()->where.part == body_part::mining, context);
    draw_at(e, look, context);
    for (int i = 0; i < 20; ++i)
        e.key('u');
    CHECK(c.save.bytes() == before, context);

    // The Expedition's colony line goes to a colony site's body.
    auto* first = c.by_key(e.screen(3).order(c).at(2));
    CHECK(first && first->where.part == body_part::planet, context);
    if (!first)
        return;
    const int star = first->where.star;
    const auto stem = first->key.substr(0, first->key.find(".planet."));
    c.set(*first, terrestrial);
    c.set(*c.by_key(stem + ".deposit.1.type"), colony_site);
    CHECK(c.save.deposit(star, 0) == colony_site, context);
    e.key('6');
    for (int i = 0; i < 10; ++i)
        e.key(key::up);
    for (int i = 0; i < 5; ++i)
        e.key(key::down);
    e.key(key::enter);
    const auto* there = e.section() == 3 ? e.screen(3).current(c) : nullptr;
    CHECK(there && there->where.part == body_part::mining &&
              (c.save.deposit(there->where.star, there->where.body) & 0x0f) == colony_site,
          context);
}

void random_keys(const fs::path& original, const fs::path& dir) {
    ui::theme look;
    const auto copy = dir / "RANDOM.SAV";
    fs::copy_file(original, copy, fs::copy_options::overwrite_existing);
    auto e = make(copy, look);
    std::mt19937 dice(7);
    std::vector<int> keys{key::up, key::down, key::left, key::right, key::page_up, key::page_down, key::home, key::end,
                          key::enter, key::escape, key::tab, key::backtab, key::backspace};
    for (const char c : std::string("123456+-+-[] m0rac/nNpuUwR?qyhjklgGfe5 t5t"))
        keys.push_back(c);
    for (int i = 0; i < 30000 && !e.done(); ++i) {
        // (Quitting ends the run, so a "y" is not given to the question.)
        int k = keys[dice() % keys.size()];
        if (k == 'q' || k == 'y')
            k = key::down;
        e.key(k);
        if (i % 13 == 0) {
            ui::surface s(70 + static_cast<int>(dice() % 90), 20 + static_cast<int>(dice() % 30), look);
            e.draw(s);
            ui::surface back(100, 30, look);
            e.draw(back);
        }
    }
    CHECK(problems(e.state().save).empty() || !e.state().save.has_ship(), original.string());
}

} // namespace

int main() {
    const char* folders = std::getenv("SS_EDIT_SAVES");
    if (!folders) {
        std::puts("SS_EDIT_SAVES is not set");
        return 2;
    }
    const auto dir = fs::temp_directory_path() / "ss_edit_ui_tests";
    int tried = 0;
    const std::string all = folders;
    std::vector<found_save> found;
    for (std::size_t at = 0; at <= all.size();) {
        const auto end = std::min(all.find(':', at), all.size());
        std::error_code ec;
        for (const auto& entry : fs::directory_iterator(all.substr(at, end - at), ec)) {
            const auto file = entry.path().filename().string();
            if ((!file.contains(".SAV") && !file.ends_with(".json")) || !save_file::open(entry.path()))
                continue;
            fs::remove_all(dir);
            fs::create_directories(dir);
            every_view(entry.path()); // (reads only: nothing here writes)
            change_undo_write(entry.path(), dir);
            read_again(entry.path(), dir);
            open_another(entry.path(), dir);
            carried_items(entry.path(), dir);
            body_pages(entry.path(), dir);
            random_keys(entry.path(), dir);
            found.push_back({entry.path(), "", false, true, "Cicisbeo Home", entry.last_write_time()});
            ++tried;
        }
        at = end + 1;
    }
    for (const bool unicode : {true, false}) {
        ui::theme look;
        look.unicode = unicode;
        ui::picker list(found);
        for (const auto& [w, h] : sizes) {
            ui::surface s(w, h, look);
            list.draw(s);
        }
        list.key(key::down), list.key(key::enter);
        CHECK(list.done() && !list.chosen().empty(), "picker");
    }
    std::printf("%d saved games drawn and driven, %d failures\n", tried, failures);
    return tried > 0 && failures == 0 ? 0 : 1;
}
