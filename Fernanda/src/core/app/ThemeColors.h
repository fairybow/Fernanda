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

#include <QColor>

namespace Fernanda {

// The two parts of a window a theme can color, each chosen on its own: the
// editor is the current tab and the page under it, the window everything else
enum class ThemePart
{
    Window,
    Editor
};

// One part's colors, as a theme's file gives them. background and text are
// always there; any other may be invalid, which leaves it to be worked out from
// those two (Ui::ThemePalettes). Without an accent, it has the system's, and
// without a selection or a lineHighlight, a shade of the editor's accent.
//
// fields (boxes to type in, menus, lists) is the window's alone, and selection,
// selectedText, and lineHighlight the editor's
struct ThemeColors
{
    QColor background{};
    QColor text{};
    QColor mutedText{};
    QColor accent{};

    QColor fields{};

    QColor selection{};
    QColor selectedText{};
    QColor lineHighlight{};

    bool operator==(const ThemeColors&) const = default;
};

} // namespace Fernanda
