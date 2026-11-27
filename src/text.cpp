#include "text.h"

#include <algorithm>
#include <array>
#include <cctype>

namespace ss_edit {

namespace {

bool letter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
char up(char c) { return c >= 'a' && c <= 'z' ? static_cast<char>(c - 32) : c; }
char down(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; }
std::string lowered(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), down);
    return s;
}

// Words that keep one spelling wherever they stand.
constexpr std::array<std::string_view, 8> fixed{"LS", "HS", "EGA", "VGA", "MCGA", "CGA", "DOS", "UFO"};
// Words left small between others.
constexpr std::array<std::string_view, 17> small{"a",  "an",   "and", "as", "at", "but", "by",  "for",
                                                 "from", "in", "into", "of", "on", "or",  "the", "to", "with"};

bool roman(std::string_view w) {
    // 1 to 39, written in I, V and X.
    std::size_t i = 0;
    for (int n = 0; n < 3 && i < w.size() && up(w[i]) == 'X'; ++n)
        ++i;
    const auto rest = lowered(std::string(w.substr(i)));
    constexpr std::array<std::string_view, 10> units{"", "i", "ii", "iii", "iv", "v", "vi", "vii", "viii", "ix"};
    return !w.empty() && std::find(units.begin(), units.end(), rest) != units.end();
}

std::string capitalised(const std::string& word) {
    std::string out = lowered(word);
    bool start = true;
    std::size_t letters_since_start = 0;
    for (std::size_t i = 0; i < out.size(); ++i) {
        const char c = out[i];
        if (letter(c)) {
            if (start)
                out[i] = up(c), start = false;
            ++letters_since_start;
        } else if (c == '-' || c == '/' || c == '(' || c == '[' || c == '"' || c == '.') {
            start = true, letters_since_start = 0;
        } else if (c == '\'' && letters_since_start == 1 && i + 2 < out.size()) {
            start = true; // (O'Neil)
        }
    }
    if (out.size() >= 4 && out.starts_with("Mc"))
        out[2] = up(out[2]);
    return out;
}

} // namespace

std::string proper_case(const std::string& text) {
    std::string out;
    std::size_t at = 0;
    bool first = true, after_colon = false;
    while (at < text.size()) {
        if (text[at] == ' ') {
            out += ' ', ++at;
            continue;
        }
        const auto end = std::min(text.find(' ', at), text.size());
        std::string word = text.substr(at, end - at);
        const bool last = text.find_first_not_of(' ', end) == std::string::npos;
        std::string bare = word;
        while (!bare.empty() && (bare.back() == '.' || bare.back() == ','))
            bare.pop_back();
        const auto low = lowered(word);
        const auto listed = std::find_if(fixed.begin(), fixed.end(), [&](auto f) { return lowered(std::string(f)) == low; });
        if (std::any_of(word.begin(), word.end(), [](char c) { return c >= '0' && c <= '9'; })) {
            const auto digits = low.find_first_not_of("0123456789");
            if (digits != std::string::npos && digits > 0) {
                const auto tail = low.substr(digits);
                if (tail == "st" || tail == "nd" || tail == "rd" || tail == "th")
                    word = low;
            }
        } else if (listed != fixed.end()) {
            word = std::string(*listed);
        } else if (!first && roman(bare)) {
            std::transform(word.begin(), word.end(), word.begin(), up);
        } else if (!first && !last && !after_colon && std::find(small.begin(), small.end(), low) != small.end()) {
            word = low;
        } else {
            word = capitalised(word);
        }
        after_colon = !word.empty() && word.back() == ':';
        out += word;
        first = false;
        at = end;
    }
    return out;
}

std::u32string wide(std::string_view s) {
    std::u32string out;
    for (std::size_t i = 0; i < s.size();) {
        const auto c = static_cast<unsigned char>(s[i]);
        const int extra = c < 0x80 ? 0 : (c >> 5) == 6 ? 1 : (c >> 4) == 14 ? 2 : (c >> 3) == 30 ? 3 : -1;
        char32_t value = extra <= 0 ? c : c & (0x3f >> extra);
        bool good = extra >= 0 && i + static_cast<std::size_t>(extra) < s.size();
        for (int k = 1; good && k <= extra; ++k) {
            const auto n = static_cast<unsigned char>(s[i + static_cast<std::size_t>(k)]);
            good = (n >> 6) == 2;
            value = (value << 6) | (n & 0x3f);
        }
        if (!good)
            out += U'?', ++i;
        else
            out += value < 32 ? U'?' : value, i += static_cast<std::size_t>(extra) + 1;
    }
    return out;
}

} // namespace ss_edit
