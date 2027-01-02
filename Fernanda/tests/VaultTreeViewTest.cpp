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
#include <QByteArray>
#include <QCoreApplication>
#include <QCursor>
#include <QDir>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QFile>
#include <QFileInfo>
#include <QIODevice>
#include <QList>
#include <QLocale>
#include <QMimeData>
#include <QModelIndex>
#include <QObject>
#include <QPoint>
#include <QRect>
#include <QScrollBar>
#include <QSignalSpy>
#include <QString>
#include <QTemporaryDir>
#include <QTest>
#include <QWidget>

#include <Coco/Path.h>

#include "core/vault/BufferStore.h"
#include "core/vault/Vault.h"
#include "core/vault/VaultTreeModel.h"
#include "ui/UiConstants.h"
#include "ui/sidebar/VaultEntryDragMime.h"
#include "ui/sidebar/VaultTreeView.h"

using namespace Qt::StringLiterals;
using Fernanda::BufferStore;
using Fernanda::Vault;
using Fernanda::Ui::VaultTreeView;

// Dragging an entry in a vault's file tree (ui/sidebar/VaultTreeView.h): what
// each part of a row means, what's drawn there, and what the drop asks for.
//
// The drag is played by sending the view the events a real one would, since a
// real one runs a loop of its own until the mouse is let go. Nothing is wired
// to the view's signals, so nothing moves.
//
// The vault holds, in the order shown, Drafts (Part One, Epilogue, Prologue,
// Storm), Notes (a, b), and Aside, with Drafts open and Part One and Notes
// closed.
//
// Qt Test runs every private slot as a test
class VaultTreeViewTest : public QObject
{
    Q_OBJECT

private:
    // Where on a row a point is
    enum class At_
    {
        Top,
        Middle,
        Bottom,
    };

    // What a drag at one point did
    struct Seen_
    {
        bool accepted = false;
        QList<QRect> marks{}; // what's drawn over the rows, if anything
    };

    struct Fixture_
    {
        QTemporaryDir folder{};
        Coco::Path root{ folder.path() };
        QTemporaryDir rescueFolder{};
        BufferStore store{ Coco::Path(rescueFolder.path()),
                           Coco::Path(rescueFolder.path()) / "recovery",
                           nullptr };
        QTemporaryDir snapshotsFolder{};
        QTemporaryDir backupsFolder{};
        Vault* vault = nullptr;
        QWidget* window = nullptr;
        VaultTreeView* view = nullptr;

        // The orders are written before the vault reads them
        explicit Fixture_(const QByteArray& orders)
        {
            for (const auto& file : { u"Drafts/Part One/x.txt"_s,
                                      u"Drafts/Epilogue.txt"_s,
                                      u"Drafts/Prologue.txt"_s,
                                      u"Drafts/Storm.txt"_s,
                                      u"Notes/a.txt"_s,
                                      u"Notes/b.txt"_s,
                                      u"Aside.txt"_s }) {
                write(file, "text");
            }

            if (!orders.isEmpty()) {
                write(u".fernanda/order.json"_s, orders);
            }

            vault = new Vault(
                root,
                &store,
                Coco::Path(snapshotsFolder.path()),
                Coco::Path(backupsFolder.path()),
                nullptr);

            window = new QWidget;
            window->resize(300, 500);
            view = new VaultTreeView(vault->treeModel(), window);
            view->setHeaderHidden(true);
            view->resize(300, 500);
            window->show();
            view->expand(index(u"Drafts"_s));
        }

        Fixture_(const Fixture_&) = delete;
        Fixture_& operator=(const Fixture_&) = delete;

        ~Fixture_()
        {
            delete window;
            delete vault;
        }

        void write(const QString& relative, const QByteArray& data) const
        {
            QFileInfo info(folder.filePath(relative));
            QDir().mkpath(info.path());

            QFile file(info.filePath());
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write(data);
        }

        [[nodiscard]] Coco::Path absolute(const QString& relative) const
        {
            return root / Coco::Path(relative);
        }

        [[nodiscard]] QModelIndex index(const QString& relative) const
        {
            return vault->treeModel()->indexOf(absolute(relative));
        }

        [[nodiscard]] QRect rowRect(const QString& relative) const
        {
            return view->visualRect(index(relative));
        }

        [[nodiscard]] QPoint point(const QString& relative, At_ at) const
        {
            auto rect = rowRect(relative);
            auto y = at == At_::Top      ? rect.top() + 1
                     : at == At_::Bottom ? rect.bottom() - 1
                                         : rect.center().y();
            return { rect.left() + 20, y };
        }

        // Well under the last row
        [[nodiscard]] QPoint emptySpace() const { return { 100, 480 }; }

        // Drag an entry to a point, and see what the view makes of it. The
        // drag is left there
        Seen_ dragTo(const QString& source, const QPoint& to) const
        {
            auto* mime =
                Fernanda::Ui::toVaultEntryDragMime({ absolute(source) });

            QDragEnterEvent
                enter(to, Qt::MoveAction, mime, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(view->viewport(), &enter);

            QDragMoveEvent
                move(to, Qt::MoveAction, mime, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(view->viewport(), &move);

            delete mime;

            return { move.isAccepted(), marks() };
        }

        // What's drawn over the rows now
        [[nodiscard]] QList<QRect> marks() const
        {
            QList<QRect> drawn{};
            const auto children = view->viewport()->findChildren<QWidget*>(
                Qt::FindDirectChildrenOnly);

            for (auto* child : children) {
                if (child->isVisible()) {
                    drawn << child->geometry();
                }
            }

            return drawn;
        }

        // Shorter than its rows, and scrolled to the top. The scroll bar
        // counts in rows
        void makeScrollable() const
        {
            view->resize(300, rowRect(u"Drafts/Prologue.txt"_s).bottom());
            QCoreApplication::processEvents();
            QVERIFY(view->verticalScrollBar()->maximum() > 0);
        }

        // Scroll down by some rows, as the tree does when a drag nears its
        // edge. The pointer stays where it is, so no drag event is sent
        void scrollDown(int rows) const
        {
            view->verticalScrollBar()->setValue(rows);
        }

        void drop(const QString& source, const QPoint& to) const
        {
            dragTo(source, to);

            auto* mime =
                Fernanda::Ui::toVaultEntryDragMime({ absolute(source) });
            QDropEvent
                event(to, Qt::MoveAction, mime, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(view->viewport(), &event);
            delete mime;
        }
    };

    // Drafts in the order it would have by name, but as an order of its own
    static inline const QByteArray DRAFTS_ORDER_ = R"({ "Drafts":
        [ "Part One", "Epilogue.txt", "Prologue.txt", "Storm.txt" ] })";

private slots:
    void initTestCase()
    {
        QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates));
    }

    // What a drop asks for: "place", with the folder and the entry it goes
    // before, or "move", with the folder. Empty for a drop that's refused.
    // Paths are from the vault's root
    void aDropAsksFor_data()
    {
        QTest::addColumn<QByteArray>("orders");
        QTest::addColumn<QString>("source");
        QTest::addColumn<QString>("row"); // empty for under every row
        QTest::addColumn<At_>("at");
        QTest::addColumn<QString>("asks");
        QTest::addColumn<QString>("destDir");
        QTest::addColumn<QString>("before");

        QByteArray none{};
        auto storm = u"Drafts/Storm.txt"_s;
        auto prologue = u"Drafts/Prologue.txt"_s;
        auto epilogue = u"Drafts/Epilogue.txt"_s;
        auto part_one = u"Drafts/Part One"_s;
        auto drafts = u"Drafts"_s;
        auto notes = u"Notes"_s;
        auto aside = u"Aside.txt"_s;

        // Within its own folder, ordered or not
        QTest::newRow("above a file") << none << storm << epilogue << At_::Top
                                      << u"place"_s << drafts << epilogue;
        QTest::newRow("below a file")
            << none << storm << epilogue << At_::Bottom << u"place"_s << drafts
            << prologue;
        QTest::newRow("below the last file")
            << none << epilogue << storm << At_::Bottom << u"place"_s << drafts
            << u""_s;
        QTest::newRow("above a folder") << none << storm << part_one << At_::Top
                                        << u"place"_s << drafts << part_one;
        QTest::newRow("below a closed folder")
            << none << storm << part_one << At_::Bottom << u"place"_s << drafts
            << epilogue;
        QTest::newRow("below its own open folder")
            << none << storm << drafts << At_::Bottom << u"place"_s << drafts
            << part_one;
        QTest::newRow("a folder between top-level rows")
            << none << notes << drafts << At_::Top << u"place"_s << u""_s
            << drafts;
        QTest::newRow("under every row, at the top level")
            << none << drafts << u""_s << At_::Middle << u"place"_s << u""_s
            << u""_s;

        // Where it already is
        QTest::newRow("just above itself")
            << none << prologue << prologue << At_::Top << u""_s << u""_s
            << u""_s;
        QTest::newRow("just below itself")
            << none << prologue << prologue << At_::Bottom << u""_s << u""_s
            << u""_s;
        QTest::newRow("just below the one above")
            << none << prologue << epilogue << At_::Bottom << u""_s << u""_s
            << u""_s;
        QTest::newRow("onto its own folder")
            << none << prologue << drafts << At_::Middle << u""_s << u""_s
            << u""_s;
        QTest::newRow("the last one, under every row")
            << none << aside << u""_s << At_::Middle << u""_s << u""_s << u""_s;

        // Into a folder
        QTest::newRow("onto a folder")
            << none << storm << part_one << At_::Middle << u"move"_s << part_one
            << u""_s;
        QTest::newRow("onto an ordered folder")
            << DRAFTS_ORDER_ << aside << drafts << At_::Middle << u"move"_s
            << drafts << u""_s;

        // From another folder into one by name: the whole row is the folder
        QTest::newRow("onto a file in a folder by name")
            << none << aside << epilogue << At_::Top << u"move"_s << drafts
            << u""_s;
        QTest::newRow("at the edge of a folder in a folder by name")
            << none << aside << part_one << At_::Top << u"move"_s << part_one
            << u""_s;
        QTest::newRow("under every row, from a folder")
            << none << storm << u""_s << At_::Middle << u"move"_s << u""_s
            << u""_s;

        // And into one with an order
        QTest::newRow("between files in an ordered folder")
            << DRAFTS_ORDER_ << aside << prologue << At_::Top << u"place"_s
            << drafts << prologue;
        QTest::newRow("first in an ordered folder")
            << DRAFTS_ORDER_ << aside << drafts << At_::Bottom << u"place"_s
            << drafts << part_one;

        // A folder into itself
        QTest::newRow("a folder onto its own file")
            << none << drafts << epilogue << At_::Top << u""_s << u""_s
            << u""_s;
        QTest::newRow("a folder between its own files")
            << DRAFTS_ORDER_ << drafts << epilogue << At_::Top << u""_s << u""_s
            << u""_s;
    }

    void aDropAsksFor()
    {
        QFETCH(QByteArray, orders);
        QFETCH(QString, source);
        QFETCH(QString, row);
        QFETCH(At_, at);
        QFETCH(QString, asks);
        QFETCH(QString, destDir);
        QFETCH(QString, before);

        Fixture_ f(orders);
        QSignalSpy moves(f.view, &VaultTreeView::moveRequested);
        QSignalSpy places(f.view, &VaultTreeView::placeRequested);
        auto to = row.isEmpty() ? f.emptySpace() : f.point(row, at);

        auto seen = f.dragTo(source, to);
        QCOMPARE(seen.accepted, !asks.isEmpty());
        QCOMPARE(seen.marks.size(), asks.isEmpty() ? 0 : 1);

        f.drop(source, to);
        QCOMPARE(moves.size(), asks == u"move"_s ? 1 : 0);
        QCOMPARE(places.size(), asks == u"place"_s ? 1 : 0);

        if (asks.isEmpty()) {
            return;
        }

        auto args = asks == u"move"_s ? moves.first() : places.first();
        auto dest = destDir.isEmpty() ? f.root : f.absolute(destDir);
        QCOMPARE(args.at(0).value<Coco::Path>(), f.absolute(source));
        QCOMPARE(args.at(1).value<Coco::Path>(), dest);

        if (asks == u"place"_s) {
            QCOMPARE(
                args.at(2).value<Coco::Path>(),
                before.isEmpty() ? Coco::Path{} : f.absolute(before));
        }
    }

    // One line for one gap, whichever row's edge it's reached from. Under an
    // open folder it's below everything the folder shows
    void theLineIsWhereTheEntryWouldLand()
    {
        Fixture_ f({});
        auto storm = u"Drafts/Storm.txt"_s;

        auto below =
            f.dragTo(storm, f.point(u"Drafts/Part One"_s, At_::Bottom));
        auto above =
            f.dragTo(storm, f.point(u"Drafts/Epilogue.txt"_s, At_::Top));
        QCOMPARE(below.marks.size(), 1);
        QCOMPARE(below.marks, above.marks);

        auto epilogue = f.rowRect(u"Drafts/Epilogue.txt"_s);
        QCOMPARE(above.marks.first().center().y() + 1, epilogue.top());
        QCOMPARE(above.marks.first().left(), epilogue.left());

        f.view->expand(f.index(u"Notes"_s));
        auto last = f.dragTo(u"Drafts"_s, f.emptySpace());
        QCOMPARE(last.marks.size(), 1);
        QVERIFY(
            last.marks.first().bottom() >= f.rowRect(u"Aside.txt"_s).bottom());
        QCOMPARE(last.marks.first().left(), f.rowRect(u"Aside.txt"_s).left());
    }

    void nothingIsDrawnOnceTheDragEnds()
    {
        Fixture_ f({});
        f.drop(
            u"Drafts/Storm.txt"_s,
            f.point(u"Drafts/Epilogue.txt"_s, At_::Top));

        QVERIFY(f.marks().isEmpty());
    }

    // The line stays with the pointer, where the drop is, not with the rows
    void theLineFollowsAScrollUnderAStillPointer()
    {
        Fixture_ f({});
        f.makeScrollable();

        auto to = f.point(u"Drafts/Part One"_s, At_::Bottom);
        QCOMPARE(f.dragTo(u"Drafts/Storm.txt"_s, to).marks.size(), 1);

        f.scrollDown(1);
        auto scrolled = f.marks();
        QCOMPARE(scrolled.size(), 1);
        QCOMPARE(
            scrolled.first().center().y() + 1,
            f.rowRect(u"Drafts/Prologue.txt"_s).top());

        // A drag-move at the same point agrees
        QCOMPARE(f.dragTo(u"Drafts/Storm.txt"_s, to).marks, scrolled);
    }

    // Where the last drag-move was refused, a scroll draws nothing: the drop
    // stays refused until the pointer moves
    void aScrollAfterARefusedDragDrawsNothing()
    {
        Fixture_ f({});
        f.makeScrollable();

        auto to = f.point(u"Drafts/Part One"_s, At_::Bottom);
        auto refused = f.dragTo(u"Drafts/Epilogue.txt"_s, to);
        QVERIFY(!refused.accepted);

        f.scrollDown(2);
        QVERIFY(f.marks().isEmpty());
        QCOMPARE(f.dragTo(u"Drafts/Epilogue.txt"_s, to).marks.size(), 1);
    }

    // A pause over a folder's middle opens it. One at its edge, to aim beside
    // it, doesn't, even just after passing over the middle. Qt opens the
    // folder under the cursor, not under the last event, so the cursor is
    // moved too
    void aFolderOpensUnderADragOnlyFromItsMiddle()
    {
        Fixture_ f({});
        auto storm = u"Drafts/Storm.txt"_s;
        auto part_one = f.index(u"Drafts/Part One"_s);
        auto middle = f.point(u"Drafts/Part One"_s, At_::Middle);
        auto edge = f.point(u"Drafts/Part One"_s, At_::Bottom);

        QCursor::setPos(f.view->viewport()->mapToGlobal(edge));
        f.dragTo(storm, middle);
        f.dragTo(storm, edge);
        QTest::qWait(Fernanda::Ui::TREE_AUTO_EXPAND_MS + 300);
        QVERIFY(!f.view->isExpanded(part_one));

        QCursor::setPos(f.view->viewport()->mapToGlobal(middle));
        f.dragTo(storm, middle);
        QTRY_VERIFY(f.view->isExpanded(part_one));
    }
};

QTEST_MAIN(VaultTreeViewTest)

#include "VaultTreeViewTest.moc"
