#include "terminal.h"

#include "view.h"

#include <curses.h>
#include <langinfo.h>

#include <array>
#include <clocale>
#include <cstdlib>
#include <cstring>
#include <string>

namespace ss_edit::ui {

namespace {

constexpr short none = -1;

// A role's colour in each mode. 256 colours: dark and light; 8 colours: a colour and attributes; no colour:
// attributes only.
struct paint {
    short dark, light;
    short eight;
    bool eight_bold, eight_dim;
    bool plain_bold, plain_dim, plain_under;
};

constexpr std::array<paint, static_cast<std::size_t>(role::count_)> paints{{
    {none, none, none, false, false, false, false, false},          // text
    {245, 242, none, false, true, false, true, false},              // dim
    {240, 249, none, false, true, false, true, false},              // faint
    {252, 235, none, false, false, false, false, false},            // header
    {77, 28, COLOR_GREEN, false, false, true, false, false},        // good
    {208, 166, COLOR_YELLOW, false, false, true, false, false},     // warn
    {203, 160, COLOR_RED, true, false, true, false, true},          // bad
    {244, 246, none, false, true, false, true, false},              // off
    {227, 16, COLOR_YELLOW, true, false, true, false, true},        // changed
    {252, 240, none, false, false, false, false, false},            // tier1
    {81, 25, COLOR_CYAN, false, false, false, false, false},        // tier2
    {177, 127, COLOR_MAGENTA, true, false, true, false, false},     // tier3
    {207, 164, COLOR_MAGENTA, false, false, false, false, false},   // radioactive
    {39, 32, COLOR_CYAN, false, false, false, false, false},        // water
    {70, 22, COLOR_GREEN, false, false, false, false, false},       // organic
    {250, 241, none, false, false, false, false, false},            // metal
    {244, 246, none, false, true, false, true, false},              // mined
    {252, 240, none, false, false, false, false, false},            // colony site
    {220, 136, COLOR_YELLOW, true, false, true, false, false},      // colony
    {231, 16, none, true, false, true, false, false},               // ship
    {75, 26, COLOR_BLUE, true, false, false, false, false},         // course
    {132, 175, COLOR_MAGENTA, false, true, false, false, false},    // standing low
    {169, 162, COLOR_MAGENTA, false, false, false, false, false},   // standing middle
    {218, 89, COLOR_MAGENTA, true, false, true, false, false},      // standing high
    {16, 16, COLOR_BLACK, false, false, false, false, true},        // match
    {81, 25, COLOR_CYAN, false, false, false, false, false},        // Lightspeed
    {213, 127, COLOR_MAGENTA, false, false, false, false, false},   // Hyperspeed
    {252, 238, none, true, false, true, false, false},              // popup
    {43, 30, COLOR_CYAN, true, false, true, false, false},          // supplies
    {173, 130, COLOR_YELLOW, true, false, true, false, false},      // engine room
    {141, 92, COLOR_MAGENTA, true, false, true, false, false},      // spares
    {75, 26, COLOR_BLUE, true, false, true, false, false},          // systems
    {211, 162, COLOR_RED, true, false, true, false, false},         // species
    {149, 64, COLOR_GREEN, true, false, true, false, false},        // expedition
    {252, 238, none, true, false, true, false, false},              // plain accent
}};

} // namespace

terminal::terminal(const look_options& wanted) {
    std::setlocale(LC_ALL, "");
    set_escdelay(25);
    initscr();
    cbreak();
    noecho();
    nonl();
    keypad(stdscr, TRUE);
    curs_set(0);

    const auto setting = [](const char* name) {
        const char* v = std::getenv(name);
        return std::string(v ? v : "");
    };
    theme_.colours = depth::none;
    if (has_colors()) {
        start_color();
        use_default_colors();
        theme_.colours = COLORS >= 256 ? depth::c256 : COLORS >= 8 ? depth::c8 : depth::none;
    }
    if (!setting("NO_COLOR").empty())
        theme_.colours = depth::none;
    if (wanted.colours)
        theme_.colours = has_colors() ? *wanted.colours : depth::none;
    if (theme_.colours == depth::c256 && COLORS < 256)
        theme_.colours = depth::c8;
    if (wanted.light) {
        theme_.light = *wanted.light;
    } else if (const auto fgbg = setting("COLORFGBG"); !fgbg.empty()) {
        const int n = std::atoi(fgbg.substr(fgbg.rfind(';') + 1).c_str());
        theme_.light = n == 7 || (n >= 9 && n <= 15);
    }
    theme_.unicode = !wanted.ascii && std::strcmp(nl_langinfo(CODESET), "UTF-8") == 0;
}

terminal::~terminal() { endwin(); }

int terminal::width() const { return COLS; }
int terminal::height() const { return LINES; }

int terminal::pair(int foreground, int background) {
    if (foreground == none && background == none)
        return 0;
    const auto [it, fresh] = pairs_.try_emplace({foreground, background}, static_cast<int>(pairs_.size()) + 1);
    if (fresh) {
        if (it->second >= COLOR_PAIRS || it->second > 255) {
            pairs_.erase(it);
            return 0;
        }
        init_pair(static_cast<short>(it->second), static_cast<short>(foreground), static_cast<short>(background));
    }
    return it->second;
}

void terminal::present(const surface& s) {
    erase();
    const bool dims = (termattrs() & A_DIM) != 0;
    for (int y = 0; y < s.height() && y < LINES; ++y)
        for (int x = 0; x < s.width() && x < COLS; ++x) {
            const auto& c = s.at(y, x);
            if (c.ch == 0)
                continue;
            const auto& p = paints[static_cast<std::size_t>(c.r)];
            attr_t attr = c.bold ? A_BOLD : A_NORMAL;
            int colour = 0;
            if (theme_.colours == depth::c256) {
                int fg = theme_.light ? p.light : p.dark, bg = none;
                if (c.back == ground::tint)
                    bg = theme_.light ? 254 : 236;
                if (c.back == ground::bar)
                    bg = theme_.light ? 252 : 237;
                if (c.r == role::match)
                    bg = 215;
                if (c.r == role::changed && theme_.light)
                    bg = 228;
                if (c.chip) {
                    bg = fg;
                    fg = theme_.light ? 231 : 16;
                    if (bg == none)
                        attr |= A_REVERSE, fg = none;
                }
                colour = pair(fg, bg);
            } else if (c.back == ground::bar && !c.chip) {
                attr |= A_REVERSE;
            } else if (theme_.colours == depth::c8) {
                int fg = p.eight, bg = none;
                if (p.eight_bold)
                    attr |= A_BOLD;
                if (p.eight_dim && dims)
                    attr |= A_DIM;
                if (c.r == role::match || (c.r == role::changed && theme_.light))
                    fg = COLOR_BLACK, bg = COLOR_YELLOW;
                if (c.chip)
                    attr |= A_REVERSE | A_BOLD;
                colour = pair(fg, bg);
            } else {
                if (p.plain_bold)
                    attr |= A_BOLD;
                if (p.plain_dim && dims)
                    attr |= A_DIM;
                if (p.plain_under)
                    attr |= A_UNDERLINE;
                if (c.r == role::match)
                    attr |= A_REVERSE;
                if (c.chip)
                    attr = A_REVERSE | A_BOLD;
            }
            const wchar_t text[2] = {static_cast<wchar_t>(c.ch), 0};
            cchar_t out;
            setcchar(&out, text, attr, static_cast<short>(colour), nullptr);
            mvadd_wch(y, x, &out);
        }
    refresh();
}

int terminal::read() {
    const int c = getch();
    switch (c) {
    case KEY_UP: return key::up;
    case KEY_DOWN: return key::down;
    case KEY_LEFT: return key::left;
    case KEY_RIGHT: return key::right;
    case KEY_PPAGE: return key::page_up;
    case KEY_NPAGE: return key::page_down;
    case KEY_HOME: return key::home;
    case KEY_END: return key::end;
    case KEY_BTAB: return key::backtab;
    case KEY_BACKSPACE:
    case 127:
    case 8: return key::backspace;
    case KEY_ENTER:
    case '\r':
    case '\n': return key::enter;
    case key::redraw: clearok(stdscr, TRUE); return key::redraw;
    default: return c >= 0 && c < 256 ? c : -1;
    }
}

} // namespace ss_edit::ui
