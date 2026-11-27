#include "tui.h"

#include "ui/editor.h"
#include "ui/picker.h"

#include <cstdio>

namespace saveed {

namespace {

template <class Screen> void show(ui::terminal& term, Screen& screen) {
    while (!screen.done()) {
        ui::surface s(term.width(), term.height(), term.look());
        screen.draw(s);
        term.present(s);
        screen.key(term.read());
    }
}

} // namespace

int run_tui(std::filesystem::path file, const std::vector<std::filesystem::path>& data,
            const std::vector<std::filesystem::path>& save_dirs, const ui::look_options& look) {
    std::vector<found_save> found;
    if (file.empty()) {
        auto more = save_dirs;
        more.insert(more.end(), data.begin(), data.end());
        found = find_saves(more);
        if (found.empty()) {
            std::fputs("no saved games found; name one on the command line, or give --saves DIR\n", stderr);
            return 1;
        }
    }
    std::string error;
    {
        ui::terminal term(look);
        if (file.empty()) {
            ui::picker list(std::move(found));
            show(term, list);
            file = list.chosen();
            if (file.empty())
                return 0;
        }
        if (auto save = save_file::open(file); !save) {
            error = file.string() + ": " + save.error().message;
        } else {
            auto n = names::load((*save)->hyperspeed(), data);
            ui::editor editor(std::move(*save), file, std::move(n), term.look());
            show(term, editor);
        }
    }
    if (!error.empty()) {
        std::fprintf(stderr, "%s\n", error.c_str());
        return 1;
    }
    return 0;
}

} // namespace saveed
