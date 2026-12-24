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

#include <QRegularExpression>
#include <QString>

// The one way a color is written in Fernanda's files: the accents in a vault's
// appearance.json (VaultConfig), and a theme's colors (Themes)
namespace Fernanda {

// Whether text is "#rrggbb". Qt also takes color names, and reads eight digits
// with the alpha first, where the web has it last
[[nodiscard]] inline bool isHexColor(const QString& text)
{
    static const QRegularExpression color(
        QStringLiteral("^#[0-9A-Fa-f]{6}\\z"));
    return color.match(text).hasMatch();
}

} // namespace Fernanda
