#include "surface.h"

#include "text.h"

#include <algorithm>
#include <cwchar>

namespace ss_edit::ui {

namespace {

int width_of(char32_t c) {
    if (c < 0x1100)
        return 1;
    const int w = ::wcwidth(static_cast<wchar_t>(c));
    return w == 2 ? 2 : 1;
}

void encode(std::string& out, char32_t c) {
    if (c < 0x80) {
        out += static_cast<char>(c);
    } else if (c < 0x800) {
        out += static_cast<char>(0xc0 | (c >> 6));
        out += static_cast<char>(0x80 | (c & 0x3f));
    } else if (c < 0x10000) {
        out += static_cast<char>(0xe0 | (c >> 12));
        out += static_cast<char>(0x80 | ((c >> 6) & 0x3f));
        out += static_cast<char>(0x80 | (c & 0x3f));
    } else {
        out += static_cast<char>(0xf0 | (c >> 18));
        out += static_cast<char>(0x80 | ((c >> 12) & 0x3f));
        out += static_cast<char>(0x80 | ((c >> 6) & 0x3f));
        out += static_cast<char>(0x80 | (c & 0x3f));
    }
}

} // namespace

int columns(std::string_view utf8) {
    int n = 0;
    for (const char32_t c : wide(utf8))
        n += width_of(c);
    return n;
}

surface::surface(int width, int height, const theme& look)
    : width_(std::max(0, width)), height_(std::max(0, height)), look_(&look), clip_{0, 0, height_, width_},
      cells_(static_cast<std::size_t>(width_ * height_)) {}

void surface::clip(rect to) { clip_ = to; }
void surface::unclip() { clip_ = {0, 0, height_, width_}; }

cell* surface::get(int y, int x) {
    if (y < 0 || x < 0 || y >= height_ || x >= width_ || y < clip_.y || x < clip_.x || y >= clip_.y + clip_.h ||
        x >= clip_.x + clip_.w)
        return nullptr;
    return &cells_[static_cast<std::size_t>(y * width_ + x)];
}

int surface::put(int y, int x, std::string_view utf8, role r, bool bold) {
    int at = x;
    for (const char32_t ch : wide(utf8)) {
        const int w = width_of(ch);
        auto* first = get(y, at);
        auto* second = w == 2 ? get(y, at + 1) : nullptr;
        if (first && (w == 1 || second)) {
            first->ch = ch, first->r = r, first->bold = bold, first->chip = false;
            if (second)
                second->ch = 0, second->r = r, second->bold = bold, second->chip = false;
        }
        at += w;
    }
    return at - x;
}

void surface::fit(int y, int x, int width, std::string_view utf8, role r, align a, bool bold) {
    if (width <= 0)
        return;
    const int taken = columns(utf8);
    if (taken <= width) {
        const int pad = width - taken;
        put(y, x, std::string(static_cast<std::size_t>(width), ' '), r, bold);
        put(y, x + (a == align::right ? pad : 0), utf8, r, bold);
        return;
    }
    std::string cut;
    int used = 0;
    for (const char32_t c : wide(utf8)) {
        if (used + width_of(c) > width - 1)
            break;
        encode(cut, c), used += width_of(c);
    }
    cut += look_->sign(glyph::ellipsis);
    put(y, x, std::string(static_cast<std::size_t>(width), ' '), r, bold);
    put(y, x, cut, r, bold);
}

void surface::chip(int y, int x, int width, role r) {
    for (int i = 0; i < width; ++i)
        if (auto* c = get(y, x + i))
            c->chip = true, c->r = r, c->bold = true;
}

void surface::shade(int y, int x, int width, ground g) {
    for (int i = 0; i < width; ++i)
        if (auto* c = get(y, x + i))
            c->back = g;
}

void surface::recolour(int y, int x, int width, role r) {
    for (int i = 0; i < width; ++i)
        if (auto* c = get(y, x + i); c && !c->chip)
            c->r = r;
}

void surface::clear(rect w, ground g) {
    for (int y = w.y; y < w.y + w.h; ++y)
        for (int x = w.x; x < w.x + w.w; ++x)
            if (auto* c = get(y, x))
                *c = cell{U' ', role::text, false, false, g};
}

void surface::box(rect w, std::string_view title, role accent, bool focused, std::string_view foot) {
    if (w.w < 2 || w.h < 2)
        return;
    const role border = focused ? accent : role::faint;
    const int right = w.x + w.w - 1, bottom = w.y + w.h - 1;
    sign(w.y, w.x, glyph::box_tl, border), sign(w.y, right, glyph::box_tr, border);
    sign(bottom, w.x, glyph::box_bl, border), sign(bottom, right, glyph::box_br, border);
    for (int x = w.x + 1; x < right; ++x)
        sign(w.y, x, glyph::box_h, border), sign(bottom, x, glyph::box_h, border);
    for (int y = w.y + 1; y < bottom; ++y)
        sign(y, w.x, glyph::box_v, border), sign(y, right, glyph::box_v, border);
    if (!title.empty() && w.w > 8) {
        const int n = std::min(columns(title), w.w - 6);
        put(w.y, w.x + 2, " ", accent);
        fit(w.y, w.x + 3, n, title, accent);
        put(w.y, w.x + 3 + n, " ", accent);
        if (focused)
            chip(w.y, w.x + 2, n + 2, accent);
    }
    if (!foot.empty()) {
        const int n = std::min(columns(foot), w.w - 5);
        put(bottom, right - 3 - n, " ", role::dim);
        fit(bottom, right - 2 - n, n, foot, role::dim);
        put(bottom, right - 2, " ", role::dim);
    }
}

void surface::popup(rect w, std::string_view title, role title_role) {
    clear(w);
    const int right = w.x + w.w - 1, bottom = w.y + w.h - 1;
    sign(w.y, w.x, glyph::pop_tl, role::popup), sign(w.y, right, glyph::pop_tr, role::popup);
    sign(bottom, w.x, glyph::pop_bl, role::popup), sign(bottom, right, glyph::pop_br, role::popup);
    for (int x = w.x + 1; x < right; ++x)
        sign(w.y, x, glyph::pop_h, role::popup), sign(bottom, x, glyph::pop_h, role::popup);
    for (int y = w.y + 1; y < bottom; ++y)
        sign(y, w.x, glyph::pop_v, role::popup), sign(y, right, glyph::pop_v, role::popup);
    const int n = std::min(columns(title), w.w - 6);
    put(w.y, w.x + 2, " ", role::popup);
    fit(w.y, w.x + 3, n, title, title_role, align::left, true);
    put(w.y, w.x + 3 + n, " ", role::popup);
}

void surface::gauge(int y, int x, int width, int value, int scale, role r) {
    if (width <= 0 || scale <= 0)
        return;
    int halves = std::clamp(value, 0, scale) * width * 2 / scale;
    if (value > 0 && halves == 0)
        halves = 1;
    for (int i = 0; i < width; ++i) {
        if (halves >= (i + 1) * 2)
            sign(y, x + i, glyph::full, r);
        else if (halves == i * 2 + 1)
            sign(y, x + i, glyph::half, r);
        else
            sign(y, x + i, glyph::empty, role::faint);
    }
}

std::string surface::row(int y) const {
    std::string out;
    for (int x = 0; x < width_; ++x)
        if (at(y, x).ch != 0)
            encode(out, at(y, x).ch);
    return out;
}

} // namespace ss_edit::ui
