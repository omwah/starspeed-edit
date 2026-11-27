#include "tui.h"

#include <curses.h>

#include <algorithm>
#include <clocale>
#include <optional>

namespace saveed {

namespace fs = std::filesystem;

namespace {

constexpr int key_escape = 27, left_width = 16;

struct screen_guard {
    screen_guard() {
        std::setlocale(LC_ALL, "");
        set_escdelay(25);
        initscr();
        cbreak();
        noecho();
        keypad(stdscr, TRUE);
        curs_set(0);
        if (has_colors()) {
            start_color();
            use_default_colors();
            init_pair(1, COLOR_CYAN, -1);   // headings
            init_pair(2, COLOR_YELLOW, -1); // changed
            init_pair(3, COLOR_RED, -1);    // trouble
        }
    }
    ~screen_guard() { endwin(); }
};

void put(int y, int x, const std::string& text, int width, attr_t attr = A_NORMAL) {
    if (y < 0 || y >= LINES || x >= COLS || width <= 0)
        return;
    width = std::min(width, COLS - x);
    std::string line = text.substr(0, static_cast<std::size_t>(width));
    line.resize(static_cast<std::size_t>(width), ' ');
    attron(attr);
    mvaddstr(y, x, line.c_str());
    attroff(attr);
}

// A list in a box in the middle of the screen; the index chosen, or nothing for Escape.
std::optional<int> choose(const std::string& title, const std::vector<std::string>& lines, int start = 0) {
    int at = std::clamp(start, 0, std::max(0, static_cast<int>(lines.size()) - 1)), top = 0;
    for (;;) {
        std::size_t widest = title.size();
        for (const auto& l : lines)
            widest = std::max(widest, l.size());
        const int w = std::min(static_cast<int>(widest) + 4, COLS - 2);
        const int rows = std::max(1, std::min(static_cast<int>(lines.size()), LINES - 6));
        const int y = std::max(0, (LINES - rows - 4) / 2), x = std::max(0, (COLS - w) / 2);
        top = std::clamp(top, std::max(0, at - rows + 1), at);
        put(y, x, " " + title, w, A_REVERSE | A_BOLD);
        for (int i = 0; i < rows; ++i) {
            const int n = top + i;
            const bool on = n == at && !lines.empty();
            put(y + 1 + i, x, "  " + (n < static_cast<int>(lines.size()) ? lines[static_cast<std::size_t>(n)] : ""), w,
                on ? A_REVERSE : A_NORMAL);
        }
        put(y + rows + 1, x, " Enter choose   Esc back", w, A_REVERSE);
        refresh();
        switch (getch()) {
        case KEY_UP: at = std::max(0, at - 1); break;
        case KEY_DOWN: at = std::min(static_cast<int>(lines.size()) - 1, at + 1); break;
        case KEY_PPAGE: at = std::max(0, at - rows); break;
        case KEY_NPAGE: at = std::min(static_cast<int>(lines.size()) - 1, at + rows); break;
        case KEY_HOME: at = 0; break;
        case KEY_END: at = static_cast<int>(lines.size()) - 1; break;
        case '\n':
        case KEY_ENTER:
            if (!lines.empty())
                return at;
            return std::nullopt;
        case key_escape:
        case 'q': return std::nullopt;
        default: break;
        }
        at = std::max(0, at);
        erase();
    }
}

std::optional<std::string> ask(const std::string& question) {
    std::string typed;
    for (;;) {
        put(LINES - 2, 0, " " + question + ": " + typed + "_", COLS, A_REVERSE);
        refresh();
        const int c = getch();
        if (c == '\n' || c == KEY_ENTER)
            return typed;
        if (c == key_escape)
            return std::nullopt;
        if ((c == KEY_BACKSPACE || c == 127 || c == 8) && !typed.empty())
            typed.pop_back();
        else if (c >= 32 && c < 127)
            typed += static_cast<char>(c);
    }
}

class editor {
public:
    editor(std::unique_ptr<save_file> save, fs::path path, names n)
        : save_(std::move(save)), path_(std::move(path)), names_(std::move(n)), loaded_(save_->bytes()) {
        fields_ = fields_of(*save_, names_);
        if (const auto trouble = problems(*save_); !trouble.empty())
            message_ = "Note: " + trouble.front();
        else if (!names_.from_game)
            message_ = "Game files not found, so names are generic (set STARSPEED_DATA_LS / _HS or use --data)";
    }

    void run() {
        for (;;) {
            draw();
            const int c = getch();
            message_.clear();
            if (c == 'q') {
                if (!changed() || confirm("Leave without writing the changes?"))
                    return;
            } else {
                key(c);
            }
        }
    }

private:
    bool changed() const { return save_->bytes() != loaded_; }

    std::vector<std::size_t> shown() const {
        std::vector<std::size_t> out;
        const auto wanted = slug(search_);
        for (std::size_t i = 0; i < fields_.size(); ++i) {
            const auto& f = fields_[i];
            if (f.section == sections()[section_] &&
                (wanted.empty() || slug(f.group + " " + f.label).find(wanted) != std::string::npos))
                out.push_back(i);
        }
        return out;
    }

    bool confirm(const std::string& question) {
        put(LINES - 2, 0, " " + question + "  (y/n)", COLS, A_REVERSE | A_BOLD);
        refresh();
        const int c = getch();
        return c == 'y' || c == 'Y';
    }

    void draw() {
        erase();
        const std::string title = std::string(" ") + path_.filename().string() + "   " +
                                  (save_->hyperspeed() ? "Hyperspeed" : "Lightspeed") +
                                  (save_->original_format() ? " .SAV" : " port save") + "   cluster " +
                                  std::to_string(save_->cluster()) + "   at " +
                                  save_->system_name(save_->current_system()) + (changed() ? "   [changed]" : "");
        put(0, 0, title, COLS, A_REVERSE | A_BOLD);
        for (std::size_t i = 0; i < sections().size(); ++i)
            put(static_cast<int>(i) + 2, 0, " " + std::to_string(i + 1) + " " + sections()[i], left_width,
                i == section_ ? A_REVERSE : A_NORMAL);
        put(static_cast<int>(sections().size()) + 3, 0, " p Presets", left_width);

        // The body: headings and fields, scrolled so the chosen field is in sight.
        const auto list = shown();
        row_ = list.empty() ? 0 : std::min(row_, list.size() - 1);
        struct line {
            std::string heading;
            std::optional<std::size_t> at;
        };
        std::vector<line> lines;
        std::string group;
        std::size_t chosen_line = 0;
        for (std::size_t n = 0; n < list.size(); ++n) {
            if (fields_[list[n]].group != group)
                group = fields_[list[n]].group, lines.push_back({group, std::nullopt});
            if (n == row_)
                chosen_line = lines.size();
            lines.push_back({{}, n});
        }
        const int rows = std::max(1, LINES - 5);
        const auto height = static_cast<std::size_t>(rows);
        if (chosen_line < top_ + 1)
            top_ = chosen_line > 0 ? chosen_line - 1 : 0;
        if (chosen_line >= top_ + height)
            top_ = chosen_line - height + 1;
        const int x = left_width + 2, width = COLS - x;
        std::unique_ptr<save_file> before;
        std::map<std::string, std::string> was;
        if (changed())
            if (auto old = save_file::parse(loaded_)) {
                before = std::move(*old);
                for (auto& f : fields_of(*before, names_))
                    was[f.key] = f.show(f.get());
            }
        for (std::size_t i = 0; i < height && top_ + i < lines.size(); ++i) {
            const auto& l = lines[top_ + i];
            const int y = static_cast<int>(i) + 2;
            if (!l.at) {
                put(y, x, l.heading, width, A_BOLD | COLOR_PAIR(1));
                continue;
            }
            auto& f = fields_[list[*l.at]];
            const auto value = f.show(f.get());
            const bool differs = was.contains(f.key) && was[f.key] != value;
            std::string text = "  " + f.label;
            text.resize(std::max<std::size_t>(text.size() + 1, 32), ' ');
            text += (differs ? "*" : " ") + value;
            if (f.note)
                if (const auto note = f.note(); !note.empty()) {
                    text.resize(std::max<std::size_t>(text.size() + 2, 58), ' ');
                    text += note;
                }
            put(y, x, text, width, (*l.at == row_ ? A_REVERSE : A_NORMAL) | (differs ? COLOR_PAIR(2) : 0));
        }
        if (list.empty())
            put(2, x, search_.empty() ? "Nothing to edit here for this save." : "Nothing matches the search.", width);

        if (!search_.empty())
            put(LINES - 3, x, "search: " + search_ + "   (Esc clears)", width, A_BOLD);
        put(LINES - 2, 0, " " + message_, COLS, message_.empty() ? A_NORMAL : A_BOLD);
        put(LINES - 1, 0,
            " Up/Down move  Left/Right change ([ ] by 10)  Enter set  m max  0 zero  / search  u undo  w write  ? help  q quit",
            COLS, A_REVERSE);
        refresh();
    }

    void remember() {
        history_.push_back(save_->bytes());
        if (history_.size() > 200)
            history_.erase(history_.begin());
    }

    void set(field& f, int value) {
        if (!f.set || value == f.get())
            return;
        remember();
        f.set(value);
    }

    void step(field& f, int by) {
        if (!f.set)
            return;
        const int value = f.get();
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

    void edit(field& f) {
        if (!f.set) {
            message_ = "This line only shows how things stand.";
            return;
        }
        if (!f.choices.empty()) {
            std::vector<std::string> lines;
            int start = 0;
            for (std::size_t i = 0; i < f.choices.size(); ++i) {
                lines.push_back(f.choices[i].name);
                if (f.choices[i].value == f.get())
                    start = static_cast<int>(i);
            }
            if (const auto n = choose(f.group + ": " + f.label, lines, start))
                set(f, f.choices[static_cast<std::size_t>(*n)].value);
            return;
        }
        if (const auto typed = ask(f.label + " (" + std::to_string(f.min) + " to " + std::to_string(f.max) + ")");
            typed && !typed->empty()) {
            if (const auto value = f.read(*typed))
                set(f, *value);
            else
                message_ = "Not a value this takes: " + *typed;
        }
    }

    void preset_menu() {
        std::vector<std::string> lines;
        for (const auto& p : presets()) {
            std::string line = p.title;
            line.resize(26, ' ');
            lines.push_back(line + p.what);
        }
        const auto n = choose("Presets (u undoes one)", lines);
        if (!n)
            return;
        const auto& p = presets()[static_cast<std::size_t>(*n)];
        int race = 0;
        if (p.wants_race) {
            std::vector<std::string> list;
            std::vector<int> numbers;
            for (const bool here : {true, false})
                for (int r = 2; r < (save_->hyperspeed() ? 31 : 19); ++r) {
                    bool lives = false;
                    for (int i = 0; i < save_->systems(); ++i)
                        lives |= save_->system_race(i) == r;
                    if (lives == here)
                        list.push_back(names_.race(r) + (here ? "  (in this cluster)" : "")), numbers.push_back(r);
                }
            erase();
            const auto picked = choose("Which race?", list);
            if (!picked)
                return;
            race = numbers[static_cast<std::size_t>(*picked)];
        }
        remember();
        auto said = apply_preset(*save_, names_, p.id, race);
        if (!said) {
            message_ = said.error().message;
            return;
        }
        if (!said->empty()) {
            erase();
            choose(p.title + " applied", *said);
        }
        message_ = p.title + " applied. Press w to write it.";
    }

    void write() {
        if (!changed()) {
            message_ = "Nothing has changed.";
            return;
        }
        auto before = save_file::parse(loaded_);
        if (!before) {
            message_ = before.error().message;
            return;
        }
        auto lines = differences(**before, *save_, names_);
        lines.insert(lines.begin(), "Write these changes? Choose any line to go on, Esc to hold back.");
        erase();
        if (!choose(path_.filename().string(), lines))
            return;
        auto done = write_save_file(*save_, path_, loaded_);
        if (!done && done.error().message.find("has changed since") != std::string::npos) {
            erase();
            if (!confirm("The file changed on disk since it was opened. Overwrite it anyway?")) {
                message_ = "Not written. Quit and open it again to edit what is there now.";
                return;
            }
            done = write_save_file(*save_, path_, loaded_, true);
        }
        if (!done) {
            message_ = done.error().message;
            return;
        }
        loaded_ = save_->bytes();
        message_ = "Written (old file: " + done->filename().string() + "). Load it in the game before saving over it.";
    }

    void help() {
        erase();
        choose("Keys", {"Up, Down, PgUp, PgDn, Home, End   move", "1 to 6, Tab                       change section",
                        "Left, Right  or  - +              change the value by one step",
                        "[  ]                              change a number by ten",
                        "Enter                             type a number, or pick from a list",
                        "m                                 the most the game gives (or the best)",
                        "0                                 zero (empty, no)",
                        "/                                 search this section; Esc clears",
                        "p                                 presets",
                        "u                                 undo",
                        "w                                 write the file (the old one is kept beside it)",
                        "q                                 quit"});
    }

    void key(int c) {
        const auto list = shown();
        field* f = row_ < list.size() ? &fields_[list[row_]] : nullptr;
        const auto page = static_cast<std::size_t>(std::max(1, LINES - 7));
        const auto go = [&](std::size_t section) { section_ = section, row_ = 0, top_ = 0, search_.clear(); };
        switch (c) {
        case KEY_UP: row_ = row_ > 0 ? row_ - 1 : 0; break;
        case KEY_DOWN: row_ = std::min(row_ + 1, list.empty() ? 0 : list.size() - 1); break;
        case KEY_PPAGE: row_ = row_ > page ? row_ - page : 0; break;
        case KEY_NPAGE: row_ = std::min(row_ + page, list.empty() ? 0 : list.size() - 1); break;
        case KEY_HOME: row_ = 0; break;
        case KEY_END: row_ = list.empty() ? 0 : list.size() - 1; break;
        case '\t': go((section_ + 1) % sections().size()); break;
        case KEY_BTAB: go((section_ + sections().size() - 1) % sections().size()); break;
        case KEY_LEFT:
        case '-': if (f) step(*f, -1); break;
        case KEY_RIGHT:
        case '+':
        case '=': if (f) step(*f, 1); break;
        case '[': if (f && f->choices.empty()) step(*f, -10); break;
        case ']': if (f && f->choices.empty()) step(*f, 10); break;
        case '\n':
        case KEY_ENTER: if (f) edit(*f); break;
        case 'm':
            if (f && f->set)
                set(*f, f->choices.empty() ? f->top : f->choices.back().value);
            break;
        case '0':
            if (f && f->set && (f->choices.empty() ? f->min <= 0 : f->read("0").has_value()))
                set(*f, 0);
            break;
        case '/':
            if (const auto typed = ask("Search"))
                search_ = *typed, row_ = 0, top_ = 0;
            break;
        case key_escape: search_.clear(); break;
        case 'p': preset_menu(); break;
        case 'u':
            if (history_.empty()) {
                message_ = "Nothing to undo.";
            } else {
                if (auto back = save_->restore(history_.back()); !back)
                    message_ = back.error().message;
                history_.pop_back();
            }
            break;
        case 'w': write(); break;
        case '?': help(); break;
        default:
            if (c >= '1' && c < '1' + static_cast<int>(sections().size()))
                go(static_cast<std::size_t>(c - '1'));
            break;
        }
    }

    std::unique_ptr<save_file> save_;
    fs::path path_;
    names names_;
    std::string loaded_; ///< the file as it is on disk
    std::vector<field> fields_;
    std::vector<std::string> history_;
    std::size_t section_ = 0, row_ = 0, top_ = 0;
    std::string search_, message_;
};

} // namespace

int run_tui(fs::path file, const std::vector<fs::path>& data, const std::vector<fs::path>& save_dirs) {
    std::string error;
    {
        screen_guard guard;
        if (file.empty()) {
            auto more = save_dirs;
            for (const auto& d : data)
                more.push_back(d);
            const auto found = find_saves(more);
            std::vector<std::string> lines;
            for (const auto& f : found) {
                std::string line = f.path.filename().string();
                line.resize(std::max<std::size_t>(line.size() + 2, 22), ' ');
                line += f.about;
                line.resize(std::max<std::size_t>(line.size() + 2, 66), ' ');
                lines.push_back(line + f.path.parent_path().string());
            }
            if (lines.empty())
                error = "no saved games found; name one on the command line, or give --saves DIR";
            else if (const auto n = choose("Which saved game? (newest first)", lines))
                file = found[static_cast<std::size_t>(*n)].path;
            else
                return 0;
        }
        if (error.empty()) {
            auto save = save_file::open(file);
            if (!save) {
                error = file.string() + ": " + save.error().message;
            } else {
                auto n = names::load((*save)->hyperspeed(), data);
                editor(std::move(*save), file, std::move(n)).run();
            }
        }
    }
    if (!error.empty()) {
        std::fprintf(stderr, "%s\n", error.c_str());
        return 1;
    }
    return 0;
}

} // namespace saveed
