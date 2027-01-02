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
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>
#include <QtGlobal>

#include <Coco/Path.h>

#include "core/files/Io.h"
#include "core/files/PathKey.h"
#include "core/vault/FolderOrders.h"
#include "core/vault/VaultTreeNode.h"

using namespace Qt::StringLiterals;

using Fernanda::FolderOrders;
using Fernanda::PathKey;
using Fernanda::VaultTreeEntry;

// The user's own order for a vault's folders (core/vault/FolderOrders.h): how
// it arranges a folder's entries, how it follows renames and moves, and its
// file.
//
// Nothing here but the file itself is on disk, since the orders never ask
// whether an entry is there
class FolderOrdersTest : public QObject
{
    Q_OBJECT

private:
    // The vault's root, or a path inside it. Absolute on every platform, with
    // a drive on Windows
    [[nodiscard]] static PathKey key_(const QString& relative)
    {
        Coco::Path root(QDir::rootPath() + u"Vault"_s);
        return PathKey::of(relative.isEmpty() ? root : root / relative);
    }

    [[nodiscard]] static QList<PathKey>
    keys_(const QString& folder, const QStringList& names)
    {
        QList<PathKey> keys{};

        for (const auto& name : names) {
            keys << PathKey::of(key_(folder).path() / name);
        }

        return keys;
    }

    // The names of a folder's entries as arranged. A name ending in "/" is a
    // folder's
    [[nodiscard]] static QStringList arranged_(
        const FolderOrders& orders,
        const PathKey& folder,
        const QStringList& namesByName)
    {
        QList<VaultTreeEntry> entries{};

        for (const auto& name : namesByName) {
            auto is_dir = name.endsWith(u'/');
            entries << VaultTreeEntry{ is_dir ? name.chopped(1) : name,
                                       is_dir };
        }

        QStringList names{};

        for (const auto& entry : orders.arranged(folder, entries)) {
            names << entry.name.toQString() + (entry.isDir ? u"/"_s : u""_s);
        }

        return names;
    }

    // Drafts, in the order Prologue, Storm, Epilogue
    [[nodiscard]] static FolderOrders draftsOrder_()
    {
        FolderOrders orders(key_(u""_s));
        orders.set(
            key_(u"Drafts"_s),
            keys_(
                u"Drafts"_s,
                { u"Prologue.txt"_s, u"Storm.txt"_s, u"Epilogue.txt"_s }));
        return orders;
    }

    static void writeFile_(const Coco::Path& path, const QByteArray& data)
    {
        QFile file(path.toQString());
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write(data), data.size());
    }

private slots:
    void aFolderWithNoOrderStaysByName()
    {
        auto orders = draftsOrder_();

        QVERIFY(orders.isCustom(key_(u"Drafts"_s)));
        QVERIFY(!orders.isCustom(key_(u"Notes"_s)));
        QVERIFY(!orders.isCustom(key_(u"Drafts/Part One"_s)));

        QCOMPARE(
            arranged_(orders, key_(u"Notes"_s), { u"b/"_s, u"a"_s, u"c"_s }),
            (QStringList{ u"b/"_s, u"a"_s, u"c"_s }));
    }

    void filesAndFoldersMix()
    {
        FolderOrders orders(key_(u""_s));
        orders.set(
            key_(u""_s),
            keys_(
                u""_s,
                { u"Prologue.txt"_s, u"Part One"_s, u"Epilogue.txt"_s }));

        QCOMPARE(
            arranged_(
                orders,
                key_(u""_s),
                { u"Part One/"_s, u"Epilogue.txt"_s, u"Prologue.txt"_s }),
            (QStringList{ u"Prologue.txt"_s,
                          u"Part One/"_s,
                          u"Epilogue.txt"_s }));
    }

    void entriesNotInTheOrderFollowByName()
    {
        QCOMPARE(
            arranged_(
                draftsOrder_(),
                key_(u"Drafts"_s),
                { u"Cut/"_s,
                  u"Aside.txt"_s,
                  u"Epilogue.txt"_s,
                  u"Prologue.txt"_s,
                  u"Storm.txt"_s,
                  u"Zebra.txt"_s }),
            (QStringList{ u"Prologue.txt"_s,
                          u"Storm.txt"_s,
                          u"Epilogue.txt"_s,
                          u"Cut/"_s,
                          u"Aside.txt"_s,
                          u"Zebra.txt"_s }));
    }

    // Storm gone, then back
    void aMissingEntryKeepsItsPlace()
    {
        auto orders = draftsOrder_();
        auto drafts = key_(u"Drafts"_s);

        QCOMPARE(
            arranged_(orders, drafts, { u"Epilogue.txt"_s, u"Prologue.txt"_s }),
            (QStringList{ u"Prologue.txt"_s, u"Epilogue.txt"_s }));

        QCOMPARE(
            arranged_(
                orders,
                drafts,
                { u"Epilogue.txt"_s, u"Prologue.txt"_s, u"Storm.txt"_s }),
            (QStringList{ u"Prologue.txt"_s,
                          u"Storm.txt"_s,
                          u"Epilogue.txt"_s }));
    }

    // Names match as the platform's file systems match them
    void letterCaseFollowsThePlatform()
    {
        auto arranged = arranged_(
            draftsOrder_(),
            key_(u"Drafts"_s),
            { u"Epilogue.txt"_s, u"Prologue.txt"_s, u"STORM.txt"_s });

#if defined(Q_OS_WIN) || defined(Q_OS_MACOS)
        QCOMPARE(arranged.indexOf(u"STORM.txt"_s), 1);
#else
        QCOMPARE(arranged.indexOf(u"STORM.txt"_s), 2);
#endif
    }

    void clearAndAnEmptyOrderSortByNameAgain()
    {
        auto drafts = key_(u"Drafts"_s);
        auto part_one = key_(u"Drafts/Part One"_s);

        auto cleared = draftsOrder_();
        cleared.set(part_one, keys_(u"Drafts/Part One"_s, { u"b.txt"_s }));
        QVERIFY(cleared.clear(drafts));
        QVERIFY(!cleared.clear(drafts));
        QVERIFY(!cleared.isCustom(drafts));
        QVERIFY(cleared.isCustom(part_one));

        auto emptied = draftsOrder_();
        emptied.set(drafts, {});
        QVERIFY(!emptied.isCustom(drafts));
    }

    void aRenamedEntryKeepsItsPlace()
    {
        auto orders = draftsOrder_();

        QVERIFY(orders.applyRelocation(
            key_(u"Drafts/Storm.txt"_s),
            key_(u"Drafts/Tempest.txt"_s)));

        QCOMPARE(
            arranged_(
                orders,
                key_(u"Drafts"_s),
                { u"Epilogue.txt"_s, u"Prologue.txt"_s, u"Tempest.txt"_s }),
            (QStringList{ u"Prologue.txt"_s,
                          u"Tempest.txt"_s,
                          u"Epilogue.txt"_s }));
    }

    // Epilogue's file is gone, but its name is still in the order, last.
    // Prologue, given that name, keeps its own place, first
    void aRenameToAMissingEntrysNameKeepsItsOwnPlace()
    {
        auto orders = draftsOrder_();

        QVERIFY(orders.applyRelocation(
            key_(u"Drafts/Prologue.txt"_s),
            key_(u"Drafts/Epilogue.txt"_s)));

        QCOMPARE(
            arranged_(
                orders,
                key_(u"Drafts"_s),
                { u"Epilogue.txt"_s, u"Storm.txt"_s }),
            (QStringList{ u"Epilogue.txt"_s, u"Storm.txt"_s }));
    }

    // Storm moved out and back goes last
    void aMovedEntryLeavesItsPlace()
    {
        auto orders = draftsOrder_();

        QVERIFY(orders.applyRelocation(
            key_(u"Drafts/Storm.txt"_s),
            key_(u"Cut/Storm.txt"_s)));
        QVERIFY(!orders.isCustom(key_(u"Cut"_s)));
        QVERIFY(orders.applyRelocation(
            key_(u"Cut/Storm.txt"_s),
            key_(u"Drafts/Storm.txt"_s)));

        QCOMPARE(
            arranged_(
                orders,
                key_(u"Drafts"_s),
                { u"Epilogue.txt"_s, u"Prologue.txt"_s, u"Storm.txt"_s }),
            (QStringList{ u"Prologue.txt"_s,
                          u"Epilogue.txt"_s,
                          u"Storm.txt"_s }));
    }

    // Two files made one after the other, the second then given a name that
    // sorts before the first's
    void aNewEntryGoesLastAndStaysThereWhenRenamed()
    {
        auto orders = draftsOrder_();

        QVERIFY(orders.applyAddition(key_(u"Drafts/Tempest.txt"_s)));
        QVERIFY(orders.applyAddition(key_(u"Drafts/Untitled.txt"_s)));
        QVERIFY(orders.applyRelocation(
            key_(u"Drafts/Untitled.txt"_s),
            key_(u"Drafts/Aftermath.txt"_s)));

        QCOMPARE(
            arranged_(
                orders,
                key_(u"Drafts"_s),
                { u"Aftermath.txt"_s,
                  u"Epilogue.txt"_s,
                  u"Prologue.txt"_s,
                  u"Storm.txt"_s,
                  u"Tempest.txt"_s }),
            (QStringList{ u"Prologue.txt"_s,
                          u"Storm.txt"_s,
                          u"Epilogue.txt"_s,
                          u"Tempest.txt"_s,
                          u"Aftermath.txt"_s }));
    }

    void aNewEntryInAFolderByNameChangesNothing()
    {
        auto orders = draftsOrder_();

        QVERIFY(!orders.applyAddition(key_(u"Notes/a.txt"_s)));
        QVERIFY(!orders.isCustom(key_(u"Notes"_s)));
    }

    // Prologue is gone, and its name is still in the order, first
    void aNewEntryDoesNotTakeAMissingOnesPlaceOrOrder()
    {
        auto orders = draftsOrder_();

        QVERIFY(orders.applyAddition(key_(u"Drafts/Prologue.txt"_s)));
        QCOMPARE(
            arranged_(
                orders,
                key_(u"Drafts"_s),
                { u"Epilogue.txt"_s, u"Prologue.txt"_s, u"Storm.txt"_s }),
            (QStringList{ u"Storm.txt"_s,
                          u"Epilogue.txt"_s,
                          u"Prologue.txt"_s }));

        QVERIFY(orders.applyAddition(key_(u"Drafts"_s)));
        QVERIFY(!orders.isCustom(key_(u"Drafts"_s)));
    }

    // What's shown but not in the order is added as it's shown, and what's in
    // it keeps its place, there or not
    void addShownKeepsWhatIsShown()
    {
        auto orders = draftsOrder_();
        auto drafts = key_(u"Drafts"_s);

        QList<VaultTreeEntry> shown{
            { u"Prologue.txt"_s, false },
            { u"Epilogue.txt"_s, false },
            { u"Aside.txt"_s,    false },
        };

        QVERIFY(orders.addShown(drafts, shown));
        QVERIFY(!orders.addShown(drafts, shown));
        QVERIFY(!orders.addShown(key_(u"Notes"_s), shown));
        QVERIFY(orders.applyAddition(key_(u"Drafts/A new one.txt"_s)));

        QCOMPARE(
            arranged_(
                orders,
                drafts,
                { u"A new one.txt"_s,
                  u"Aside.txt"_s,
                  u"Epilogue.txt"_s,
                  u"Prologue.txt"_s,
                  u"Storm.txt"_s }),
            (QStringList{ u"Prologue.txt"_s,
                          u"Storm.txt"_s,
                          u"Epilogue.txt"_s,
                          u"Aside.txt"_s,
                          u"A new one.txt"_s }));
    }

    void anOrderWhoseLastEntryMovesAwayIsNoOrder()
    {
        FolderOrders orders(key_(u""_s));
        orders.set(key_(u"Drafts"_s), keys_(u"Drafts"_s, { u"a.txt"_s }));

        QVERIFY(
            orders.applyRelocation(key_(u"Drafts/a.txt"_s), key_(u"a.txt"_s)));
        QVERIFY(!orders.isCustom(key_(u"Drafts"_s)));
    }

    // Its own order and its subfolders' orders go with it, renamed or moved,
    // and a folder whose name only starts the same is left alone
    void aRelocatedFolderKeepsItsOrders()
    {
        auto orders = draftsOrder_();
        orders.set(
            key_(u"Drafts/Part One"_s),
            keys_(u"Drafts/Part One"_s, { u"b.txt"_s, u"a.txt"_s }));
        orders.set(
            key_(u"Drafts 2"_s),
            keys_(u"Drafts 2"_s, { u"b.txt"_s, u"a.txt"_s }));

        QVERIFY(orders.applyRelocation(key_(u"Drafts"_s), key_(u"Old/Book"_s)));

        QVERIFY(!orders.isCustom(key_(u"Drafts"_s)));
        QVERIFY(!orders.isCustom(key_(u"Drafts/Part One"_s)));
        QVERIFY(orders.isCustom(key_(u"Drafts 2"_s)));

        QCOMPARE(
            arranged_(
                orders,
                key_(u"Old/Book"_s),
                { u"Epilogue.txt"_s, u"Prologue.txt"_s, u"Storm.txt"_s }),
            (QStringList{ u"Prologue.txt"_s,
                          u"Storm.txt"_s,
                          u"Epilogue.txt"_s }));
        QCOMPARE(
            arranged_(
                orders,
                key_(u"Old/Book/Part One"_s),
                { u"a.txt"_s, u"b.txt"_s }),
            (QStringList{ u"b.txt"_s, u"a.txt"_s }));
    }

    // An order left by a folder that's gone isn't taken up by one that's
    // renamed to its name
    void aRelocatedFolderDoesNotTakeAMissingOnesOrder()
    {
        auto orders = draftsOrder_();

        QVERIFY(orders.applyRelocation(key_(u"Notes"_s), key_(u"Drafts"_s)));
        QVERIFY(!orders.isCustom(key_(u"Drafts"_s)));
    }

    // Another open vault can move an entry out of this one
    void aFolderMovedOutOfTheVaultIsForgotten()
    {
        auto orders = draftsOrder_();
        auto outside =
            PathKey::of(Coco::Path(QDir::rootPath() + u"Elsewhere/Drafts"_s));

        QVERIFY(orders.applyRelocation(key_(u"Drafts"_s), outside));
        QVERIFY(!orders.isCustom(key_(u"Drafts"_s)));
        QVERIFY(!orders.isCustom(outside));
    }

    void renamingAnEntryNotInTheOrderChangesNothing()
    {
        auto orders = draftsOrder_();

        QVERIFY(!orders.applyRelocation(
            key_(u"Drafts/Aside.txt"_s),
            key_(u"Drafts/Other.txt"_s)));
        QVERIFY(!orders.applyRelocation(
            key_(u"Notes/a.txt"_s),
            key_(u"Notes/b.txt"_s)));
    }

    // The new spelling is what's written, on a platform that ignores case too
    void aChangeOfLetterCaseIsWritten()
    {
        QTemporaryDir folder{};
        Coco::Path path(folder.filePath(u"order.json"_s));

        auto orders = draftsOrder_();
        QVERIFY(orders.applyRelocation(
            key_(u"Drafts/Storm.txt"_s),
            key_(u"Drafts/STORM.txt"_s)));
        QVERIFY(orders.applyRelocation(key_(u"Drafts"_s), key_(u"DRAFTS"_s)));
        QVERIFY(orders.write(path, Fernanda::Io::CreateDirs::No));

        auto written = Fernanda::Io::tryRead(path);
        QVERIFY(written.has_value());
        QVERIFY(written->contains("\"DRAFTS\""));
        QVERIFY(written->contains("\"STORM.txt\""));
        QVERIFY(!written->contains("\"Drafts\""));
        QVERIFY(!written->contains("\"Storm.txt\""));
    }

    void moveRootKeepsEveryOrder()
    {
        auto orders = draftsOrder_();
        Coco::Path new_root(QDir::rootPath() + u"Moved/Vault"_s);

        orders.moveRoot(PathKey::of(new_root));

        QVERIFY(!orders.isCustom(key_(u"Drafts"_s)));
        QCOMPARE(
            arranged_(
                orders,
                PathKey::of(new_root / u"Drafts"_s),
                { u"Epilogue.txt"_s, u"Prologue.txt"_s, u"Storm.txt"_s }),
            (QStringList{ u"Prologue.txt"_s,
                          u"Storm.txt"_s,
                          u"Epilogue.txt"_s }));
    }

    void writeThenReadRoundTrips()
    {
        QTemporaryDir folder{};
        Coco::Path path(folder.filePath(u"order.json"_s));

        auto cafe = u"Caf\u00E9.txt"_s;
        auto orders = draftsOrder_();
        orders.set(key_(u""_s), keys_(u""_s, { u"Notes"_s, u"Drafts"_s }));
        orders.set(
            key_(u"Drafts/Part One"_s),
            keys_(u"Drafts/Part One"_s, { cafe, u"a.txt"_s }));
        QVERIFY(orders.write(path, Fernanda::Io::CreateDirs::No));

        FolderOrders read(key_(u""_s));
        QVERIFY(read.read(path));
        QCOMPARE(
            arranged_(read, key_(u""_s), { u"Drafts/"_s, u"Notes/"_s }),
            (QStringList{ u"Notes/"_s, u"Drafts/"_s }));
        QCOMPARE(
            arranged_(
                read,
                key_(u"Drafts"_s),
                { u"Epilogue.txt"_s, u"Prologue.txt"_s, u"Storm.txt"_s }),
            (QStringList{ u"Prologue.txt"_s,
                          u"Storm.txt"_s,
                          u"Epilogue.txt"_s }));
        QCOMPARE(
            arranged_(read, key_(u"Drafts/Part One"_s), { u"a.txt"_s, cafe }),
            (QStringList{ cafe, u"a.txt"_s }));
    }

    void aMissingOrEmptyFileReadsAsNoOrders()
    {
        QTemporaryDir folder{};
        Coco::Path path(folder.filePath(u"order.json"_s));

        auto missing = draftsOrder_();
        QVERIFY(missing.read(path));
        QVERIFY(!missing.isCustom(key_(u"Drafts"_s)));

        writeFile_(path, "");
        auto empty = draftsOrder_();
        QVERIFY(empty.read(path));
        QVERIFY(!empty.isCustom(key_(u"Drafts"_s)));
    }

    // A folder in the file's place is there but can't be opened, as a file
    // another program has locked can't be
    void aFileThatCannotBeOpenedLeavesTheOrders()
    {
        QTemporaryDir folder{};
        Coco::Path path(folder.path());

        auto orders = draftsOrder_();
        QVERIFY(!orders.read(path));
        QVERIFY(orders == draftsOrder_());
    }

    // As a merge can leave it. The first place counts, entries not in the
    // order still come after, and a rename doesn't bring the second place back
    void aNameThereTwiceKeepsItsFirstPlace()
    {
        QTemporaryDir folder{};
        Coco::Path path(folder.filePath(u"order.json"_s));
        writeFile_(
            path,
            R"({ "Drafts": [ "Storm.txt", "Epilogue.txt", "Storm.txt" ] })");

        FolderOrders orders(key_(u""_s));
        QVERIFY(orders.read(path));
        QCOMPARE(
            arranged_(
                orders,
                key_(u"Drafts"_s),
                { u"Aside.txt"_s, u"Epilogue.txt"_s, u"Storm.txt"_s }),
            (QStringList{ u"Storm.txt"_s, u"Epilogue.txt"_s, u"Aside.txt"_s }));

        QVERIFY(orders.applyRelocation(
            key_(u"Drafts/Storm.txt"_s),
            key_(u"Drafts/Tempest.txt"_s)));
        QCOMPARE(
            arranged_(
                orders,
                key_(u"Drafts"_s),
                { u"Epilogue.txt"_s, u"Storm.txt"_s, u"Tempest.txt"_s }),
            (QStringList{ u"Tempest.txt"_s,
                          u"Epilogue.txt"_s,
                          u"Storm.txt"_s }));
    }

    void aDamagedFileIsRefused_data()
    {
        QTest::addColumn<QByteArray>("data");

        QTest::newRow("conflict marks")
            << QByteArray("<<<<<<< HEAD\n{}\n=======\n{}\n>>>>>>> other\n");
        QTest::newRow("cut short") << QByteArray(R"({ "Drafts": [ "a.txt")");
        QTest::newRow("not an object") << QByteArray(R"([ "a.txt" ])");
        QTest::newRow("a folder without a list")
            << QByteArray(R"({ "Drafts": "a.txt" })");
        QTest::newRow("a name that isn't text")
            << QByteArray(R"({ "Drafts": [ 1 ] })");
        QTest::newRow("a name that's a path")
            << QByteArray(R"({ "Drafts": [ "a/b.txt" ] })");
        QTest::newRow("a name that leaves the folder")
            << QByteArray(R"({ "Drafts": [ "../a.txt" ] })");
        QTest::newRow("a folder outside the vault")
            << QByteArray(R"({ "../Other": [ "a.txt" ] })");
    }

    void aDamagedFileIsRefused()
    {
        QFETCH(QByteArray, data);

        QTemporaryDir folder{};
        Coco::Path path(folder.filePath(u"order.json"_s));
        writeFile_(path, data);

        auto orders = draftsOrder_();
        QVERIFY(!orders.read(path));
        QVERIFY(!orders.isCustom(key_(u"Drafts"_s)));
    }
};

QTEST_GUILESS_MAIN(FolderOrdersTest)

#include "FolderOrdersTest.moc"
