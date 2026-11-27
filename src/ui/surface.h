#pragma once
// A screen as a grid of cells, and the shapes drawn on it. Nothing here knows of a terminal.
#include "theme.h"

#include <string>
#include <string_view>
#include <vector>

namespace ss_edit::ui {

/// What lies behind a cell: the terminal's own background, the cursor's row, or the header bar.
enum class ground : std::uint8_t { plain, tint, bar };

struct cell {
    char32_t ch = U' '; ///< 0: the second column of a wide character
    role r = role::text;
    bool bold = false;
    bool chip = false; ///< reverse, in the role's colour
    ground back = ground::plain;
};

struct rect {
    int y = 0, x = 0, h = 0, w = 0;
};

enum class align { left, right };

/// The columns a text takes.
int columns(std::string_view utf8);

class surface {
public:
    surface(int width, int height, const theme& look);
    int width() const { return width_; }
    int height() const { return height_; }
    const theme& look() const { return *look_; }

    /// Nothing is drawn outside this until it is set again.
    void clip(rect to);
    void unclip();

    /// Writes text; returns the columns it takes.
    int put(int y, int x, std::string_view utf8, role r, bool bold = false);
    int sign(int y, int x, glyph g, role r, bool bold = false) { return put(y, x, look_->sign(g), r, bold); }
    /// Writes text in a space `width` wide: padded, or cut short with an ellipsis.
    void fit(int y, int x, int width, std::string_view utf8, role r, align a = align::left, bool bold = false);
    void chip(int y, int x, int width, role r);
    void shade(int y, int x, int width, ground g);
    void recolour(int y, int x, int width, role r);
    void clear(rect where, ground g = ground::plain);
    /// A pane: a titled box whose border and title show whether it has the keyboard.
    void box(rect where, std::string_view title, role accent, bool focused, std::string_view foot = {});
    /// A popup: cleared, with a double border.
    void popup(rect where, std::string_view title, role title_role);
    void gauge(int y, int x, int width, int value, int scale, role r);

    const cell& at(int y, int x) const { return cells_[static_cast<std::size_t>(y * width_ + x)]; }
    /// A row as text (for tests).
    std::string row(int y) const;

private:
    cell* get(int y, int x);

    int width_, height_;
    const theme* look_;
    rect clip_;
    std::vector<cell> cells_;
};

} // namespace ss_edit::ui
