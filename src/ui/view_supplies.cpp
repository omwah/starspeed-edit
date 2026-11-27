// Two boxes of gauges: what the ship holds, and the resources toward the expedition's goal.
#include "view.h"

#include <algorithm>
#include <array>

namespace ss_edit::ui {

namespace {

class supplies_view : public view {
public:
    explicit supplies_view(const context& c) {
        for (const auto& f : c.fields)
            if (f.section == "Supplies")
                (f.where.resource >= 0 ? resources_ : ship_).push_back(f.key);
    }

    void draw(surface& s, rect body, const context& c) override {
        const int w = body.w;
        const int gw = w >= 120 ? 40 : w >= 100 ? 30 : 20;
        const rect ship{body.y, body.x, static_cast<int>(ship_.size()) + 3, w};
        const rect hold{body.y + ship.h, body.x, static_cast<int>(resources_.size()) + 3, w};
        const bool in_ship = at_ < static_cast<int>(ship_.size());
        panel(s, ship, "Ship", in_ship, c, {"Supply", "Against What the Base Gives", "Note"}, gw);
        panel(s, hold, "Resources in the Hold", !in_ship, c,
              {"Resource", "Toward the Goal of " + std::to_string(c.save.goal()), "Goal"}, gw);
        const auto keys = order(c);
        for (int i = 0; i < static_cast<int>(keys.size()); ++i) {
            auto* f = c.by_key(keys[static_cast<std::size_t>(i)]);
            if (!f)
                continue;
            const bool top = i < static_cast<int>(ship_.size());
            const int y = top ? ship.y + 2 + i : hold.y + 2 + i - static_cast<int>(ship_.size());
            row(s, y, body.x, w, gw, *f, i == at_, c);
        }
    }

    bool key(int k, context& c) override {
        return move_cursor(k, at_, static_cast<int>(order(c).size()), 4);
    }

    field* current(const context& c) override {
        const auto keys = order(c);
        return at_ < static_cast<int>(keys.size()) ? c.by_key(keys[static_cast<std::size_t>(at_)]) : nullptr;
    }

    bool reveal(const std::string& wanted, const context& c) override {
        const auto keys = order(c);
        const auto it = std::find(keys.begin(), keys.end(), wanted);
        if (it == keys.end())
            return false;
        at_ = static_cast<int>(it - keys.begin());
        return true;
    }

    std::vector<std::string> order(const context&) const override {
        auto out = ship_;
        out.insert(out.end(), resources_.begin(), resources_.end());
        return out;
    }

    hints help(const context& c) const override {
        const auto arrows = std::string(c.look.unicode ? "↑↓" : "^v");
        return {{arrows, "Move"},    {"+/-", "Change"}, {"[ ]", "By Ten"}, {"Enter", "Type"}, {"m", "Most"},
                {"0", "Zero"},       {"/", "Find"},     {"u", "Undo"},     {"w", "Write"},    {"q", "Quit"}};
    }

private:
    void panel(surface& s, rect r, const std::string& title, bool focused, const context&,
               const std::array<std::string, 3>& heads, int gw) {
        s.box(r, title, role::acc_supplies, focused);
        s.put(r.y + 1, r.x + 3, heads[0], role::dim);
        s.put(r.y + 1, r.x + 23, "Held", role::dim);
        s.fit(r.y + 1, r.x + 29, gw + 5, heads[1], role::dim);
        s.fit(r.y + 1, r.x + 29 + gw + 6, std::max(0, r.w - 37 - gw), heads[2], role::dim);
    }

    void row(surface& s, int y, int x, int w, int gw, field& f, bool cursor, const context& c) {
        const int value = f.get(), resource = f.where.resource;
        if (cursor)
            s.shade(y, x + 1, w - 2, ground::tint);
        gutter(s, y, x + 1, cursor, cursor, c.changed(f), role::acc_supplies);
        const role named = resource >= 0 ? resource_role(resource) : role::text;
        s.fit(y, x + 3, 18, f.label, named);
        const auto number = f.show(value);
        const int n = columns(number);
        s.put(y, x + 27 - n, number, named, true);
        if (cursor)
            s.chip(y, x + 26 - n, n + 2, role::acc_supplies);
        const int scale = std::max(0, f.scale);
        role bar = role::acc_supplies;
        if (resource >= 0)
            bar = resource_role(resource);
        else if (f.key == "fuel")
            bar = value * 2 >= scale ? role::good : value * 5 >= scale ? role::warn : role::bad;
        if (scale > 0) {
            s.gauge(y, x + 29, gw, value, scale, bar);
            if (value > scale)
                s.fit(y, x + 30 + gw, 5, "+" + std::to_string(value - scale), role::dim);
        }
        const int note_x = x + 35 + gw, note_w = std::max(0, x + w - 1 - note_x);
        if (resource >= 0) {
            const bool met = value >= scale;
            s.sign(y, note_x, met ? glyph::yes : glyph::no, met ? role::good : role::off);
            s.fit(y, note_x + 2, note_w - 2,
                  met ? std::string("Met") : "Needs " + std::to_string(scale - value) + " More",
                  met ? role::good : role::off);
        } else if (f.key == "fuel" && f.note) {
            s.fit(y, note_x, note_w, f.note(), role::dim);
        } else if (f.key == "missiles" || f.key == "pods") {
            s.fit(y, note_x, note_w, "The base gives " + std::to_string(f.top), role::dim);
        }
        c.mark(s, f, y, x + 3, std::min(18, columns(f.label)), x + 3, w - 4);
    }

    std::vector<std::string> ship_, resources_;
    int at_ = 0;
};

} // namespace

std::unique_ptr<view> make_supplies(const context& c) { return std::make_unique<supplies_view>(c); }

} // namespace ss_edit::ui
