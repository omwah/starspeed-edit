#include "tui.h"

#include "ui/editor.h"
#include "ui/picker.h"

#include <cstdio>

namespace ss_edit {

namespace {

template <class Screen> void show(ui::terminal& term, Screen& screen) {
    while (!screen.done()) {
        ui::surface s(term.width(), term.height(), term.look());
        screen.draw(s);
        term.present(s);
        screen.key(term.read());
    }
}

// The editor on a file; none, with the reason in `error`, if it cannot be read.
std::unique_ptr<ui::editor> open_editor(const std::filesystem::path& file, const std::vector<std::filesystem::path>& data,
                                        const ui::theme& look, const save_file* other, std::string& error) {
    auto save = save_file::open(file);
    if (!save) {
        error = file.string() + ": " + save.error().message;
        return nullptr;
    }
    if (other)
        (*save)->borrow_goal(*other);
    auto n = names::of(**save, data, other);
    return std::make_unique<ui::editor>(std::move(*save), file, std::move(n), look);
}

} // namespace

int run_tui(std::filesystem::path file, const std::vector<std::filesystem::path>& data,
            const std::vector<std::filesystem::path>& save_dirs, const ui::look_options& look, const save_file* other) {
    std::vector<found_save> found;
    if (file.empty()) {
        found = find_saves(save_dirs, data);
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
        auto editor = open_editor(file, data, term.look(), other, error);
        while (editor) {
            show(term, *editor);
            if (!editor->wants_another())
                break;
            // The list is looked for anew, with the folder of the file now open among the places.
            auto more = data;
            if (const auto folder = editor->path().parent_path(); !folder.empty())
                more.push_back(folder);
            ui::picker list(find_saves(save_dirs, more), true);
            show(term, list);
            std::string why;
            if (!list.chosen().empty())
                if (auto next = open_editor(list.chosen(), data, term.look(), other, why)) {
                    editor = std::move(next);
                    continue;
                }
            editor->resume(why);
        }
    }
    if (!error.empty()) {
        std::fprintf(stderr, "%s\n", error.c_str());
        return 1;
    }
    return 0;
}

} // namespace ss_edit
