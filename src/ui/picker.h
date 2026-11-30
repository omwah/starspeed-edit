#pragma once
// The list of saved games found, shown when no file was named.
#include "view.h"

namespace ss_edit::ui {

class picker {
public:
    /// `from_editor`: a game is already open, so leaving goes back to it.
    explicit picker(std::vector<found_save> found, bool from_editor = false);
    void draw(surface& s);
    void key(int k);
    bool done() const { return done_; }
    /// The file chosen; empty if none was.
    const std::filesystem::path& chosen() const { return chosen_; }

private:
    std::vector<int> shown() const;

    std::vector<found_save> found_;
    std::filesystem::path chosen_;
    std::string typed_;
    int at_ = 0, top_ = 0, rows_ = 10;
    bool from_editor_ = false, done_ = false, finding_ = false, small_ = false;
};

} // namespace ss_edit::ui
