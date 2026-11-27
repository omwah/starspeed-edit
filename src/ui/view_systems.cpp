// Every star system on a line each, with its bodies as a strip; and one system's fields beside the list.
#include "view.h"

#include <algorithm>
#include <array>
#include <cctype>

namespace ss_edit::ui {

namespace {

class systems_view : public view {
public:
    explicit systems_view(const context& c) : titles_(system_titles(c.save)) {
        stars_.resize(titles_.size());
        for (const auto& f : c.fields)
            if (f.section == "Systems" && f.where.star >= 0) {
                stars_[static_cast<std::size_t>(f.where.star)].keys.push_back(f.key);
                stars_[static_cast<std::size_t>(f.where.star)].owner = f.tag;
            }
        for (int r = 0; r < 4; ++r) {
            const auto& name = c.names.items[static_cast<std::size_t>(19 + r)];
            letters_[static_cast<std::size_t>(r)] =
                name.empty() ? '?' : static_cast<char>(std::toupper(static_cast<unsigned char>(name.front())));
            resources_[static_cast<std::size_t>(r)] = name;
        }
        for (int a = 0; a < 4; ++a)
            for (int b = a + 1; b < 4; ++b)
                if (letters_[static_cast<std::size_t>(a)] == letters_[static_cast<std::size_t>(b)])
                    letters_ = {'1', '2', '3', '4'};
        star_ = std::clamp(c.save.current_system(), 0, std::max(0, static_cast<int>(titles_.size()) - 1));
    }

    void draw(surface& s, rect body, const context& c) override {
        const bool wide = body.w >= 100;
        const int rw = wide ? std::max(38, body.w - 72) : 37;
        const int lw = body.w - rw;
        list(s, {body.y, body.x, body.h, lw}, wide, c);
        ship(s, {body.y, body.x + lw, 4, rw}, c);
        detail(s, {body.y + 4, body.x + lw, body.h - 4, rw}, wide, c);
    }

    bool key(int k, context& c) override {
        if (stars_.empty())
            return false;
        if (k == 'a' || k == 'c') {
            if (auto* f = c.by_key(k == 'a' ? "at" : "course"))
                c.set(*f, star_);
            return true;
        }
        if (!in_detail_) {
            if (move_cursor(k, star_, static_cast<int>(stars_.size()), 10)) {
                row_ = 0;
                return true;
            }
            if (k == key::right || k == key::enter || k == 'l') {
                in_detail_ = true;
                return true;
            }
            return k == key::left || k == 'h';
        }
        if (k == key::left || k == key::escape || k == 'h') {
            in_detail_ = false;
            return true;
        }
        if (k == key::right || k == 'l')
            return true;
        return move_cursor(k, row_, static_cast<int>(stars_[static_cast<std::size_t>(star_)].keys.size()), 5);
    }

    field* current(const context& c) override {
        if (stars_.empty())
            return nullptr;
        const auto& keys = stars_[static_cast<std::size_t>(star_)].keys;
        const auto n = static_cast<std::size_t>(in_detail_ ? row_ : 0);
        return n < keys.size() ? c.by_key(keys[n]) : nullptr;
    }

    bool reveal(const std::string& wanted, const context& c) override {
        if (wanted == "at" || wanted == "course") {
            const auto* f = c.by_key(wanted);
            if (!f || f->get() < 0 || f->get() >= static_cast<int>(stars_.size()))
                return false;
            star_ = f->get(), row_ = 0, in_detail_ = false;
            return true;
        }
        for (std::size_t i = 0; i < stars_.size(); ++i)
            for (std::size_t n = 0; n < stars_[i].keys.size(); ++n)
                if (stars_[i].keys[n] == wanted) {
                    star_ = static_cast<int>(i), row_ = static_cast<int>(n), in_detail_ = n > 0;
                    return true;
                }
        return false;
    }

    std::vector<std::string> order(const context&) const override {
        std::vector<std::string> out;
        for (const auto& s : stars_)
            out.insert(out.end(), s.keys.begin(), s.keys.end());
        return out;
    }

    hints help(const context& c) const override {
        const bool u = c.look.unicode;
        if (!in_detail_)
            return {{u ? "↑↓" : "^v", "Move"}, {u ? "→" : ">", "Bodies"}, {"Space", "Surveyed"}, {"a", "Ship Here"},
                    {"c", "Course"},           {"/", "Find"},             {"u", "Undo"},         {"w", "Write"},
                    {"q", "Quit"}};
        return {{u ? "↑↓" : "^v", "Move"}, {u ? "←" : "<", "Systems"}, {"+/- Space", "Change"}, {"a", "Ship Here"},
                {"c", "Course"},           {"/", "Find"},              {"u", "Undo"},           {"w", "Write"},
                {"q", "Quit"}};
    }

private:
    struct star {
        std::vector<std::string> keys; ///< surveyed, then the bodies
        std::string owner;
    };

    // One body's sign in a strip.
    int body_sign(surface& s, int y, int x, std::uint8_t d) {
        const int type = d & 0x0f;
        const bool mined = (d & mined_bit) != 0;
        if (d == no_deposit || type > colony_site)
            return s.sign(y, x, glyph::nothing, role::faint);
        if (type == colony_site)
            return s.sign(y, x, mined ? glyph::colony : glyph::colony_site, mined ? role::colony : role::colony_site,
                          mined);
        char letter = letters_[static_cast<std::size_t>(type)];
        if (mined)
            letter = static_cast<char>(std::tolower(static_cast<unsigned char>(letter)));
        return s.put(y, x, std::string(1, letter), mined ? role::mined : resource_role(type));
    }

    bool star_changed(int i, const context& c) const {
        for (const auto& k : stars_[static_cast<std::size_t>(i)].keys)
            if (const auto* f = c.by_key(k); f && c.changed(*f))
                return true;
        for (const char* k : {"at", "course"})
            if (const auto* f = c.by_key(k); f && c.changed(*f) && f->get() == i)
                return true;
        return false;
    }

    void list(surface& s, rect r, bool wide, const context& c) {
        const int count = static_cast<int>(stars_.size()), rows = r.h - 3;
        top_ = scrolled(top_, star_, rows, count);
        s.box(r, "Systems of Cluster " + std::to_string(c.save.cluster()), role::acc_systems, !in_detail_,
              shown_range(c.look, top_, rows, count));
        s.clip({r.y + 1, r.x + 1, r.h - 2, r.w - 2});
        // Right to left from the strip, so the name takes what is left.
        const int strip = r.x + r.w - 12, seen = strip - 2;
        const int ship_x = wide ? seen - 9 : seen - 2;
        const int owner_x = wide ? ship_x - 12 : ship_x;
        const int name_x = r.x + 3, name_w = owner_x - name_x - 1;
        s.put(r.y + 1, name_x, "System", role::dim);
        if (wide) {
            s.put(r.y + 1, owner_x, "Owner", role::dim);
            s.put(r.y + 1, ship_x, "Ship", role::dim);
        }
        s.put(r.y + 1, seen, "S", role::dim);
        s.put(r.y + 1, strip, "Bodies", role::dim);
        const int here = c.save.current_system(), course = c.save.destination();
        for (int i = 0; i < rows && top_ + i < count; ++i) {
            const int n = top_ + i, y = r.y + 2 + i;
            const auto& entry = stars_[static_cast<std::size_t>(n)];
            const bool cursor = n == star_, surveyed = c.save.surveyed(n);
            if (cursor)
                s.shade(y, r.x + 1, r.w - 2, ground::tint);
            gutter(s, y, r.x + 1, cursor, !in_detail_, star_changed(n, c), role::acc_systems);
            bool deposits = false;
            for (int k = 0; k < deposits_per_system; ++k)
                deposits |= c.save.deposit(n, k) != no_deposit;
            const auto& title = titles_[static_cast<std::size_t>(n)];
            s.fit(y, name_x, name_w, title, surveyed || deposits ? role::text : role::dim);
            if (cursor && !in_detail_)
                s.chip(y, name_x - 0, std::min(columns(title), name_w), role::acc_systems);
            if (wide)
                s.fit(y, owner_x, 11, entry.owner, entry.owner == "No One" ? role::dim : role::text);
            if (n == here) {
                s.sign(y, ship_x, glyph::ship, role::ship, true);
                if (wide)
                    s.put(y, ship_x + 2, "Here", role::ship, true);
            } else if (n == course) {
                s.sign(y, ship_x, glyph::arrow, role::course);
                if (wide)
                    s.put(y, ship_x + 2, "Course", role::course);
            }
            s.sign(y, seen, surveyed ? glyph::yes : glyph::no, surveyed ? role::good : role::off);
            for (int k = 0, x = strip; k < deposits_per_system; ++k)
                x += body_sign(s, y, x, c.save.deposit(n, k));
            if (!c.find.empty()) {
                bool any = false;
                for (const auto& k : entry.keys)
                    if (const auto* f = c.by_key(k))
                        any |= c.matches(*f);
                if (any)
                    s.recolour(y, name_x, std::min(columns(title), name_w), role::match);
                else
                    s.recolour(y, name_x, r.x + r.w - 1 - name_x, role::dim);
            }
        }
        s.unclip();
    }

    void ship(surface& s, rect r, const context& c) {
        s.box(r, "The Ship", role::acc_systems, false);
        const auto line = [&](int y, glyph g, const char* label, const char* which, role colour) {
            const auto* f = c.by_key(which);
            if (!f)
                return;
            if (c.changed(*f))
                s.sign(y, r.x + 1, glyph::changed, role::changed, true);
            s.sign(y, r.x + 2, g, colour, true);
            const int shift = c.look.unicode ? 0 : 1; // ("->" is two columns wide)
            s.put(y, r.x + 4 + shift, label, colour);
            const int v = f->get();
            const bool known = v >= 0 && v < static_cast<int>(titles_.size());
            s.fit(y, r.x + 11 + shift, r.w - 12 - shift, known ? titles_[static_cast<std::size_t>(v)] : f->show(v), colour);
        };
        line(r.y + 1, glyph::ship, "At", "at", role::ship);
        line(r.y + 2, glyph::arrow, "Course", "course", role::course);
    }

    void detail(surface& s, rect r, bool wide, const context& c) {
        if (stars_.empty())
            return;
        const auto& entry = stars_[static_cast<std::size_t>(star_)];
        s.box(r, titles_[static_cast<std::size_t>(star_)], role::acc_systems, in_detail_);
        s.clip({r.y + 1, r.x + 1, r.h - 2, r.w - 2});
        const int bodies = std::max(0, static_cast<int>(entry.keys.size()) - 1);
        const bool roomy = r.h - 2 >= bodies + 8;
        int y = r.y + 1;
        s.put(y, r.x + 3, "Owner", role::dim);
        s.put(y++, r.x + 13, entry.owner, role::text);
        s.put(y, r.x + 3, "Ship", role::dim);
        if (c.save.current_system() == star_) {
            s.sign(y, r.x + 13, glyph::ship, role::ship, true);
            s.put(y, r.x + 15, "Ship Is Here", role::ship, true);
        } else if (c.save.destination() == star_) {
            const int n = s.sign(y, r.x + 13, glyph::arrow, role::course);
            s.put(y, r.x + 14 + n, "Course Set Here", role::course);
        }
        y += roomy ? 2 : 1;
        const int value_x = r.x + 22;
        if (const auto* f = c.by_key(entry.keys.empty() ? std::string() : entry.keys.front())) {
            const bool cursor = in_detail_ && row_ == 0, yes = f->get() != 0;
            if (cursor)
                s.shade(y, r.x + 1, r.w - 2, ground::tint);
            gutter(s, y, r.x + 1, cursor, true, c.changed(*f), role::acc_systems);
            s.put(y, r.x + 3, f->label, role::text);
            const int n = s.sign(y, value_x, yes ? glyph::yes : glyph::no, yes ? role::good : role::off);
            const int m = s.put(y, value_x + n + 1, f->show(f->get()), yes ? role::good : role::off);
            if (cursor)
                s.chip(y, value_x - 1, n + m + 3, role::acc_systems);
            c.mark(s, *f, y, r.x + 3, columns(f->label), r.x + 3, r.w - 4);
        }
        y += roomy ? 2 : 1;
        if (bodies > 0) {
            s.put(y, r.x + 3, wide ? "Body" : "#", role::dim);
            s.put(y, r.x + 8, "Deposit", role::dim);
            s.put(y++, r.x + 22, "State", role::dim);
        } else {
            s.put(y++, r.x + 3, "No deposits and no colony site.", role::dim);
        }
        const int rows = std::max(1, std::min(bodies, r.y + r.h - 1 - y - (roomy ? 2 : 0)));
        body_top_ = scrolled(body_top_, in_detail_ ? std::max(0, row_ - 1) : 0, rows, bodies);
        for (int i = 0; i < rows && body_top_ + i < bodies; ++i, ++y) {
            const int n = body_top_ + i + 1;
            const auto* f = c.by_key(entry.keys[static_cast<std::size_t>(n)]);
            if (!f)
                continue;
            const bool cursor = in_detail_ && row_ == n;
            const int type = f->where.resource, value = f->get();
            const bool mined = (value & mined_bit) != 0;
            if (cursor)
                s.shade(y, r.x + 1, r.w - 2, ground::tint);
            gutter(s, y, r.x + 1, cursor, true, c.changed(*f), role::acc_systems);
            s.put(y, r.x + 3, std::to_string(f->where.body + 1), role::text);
            body_sign(s, y, r.x + 8, static_cast<std::uint8_t>(value));
            const role colour = type == colony_site ? (mined ? role::colony : role::colony_site)
                                : mined            ? role::mined
                                                   : resource_role(type);
            s.fit(y, r.x + 10, 11,
                  type == colony_site ? std::string("Colony Site") : resources_[static_cast<std::size_t>(type)], colour);
            const auto state = f->show(value);
            s.put(y, value_x, state, type == colony_site ? colour : mined ? role::mined : role::text);
            if (cursor)
                s.chip(y, value_x - 1, columns(state) + 2, role::acc_systems);
            c.mark(s, *f, y, r.x + 10, 11, r.x + 3, r.w - 4);
        }
        if (roomy) {
            ++y;
            s.put(y, r.x + 3, "Bodies 1 to 11", role::dim);
            for (int k = 0, x = r.x + 22; k < deposits_per_system; ++k)
                x += body_sign(s, y, x, c.save.deposit(star_, k));
            y += 2;
        }
        if (wide && roomy && r.y + r.h - 1 - y >= 5)
            legend(s, y, r.x + 3);
        s.unclip();
    }

    void legend(surface& s, int y, int x) {
        for (int i = 0, at = x; i < 4; ++i)
            at += s.put(y, at, std::string(1, letters_[static_cast<std::size_t>(i)]) + " ", resource_role(i));
        s.put(y, x + 10, "A deposit, not yet mined", role::dim);
        for (int i = 0, at = x; i < 4; ++i)
            at += s.put(y + 1, at,
                        std::string(1, static_cast<char>(std::tolower(
                                           static_cast<unsigned char>(letters_[static_cast<std::size_t>(i)])))) +
                            " ",
                        role::mined);
        s.put(y + 1, x + 10, "A deposit, mined", role::dim);
        const auto pair = [&](int row, glyph a, role ra, glyph b, role rb, const char* what) {
            s.sign(row, x, a, ra);
            s.sign(row, x + 3, b, rb);
            s.put(row, x + 10, what, role::dim);
        };
        pair(y + 2, glyph::colony_site, role::colony_site, glyph::colony, role::colony, "Colony site, colony");
        pair(y + 3, glyph::yes, role::good, glyph::no, role::off, "Surveyed, not surveyed");
        pair(y + 4, glyph::ship, role::ship, glyph::arrow, role::course, "Ship is here, course");
    }

    std::vector<std::string> titles_;
    std::vector<star> stars_;
    std::array<char, 4> letters_{'R', 'W', 'O', 'M'};
    std::array<std::string, 4> resources_;
    int star_ = 0, row_ = 0, top_ = 0, body_top_ = 0;
    bool in_detail_ = false;
};

} // namespace

std::unique_ptr<view> make_systems(const context& c) { return std::make_unique<systems_view>(c); }

} // namespace ss_edit::ui
