#pragma once
// What things look like: the roles colours are given to, and the signs, each with a plain-ASCII form.
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace ss_edit::ui {

enum class role : std::uint8_t {
    text, dim, faint, header, good, warn, bad, off, changed, tier1, tier2, tier3,
    res_radioactive, res_water, res_organic, res_metal, mined, colony_site, colony, ship, course,
    stand_low, stand_mid, stand_high, match, game_ls, game_hs, popup,
    acc_supplies, acc_engine, acc_spares, acc_systems, acc_species, acc_expedition, acc_plain, count_
};

enum class glyph {
    pointer, pointer_idle, changed, full, half, empty, pip, pip_empty, not_working, damaged, nothing, yes, no,
    colony_site, colony, ship, arrow, up, down, left, right, dash, ellipsis, dot, vline,
    box_tl, box_tr, box_bl, box_br, box_h, box_v, pop_tl, pop_tr, pop_bl, pop_br, pop_h, pop_v, count_
};

enum class depth { none, c8, c256 };

struct theme {
    depth colours = depth::c256;
    bool light = false;
    bool unicode = true;
    /// The Unicode or the ASCII form of a sign.
    std::string_view sign(glyph g) const;
};

/// The accent of a section, 0..5 as `sections()` lists them.
role accent(std::size_t section);

} // namespace ss_edit::ui
