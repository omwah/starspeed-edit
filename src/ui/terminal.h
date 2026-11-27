#pragma once
// The terminal: the only part that knows ncurses.
#include "surface.h"

#include <map>
#include <optional>

namespace ss_edit::ui {

/// What the command line or the environment asks for; unset: found out from the terminal.
struct look_options {
    std::optional<depth> colours;
    std::optional<bool> light;
    bool ascii = false;
};

class terminal {
public:
    explicit terminal(const look_options& wanted);
    ~terminal();
    terminal(const terminal&) = delete;
    terminal& operator=(const terminal&) = delete;

    const theme& look() const { return theme_; }
    int width() const;
    int height() const;
    void present(const surface& s);
    /// The next key as the screens see it; -1 for one they do not.
    int read();

private:
    int pair(int foreground, int background);

    theme theme_;
    std::map<std::pair<int, int>, int> pairs_;
};

} // namespace ss_edit::ui
