#pragma once

#include <algorithm>
#include <array>
#include <cstdlib>
#include <string>

struct IosResolution { int w, h; };
using IosModes = std::array<IosResolution, 4>;

// UIScreen.nativeBounds may be portrait on either iPad or iPhone.
// Keep the saved preset order (1/2, 2/3, 5/6, full) and even pixel sizes.
inline IosModes IosResolutions(int width, int height) {
  if (width < height) std::swap(width, height);
  IosModes modes;
  for (int i = 0; i < 4; ++i) {
    auto scaled = [i](int pixels) { return std::max(2, pixels * (i + 3) / 12 * 2); };
    modes[i] = {scaled(width), scaled(height)};
  }
  return modes;
}

// GTA revalidates the current resolution against the enumerated modes
// when applying graphics settings, even if only view distance changed.
inline void ConfigureIosDisplay(const IosModes& modes) {
  std::string extra;
  for (const auto& r : modes) {
    if (!extra.empty()) extra += ',';
    extra += std::to_string(r.w) + 'x' + std::to_string(r.h);
  }
  setenv("GTAIV_DISPLAY_LANDSCAPE", "1", 0);
  setenv("GTAIV_DISPLAY_EXTRA_MODES", extra.c_str(), 0);
}
