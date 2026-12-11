/**
 * @file        kernel/kernel_settings.h
 *
 * @copyright   Copyright (c) 2026 Tom Clay <tomc@tctechstuff.com>
 *              All rights reserved.
 *
 * @license     BSD 3-Clause License
 *              See LICENSE file in the project root for full license text.
 */

#pragma once

#include <string>

#include <rex/platform.h>
#include <rex/setting.h>
#include <rex/types.h>

namespace rex::kernel {

class REX_KERNEL_API KernelSettings final : public SettingOwner {
 public:
  REX_SETTING(bool, headless, false, "System dialogs answer at once without showing");
  REX_SETTING(u32, user_language, 1, "XLanguage ID, 0 follows the host language", kLockedInGame);
  REX_SETTING(u32, user_country, 103, "Console country code", kLockedInGame);
  REX_SETTING(u32, license_mask, 0, "Content license mask", kLockedInGame);
  REX_SETTING(std::string, command_line, "", "Arguments the title sees after default.xex",
              kLockedInGame);
  REX_SETTING(std::string, debug_text_encoding, "utf8",
              "Encoding of narrow debug text of the title", Allowed("utf8", "shift_jis"));
  REX_SETTING(u32, display_gamma_type, 2,
              "Display gamma the title's D3D converts its gamma ramp for: 0 linear, 1 sRGB (a "
              "PC display, leaves the ramp as is), 2 BT.709 (an HDTV) or 3 the power below",
              Range{0, 3});
  REX_SETTING(f64, display_gamma_power, 2.22222233, "Display gamma power, used by type 3",
              Range{1.0, 3.0});

  KernelSettings();
};

}  // namespace rex::kernel
