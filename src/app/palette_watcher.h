#pragma once

#include "model/directory_options.h"

#include <filesystem>
#include <glib.h>
#include <memory>

namespace luciole {
  class DirectoryWatch;

  // Applies the color scheme's table of $XDG_CONFIG_HOME/luciole/colors.toml, shared with Noctalia's Luciole
  // template, and re-applies it whenever it is written, so the desktop theme keeps the window in sync. A missing file
  // restores the scheme's built-in palette; an invalid one is logged and leaves the current palette in place.
  class PaletteWatcher {
  public:
    explicit PaletteWatcher(ColorScheme scheme);
    ~PaletteWatcher();
    PaletteWatcher(const PaletteWatcher&) = delete;
    PaletteWatcher& operator=(const PaletteWatcher&) = delete;
    // Re-applies colors.toml when the scheme changes.
    void setScheme(ColorScheme scheme);

  private:
    void reload();
    void scheduleReload();
    // Watches the config folder, or its parent until the folder exists.
    void watch();

    std::filesystem::path m_path;
    ColorScheme m_scheme;
    std::filesystem::path m_watched;
    std::unique_ptr<DirectoryWatch> m_monitor;
    GSource* m_debounce = nullptr;
  };
} // namespace luciole
