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

#include <QApplication>
#include <QColor>
#include <QGuiApplication>
#include <QObject>
#include <QPalette>
#include <QTest>
#include <QWidget>

#include "core/vault/ThemeChoice.h"
#include "ui/Style.h"
#include "ui/ThemePalettes.h"
#include "ui/tabs/TabPaneLeaf.h"
#include "ui/widgets/Accent.h"

using namespace Qt::StringLiterals;
using Fernanda::ThemeChoice;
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
            ThemePalettes::window(ThemeChoice::System).resolveMask(),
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

    void noThemeSetsAnAccent()
    {
        for (const auto& palette : { ThemePalettes::light(),
                                     ThemePalettes::dark(),
                                     ThemePalettes::editor(
                                         ThemeChoice::System,
                                         ThemeChoice::Dark) }) {
            for (auto role :
                 { QPalette::Accent, QPalette::Highlight, QPalette::Link }) {
                QVERIFY(!palette.isBrushSet(QPalette::Active, role));
                QVERIFY(!palette.isBrushSet(QPalette::Inactive, role));
            }
        }
    }

    void anEditorInItsWindowsThemeSetsNothing()
    {
        for (auto theme :
             { ThemeChoice::System, ThemeChoice::Light, ThemeChoice::Dark }) {
            QCOMPARE(
                ThemePalettes::editor(theme, theme).resolveMask(),
                QPalette{}.resolveMask());
        }
    }

    // A light page in a dark window, then a page that follows the system in
    // it, then one in the window's own theme. The accent is the window's
    // throughout
    void anEditorHasItsOwnColorsAndItsWindowsAccent()
    {
        constexpr auto accent = QColor(139, 92, 246);

        QWidget window{};
        auto palette = ThemePalettes::dark();
        Accent::apply(palette, accent);
        window.setPalette(palette);

        auto* leaf = new TabPaneLeaf;
        leaf->setParent(&window);
        auto* page = new QWidget;
        leaf->addPage(page, u"Page"_s);

        leaf->setEditorPalette(
            ThemePalettes::editor(ThemeChoice::Light, ThemeChoice::Dark));
        QCOMPARE(page->palette().color(QPalette::Base), QColor(Qt::white));
        QCOMPARE(page->palette().color(QPalette::Text), QColor(Qt::black));
        QCOMPARE(page->palette().color(QPalette::Accent), accent);
        QVERIFY(isDark_(leaf->palette().color(QPalette::Window)));

        leaf->setEditorPalette(
            ThemePalettes::editor(ThemeChoice::System, ThemeChoice::Dark));
        QCOMPARE(
            page->palette().color(QPalette::Base),
            QGuiApplication::palette().color(QPalette::Base));
        QCOMPARE(page->palette().color(QPalette::Accent), accent);

        leaf->setEditorPalette(
            ThemePalettes::editor(ThemeChoice::Dark, ThemeChoice::Dark));
        QCOMPARE(
            page->palette().color(QPalette::Base),
            ThemePalettes::dark().color(QPalette::Base));
    }
};

QTEST_MAIN(ThemePalettesTest)

#include "ThemePalettesTest.moc"
