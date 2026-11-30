#include "editor.h"

#include <algorithm>

namespace ss_edit::ui {

namespace {

std::size_t section_index(const std::string& name) {
    const auto& list = sections();
    return static_cast<std::size_t>(std::find(list.begin(), list.end(), name) - list.begin());
}

} // namespace

void too_small(surface& s, const std::string& held) {
    const int mid = s.height() / 2;
    const auto line = [&](int y, const std::string& text, role r) {
        s.put(y, std::max(0, (s.width() - columns(text)) / 2), text, r);
    };
    line(mid - 3, "The window is too small for ss-edit.", role::warn);
    line(mid - 1, "Needs 80 x 24.  Now " + std::to_string(s.width()) + " x " + std::to_string(s.height()) + ".",
         role::text);
    if (!held.empty()) {
        line(mid + 1, "Make it larger to go on. Nothing is lost:", role::text);
        line(mid + 2, held, role::changed);
    }
    line(mid + 4, "q Quit", role::dim);
}

editor::editor(std::unique_ptr<save_file> save, std::filesystem::path path, names n, const theme& look)
    : save_(std::move(save)), path_(std::move(path)), names_(std::move(n)), look_(look), loaded_(save_->bytes()) {
    build();
    if (const auto trouble = problems(*save_); !trouble.empty())
        say("Note: " + trouble.front(), role::warn);
    else if (!names_.from_game)
        say("Names are generic. Use --names-from with a port save, or --data with the game files.", role::warn);
}

void editor::build() {
    fields_ = fields_of(*save_, names_);
    read_disk();
    context_ = std::make_unique<context>(context{
        *save_, names_, fields_, on_disk_, look_, {}, [this](field& f, int v) { set(f, v); },
        [this](std::string text, role r) { say(std::move(text), r); }, [this](const std::string& k) { go(k); }});
    views_ = {make_supplies(*context_), make_engine(*context_), make_spares(*context_),
              make_systems(*context_),  make_species(*context_),  make_expedition(*context_)};
}

void editor::reload() {
    if (!changed()) {
        reload_now();
        return;
    }
    const int n = changes_in("");
    open(make_message(
        "Read the File Again?", role::warn,
        {{{n == 1   ? std::string("1 change has not been written and would be lost.")
           : n == 0 ? std::string("The changes not yet written would be lost.")
                    : std::to_string(n) + " changes have not been written and would be lost."}},
         {}},
        key_line({{"y", "Read Again"}, {"n", "Keep Them (Esc)"}}),
        [this](int k) -> outcome {
            if (k == 'y' || k == 'Y')
                return {true, [this] { reload_now(); }};
            return {true, {}};
        }));
}

// The file as it now is on disk takes the place of what is held: the cursor of each screen stays on its line, and
// there is nothing to undo.
void editor::reload_now() {
    const auto name = path_.filename().string();
    const auto bytes = read_file(path_);
    if (!bytes) {
        say(bytes.error().message, role::bad);
        return;
    }
    const bool altered = *bytes != loaded_;
    auto fresh = save_file::parse(*bytes);
    if (!fresh) {
        say("Not read: " + fresh.error().message + ". What was held is still here.", role::bad);
        return;
    }
    if ((*fresh)->original_format() != save_->original_format() || (*fresh)->hyperspeed() != save_->hyperspeed()) {
        say(name + " is now a save of another kind. Press o to open it again.", role::bad);
        return;
    }
    std::vector<std::string> at;
    for (const auto& v : views_) {
        const auto* f = v->current(*context_);
        at.push_back(f ? f->key : std::string());
    }
    const auto find = context_->find;
    if (auto read = save_->restore(*bytes); !read) {
        say("Not read: " + read.error().message, role::bad);
        return;
    }
    loaded_ = save_->bytes();
    undo_.clear(), redo_.clear();
    if (!save_->item_names().empty()) {
        auto tables = std::move(names_.tables);
        names_ = names::of(*save_, {});
        names_.tables = std::move(tables);
    }
    build();
    context_->find = find;
    for (std::size_t i = 0; i < views_.size(); ++i)
        if (!at[i].empty() && context_->by_key(at[i]))
            views_[i]->reveal(at[i], *context_);
    say(altered ? "Read " + name + " again." : name + " has not changed on disk.", role::good);
}

void editor::read_disk() {
    on_disk_.clear();
    if (auto old = save_file::parse(loaded_))
        for (auto& f : fields_of(**old, names_))
            on_disk_[f.key] = f.get();
}

int editor::changes_in(const std::string& section) const {
    int n = 0;
    for (const auto& f : fields_)
        if (f.kind != field_kind::status && (section.empty() || f.section == section) && context_->changed(f))
            ++n;
    return n;
}

void editor::remember(std::string bytes) {
    undo_.push_back(std::move(bytes));
    if (undo_.size() > 200)
        undo_.erase(undo_.begin());
    redo_.clear();
}

void editor::set(field& f, int value) {
    if (!f.set) {
        say("This line only shows how things stand.");
        return;
    }
    if (value == f.get())
        return;
    if (const auto why = f.why_not(value); !why.empty()) {
        say(why + ".", role::warn);
        return;
    }
    remember(save_->bytes());
    f.set(value);
    refresh_fields(fields_);
}

void editor::go(const std::string& wanted) {
    const auto* f = context_->by_key(wanted);
    if (!f)
        return;
    const auto s = section_index(f->section);
    if (s < views_.size() && views_[s]->reveal(wanted, *context_))
        section_ = s;
}

void editor::travel(std::vector<std::string>& from, std::vector<std::string>& to, bool undoing) {
    if (from.empty()) {
        say(undoing ? "Nothing to undo." : "Nothing to redo.");
        return;
    }
    std::vector<int> before;
    for (const auto& f : fields_)
        before.push_back(f.get());
    const auto now = save_->bytes();
    if (auto back = save_->restore(from.back()); !back) {
        say(back.error().message, role::bad);
        return;
    }
    from.pop_back();
    to.push_back(now);
    refresh_fields(fields_);
    std::vector<const field*> different;
    for (std::size_t i = 0; i < fields_.size(); ++i)
        if (fields_[i].kind != field_kind::status && fields_[i].get() != before[i])
            different.push_back(&fields_[i]);
    if (different.empty())
        return;
    go(different.front()->key);
    const std::string verb = undoing ? "Undone" : "Redone";
    if (different.size() == 1) {
        const auto& f = *different.front();
        say(verb + ": " + f.group + " " + std::string(look_.sign(glyph::dot)) + " " + f.label + " is " +
            f.show(f.get()) + (undoing ? " again." : "."));
    } else {
        say(verb + ": " + std::to_string(different.size()) + " values.");
    }
}

void editor::step(field& f, int by) {
    const int value = f.get();
    if (f.kind == field_kind::yes_no) {
        set(f, value ? 0 : 1);
        return;
    }
    if (!f.choices.empty()) {
        int at = -1;
        for (std::size_t i = 0; i < f.choices.size(); ++i)
            if (f.choices[i].value == value)
                at = static_cast<int>(i);
        const int next = std::clamp(at + (by > 0 ? 1 : -1), 0, static_cast<int>(f.choices.size()) - 1);
        set(f, f.choices[static_cast<std::size_t>(next)].value);
        return;
    }
    // (A value already out of range is not forced into it by a step.)
    set(f, std::clamp(value + by, std::min(f.min, value), std::max(f.max, value)));
}

void editor::edit(field& f) {
    const auto at = accent(section_index(f.section));
    const auto dot = std::string(look_.sign(glyph::dot));
    const auto it = on_disk_.find(f.key);
    const int was = it == on_disk_.end() ? f.get() : it->second;
    const std::string key = f.key;
    const auto chosen = [this, key](int value) {
        if (auto* target = context_->by_key(key))
            set(*target, value);
    };
    if (!f.choices.empty()) {
        pick_setup p;
        p.title = f.group + " " + dot + " " + f.label;
        p.accent = at;
        for (std::size_t i = 0; i < f.choices.size(); ++i) {
            const auto& c = f.choices[i];
            option o{c.name, role::text, {}};
            if (f.kind == field_kind::slot) {
                if (c.value < 0) {
                    o.colour = role::bad;
                    o.after.push_back({std::string(look_.sign(glyph::damaged)), role::bad, false, 24});
                } else if (c.value == 0) {
                    o.colour = role::off;
                    o.after.push_back({std::string(look_.sign(glyph::nothing)), role::off, false, 24});
                } else {
                    o.colour = c.value >= 3 ? role::tier3 : c.value == 2 ? role::tier2 : role::tier1;
                    std::string pips;
                    for (int t = 1; t <= f.where.tiers; ++t)
                        pips += look_.sign(t <= c.value ? glyph::pip : glyph::pip_empty);
                    o.after.push_back({pips, o.colour, false, 24});
                    o.after.push_back({"Tier " + std::to_string(c.value), role::dim, false, 29});
                }
            }
            if (c.value == was && was != f.get())
                o.after.push_back({"Was", role::dim, false, 37});
            if (c.value == f.get())
                p.start = static_cast<int>(i);
            p.options.push_back(std::move(o));
        }
        p.chosen = [values = f.choices, chosen](int i) { chosen(values[static_cast<std::size_t>(i)].value); };
        open(make_pick(std::move(p)));
        return;
    }
    number_setup n;
    n.title = f.label;
    if (f.where.species >= 0 || f.where.component >= 0)
        n.title = f.group + " " + dot + " " + f.label;
    n.accent = at;
    n.range = std::to_string(f.min) + " to " + std::to_string(f.max) + ".  m gives " + std::to_string(f.top) + ".";
    n.now = "Now " + f.show(f.get()) + (was != f.get() ? ", was " + f.show(was) : "");
    n.read = [this, key](const std::string& text) -> std::optional<int> {
        const auto* target = context_->by_key(key);
        return target ? target->read(text) : std::nullopt;
    };
    n.chosen = chosen;
    open(make_number(std::move(n)));
}

bool editor::value_key(int k, field& f) {
    switch (k) {
    case '+':
    case '=':
    case '-':
    case '_':
    case '[':
    case ']':
    case ' ':
    case 'm':
    case '0':
    case 'r':
    case key::enter: break;
    default: return false;
    }
    if (!f.set) {
        say("This line only shows how things stand.");
        return true;
    }
    if (f.closed)
        if (const auto why = f.closed(); !why.empty()) {
            say(why + ".", role::warn);
            return true;
        }
    const int value = f.get();
    switch (k) {
    case '+':
    case '=': step(f, 1); break;
    case '-':
    case '_': step(f, -1); break;
    case '[':
    case ']':
        if (f.kind == field_kind::number)
            step(f, k == '[' ? -10 : 10);
        break;
    case ' ':
        if (f.kind == field_kind::yes_no) {
            set(f, value ? 0 : 1);
        } else if (!f.choices.empty()) {
            std::size_t at = f.choices.size() - 1;
            for (std::size_t i = 0; i < f.choices.size(); ++i)
                if (f.choices[i].value == value)
                    at = i;
            set(f, f.choices[(at + 1) % f.choices.size()].value);
        }
        break;
    case 'm':
        if (f.where.body >= 0 && f.where.part != body_part::mining)
            break; // (no planet or deposit is the most)
        if (f.key == "panels")
            set(f, 0);
        else
            set(f, f.choices.empty() ? f.top : f.choices.back().value);
        break;
    case '0':
        if (f.kind == field_kind::deposit ||
            (f.where.body >= 0 && (f.where.part == body_part::planet || f.where.part == body_part::deposit)))
            set(f, f.choices.front().value); // (nothing there: a choice's 0 is not it)
        else if (f.kind == field_kind::slot || f.kind == field_kind::yes_no || f.key == "panels" ||
                 (f.choices.empty() && f.min <= 0))
            set(f, 0);
        break;
    case 'r':
        if (const auto it = on_disk_.find(f.key); it != on_disk_.end())
            set(f, it->second);
        break;
    default: edit(f); break;
    }
    return true;
}

std::vector<text_line> editor::change_lines(const std::vector<ss_edit::change>& list) const {
    int label = 0, before = 0;
    const auto dot = " " + std::string(look_.sign(glyph::dot)) + " ";
    for (const auto& c : list) {
        label = std::max(label, columns(c.group + dot + c.label));
        before = std::max(before, columns(c.before));
    }
    label = std::min(label, 46);
    std::vector<text_line> out;
    std::string section;
    for (const auto& c : list) {
        if (c.section != section) {
            section = c.section;
            const auto n = section_index(section);
            out.push_back({{std::to_string(n + 1) + " " + section, accent(n), true}});
        }
        const int at = 2 + label + 3;
        auto what = c.group + dot + c.label;
        if (columns(what) > label)
            what = c.label;
        out.push_back({{what, role::text, false, 2},
                       {c.before, role::dim, false, at},
                       {std::string(look_.sign(glyph::arrow)), role::faint, false, at + before + 2},
                       {c.after, role::changed, false, at + before + 5}});
    }
    return out;
}

void editor::preset_menu() {
    open(make_presets([this](int i) {
        if (presets()[static_cast<std::size_t>(i)].wants_species)
            species_menu(i);
        else
            run_preset(i, 0);
    }));
}

void editor::species_menu(int preset) {
    pick_setup p;
    p.title = presets()[static_cast<std::size_t>(preset)].title + ": Which Species?";
    p.accent = role::acc_species;
    p.counted = true;
    std::vector<int> numbers;
    for (const bool here : {true, false})
        for (int r = 2; r < 2 + species_count(*save_); ++r)
            if (species_here(*save_, names_, r) == here) {
                option o{names_.species_name(r), role::text, {}};
                if (here)
                    o.after.push_back({"In This Cluster", role::dim, false, 16});
                p.options.push_back(std::move(o));
                numbers.push_back(r);
            }
    p.chosen = [this, preset, numbers](int i) { run_preset(preset, numbers[static_cast<std::size_t>(i)]); };
    open(make_pick(std::move(p)));
}

void editor::run_preset(int index, int species) {
    const auto& p = presets()[static_cast<std::size_t>(index)];
    const auto before = save_->bytes();
    auto said = apply_preset(*save_, names_, p.id, species);
    if (!said) {
        (void)save_->restore(before);
        say(said.error().message, role::bad);
        return;
    }
    const bool altered = save_->bytes() != before;
    refresh_fields(fields_);
    std::vector<ss_edit::change> list;
    if (altered) {
        remember(before);
        if (auto old = save_file::parse(before))
            list = changes(**old, *save_, names_);
        std::erase_if(list, [this](const ss_edit::change& c) {
            const auto* f = context_->by_key(c.key);
            return f && f->kind == field_kind::status;
        });
    }
    std::vector<text_line> lines;
    lines.push_back({{!altered ? std::string("Nothing needed changing.")
                               : std::to_string(list.size()) + (list.size() == 1 ? " value changed." : " values changed.")}});
    lines.push_back({});
    for (auto& l : change_lines(list))
        lines.push_back(std::move(l));
    if (!said->empty())
        lines.push_back({});
    for (const auto& text : *said)
        lines.push_back({{text}});
    const auto title = p.title;
    open(make_message(
        title + ": Applied", role::popup, std::move(lines),
        altered ? key_line({{"Enter", "Keep"}, {"u", "Undo"}}) : key_line({{"Enter", "Close"}}),
        [this, title, altered](int k) -> outcome {
            if (k == 'u' && altered)
                return {true, [this] { travel(undo_, redo_, true); }};
            if (k == key::enter || k == key::escape || k == 'q')
                return {true, [this, title, altered] {
                            if (altered)
                                say(title + " applied. Press w to write it.");
                        }};
            return {};
        },
        76));
}

void editor::write() {
    if (!changed()) {
        say("Nothing has changed.");
        if (leave_after_)
            done_ = true;
        return;
    }
    auto before = save_file::parse(loaded_);
    if (!before) {
        say(before.error().message, role::bad);
        return;
    }
    auto list = changes(**before, *save_, names_);
    std::erase_if(list, [this](const ss_edit::change& c) {
        const auto* f = context_->by_key(c.key);
        return f && f->kind == field_kind::status;
    });
    const auto name = path_.filename().string();
    std::vector<text_line> lines;
    const std::string rest = save_->original_format() ? "Every other byte of the file stays as it is."
                                                      : "The rest of the save stays as it is.";
    lines.push_back({{(list.empty() ? std::string("No listed value differs, but the file's bytes do. ")
                                    : std::to_string(list.size()) +
                                          (list.size() == 1 ? " value will change. " : " values will change. ")) +
                      rest}});
    lines.push_back({});
    for (auto& l : change_lines(list))
        lines.push_back(std::move(l));
    lines.push_back({});
    lines.push_back({{"The old file is kept beside it as " + name + ".ss-edit-TIME.bak."}});
    lines.push_back({{"Load it in the game before the game saves over it.", role::dim}});
    const hints foot = lines.size() > static_cast<std::size_t>(16)
                           ? hints{{"w", "Write"}, {"Esc", "Hold Back"}, {"Up/Down", "Scroll"}}
                           : hints{{"w", "Write"}, {"Esc", "Hold Back"}};
    open(make_message("Write " + name + "?", role::popup, std::move(lines), key_line(foot),
                      [this](int k) -> outcome {
                          if (k == 'w' || k == key::enter)
                              return {true, [this] { commit(false); }};
                          if (k == key::escape || k == 'q' || k == 'n')
                              return {true, [this] {
                                          leave_after_ = false;
                                          say("Not written.");
                                      }};
                          return {};
                      },
                      80));
}

void editor::commit(bool force) {
    auto done = write_save_file(*save_, path_, loaded_, force);
    if (!done && !force && done.error().message.find("has changed since") != std::string::npos) {
        const auto name = path_.filename().string();
        open(make_message(
            "The File Has Changed", role::warn,
            {{{name + " changed on disk after it was opened here."}},
             {{"A running game may have saved over it."}},
             {},
             {{"Overwriting puts your version in its place: the file as it was"}},
             {{"when you opened it, with your changes. What was written since"}},
             {{"is kept only in the .bak copy."}}},
            key_line({{"y", "Overwrite Anyway"}, {"n", "Hold Back (Esc)"}}),
            [this](int k) -> outcome {
                if (k == 'y' || k == 'Y')
                    return {true, [this] { commit(true); }};
                return {true, [this] {
                            leave_after_ = false;
                            say("Not written. R reads what is there now.", role::warn);
                        }};
            }));
        return;
    }
    if (!done) {
        leave_after_ = false;
        say(done.error().message, role::bad);
        return;
    }
    loaded_ = save_->bytes();
    read_disk();
    say("Written. Load it in the game before the game saves over it. Old file: " + done->filename().string(),
        role::good);
    if (leave_after_)
        done_ = true;
}

void editor::quit(bool another) {
    another_ = another;
    if (!changed()) {
        done_ = true;
        return;
    }
    const int n = changes_in("");
    open(make_message(
        another ? "Open Another Without Writing?" : "Leave Without Writing?", role::warn,
        {{{n == 1   ? std::string("1 change has not been written.")
           : n == 0 ? std::string("The file's changes have not been written.")
                    : std::to_string(n) + " changes have not been written."}},
         {}},
        key_line({{"y", another ? "Open Another" : "Leave"}, {"n", "Stay (Esc)"}, {"w", "Write First"}}),
        [this](int k) -> outcome {
            if (k == 'y' || k == 'Y')
                return {true, [this] { done_ = true; }};
            if (k == 'w')
                return {true, [this] {
                            leave_after_ = true;
                            write();
                        }};
            return {true, {}};
        }));
}

void editor::resume(const std::string& why) {
    done_ = another_ = leave_after_ = false;
    if (!why.empty())
        say(why, role::bad);
}

void editor::help() {
    const auto s = [&](glyph g) { return std::string(look_.sign(g)); };
    const bool u = look_.unicode;
    std::vector<text_line> lines;
    const auto head = [&](const char* text) { lines.push_back({{text, role::text, true}}); };
    const auto keys = [&](const std::string& k, const char* what) {
        lines.push_back({{k, role::acc_plain, true, 2}, {what, role::text, false, 22}});
    };
    head("Move");
    keys(u ? "↑ ↓ ← →   k j h l" : "Arrows    k j h l", "Move; between cells and panes");
    keys("PgUp PgDn", "A page; a group");
    keys("Home End   g G", "First, last");
    keys("1 to 6", "A section");
    keys("Tab  Shift-Tab", "Next, previous section");
    keys("/  then n N", "Find, next, back");
    lines.push_back({});
    head("Change");
    keys("+ -   (= _)", "One step up or down");
    keys("[ ]", "Ten up or down");
    keys("Space", "Yes/No; the next choice");
    keys("Enter", "Type a number; pick from a list");
    keys("m", "The most the game gives; the best");
    keys("0", "Zero, empty, no");
    keys("r", "Back to what the file holds");
    keys("a  c", "Systems: ship here, course here");
    keys("t", "Species: what it trades");
    lines.push_back({});
    head("File");
    keys("w", "Write (shows the changes first)");
    keys("R", "Read the file again from disk");
    keys("o", "Open another saved game");
    keys("u   U", "Undo, redo");
    keys("p", "Presets");
    keys("q", "Quit");
    keys("Ctrl-L", "Draw the screen again");
    lines.push_back({});
    head("Signs");
    lines.push_back({{s(glyph::changed), role::changed, true, 2}, {"Changed, not yet written", role::text, false, 22}});
    lines.push_back({{s(glyph::pip), role::good, false, 2},
                     {" Working  ", role::text},
                     {s(glyph::not_working), role::warn},
                     {" Not Working  ", role::text},
                     {s(glyph::damaged), role::bad},
                     {" Damaged  ", role::text},
                     {s(glyph::nothing), role::off},
                     {" Empty", role::text}});
    lines.push_back({{s(glyph::pip) + s(glyph::pip) + s(glyph::pip_empty), role::tier2, false, 2},
                     {"Tier 2 of 3", role::text, false, 22}});
    lines.push_back({{s(glyph::yes), role::good, false, 2},
                     {" Yes  ", role::text},
                     {s(glyph::no), role::off},
                     {" No", role::text}});
    lines.push_back({{"R W O M", role::res_radioactive, false, 2},
                     {"A deposit (by its first letter)", role::text, false, 22}});
    lines.push_back({{"r w o m", role::mined, false, 2}, {"A deposit already mined", role::text, false, 22}});
    lines.push_back({{s(glyph::colony_site), role::colony_site, false, 2},
                     {" Colony Site  ", role::text},
                     {s(glyph::colony), role::colony},
                     {" Colony  ", role::text},
                     {s(glyph::ship), role::ship},
                     {" Ship  ", role::text},
                     {s(glyph::arrow), role::course},
                     {" Course", role::text}});
    lines.push_back({});
    lines.push_back({{"Command line: every line has a key, shown at the bottom left. Try"}});
    lines.push_back({{"ss-edit set FILE fuel=500", role::acc_plain, true, 2}});
    lines.push_back({{"If the columns do not line up, start with --ascii.", role::dim}});
    open(make_message("Keys and Signs", role::popup, std::move(lines),
                      key_line({{"Up/Down", "Scroll"}, {"Esc", "Close"}}),
                      [](int) -> outcome { return {true, {}}; }, 76));
}

std::vector<std::size_t> editor::matches_in(std::size_t section) const {
    std::vector<std::size_t> out;
    const auto order = views_[section]->order(*context_);
    for (std::size_t i = 0; i < order.size(); ++i)
        if (const auto* f = context_->by_key(order[i]); f && context_->matches(*f))
            out.push_back(i);
    return out;
}

bool editor::jump(int direction, bool include_here) {
    auto& v = *views_[section_];
    const auto order = v.order(*context_);
    const auto list = matches_in(section_);
    if (list.empty())
        return false;
    std::size_t here = 0;
    if (const auto* f = v.current(*context_)) {
        const auto it = std::find(order.begin(), order.end(), f->key);
        if (it != order.end())
            here = static_cast<std::size_t>(it - order.begin());
    }
    std::size_t target = direction > 0 ? list.front() : list.back();
    if (direction > 0) {
        for (const auto m : list)
            if (m > here || (include_here && m == here)) {
                target = m;
                break;
            }
    } else {
        for (auto it = list.rbegin(); it != list.rend(); ++it)
            if (*it < here) {
                target = *it;
                break;
            }
    }
    v.reveal(order[target], *context_);
    return true;
}

std::string editor::match_report() const {
    const auto here = matches_in(section_);
    std::string out, elsewhere;
    if (!here.empty()) {
        std::size_t n = 1;
        if (const auto* f = views_[section_]->current(*context_)) {
            const auto order = views_[section_]->order(*context_);
            for (std::size_t i = 0; i < here.size(); ++i)
                if (order[here[i]] == f->key)
                    n = i + 1;
        }
        out = "Match " + std::to_string(n) + " of " + std::to_string(here.size()) + " here";
    }
    for (std::size_t s = 0; s < views_.size(); ++s)
        if (s != section_)
            if (const auto m = matches_in(s); !m.empty())
                elsewhere += (elsewhere.empty() ? "" : ", ") + std::to_string(m.size()) + " in " + sections()[s];
    if (out.empty() && elsewhere.empty())
        return "Nothing matches.";
    if (out.empty())
        return "None here; " + elsewhere + " (Tab)";
    return elsewhere.empty() ? out : out + "; " + elsewhere;
}

void editor::find_key(int k) {
    const auto next_section = [&] {
        for (std::size_t i = 1; i <= views_.size(); ++i) {
            const auto s = (section_ + i) % views_.size();
            if (!matches_in(s).empty()) {
                section_ = s;
                jump(1, true);
                return;
            }
        }
    };
    if (k == key::enter) {
        finding_ = false;
        if (context_->find.empty())
            typed_.clear();
        return;
    }
    if (k == key::escape) {
        finding_ = false, typed_.clear(), context_->find.clear();
        if (!origin_.empty())
            go(origin_);
        return;
    }
    if (k == key::up || k == key::down) {
        jump(k == key::up ? -1 : 1, false);
        return;
    }
    if (k == key::tab) {
        next_section();
        return;
    }
    if (k == key::backspace) {
        if (!typed_.empty())
            typed_.pop_back();
    } else if (k >= 32 && k < 127) {
        typed_ += static_cast<char>(k);
    } else {
        return;
    }
    // From where the search began, to the first match at or after it.
    if (!origin_.empty())
        go(origin_);
    context_->find = slug(typed_);
    if (!context_->find.empty())
        jump(1, true);
}

void editor::key(int k) {
    if (k < 0 || k == key::redraw)
        return;
    if (small_) {
        if (leaving_small_) {
            leaving_small_ = false;
            done_ = k == 'y' || k == 'Y';
        } else if (k == 'q') {
            another_ = false;
            if (changed())
                leaving_small_ = true;
            else
                done_ = true;
        }
        return;
    }
    if (!popups_.empty()) {
        auto result = popups_.back()->key(k);
        if (result.close)
            popups_.pop_back();
        if (result.then)
            result.then();
        return;
    }
    message_.clear(), message_role_ = role::text;
    if (finding_) {
        find_key(k);
        return;
    }
    auto& v = *views_[section_];
    switch (k) {
    case 'q': quit(false); return;
    case 'o': quit(true); return;
    case 'w': leave_after_ = false, write(); return;
    case 'u': travel(undo_, redo_, true); return;
    case 'U': travel(redo_, undo_, false); return;
    case 'R': reload(); return;
    case 'p': preset_menu(); return;
    case '?': help(); return;
    case '/': {
        finding_ = true, typed_.clear(), context_->find.clear();
        const auto* f = v.current(*context_);
        origin_ = f ? f->key : std::string();
        return;
    }
    case 'n':
    case 'N':
        if (!context_->find.empty()) {
            if (!jump(k == 'n' ? 1 : -1, false))
                for (std::size_t i = 1; i <= views_.size(); ++i) {
                    const auto s = (section_ + i) % views_.size();
                    if (!matches_in(s).empty()) {
                        section_ = s;
                        jump(1, true);
                        break;
                    }
                }
            say("Find: " + typed_ + "   " + match_report());
        }
        return;
    case key::tab: section_ = (section_ + 1) % views_.size(); return;
    case key::backtab: section_ = (section_ + views_.size() - 1) % views_.size(); return;
    default: break;
    }
    if (k >= '1' && k < '1' + static_cast<int>(views_.size())) {
        section_ = static_cast<std::size_t>(k - '1');
        return;
    }
    if (k == key::escape && !context_->find.empty()) {
        context_->find.clear(), typed_.clear();
        return;
    }
    if (v.key(k, *context_))
        return;
    if (auto* f = v.current(*context_))
        value_key(k, *f);
}

void editor::header(surface& s) {
    s.shade(0, 0, s.width(), ground::bar);
    s.put(0, 0, std::string(static_cast<std::size_t>(s.width()), ' '), role::header);
    const int count = changes_in("");
    const bool dirty = changed();
    const std::string right = !dirty    ? std::string("No Changes")
                              : count   ? std::to_string(count) + " Not Written"
                                        : std::string("Changes Not Written");
    int rx = s.width() - 1 - columns(right);
    if (dirty) {
        rx -= 0;
        s.sign(0, rx - 2, glyph::changed, role::changed, true);
    }
    s.put(0, rx, right, dirty ? role::changed : role::dim, dirty);
    const int room = rx - (dirty ? 4 : 2);
    const auto bar = " " + std::string(s.look().sign(glyph::vline)) + " ";
    const auto titles = system_titles(*save_);
    const int here = save_->current_system();
    const std::string at =
        here >= 0 && here < static_cast<int>(titles.size()) ? "At " + titles[static_cast<std::size_t>(here)] : "";
    s.clip({0, 0, 1, std::max(0, room)});
    int x = 1;
    x += s.put(0, x, path_.filename().string(), role::header, true);
    x += s.put(0, x, bar, role::header);
    x += s.put(0, x, save_->hyperspeed() ? "Hyperspeed" : "Lightspeed",
               save_->hyperspeed() ? role::game_hs : role::game_ls, true);
    if (s.width() >= 100) {
        x += s.put(0, x, bar, role::header);
        x += s.put(0, x, save_->original_format() ? "Original .SAV" : "Port Save", role::header);
        x += s.put(0, x, bar, role::header);
        x += s.put(0, x, "Cluster " + std::to_string(save_->cluster()), role::header);
    }
    if (!at.empty()) {
        x += s.put(0, x, bar, role::header);
        s.fit(0, x, std::min(columns(at), std::max(0, room - x)), at, role::header);
    }
    s.unclip();
}

void editor::tabs(surface& s) {
    const int gap = s.width() >= 100 ? 1 : 0;
    int x = 1;
    for (std::size_t i = 0; i < views_.size(); ++i) {
        const bool open_one = i == section_;
        const int start = x++;
        const auto digit = std::to_string(i + 1);
        s.put(1, x, digit, accent(i), true);
        x += 2;
        x += s.put(1, x, sections()[i], role::text, open_one);
        if (!context_->find.empty() && s.width() >= 100)
            if (const auto m = matches_in(i).size())
                x += s.put(1, x, " " + std::to_string(m), role::match);
        if (changes_in(sections()[i]) > 0)
            s.sign(1, x, glyph::changed, role::changed, true);
        x += 2;
        if (open_one)
            s.chip(1, start, x - start, accent(i));
        x += gap;
    }
    if (s.width() >= 100 && x + 10 < s.width() && context_->find.empty()) {
        s.put(1, s.width() - 11, "p", role::acc_plain, true);
        s.put(1, s.width() - 9, "Presets", role::text);
    }
}

void editor::field_line(surface& s, int y) {
    const auto& v = *views_[section_];
    auto* f = views_[section_]->current(*context_);
    const auto bar = " " + std::string(s.look().sign(glyph::vline)) + " ";
    const auto dot = " " + std::string(s.look().sign(glyph::dot)) + " ";
    std::vector<std::pair<std::string, role>> parts;
    if (!f) {
        auto text = v.summary(*context_);
        for (auto at = text.find(" | "); at != std::string::npos; at = text.find(" | ", at + bar.size()))
            text.replace(at, 3, bar);
        s.fit(y, 1, s.width() - 2, text, role::dim);
        return;
    }
    if (!f->set) {
        parts.push_back({f->key, role::acc_plain});
        parts.push_back({"Shown Only", role::dim});
    } else {
        parts.push_back({f->key, accent(section_)});
        if (context_->changed(*f))
            parts.push_back({"Was " + f->show(on_disk_.at(f->key)), role::changed});
        if (f->choices.empty()) {
            parts.push_back({std::to_string(f->min) + " to " + std::to_string(f->max), role::dim});
        } else if (f->choices.size() <= 6) {
            std::string takes = "Takes ";
            for (std::size_t i = 0; i < f->choices.size(); ++i)
                takes += (i ? dot : std::string()) + f->choices[i].name;
            parts.push_back({takes, role::dim});
        }
    }
    std::string note = f->note ? f->note() : std::string();
    if (note.empty() && f->closed)
        note = f->closed();
    if (note.empty() && f->where.component >= 0 && f->kind == field_kind::number)
        note = "m sets " + std::to_string(f->top);
    if (!note.empty())
        parts.push_back({note, role::dim});
    int x = 1;
    for (std::size_t i = 0; i < parts.size(); ++i) {
        if (i)
            x += s.put(y, x, bar, role::faint);
        const int room = s.width() - 1 - x;
        if (room < 4)
            break;
        const int n = std::min(room, columns(parts[i].first));
        s.fit(y, x, n, parts[i].first, parts[i].second);
        x += n;
    }
}

void editor::key_bar(surface& s, int y) {
    hints list;
    if (finding_)
        list = {{"Type", "to Find"},
                {s.look().unicode ? "↑↓" : "^v", "Next and Previous Match"},
                {"Tab", "Next Section With a Match"},
                {"Enter", "Keep"},
                {"Esc", "Clear"}};
    else
        list = views_[section_]->help(*context_);
    const auto width = [](const std::pair<std::string, std::string>& h) { return columns(h.first + " " + h.second) + 2; };
    // Writing and quitting are always kept; the rest give way from the end.
    int room = s.width() - 1;
    if (!finding_)
        for (const auto& h : list)
            if (h.first == "w" || h.first == "q")
                room -= width(h);
    int x = 1;
    bool full = false;
    for (const auto& h : list) {
        const bool kept = !finding_ && (h.first == "w" || h.first == "q");
        if (!kept) {
            if (full || width(h) - 2 > room) {
                full = true;
                continue;
            }
            room -= width(h);
        }
        x += s.put(y, x, h.first, accent(section_), true);
        x += s.put(y, x, " " + h.second, role::dim) + 2;
    }
}

void editor::draw(surface& s) {
    small_ = s.width() < least_width || s.height() < least_height;
    if (small_) {
        const int n = changes_in("");
        if (leaving_small_)
            s.put(s.height() / 2, 0, "Changes not written. Leave? y/n", role::warn);
        else
            too_small(s, changed() ? std::to_string(n) + (n == 1 ? " change is" : " changes are") +
                                         " held, not yet written."
                                   : "");
        return;
    }
    leaving_small_ = false;
    header(s);
    tabs(s);
    const rect body{2, 0, s.height() - 5, std::min(s.width(), 140)};
    s.clip(body);
    views_[section_]->draw(s, body, *context_);
    s.unclip();
    const int fy = s.height() - 3, my = fy + 1;
    if (finding_) {
        field_line(s, fy);
        const auto report = context_->find.empty() ? std::string() : match_report();
        const role r = report == "Nothing matches." ? role::bad : role::text;
        const int n = s.put(my, 1, "Find: " + typed_ + "_", r, true);
        s.fit(my, n + 5, s.width() - n - 6, report, r == role::bad ? r : role::dim);
    } else if (columns(message_) > s.width() - 2) {
        // A long message takes the field line too.
        auto cut = message_.rfind(' ', static_cast<std::size_t>(s.width() - 2));
        if (cut == std::string::npos)
            cut = static_cast<std::size_t>(s.width() - 2);
        s.put(fy, 1, message_.substr(0, cut), message_role_);
        s.fit(my, 1, s.width() - 2, message_.substr(std::min(message_.size(), cut + 1)), message_role_);
    } else {
        field_line(s, fy);
        s.put(my, 1, message_, message_role_);
    }
    key_bar(s, s.height() - 1);
    for (auto& p : popups_)
        p->draw(s);
}

} // namespace ss_edit::ui
