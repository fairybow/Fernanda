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
#include <QCoreApplication>
#include <QCursor>
#include <QEvent>
#include <QHoverEvent>
#include <QObject>
#include <QPointF>
#include <QSplitterHandle>
#include <QTest>
#include <QWidget>

#include "ui/Style.h"
#include "ui/UiConstants.h"
#include "ui/widgets/Splitter.h"

using Fernanda::Ui::Splitter;
using Fernanda::Ui::SPLITTER_LIT_WIDTH;

// The dividers between panes (ui/widgets/Splitter.h): when one lights up, and
// that doing so moves nothing. What's drawn is judged by the handle's mask,
// which is as wide as the line.
//
// Qt Test runs every private slot as a test
class SplitterTest : public QObject
{
    Q_OBJECT

private:
    static void hover_(QWidget* handle, QEvent::Type type)
    {
        QPointF inside(1, 1);
        QHoverEvent event(type, inside, handle->mapToGlobal(inside), inside);
        QCoreApplication::sendEvent(handle, &event);
    }

    [[nodiscard]] static int lineWidth_(const QWidget* handle)
    {
        return handle->mask().boundingRect().width();
    }

    // Two widgets side by side, shown
    static void fill_(Splitter& splitter)
    {
        splitter.addWidget(new QWidget);
        splitter.addWidget(new QWidget);
        splitter.setChildrenCollapsible(false);
        splitter.resize(400, 200);
        splitter.show();
        QVERIFY(QTest::qWaitForWindowExposed(&splitter));
    }

private slots:
    void initTestCase() { QApplication::setStyle(new Fernanda::Ui::Style); }

    void aDividerLightsUnderThePointerAndMovesNothing()
    {
        Splitter splitter(Qt::Horizontal);
        fill_(splitter);
        auto* handle = splitter.handle(1);
        auto sizes = splitter.sizes();
        QCOMPARE(lineWidth_(handle), 1);

        hover_(handle, QEvent::HoverEnter);
        QCOMPARE(lineWidth_(handle), SPLITTER_LIT_WIDTH);
        QCOMPARE(splitter.sizes(), sizes);

        hover_(handle, QEvent::HoverLeave);
        QCOMPARE(lineWidth_(handle), 1);
    }

    // A drag can carry the pointer off the divider, past where it can go
    void aDividerStaysLitWhileDragged()
    {
        Splitter splitter(Qt::Horizontal);
        fill_(splitter);
        auto* handle = splitter.handle(1);

        hover_(handle, QEvent::HoverEnter);
        QTest::mousePress(handle, Qt::LeftButton);
        hover_(handle, QEvent::HoverLeave);
        QCOMPARE(lineWidth_(handle), SPLITTER_LIT_WIDTH);

        // The window changing height sets Qt's own mask again
        splitter.resize(400, 300);
        QCOMPARE(lineWidth_(handle), SPLITTER_LIT_WIDTH);

        QTest::mouseRelease(handle, Qt::LeftButton);
        QCOMPARE(lineWidth_(handle), 1);
    }

    // As over a closed Drawer, whose height is fixed
    void aDividerThatCantMoveStaysUnlit()
    {
        Splitter splitter(Qt::Horizontal);
        fill_(splitter);
        auto* handle = splitter.handle(1);
        splitter.widget(1)->setFixedWidth(50);
        QCoreApplication::processEvents();

        hover_(handle, QEvent::HoverEnter);
        QCOMPARE(lineWidth_(handle), 1);
        QCOMPARE(handle->cursor().shape(), Qt::ArrowCursor);
        hover_(handle, QEvent::HoverLeave);

        splitter.widget(1)->setMinimumWidth(50);
        splitter.widget(1)->setMaximumWidth(QWIDGETSIZE_MAX);
        QCoreApplication::processEvents();

        hover_(handle, QEvent::HoverEnter);
        QCOMPARE(lineWidth_(handle), SPLITTER_LIT_WIDTH);
        QCOMPARE(handle->cursor().shape(), Qt::SplitHCursor);
    }
};

QTEST_MAIN(SplitterTest)

#include "SplitterTest.moc"
