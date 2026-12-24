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

#include <optional>

#include <QColor>
#include <QGuiApplication>
#include <QPalette>

#include "core/app/ThemeColors.h"
#include "core/vault/ThemeChoice.h"
#include "ui/Style.h"
#include "ui/UiConstants.h"
#include "ui/widgets/Accent.h"
#include "ui/widgets/Colors.h"

// The palettes a window and its editor take for a vault's themes. Free
// functions, tested without a window.
//
// Qt has one light or dark mode for the whole application, so the light and
// dark palettes here are Fernanda's own, in the colors Qt gives its palettes on
// Windows in each mode. A theme that follows the system needs neither: it's the
// application's palette, which Qt keeps up to date.
//
// A custom theme's palettes are made from its file's colors (Themes): a
// background and a text color, and whatever else the file sets. The rest is
// worked out from those two.
//
// A palette holds what it sets and takes the rest from its widget's parent. So
// a window sets an accent only when it has one of its own, and otherwise has
// the system's, while an editor always sets one: left unset, it would be the
// window's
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
    QColor mutedText{};
};

[[nodiscard]] inline QPalette build_(const Colors_& colors)
{
    QPalette palette{};

    for (auto group : GROUPS_) {
        auto disabled = group == QPalette::Disabled;
        auto text = disabled ? colors.disabledText : colors.text;

        palette.setColor(group, QPalette::WindowText, text);
        palette.setColor(group, QPalette::Text, text);
        palette.setColor(group, QPalette::ButtonText, text);
        palette.setColor(group, QPalette::HighlightedText, text);
        palette.setColor(group, QPalette::PlaceholderText, colors.mutedText);
        palette.setColor(group, QPalette::BrightText, colors.light);

        palette.setColor(group, QPalette::Window, colors.window);
        palette.setColor(
            group,
            QPalette::Base,
            disabled ? colors.window : colors.base);

        palette.setColor(group, QPalette::Button, colors.button);
        palette.setColor(group, QPalette::Light, colors.light);
        palette.setColor(group, QPalette::Midlight, colors.midlight);
        palette.setColor(group, QPalette::Mid, colors.mid);
        palette.setColor(group, QPalette::Dark, colors.dark);
        palette.setColor(group, QPalette::Shadow, colors.shadow);
    }

    // A disabled control's accent is grey, as the platforms have it
    palette.setColor(QPalette::Disabled, QPalette::Accent, colors.disabledText);

    Style::setLineHighlight(palette);
    return palette;
}

// The colors of a custom theme's window or editor. base is what QPalette::Base
// is in that part: a window's fields, an editor's page
[[nodiscard]] inline QPalette
custom_(const ThemeColors& theme, const QColor& base)
{
    auto toward_text = [&theme](qreal strength) {
        return Colors::blend(theme.background, theme.text, strength);
    };

    auto rule = toward_text(THEME_RULE_STRENGTH);

    return build_(
        { .text = theme.text,
          .window = theme.background,
          .base = base,
          .button = toward_text(THEME_BUTTON_STRENGTH),
          .light = Colors::blend(theme.background, Qt::white, 0.5),
          .midlight = toward_text(THEME_BUTTON_STRENGTH),
          .mid = rule,
          .dark = rule,
          .shadow = Colors::blend(theme.background, Qt::black, 0.5),
          .disabledText = toward_text(THEME_DISABLED_STRENGTH),
          .mutedText = theme.mutedText.isValid()
                           ? theme.mutedText
                           : toward_text(THEME_MUTED_STRENGTH) });
}

[[nodiscard]] inline QPalette customWindow_(const ThemeColors& theme)
{
    return custom_(
        theme,
        theme.fields.isValid() ? theme.fields
                               : Colors::blend(
                                     theme.background,
                                     theme.text,
                                     THEME_FIELDS_STRENGTH));
}

// Selected text is the accent's, faded, unless the theme sets its own. Its
// text color alone is ignored: it's chosen to read on the theme's band
[[nodiscard]] inline QPalette
customEditor_(const ThemeColors& theme, const QColor& accent)
{
    auto palette = custom_(theme, theme.background);

    // Before the selection, whose band this sets too
    Accent::apply(palette, accent);

    palette.setColor(
        QPalette::AlternateBase,
        theme.lineHighlight.isValid() ? theme.lineHighlight
                                      : Colors::blend(
                                            theme.background,
                                            theme.text,
                                            THEME_LINE_HIGHLIGHT_STRENGTH));

    if (theme.selection.isValid()) {
        palette.setColor(QPalette::Highlight, theme.selection);

        if (theme.selectedText.isValid()) {
            palette.setColor(QPalette::HighlightedText, theme.selectedText);
        }
    }

    return palette;
}

// The application's palette with every color set, for an editor that follows
// the system in a window that doesn't: left unset, they would come from the
// window
[[nodiscard]] inline QPalette pinnedSystem_()
{
    auto palette = QGuiApplication::palette();
    palette.setResolveMask(~QPalette::ResolveMask{ 0 });
    return palette;
}

} // namespace Internal

[[nodiscard]] inline QPalette light()
{
    auto palette = Internal::build_(
        { .text = QColor(0, 0, 0),
          .window = QColor(240, 240, 240),
          .base = QColor(255, 255, 255),
          .button = QColor(240, 240, 240),
          .light = QColor(255, 255, 255),
          .midlight = QColor(227, 227, 227),
          .mid = QColor(160, 160, 160),
          .dark = QColor(160, 160, 160),
          .shadow = QColor(105, 105, 105),
          .disabledText = QColor(120, 120, 120),
          .mutedText = QColor(0, 0, 0, 128) });

    Style::softenWindow(palette);
    return palette;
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
          .disabledText = QColor(157, 157, 157),
          .mutedText = QColor(255, 255, 255, 128) });
}

// The choice in use: a custom theme that isn't on this computer is the system's
[[nodiscard]] inline ThemeChoice
inUse(ThemeChoice choice, const std::optional<ThemeColors>& custom)
{
    return choice == ThemeChoice::Custom && !custom ? ThemeChoice::System
                                                    : choice;
}

namespace Internal {

// The accent chosen for a window or an editor, else its custom theme's, else an
// invalid color. chosen is invalid when there's none
[[nodiscard]] inline QColor ownAccent_(
    ThemeChoice choice,
    const std::optional<ThemeColors>& custom,
    const QColor& chosen)
{
    if (chosen.isValid()) {
        return chosen;
    }

    if (inUse(choice, custom) == ThemeChoice::Custom &&
        custom->accent.isValid()) {
        return custom->accent;
    }

    return {};
}

} // namespace Internal

// The accent of a window or an editor: its own, else the system's
[[nodiscard]] inline QColor accent(
    ThemeChoice choice,
    const std::optional<ThemeColors>& custom,
    const QColor& chosen)
{
    auto own = Internal::ownAccent_(choice, custom, chosen);

    return own.isValid() ? own
                         : QGuiApplication::palette().color(
                               QPalette::Active,
                               QPalette::Accent);
}

// The palette for a window: empty when it follows the system and has no accent
// chosen. custom is the colors of the vault's custom theme for windows, used
// only when that's chosen
[[nodiscard]] inline QPalette window(
    ThemeChoice choice,
    const std::optional<ThemeColors>& custom,
    const QColor& chosenAccent)
{
    QPalette palette{};

    switch (inUse(choice, custom)) {
    case ThemeChoice::System:
        break;
    case ThemeChoice::Light:
        palette = light();
        break;
    case ThemeChoice::Dark:
        palette = dark();
        break;
    case ThemeChoice::Custom:
        palette = Internal::customWindow_(*custom);
        break;
    }

    if (auto own = Internal::ownAccent_(choice, custom, chosenAccent);
        own.isValid()) {
        Accent::apply(palette, own);
    }

    return palette;
}

// The palette for the editor in a window. windowChoice is the window's choice
// in use (inUse). When both are the system's, or light, or dark, it sets the
// accent alone, since the rest is the window's. It may hold the application's
// colors, so it's asked for again whenever those change
[[nodiscard]] inline QPalette editor(
    ThemeChoice choice,
    const std::optional<ThemeColors>& custom,
    const QColor& chosenAccent,
    ThemeChoice windowChoice)
{
    auto in_use = inUse(choice, custom);
    auto own_accent = accent(choice, custom, chosenAccent);

    if (in_use == ThemeChoice::Custom) {
        return Internal::customEditor_(*custom, own_accent);
    }

    QPalette palette{};

    if (in_use != windowChoice) {
        palette = in_use == ThemeChoice::System ? Internal::pinnedSystem_()
                                                : window(in_use, {}, {});
    }

    Accent::apply(palette, own_accent);
    return palette;
}

} // namespace Fernanda::Ui::ThemePalettes
