#include "view.h"

#include <algorithm>

namespace ss_edit::ui {

bool context::changed(const field& f) const {
    const auto it = on_disk.find(f.key);
    return it != on_disk.end() && it->second != f.get();
}

bool context::matches(const field& f) const {
    return !find.empty() && !(f.idle && f.idle()) && slug(f.group + " " + f.label + " " + f.show(f.get())).find(find) != std::string::npos;
}

field* context::by_key(const std::string& wanted) const {
    if (index.empty())
        for (std::size_t i = 0; i < fields.size(); ++i)
            index.emplace(fields[i].key, i);
    const auto it = index.find(wanted);
    return it == index.end() ? nullptr : &fields[it->second];
}

void context::mark(surface& s, const field& f, int y, int label_x, int label_w, int x, int w) const {
    if (find.empty())
        return;
    if (matches(f))
        s.recolour(y, label_x, label_w, role::match);
    else
        s.recolour(y, x, w, role::dim);
}

bool move_cursor(int k, int& at, int count, int page) {
    switch (k) {
    case key::up:
    case 'k': --at; break;
    case key::down:
    case 'j': ++at; break;
    case key::page_up: at -= page; break;
    case key::page_down: at += page; break;
    case key::home:
    case 'g': at = 0; break;
    case key::end:
    case 'G': at = count - 1; break;
    default: return false;
    }
    at = std::clamp(at, 0, std::max(0, count - 1));
    return true;
}

int scrolled(int top, int at, int height, int count) {
    height = std::max(1, height);
    top = std::clamp(top, std::max(0, at - height + 1), std::max(0, at));
    return std::clamp(top, 0, std::max(0, count - height));
}

std::string shown_range(const theme& look, int top, int height, int count) {
    if (count <= height)
        return {};
    std::string out = std::to_string(top + 1) + (look.unicode ? "–" : "-") + std::to_string(top + height) + " of " +
                      std::to_string(count);
    if (top > 0)
        out += " " + std::string(look.sign(glyph::up));
    if (top + height < count)
        out += " " + std::string(look.sign(glyph::down));
    return out;
}

role resource_role(int resource) {
    switch (resource) {
    case 0: return role::res_radioactive;
    case 1: return role::res_water;
    case 2: return role::res_organic;
    default: return role::res_metal;
    }
}

void gutter(surface& s, int y, int x, bool cursor, bool focused, bool changed, role accent) {
    if (cursor)
        s.sign(y, x, focused ? glyph::pointer : glyph::pointer_idle, focused ? accent : role::dim, focused);
    if (changed)
        s.sign(y, x + 1, glyph::changed, role::changed, true);
}

} // namespace ss_edit::ui
