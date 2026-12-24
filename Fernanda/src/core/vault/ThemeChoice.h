/*
 * Fernanda — A plain-text writing app for fiction, poetry, and long projects
 * Copyright (C) 2026 fairybow
 *
 * <https://fernanda.fairybow.com>
 * <https://github.com/fairybow/Fernanda>
 *
 * This program is free software, redistributable and/or modifiable under the
 * terms of the GNU GPL v3. It's distributed in the hope that it will be useful
 * but without any warranty (even the implied warranty of merchantability or
 * fitness for a particular purpose)
 *
 * See the LICENSE file or visit <https://www.gnu.org/licenses/>
 */

#pragma once

namespace Fernanda {

// How a vault's window, or its editor, is colored: as the system is, light or
// dark and switching with it, always one of the two, or by a custom theme
// (core/app/Themes.h), which is named apart from this. Chosen for each in the
// settings and kept in appearance.json (VaultConfig)
enum class ThemeChoice
{
    System,
    Light,
    Dark,
    Custom
};

} // namespace Fernanda
