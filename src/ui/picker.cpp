#include "picker.h"

#include "editor.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <ctime>

namespace ss_edit::ui {

namespace {

std::string written_when(std::filesystem::file_time_type t) {
    using namespace std::chrono;
    const auto at = system_clock::now() + duration_cast<system_clock::duration>(t - std::filesystem::file_time_type::clock::now());
    const std::time_t then = system_clock::to_time_t(at), now = std::time(nullptr);
    std::tm a{}, b{}, y{};
    localtime_r(&then, &a);
    localtime_r(&now, &b);
    const std::time_t day_ago = now - 24 * 60 * 60;
    localtime_r(&day_ago, &y);
    const auto same = [](const std::tm& p, const std::tm& q) { return p.tm_year == q.tm_year && p.tm_yday == q.tm_yday; };
    char buffer[32];
    if (same(a, b))
        return std::strftime(buffer, sizeof buffer, "Today %H:%M", &a), buffer;
    if (same(a, y))
        return "Yesterday";
    std::strftime(buffer, sizeof buffer, "%Y-%m-%d", &a);
    return buffer;
}

// A folder with the home folder as ~, keeping its end when it is too long.
std::string folder(const std::filesystem::path& p, int width, const theme& look) {
    auto text = p.string();
    if (const char* home = std::getenv("HOME"); home && *home && text.starts_with(home))
        text = "~" + text.substr(std::string(home).size());
    if (columns(text) <= width || width < 2)
        return text;
    return std::string(look.sign(glyph::ellipsis)) + text.substr(text.size() - static_cast<std::size_t>(width - 1));
}

} // namespace

picker::picker(std::vector<found_save> found, bool from_editor)
    : found_(std::move(found)), from_editor_(from_editor) {}

std::vector<int> picker::shown() const {
    std::vector<int> out;
    const auto wanted = slug(typed_);
    for (std::size_t i = 0; i < found_.size(); ++i) {
        const auto& f = found_[i];
        const auto text = slug(f.path.filename().string() + " " + (f.hyperspeed ? "Hyperspeed " : "Lightspeed ") + f.at);
        if (wanted.empty() || text.find(wanted) != std::string::npos)
            out.push_back(static_cast<int>(i));
    }
    return out;
}

void picker::draw(surface& s) {
    small_ = s.width() < least_width || s.height() < least_height;
    if (small_) {
        too_small(s, "");
        return;
    }
    const auto list = shown();
    const int n = static_cast<int>(list.size()), w = std::min(s.width(), 140);
    s.shade(0, 0, s.width(), ground::bar);
    s.put(0, 0, std::string(static_cast<std::size_t>(s.width()), ' '), role::header);
    s.put(0, 1, "ss-edit " + std::string(s.look().sign(glyph::vline)) + " Choose a Saved Game", role::header, true);
    const auto count = std::to_string(found_.size()) + " Found, Newest First";
    s.put(0, s.width() - 1 - columns(count), count, role::header);
    const rect box{2, 0, s.height() - 5, w};
    rows_ = box.h - 3;
    top_ = scrolled(top_, at_, rows_, n);
    s.box(box, "Saved Games", role::acc_plain, true, shown_range(s.look(), top_, rows_, n));
    const bool wide = w >= 100;
    const int name = 3, game = wide ? 19 : 17, format = game + 12, at = wide ? format + 15 : format,
              when = at + (wide ? 25 : 23), where = when + 13;
    s.put(box.y + 1, name, "File", role::dim);
    s.put(box.y + 1, game, "Game", role::dim);
    if (wide)
        s.put(box.y + 1, format, "Format", role::dim);
    s.put(box.y + 1, at, "Ship Is At", role::dim);
    s.put(box.y + 1, when, "Last Written", role::dim);
    if (w - where > 8)
        s.put(box.y + 1, where, "Folder", role::dim);
    for (int i = 0; i < rows_ && top_ + i < n; ++i) {
        const auto& f = found_[static_cast<std::size_t>(list[static_cast<std::size_t>(top_ + i)])];
        const int y = box.y + 2 + i;
        const bool cursor = top_ + i == at_;
        if (cursor) {
            s.shade(y, 1, w - 2, ground::tint);
            s.sign(y, 1, glyph::pointer, role::acc_plain, true);
        }
        const auto file = f.path.filename().string();
        const int len = std::min(columns(file), game - name - 2);
        s.fit(y, name, len, file, role::text);
        if (cursor)
            s.chip(y, name - 1, len + 2, role::acc_plain);
        s.put(y, game, f.hyperspeed ? "Hyperspeed" : "Lightspeed", f.hyperspeed ? role::game_hs : role::game_ls);
        if (wide)
            s.put(y, format, f.original ? "Original .SAV" : "Port Save", role::dim);
        s.fit(y, at, when - at - 1, f.at, role::text);
        s.put(y, when, written_when(f.written), role::dim);
        if (w - where > 8)
            s.put(y, where, folder(f.path.parent_path(), w - where - 2, s.look()), role::dim);
    }
    if (n == 0)
        s.put(box.y + 2, name, "Nothing matches.", role::bad);
    else
        s.fit(s.height() - 3, 1, s.width() - 2,
              folder(found_[static_cast<std::size_t>(list[static_cast<std::size_t>(at_)])].path, s.width() - 2, s.look()),
              role::text);
    if (finding_)
        s.put(s.height() - 2, 1, "Find: " + typed_ + "_", role::text, true);
    else
        s.put(s.height() - 2, 1, "Choose the folder of saved games with --saves DIR.", role::dim);
    int x = 1;
    const hints keys = finding_ ? hints{{"Type", "to Find"}, {"Enter", "Open"}, {"Esc", "Clear"}}
                                : hints{{s.look().unicode ? "↑↓" : "^v", "Move"}, {"Enter", "Open"}, {"/", "Find"},
                                        {"q", from_editor_ ? "Back" : "Quit"}};
    for (const auto& [k, label] : keys) {
        x += s.put(s.height() - 1, x, k, role::acc_plain, true);
        x += s.put(s.height() - 1, x, " " + label, role::dim) + 3;
    }
}

void picker::key(int k) {
    if (small_) {
        done_ = k == 'q';
        return;
    }
    const auto list = shown();
    const int n = static_cast<int>(list.size());
    if (k == key::enter) {
        if (n)
            chosen_ = found_[static_cast<std::size_t>(list[static_cast<std::size_t>(at_)])].path, done_ = true;
        return;
    }
    if (finding_) {
        if (k == key::escape)
            finding_ = false, typed_.clear(), at_ = 0;
        else if (k == key::backspace && !typed_.empty())
            typed_.pop_back(), at_ = 0;
        else if (k >= 32 && k < 127)
            typed_ += static_cast<char>(k), at_ = 0;
        else if (k >= key::up)
            move_cursor(k, at_, n, rows_);
        return;
    }
    if (k == 'q' || k == key::escape)
        done_ = true;
    else if (k == '/')
        finding_ = true;
    else
        move_cursor(k, at_, n, rows_);
}

} // namespace ss_edit::ui
