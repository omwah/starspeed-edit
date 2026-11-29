// A table of the species: status, met, treaty and standing; those of this cluster first. What the species under the
// cursor trades is below it where there is room, and otherwise takes its place at the press of a key.
#include "view.h"

#include <algorithm>
#include <array>

namespace ss_edit::ui {

namespace {

class species_view : public view {
public:
    explicit species_view(const context& c) {
        for (const auto& f : c.fields) {
            if (f.section != "Species" || f.where.aspect > 2)
                continue;
            if (species_.empty() || species_.back().number != f.where.species)
                species_.push_back({f.where.species, f.group, !f.tag.empty(), {}});
            species_.back().keys[static_cast<std::size_t>(f.where.aspect)] = f.key;
        }
    }

    void draw(surface& s, rect body, const context& c) override {
        split_ = body.h >= table_least + trade_rows;
        if (split_) {
            table(s, {body.y, body.x, body.h - trade_rows, body.w}, c);
            trade(s, {body.y + body.h - trade_rows, body.x, trade_rows, body.w}, false, c);
        } else if (trading_) {
            trade(s, body, true, c);
        } else {
            table(s, body, c);
        }
    }

    bool key(int k, context&) override {
        if (k == 't' && !split_) {
            trading_ = !trading_;
            return true;
        }
        if (page() && k == key::escape) {
            trading_ = false;
            return true;
        }
        if (k == key::left || k == 'h') {
            column_ = std::max(0, column_ - 1);
            return true;
        }
        if (k == key::right || k == 'l') {
            column_ = std::min(2, column_ + 1);
            return true;
        }
        return move_cursor(k, row_, static_cast<int>(species_.size()), 10);
    }

    // (On the trade page nothing can be changed.)
    field* current(const context& c) override {
        return species_.empty() || page()
                   ? nullptr
                   : c.by_key(species_[static_cast<std::size_t>(row_)].keys[static_cast<std::size_t>(column_)]);
    }

    std::string summary(const context&) const override { return "Trade | Shown Only | t Goes Back to the Table"; }

    bool reveal(const std::string& wanted, const context&) override {
        for (std::size_t r = 0; r < species_.size(); ++r)
            for (int a = 0; a < 3; ++a)
                if (species_[r].keys[static_cast<std::size_t>(a)] == wanted) {
                    row_ = static_cast<int>(r), column_ = a, trading_ = false;
                    return true;
                }
        return false;
    }

    std::vector<std::string> order(const context&) const override {
        std::vector<std::string> out;
        for (const auto& r : species_)
            for (const auto& k : r.keys)
                if (!k.empty())
                    out.push_back(k);
        return out;
    }

    hints help(const context& c) const override {
        if (page())
            return {{c.look.unicode ? "↑↓" : "^v", "Another Species"}, {"t", "Table"}, {"u", "Undo"}, {"w", "Write"},
                    {"q", "Quit"}};
        hints out{{c.look.unicode ? "↑↓←→" : "Arrows", "Move"}, {"+/-", "Change"}};
        if (!split_)
            out.push_back({"t", "Trade"});
        for (const auto& h : hints{{"Space", "Yes/No"}, {"Enter", "Type"}, {"/", "Find"}, {"u", "Undo"},
                                   {"[ ]", "By Ten"}, {"w", "Write"}, {"q", "Quit"}})
            out.push_back(h);
        return out;
    }

private:
    struct entry {
        int number;
        std::string name;
        bool here;
        std::array<std::string, 3> keys;
    };

    // The trade box: its border, the headings, up to twelve lines of items (23 in two columns), and a note.
    static constexpr int trade_rows = 16, table_least = 14;

    bool page() const { return trading_ && !split_; }

    void table(surface& s, rect body, const context& c) {
        const auto here = static_cast<int>(std::count_if(species_.begin(), species_.end(), [](auto& r) { return r.here; }));
        const int elsewhere = static_cast<int>(species_.size()) - here;
        bool unknown = false;
        for (const auto& r : species_)
            unknown |= state_of(c.save, c.names, r.number) == species_state::unknown;
        // The lines of the table: a rule (-1 this cluster, -2 elsewhere) or a species.
        std::vector<int> lines;
        int cursor_line = 0;
        for (int i = 0; i < static_cast<int>(species_.size()); ++i) {
            if (i == 0 && here)
                lines.push_back(-1);
            if (i == here && elsewhere)
                lines.push_back(-2);
            if (i == row_)
                cursor_line = static_cast<int>(lines.size());
            lines.push_back(i);
        }
        const int rows = body.h - 3, count = static_cast<int>(lines.size());
        // (A species' rule comes into sight with it.)
        top_ = scrolled(top_, cursor_line, rows, count);
        if (top_ == cursor_line && top_ > 0 && lines[static_cast<std::size_t>(top_ - 1)] < 0)
            --top_;
        int first = 0, seen = 0;
        for (int i = 0; i < count && i < top_ + rows; ++i)
            if (lines[static_cast<std::size_t>(i)] >= 0)
                i < top_ ? ++first : ++seen;
        s.box(body, "Species", role::acc_species, true,
              shown_range(c.look, first, seen, static_cast<int>(species_.size())));
        s.clip({body.y + 1, body.x + 1, body.h - 2, body.w - 2});
        const int x = body.x;
        s.put(body.y + 1, x + 3, "Species", role::dim);
        s.put(body.y + 1, x + 18, "Status", role::dim);
        s.put(body.y + 1, x + 29, "Met", role::dim);
        s.put(body.y + 1, x + 37, "Treaty", role::dim);
        s.put(body.y + 1, x + 44, "Standing", role::dim);
        const auto dot = std::string(c.look.sign(glyph::dot));
        s.put(body.y + 1, x + 53, "1", role::dim);
        s.put(body.y + 1, x + 58, dot, role::dim);
        s.put(body.y + 1, x + 64, "12", role::dim);
        s.put(body.y + 1, x + 70, dot, role::dim);
        s.put(body.y + 1, x + 75, "24", role::dim);
        for (int i = 0; i < rows && top_ + i < count; ++i) {
            const int y = body.y + 2 + i, n = lines[static_cast<std::size_t>(top_ + i)];
            if (n < 0) {
                for (int at = x + 2; at < x + body.w - 2; ++at)
                    s.sign(y, at, glyph::box_h, role::faint);
                const auto title = n == -1 ? " In This Cluster " + dot + " " + std::to_string(here) + " "
                                           : std::string(unknown ? " Others " : " Elsewhere ") + dot + " " +
                                                     std::to_string(elsewhere) + " ";
                s.put(y, x + 4, title, role::dim);
                continue;
            }
            row(s, y, x, body.w, species_[static_cast<std::size_t>(n)], n == row_, c);
        }
        s.unclip();
    }

    void row(surface& s, int y, int x, int w, const entry& r, bool cursor, const context& c) {
        if (cursor) {
            s.shade(y, x + 1, w - 2, ground::tint);
            s.sign(y, x + 1, glyph::pointer, role::acc_species, true);
        }
        s.fit(y, x + 3, 14, r.name, role::text, align::left, r.here);
        if (const auto* f = c.by_key(status_key(r))) {
            const auto state = static_cast<species_state>(f->get());
            const role colour = state == species_state::alive       ? role::good
                                : state == species_state::destroyed ? role::bad
                                : state == species_state::unknown   ? role::warn
                                                                 : role::dim;
            s.put(y, x + 18, f->show(f->get()), colour, state == species_state::destroyed);
        }
        bool matched = false;
        for (int a = 0; a < 3; ++a) {
            const auto* f = c.by_key(r.keys[static_cast<std::size_t>(a)]);
            if (!f)
                continue;
            matched |= c.matches(*f);
            const int value = f->get();
            const bool on = cursor && a == column_;
            if (a < 2) {
                const int at = x + (a == 0 ? 29 : 37);
                const role colour = value ? role::good : role::off;
                const int n = s.sign(y, at, value ? glyph::yes : glyph::no, colour);
                const int m = s.put(y, at + n + 1, f->show(value), colour);
                if (c.changed(*f))
                    s.sign(y, at - 1, glyph::changed, role::changed, true);
                if (on) {
                    s.chip(y, at - 1, n + m + 3, role::acc_species);
                }
            } else {
                const role colour = value >= 17 ? role::stand_high : value >= 9 ? role::stand_mid : role::stand_low;
                const auto number = f->show(value);
                const int len = columns(number);
                s.put(y, x + 50 - len, number, colour, value >= 17);
                if (c.changed(*f))
                    s.sign(y, x + 49 - len, glyph::changed, role::changed, true);
                if (on)
                    s.chip(y, x + 45, 6, role::acc_species);
                s.gauge(y, x + 53, 24, value, 24, colour);
            }
        }
        if (!c.find.empty()) {
            if (matched)
                s.recolour(y, x + 3, std::min(14, columns(r.name)), role::match);
            else
                s.recolour(y, x + 3, w - 4, role::dim);
        }
    }

    static std::string status_key(const entry& r) {
        const auto& met = r.keys.front();
        return met.substr(0, met.rfind('.')) + ".status";
    }

    // What the species under the cursor sells and buys, in two columns of items.
    void trade(surface& s, rect r, bool focused, const context& c) {
        if (species_.empty())
            return;
        const auto& e = species_[static_cast<std::size_t>(row_)];
        const auto dot = " " + std::string(c.look.sign(glyph::dot)) + " ";
        const auto* status = c.by_key(status_key(e));
        s.box(r, "Trade" + dot + e.name + (status ? dot + status->show(status->get()) : std::string()),
              role::acc_species, focused);
        s.clip({r.y + 1, r.x + 1, r.h - 2, r.w - 2});
        const auto offer = trade_of(c.save, c.names, e.number);
        if (!offer.known) {
            s.put(r.y + 2, r.x + 3, "Unknown: this save does not hold these prices.", role::warn);
            s.put(r.y + 3, r.x + 3, "Start with --data and the game files to see them.", role::text);
        } else if (offer.items.empty()) {
            s.put(r.y + 2, r.x + 3, "Sells nothing and buys nothing.", role::text);
        } else {
            const int count = static_cast<int>(offer.items.size()), rows = (count + 1) / 2;
            const int wide = std::min(50, (r.w - 4) / 2);
            for (int column = 0; column < 2; ++column) {
                const int x = r.x + 3 + column * wide;
                if (column * rows >= count)
                    break;
                s.put(r.y + 1, x, "Item", role::dim);
                s.put(r.y + 1, x + 23, "Sells", role::dim);
                s.put(r.y + 1, x + 30, "Buys", role::dim);
            }
            for (int i = 0; i < count; ++i) {
                const auto& item = offer.items[static_cast<std::size_t>(i)];
                const int x = r.x + 3 + i / rows * wide, y = r.y + 2 + i % rows;
                s.fit(y, x, 22, item.name, role::text);
                const auto price = [&](int at, int width, int value) {
                    if (value)
                        s.fit(y, at, width, std::to_string(value), role::text, align::right);
                    else
                        s.sign(y, at + width - 1, glyph::nothing, role::faint);
                };
                price(x + 23, 5, item.sells);
                price(x + 30, 4, item.buys);
            }
            if (r.h - 3 >= rows + 1)
                s.put(r.y + r.h - 2, r.x + 3, "Standard prices. Some talks offer their own.", role::dim);
        }
        s.unclip();
    }

    std::vector<entry> species_;
    int row_ = 0, column_ = 0, top_ = 0;
    bool trading_ = false, split_ = false;
};

} // namespace

std::unique_ptr<view> make_species(const context& c) { return std::make_unique<species_view>(c); }

} // namespace ss_edit::ui
