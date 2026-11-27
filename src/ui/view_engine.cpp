// The five ship systems as a board of signs on the left, and the slots of one of them as a table.
#include "view.h"

#include <algorithm>
#include <array>

namespace ss_edit::ui {

namespace {

struct slot_look {
    glyph sign;
    role colour;
    const char* word;
};

slot_look looks(slot_state s) {
    switch (s) {
    case slot_state::working: return {glyph::pip, role::good, "Working"};
    case slot_state::not_working: return {glyph::not_working, role::warn, "Not Working"};
    case slot_state::damaged: return {glyph::damaged, role::bad, "Damaged"};
    default: return {glyph::nothing, role::off, "Empty"};
    }
}

class engine_view : public view {
public:
    explicit engine_view(const context& c) {
        for (const auto& f : c.fields) {
            if (f.section != "Engine Room")
                continue;
            if (f.kind == field_kind::slot) {
                systems_[static_cast<std::size_t>(f.where.ship_system)].push_back(static_cast<int>(flat_.size()));
                flat_.push_back(f.key);
            } else {
                panels_ = f.key;
            }
        }
        slots_ = static_cast<int>(flat_.size());
        if (!panels_.empty())
            flat_.push_back(panels_);
    }

    void draw(surface& s, rect body, const context& c) override {
        if (flat_.empty()) {
            notice(s, body);
            return;
        }
        const int lw = body.w >= 100 ? 34 : 26;
        board(s, {body.y, body.x, body.h, lw}, c);
        table(s, {body.y, body.x + lw, body.h, body.w - lw}, body.w >= 100, c);
    }

    bool key(int k, context& c) override {
        if (flat_.empty())
            return false;
        if (on_board_) {
            int row = system_of(at_);
            const int rows = panels_.empty() ? 5 : 6;
            if (move_cursor(k, row, rows, rows)) {
                at_ = row >= 5 ? slots_ : first_of(row);
                return true;
            }
            if (k == key::right || k == key::enter || k == 'l') {
                on_board_ = false;
                return true;
            }
            return k == key::left || k == 'h';
        }
        if (k == key::left || k == 'h') {
            on_board_ = true;
            return true;
        }
        if (k == key::right || k == 'l')
            return true;
        if (k == key::page_up || k == key::page_down) {
            const int row = std::clamp(system_of(at_) + (k == key::page_up ? -1 : 1), 0, panels_.empty() ? 4 : 5);
            at_ = row >= 5 ? slots_ : first_of(row);
            return true;
        }
        (void)c;
        return move_cursor(k, at_, static_cast<int>(flat_.size()), 10);
    }

    field* current(const context& c) override {
        if (on_board_ || flat_.empty())
            return nullptr;
        return c.by_key(flat_[static_cast<std::size_t>(at_)]);
    }

    std::string summary(const context& c) const override {
        if (flat_.empty())
            return {};
        const int g = system_of(at_);
        if (g >= 5)
            return "Panels Broken by Ramming";
        std::array<int, 4> count{};
        for (const int i : systems_[static_cast<std::size_t>(g)])
            if (const auto* f = c.by_key(flat_[static_cast<std::size_t>(i)]))
                ++count[static_cast<std::size_t>(f->state())];
        const auto n = [&](slot_state s) { return count[static_cast<std::size_t>(s)]; };
        return ship_system_name(g) + " | " + std::to_string(systems_[static_cast<std::size_t>(g)].size()) +
               " slots: " + std::to_string(n(slot_state::working)) + " working, " +
               std::to_string(n(slot_state::not_working)) + " not working, " + std::to_string(n(slot_state::damaged)) +
               " damaged, " + std::to_string(n(slot_state::empty)) + " empty";
    }

    bool reveal(const std::string& wanted, const context&) override {
        const auto it = std::find(flat_.begin(), flat_.end(), wanted);
        if (it == flat_.end())
            return false;
        at_ = static_cast<int>(it - flat_.begin()), on_board_ = false;
        return true;
    }

    std::vector<std::string> order(const context&) const override { return flat_; }

    hints help(const context& c) const override {
        const bool u = c.look.unicode;
        if (on_board_)
            return {{u ? "↑↓" : "^v", "Move"}, {u ? "→" : ">", "Slots"}, {"1-6", "Section"}, {"p", "Presets"},
                    {"/", "Find"},             {"u", "Undo"},            {"w", "Write"},     {"?", "Help"},
                    {"q", "Quit"}};
        if (flat_.empty())
            return {{"1-6", "Section"}, {"Tab", "Next Section"}, {"p", "Presets"}, {"/", "Find"},
                    {"u", "Undo"},      {"w", "Write"},          {"?", "Help"},    {"q", "Quit"}};
        return {{u ? "↑↓" : "^v", "Move"}, {"+/-", "Change"}, {"Space", "Next"}, {"Enter", "Pick"}, {"m", "Best"},
                {"0", "Empty"},            {"/", "Find"},     {"u", "Undo"},     {"w", "Write"},    {"q", "Quit"}};
    }

private:
    int system_of(int i) const {
        if (i >= slots_)
            return 5;
        for (int g = 0; g < 5; ++g)
            for (const int n : systems_[static_cast<std::size_t>(g)])
                if (n == i)
                    return g;
        return 0;
    }
    int first_of(int g) const {
        const auto& list = systems_[static_cast<std::size_t>(g)];
        return list.empty() ? 0 : list.front();
    }

    void notice(surface& s, rect body) {
        s.box(body, "Engine Room", role::acc_engine, true);
        const auto centred = [&](int y, std::string_view text) {
            s.put(y, body.x + std::max(1, (body.w - columns(text)) / 2), text, role::text);
        };
        centred(body.y + body.h / 2 - 2, "Nothing to edit here for this save.");
        centred(body.y + body.h / 2, "This port save is too old to hold a ship.");
    }

    void board(surface& s, rect r, const context& c) {
        s.box(r, "Ship Systems", role::acc_engine, on_board_);
        s.clip({r.y + 1, r.x + 1, r.h - 2, r.w - 2});
        const int here = system_of(at_);
        const bool wide = r.w >= 34;
        for (int g = 0; g < 5; ++g) {
            const int y = r.y + 1 + g * 3;
            const auto& list = systems_[static_cast<std::size_t>(g)];
            bool changed = false;
            int working = 0, x = r.x + 3, last = -1, matched = 0;
            for (const int i : list) {
                const auto* f = c.by_key(flat_[static_cast<std::size_t>(i)]);
                if (!f)
                    continue;
                changed |= c.changed(*f);
                matched += c.matches(*f) ? 1 : 0;
                const auto state = f->state();
                working += state == slot_state::working ? 1 : 0;
                if (last >= 0 && f->where.component != last)
                    ++x;
                last = f->where.component;
                const auto l = looks(state);
                x += s.sign(y + 1, x, l.sign, l.colour);
            }
            const bool cursor = here == g;
            if (cursor && on_board_)
                s.shade(y, r.x + 1, r.w - 2, ground::tint);
            gutter(s, y, r.x + 1, cursor, on_board_, changed, role::acc_engine);
            const auto name = ship_system_name(g);
            s.put(y, r.x + 3, name, role::text, cursor);
            if (cursor && on_board_)
                s.chip(y, r.x + 3, columns(name), role::acc_engine);
            if (!c.find.empty() && matched == 0)
                s.recolour(y, r.x + 3, r.w - 4, role::dim);
            const auto count = std::to_string(working) + "/" + std::to_string(list.size());
            const int total = static_cast<int>(list.size());
            s.put(y + 1, r.x + r.w - 1 - columns(count) - (wide ? 1 : 0), count,
                  working == total ? role::good : working == 0 ? role::bad : role::warn);
        }
        if (const auto* f = c.by_key(panels_)) {
            const int y = r.y + 16;
            const bool cursor = here == 5;
            if (cursor)
                s.shade(y, r.x + 1, r.w - 2, ground::tint);
            gutter(s, y, r.x + 1, cursor, on_board_, c.changed(*f), role::acc_engine);
            s.put(y, r.x + 3, f->label, role::text, cursor);
            if (cursor && on_board_)
                s.chip(y, r.x + 3, columns(f->label), role::acc_engine);
            const auto value = f->show(f->get());
            s.put(y, r.x + r.w - 1 - columns(value) - (wide ? 1 : 0), value, f->get() ? role::warn : role::dim);
        }
        if (wide && r.h >= 23) {
            const int y = r.y + 18;
            int x = r.x + 3;
            x += s.sign(y, x, glyph::pip, role::good);
            x += s.sign(y, x, glyph::pip, role::good);
            x += s.sign(y, x, glyph::pip_empty, role::faint);
            s.put(y, x + 1, "Tier 2 of 3, Working", role::dim);
            x = r.x + 3;
            x += s.sign(y + 1, x, glyph::not_working, role::warn);
            x += s.sign(y + 1, x, glyph::not_working, role::warn);
            x += s.sign(y + 1, x, glyph::pip_empty, role::faint);
            s.put(y + 1, x + 1, "Fitted, Not Working", role::dim);
            s.sign(y + 2, r.x + 3, glyph::damaged, role::bad);
            s.put(y + 2, r.x + 7, "Damaged", role::dim);
            s.sign(y + 2, r.x + 18, glyph::nothing, role::off);
            s.put(y + 2, r.x + 21, "Empty", role::dim);
        }
        s.unclip();
    }

    void table(surface& s, rect r, bool wide, const context& c) {
        const int here = system_of(at_);
        const bool focused = !on_board_;
        if (here >= 5) {
            s.box(r, "Panels Broken by Ramming", role::acc_engine, focused);
            if (const auto* f = c.by_key(panels_)) {
                const int y = r.y + 2;
                s.shade(y, r.x + 1, r.w - 2, ground::tint);
                gutter(s, y, r.x + 1, true, focused, c.changed(*f), role::acc_engine);
                s.put(y, r.x + 3, f->label, role::text);
                const auto value = f->show(f->get());
                s.put(y, r.x + 20, value, f->get() ? role::warn : role::good);
                if (focused)
                    s.chip(y, r.x + 19, columns(value) + 2, role::acc_engine);
                s.put(y + 2, r.x + 3, "Set to None to mend them.", role::dim);
            }
            return;
        }
        const auto& list = systems_[static_cast<std::size_t>(here)];
        const int fitted_x = wide ? 20 : 17, tier_x = wide ? 43 : 37, state_x = wide ? 50 : 42;
        int working = 0;
        for (const int i : list)
            if (const auto* f = c.by_key(flat_[static_cast<std::size_t>(i)]))
                working += f->state() == slot_state::working ? 1 : 0;
        const int rows = r.h - 3, count = static_cast<int>(list.size());
        const int cursor_row = at_ - first_of(here);
        top_ = scrolled(top_, cursor_row, rows, count);
        auto foot = std::to_string(working) + " of " + std::to_string(count) + " Working";
        if (const auto range = shown_range(c.look, top_, rows, count); !range.empty())
            foot = range;
        s.box(r, ship_system_name(here), role::acc_engine, focused, foot);
        s.clip({r.y + 1, r.x + 1, r.h - 2, r.w - 2});
        s.put(r.y + 1, r.x + 3, "Slot", role::dim);
        s.put(r.y + 1, r.x + fitted_x, "Fitted", role::dim);
        s.put(r.y + 1, r.x + tier_x, "Tier", role::dim);
        s.put(r.y + 1, r.x + state_x, "State", role::dim);
        const bool notes = r.w >= 90;
        if (notes)
            s.put(r.y + 1, r.x + 64, "Note", role::dim);
        for (int i = 0; i < rows && top_ + i < count; ++i) {
            const int index = list[static_cast<std::size_t>(top_ + i)];
            const auto* f = c.by_key(flat_[static_cast<std::size_t>(index)]);
            if (!f)
                continue;
            const int y = r.y + 2 + i, value = f->get();
            const bool cursor = index == at_;
            if (cursor)
                s.shade(y, r.x + 1, r.w - 2, ground::tint);
            gutter(s, y, r.x + 1, cursor, focused, c.changed(*f), role::acc_engine);
            s.fit(y, r.x + 3, fitted_x - 4, f->label, role::text);
            const auto state = f->state();
            const auto l = looks(state);
            const auto name = value > 0 ? f->show(value) : std::string(c.look.sign(glyph::dash));
            const role tier = value >= 3 ? role::tier3 : value == 2 ? role::tier2 : value == 1 ? role::tier1 : role::off;
            const int room = tier_x - fitted_x - 1;
            const int n = std::min(columns(name), room);
            s.fit(y, r.x + fitted_x, n, name, tier);
            if (cursor && focused)
                s.chip(y, r.x + fitted_x - 1, n + 2, role::acc_engine);
            int x = r.x + tier_x;
            if (state == slot_state::damaged || state == slot_state::empty) {
                s.sign(y, x, l.sign, l.colour);
            } else {
                for (int t = 1; t <= f->where.tiers; ++t)
                    x += t <= value ? s.sign(y, x, l.sign, l.colour) : s.sign(y, x, glyph::pip_empty, role::faint);
            }
            s.put(y, r.x + state_x, l.word, l.colour);
            if (notes && state == slot_state::not_working && f->note)
                s.fit(y, r.x + 64, r.w - 65, f->note(), role::dim);
            c.mark(s, *f, y, r.x + 3, columns(f->label), r.x + 3, r.w - 4);
        }
        s.unclip();
    }

    std::array<std::vector<int>, 5> systems_;
    std::vector<std::string> flat_; ///< the slots, then the panels
    std::string panels_;
    int slots_ = 0, at_ = 0, top_ = 0;
    bool on_board_ = false;
};

} // namespace

std::unique_ptr<view> make_engine(const context& c) { return std::make_unique<engine_view>(c); }

} // namespace ss_edit::ui
