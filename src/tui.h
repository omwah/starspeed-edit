#pragma once
#include "model.h"
#include "ui/terminal.h"

namespace ss_edit {

/// The full-screen editor. `file` empty: pick one of the saves found.
int run_tui(std::filesystem::path file, const std::vector<std::filesystem::path>& data,
            const std::vector<std::filesystem::path>& save_dirs, const ui::look_options& look = {});

} // namespace ss_edit
