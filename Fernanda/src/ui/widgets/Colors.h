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
#include <QtTypes>

// Mixing and judging colors, for everything Fernanda draws. Free functions
namespace Fernanda::Ui::Colors {

// The color amount of the way from one color to another, in every channel,
// alpha included
[[nodiscard]] inline QColor
blend(const QColor& from, const QColor& to, qreal amount)
{
    auto fraction = static_cast<float>(amount);
    return QColor::fromRgbF(
        from.redF() + (to.redF() - from.redF()) * fraction,
        from.greenF() + (to.greenF() - from.greenF()) * fraction,
        from.blueF() + (to.blueF() - from.blueF()) * fraction,
        from.alphaF() + (to.alphaF() - from.alphaF()) * fraction);
}

// Whether a page or a window of this color is a dark one
[[nodiscard]] inline bool isDark(const QColor& color)
{
    return color.lightness() < 128;
}

} // namespace Fernanda::Ui::Colors
