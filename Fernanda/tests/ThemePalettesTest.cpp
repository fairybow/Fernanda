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

#include <optional>

#include <QApplication>
#include <QColor>
#include <QGuiApplication>
#include <QObject>
#include <QPalette>
#include <QTest>
#include <QWidget>

#include "core/app/ThemeColors.h"
#include "core/vault/ThemeChoice.h"
#include "ui/Style.h"
#include "ui/ThemePalettes.h"
#include "ui/tabs/TabPaneLeaf.h"
#include "ui/widgets/Accent.h"

using namespace Qt::StringLiterals;
using Fernanda::ThemeChoice;
using Fernanda::ThemeColors;
using Fernanda::Ui::Style;
using Fernanda::Ui::TabPaneLeaf;
namespace Accent = Fernanda::Ui::Accent;
namespace ThemePalettes = Fernanda::Ui::ThemePalettes;

// The palettes of a vault's themes (ui/ThemePalettes.h), and an editor in one
// theme inside a window in another, in a real pane.
//
// Qt Test runs every private slot as a test
class ThemePalettesTest : public QObject
{
    Q_OBJECT

private:
    [[nodiscard]] static bool isDark_(const QColor& color)
    {
        return color.lightness() < 128;
    }

private slots:
    void initTestCase() { qApp->setStyle(new Style); }

    void aThemeThatFollowsTheSystemSetsNothing()
    {
        QCOMPARE(
            ThemePalettes::window(ThemeChoice::System, {}, {}).resolveMask(),
            QPalette{}.resolveMask());
    }

    void textReadsOnItsBackgroundInBoth()
    {
        for (const auto& palette :
             { ThemePalettes::light(), ThemePalettes::dark() }) {
            for (auto group : { QPalette::Active, QPalette::Inactive }) {
                QVERIFY(
                    isDark_(palette.color(group, QPalette::Window)) !=
                    isDark_(palette.color(group, QPalette::WindowText)));
                QVERIFY(
                    isDark_(palette.color(group, QPalette::Base)) !=
                    isDark_(palette.color(group, QPalette::Text)));
                QVERIFY(
                    isDark_(palette.color(group, QPalette::Button)) !=
                    isDark_(palette.color(group, QPalette::ButtonText)));
            }
        }

        QVERIFY(!isDark_(ThemePalettes::light().color(QPalette::Base)));
        QVERIFY(isDark_(ThemePalettes::dark().color(QPalette::Base)));
    }

    void lightAndDarkSetNoAccent()
    {
        for (const auto& palette :
             { ThemePalettes::light(), ThemePalettes::dark() }) {
            for (auto role :
                 { QPalette::Accent, QPalette::Highlight, QPalette::Link }) {
                QVERIFY(!palette.isBrushSet(QPalette::Active, role));
                QVERIFY(!palette.isBrushSet(QPalette::Inactive, role));
            }
        }
    }

    // The chosen one, then the custom theme's, then the system's. A custom
    // theme's counts only while it's the choice
    void anAccentIsTheChosenOneThenTheThemesThenTheSystems()
    {
        QColor chosen(139, 92, 246);
        ThemeColors colors{ .background = QColor(29, 2, 2),
                            .text = QColor(255, 0, 0),
                            .accent = QColor(255, 80, 80) };
        auto systems = QGuiApplication::palette().color(QPalette::Accent);

        QCOMPARE(
            ThemePalettes::accent(ThemeChoice::Custom, colors, chosen),
            chosen);
        QCOMPARE(
            ThemePalettes::accent(ThemeChoice::Custom, colors, {}),
            colors.accent);
        QCOMPARE(ThemePalettes::accent(ThemeChoice::Dark, colors, {}), systems);
        QCOMPARE(ThemePalettes::accent(ThemeChoice::Custom, {}, {}), systems);

        colors.accent = QColor{};
        QCOMPARE(
            ThemePalettes::accent(ThemeChoice::Custom, colors, {}),
            systems);
    }

    void anEditorInItsWindowsThemeSetsOnlyItsAccent()
    {
        for (auto theme :
             { ThemeChoice::System, ThemeChoice::Light, ThemeChoice::Dark }) {
            QPalette accented{};
            Accent::apply(
                accented,
                QGuiApplication::palette().color(QPalette::Accent));

            auto editor = ThemePalettes::editor(theme, {}, {}, theme);
            QCOMPARE(editor, accented);
            QCOMPARE(editor.resolveMask(), accented.resolveMask());
        }
    }

    // Every color a custom theme leaves out is worked out, from two and the
    // accent
    void aCustomThemeNeedsOnlyTwoColors()
    {
        ThemeColors colors{ .background = QColor(230, 220, 198),
                            .text = QColor(34, 33, 38) };

        auto window = ThemePalettes::window(ThemeChoice::Custom, colors, {});
        QCOMPARE(window.color(QPalette::Window), colors.background);
        QCOMPARE(window.color(QPalette::WindowText), colors.text);
        QVERIFY(!window.isBrushSet(QPalette::Active, QPalette::Accent));

        auto editor = ThemePalettes::editor(
            ThemeChoice::Custom,
            colors,
            {},
            ThemeChoice::System);
        QCOMPARE(editor.color(QPalette::Base), colors.background);
        QCOMPARE(editor.color(QPalette::Text), colors.text);
        QCOMPARE(editor.color(QPalette::HighlightedText), colors.text);
        QCOMPARE(
            editor.color(QPalette::Highlight),
            Accent::faded(QGuiApplication::palette().color(QPalette::Accent)));

        for (const auto& palette : { window, editor }) {
            for (auto role : { QPalette::PlaceholderText,
                               QPalette::Mid,
                               QPalette::Button }) {
                QVERIFY(palette.isBrushSet(QPalette::Active, role));
            }
        }

        QCOMPARE(
            editor.color(QPalette::AlternateBase),
            Accent::lineHighlight(
                QGuiApplication::palette().color(QPalette::Accent)));

        // Its own accent, or one chosen in its place, shades it too
        colors.accent = QColor(23, 100, 95);
        for (const auto& chosen : { QColor{}, QColor(200, 100, 0) }) {
            QCOMPARE(
                ThemePalettes::editor(
                    ThemeChoice::Custom,
                    colors,
                    chosen,
                    ThemeChoice::System)
                    .color(QPalette::AlternateBase),
                Accent::lineHighlight(
                    chosen.isValid() ? chosen : colors.accent));
        }
    }

    void theCurrentLineFollowsTheEditorsAccent()
    {
        for (auto choice :
             { ThemeChoice::System, ThemeChoice::Light, ThemeChoice::Dark }) {
            for (auto window_choice : { ThemeChoice::System,
                                        ThemeChoice::Light,
                                        ThemeChoice::Dark }) {
                auto chosen = QColor(200, 100, 0);

                QCOMPARE(
                    ThemePalettes::editor(choice, {}, chosen, window_choice)
                        .color(QPalette::AlternateBase),
                    Accent::lineHighlight(chosen));
                QCOMPARE(
                    ThemePalettes::editor(choice, {}, {}, window_choice)
                        .color(QPalette::AlternateBase),
                    Accent::lineHighlight(
                        QGuiApplication::palette().color(QPalette::Accent)));
            }
        }
    }

    void aCustomThemesOwnColorsAreUsed()
    {
        ThemeColors colors{ .background = QColor(182, 188, 159),
                            .text = QColor(27, 33, 27),
                            .mutedText = QColor(80, 80, 80),
                            .accent = QColor(59, 70, 55),
                            .fields = QColor(200, 200, 180),
                            .selection = QColor(27, 33, 27),
                            .selectedText = QColor(182, 188, 159),
                            .lineHighlight = QColor(200, 205, 183) };

        auto window = ThemePalettes::window(ThemeChoice::Custom, colors, {});
        QCOMPARE(window.color(QPalette::Accent), colors.accent);
        QCOMPARE(window.color(QPalette::Base), colors.fields);
        QCOMPARE(window.color(QPalette::PlaceholderText), colors.mutedText);

        // The same theme as the window's still has colors only the editor uses
        auto editor = ThemePalettes::editor(
            ThemeChoice::Custom,
            colors,
            {},
            ThemeChoice::Custom);
        QCOMPARE(editor.color(QPalette::Highlight), colors.selection);
        QCOMPARE(editor.color(QPalette::HighlightedText), colors.selectedText);
        QCOMPARE(editor.color(QPalette::AlternateBase), colors.lineHighlight);
        QCOMPARE(editor.color(QPalette::Accent), colors.accent);
        QCOMPARE(editor.color(QPalette::Link), colors.accent);

        // Without a selection of its own, the band is its accent's
        colors.selection = QColor{};
        editor = ThemePalettes::editor(
            ThemeChoice::Custom,
            colors,
            {},
            ThemeChoice::Custom);
        QCOMPARE(
            editor.color(QPalette::Highlight),
            Accent::faded(colors.accent));
        QCOMPARE(editor.color(QPalette::HighlightedText), colors.text);
    }

    void aCustomThemeThatIsMissingIsTheSystems()
    {
        QCOMPARE(
            ThemePalettes::inUse(ThemeChoice::Custom, {}),
            ThemeChoice::System);
        QCOMPARE(
            ThemePalettes::window(ThemeChoice::Custom, {}, {}).resolveMask(),
            QPalette{}.resolveMask());
        QCOMPARE(
            ThemePalettes::editor(
                ThemeChoice::Custom,
                {},
                {},
                ThemeChoice::System),
            ThemePalettes::editor(
                ThemeChoice::System,
                {},
                {},
                ThemeChoice::System));
    }

    // A light page in a dark window, then a page that follows the system in
    // it, one in the window's own theme, and a custom theme's
    void anEditorTakesNoColorFromAWindowInAnotherTheme()
    {
        constexpr auto windows = QColor(139, 92, 246);
        auto systems = QGuiApplication::palette().color(QPalette::Accent);

        QWidget window{};
        window.setPalette(
            ThemePalettes::window(ThemeChoice::Dark, {}, windows));

        auto* leaf = new TabPaneLeaf;
        leaf->setParent(&window);
        auto* page = new QWidget;
        leaf->addPage(page, u"Page"_s);

        auto show_editor = [leaf](
                               ThemeChoice theme,
                               const std::optional<ThemeColors>& custom,
                               const QColor& accent) {
            leaf->setEditorPalette(
                ThemePalettes::editor(
                    theme,
                    custom,
                    accent,
                    ThemeChoice::Dark));
        };

        show_editor(ThemeChoice::Light, {}, {});
        QCOMPARE(page->palette().color(QPalette::Base), QColor(Qt::white));
        QCOMPARE(page->palette().color(QPalette::Text), QColor(Qt::black));
        QCOMPARE(page->palette().color(QPalette::Accent), systems);
        QVERIFY(isDark_(leaf->palette().color(QPalette::Window)));
        QCOMPARE(leaf->palette().color(QPalette::Accent), windows);

        show_editor(ThemeChoice::System, {}, {});
        QCOMPARE(
            page->palette().color(QPalette::Base),
            QGuiApplication::palette().color(QPalette::Base));
        QCOMPARE(page->palette().color(QPalette::Accent), systems);

        show_editor(ThemeChoice::Dark, {}, {});
        QCOMPARE(
            page->palette().color(QPalette::Base),
            ThemePalettes::dark().color(QPalette::Base));
        QCOMPARE(page->palette().color(QPalette::Accent), systems);

        ThemeColors colors{ .background = QColor(29, 2, 2),
                            .text = QColor(255, 0, 0),
                            .accent = QColor(255, 80, 80) };

        show_editor(ThemeChoice::Custom, colors, {});
        QCOMPARE(page->palette().color(QPalette::Accent), colors.accent);

        show_editor(ThemeChoice::Custom, colors, QColor(0, 128, 0));
        QCOMPARE(page->palette().color(QPalette::Accent), QColor(0, 128, 0));
        QCOMPARE(leaf->palette().color(QPalette::Accent), windows);
    }
};

QTEST_MAIN(ThemePalettesTest)

#include "ThemePalettesTest.moc"
