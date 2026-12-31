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

#include <QAbstractScrollArea>
#include <QCoreApplication>
#include <QJsonObject>
#include <QObject>
#include <QPlainTextEdit>
#include <QScrollBar>
#include <QString>
#include <QTest>

#include "core/WorkspaceKeys.h"
#include "views/ScrollState.h"

using namespace Qt::StringLiterals;
using Fernanda::ScrollState;
namespace WorkspaceKeys = Fernanda::WorkspaceKeys;

// A view's saved scroll position (views/ScrollState.h), on a text editor long
// and wide enough to scroll both ways.
//
// Qt Test runs every private slot as a test
class ScrollStateTest : public QObject
{
    Q_OBJECT

private:
    // The editor stands in for a view's: the state is applied when a test says
    // so, where a view's showEvent would
    struct Fixture_
    {
        ScrollState scroll{};
        QPlainTextEdit area{};

        Fixture_()
        {
            area.setLineWrapMode(QPlainTextEdit::NoWrap);
            area.setPlainText((QString(300, u'x') + u'\n').repeated(300));
            area.resize(200, 200);
        }

        void show()
        {
            area.show();
            scroll.applyOnShow(&area);
            QCoreApplication::processEvents();
        }

        [[nodiscard]] QJsonObject written() const
        {
            QJsonObject state{};
            scroll.write(state, &area);
            return state;
        }
    };

    [[nodiscard]] static QJsonObject state_(int x, int y)
    {
        return {
            { WorkspaceKeys::VIEW_SCROLL_X, x },
            { WorkspaceKeys::VIEW_SCROLL_Y, y }
        };
    }

private slots:
    void aSavedPositionIsAppliedWhenShown()
    {
        Fixture_ f{};
        f.scroll.read(state_(30, 40));
        f.show();

        QCOMPARE(f.area.horizontalScrollBar()->value(), 30);
        QCOMPARE(f.area.verticalScrollBar()->value(), 40);
        QCOMPARE(f.written(), state_(30, 40));
    }

    // A tab restored but never looked at has no scroll range yet. Saving again
    // must not replace its place with 0
    void aPositionNotYetAppliedIsWrittenBack()
    {
        Fixture_ f{};
        f.scroll.read(state_(30, 40));

        QCOMPARE(f.written(), state_(30, 40));
    }

    void showingAgainLeavesTheReaderAlone()
    {
        Fixture_ f{};
        f.scroll.read(state_(30, 40));
        f.show();

        f.area.verticalScrollBar()->setValue(75);
        f.area.hide();
        f.show();

        QCOMPARE(f.area.verticalScrollBar()->value(), 75);
        QCOMPARE(f.written(), state_(30, 75));
    }

    void aPositionPastTheEndLandsAtTheEnd()
    {
        Fixture_ f{};
        f.scroll.read(state_(0, 100000));
        f.show();

        auto* bar = f.area.verticalScrollBar();
        QVERIFY(bar->maximum() > 0);
        QCOMPARE(bar->value(), bar->maximum());
    }

    void withNothingSavedTheViewStaysWhereItIs()
    {
        Fixture_ f{};
        f.show();
        f.area.verticalScrollBar()->setValue(20);

        f.scroll.read({});
        f.show();

        QCOMPARE(f.area.verticalScrollBar()->value(), 20);
    }
};

QTEST_MAIN(ScrollStateTest)

#include "ScrollStateTest.moc"
