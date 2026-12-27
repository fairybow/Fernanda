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

#include <initializer_list>

#include <QAbstractItemModel>
#include <QAbstractItemView>
#include <QApplication>
#include <QColor>
#include <QComboBox>
#include <QDialog>
#include <QGuiApplication>
#include <QImage>
#include <QMenu>
#include <QObject>
#include <QPalette>
#include <QPixmap>
#include <QPoint>
#include <QPushButton>
#include <QString>
#include <QTest>
#include <QWidget>

#include "ui/Style.h"
#include "ui/widgets/Accent.h"

using namespace Qt::StringLiterals;
namespace Accent = Fernanda::Ui::Accent;
using Fernanda::Ui::Style;

// The accent's shades (ui/widgets/Accent.h), and the palette the style makes
// with them (Style::polish): one accent, as strong in an inactive window as in
// the active one. And a window's own accent, which its dialogs and menus share
// and follow (Style::polish).
//
// Qt Test runs every private slot as a test
class AccentTest : public QObject
{
    Q_OBJECT

private:
    static constexpr auto ACCENT_ = QColor(0, 120, 212);
    static constexpr auto MUTED_ = QColor(240, 240, 240);

    // A palette as the platforms build one: the accent where the style looks
    // for it, muted in an inactive window
    [[nodiscard]] static QPalette systemPalette_()
    {
        QPalette palette(Qt::lightGray);

        for (auto role : { QPalette::Accent, QPalette::Highlight }) {
            palette.setColor(QPalette::Active, role, ACCENT_);
            palette.setColor(QPalette::Inactive, role, MUTED_);
        }

        return palette;
    }

private slots:
    // As App does, before any widget is made
    void initTestCase() { qApp->setStyle(new Style); }

    // As painted, in the list's whole window, since its rows are drawn over a
    // panel that the window paints. Opened, recolored while it's open, then
    // closed and opened again
    void aDropDownListIsPaintedInItsWindowsColors()
    {
        QWidget window{};
        auto* combo = new QComboBox(&window);
        combo->addItems({ u"One"_s, u"Two"_s });
        window.show();

        auto recolor = [&](const QColor& color) {
            QPalette palette{};
            palette.setColor(QPalette::Base, color);
            window.setPalette(palette);
        };

        // The end of the second row, clear of its text and the current row's
        // wash
        auto painted = [&] {
            auto* list = combo->view();
            auto row = list->visualRect(list->model()->index(1, 0));
            auto end = QPoint(list->viewport()->width() - 2, row.top() + 1);
            auto image = list->window()->grab().toImage();
            return image.pixelColor(
                list->viewport()->mapTo(list->window(), end) *
                image.devicePixelRatio());
        };

        QColor dark(18, 1, 1);
        QColor light(230, 220, 198);

        recolor(dark);
        combo->showPopup();
        QCOMPARE(painted(), dark);
        recolor(light);
        QCOMPARE(painted(), light);
        combo->hidePopup();
        recolor(dark);
        combo->showPopup();
        QCOMPARE(painted(), dark);
        combo->hidePopup();
    }

    // Windows asks for the animation, in which a stand-in window shows the
    // list's shadow as black
    void aDropDownListOpensWithoutRolling()
    {
        QApplication::setEffectEnabled(Qt::UI_General, true);
        QApplication::setEffectEnabled(Qt::UI_AnimateCombo, true);
        QApplication::setStyle(new Style);

        QWidget window{};
        auto* combo = new QComboBox(&window);
        combo->addItems({ u"One"_s, u"Two"_s });
        window.show();
        combo->showPopup();

        for (const auto* widget : QApplication::topLevelWidgets()) {
            QVERIFY(!widget->inherits("QRollEffect"));
        }
    }

    // A dialog, a widget in it, and a menu, open while the window's accent
    // changes, then goes back to the application's. Their other colors stay the
    // application's throughout
    void dialogsAndMenusFollowTheirWindowsAccent()
    {
        QWidget window{};
        auto* dialog = new QDialog(&window);
        auto* button = new QPushButton(dialog);
        auto* menu = new QMenu(&window);

        window.show();
        dialog->show();
        menu->popup({ 0, 0 });

        for (const auto& accent :
             { QColor(139, 92, 246), QColor(247, 99, 12) }) {
            QPalette palette{};
            Accent::apply(palette, accent);
            window.setPalette(palette);

            for (const auto* widget : std::initializer_list<QWidget*>{ &window,
                                                                       dialog,
                                                                       button,
                                                                       menu }) {
                QCOMPARE(widget->palette().color(QPalette::Accent), accent);
                QCOMPARE(
                    widget->palette().color(QPalette::Highlight),
                    Accent::faded(accent));
                QCOMPARE(
                    widget->palette().color(QPalette::Text),
                    QGuiApplication::palette().color(QPalette::Text));
            }
        }

        window.setPalette(QPalette{});
        QCOMPARE(
            button->palette().color(QPalette::Accent),
            QGuiApplication::palette().color(QPalette::Accent));
    }

    void textOnAnAccentIsWhiteUntilTheAccentIsLight()
    {
        QCOMPARE(Accent::textOn(Qt::black), QColor(Qt::white));
        QCOMPARE(Accent::textOn(ACCENT_), QColor(Qt::white));
        QCOMPARE(Accent::textOn(QColor(255, 185, 0)), QColor(Qt::black));
        QCOMPARE(Accent::textOn(QColor(38, 255, 71)), QColor(Qt::black));
        QCOMPARE(Accent::textOn(Qt::white), QColor(Qt::black));
    }

    void fadingKeepsTheColorAndFadingTwiceIsFainter()
    {
        auto once = Accent::faded(ACCENT_);
        auto twice = Accent::faded(once);

        QCOMPARE(once.rgb(), ACCENT_.rgb());
        QVERIFY(once.alpha() < 255);
        QVERIFY(twice.alpha() < once.alpha());
        QVERIFY(twice.alpha() > 0);
    }

    void theAccentIsTheSameInAnInactiveWindow()
    {
        auto palette = systemPalette_();
        Style{}.polish(palette);

        for (auto group : { QPalette::Active, QPalette::Inactive }) {
            QCOMPARE(palette.color(group, QPalette::Accent), ACCENT_);
            QCOMPARE(palette.color(group, QPalette::Link), ACCENT_);
            QCOMPARE(
                palette.color(group, QPalette::Highlight),
                Accent::faded(ACCENT_));
        }
    }

    void selectedTextKeepsItsColor()
    {
        auto palette = systemPalette_();
        Style{}.polish(palette);

        for (auto group : { QPalette::Active, QPalette::Inactive }) {
            QCOMPARE(
                palette.color(group, QPalette::HighlightedText),
                palette.color(group, QPalette::Text));
        }
    }

    // As KDE's palettes for buttons and item views are
    void aPaletteWithoutAnAccentTakesTheApplications()
    {
        QPalette palette{};
        palette.setColor(QPalette::Highlight, QColor(255, 0, 0));
        Style{}.polish(palette);

        QCOMPARE(
            palette.color(QPalette::Accent),
            QGuiApplication::palette().color(QPalette::Accent));
    }

    void polishingTwiceKeepsTheAccent()
    {
        auto palette = systemPalette_();
        Style style{};
        style.polish(palette);
        style.polish(palette);

        QCOMPARE(palette.color(QPalette::Accent), ACCENT_);
        QCOMPARE(palette.color(QPalette::Highlight), Accent::faded(ACCENT_));
    }
};

QTEST_MAIN(AccentTest)

#include "AccentTest.moc"
