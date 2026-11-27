#include "popups.h"

#include <algorithm>

namespace ss_edit::ui {

namespace {

// A box in the middle of the screen, leaving at least a column and a row around it.
rect centred(const surface& s, int w, int h) {
    w = std::min(w, s.width() - 2), h = std::min(h, s.height() - 2);
    return {std::max(0, (s.height() - h) / 2), std::max(0, (s.width() - w) / 2), h, w};
}

void write_line(surface& s, int y, int x, int width, const text_line& line) {
    s.clip({y, x, 1, width});
    int at = x;
    for (const auto& p : line) {
        if (p.column >= 0)
            at = x + p.column;
        at += s.put(y, at, p.text, p.colour, p.bold);
    }
    s.unclip();
}

int line_width(const text_line& line) {
    int at = 0, widest = 0;
    for (const auto& p : line) {
        if (p.column >= 0)
            at = p.column;
        at += columns(p.text);
        widest = std::max(widest, at);
    }
    return widest;
}

void more_marks(surface& s, rect r, bool above, bool below) {
    if (above)
        s.sign(r.y, r.x + r.w - 4, glyph::up, role::popup);
    if (below)
        s.sign(r.y + r.h - 1, r.x + r.w - 4, glyph::down, role::popup);
}

class message_popup : public popup_box {
public:
    message_popup(std::string title, role title_role, std::vector<text_line> lines, text_line foot,
                  std::function<outcome(int)> act, int width)
        : title_(std::move(title)), title_role_(title_role), lines_(std::move(lines)), foot_(std::move(foot)),
          act_(std::move(act)), width_(width) {}

    void draw(surface& s) override {
        int widest = std::max(line_width(foot_), columns(title_) + 2);
        for (const auto& l : lines_)
            widest = std::max(widest, line_width(l));
        const int n = static_cast<int>(lines_.size());
        const rect r = centred(s, width_ > 0 ? width_ : widest + 4, n + 4);
        s.popup(r, title_, title_role_);
        rows_ = std::max(1, r.h - 4);
        top_ = std::clamp(top_, 0, std::max(0, n - rows_));
        for (int i = 0; i < rows_ && top_ + i < n; ++i)
            write_line(s, r.y + 1 + i, r.x + 2, r.w - 4, lines_[static_cast<std::size_t>(top_ + i)]);
        write_line(s, r.y + r.h - 2, r.x + 2, r.w - 4, foot_);
        more_marks(s, r, top_ > 0, top_ + rows_ < n);
    }

    outcome key(int k) override {
        const int last = std::max(0, static_cast<int>(lines_.size()) - rows_);
        if (last > 0 && (k == key::up || k == key::down || k == key::page_up || k == key::page_down)) {
            const int by = k == key::up ? -1 : k == key::down ? 1 : k == key::page_up ? -rows_ : rows_;
            top_ = std::clamp(top_ + by, 0, last);
            return {};
        }
        return act_(k);
    }

private:
    std::string title_;
    role title_role_;
    std::vector<text_line> lines_;
    text_line foot_;
    std::function<outcome(int)> act_;
    int width_, top_ = 0, rows_ = 1000;
};

class pick_popup : public popup_box {
public:
    explicit pick_popup(pick_setup setup) : setup_(std::move(setup)), at_(setup_.start) {}

    void draw(surface& s) override {
        int widest = std::max(columns(setup_.title) + 2, 44);
        for (const auto& o : setup_.options) {
            int w = columns(o.label) + 3;
            for (const auto& p : o.after)
                w = std::max(w, 3 + p.column + columns(p.text));
            widest = std::max(widest, w);
        }
        const auto list = shown();
        const bool finding = setup_.counted || !typed_.empty();
        const int extra = (finding ? 2 : 0) + (setup_.counted ? 2 : 0) + 4;
        const rect r = centred(s, widest + 4, static_cast<int>(setup_.options.size()) + extra);
        s.popup(r, setup_.title, setup_.accent);
        int y = r.y + 1;
        if (finding) {
            s.put(y, r.x + 2, "Find: " + typed_ + "_", role::text);
            y += 2;
        }
        rows_ = std::max(1, r.h - extra);
        const int n = static_cast<int>(list.size());
        const int found = index_in(list);
        top_ = scrolled(top_, found, rows_, n);
        for (int i = 0; i < rows_ && top_ + i < n; ++i) {
            const int index = list[static_cast<std::size_t>(top_ + i)];
            const auto& o = setup_.options[static_cast<std::size_t>(index)];
            const bool cursor = index == at_;
            if (cursor) {
                s.shade(y + i, r.x + 1, r.w - 2, ground::tint);
                s.sign(y + i, r.x + 2, glyph::pointer, setup_.accent, true);
            }
            s.put(y + i, r.x + 5, o.label, o.colour);
            if (cursor)
                s.chip(y + i, r.x + 4, columns(o.label) + 2, setup_.accent);
            for (const auto& p : o.after)
                s.put(y + i, r.x + 5 + p.column, p.text, p.colour, p.bold);
        }
        if (n == 0)
            s.put(y, r.x + 5, "Nothing matches.", role::bad);
        if (setup_.counted)
            s.put(r.y + r.h - 4, r.x + 2, std::to_string(n) + " of " + std::to_string(setup_.options.size()), role::dim);
        write_line(s, r.y + r.h - 2, r.x + 2, r.w - 4,
                   key_line({{"Type", "to Find"}, {"Enter", "Choose"}, {"Esc", "Back"}}));
        more_marks(s, r, top_ > 0, top_ + rows_ < n);
    }

    outcome key(int k) override {
        const auto list = shown();
        int found = index_in(list);
        const int n = static_cast<int>(list.size());
        if (k == key::escape)
            return {true, {}};
        if (k == key::enter) {
            if (n == 0)
                return {};
            return {true, [chosen = setup_.chosen, at = at_] { chosen(at); }};
        }
        if (k == key::backspace) {
            if (!typed_.empty())
                typed_.pop_back();
        } else if (k >= 32 && k < 127) {
            typed_ += static_cast<char>(k);
        } else if (k == key::up || k == key::down || k == key::page_up || k == key::page_down || k == key::home ||
                   k == key::end) {
            move_cursor(k, found, n, rows_);
            if (n)
                at_ = list[static_cast<std::size_t>(found)];
            return {};
        } else {
            return {};
        }
        const auto now = shown();
        if (!now.empty() && std::find(now.begin(), now.end(), at_) == now.end())
            at_ = now.front();
        return {};
    }

private:
    std::vector<int> shown() const {
        std::vector<int> out;
        const auto wanted = slug(typed_);
        for (std::size_t i = 0; i < setup_.options.size(); ++i)
            if (wanted.empty() || slug(setup_.options[i].label).find(wanted) != std::string::npos)
                out.push_back(static_cast<int>(i));
        return out;
    }
    int index_in(const std::vector<int>& list) const {
        const auto it = std::find(list.begin(), list.end(), at_);
        return it == list.end() ? 0 : static_cast<int>(it - list.begin());
    }

    pick_setup setup_;
    std::string typed_;
    int at_, top_ = 0, rows_ = 10;
};

class number_popup : public popup_box {
public:
    explicit number_popup(number_setup setup) : setup_(std::move(setup)) {}

    void draw(surface& s) override {
        const rect r = centred(s, std::max({48, columns(setup_.range) + 4, columns(setup_.title) + 6}), 9);
        s.popup(r, setup_.title, setup_.accent);
        s.fit(r.y + 1, r.x + 2, r.w - 4, setup_.range, role::text);
        const bool wrong = !typed_.empty() && !setup_.read(typed_);
        s.box({r.y + 3, r.x + 4, 3, 12}, "", setup_.accent, true);
        s.put(r.y + 4, r.x + 6, typed_ + "_", wrong ? role::bad : role::text, true);
        s.fit(r.y + 4, r.x + 19, r.w - 21, wrong ? std::string("Not a value this takes") : setup_.now,
              wrong ? role::bad : role::dim);
        write_line(s, r.y + r.h - 2, r.x + 2, r.w - 4,
                   key_line({{"Enter", "Set"}, {"Esc", "Back"}, {"Also:", "max"}}));
    }

    outcome key(int k) override {
        if (k == key::escape)
            return {true, {}};
        if (k == key::enter) {
            if (typed_.empty())
                return {true, {}};
            if (const auto value = setup_.read(typed_))
                return {true, [chosen = setup_.chosen, v = *value] { chosen(v); }};
            return {};
        }
        if (k == key::backspace) {
            if (!typed_.empty())
                typed_.pop_back();
        } else if (k > 32 && k < 127 && typed_.size() < 8) {
            typed_ += static_cast<char>(k);
        }
        return {};
    }

private:
    number_setup setup_;
    std::string typed_;
};

class presets_popup : public popup_box {
public:
    explicit presets_popup(std::function<void(int)> chosen) : chosen_(std::move(chosen)) {}

    void draw(surface& s) override {
        const auto& list = presets();
        const int n = static_cast<int>(list.size());
        int widest = 58;
        for (const auto& p : list)
            widest = std::max(widest, columns(p.what) + 4);
        const rect r = centred(s, widest, n + 9);
        s.popup(r, "Presets", role::popup);
        s.put(r.y + 1, r.x + 4, "Preset", role::dim);
        s.put(r.y + 1, r.x + 32, "Changes Sections", role::dim);
        rows_ = std::max(1, r.h - 9);
        top_ = scrolled(top_, at_, rows_, n);
        for (int i = 0; i < rows_ && top_ + i < n; ++i) {
            const auto& p = list[static_cast<std::size_t>(top_ + i)];
            const int y = r.y + 3 + i;
            const bool cursor = top_ + i == at_;
            if (cursor) {
                s.shade(y, r.x + 1, r.w - 2, ground::tint);
                s.sign(y, r.x + 2, glyph::pointer, role::acc_plain, true);
            }
            s.put(y, r.x + 5, p.title, role::text);
            if (cursor)
                s.chip(y, r.x + 4, columns(p.title) + 2, role::acc_plain);
            for (std::size_t t = 0; t < p.touches.size(); ++t)
                s.put(y, r.x + 32 + static_cast<int>(t) * 2, std::to_string(p.touches[t] + 1),
                      accent(static_cast<std::size_t>(p.touches[t])), true);
        }
        const int rule = r.y + 3 + rows_;
        for (int x = r.x + 2; x < r.x + r.w - 2; ++x)
            s.sign(rule, x, glyph::box_h, role::faint);
        s.fit(rule + 1, r.x + 2, r.w - 4, list[static_cast<std::size_t>(at_)].what, role::text);
        s.fit(rule + 2, r.x + 2, r.w - 4, "Applied at once and shown; u takes it back.", role::dim);
        write_line(s, r.y + r.h - 2, r.x + 2, r.w - 4, key_line({{"Enter", "Apply"}, {"Esc", "Back"}}));
        more_marks(s, r, top_ > 0, top_ + rows_ < n);
    }

    outcome key(int k) override {
        if (k == key::escape || k == 'q' || k == 'p')
            return {true, {}};
        if (k == key::enter)
            return {true, [chosen = chosen_, at = at_] { chosen(at); }};
        move_cursor(k, at_, static_cast<int>(presets().size()), rows_);
        return {};
    }

private:
    std::function<void(int)> chosen_;
    int at_ = 0, top_ = 0, rows_ = 8;
};

} // namespace

text_line key_line(const hints& keys) {
    text_line out;
    for (const auto& [k, label] : keys) {
        if (!out.empty())
            out.push_back({"   ", role::dim});
        out.push_back({k, role::acc_plain, true});
        out.push_back({" " + label, role::dim});
    }
    return out;
}

std::unique_ptr<popup_box> make_message(std::string title, role title_role, std::vector<text_line> lines, text_line foot,
                                        std::function<outcome(int)> act, int width) {
    return std::make_unique<message_popup>(std::move(title), title_role, std::move(lines), std::move(foot),
                                           std::move(act), width);
}
std::unique_ptr<popup_box> make_pick(pick_setup setup) { return std::make_unique<pick_popup>(std::move(setup)); }
std::unique_ptr<popup_box> make_number(number_setup setup) { return std::make_unique<number_popup>(std::move(setup)); }
std::unique_ptr<popup_box> make_presets(std::function<void(int)> chosen) {
    return std::make_unique<presets_popup>(std::move(chosen));
}

} // namespace ss_edit::ui
