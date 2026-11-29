#include "theme.h"

#include <array>

namespace ss_edit::ui {

std::string_view theme::sign(glyph g) const {
    struct forms {
        const char *wide, *plain;
    };
    static constexpr auto table = std::to_array<forms>({
        {"►", ">"}, {"»", "-"}, {"•", "*"}, {"█", "#"}, {"▌", "="}, {"░", "-"}, {"■", "#"}, {"□", "-"},
        {"▒", "%"}, {"×", "x"}, {"·", "."}, {"●", "+"}, {"○", "-"}, {"◊", "c"}, {"♦", "C"}, {"▲", "^"},
        {"→", "->"}, {"▲", "^"}, {"▼", "v"}, {"←", "<"}, {"→", ">"}, {"—", "-"}, {"…", "~"}, {"·", "."}, {"│", "|"},
        {"┌", "+"}, {"┐", "+"}, {"└", "+"}, {"┘", "+"}, {"─", "-"}, {"│", "|"},
        {"╔", "+"}, {"╗", "+"}, {"╚", "+"}, {"╝", "+"}, {"═", "="}, {"║", "|"},
    });
    static_assert(table.size() == static_cast<std::size_t>(glyph::count_), "a form for every sign, in order");
    const auto& f = table[static_cast<std::size_t>(g)];
    return unicode ? f.wide : f.plain;
}

role accent(std::size_t section) {
    constexpr std::array<role, 6> list{role::acc_supplies, role::acc_engine, role::acc_spares,
                                       role::acc_systems,  role::acc_species,  role::acc_expedition};
    return section < list.size() ? list[section] : role::acc_plain;
}

} // namespace ss_edit::ui
