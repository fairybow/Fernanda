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
#include <QFile>
#include <QIODevice>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QObject>
#include <QStandardPaths>
#include <QString>
#include <QTemporaryDir>
#include <QTest>
#include <QtGlobal>

#include <Coco/Path.h>

#include "core/app/AppConfig.h"
#include "core/app/AppDirs.h"
#include "core/dist/Publication.h"

using namespace Qt::StringLiterals;

using Fernanda::AppConfig;
using Fernanda::VaultOrder;

// The app's own settings file (core/app/AppConfig.h): the known-vaults list,
// whose records name folders by any spelling, the Common Vault's three states,
// the vault list's order, Import's starting folder, the rescue copies to tell
// about at the next launch, and what survives a save and a load.
//
// Qt's test mode puts the settings file in a folder of its own, away from the
// real one, and each test starts with no file there. The vault folders are
// temporary folders, which the records only name.
//
// Qt Test runs every private slot as a test
class AppConfigTest : public QObject
{
    Q_OBJECT

private:
    [[nodiscard]] static Coco::Path filePath_()
    {
        return Fernanda::AppDirs::appData() /
               (PUB_APP_NAME_LOWER_QSTRING + u".json"_s);
    }

    // The same folder, spelled differently on every platform
    [[nodiscard]] static Coco::Path otherSpelling_(const Coco::Path& folder)
    {
        return Coco::Path(folder.toQString() + u"/sub/.."_s);
    }

    static void writeFile_(const QJsonObject& root)
    {
        QFile file(filePath_().toQString());
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(QJsonDocument(root).toJson());
    }

    static void removeFile_() { QFile::remove(filePath_().toQString()); }

    static void writeBytes_(const QByteArray& bytes)
    {
        QFile file(filePath_().toQString());
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(bytes);
    }

private slots:
    void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

    void init() { removeFile_(); }

    void cleanupTestCase() { removeFile_(); }

    // --- A file that can't be read ------------------------------------------

    // Moved out of the way, as it was, and the config starts afresh and saves
    void aDamagedFileIsSetAside()
    {
        QByteArray damaged(R"({"vaults":[{"path":"/a")");
        writeBytes_(damaged);

        AppConfig config{};
        config.load();

        QVERIFY(config.recentVaults().isEmpty());
        QVERIFY(!config.isCommonVaultSetUp());
        QVERIFY(config.unreadFile().isEmpty());
        QVERIFY(!filePath_().exists());

        QFile moved(config.damagedFile().toQString());
        QVERIFY(moved.open(QIODevice::ReadOnly));
        QCOMPARE(moved.readAll(), damaged);
        moved.close();
        Coco::purge(config.damagedFile().parent());

        QVERIFY(config.save());

        AppConfig next{};
        next.load();
        QVERIFY(next.damagedFile().isEmpty());
    }

    // A folder in the file's place is there but can't be opened, as a file
    // another program has locked can't be. Nothing is written, and the Common
    // Vault isn't set up again
    void aFileThatCannotBeOpenedIsNotWritten()
    {
        QVERIFY(Coco::mkpath(filePath_()));

        AppConfig config{};
        config.load();

        QCOMPARE(config.unreadFile(), filePath_());
        QVERIFY(config.damagedFile().isEmpty());
        QVERIFY(config.isCommonVaultSetUp());
        QVERIFY(config.commonVaultPath().isEmpty());
        QVERIFY(!config.save());
        QVERIFY(filePath_().isDir());

        QVERIFY(Coco::rmdir(filePath_()));
    }

    // --- Known vaults -------------------------------------------------------

    // A known vault touched by another spelling is bumped, not listed twice,
    // and keeps the spelling it was recorded with
    void touchFindsARecordByAnySpelling()
    {
        QTemporaryDir vault{};
        Coco::Path root(vault.path());
        AppConfig config{};

        config.touchVault(root);
        config.touchVault(otherSpelling_(root));

        QCOMPARE(config.recentVaults(), Coco::PathList({ root }));
    }

    void everyVerbFindsARecordByAnySpelling()
    {
        QTemporaryDir vault{};
        QTemporaryDir elsewhere{};
        Coco::Path root(vault.path());
        Coco::Path moved(elsewhere.path());
        AppConfig config{};
        config.touchVault(root);

        config.setVaultOpen(otherSpelling_(root), true);
        QCOMPARE(config.openVaultPaths(), Coco::PathList({ root }));

        config.renameVault(otherSpelling_(root), moved);
        QCOMPARE(config.recentVaults(), Coco::PathList({ moved }));
        QCOMPARE(config.openVaultPaths(), Coco::PathList({ moved }));

        QVERIFY(config.forgetVault(otherSpelling_(moved)));
        QVERIFY(config.recentVaults().isEmpty());
    }

    // Renamed onto a folder that already has a record, the two are one: the
    // more recent timestamp, and open if either was
    void renameOntoAKnownFolderMerges()
    {
        QTemporaryDir vault{};
        QTemporaryDir elsewhere{};
        Coco::Path root(vault.path());
        Coco::Path moved(elsewhere.path());
        AppConfig config{};

        config.touchVault(moved);
        config.touchVault(root);
        config.setVaultOpen(moved, true);

        config.renameVault(root, otherSpelling_(moved));

        QCOMPARE(
            config.recentVaults(),
            Coco::PathList({ otherSpelling_(moved) }));
        QCOMPARE(
            config.openVaultPaths(),
            Coco::PathList({ otherSpelling_(moved) }));
    }

    // Where letter case is ignored, a folder spelled in another case is the
    // same vault. Elsewhere it's another folder, and another record
    void letterCaseCountsOnlyWhereTheFileSystemsDo()
    {
        QTemporaryDir vault{};
        Coco::Path root(vault.path());
        auto upper = root.parent() / Coco::Path(root.nameQString().toUpper());
        AppConfig config{};

        config.touchVault(root);
        config.touchVault(upper);

#if defined(Q_OS_WIN) || defined(Q_OS_MACOS)

        QCOMPARE(config.recentVaults(), Coco::PathList({ root }));

#else

        QCOMPARE(config.recentVaults().size(), 2);

#endif
    }

    // A file can hold two records for one folder, written before records
    // were compared by key. Loaded, they're one: the newer one's spelling,
    // and open if either was. The next save writes the one
    void loadMergesRecordsForOneFolder()
    {
        QTemporaryDir vault{};
        Coco::Path root(vault.path());
        auto other = otherSpelling_(root);

        QJsonObject older{};
        older[u"path"_s] = root.toQString();
        older[u"lastUsedEpochMs"_s] = 100;
        older[u"open"_s] = true;

        QJsonObject newer{};
        newer[u"path"_s] = other.toQString();
        newer[u"lastUsedEpochMs"_s] = 200;

        QJsonObject file{};
        file[u"vaults"_s] = QJsonArray{ older, newer };
        writeFile_(file);

        AppConfig config{};
        config.load();

        QCOMPARE(config.recentVaults(), Coco::PathList({ other }));
        QCOMPARE(config.openVaultPaths(), Coco::PathList({ other }));

        QVERIFY(config.save());
        AppConfig reloaded{};
        reloaded.load();

        QCOMPARE(reloaded.recentVaults().size(), 1);
    }

    // --- The Common Vault ---------------------------------------------------

    // With no file, the first run hasn't set one up yet
    void theCommonVaultStartsNotSetUp()
    {
        AppConfig config{};
        config.load();

        QVERIFY(!config.isCommonVaultSetUp());
        QVERIFY(config.commonVaultPath().isEmpty());
    }

    // Set, it's saved and loaded as spelled, and it's a known vault
    void aSetCommonVaultIsSavedLoadedAndListed()
    {
        QTemporaryDir vault{};
        Coco::Path root(vault.path());
        AppConfig config{};

        config.setCommonVaultPath(root);
        QCOMPARE(config.recentVaults(), Coco::PathList({ root }));
        QVERIFY(config.save());

        AppConfig reloaded{};
        reloaded.load();

        QVERIFY(reloaded.isCommonVaultSetUp());
        QCOMPARE(reloaded.commonVaultPath(), root);
        QCOMPARE(reloaded.recentVaults(), Coco::PathList({ root }));
    }

    // Unset is a choice that's kept: set up, with no Common Vault. Its record
    // stays
    void anUnsetCommonVaultStaysUnset()
    {
        QTemporaryDir vault{};
        Coco::Path root(vault.path());
        AppConfig config{};
        config.setCommonVaultPath(root);

        config.setCommonVaultPath({});
        QVERIFY(config.save());

        AppConfig reloaded{};
        reloaded.load();

        QVERIFY(reloaded.isCommonVaultSetUp());
        QVERIFY(reloaded.commonVaultPath().isEmpty());
        QCOMPARE(reloaded.recentVaults(), Coco::PathList({ root }));
    }

    // A file naming a Common Vault it doesn't list (edited by hand) lists it
    void loadListsACommonVaultWithNoRecord()
    {
        QTemporaryDir vault{};
        Coco::Path root(vault.path());

        QJsonObject file{};
        file[u"commonVaultPath"_s] = root.toQString();
        writeFile_(file);

        AppConfig config{};
        config.load();

        QCOMPARE(config.recentVaults(), Coco::PathList({ root }));
    }

    // While it's set, the Common Vault can't be removed from the list
    void theCommonVaultCantBeForgotten()
    {
        QTemporaryDir vault{};
        Coco::Path root(vault.path());
        AppConfig config{};
        config.setCommonVaultPath(root);

        QVERIFY(!config.forgetVault(otherSpelling_(root)));
        QCOMPARE(config.recentVaults(), Coco::PathList({ root }));

        config.setCommonVaultPath({});
        QVERIFY(config.forgetVault(root));
        QVERIFY(config.recentVaults().isEmpty());
    }

    // --- The vault list's order ---------------------------------------------

    // Recent until another is chosen, and not written while it's Recent
    void theVaultOrderStartsRecent()
    {
        AppConfig config{};
        config.load();
        QCOMPARE(config.vaultOrder(), VaultOrder::Recent);

        QVERIFY(config.save());
        QFile file(filePath_().toQString());
        QVERIFY(file.open(QIODevice::ReadOnly));
        QVERIFY(!QJsonDocument::fromJson(file.readAll())
                     .object()
                     .contains(u"vaultOrder"_s));
    }

    // Each order survives a save and a load
    void aVaultOrderIsSavedAndLoaded()
    {
        for (auto order : { VaultOrder::NameAscending,
                            VaultOrder::NameDescending,
                            VaultOrder::Recent }) {
            AppConfig config{};
            config.setVaultOrder(order);
            QVERIFY(config.save());

            AppConfig reloaded{};
            reloaded.load();
            QCOMPARE(reloaded.vaultOrder(), order);
        }
    }

    // A name the file doesn't know (edited by hand) reads as Recent
    void anUnknownVaultOrderReadsAsRecent()
    {
        QJsonObject file{};
        file[u"vaultOrder"_s] = u"byColor"_s;
        writeFile_(file);

        AppConfig config{};
        config.load();

        QCOMPARE(config.vaultOrder(), VaultOrder::Recent);
    }

    // --- The new-vault folder ----------------------------------------------

    void theNewVaultFolderStartsAtTheDefault()
    {
        AppConfig config{};
        config.load();
        QCOMPARE(config.newVaultMruDir(), Fernanda::AppDirs::defaultDocs());
    }

    // A folder gone since reads as the default, so the dialogs don't open
    // beside the executable
    void aMissingNewVaultFolderReadsAsTheDefault()
    {
        Coco::Path gone{};

        {
            QTemporaryDir folder{};
            gone = Coco::Path(folder.path());
        }

        AppConfig config{};
        config.setNewVaultMruDir(gone);
        QCOMPARE(config.newVaultMruDir(), Fernanda::AppDirs::defaultDocs());
    }

    // --- Import's starting folder -------------------------------------------

    // Documents until a folder is chosen, and not written while unset
    void theImportFolderStartsAtDocuments()
    {
        AppConfig config{};
        config.load();
        QCOMPARE(config.importMruDir(), Coco::Path::Documents());

        QVERIFY(config.save());
        QFile file(filePath_().toQString());
        QVERIFY(file.open(QIODevice::ReadOnly));
        QVERIFY(!QJsonDocument::fromJson(file.readAll())
                     .object()
                     .contains(u"importMruDir"_s));
    }

    void anImportFolderIsSavedAndLoaded()
    {
        QTemporaryDir folder{};
        Coco::Path chosen(folder.path());

        AppConfig config{};
        config.setImportMruDir(chosen);
        QVERIFY(config.save());

        AppConfig reloaded{};
        reloaded.load();
        QCOMPARE(reloaded.importMruDir(), chosen);
    }

    // A folder gone since (a drive removed) reads as Documents, so the
    // dialog doesn't open beside the executable
    void aMissingImportFolderReadsAsDocuments()
    {
        Coco::Path gone{};

        {
            QTemporaryDir folder{};
            gone = Coco::Path(folder.path());
        }

        AppConfig config{};
        config.setImportMruDir(gone);
        QCOMPARE(config.importMruDir(), Coco::Path::Documents());
    }

    // --- Rescue copies to tell about ----------------------------------------

    void thereAreNoUnseenRescuesAtFirst()
    {
        AppConfig config{};
        config.load();

        QVERIFY(config.unseenRescueFolders().isEmpty());
        QVERIFY(config.unseenRescueFailures().isEmpty());
    }

    // Each folder and file is recorded once, however often it's added
    void unseenRescuesAreSavedAndLoaded()
    {
        QTemporaryDir folder{};
        Coco::Path rescue(folder.path());
        auto failed = rescue / u"lost.txt"_s;

        AppConfig config{};
        config.addUnseenRescueFolder(rescue);
        config.addUnseenRescueFolder(rescue);
        config.addUnseenRescueFailure(failed);
        config.addUnseenRescueFailure(failed);
        QVERIFY(config.save());

        AppConfig reloaded{};
        reloaded.load();
        QCOMPARE(reloaded.unseenRescueFolders(), Coco::PathList({ rescue }));
        QCOMPARE(reloaded.unseenRescueFailures(), Coco::PathList({ failed }));
    }

    // Once told, they're gone from the file
    void clearedUnseenRescuesStayCleared()
    {
        QTemporaryDir folder{};
        Coco::Path rescue(folder.path());

        AppConfig config{};
        config.addUnseenRescueFolder(rescue);
        config.addUnseenRescueFailure(rescue / u"lost.txt"_s);
        QVERIFY(config.save());

        config.clearUnseenRescues();
        QVERIFY(config.save());

        AppConfig reloaded{};
        reloaded.load();
        QVERIFY(reloaded.unseenRescueFolders().isEmpty());
        QVERIFY(reloaded.unseenRescueFailures().isEmpty());
    }
};

QTEST_GUILESS_MAIN(AppConfigTest)

#include "AppConfigTest.moc"
