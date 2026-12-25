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

#include <cmath>

#include <QColor>
#include <QPalette>

#include "ui/UiConstants.h"

// Everything drawn in the accent, worked out from the one accent color. Free
// functions, tested without a window.
//
// Fernanda reads the accent from QPalette::Accent alone. The shades the system
// offers beside its accent are never used: a shade comes from faded,
// lineHighlight, hovered, or pressed, whatever the accent is.
// QPalette::Highlight is the faded accent, since Qt reads that role itself to
// draw selected text
namespace Fernanda::Ui::Accent {

namespace Internal {

// White text is used until its contrast with what it's on falls below this, the
// least WCAG accepts for controls and large text. Black would measure better
// from about 4.5 down, but mid-tones like Windows' default blue conventionally
// carry white
inline constexpr qreal MIN_WHITE_CONTRAST_ = 3.0;

// Relative luminance as WCAG defines it, 0 (black) to 1 (white)
[[nodiscard]] inline qreal luminance_(const QColor& color)
{
    auto linear = [](qreal channel) {
        return channel <= 0.04045 ? channel / 12.92
                                  : std::pow((channel + 0.055) / 1.055, 2.4);
    };

    return 0.2126 * linear(color.redF()) + 0.7152 * linear(color.greenF()) +
           0.0722 * linear(color.blueF());
}

} // namespace Internal

// A color at ACCENT_FADED_ALPHA of its own strength, so what's behind it shows
// through and it suits a light page and a dark one
[[nodiscard]] inline QColor faded(QColor color)
{
    color.setAlphaF(color.alphaF() * static_cast<float>(ACCENT_FADED_ALPHA));
    return color;
}

// The band behind the current line, fainter than the one behind selected text,
// which can be on top of it
[[nodiscard]] inline QColor lineHighlight(QColor color)
{
    color.setAlphaF(
        color.alphaF() * static_cast<float>(ACCENT_LINE_HIGHLIGHT_ALPHA));
    return color;
}

// The accent of a filled button under the pointer, and of one held down
[[nodiscard]] inline QColor hovered(const QColor& accent)
{
    return accent.lighter(ACCENT_HOVERED_LIGHTER);
}

[[nodiscard]] inline QColor pressed(const QColor& accent)
{
    return accent.darker(ACCENT_PRESSED_DARKER);
}

// The color of a label, a glyph, or a check mark on a fill of this color:
// white, or black on a fill too light for it
[[nodiscard]] inline QColor textOn(const QColor& fill)
{
    auto white_contrast = 1.05 / (Internal::luminance_(fill) + 0.05);

    return white_contrast >= Internal::MIN_WHITE_CONTRAST_ ? QColor(Qt::white)
                                                           : QColor(Qt::black);
}

// Gives a palette its accent: the accent itself, links in it, selected text on
// the faded accent, and the editor's current line (TextEditor) on a fainter
// one. AlternateBase holds that last, being Qt's for the alternate rows of a
// list, which Fernanda has none of. The accent is the same in an inactive
// window as in the active one. The platforms mute it there, Windows to the
// window's own color, which would hide a glyph drawn in it, and Qt counts a
// window behind a modal dialog as inactive. A disabled control's accent is left
// as the palette has it
inline void apply(QPalette& palette, const QColor& accent)
{
    for (auto group : { QPalette::Active, QPalette::Inactive }) {
        palette.setColor(group, QPalette::Accent, accent);
    }

    palette.setColor(QPalette::Highlight, faded(accent));
    palette.setColor(QPalette::AlternateBase, lineHighlight(accent));
    palette.setColor(QPalette::Link, accent);
}

} // namespace Fernanda::Ui::Accent
