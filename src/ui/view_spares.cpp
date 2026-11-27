// A grid of spares: a row to a kind of component, a column to a tier.
#include "view.h"

#include <algorithm>
#include <array>

namespace ss_edit::ui {

namespace {

class spares_view : public view {
public:
    explicit spares_view(const context& c) {
        for (const auto& f : c.fields) {
            if (f.section != "Spares")
                continue;
            if (rows_.empty() || rows_.back().component != f.where.component)
                rows_.push_back({f.where.component, {}});
            rows_.back().keys[static_cast<std::size_t>(f.where.tier - 1)] = f.key;
        }
    }

    void draw(surface& s, rect body, const context& c) override {
        const int w = body.w;
        const int cw = w >= 112 ? 36 : w >= 100 ? 32 : 26;
        const int bar = w >= 112 ? 8 : w >= 100 ? 4 : 0;
        int total = 0, kinds = 0;
        for (const auto& r : rows_)
            for (const auto& k : r.keys)
                if (const auto* f = c.by_key(k))
                    total += f->get(), ++kinds;
        const int count = static_cast<int>(rows_.size());
        const int inside = body.h - 2;
        const int step = inside >= count * 2 + 1 ? 2 : 1;
        const int visible = std::max(1, (inside - 2) / step + (step == 2 ? 1 : 0));
        top_ = scrolled(top_, row_, visible, count);
        auto foot = std::to_string(total) + " Spares of " + std::to_string(kinds) + " Kinds";
        if (const auto range = shown_range(c.look, top_, visible, count); !range.empty())
            foot = range;
        s.box(body, "Spares in the Hold", role::acc_spares, true, foot);
        s.clip({body.y + 1, body.x + 1, body.h - 2, w - 2});
        for (int t = 0; t < 3; ++t) {
            const role colour = t == 2 ? role::tier3 : t == 1 ? role::tier2 : role::tier1;
            int x = body.x + 2 + t * cw;
            x += s.put(body.y + 1, x, "Tier " + std::to_string(t + 1) + "  ", colour);
            for (int p = 0; p < 3; ++p)
                x += s.sign(body.y + 1, x, p <= t ? glyph::pip : glyph::pip_empty, p <= t ? colour : role::faint);
        }
        for (int i = 0; i < visible && top_ + i < count; ++i) {
            const int y = body.y + 3 + i * step, n = top_ + i;
            for (int t = 0; t < 3; ++t) {
                const auto* f = c.by_key(rows_[static_cast<std::size_t>(n)].keys[static_cast<std::size_t>(t)]);
                if (!f)
                    continue;
                const int b = body.x + 1 + t * cw, value = f->get();
                const bool cursor = n == row_ && t == tier_;
                const role colour = t == 2 ? role::tier3 : t == 1 ? role::tier2 : role::tier1;
                if (cursor) {
                    s.shade(y, b, cw - (bar ? 1 : 0), ground::tint);
                    s.sign(y, b, glyph::pointer, role::acc_spares, true);
                }
                s.fit(y, b + 1, 19, f->label, colour);
                const auto number = f->show(value);
                const int len = columns(number);
                s.put(y, b + 25 - len, number, value ? role::text : role::off, value != 0);
                if (c.changed(*f))
                    s.sign(y, b + 24 - len, glyph::changed, role::changed, true);
                if (cursor)
                    s.chip(y, b + 20, 6, role::acc_spares);
                if (cursor && c.changed(*f))
                    s.chip(y, b + 20, 6, role::acc_spares);
                if (bar)
                    s.gauge(y, b + 27, bar, value, f->scale > 0 ? f->scale : 10, role::acc_spares);
                c.mark(s, *f, y, b + 1, std::min(19, columns(f->label)), b + 1, cw - 2);
            }
        }
        s.unclip();
    }

    bool key(int k, context&) override {
        if (rows_.empty())
            return false;
        const int count = static_cast<int>(rows_.size());
        if (k == key::left || k == 'h' || k == key::right || k == 'l') {
            const int by = k == key::left || k == 'h' ? -1 : 1;
            for (int t = tier_ + by; t >= 0 && t < 3; t += by)
                if (has(row_, t)) {
                    tier_ = t;
                    break;
                }
            return true;
        }
        if (!move_cursor(k, row_, count, 5))
            return false;
        while (tier_ > 0 && !has(row_, tier_))
            --tier_;
        return true;
    }

    field* current(const context& c) override {
        return rows_.empty() ? nullptr
                             : c.by_key(rows_[static_cast<std::size_t>(row_)].keys[static_cast<std::size_t>(tier_)]);
    }

    bool reveal(const std::string& wanted, const context&) override {
        for (std::size_t r = 0; r < rows_.size(); ++r)
            for (int t = 0; t < 3; ++t)
                if (rows_[r].keys[static_cast<std::size_t>(t)] == wanted) {
                    row_ = static_cast<int>(r), tier_ = t;
                    return true;
                }
        return false;
    }

    std::vector<std::string> order(const context&) const override {
        std::vector<std::string> out;
        for (const auto& r : rows_)
            for (const auto& k : r.keys)
                if (!k.empty())
                    out.push_back(k);
        return out;
    }

    hints help(const context& c) const override {
        return {{c.look.unicode ? "↑↓←→" : "Arrows", "Move"}, {"+/-", "Change"}, {"[ ]", "By Ten"},
                {"Enter", "Type"}, {"m", "Most"}, {"0", "Zero"}, {"/", "Find"}, {"u", "Undo"}, {"w", "Write"},
                {"q", "Quit"}};
    }

private:
    struct row {
        int component;
        std::array<std::string, 3> keys;
    };
    bool has(int r, int t) const { return !rows_[static_cast<std::size_t>(r)].keys[static_cast<std::size_t>(t)].empty(); }

    std::vector<row> rows_;
    int row_ = 0, tier_ = 0, top_ = 0;
};

} // namespace

std::unique_ptr<view> make_spares(const context& c) { return std::make_unique<spares_view>(c); }

} // namespace ss_edit::ui
