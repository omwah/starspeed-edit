// What leads to the ending: the goals (shown only), the colonies and flags, what is carried, and what the game will do.
#include "view.h"

#include <algorithm>

namespace ss_edit::ui {

namespace {

class expedition_view : public view {
public:
    explicit expedition_view(const context& c) {
        rows_.push_back("goals");
        for (const auto& f : c.fields)
            if (f.section == "Supplies" && f.where.resource >= 0)
                resources_.push_back(f.key);
        rows_.insert(rows_.end(), resources_.begin(), resources_.end());
        rows_.push_back("colonies");
        at_ = static_cast<int>(rows_.size());
        for (const char* k : {"colony-flag", "congratulated"})
            if (c.by_key(k))
                flags_.push_back(k), rows_.push_back(k);
        for (const char* k : {"circuit", "trade-permit", "trajans"})
            if (const auto* f = c.by_key(k); f && !(f->idle && f->idle()))
                carried_.push_back(k), rows_.push_back(k);
        at_ = std::min(at_, static_cast<int>(rows_.size()) - 1);
    }

    void draw(surface& s, rect body, const context& c) override {
        const int w = body.w;
        const bool roomy = body.h >= 23;
        const int gw = w >= 120 ? 40 : w >= 100 ? 30 : 20;
        const rect top{body.y, body.x, roomy ? 10 : 8, w};
        const rect middle{top.y + top.h, body.x, 6, w};
        const rect bottom{middle.y + middle.h, body.x, roomy ? 6 : 5, w};
        const auto key_here = rows_[static_cast<std::size_t>(at_)];
        const bool upper = at_ <= static_cast<int>(resources_.size());
        const bool in_carried = is_carried(key_here);
        // The colonies' box gives up its right side to what is carried.
        const int cw = carried_.empty() ? 0 : 36, lw = w - cw;
        const auto row = [&](int y, const std::string& k, bool changed) {
            const bool cursor = k == key_here, right = is_carried(k);
            const int x = right ? body.x + lw : body.x, width = right ? cw : k == "colonies" || is_flag(k) ? lw : w;
            if (cursor)
                s.shade(y, x + 1, width - 2, ground::tint);
            gutter(s, y, x + 1, cursor, true, changed, role::acc_expedition);
        };

        s.box(top, "Resource Goals", role::acc_expedition, upper, "Shown Only: Enter Goes to Supplies");
        int met = 0;
        for (const auto& k : resources_)
            if (const auto* f = c.by_key(k))
                met += f->get() >= c.save.goal() ? 1 : 0;
        const int total = static_cast<int>(resources_.size());
        int y = top.y + 1;
        row(y, "goals", false);
        s.put(y, body.x + 3, "Goals Met", role::text);
        const role progress = met == total ? role::good : role::warn;
        s.put(y, body.x + 21, std::to_string(met) + " of " + std::to_string(total), progress, true);
        s.gauge(y, body.x + 29, gw, met, std::max(1, total), progress);
        if (key_here == "goals")
            s.chip(y, body.x + 20, 8, role::acc_expedition);
        y += roomy ? 2 : 1;
        s.put(y, body.x + 3, "Resource", role::dim);
        s.put(y, body.x + 23, "Held", role::dim);
        s.fit(y, body.x + 29, gw + 5, "Toward the Goal of " + std::to_string(c.save.goal()), role::dim);
        s.put(y++, body.x + 35 + gw, "Goal", role::dim);
        for (const auto& k : resources_) {
            const auto* f = c.by_key(k);
            if (!f)
                continue;
            const int value = f->get(), goal = c.save.goal();
            const bool done = value >= goal;
            row(y, k, c.changed(*f));
            const role colour = done ? resource_role(f->where.resource) : role::dim;
            s.fit(y, body.x + 3, 18, f->label, colour);
            const auto number = f->show(value);
            const int n = columns(number);
            s.put(y, body.x + 27 - n, number, colour);
            if (k == key_here)
                s.chip(y, body.x + 26 - n, n + 2, role::acc_expedition);
            s.gauge(y, body.x + 29, gw, value, std::max(1, goal), resource_role(f->where.resource));
            if (value > goal)
                s.put(y, body.x + 30 + gw, "+" + std::to_string(value - goal), role::dim);
            const int nx = body.x + 35 + gw;
            s.sign(y, nx, done ? glyph::yes : glyph::no, done ? role::good : role::off);
            s.put(y++, nx + 2, done ? std::string("Met") : "Needs " + std::to_string(goal - value) + " More",
                  done ? role::good : role::off);
        }

        s.box({middle.y, middle.x, middle.h, lw}, "Colonies", role::acc_expedition, !upper && !in_carried);
        const auto founded = colony_places(c.save);
        y = middle.y + 1;
        row(y, "colonies", false);
        s.put(y, body.x + 3, "Colonies Founded", role::text);
        const auto count = std::to_string(founded.size());
        s.put(y, body.x + 33 - columns(count), count, founded.empty() ? role::off : role::colony, true);
        if (key_here == "colonies")
            s.chip(y, body.x + 32 - columns(count), columns(count) + 2, role::acc_expedition);
        if (!founded.empty()) {
            const auto titles = system_titles(c.save);
            auto text = titles[static_cast<std::size_t>(founded.front().first)] + ", Body " +
                        std::to_string(founded.front().second + 1);
            if (founded.size() > 1)
                text += " and " + std::to_string(founded.size() - 1) + " more";
            // (Where there is no room beside the count, on the line below it.)
            const bool below = lw < 70;
            const int ty = below ? y + 1 : y, tx = body.x + (below ? 3 : 36);
            s.sign(ty, tx, glyph::colony, role::colony, true);
            s.fit(ty, tx + 2, body.x + lw - 2 - (tx + 2), text, role::colony);
        }
        y += 2;
        for (const auto& k : flags_) {
            const auto* f = c.by_key(k);
            if (!f)
                continue;
            const bool yes = f->get() != 0;
            row(y, k, c.changed(*f));
            s.put(y, body.x + 3, f->label, role::text);
            const int n = s.sign(y, body.x + 32, yes ? glyph::yes : glyph::no, yes ? role::good : role::off);
            const int m = s.put(y, body.x + 33 + n, f->show(f->get()), yes ? role::good : role::off);
            if (k == key_here)
                s.chip(y, body.x + 31, n + m + 3, role::acc_expedition);
            c.mark(s, *f, y, body.x + 3, columns(f->label), body.x + 3, lw - 4);
            ++y;
        }

        if (cw) {
            const int x = body.x + lw;
            s.box({middle.y, x, middle.h, cw}, "Carried", role::acc_expedition, in_carried);
            y = middle.y + 1;
            for (const auto& k : carried_) {
                const auto* f = c.by_key(k);
                if (!f)
                    continue;
                const bool held = f->get() != 0;
                row(y, k, c.changed(*f));
                s.put(y, x + 3, f->label, role::text);
                const int n = s.sign(y, x + 26, held ? glyph::yes : glyph::no, held ? role::good : role::off);
                const int m = s.put(y, x + 27 + n, f->show(f->get()), held ? role::good : role::off);
                if (k == key_here)
                    s.chip(y, x + 25, n + m + 3, role::acc_expedition);
                c.mark(s, *f, y, x + 3, columns(f->label), x + 3, cw - 4);
                ++y;
            }
        }

        s.box(bottom, "What Happens Next", role::acc_expedition, false);
        y = bottom.y + 1;
        const auto say = [&](const std::string& text, role r) { s.fit(y++, body.x + 2, w - 4, text, r); };
        if (c.save.hyperspeed()) {
            const auto* pods = c.by_key("pods");
            say("The ending is checked after the next mining: mine any deposit.", role::text);
            say("A mining pod is needed for that. You hold " + std::to_string(pods ? pods->get() : 0) + ".",
                role::text);
        } else {
            say("The ending comes on arriving at a colony: travel to one.", role::text);
        }
        if (roomy)
            ++y;
        say("Reaching the ending from these values has not been played through.", role::dim);
    }

    bool key(int k, context& c) override {
        if (move_cursor(k, at_, static_cast<int>(rows_.size()), 5))
            return true;
        const auto& here = rows_[static_cast<std::size_t>(at_)];
        // Left and right go between the colonies and what is carried.
        if (!carried_.empty()) {
            if ((k == key::right || k == 'l') && (here == "colonies" || is_flag(here))) {
                at_ = static_cast<int>(rows_.size() - carried_.size());
                return true;
            }
            if ((k == key::left || k == 'h') && is_carried(here)) {
                at_ = static_cast<int>(std::find(rows_.begin(), rows_.end(), "colonies") - rows_.begin());
                return true;
            }
        }
        if (is_flag(here) || is_carried(here))
            return false;
        if (k == key::enter) {
            if (here == "goals" && !resources_.empty()) {
                c.go(resources_.front());
            } else if (here == "colonies") {
                const auto target = colony_target(c);
                if (target.empty())
                    c.say("No system of this cluster has a colony site.", role::text);
                else
                    c.go(target);
            } else {
                c.go(here);
            }
            return true;
        }
        for (const char v : {'+', '=', '-', '_', '[', ']', ' ', 'm', '0', 'r'})
            if (k == v) {
                c.say("This line only shows how things stand.", role::text);
                return true;
            }
        return false;
    }

    field* current(const context& c) override {
        const auto& here = rows_[static_cast<std::size_t>(at_)];
        const bool own = std::find(resources_.begin(), resources_.end(), here) == resources_.end();
        return own ? c.by_key(here) : nullptr;
    }

    std::string summary(const context&) const override { return "Shown only. Enter goes to where it can be changed."; }

    bool reveal(const std::string& wanted, const context&) override {
        if (std::find(resources_.begin(), resources_.end(), wanted) != resources_.end())
            return false;
        const auto it = std::find(rows_.begin(), rows_.end(), wanted);
        if (it == rows_.end())
            return false;
        at_ = static_cast<int>(it - rows_.begin());
        return true;
    }

    std::vector<std::string> order(const context& c) const override {
        std::vector<std::string> out;
        for (const auto& k : rows_)
            if (const auto* f = c.by_key(k); f && f->section == "Expedition")
                out.push_back(k);
        return out;
    }

    hints help(const context& c) const override {
        const auto* f = c.by_key(rows_[static_cast<std::size_t>(at_)]);
        if (f && f->section == "Expedition" && f->set && f->kind == field_kind::number)
            return {{c.look.unicode ? "↑↓" : "^v", "Move"}, {"+/-", "Change"}, {"Enter", "Type"}, {"0", "None"},
                    {"/", "Find"}, {"u", "Undo"}, {"w", "Write"}, {"?", "Help"}, {"q", "Quit"}};
        return {{c.look.unicode ? "↑↓" : "^v", "Move"}, {"Space", "Yes/No"}, {"Enter", "Pick or Go There"},
                {"/", "Find"}, {"u", "Undo"}, {"w", "Write"}, {"?", "Help"}, {"q", "Quit"}};
    }

private:
    bool is_flag(const std::string& k) const { return std::find(flags_.begin(), flags_.end(), k) != flags_.end(); }
    bool is_carried(const std::string& k) const {
        return std::find(carried_.begin(), carried_.end(), k) != carried_.end();
    }

    // The first colony's deposit, or else the first free colony site's.
    static std::string colony_target(const context& c) {
        std::string site;
        for (const auto& f : c.fields) {
            if (f.where.body < 0 || f.where.part != body_part::mining)
                continue;
            const auto value = c.save.deposit(f.where.star, f.where.body);
            if (value == no_deposit || (value & 0x0f) != colony_site)
                continue;
            if (value & mined_bit)
                return f.key;
            if (site.empty())
                site = f.key;
        }
        return site;
    }

    std::vector<std::string> rows_, resources_, flags_, carried_;
    int at_ = 0;
};

} // namespace

std::unique_ptr<view> make_expedition(const context& c) { return std::make_unique<expedition_view>(c); }

} // namespace ss_edit::ui
