#pragma once
// The boxes that open over a screen: a message with keys, a list to pick from, a number to type.
#include "view.h"

#include <optional>

namespace ss_edit::ui {

/// What a key did to a popup: whether it closes, and what to do then.
struct outcome {
    bool close = false;
    std::function<void()> then;
};

class popup_box {
public:
    virtual ~popup_box() = default;
    virtual void draw(surface& s) = 0;
    virtual outcome key(int k) = 0;
};

struct piece {
    std::string text;
    role colour = role::text;
    bool bold = false;
    int column = -1; ///< where it starts inside the box; -1: after the one before
};
using text_line = std::vector<piece>;

/// "Enter Apply   Esc Back": keys bold, what they do dim.
text_line key_line(const hints& keys);

/// Lines to read (scrolled when long) and a line of keys; `act` says what a key does.
std::unique_ptr<popup_box> make_message(std::string title, role title_role, std::vector<text_line> lines, text_line foot,
                                        std::function<outcome(int)> act, int width = 0);

struct option {
    std::string label;
    role colour = role::text;
    std::vector<piece> after; ///< signs and tags, at their columns past the label
};
struct pick_setup {
    std::string title;
    role accent = role::acc_plain;
    std::vector<option> options;
    int start = 0;
    bool counted = false; ///< a find line and "N of M" are shown from the start
    std::function<void(int)> chosen;
};
std::unique_ptr<popup_box> make_pick(pick_setup setup);

struct number_setup {
    std::string title;
    role accent = role::acc_plain;
    std::string range;
    std::string now; ///< "Now 10, was 2"
    std::function<std::optional<int>(const std::string&)> read;
    std::function<void(int)> chosen;
};
std::unique_ptr<popup_box> make_number(number_setup setup);

/// The presets, with the sections each changes; `chosen` gets its index.
std::unique_ptr<popup_box> make_presets(std::function<void(int)> chosen);

} // namespace ss_edit::ui
