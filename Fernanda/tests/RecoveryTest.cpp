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

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QIODevice>
#include <QObject>
#include <QString>
#include <QTemporaryDir>
#include <QTest>
#include <Qt>
#include <QtGlobal>

#include <Coco/Path.h>

#include "core/files/PathKey.h"
#include "core/vault/Recovery.h"

using namespace Qt::StringLiterals;
using Fernanda::PathKey;
using Fernanda::Recovery;

// The recovery folder's own bookkeeping (core/vault/Recovery.h): one copy per
// file, where it goes, and when it goes away. When BufferStore uses it is
// BufferStoreTest's and BufferStoreTimedTest's.
//
// The files copied are only named, so none of them needs to exist.
//
// Qt Test runs every private slot as a test
class RecoveryTest : public QObject
{
    Q_OBJECT

private:
    struct Fixture_
    {
        QTemporaryDir folder{};
        Coco::Path root = Coco::Path(folder.path()) / "recovery";
        Recovery recovery{ root };
    };

    [[nodiscard]] static PathKey key_(const QString& relative)
    {
        return PathKey::of(Coco::Path(QDir::rootPath()) / relative);
    }

    [[nodiscard]] static QByteArray readFile_(const Coco::Path& path)
    {
        QFile file(path.toQString());
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray{};
    }

private slots:
    // The copy is at its file's full path, in a folder for this session
    void aCopySaysWhichFileItsOf()
    {
        Fixture_ f{};
        auto key = key_(u"Novel/ch1/a.txt"_s);
        QVERIFY(f.recovery.keep(key, "one"));

        auto path = f.recovery.release(key);

        QCOMPARE(readFile_(path), QByteArray("one"));
        QVERIFY(path.isUnder(f.root));
        QVERIFY(path.prettyQString().endsWith(
            u"/"_s + Recovery::pathInside(key).prettyQString()));
    }

    void aFullPathLosesOnlyItsRoot()
    {
#ifdef Q_OS_WIN
        QCOMPARE(
            Recovery::pathInside(PathKey::of(u"C:/Novel/a.md"_s))
                .prettyQString(),
            u"C/Novel/a.md"_s);
        QCOMPARE(
            Recovery::pathInside(PathKey::of(u"//server/share/a.md"_s))
                .prettyQString(),
            u"server/share/a.md"_s);
#else
        QCOMPARE(
            Recovery::pathInside(PathKey::of(u"/home/x: y/a.md"_s))
                .prettyQString(),
            u"home/x: y/a.md"_s);
#endif
    }

    void laterTextReplacesTheCopy()
    {
        Fixture_ f{};
        auto key = key_(u"Novel/a.txt"_s);

        QVERIFY(f.recovery.keep(key, "one"));
        QVERIFY(f.recovery.keep(key, "one two"));

        auto path = f.recovery.release(key);
        QCOMPARE(readFile_(path), QByteArray("one two"));
        QCOMPARE(
            QDir(path.parent().toQString()).entryList(QDir::Files).size(),
            1);
    }

    // A copy deleted from outside is made again, the same text or not
    void aCopyThatIsGoneIsMadeAgain()
    {
        Fixture_ f{};
        auto key = key_(u"Novel/a.txt"_s);
        QVERIFY(f.recovery.keep(key, "one"));
        QVERIFY(QDir(f.root.toQString()).removeRecursively());

        QVERIFY(f.recovery.keep(key, "one"));
        QCOMPARE(readFile_(f.recovery.release(key)), QByteArray("one"));
    }

    // The folders go with the last copy in them, so nothing is left behind
    void droppingTheLastCopyLeavesNothing()
    {
        Fixture_ f{};
        auto a = key_(u"Novel/ch1/a.txt"_s);
        auto b = key_(u"Novel/b.txt"_s);
        QVERIFY(f.recovery.keep(a, "a"));
        QVERIFY(f.recovery.keep(b, "b"));

        f.recovery.drop(a);
        QVERIFY(f.root.exists());

        f.recovery.drop(b);
        QVERIFY(!f.root.exists());

        // And nothing to drop is nothing to do
        f.recovery.drop(b);
    }

    // A released copy is left for good, and the file's next one goes elsewhere
    // under its own name
    void aReleasedCopyIsLeftAlone()
    {
        Fixture_ f{};
        auto key = key_(u"Novel/a.txt"_s);
        QVERIFY(f.recovery.keep(key, "one"));
        auto released = f.recovery.release(key);

        QVERIFY(f.recovery.keep(key, "two"));
        f.recovery.drop(key);
        QCOMPARE(readFile_(released), QByteArray("one"));

        QVERIFY(f.recovery.keep(key, "three"));
        auto next = f.recovery.release(key);
        QCOMPARE(next.nameQString(), u"a.txt"_s);
        QCOMPARE(readFile_(released), QByteArray("one"));
        QCOMPARE(readFile_(next), QByteArray("three"));
    }

    // A copy from an earlier session isn't written over either
    void anEarlierSessionsCopyIsLeftAlone()
    {
        Fixture_ f{};
        auto key = key_(u"Novel/a.txt"_s);
        QVERIFY(f.recovery.keep(key, "one"));

        Recovery next(f.root);
        QVERIFY(next.keep(key, "two"));

        QCOMPARE(readFile_(f.recovery.release(key)), QByteArray("one"));
        QCOMPARE(readFile_(next.release(key)), QByteArray("two"));
    }

    // The next session finds each copy, and which file it's of
    void leftoversNameTheirFiles()
    {
        Fixture_ f{};
        auto a = key_(u"Novel/ch1/a.txt"_s);
        auto hidden = key_(u".notes/b.txt"_s);
        QVERIFY(f.recovery.keep(a, "a"));
        QVERIFY(f.recovery.keep(hidden, "b"));

        Recovery next(f.root);
        auto leftovers = next.leftovers();
        QCOMPARE(leftovers.size(), 2);

        for (const auto& leftover : leftovers) {
            QVERIFY(leftover.key == a || leftover.key == hidden);
            QCOMPARE(
                readFile_(leftover.path),
                QByteArray(leftover.key == a ? "a" : "b"));
            QVERIFY(!leftover.folderName.isEmpty());

            next.remove(leftover.path);
        }

        QVERIFY(!f.root.exists());
        QVERIFY(next.leftovers().isEmpty());
    }

#ifdef Q_OS_WIN
    // A drive's file and a network share's are told apart
    void leftoversNameDrivesAndShares()
    {
        Fixture_ f{};
        auto on_drive = PathKey::of(u"D:/Novel/a.txt"_s);
        auto on_share = PathKey::of(u"//server/share/a.txt"_s);
        QVERIFY(f.recovery.keep(on_drive, "a"));
        QVERIFY(f.recovery.keep(on_share, "b"));

        for (const auto& leftover : Recovery(f.root).leftovers()) {
            auto expected =
                readFile_(leftover.path) == "a" ? on_drive : on_share;
            QCOMPARE(
                leftover.key.path().prettyQString(),
                expected.path().prettyQString());
        }
    }
#endif

    void aCopyFollowsARename()
    {
        Fixture_ f{};
        auto a = key_(u"Novel/a.txt"_s);
        auto b = key_(u"Novel/Drafts/b.txt"_s);
        QVERIFY(f.recovery.keep(a, "one"));

        f.recovery.rekey(a, b);

        QVERIFY(f.recovery.release(a).isEmpty());
        auto path = f.recovery.release(b);
        QCOMPARE(path.nameQString(), u"b.txt"_s);
        QCOMPARE(readFile_(path), QByteArray("one"));
    }

    // A folder that can't be written says so, and works once it can be
    void aRefusedCopyIsReported()
    {
        Fixture_ f{};
        QFile in_the_way(f.root.toQString());
        QVERIFY(in_the_way.open(QIODevice::WriteOnly));
        in_the_way.close();
        auto key = key_(u"Novel/a.txt"_s);

        QVERIFY(!f.recovery.keep(key, "one"));
        QVERIFY(f.recovery.release(key).isEmpty());

        QVERIFY(in_the_way.remove());
        QVERIFY(f.recovery.keep(key, "one"));
    }
};

QTEST_GUILESS_MAIN(RecoveryTest)

#include "RecoveryTest.moc"
