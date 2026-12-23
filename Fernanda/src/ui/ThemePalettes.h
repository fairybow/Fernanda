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
#include <QGuiApplication>
#include <QPalette>

#include "core/vault/ThemeChoice.h"
#include "ui/Style.h"

// The palettes a window and its editor take for a vault's themes. Free
// functions, tested without a window.
//
// Qt has one light or dark mode for the whole application, so the light and
// dark palettes here are Fernanda's own, in the colors Qt gives its palettes on
// Windows in each mode. A theme that follows the system needs neither: it's the
// application's palette, which Qt keeps up to date.
//
// None of them sets an accent. A palette holds what it sets and takes the rest
// from its widget's parent, so an editor has its window's accent, and a window
// has its vault's or the system's
namespace Fernanda::Ui::ThemePalettes {

namespace Internal {

inline constexpr QPalette::ColorGroup GROUPS_[] = { QPalette::Active,
                                                    QPalette::Inactive,
                                                    QPalette::Disabled };

struct Colors_
{
    QColor text{};
    QColor window{};
    QColor base{};
    QColor button{};
    QColor light{};
    QColor midlight{};
    QColor mid{};
    QColor dark{};
    QColor shadow{};
    QColor disabledText{};
};

[[nodiscard]] inline QPalette build_(const Colors_& colors)
{
    auto placeholder = colors.text;
    placeholder.setAlpha(128);

    QPalette palette{};

    for (auto group : GROUPS_) {
        auto disabled = group == QPalette::Disabled;
        auto text = disabled ? colors.disabledText : colors.text;

        palette.setColor(group, QPalette::WindowText, text);
        palette.setColor(group, QPalette::Text, text);
        palette.setColor(group, QPalette::ButtonText, text);
        palette.setColor(group, QPalette::HighlightedText, text);
        palette.setColor(group, QPalette::PlaceholderText, placeholder);
        palette.setColor(group, QPalette::BrightText, colors.light);

        palette.setColor(group, QPalette::Window, colors.window);
        palette.setColor(
            group,
            QPalette::Base,
            disabled ? colors.window : colors.base);
        palette.setColor(group, QPalette::AlternateBase, colors.window);

        palette.setColor(group, QPalette::Button, colors.button);
        palette.setColor(group, QPalette::Light, colors.light);
        palette.setColor(group, QPalette::Midlight, colors.midlight);
        palette.setColor(group, QPalette::Mid, colors.mid);
        palette.setColor(group, QPalette::Dark, colors.dark);
        palette.setColor(group, QPalette::Shadow, colors.shadow);
    }

    // A disabled control's accent is grey, as the platforms have it
    palette.setColor(QPalette::Disabled, QPalette::Accent, colors.disabledText);

    Style::softenWindow(palette);
    return palette;
}

// The application's palette with every color set, apart from the accent's, for
// an editor that follows the system in a window that doesn't: left unset, they
// would come from the window
[[nodiscard]] inline QPalette pinnedSystem_()
{
    auto system = QGuiApplication::palette();
    QPalette palette{};

    for (auto group : GROUPS_) {
        for (auto i = 0; i < QPalette::NColorRoles; ++i) {
            auto role = static_cast<QPalette::ColorRole>(i);

            if (role != QPalette::NoRole && role != QPalette::Accent &&
                role != QPalette::Highlight && role != QPalette::Link) {
                palette.setBrush(group, role, system.brush(group, role));
            }
        }
    }

    return palette;
}

} // namespace Internal

[[nodiscard]] inline QPalette light()
{
    return Internal::build_(
        { .text = QColor(0, 0, 0),
          .window = QColor(240, 240, 240),
          .base = QColor(255, 255, 255),
          .button = QColor(240, 240, 240),
          .light = QColor(255, 255, 255),
          .midlight = QColor(227, 227, 227),
          .mid = QColor(160, 160, 160),
          .dark = QColor(160, 160, 160),
          .shadow = QColor(105, 105, 105),
          .disabledText = QColor(120, 120, 120) });
}

[[nodiscard]] inline QPalette dark()
{
    return Internal::build_(
        { .text = QColor(255, 255, 255),
          .window = QColor(30, 30, 30),
          .base = QColor(45, 45, 45),
          .button = QColor(60, 60, 60),
          .light = QColor(120, 120, 120),
          .midlight = QColor(90, 90, 90),
          .mid = QColor(40, 40, 40),
          .dark = QColor(30, 30, 30),
          .shadow = QColor(0, 0, 0),
          .disabledText = QColor(157, 157, 157) });
}

// The palette for a window: empty when it follows the system
[[nodiscard]] inline QPalette window(ThemeChoice theme)
{
    switch (theme) {
    case ThemeChoice::System:
        return {};
    case ThemeChoice::Light:
        return light();
    case ThemeChoice::Dark:
        return dark();
    }

    return {};
}

// The palette for the editor in a window: empty when the two themes are the
// same, since it then takes the window's. For an editor that follows the
// system in a window that doesn't, it's a copy of the application's palette,
// so it's asked for again whenever that changes
[[nodiscard]] inline QPalette editor(ThemeChoice theme, ThemeChoice windowTheme)
{
    if (theme == windowTheme) {
        return {};
    }

    return theme == ThemeChoice::System ? Internal::pinnedSystem_()
                                        : window(theme);
}

} // namespace Fernanda::Ui::ThemePalettes
