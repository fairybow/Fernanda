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

#include <QAbstractItemView>
#include <QApplication>
#include <QCoreApplication>
#include <QEvent>
#include <QObject>
#include <QRect>
#include <QScreen>
#include <QScrollBar>
#include <QString>
#include <QTest>
#include <QWidget>
#include <QWindow>

#include "ui/Style.h"
#include "ui/UiConstants.h"
#include "ui/widgets/ComboBox.h"

using namespace Qt::StringLiterals;
using Fernanda::Ui::COMBO_POPUP_MAX_ROWS;
using Fernanda::Ui::ComboBox;
using Fernanda::Ui::Style;

// How long a drop-down list is and where it opens (ui/widgets/ComboBox.h), in
// Fernanda's style, which the list's look and Qt's handling of it depend on.
//
// Qt Test runs every private slot as a test
class ComboBoxTest : public QObject
{
    Q_OBJECT

private:
    // A box of numbered items in a window of its own, halfway down the screen
    struct Fixture_
    {
        QWidget window{};
        ComboBox* box = new ComboBox(&window);

        explicit Fixture_(int count)
        {
            for (auto i = 0; i < count; ++i) {
                box->addItem(u"Item %1"_s.arg(i));
            }

            window.resize(300, 60);
            placeAt(window.screen()->availableGeometry().center().y());
            window.show();
        }

        void placeAt(int y) { window.move(100, y); }

        QRect popup() const { return box->view()->window()->geometry(); }

        void openAt(int index)
        {
            box->setCurrentIndex(index);
            box->showPopup();
        }

        QRect selectedRow() const
        {
            return box->view()->visualRect(box->view()->currentIndex());
        }

        // How far the selected row's middle is below the box's
        int rowOffset() const
        {
            return box->view()
                       ->viewport()
                       ->mapToGlobal(selectedRow().center())
                       .y() -
                   box->mapToGlobal(box->rect().center()).y();
        }

        // Whether the selected row can be seen whole, top to bottom
        bool selectedRowIsInView() const
        {
            auto row = selectedRow();
            return row.top() >= 0 &&
                   row.bottom() < box->view()->viewport()->height();
        }

        bool scrolls() const
        {
            return box->view()->verticalScrollBar()->isVisible();
        }
    };

    // Counts a list's moves and resizes once it's on the screen, each of which
    // the user could see
    class JumpCounter_ : public QObject
    {
    public:
        explicit JumpCounter_(QWidget* popup)
            : popup_(popup)
        {
            popup->installEventFilter(this);
        }

        int jumps() const { return jumps_; }

    protected:
        bool eventFilter(QObject* watched, QEvent* event) override
        {
            auto* window = popup_->windowHandle();

            if (window && window->isVisible() &&
                (event->type() == QEvent::Move ||
                 event->type() == QEvent::Resize)) {
                ++jumps_;
            }

            return QObject::eventFilter(watched, event);
        }

    private:
        QWidget* popup_;
        int jumps_ = 0;
    };

private slots:
    void initTestCase() { QApplication::setStyle(new Style); }

    void aLongListIsCutShortAndScrolls()
    {
        Fixture_ fixture(100);
        fixture.openAt(0);

        QCOMPARE(
            fixture.box->view()->viewport()->height(),
            COMBO_POPUP_MAX_ROWS * fixture.selectedRow().height());
        QVERIFY(fixture.scrolls());
    }

    void aListThatFitsShowsEveryItem()
    {
        Fixture_ fixture(COMBO_POPUP_MAX_ROWS);
        fixture.openAt(0);

        QCOMPARE(
            fixture.box->view()->viewport()->height(),
            COMBO_POPUP_MAX_ROWS * fixture.selectedRow().height());
        QVERIFY(!fixture.scrolls());
    }

    void theListOpensWithTheSelectedRowOverTheBox()
    {
        for (auto count : { 3, 100 }) {
            Fixture_ fixture(count);

            for (auto index : { 0, 1, count / 2, count - 1 }) {
                fixture.openAt(index);
                QCOMPARE(fixture.rowOffset(), 0);
                fixture.box->hidePopup();
            }
        }
    }

    // The first time it opens and after, wherever it was before
    void theListIsInPlaceBeforeItsShown()
    {
        for (auto count : { 3, 100 }) {
            Fixture_ fixture(count);
            JumpCounter_ counter(fixture.box->view()->window());

            for (auto index : { count / 2, count - 1, 0, 1 }) {
                fixture.openAt(index);
                QCoreApplication::processEvents();
                QCOMPARE(counter.jumps(), 0);
                QCOMPARE(fixture.rowOffset(), 0);
                fixture.box->hidePopup();
            }
        }
    }

    // Rather than scrolling the first items away to center the selected one
    void aRowNearTheStartLeavesTheFirstItemInView()
    {
        Fixture_ fixture(100);

        for (auto index : { 1, 2, 3, COMBO_POPUP_MAX_ROWS / 2 }) {
            fixture.openAt(index);
            QCOMPARE(fixture.box->view()->verticalScrollBar()->value(), 0);
            fixture.box->hidePopup();
        }
    }

    void theListStaysOnTheScreen()
    {
        Fixture_ fixture(100);
        auto available = fixture.window.screen()->availableGeometry();

        for (auto y : { available.top(), available.bottom() - 60 }) {
            fixture.placeAt(y);

            for (auto index : { 0, 50, 99 }) {
                fixture.openAt(index);

                QVERIFY(available.contains(fixture.popup()));
                QVERIFY(fixture.selectedRowIsInView());
                fixture.box->hidePopup();
            }
        }
    }

    // Nor off its sides, with a list wider than its box
    void aWideListStaysOnTheScreen()
    {
        Fixture_ fixture(100);
        fixture.box->addItem(u"An item far wider than its box"_s.repeated(4));
        fixture.box->resize(80, fixture.box->height());
        auto available = fixture.window.screen()->availableGeometry();

        for (auto x : { available.left() - 20, available.right() - 100 }) {
            fixture.window.move(x, fixture.window.y());
            fixture.openAt(50);
            QVERIFY(available.contains(fixture.popup()));
            fixture.box->hidePopup();
        }
    }

    // As at a very high magnification, where a screen has room for only a few
    // rows
    void aListTooTallForTheScreenShrinksToFit()
    {
        Fixture_ fixture(100);
        auto available = fixture.window.screen()->availableGeometry();

        auto font = fixture.box->font();
        font.setPixelSize(available.height() / 6);
        fixture.box->setFont(font);

        for (auto index : { 0, 1, 50, 98, 99 }) {
            fixture.openAt(index);
            QVERIFY(available.contains(fixture.popup()));
            QVERIFY(fixture.scrolls());
            QVERIFY(fixture.selectedRowIsInView());
            fixture.box->hidePopup();
        }
    }
};

QTEST_MAIN(ComboBoxTest)

#include "ComboBoxTest.moc"
