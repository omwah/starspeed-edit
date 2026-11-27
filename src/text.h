#pragma once
// Names in proper case, and the little text handling the screens need.
#include <string>
#include <string_view>

namespace ss_edit {

/// A name as the game holds it (capitals) in proper case: "FAST BURNER" -> "Fast Burner". Only the case of ASCII
/// letters changes, so a key made from the result is the key made from the original.
std::string proper_case(const std::string& text);

/// UTF-8 as code points; a byte that is not UTF-8 (the games' own code page) becomes '?'.
std::u32string wide(std::string_view text);

} // namespace ss_edit
