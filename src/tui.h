#pragma once
#include "model.h"

namespace saveed {

/// The full-screen editor. `file` empty: pick one of the saves found.
int run_tui(std::filesystem::path file, const std::vector<std::filesystem::path>& data,
            const std::vector<std::filesystem::path>& save_dirs);

} // namespace saveed
