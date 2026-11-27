// A table of the races: met, treaty and standing; those of this cluster first.
#include "view.h"

#include <algorithm>
#include <array>

namespace ss_edit::ui {

namespace {

class races_view : public view {
public:
    explicit races_view(const context& c) {
        for (const auto& f : c.fields) {
            if (f.section != "Races")
                continue;
            if (races_.empty() || races_.back().number != f.where.race)
                races_.push_back({f.where.race, f.group, !f.tag.empty(), {}});
            races_.back().keys[static_cast<std::size_t>(f.where.aspect)] = f.key;
        }
    }

    void draw(surface& s, rect body, const context& c) override {
        const auto here = static_cast<int>(std::count_if(races_.begin(), races_.end(), [](auto& r) { return r.here; }));
        const int elsewhere = static_cast<int>(races_.size()) - here;
        // The lines of the table: a rule (-1 this cluster, -2 elsewhere) or a race.
        std::vector<int> lines;
        int cursor_line = 0;
        for (int i = 0; i < static_cast<int>(races_.size()); ++i) {
            if (i == 0 && here)
                lines.push_back(-1);
            if (i == here && elsewhere)
                lines.push_back(-2);
            if (i == row_)
                cursor_line = static_cast<int>(lines.size());
            lines.push_back(i);
        }
        const int rows = body.h - 3, count = static_cast<int>(lines.size());
        // (A race's rule comes into sight with it.)
        top_ = scrolled(top_, cursor_line, rows, count);
        if (top_ == cursor_line && top_ > 0 && lines[static_cast<std::size_t>(top_ - 1)] < 0)
            --top_;
        int first = 0, seen = 0;
        for (int i = 0; i < count && i < top_ + rows; ++i)
            if (lines[static_cast<std::size_t>(i)] >= 0)
                i < top_ ? ++first : ++seen;
        s.box(body, "Races", role::acc_races, true,
              shown_range(c.look, first, seen, static_cast<int>(races_.size())));
        s.clip({body.y + 1, body.x + 1, body.h - 2, body.w - 2});
        const int x = body.x;
        s.put(body.y + 1, x + 3, "Race", role::dim);
        s.put(body.y + 1, x + 18, "Met", role::dim);
        s.put(body.y + 1, x + 28, "Treaty", role::dim);
        s.put(body.y + 1, x + 37, "Standing", role::dim);
        const auto dot = std::string(c.look.sign(glyph::dot));
        s.put(body.y + 1, x + 48, "1", role::dim);
        s.put(body.y + 1, x + 53, dot, role::dim);
        s.put(body.y + 1, x + 59, "12", role::dim);
        s.put(body.y + 1, x + 65, dot, role::dim);
        s.put(body.y + 1, x + 70, "24", role::dim);
        for (int i = 0; i < rows && top_ + i < count; ++i) {
            const int y = body.y + 2 + i, n = lines[static_cast<std::size_t>(top_ + i)];
            if (n < 0) {
                for (int at = x + 2; at < x + body.w - 2; ++at)
                    s.sign(y, at, glyph::box_h, role::faint);
                const auto title = n == -1 ? " In This Cluster " + dot + " " + std::to_string(here) + " "
                                           : " Elsewhere " + dot + " " + std::to_string(elsewhere) + " ";
                s.put(y, x + 4, title, role::dim);
                continue;
            }
            race(s, y, x, body.w, races_[static_cast<std::size_t>(n)], n == row_, c);
        }
        s.unclip();
    }

    bool key(int k, context&) override {
        if (k == key::left || k == 'h') {
            column_ = std::max(0, column_ - 1);
            return true;
        }
        if (k == key::right || k == 'l') {
            column_ = std::min(2, column_ + 1);
            return true;
        }
        return move_cursor(k, row_, static_cast<int>(races_.size()), 10);
    }

    field* current(const context& c) override {
        return races_.empty()
                   ? nullptr
                   : c.by_key(races_[static_cast<std::size_t>(row_)].keys[static_cast<std::size_t>(column_)]);
    }

    bool reveal(const std::string& wanted, const context&) override {
        for (std::size_t r = 0; r < races_.size(); ++r)
            for (int a = 0; a < 3; ++a)
                if (races_[r].keys[static_cast<std::size_t>(a)] == wanted) {
                    row_ = static_cast<int>(r), column_ = a;
                    return true;
                }
        return false;
    }

    std::vector<std::string> order(const context&) const override {
        std::vector<std::string> out;
        for (const auto& r : races_)
            for (const auto& k : r.keys)
                if (!k.empty())
                    out.push_back(k);
        return out;
    }

    hints help(const context& c) const override {
        return {{c.look.unicode ? "↑↓←→" : "Arrows", "Move"}, {"+/-", "Change"}, {"[ ]", "By Ten"},
                {"Space", "Yes/No"}, {"Enter", "Type"}, {"/", "Find"}, {"u", "Undo"}, {"w", "Write"}, {"q", "Quit"}};
    }

private:
    struct entry {
        int number;
        std::string name;
        bool here;
        std::array<std::string, 3> keys;
    };

    void race(surface& s, int y, int x, int w, const entry& r, bool cursor, const context& c) {
        if (cursor) {
            s.shade(y, x + 1, w - 2, ground::tint);
            s.sign(y, x + 1, glyph::pointer, role::acc_races, true);
        }
        s.fit(y, x + 3, 14, r.name, role::text, align::left, r.here);
        bool matched = false;
        for (int a = 0; a < 3; ++a) {
            const auto* f = c.by_key(r.keys[static_cast<std::size_t>(a)]);
            if (!f)
                continue;
            matched |= c.matches(*f);
            const int value = f->get();
            const bool on = cursor && a == column_;
            if (a < 2) {
                const int at = x + (a == 0 ? 18 : 28);
                const role colour = value ? role::good : role::off;
                const int n = s.sign(y, at, value ? glyph::yes : glyph::no, colour);
                const int m = s.put(y, at + n + 1, f->show(value), colour);
                if (c.changed(*f))
                    s.sign(y, at - 1, glyph::changed, role::changed, true);
                if (on) {
                    s.chip(y, at - 1, n + m + 3, role::acc_races);
                }
            } else {
                const role colour = value >= 17 ? role::stand_high : value >= 9 ? role::stand_mid : role::stand_low;
                const auto number = f->show(value);
                const int len = columns(number);
                s.put(y, x + 42 - len, number, colour, value >= 17);
                if (c.changed(*f))
                    s.sign(y, x + 41 - len, glyph::changed, role::changed, true);
                if (on)
                    s.chip(y, x + 37, 6, role::acc_races);
                s.gauge(y, x + 48, 24, value, 24, colour);
            }
        }
        if (!c.find.empty()) {
            if (matched)
                s.recolour(y, x + 3, std::min(14, columns(r.name)), role::match);
            else
                s.recolour(y, x + 3, w - 4, role::dim);
        }
    }

    std::vector<entry> races_;
    int row_ = 0, column_ = 0, top_ = 0;
};

} // namespace

std::unique_ptr<view> make_races(const context& c) { return std::make_unique<races_view>(c); }

} // namespace ss_edit::ui
