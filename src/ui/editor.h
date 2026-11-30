#pragma once
// The editor: the frame round the six screens, the keys they share, undo, find, and writing the file.
#include "popups.h"

#include <array>
#include <filesystem>

namespace ss_edit::ui {

constexpr int least_width = 80, least_height = 24;

/// The notice shown in place of a screen in a window too small for it.
void too_small(surface& s, const std::string& held);

class editor {
public:
    editor(std::unique_ptr<save_file> save, std::filesystem::path path, names n, const theme& look);

    void draw(surface& s);
    void key(int k);
    bool done() const { return done_; }
    /// Done, but to open another saved game rather than to leave.
    bool wants_another() const { return done_ && another_; }
    /// Takes the editor up again as it was, when no other game was opened; `why` says what went wrong, if anything.
    void resume(const std::string& why = {});
    const std::filesystem::path& path() const { return path_; }

    // For the tests.
    view& screen(std::size_t section) { return *views_[section]; }
    context& state() { return *context_; }
    std::size_t section() const { return section_; }
    bool popup_open() const { return !popups_.empty(); }
    const std::string& message() const { return message_; }

private:
    bool changed() const { return save_->bytes() != loaded_; }
    int changes_in(const std::string& section) const; ///< fields unlike the file's ("": all)
    void read_disk();
    void say(std::string text, role colour = role::text) { message_ = std::move(text), message_role_ = colour; }
    void set(field& f, int value);
    void go(const std::string& wanted);
    void remember(std::string bytes);
    void travel(std::vector<std::string>& from, std::vector<std::string>& to, bool undoing);
    void step(field& f, int by);
    bool value_key(int k, field& f);
    void edit(field& f);
    void preset_menu();
    void species_menu(int preset);
    void run_preset(int preset, int species);
    void build(); ///< the fields and the six screens, from the save as it now is
    void reload();
    void reload_now();
    void write();
    void commit(bool force);
    void quit(bool another); ///< leaves, or goes to the list of saved games; asks first if there are changes
    void help();
    void open(std::unique_ptr<popup_box> box) { popups_.push_back(std::move(box)); }
    std::vector<text_line> change_lines(const std::vector<ss_edit::change>& list) const;

    void find_key(int k);
    std::vector<std::size_t> matches_in(std::size_t section) const; ///< positions in the screen's order
    bool jump(int direction, bool include_here);
    std::string match_report() const;

    void header(surface& s);
    void tabs(surface& s);
    void field_line(surface& s, int y);
    void key_bar(surface& s, int y);

    std::unique_ptr<save_file> save_;
    std::filesystem::path path_;
    names names_;
    const theme& look_;
    std::string loaded_; ///< the file as it is on disk
    std::vector<field> fields_;
    std::map<std::string, int> on_disk_;
    std::unique_ptr<context> context_;
    std::array<std::unique_ptr<view>, 6> views_;
    std::vector<std::unique_ptr<popup_box>> popups_;
    std::vector<std::string> undo_, redo_;
    std::size_t section_ = 0;
    std::string message_;
    role message_role_ = role::text;
    std::string typed_, origin_;
    bool finding_ = false, done_ = false, leave_after_ = false, small_ = false, leaving_small_ = false;
    bool another_ = false; ///< what is being left for: another saved game
};

} // namespace ss_edit::ui
