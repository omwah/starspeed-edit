#pragma once
#include "model.h"
#include "ui/terminal.h"

namespace ss_edit {

class save_file;

/// The full-screen editor. `file` empty: pick one of the saves found. `other`, if given, is a save that names things
/// for a file of its game that does not.
int run_tui(std::filesystem::path file, const std::vector<std::filesystem::path>& data,
            const std::vector<std::filesystem::path>& save_dirs, const ui::look_options& look = {},
            const save_file* other = nullptr);

} // namespace ss_edit
