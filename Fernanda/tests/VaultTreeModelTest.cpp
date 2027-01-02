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

#include <QAbstractItemModelTester>
#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QIODevice>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QModelIndex>
#include <QObject>
#include <QPersistentModelIndex>
#include <QSignalSpy>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>
#include <QVariant>

#include <Coco/Path.h>

#include "core/files/PathKey.h"
#include "core/vault/BufferStore.h"
#include "core/vault/Vault.h"
#include "core/vault/VaultTreeModel.h"

using namespace Qt::StringLiterals;
using Fernanda::BufferStore;
using Fernanda::PathKey;
using Fernanda::Vault;
using Fernanda::VaultTreeModel;

// The file tree every view of a vault shares (core/vault/VaultTreeModel.h):
// what it lists and in what order, how it follows the vault's own file
// operations, and how it follows changes made by other programs.
//
// Each test gets its own vault in a temporary folder, and reaches the model
// through it, as the app does. Most also run with Qt's model tester attached:
// it watches every signal the model sends and fails the test if a row is
// announced that isn't there, or changes without being announced. The tester
// reads the whole tree when attached, which lists every folder, so the tests
// about folders nobody has opened run without it.
//
// The last section waits on the file watcher, so it takes real time. See
// BufferStoreTimedTest.cpp for how those waits are written.
//
// Qt Test runs every private slot as a test
class VaultTreeModelTest : public QObject
{
    Q_OBJECT

private:
    // Longer than the model's wait before it handles folder changes, with
    // room for the watcher to report them
    static constexpr int SETTLE_MS_ = 700;

    // A folder of files, then a vault on it. Files are written by the make
    // functions before the vault exists; ones a test adds later are "outside"
    // changes as far as the vault can tell.
    //
    // The vault is made by start(), after the first files, and is destroyed
    // before the store it's lent, and that before the folder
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
        VaultTreeModel* model = nullptr;
        QAbstractItemModelTester* tester = nullptr;

        Fixture_() = default;
        Fixture_(const Fixture_&) = delete;
        Fixture_& operator=(const Fixture_&) = delete;

        ~Fixture_()
        {
            delete tester;
            delete vault;
        }

        void start()
        {
            startWithoutTester();
            tester = new QAbstractItemModelTester(
                model,
                QAbstractItemModelTester::FailureReportingMode::QtTest);
        }

        // Leaves every folder but the root unlisted
        void startWithoutTester()
        {
            vault = new Vault(
                root,
                &store,
                Coco::Path(snapshotsFolder.path()),
                Coco::Path(backupsFolder.path()),
                nullptr);
            model = vault->treeModel();
        }

        [[nodiscard]] Coco::Path absolute(const QString& relative) const
        {
            return root / Coco::Path(relative);
        }

        // An empty path is the vault's root
        [[nodiscard]] PathKey key(const QString& relative = {}) const
        {
            return PathKey::of(absolute(relative));
        }

        void makeFolder(const QString& relative) const
        {
            QDir(folder.path()).mkpath(relative);
        }

        // Creates the folders above the file too
        void makeFile(const QString& relative) const
        {
            QFileInfo info(folder.filePath(relative));
            QDir().mkpath(info.path());

            QFile file(info.filePath());
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write("text");
        }

        // The rows under a folder, as the tree shows them, top to bottom.
        // Lists the folder first if nothing has yet. An empty path is the
        // vault's root
        [[nodiscard]] QStringList rows(const QString& relative = {}) const
        {
            auto parent = relative.isEmpty()
                              ? QModelIndex{}
                              : model->indexOf(absolute(relative));

            if (model->canFetchMore(parent)) {
                model->fetchMore(parent);
            }

            QStringList shown{};

            for (auto row = 0; row < model->rowCount(parent); ++row) {
                shown << model->index(row, 0, parent).data().toString();
            }

            return shown;
        }

        [[nodiscard]] QModelIndex index(const QString& relative) const
        {
            return model->indexOf(absolute(relative));
        }

        // The vault's file of folder orders, as another program would write
        // it
        void writeOrders(const QByteArray& json) const
        {
            QDir(folder.path()).mkpath(u".fernanda"_s);

            QFile file(folder.filePath(u".fernanda/order.json"_s));
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write(json);
        }

        [[nodiscard]] QByteArray readOrders() const
        {
            QFile file(folder.filePath(u".fernanda/order.json"_s));

            return file.open(QIODevice::ReadOnly) ? file.readAll()
                                                  : QByteArray{};
        }

        // The names of a folder's order as the file has them
        [[nodiscard]] QStringList
        writtenOrder(const QString& orderedFolder) const
        {
            return QJsonDocument::fromJson(readOrders())
                .object()
                .value(orderedFolder)
                .toVariant()
                .toStringList();
        }

        // Drafts, holding Storm, Prologue, and Epilogue, ordered Prologue,
        // Storm, Epilogue. For before start()
        void makeOrderedDrafts() const
        {
            makeFile(u"Drafts/Storm.txt"_s);
            makeFile(u"Drafts/Prologue.txt"_s);
            makeFile(u"Drafts/Epilogue.txt"_s);
            writeOrders(
                R"({ "Drafts": [ "Prologue.txt", "Storm.txt", "Epilogue.txt" ] })");
        }
    };

    // Lists a folder of some other vault's tree, if nothing has yet
    static void fetch_(VaultTreeModel* model, const QModelIndex& parent)
    {
        if (model->canFetchMore(parent)) {
            model->fetchMore(parent);
        }
    }

    // The rows under a folder of some other vault's tree, as rows() gives
    // them for the fixture's. Lists the folder first if nothing has yet
    [[nodiscard]] static QStringList
    rowsOf_(VaultTreeModel* model, const QModelIndex& parent)
    {
        fetch_(model, parent);

        QStringList shown{};

        for (auto row = 0; row < model->rowCount(parent); ++row) {
            shown << model->index(row, 0, parent).data().toString();
        }

        return shown;
    }

private slots:
    // The model sorts by the default locale's rules. Under the "C" locale,
    // which a build server may run with, Qt compares names as plain strings
    // and a number inside a name isn't read as one. A named locale here keeps
    // the order the same on every machine
    void initTestCase()
    {
        QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates));
    }

    // --- Listing ------------------------------------------------------------

    // Folders first, then files, each by name: letter case ignored, and a
    // number inside a name read as a number
    void rowsAreFoldersFirstThenByName()
    {
        Fixture_ f{};
        f.makeFile(u"cherry.md"_s);
        f.makeFile(u"banana.txt"_s);
        f.makeFile(u"Apple.txt"_s);
        f.makeFile(u"chapter 10.txt"_s);
        f.makeFile(u"chapter 2.txt"_s);
        f.makeFolder(u"notes"_s);
        f.makeFolder(u"Drafts"_s);
        f.start();

        QCOMPARE(
            f.rows(),
            QStringList(
                { u"Drafts"_s,
                  u"notes"_s,
                  u"Apple"_s,
                  u"banana"_s,
                  u"chapter 2"_s,
                  u"chapter 10"_s,
                  u"cherry"_s }));
    }

    // A file shows without its extension. A folder shows whole, since a
    // period in a folder's name isn't one
    void filesShowWithoutTheirExtension()
    {
        Fixture_ f{};
        f.makeFile(u"a.txt"_s);
        f.makeFile(u"b.tar.md"_s);
        f.makeFolder(u"Draft v1.0"_s);
        f.start();

        QCOMPARE(
            f.rows(),
            QStringList({ u"Draft v1.0"_s, u"a"_s, u"b.tar"_s }));

        // The whole name is still there to be asked for
        QCOMPARE(f.model->nameOf(f.index(u"a.txt"_s)), Coco::Path("a.txt"));
    }

    void hiddenAndUnsupportedEntriesAreNotListed()
    {
        Fixture_ f{};
        f.makeFile(u"a.txt"_s);
        f.makeFile(u"b.docx"_s);
        f.makeFile(u"Makefile"_s);
        f.makeFile(u".hidden.txt"_s);
        f.makeFile(u".git/c.txt"_s);
        f.makeFolder(u".cache"_s);
        f.start();

        // The vault's own .fernanda folder is hidden like any other
        QCOMPARE(f.rows(), QStringList({ u"a"_s }));
    }

    // An unsupported file is left out, but a folder holding only such files
    // is still a folder
    void aFolderOfUnlistedFilesIsListedAndEmpty()
    {
        Fixture_ f{};
        f.makeFile(u"one/a.docx"_s);
        f.start();

        QCOMPARE(f.rows(), QStringList({ u"one"_s }));
        QCOMPARE(f.rows(u"one"_s), QStringList{});
    }

    void anEmptyVaultHasNoRows()
    {
        Fixture_ f{};
        f.start();

        QCOMPARE(f.rows(), QStringList{});
    }

    // --- Folders in an order of their own ------------------------------------

    void aFolderWithAnOrderShowsInIt()
    {
        Fixture_ f{};
        f.makeOrderedDrafts();
        f.makeFile(u"Drafts/Aside.txt"_s);
        f.makeFile(u"Notes/b.txt"_s);
        f.makeFile(u"Notes/a.txt"_s);
        f.start();

        QCOMPARE(
            f.rows(u"Drafts"_s),
            QStringList(
                { u"Prologue"_s, u"Storm"_s, u"Epilogue"_s, u"Aside"_s }));
        QCOMPARE(f.rows(u"Notes"_s), QStringList({ u"a"_s, u"b"_s }));
    }

    void theRootTakesAnOrderToo()
    {
        Fixture_ f{};
        f.makeFile(u"Prologue.txt"_s);
        f.makeFile(u"Epilogue.txt"_s);
        f.makeFolder(u"Part One"_s);
        f.writeOrders(
            R"({ "/": [ "Prologue.txt", "Part One", "Epilogue.txt" ] })");
        f.start();

        QCOMPARE(
            f.rows(),
            QStringList({ u"Prologue"_s, u"Part One"_s, u"Epilogue"_s }));
    }

    // Two files made and named, as the file tree makes and names them
    void newFilesGoLastInAFoldersOrder()
    {
        Fixture_ f{};
        f.makeOrderedDrafts();
        f.start();
        QCOMPARE(f.rows(u"Drafts"_s).size(), 3);

        for (const auto& name : { u"Tempest.txt"_s, u"Aftermath.txt"_s }) {
            auto created =
                f.vault->createUntitledFile(f.key(u"Drafts"_s), u".txt"_s);
            QVERIFY(!f.vault->rename(created, name).isEmpty());
        }

        QStringList expected{ u"Prologue"_s,
                              u"Storm"_s,
                              u"Epilogue"_s,
                              u"Tempest"_s,
                              u"Aftermath"_s };
        QCOMPARE(f.rows(u"Drafts"_s), expected);
        QCOMPARE(
            f.writtenOrder(u"Drafts"_s),
            QStringList(
                { u"Prologue.txt"_s,
                  u"Storm.txt"_s,
                  u"Epilogue.txt"_s,
                  u"Tempest.txt"_s,
                  u"Aftermath.txt"_s }));
    }

    // Zebra came from outside, so it isn't in the order. A file made after it
    // is still last, with the folder open in the tree or not
    void aNewFileGoesAfterOneNotInTheOrder()
    {
        for (auto listed : { true, false }) {
            Fixture_ f{};
            f.makeOrderedDrafts();
            f.makeFile(u"Drafts/Zebra.txt"_s);
            f.startWithoutTester();

            if (listed) {
                QCOMPARE(f.rows(u"Drafts"_s).size(), 4);
            }

            QVERIFY(f.vault->createFileAt(f.key(u"Drafts/Aside.txt"_s)));

            QCOMPARE(
                f.rows(u"Drafts"_s),
                QStringList(
                    { u"Prologue"_s,
                      u"Storm"_s,
                      u"Epilogue"_s,
                      u"Zebra"_s,
                      u"Aside"_s }));
        }
    }

    void aRenamedFileKeepsItsPlaceAndItsNode()
    {
        Fixture_ f{};
        f.makeOrderedDrafts();
        f.start();
        QPersistentModelIndex storm(f.index(u"Drafts/Storm.txt"_s));

        QVERIFY(!f.vault->rename(f.key(u"Drafts/Storm.txt"_s), u"Aside.txt"_s)
                     .isEmpty());

        QCOMPARE(
            f.rows(u"Drafts"_s),
            QStringList({ u"Prologue"_s, u"Aside"_s, u"Epilogue"_s }));
        QCOMPARE(QModelIndex(storm), f.index(u"Drafts/Aside.txt"_s));
        QCOMPARE(
            f.writtenOrder(u"Drafts"_s),
            QStringList(
                { u"Prologue.txt"_s, u"Aside.txt"_s, u"Epilogue.txt"_s }));
    }

    void aMovedFileLeavesItsOrderAndGoesLastInAnother()
    {
        Fixture_ f{};
        f.makeOrderedDrafts();
        f.makeFile(u"Aside.txt"_s);
        f.start();

        QVERIFY(!f.vault->move(f.key(u"Aside.txt"_s), f.key(u"Drafts"_s))
                     .isEmpty());
        QCOMPARE(
            f.rows(u"Drafts"_s),
            QStringList(
                { u"Prologue"_s, u"Storm"_s, u"Epilogue"_s, u"Aside"_s }));

        QVERIFY(
            !f.vault->move(f.key(u"Drafts/Storm.txt"_s), f.key()).isEmpty());
        QCOMPARE(
            f.writtenOrder(u"Drafts"_s),
            QStringList(
                { u"Prologue.txt"_s, u"Epilogue.txt"_s, u"Aside.txt"_s }));
    }

    // Nothing has opened Drafts, so its rows aren't there to move
    void aFolderNotListedTakesItsOrderAlong()
    {
        Fixture_ f{};
        f.makeOrderedDrafts();
        f.startWithoutTester();

        QVERIFY(!f.vault->rename(f.key(u"Drafts"_s), u"Book"_s).isEmpty());

        QCOMPARE(
            f.rows(u"Book"_s),
            QStringList({ u"Prologue"_s, u"Storm"_s, u"Epilogue"_s }));
        QCOMPARE(f.writtenOrder(u"Book"_s).size(), 3);
        QVERIFY(f.writtenOrder(u"Drafts"_s).isEmpty());
    }

    // The orders can't follow the rename, since their file can't be opened, so
    // the folder is one with no order. Its rows show that at once, and don't
    // wait for the file
    void aFolderRenamedWhileTheOrdersCannotBeReadGoesByName()
    {
        Fixture_ f{};
        f.makeOrderedDrafts();
        f.start();
        QCOMPARE(
            f.rows(u"Drafts"_s),
            QStringList({ u"Prologue"_s, u"Storm"_s, u"Epilogue"_s }));

        // A folder in the file's place can't be opened, as a locked file can't
        auto file = f.folder.filePath(u".fernanda/order.json"_s);
        QVERIFY(
            QFile::rename(file, f.folder.filePath(u".fernanda/aside.json"_s)));
        f.makeFolder(u".fernanda/order.json"_s);

        QVERIFY(!f.vault->rename(f.key(u"Drafts"_s), u"Book"_s).isEmpty());

        QVERIFY(!f.model->hasOrder(f.index(u"Book"_s)));
        QCOMPARE(
            f.rows(u"Book"_s),
            QStringList({ u"Epilogue"_s, u"Prologue"_s, u"Storm"_s }));
    }

    // Prologue's old row is still there: it was deleted outside Fernanda a
    // moment before, which the watcher hasn't reported. The new file goes last
    // in the tree, as it does in the order
    void aFileMadeOverAJustDeletedOneGoesLast()
    {
        Fixture_ f{};
        f.makeOrderedDrafts();
        f.start();
        QCOMPARE(f.rows(u"Drafts"_s).size(), 3);

        QVERIFY(QFile::remove(f.folder.filePath(u"Drafts/Prologue.txt"_s)));
        QVERIFY(f.vault->createFileAt(f.key(u"Drafts/Prologue.txt"_s)));

        QCOMPARE(
            f.writtenOrder(u"Drafts"_s),
            QStringList(
                { u"Storm.txt"_s, u"Epilogue.txt"_s, u"Prologue.txt"_s }));
        QCOMPARE(
            f.rows(u"Drafts"_s),
            QStringList({ u"Storm"_s, u"Epilogue"_s, u"Prologue"_s }));
    }

    // Tempest and Zebra came from outside, so they aren't in the order. Where
    // letter case is ignored, a rename by case alone is to the same key, and
    // still keeps the file's place
    void aRenameByLetterCaseAloneKeepsItsPlace()
    {
#if defined(Q_OS_WIN) || defined(Q_OS_MACOS)

        Fixture_ f{};
        f.makeOrderedDrafts();
        f.makeFile(u"Drafts/tempest.txt"_s);
        f.makeFile(u"Drafts/Zebra.txt"_s);
        f.start();
        QCOMPARE(f.rows(u"Drafts"_s).size(), 5);

        QVERIFY(
            !f.vault->rename(f.key(u"Drafts/tempest.txt"_s), u"Tempest.txt"_s)
                 .isEmpty());

        QCOMPARE(
            f.rows(u"Drafts"_s),
            QStringList(
                { u"Prologue"_s,
                  u"Storm"_s,
                  u"Epilogue"_s,
                  u"Tempest"_s,
                  u"Zebra"_s }));
        QCOMPARE(
            f.writtenOrder(u"Drafts"_s),
            QStringList(
                { u"Prologue.txt"_s,
                  u"Storm.txt"_s,
                  u"Epilogue.txt"_s,
                  u"Tempest.txt"_s,
                  u"Zebra.txt"_s }));

#else

        QSKIP("Letter case counts in paths on this platform");

#endif
    }

    // Trashed, then put back from outside, a folder has its order. Made anew
    // in Fernanda under the same name, it has none. The store is called as
    // Vault::moveToTrash calls it once the disk op is done
    void aFolderPutBackKeepsItsOrderAndANewOneHasNone()
    {
        for (auto put_back : { true, false }) {
            Fixture_ f{};
            f.makeOrderedDrafts();
            f.startWithoutTester();
            QCOMPARE(f.rows(), QStringList({ u"Drafts"_s }));

            QVERIFY(QDir(f.folder.filePath(u"Drafts"_s)).removeRecursively());
            f.store.applyRemoval(f.key(u"Drafts"_s));
            QCOMPARE(f.rows(), QStringList{});

            if (put_back) {
                f.makeFile(u"Drafts/Epilogue.txt"_s);
            } else {
                QVERIFY(f.vault->createFileAt(f.key(u"Drafts/Epilogue.txt"_s)));
            }

            f.makeFile(u"Drafts/Prologue.txt"_s);
            QTRY_COMPARE(f.rows(), QStringList({ u"Drafts"_s }));

            QCOMPARE(
                f.rows(u"Drafts"_s),
                put_back ? QStringList({ u"Prologue"_s, u"Epilogue"_s })
                         : QStringList({ u"Epilogue"_s, u"Prologue"_s }));
        }
    }

    // Read again, a changed file moves the rows. Views keep their place in
    // the tree, since the rows' nodes are the same ones
    void reloadOrdersShowsTheFilesNewOrder()
    {
        Fixture_ f{};
        f.makeOrderedDrafts();
        f.start();
        QPersistentModelIndex storm(f.index(u"Drafts/Storm.txt"_s));

        f.writeOrders(
            R"({ "Drafts": [ "Epilogue.txt", "Prologue.txt", "Storm.txt" ] })");
        f.model->reloadOrders();

        QCOMPARE(
            f.rows(u"Drafts"_s),
            QStringList({ u"Epilogue"_s, u"Prologue"_s, u"Storm"_s }));
        QCOMPARE(storm.row(), 2);

        QVERIFY(QFile::remove(f.folder.filePath(u".fernanda/order.json"_s)));
        f.model->reloadOrders();
        QCOMPARE(
            f.rows(u"Drafts"_s),
            QStringList({ u"Epilogue"_s, u"Prologue"_s, u"Storm"_s }));
        QCOMPARE(f.model->pathOf(storm), f.absolute(u"Drafts/Storm.txt"_s));
    }

    // Another program changed the file since it was read. A rename here keeps
    // that change
    void aChangeIsMadeToTheFileAsItIsNow()
    {
        Fixture_ f{};
        f.makeOrderedDrafts();
        f.start();
        f.writeOrders(
            R"({ "Drafts": [ "Epilogue.txt", "Storm.txt", "Prologue.txt" ],
                 "Notes": [ "b.txt", "a.txt" ] })");

        QVERIFY(!f.vault->rename(f.key(u"Drafts/Storm.txt"_s), u"Aside.txt"_s)
                     .isEmpty());

        QStringList expected{ u"Epilogue"_s, u"Aside"_s, u"Prologue"_s };
        QCOMPARE(f.rows(u"Drafts"_s), expected);
        QCOMPARE(f.writtenOrder(u"Notes"_s).size(), 2);
    }

    void aDamagedFileSortsByNameAndIsLeftAlone()
    {
        Fixture_ f{};
        f.makeOrderedDrafts();
        f.start();

        QByteArray damaged("<<<<<<< HEAD\n{}\n=======\n{}\n>>>>>>> other\n");
        f.writeOrders(damaged);
        QVERIFY(!f.vault->rename(f.key(u"Drafts/Storm.txt"_s), u"Aside.txt"_s)
                     .isEmpty());

        QCOMPARE(
            f.rows(u"Drafts"_s),
            QStringList({ u"Aside"_s, u"Epilogue"_s, u"Prologue"_s }));
        QCOMPARE(f.readOrders(), damaged);
    }

    // A vault nobody has arranged gets no file
    void byNameFoldersWriteNoFile()
    {
        Fixture_ f{};
        f.makeFile(u"a.txt"_s);
        f.start();

        QVERIFY(!f.vault->createUntitledFile(f.key(), u".txt"_s).isEmpty());
        QVERIFY(!f.vault->rename(f.key(u"a.txt"_s), u"b.txt"_s).isEmpty());

        QVERIFY(
            !QFileInfo::exists(f.folder.filePath(u".fernanda/order.json"_s)));
    }

    // Each vault keeps its own orders, so a rename in one is followed in both
    void aRenameThroughAnOuterVaultFollowsInTheInnersOrders()
    {
        Fixture_ f{};
        f.makeFile(u"inner/a.txt"_s);
        f.makeFile(u"inner/b.txt"_s);
        f.makeFile(u"inner/.fernanda/order.json"_s);

        QFile orders(f.folder.filePath(u"inner/.fernanda/order.json"_s));
        QVERIFY(orders.open(QIODevice::WriteOnly));
        orders.write(R"({ "/": [ "b.txt", "a.txt" ] })");
        orders.close();
        f.start();

        Vault inner(
            f.absolute(u"inner"_s),
            &f.store,
            Coco::Path(f.snapshotsFolder.path()),
            Coco::Path(f.backupsFolder.path()),
            nullptr);
        QCOMPARE(
            rowsOf_(inner.treeModel(), {}),
            QStringList({ u"b"_s, u"a"_s }));

        QVERIFY(
            !f.vault->rename(f.key(u"inner/b.txt"_s), u"c.txt"_s).isEmpty());

        QCOMPARE(
            rowsOf_(inner.treeModel(), {}),
            QStringList({ u"c"_s, u"a"_s }));
        QCOMPARE(f.rows(u"inner"_s), QStringList({ u"a"_s, u"c"_s }));
    }

    // A Git switch may bring another order.json, and ends its hold when done
    void aReleasedHoldReadsTheOrdersAgain()
    {
        Fixture_ f{};
        f.makeOrderedDrafts();
        f.start();

        f.store.holdAtOrUnder(f.key());
        f.writeOrders(R"({ "Drafts": [ "Storm.txt" ] })");
        f.store.releaseAtOrUnder(f.key());

        QCOMPARE(
            f.rows(u"Drafts"_s),
            QStringList({ u"Storm"_s, u"Epilogue"_s, u"Prologue"_s }));
    }

    void writingTheOrdersIsAnnounced()
    {
        Fixture_ f{};
        f.makeOrderedDrafts();
        f.start();
        QSignalSpy written(f.vault, &Vault::fileWritten);

        QVERIFY(!f.vault->rename(f.key(u"Drafts/Storm.txt"_s), u"Aside.txt"_s)
                     .isEmpty());

        QCOMPARE(written.size(), 1);
        QVERIFY(
            written.first().first().value<PathKey>() ==
            f.key(u".fernanda/order.json"_s));
    }

    // The first place in a folder by name gives it an order: what it showed,
    // with the one change. The rows' nodes are the same ones
    void placeGivesAFolderItsOwnOrder()
    {
        Fixture_ f{};
        f.makeFile(u"Drafts/Part One/a.txt"_s);
        f.makeFile(u"Drafts/Epilogue.txt"_s);
        f.makeFile(u"Drafts/Prologue.txt"_s);
        f.start();
        QPersistentModelIndex prologue(f.index(u"Drafts/Prologue.txt"_s));
        QSignalSpy changed(f.model, &VaultTreeModel::ordersChanged);
        QVERIFY(!f.model->hasOrder(f.index(u"Drafts"_s)));

        QVERIFY(f.vault->place(
            f.key(u"Drafts/Prologue.txt"_s),
            f.key(u"Drafts/Part One"_s)));

        QCOMPARE(
            f.rows(u"Drafts"_s),
            QStringList({ u"Prologue"_s, u"Part One"_s, u"Epilogue"_s }));
        QCOMPARE(prologue.row(), 0);
        QCOMPARE(changed.size(), 1);
        QVERIFY(f.model->hasOrder(f.index(u"Drafts"_s)));
        QVERIFY(!f.model->hasOrder(f.index(u"Drafts/Part One"_s)));
        QVERIFY(!f.model->hasOrder(QModelIndex{}));
        QVERIFY(!f.model->hasOrder(prologue));
        QCOMPARE(
            f.writtenOrder(u"Drafts"_s),
            QStringList(
                { u"Prologue.txt"_s, u"Part One"_s, u"Epilogue.txt"_s }));

        // Before nothing is last
        QVERIFY(f.vault->place(f.key(u"Drafts/Prologue.txt"_s), PathKey{}));
        QCOMPARE(
            f.rows(u"Drafts"_s),
            QStringList({ u"Part One"_s, u"Epilogue"_s, u"Prologue"_s }));
    }

    void placeWorksAtTheTopLevel()
    {
        Fixture_ f{};
        f.makeFile(u"a.txt"_s);
        f.makeFile(u"b.txt"_s);
        f.start();

        QVERIFY(f.vault->place(f.key(u"b.txt"_s), f.key(u"a.txt"_s)));

        QCOMPARE(f.rows(), QStringList({ u"b"_s, u"a"_s }));
        QVERIFY(f.model->hasOrder(QModelIndex{}));
        QCOMPARE(
            f.writtenOrder(u"/"_s),
            QStringList({ u"b.txt"_s, u"a.txt"_s }));
    }

    // Storm's file is gone, and its name stays in the order until the
    // folder is rearranged
    void placeDropsTheNamesOfMissingEntries()
    {
        Fixture_ f{};
        f.makeFile(u"Drafts/Prologue.txt"_s);
        f.makeFile(u"Drafts/Epilogue.txt"_s);
        f.writeOrders(
            R"({ "Drafts": [ "Prologue.txt", "Storm.txt", "Epilogue.txt" ] })");
        f.start();

        QVERIFY(f.vault->place(
            f.key(u"Drafts/Epilogue.txt"_s),
            f.key(u"Drafts/Prologue.txt"_s)));

        QCOMPARE(
            f.writtenOrder(u"Drafts"_s),
            QStringList({ u"Epilogue.txt"_s, u"Prologue.txt"_s }));
    }

    void sortByNameDropsAFoldersOrder()
    {
        Fixture_ f{};
        f.makeOrderedDrafts();
        f.start();

        QVERIFY(f.vault->sortByName(f.key(u"Drafts"_s)));

        QCOMPARE(
            f.rows(u"Drafts"_s),
            QStringList({ u"Epilogue"_s, u"Prologue"_s, u"Storm"_s }));
        QVERIFY(!f.model->hasOrder(f.index(u"Drafts"_s)));
        QVERIFY(f.writtenOrder(u"Drafts"_s).isEmpty());
    }

    // Nothing to drop, so nothing to save
    void sortByNameOfAFolderByNameWritesNoFile()
    {
        Fixture_ f{};
        f.makeFile(u"a.txt"_s);
        f.start();
        QSignalSpy written(f.model, &VaultTreeModel::ordersWritten);

        QVERIFY(f.vault->sortByName(f.key()));

        QCOMPARE(written.count(), 0);
        QVERIFY(!QFile::exists(f.folder.filePath(u".fernanda/order.json"_s)));
    }

    void aDamagedFileRefusesANewOrder()
    {
        Fixture_ f{};
        f.makeFile(u"a.txt"_s);
        f.makeFile(u"b.txt"_s);
        QByteArray damaged("{ not json");
        f.writeOrders(damaged);
        f.start();

        QVERIFY(!f.vault->place(f.key(u"b.txt"_s), f.key(u"a.txt"_s)));

        QCOMPARE(f.rows(), QStringList({ u"a"_s, u"b"_s }));
        QVERIFY(!f.vault->sortByName(f.key()));
        QCOMPARE(f.readOrders(), damaged);
    }

    // A folder in the file's place is there but can't be opened, as a file
    // another program has locked can't be. The orders already read still show,
    // and none are changed until the file can be read
    void aFileThatCannotBeOpenedKeepsTheOrders()
    {
        Fixture_ f{};
        f.makeOrderedDrafts();
        f.start();

        QStringList in_order{ u"Prologue"_s, u"Storm"_s, u"Epilogue"_s };
        auto file = f.folder.filePath(u".fernanda/order.json"_s);
        auto aside = f.folder.filePath(u".fernanda/aside.json"_s);
        QVERIFY(QFile::rename(file, aside));
        f.makeFolder(u".fernanda/order.json"_s);

        f.model->reloadOrders();
        QCOMPARE(f.rows(u"Drafts"_s), in_order);
        QVERIFY(f.model->hasOrder(f.index(u"Drafts"_s)));

        QVERIFY(!f.vault->place(
            f.key(u"Drafts/Epilogue.txt"_s),
            f.key(u"Drafts/Prologue.txt"_s)));
        QVERIFY(!f.vault->sortByName(f.key(u"Drafts"_s)));
        QCOMPARE(f.rows(u"Drafts"_s), in_order);

        QVERIFY(QDir().rmdir(file));
        QVERIFY(QFile::rename(aside, file));
        QVERIFY(f.vault->place(
            f.key(u"Drafts/Epilogue.txt"_s),
            f.key(u"Drafts/Prologue.txt"_s)));
        QCOMPARE(
            f.rows(u"Drafts"_s),
            QStringList({ u"Epilogue"_s, u"Prologue"_s, u"Storm"_s }));
    }

    // A file in the place of .fernanda makes the write fail, with no orders
    // there to read
    void anOrderThatCannotBeSavedIsUndone()
    {
        Fixture_ f{};
        f.makeFile(u"a.txt"_s);
        f.makeFile(u"b.txt"_s);
        f.start();
        QVERIFY(QDir(f.folder.filePath(u".fernanda"_s)).removeRecursively());
        f.makeFile(u".fernanda"_s);

        QVERIFY(!f.vault->place(f.key(u"b.txt"_s), f.key(u"a.txt"_s)));

        QCOMPARE(f.rows(), QStringList({ u"a"_s, u"b"_s }));
        QVERIFY(!f.model->hasOrder(QModelIndex{}));
    }

    // --- Indexes, paths, and kinds ------------------------------------------

    void theInvalidIndexIsTheRoot()
    {
        Fixture_ f{};
        f.start();

        QCOMPARE(f.model->pathOf(QModelIndex{}), f.root);
        QVERIFY(f.model->isDir(QModelIndex{}));
        QCOMPARE(f.model->root(), f.root);
    }

    void anIndexKnowsItsPathAndKind()
    {
        Fixture_ f{};
        f.makeFile(u"one/two/a.txt"_s);
        f.start();

        auto folder = f.index(u"one/two"_s);
        auto file = f.index(u"one/two/a.txt"_s);

        QVERIFY(folder.isValid());
        QVERIFY(file.isValid());

        QCOMPARE(f.model->pathOf(folder), f.absolute(u"one/two"_s));
        QCOMPARE(f.model->pathOf(file), f.absolute(u"one/two/a.txt"_s));
        QVERIFY(f.model->isDir(folder));
        QVERIFY(!f.model->isDir(file));
        QCOMPARE(file.parent(), folder);
        QCOMPARE(folder.parent(), f.index(u"one"_s));
    }

    void indexOfIsInvalidForWhatIsNotShown()
    {
        Fixture_ f{};
        f.makeFile(u"a.txt"_s);
        f.makeFile(u"b.docx"_s);
        f.makeFile(u".git/c.txt"_s);
        f.start();

        QVERIFY(f.index(u"a.txt"_s).isValid());

        QVERIFY(!f.model->indexOf(f.root).isValid());
        QVERIFY(!f.index(u"gone.txt"_s).isValid());
        QVERIFY(!f.index(u"b.docx"_s).isValid());
        QVERIFY(!f.index(u".git"_s).isValid());
        QVERIFY(!f.index(u".git/c.txt"_s).isValid());
        QVERIFY(!f.index(u"a.txt/under-a-file"_s).isValid());
        QVERIFY(!f.model->indexOf(f.root.parent()).isValid());
    }

    void nothingIsEditableAndFilesHaveNoChildren()
    {
        Fixture_ f{};
        f.makeFile(u"one/a.txt"_s);
        f.start();

        auto folder = f.index(u"one"_s);
        auto file = f.index(u"one/a.txt"_s);

        QVERIFY(!(f.model->flags(folder) & Qt::ItemIsEditable));
        QVERIFY(!(f.model->flags(file) & Qt::ItemIsEditable));
        QVERIFY(f.model->flags(file) & Qt::ItemNeverHasChildren);
        QVERIFY(!(f.model->flags(folder) & Qt::ItemNeverHasChildren));
        QVERIFY(!f.model->hasChildren(file));
        QCOMPARE(f.model->rowCount(file), 0);
    }

    // --- Listing a folder only when asked -----------------------------------

    // A folder is read from disk the first time something asks for what is
    // in it. Until then it claims to have children, so its arrow shows
    void aFolderIsListedWhenFirstAskedFor()
    {
        Fixture_ f{};
        f.makeFile(u"one/a.txt"_s);
        f.makeFolder(u"empty"_s);
        f.startWithoutTester();

        // The root is listed with the vault. This looks only at the root's
        // rows, so it lists nothing more
        QModelIndex one{};
        QModelIndex empty{};

        for (auto row = 0; row < f.model->rowCount(QModelIndex{}); ++row) {
            auto index = f.model->index(row, 0, QModelIndex{});

            if (index.data().toString() == u"one"_s) {
                one = index;
            } else if (index.data().toString() == u"empty"_s) {
                empty = index;
            }
        }

        QVERIFY(one.isValid());
        QVERIFY(empty.isValid());

        QVERIFY(f.model->canFetchMore(one));
        QVERIFY(f.model->hasChildren(one));
        QCOMPARE(f.model->rowCount(one), 0);

        // An empty folder makes the same claim until it is listed
        QVERIFY(f.model->hasChildren(empty));

        f.model->fetchMore(one);
        f.model->fetchMore(empty);

        QVERIFY(!f.model->canFetchMore(one));
        QCOMPARE(f.model->rowCount(one), 1);
        QVERIFY(f.model->hasChildren(one));
        QVERIFY(!f.model->hasChildren(empty));
    }

    // --- The vault's own operations -----------------------------------------

    void aCreatedFileAppearsInPlace()
    {
        Fixture_ f{};
        f.makeFile(u"Apple.txt"_s);
        f.makeFile(u"zebra.txt"_s);
        f.start();

        QSignalSpy inserted(f.model, &VaultTreeModel::rowsInserted);

        QCOMPARE(
            f.vault->createUntitledFile(f.key(), u".txt"_s),
            f.key(u"Untitled.txt"_s));

        QCOMPARE(inserted.count(), 1);
        QCOMPARE(
            f.rows(),
            QStringList({ u"Apple"_s, u"Untitled"_s, u"zebra"_s }));
    }

    void aCreatedFolderAppearsAmongTheFolders()
    {
        Fixture_ f{};
        f.makeFile(u"Apple.txt"_s);
        f.makeFolder(u"zeta"_s);
        f.start();

        f.vault->createFolder(f.key());

        QCOMPARE(
            f.rows(),
            QStringList({ u"Untitled"_s, u"zeta"_s, u"Apple"_s }));
    }

    void aCreatedFileAppearsInAListedSubfolder()
    {
        Fixture_ f{};
        f.makeFile(u"one/a.txt"_s);
        f.start();
        QCOMPARE(f.rows(u"one"_s), QStringList({ u"a"_s }));

        f.vault->createUntitledFile(f.key(u"one"_s), u".txt"_s);

        QCOMPARE(f.rows(u"one"_s), QStringList({ u"a"_s, u"Untitled"_s }));
    }

    // The new folder is one row, holding the rest of the path, which is listed
    // when first opened. Without the tester, which would list the new folder
    // from inside the signal announcing it
    void aFileCreatedInNewFoldersAppearsWithThem()
    {
        Fixture_ f{};
        f.makeFile(u"Apple.txt"_s);
        f.startWithoutTester();

        QSignalSpy inserted(f.model, &VaultTreeModel::rowsInserted);

        QVERIFY(f.vault->createFileAt(f.key(u"new/deeper/a.txt"_s)));

        QCOMPARE(inserted.count(), 1);
        QCOMPARE(f.rows(), QStringList({ u"new"_s, u"Apple"_s }));
        QCOMPARE(f.rows(u"new"_s), QStringList({ u"deeper"_s }));
        QCOMPARE(f.rows(u"new/deeper"_s), QStringList({ u"a"_s }));
    }

    void aFileCreatedAtAPathAppearsInAListedFolder()
    {
        Fixture_ f{};
        f.makeFile(u"one/a.txt"_s);
        f.start();
        QCOMPARE(f.rows(u"one"_s), QStringList({ u"a"_s }));

        QVERIFY(f.vault->createFileAt(f.key(u"one/b.txt"_s)));

        QCOMPARE(f.rows(u"one"_s), QStringList({ u"a"_s, u"b"_s }));
    }

    // The row is the same row afterward: a view keeps it selected, and keeps
    // a folder's children expanded
    void aRenamedFileKeepsItsRowAndMovesToItsPlace()
    {
        Fixture_ f{};
        f.makeFile(u"a.txt"_s);
        f.makeFile(u"m.txt"_s);
        f.makeFile(u"z.txt"_s);
        f.start();

        QPersistentModelIndex a(f.index(u"a.txt"_s));
        QSignalSpy moved(f.model, &VaultTreeModel::rowsMoved);

        f.vault->rename(f.key(u"a.txt"_s), u"x.txt"_s);

        QCOMPARE(f.rows(), QStringList({ u"m"_s, u"x"_s, u"z"_s }));
        QCOMPARE(moved.count(), 1);

        QVERIFY(a.isValid());
        QCOMPARE(a.row(), 1);
        QCOMPARE(a.data().toString(), u"x"_s);
        QCOMPARE(f.model->pathOf(a), f.absolute(u"x.txt"_s));
    }

    // The name's old row is for a file deleted outside Fernanda a moment
    // before, which the watcher hasn't reported
    void aRenameToAJustDeletedFilesNameShowsOneRow()
    {
        Fixture_ f{};
        f.makeFile(u"a.txt"_s);
        f.makeFile(u"b.txt"_s);
        f.makeFile(u"c.txt"_s);
        f.start();

        QPersistentModelIndex a(f.index(u"a.txt"_s));
        QPersistentModelIndex b(f.index(u"b.txt"_s));
        QVERIFY(QFile::remove(f.folder.filePath(u"b.txt"_s)));
        QVERIFY(!f.vault->rename(f.key(u"a.txt"_s), u"b.txt"_s).isEmpty());

        QCOMPARE(f.rows(), QStringList({ u"b"_s, u"c"_s }));
        QVERIFY(!b.isValid());
        QCOMPARE(f.model->pathOf(a), f.absolute(u"b.txt"_s));

        QTest::qWait(SETTLE_MS_);
        QCOMPARE(f.rows(), QStringList({ u"b"_s, u"c"_s }));
    }

    // A rename that leaves the row where it is moves nothing
    void aRenameThatKeepsItsPlaceOnlyChangesTheName()
    {
        Fixture_ f{};
        f.makeFile(u"a.txt"_s);
        f.makeFile(u"m.txt"_s);
        f.makeFile(u"z.txt"_s);
        f.start();

        QPersistentModelIndex m(f.index(u"m.txt"_s));
        QSignalSpy moved(f.model, &VaultTreeModel::rowsMoved);
        QSignalSpy changed(f.model, &VaultTreeModel::dataChanged);

        f.vault->rename(f.key(u"m.txt"_s), u"n.txt"_s);

        QCOMPARE(f.rows(), QStringList({ u"a"_s, u"n"_s, u"z"_s }));
        QCOMPARE(moved.count(), 0);
        QCOMPARE(changed.count(), 1);
        QVERIFY(m.isValid());
        QCOMPARE(m.data().toString(), u"n"_s);
    }

    // Renaming to each end of the list: the row counts Qt's move signals
    // want differ for a move up and a move down
    void aRenameToEitherEndOfTheList()
    {
        Fixture_ f{};
        f.makeFile(u"b.txt"_s);
        f.makeFile(u"m.txt"_s);
        f.makeFile(u"y.txt"_s);
        f.start();

        f.vault->rename(f.key(u"b.txt"_s), u"z.txt"_s);
        QCOMPARE(f.rows(), QStringList({ u"m"_s, u"y"_s, u"z"_s }));

        f.vault->rename(f.key(u"z.txt"_s), u"a.txt"_s);
        QCOMPARE(f.rows(), QStringList({ u"a"_s, u"m"_s, u"y"_s }));
    }

    // A renamed folder is the same row, and everything listed inside it
    // comes along
    void aRenamedFolderKeepsItsListedChildren()
    {
        Fixture_ f{};
        f.makeFile(u"one/two/a.txt"_s);
        f.makeFolder(u"zeta"_s);
        f.start();

        QPersistentModelIndex one(f.index(u"one"_s));
        QPersistentModelIndex a(f.index(u"one/two/a.txt"_s));

        f.vault->rename(f.key(u"one"_s), u"uno"_s);

        QCOMPARE(f.rows(), QStringList({ u"uno"_s, u"zeta"_s }));
        QVERIFY(one.isValid());
        QVERIFY(a.isValid());
        QCOMPARE(f.model->pathOf(a), f.absolute(u"uno/two/a.txt"_s));

        // Still listed: nothing needs fetching again
        QVERIFY(!f.model->canFetchMore(one));
        QCOMPARE(f.rows(u"uno/two"_s), QStringList({ u"a"_s }));
    }

    // A rename to a name the tree doesn't show takes the row away
    void aRenameToAnUnshownNameRemovesTheRow()
    {
        Fixture_ f{};
        f.makeFile(u"a.txt"_s);
        f.makeFile(u"b.txt"_s);
        f.start();

        QPersistentModelIndex a(f.index(u"a.txt"_s));

        f.vault->rename(f.key(u"a.txt"_s), u"a.docx"_s);

        QCOMPARE(f.rows(), QStringList({ u"b"_s }));
        QVERIFY(!a.isValid());
    }

    void aMovedFileChangesParentAndKeepsItsRow()
    {
        Fixture_ f{};
        f.makeFile(u"a.txt"_s);
        f.makeFile(u"one/b.txt"_s);
        f.start();
        QCOMPARE(f.rows(u"one"_s), QStringList({ u"b"_s }));

        QPersistentModelIndex a(f.index(u"a.txt"_s));

        f.vault->move(f.key(u"a.txt"_s), f.key(u"one"_s));

        QCOMPARE(f.rows(), QStringList({ u"one"_s }));
        QCOMPARE(f.rows(u"one"_s), QStringList({ u"a"_s, u"b"_s }));

        QVERIFY(a.isValid());
        QCOMPARE(a.parent(), f.index(u"one"_s));
        QCOMPARE(f.model->pathOf(a), f.absolute(u"one/a.txt"_s));
    }

    // A folder nobody has opened has no rows to add one to. The moved row
    // goes, and the folder lists it with the rest when first opened
    void aMoveIntoAnUnlistedFolderRemovesTheRow()
    {
        Fixture_ f{};
        f.makeFile(u"a.txt"_s);
        f.makeFile(u"one/b.txt"_s);
        f.startWithoutTester();

        QPersistentModelIndex a(f.index(u"a.txt"_s));

        f.vault->move(f.key(u"a.txt"_s), f.key(u"one"_s));

        QVERIFY(!a.isValid());
        QCOMPARE(f.rows(), QStringList({ u"one"_s }));
        QCOMPARE(f.rows(u"one"_s), QStringList({ u"a"_s, u"b"_s }));
    }

    void aMovedFolderKeepsItsListedChildren()
    {
        Fixture_ f{};
        f.makeFile(u"one/two/a.txt"_s);
        f.makeFolder(u"other"_s);
        f.start();
        QCOMPARE(f.rows(u"other"_s), QStringList{});

        QPersistentModelIndex a(f.index(u"one/two/a.txt"_s));

        f.vault->move(f.key(u"one"_s), f.key(u"other"_s));

        QCOMPARE(f.rows(), QStringList({ u"other"_s }));
        QCOMPARE(f.rows(u"other"_s), QStringList({ u"one"_s }));
        QVERIFY(a.isValid());
        QCOMPARE(f.model->pathOf(a), f.absolute(u"other/one/two/a.txt"_s));
    }

    // A refused operation leaves the tree as it was
    void aRefusedRenameChangesNothing()
    {
        Fixture_ f{};
        f.makeFile(u"a.txt"_s);
        f.makeFile(u"b.txt"_s);
        f.start();

        QSignalSpy moved(f.model, &VaultTreeModel::rowsMoved);
        QSignalSpy removed(f.model, &VaultTreeModel::rowsRemoved);
        QSignalSpy changed(f.model, &VaultTreeModel::dataChanged);

        QVERIFY(f.vault->rename(f.key(u"a.txt"_s), u"b.txt"_s).isEmpty());

        QCOMPARE(f.rows(), QStringList({ u"a"_s, u"b"_s }));
        QCOMPARE(moved.count() + removed.count() + changed.count(), 0);
    }

    // What the vault calls after a file leaves disk
    void aRemovedEntryLeavesTheTree()
    {
        Fixture_ f{};
        f.makeFile(u"a.txt"_s);
        f.makeFile(u"one/two/b.txt"_s);
        f.start();
        QCOMPARE(f.rows(u"one/two"_s), QStringList({ u"b"_s }));

        QPersistentModelIndex b(f.index(u"one/two/b.txt"_s));

        f.model->releaseWatches(f.absolute(u"one"_s));
        QVERIFY(QDir(f.folder.filePath(u"one"_s)).removeRecursively());
        f.model->applyRemoval(f.absolute(u"one"_s));

        QCOMPARE(f.rows(), QStringList({ u"a"_s }));
        QVERIFY(!b.isValid());
    }

    // --- Changes made by another program ------------------------------------

    void anOutsideFileAppears()
    {
        Fixture_ f{};
        f.makeFile(u"a.txt"_s);
        f.start();

        f.makeFile(u"b.txt"_s);

        QTRY_COMPARE(f.rows(), QStringList({ u"a"_s, u"b"_s }));
    }

    // Rows that didn't change are the same rows afterward, so a view keeps
    // its selection and its open folders
    void anOutsideChangeKeepsTheOtherRows()
    {
        Fixture_ f{};
        f.makeFile(u"one/a.txt"_s);
        f.makeFile(u"z.txt"_s);
        f.start();
        QCOMPARE(f.rows(u"one"_s), QStringList({ u"a"_s }));

        QPersistentModelIndex one(f.index(u"one"_s));
        QPersistentModelIndex a(f.index(u"one/a.txt"_s));
        QPersistentModelIndex z(f.index(u"z.txt"_s));

        f.makeFile(u"m.txt"_s);

        QTRY_COMPARE(f.rows(), QStringList({ u"one"_s, u"m"_s, u"z"_s }));

        QVERIFY(one.isValid());
        QVERIFY(a.isValid());
        QVERIFY(z.isValid());
        QCOMPARE(z.row(), 2);
        QVERIFY(!f.model->canFetchMore(one));
    }

    void anOutsideDeleteRemovesTheRow()
    {
        Fixture_ f{};
        f.makeFile(u"a.txt"_s);
        f.makeFile(u"b.txt"_s);
        f.start();

        QVERIFY(QFile::remove(f.folder.filePath(u"a.txt"_s)));

        QTRY_COMPARE(f.rows(), QStringList({ u"b"_s }));
    }

    void anOutsideRenameShowsAsTheNewName()
    {
        Fixture_ f{};
        f.makeFile(u"a.txt"_s);
        f.makeFile(u"m.txt"_s);
        f.start();

        QVERIFY(
            QFile::rename(
                f.folder.filePath(u"a.txt"_s),
                f.folder.filePath(u"z.txt"_s)));

        QTRY_COMPARE(f.rows(), QStringList({ u"m"_s, u"z"_s }));
    }

    void anOutsideChangeInAListedSubfolderShows()
    {
        Fixture_ f{};
        f.makeFile(u"one/two/a.txt"_s);
        f.start();
        QCOMPARE(f.rows(u"one/two"_s), QStringList({ u"a"_s }));

        f.makeFile(u"one/two/b.txt"_s);

        QTRY_COMPARE(f.rows(u"one/two"_s), QStringList({ u"a"_s, u"b"_s }));
    }

    void anOutsideFolderDeleteRemovesItsRows()
    {
        Fixture_ f{};
        f.makeFile(u"one/two/a.txt"_s);
        f.makeFile(u"z.txt"_s);
        f.start();
        QCOMPARE(f.rows(u"one/two"_s), QStringList({ u"a"_s }));

        // Each listed folder is watched, and on Windows a watch is an open
        // handle that can stop another program deleting the folder. If the
        // delete is refused there is nothing to observe
        if (!QDir(f.folder.filePath(u"one"_s)).removeRecursively()) {
            QSKIP("The watched folder couldn't be deleted from outside");
        }

        QTRY_COMPARE(f.rows(), QStringList({ u"z"_s }));
    }

    void anOutsideHiddenOrUnsupportedFileAddsNoRow()
    {
        Fixture_ f{};
        f.makeFile(u"a.txt"_s);
        f.start();

        QSignalSpy inserted(f.model, &VaultTreeModel::rowsInserted);

        f.makeFile(u".hidden.txt"_s);
        f.makeFile(u"b.docx"_s);
        QTest::qWait(SETTLE_MS_);

        QCOMPARE(inserted.count(), 0);
        QCOMPARE(f.rows(), QStringList({ u"a"_s }));
    }

    // The vault's own rename updates the tree at once, and the watcher then
    // reports the same change. Taking that in a second time changes nothing
    void theWatchersReportOfOwnRenameChangesNothing()
    {
        Fixture_ f{};
        f.makeFile(u"a.txt"_s);
        f.makeFile(u"m.txt"_s);
        f.start();

        f.vault->rename(f.key(u"a.txt"_s), u"z.txt"_s);
        QPersistentModelIndex z(f.index(u"z.txt"_s));

        QSignalSpy inserted(f.model, &VaultTreeModel::rowsInserted);
        QSignalSpy removed(f.model, &VaultTreeModel::rowsRemoved);

        QTest::qWait(SETTLE_MS_);

        QCOMPARE(inserted.count() + removed.count(), 0);
        QVERIFY(z.isValid());
        QCOMPARE(f.rows(), QStringList({ u"m"_s, u"z"_s }));
    }

    // A root spelled anew keeps its rows, builds every path from the new
    // spelling, and watches its listed folders under it: a change reported
    // only under the old spelling would be outside the root and ignored. A
    // symlink to the folder stands in for another letter case, which only
    // Windows and macOS have
    void aRootSpelledAnewKeepsItsRowsAndWatchesUnderTheNewSpelling()
    {
#if defined(Q_OS_WIN)

        // QFile::link makes a .lnk shortcut on Windows, not a link the file
        // system follows
        QSKIP("Needs a symlink");

#else

        Fixture_ f{};
        f.makeFile(u"sub/a.txt"_s);
        f.start();
        QCOMPARE(f.rows(u"sub"_s), QStringList({ u"a"_s }));

        QPersistentModelIndex sub(f.index(u"sub"_s));

        QTemporaryDir elsewhere{};
        auto link = Coco::Path(elsewhere.path()) / Coco::Path(u"link"_s);
        QVERIFY(QFile::link(f.root.toQString(), link.toQString()));

        f.model->moveRoot(link);

        QCOMPARE(f.model->root(), link);
        QVERIFY(sub.isValid());
        QCOMPARE(f.model->pathOf(sub), link / Coco::Path(u"sub"_s));
        QCOMPARE(
            f.model->indexOf(link / Coco::Path(u"sub"_s)),
            QModelIndex(sub));
        QVERIFY(!f.model->indexOf(f.absolute(u"sub"_s)).isValid());

        f.makeFile(u"sub/b.txt"_s);

        QTRY_COMPARE(rowsOf_(f.model, sub), QStringList({ u"a"_s, u"b"_s }));

#endif
    }

    // --- A vault inside the fixture's ---------------------------------------
    //
    // The inner vault is lent the fixture's store, as App lends its one store
    // to every vault, and is made after the fixture, so it's destroyed first

    // The inner vault's tree moves the same row, as the outer's does, so a
    // window showing it keeps the folder and what's in it open
    void aRenameThroughAnOuterVaultMovesTheInnerTreesRow()
    {
        Fixture_ f{};
        f.makeFile(u"inner/sub/a.txt"_s);
        f.start();

        Vault inner(
            f.absolute(u"inner"_s),
            &f.store,
            Coco::Path(f.snapshotsFolder.path()),
            Coco::Path(f.backupsFolder.path()),
            nullptr);
        auto* inner_model = inner.treeModel();
        QCOMPARE(rowsOf_(inner_model, {}), QStringList({ u"sub"_s }));

        QPersistentModelIndex sub(
            inner_model->indexOf(f.absolute(u"inner/sub"_s)));
        QCOMPARE(rowsOf_(inner_model, sub), QStringList({ u"a"_s }));

        QVERIFY(
            !f.vault->rename(f.key(u"inner/sub"_s), u"renamed"_s).isEmpty());

        QVERIFY(sub.isValid());
        QCOMPARE(sub.data().toString(), u"renamed"_s);
        QVERIFY(!inner_model->canFetchMore(sub));
        QCOMPARE(rowsOf_(inner_model, sub), QStringList({ u"a"_s }));
        QCOMPARE(rowsOf_(inner_model, {}), QStringList({ u"renamed"_s }));

        // The watcher's later report of the same rename changes nothing
        QTest::qWait(SETTLE_MS_);
        QVERIFY(sub.isValid());
        QCOMPARE(rowsOf_(inner_model, {}), QStringList({ u"renamed"_s }));
    }

    // Files made and deleted by another program just before their folder is
    // renamed or moved, so the watcher's report comes too late to find the
    // folder. The subfolder is listed too, and its changes show as well
    void outsideChangesJustBeforeAFolderIsRelocatedShow()
    {
        for (auto renamed : { true, false }) {
            Fixture_ f{};
            f.makeFile(u"box/sub/a.txt"_s);
            f.makeFile(u"box/b.txt"_s);
            f.makeFolder(u"other"_s);
            f.start();
            QPersistentModelIndex sub(f.index(u"box/sub"_s));

            QVERIFY(QFile::remove(f.folder.filePath(u"box/b.txt"_s)));
            f.makeFile(u"box/c.txt"_s);
            QVERIFY(QFile::remove(f.folder.filePath(u"box/sub/a.txt"_s)));
            f.makeFile(u"box/sub/d.txt"_s);

            auto moved =
                renamed ? f.vault->rename(f.key(u"box"_s), u"crate"_s)
                        : f.vault->move(f.key(u"box"_s), f.key(u"other"_s));
            QVERIFY(!moved.isEmpty());

            auto folder = renamed ? u"crate"_s : u"other/box"_s;
            QCOMPARE(f.rows(folder), QStringList({ u"sub"_s, u"c"_s }));
            QCOMPARE(f.rows(folder + u"/sub"_s), QStringList({ u"d"_s }));
            QVERIFY(sub.isValid());

            // The late report changes nothing
            QTest::qWait(SETTLE_MS_);
            QCOMPARE(f.rows(folder), QStringList({ u"sub"_s, u"c"_s }));
            QCOMPARE(f.rows(folder + u"/sub"_s), QStringList({ u"d"_s }));
        }
    }

    // The same, where the folder renamed is above an inner vault, whose tree
    // moves by its root
    void outsideChangesJustBeforeARootMovesShow()
    {
        Fixture_ f{};
        f.makeFile(u"box/inner/a.txt"_s);
        f.start();

        Vault inner(
            f.absolute(u"box/inner"_s),
            &f.store,
            Coco::Path(f.snapshotsFolder.path()),
            Coco::Path(f.backupsFolder.path()),
            nullptr);
        auto* inner_model = inner.treeModel();
        QCOMPARE(rowsOf_(inner_model, {}), QStringList({ u"a"_s }));

        QVERIFY(QFile::remove(f.folder.filePath(u"box/inner/a.txt"_s)));
        f.makeFile(u"box/inner/b.txt"_s);
        QVERIFY(!f.vault->rename(f.key(u"box"_s), u"crate"_s).isEmpty());
        inner_model->moveRoot(f.absolute(u"crate/inner"_s));

        QCOMPARE(rowsOf_(inner_model, {}), QStringList({ u"b"_s }));
    }

    // Where letter case is ignored, an inner vault's root may be spelled in
    // another case than the outer vault's tree spells its folder. A rename
    // through the outer vault still finds the inner tree's row
    void aRenameThroughAnOuterVaultFindsAnInnerTreeSpelledInAnotherCase()
    {
#if defined(Q_OS_WIN) || defined(Q_OS_MACOS)

        Fixture_ f{};
        f.makeFile(u"inner/sub/a.txt"_s);
        f.start();

        if (!f.absolute(u"INNER"_s).isDir()) {
            QSKIP("This file system respects letter case");
        }

        Vault inner(
            f.absolute(u"INNER"_s),
            &f.store,
            Coco::Path(f.snapshotsFolder.path()),
            Coco::Path(f.backupsFolder.path()),
            nullptr);
        auto* inner_model = inner.treeModel();
        QCOMPARE(rowsOf_(inner_model, {}), QStringList({ u"sub"_s }));

        QPersistentModelIndex sub(
            inner_model->indexOf(f.absolute(u"INNER/sub"_s)));
        QCOMPARE(rowsOf_(inner_model, sub), QStringList({ u"a"_s }));

        QVERIFY(
            !f.vault->rename(f.key(u"inner/sub"_s), u"renamed"_s).isEmpty());

        QVERIFY(sub.isValid());
        QCOMPARE(sub.data().toString(), u"renamed"_s);
        QCOMPARE(rowsOf_(inner_model, sub), QStringList({ u"a"_s }));

#else

        QSKIP("Letter case counts in paths on this platform");

#endif
    }

    // Where letter case is ignored, renaming a folder that holds an inner
    // vault's folder by letter case alone leaves the inner vault in place. Its
    // tree's watches, released around the rename, come back
    void aCaseOnlyRenameAboveAnInnerVaultKeepsItsTreeWatching()
    {
#if defined(Q_OS_WIN) || defined(Q_OS_MACOS)

        Fixture_ f{};
        f.makeFile(u"box/inner/sub/a.txt"_s);
        f.start();

        if (!f.absolute(u"BOX"_s).isDir()) {
            QSKIP("This file system respects letter case");
        }

        Vault inner(
            f.absolute(u"box/inner"_s),
            &f.store,
            Coco::Path(f.snapshotsFolder.path()),
            Coco::Path(f.backupsFolder.path()),
            nullptr);
        auto* inner_model = inner.treeModel();
        fetch_(inner_model, {});
        auto sub = inner_model->indexOf(f.absolute(u"box/inner/sub"_s));
        QCOMPARE(rowsOf_(inner_model, sub), QStringList({ u"a"_s }));

        QVERIFY(!f.vault->rename(f.key(u"box"_s), u"BOX"_s).isEmpty());

        f.makeFile(u"BOX/inner/sub/b.txt"_s);

        QTRY_COMPARE(
            rowsOf_(inner_model, sub),
            QStringList({ u"a"_s, u"b"_s }));

#else

        QSKIP("Letter case counts in paths on this platform");

#endif
    }

    // Renaming a folder that holds an inner vault's folder takes the folder
    // with it. Moved there, the inner tree keeps its rows, builds its paths
    // from the new place, and watches its listed folders there
    void aRootMovedWithAFolderAboveItKeepsItsRowsAndWatches()
    {
        Fixture_ f{};
        f.makeFile(u"box/inner/sub/a.txt"_s);
        f.start();

        Vault inner(
            f.absolute(u"box/inner"_s),
            &f.store,
            Coco::Path(f.snapshotsFolder.path()),
            Coco::Path(f.backupsFolder.path()),
            nullptr);
        auto* inner_model = inner.treeModel();
        fetch_(inner_model, {});
        QPersistentModelIndex sub(
            inner_model->indexOf(f.absolute(u"box/inner/sub"_s)));
        QCOMPARE(rowsOf_(inner_model, sub), QStringList({ u"a"_s }));

        QVERIFY(!f.vault->rename(f.key(u"box"_s), u"crate"_s).isEmpty());
        inner_model->moveRoot(f.absolute(u"crate/inner"_s));

        QVERIFY(sub.isValid());
        QCOMPARE(inner_model->pathOf(sub), f.absolute(u"crate/inner/sub"_s));
        QCOMPARE(
            inner_model->indexOf(f.absolute(u"crate/inner/sub"_s)),
            QModelIndex(sub));

        f.makeFile(u"crate/inner/sub/b.txt"_s);

        QTRY_COMPARE(
            rowsOf_(inner_model, sub),
            QStringList({ u"a"_s, u"b"_s }));
    }

    // After a trash the entry's row leaves every tree. The trash itself needs
    // a system trash, so the store is called as Vault::moveToTrash calls it
    // once the disk op is done
    void aRemovalThroughTheStoreLeavesEveryTree()
    {
        Fixture_ f{};
        f.makeFile(u"inner/sub/a.txt"_s);
        f.makeFile(u"inner/b.txt"_s);
        f.start();

        Vault inner(
            f.absolute(u"inner"_s),
            &f.store,
            Coco::Path(f.snapshotsFolder.path()),
            Coco::Path(f.backupsFolder.path()),
            nullptr);
        auto* inner_model = inner.treeModel();
        QCOMPARE(rowsOf_(inner_model, {}), QStringList({ u"sub"_s, u"b"_s }));
        QCOMPARE(f.rows(u"inner"_s), QStringList({ u"sub"_s, u"b"_s }));

        QVERIFY(QDir(f.folder.filePath(u"inner/sub"_s)).removeRecursively());
        f.store.applyRemoval(f.key(u"inner/sub"_s));

        QCOMPARE(rowsOf_(inner_model, {}), QStringList({ u"b"_s }));
        QCOMPARE(f.rows(u"inner"_s), QStringList({ u"b"_s }));
    }

    // The outer vault's rename lets go of the inner tree's watches inside the
    // folder, and a failed one gives them back: a later change inside the
    // folder still shows in the inner tree
    void aFailedRenameThroughAnOuterVaultLeavesTheInnerTreeWatching()
    {
        Fixture_ f{};
        f.makeFile(u"inner/sub/a.txt"_s);
        f.makeFile(u"inner/taken.txt"_s);
        f.start();

        Vault inner(
            f.absolute(u"inner"_s),
            &f.store,
            Coco::Path(f.snapshotsFolder.path()),
            Coco::Path(f.backupsFolder.path()),
            nullptr);
        auto* inner_model = inner.treeModel();
        fetch_(inner_model, {});
        auto sub = inner_model->indexOf(f.absolute(u"inner/sub"_s));
        QCOMPARE(rowsOf_(inner_model, sub), QStringList({ u"a"_s }));

        QVERIFY(
            f.vault->rename(f.key(u"inner/sub"_s), u"taken.txt"_s).isEmpty());

        f.makeFile(u"inner/sub/b.txt"_s);

        QTRY_COMPARE(
            rowsOf_(inner_model, sub),
            QStringList({ u"a"_s, u"b"_s }));
    }
};

QTEST_MAIN(VaultTreeModelTest)

#include "VaultTreeModelTest.moc"
