#pragma once
// What a section's screen is asked to do.
#include "model.h"
#include "surface.h"

#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace ss_edit::ui {

/// Keys, as the screens see them: printable characters are themselves.
namespace key {
constexpr int escape = 27, tab = '\t', redraw = 12;
constexpr int up = 0x1000, down = up + 1, left = up + 2, right = up + 3, page_up = up + 4, page_down = up + 5,
              home = up + 6, end = up + 7, enter = up + 8, backtab = up + 9, backspace = up + 10;
} // namespace key

using hints = std::vector<std::pair<std::string, std::string>>;

/// What a view may read and ask for.
struct context {
    save_file& save;
    const ss_edit::names& names;
    std::vector<field>& fields;
    const std::map<std::string, int>& on_disk; ///< key -> value in the file
    const theme& look;
    std::string find; ///< the active find, as a slug; empty for none
    std::function<void(field&, int)> set;
    std::function<void(std::string, role)> say;
    std::function<void(const std::string&)> go; ///< the section holding a key, the cursor on it

    bool changed(const field& f) const;
    bool matches(const field& f) const;
    field* by_key(const std::string& key) const;
    mutable std::unordered_map<std::string, std::size_t> index{}; ///< key -> place in `fields`, made when first asked
    /// While finding: marks the label of a match, and greys what does not match.
    void mark(surface& s, const field& f, int y, int label_x, int label_w, int x, int w) const;
};

class view {
public:
    virtual ~view() = default;
    virtual void draw(surface& s, rect body, const context& c) = 0;
    /// True if used; false lets the editor try it on the field under the cursor.
    virtual bool key(int k, context& c) = 0;
    /// The field under the cursor, or null.
    virtual field* current(const context& c) = 0;
    /// The field line where there is no field.
    virtual std::string summary(const context&) const { return {}; }
    virtual bool reveal(const std::string& key, const context& c) = 0;
    /// Field keys in cursor order.
    virtual std::vector<std::string> order(const context& c) const = 0;
    virtual hints help(const context& c) const = 0;
};

std::unique_ptr<view> make_supplies(const context& c);
std::unique_ptr<view> make_engine(const context& c);
std::unique_ptr<view> make_spares(const context& c);
std::unique_ptr<view> make_systems(const context& c);
std::unique_ptr<view> make_species(const context& c);
std::unique_ptr<view> make_expedition(const context& c);

// Shared by the views.
/// A cursor moved by an arrow, page or end key within `count` rows; true if the key was one.
bool move_cursor(int key, int& at, int count, int page);
/// The first row to show so that `at` is in sight.
int scrolled(int top, int at, int height, int count);
/// "1–19 of 29 ▼", or nothing when all are in sight.
std::string shown_range(const theme& look, int top, int height, int count);
role resource_role(int resource);
/// The pointer and the changed mark at the left of a row.
void gutter(surface& s, int y, int x, bool cursor, bool focused, bool changed, role accent);

} // namespace ss_edit::ui
