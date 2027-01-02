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
#include <QList>
#include <QObject>
#include <QPlainTextDocumentLayout>
#include <QRandomGenerator>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>
#include <QTextCursor>
#include <QTextDocument>
#include <QtTypes>

#include <Coco/Path.h>

#include "core/files/Io.h"
#include "core/files/PathKey.h"
#include "core/files/Zip.h"
#include "core/vault/BufferStore.h"
#include "core/vault/VaultArchiver.h"
#include "core/vault/VaultArchives.h"
#include "models/AbstractFileModel.h"
#include "models/text/TextFileModel.h"

using namespace Fernanda;
using namespace Qt::StringLiterals;

// A vault's backups (core/vault/VaultArchiver.h): what's on screen is saved
// into them, asking again with nothing changed makes nothing, a failure can
// be tried again at once, and a Git hold over the vault holds a backup back
// or stops one running, which then runs when the hold is released. Snapshots
// are off throughout, so nothing here waits on their timer
// (VaultArchiverTimedTest).
//
// Qt Test runs every private slot as a test
class VaultArchiverTest : public QObject
{
    Q_OBJECT

private:
    struct Fixture_
    {
        QTemporaryDir folder{};
        QTemporaryDir rescueFolder{};
        BufferStore store{ Coco::Path(rescueFolder.path()),
                           Coco::Path(rescueFolder.path()) / "recovery",
                           nullptr };
        Coco::Path snapshotsDir{ Coco::Path(folder.path()) / u"snapshots"_s };
        Coco::Path backupsDir{ Coco::Path(folder.path()) / u"backups"_s };

        [[nodiscard]] Coco::Path absolute(const QString& relative) const
        {
            return Coco::Path(folder.filePath(relative));
        }

        [[nodiscard]] PathKey key(const QString& relative) const
        {
            return PathKey::of(absolute(relative));
        }

        [[nodiscard]] PathKey vault() const { return key(u"Novel"_s); }

        void write(const QString& relative, const QByteArray& bytes) const
        {
            QVERIFY(Io::write(bytes, absolute(relative), Io::CreateDirs::Yes));
        }

        // The backups folder's files, sorted
        [[nodiscard]] QStringList backups() const
        {
            auto names = QDir(backupsDir.toQString()).entryList(QDir::Files);
            names.sort();
            return names;
        }
    };

    // Types at the end of a text buffer, as a view's editor would
    static void type_(AbstractFileModel* model, const QString& text)
    {
        auto* text_model = qobject_cast<TextFileModel*>(model);
        QVERIFY(text_model);

        QTextDocument document{};
        document.setDocumentLayout(new QPlainTextDocumentLayout(&document));
        text_model->registerView(&document);

        QTextCursor cursor(&document);
        cursor.movePosition(QTextCursor::End);
        cursor.insertText(text);
    }

    // Waits for the backup asked for to finish
    static void waitForBackup_(const VaultArchiver& archiver)
    {
        QTRY_VERIFY(!archiver.isBackupWaiting() && !archiver.isBackupRunning());
    }

    // The last backup's outcome, or Stopped, which is never kept, when no
    // backup has finished
    [[nodiscard]] static VaultArchives::Outcome
    lastBackupOutcome_(const VaultArchiver& archiver)
    {
        const auto& result = archiver.lastBackupResult();
        return result ? result->outcome : VaultArchives::Outcome::Stopped;
    }

private slots:
    // Unsaved text is saved before the backup, so the backup holds it
    void aBackupHoldsWhatsOnScreen()
    {
        Fixture_ f{};
        f.write(u"Novel/a.txt"_s, "one");

        VaultArchiver archiver(
            f.vault(),
            &f.store,
            f.snapshotsDir,
            f.backupsDir,
            nullptr);

        auto* model = f.store.openModel(
            f.key(u"Novel/a.txt"_s),
            [](const PathKey&, const QByteArray&) { return false; });
        QVERIFY(model);
        type_(model, u" two"_s);

        archiver.backUpNow();
        waitForBackup_(archiver);

        QCOMPARE(f.backups().size(), 1);
        QCOMPARE(
            Zip::readEntry(
                f.backupsDir / f.backups().first(),
                u"Novel/a.txt"_s,
                Qt::CaseSensitive,
                1024)
                .value_or(QByteArray{}),
            QByteArray("one two"));
        QVERIFY(!model->isModified());
        QVERIFY(archiver.lastBackupMs() > 0);
    }

    // Asking again with nothing changed makes nothing, and says so; a change
    // makes a new one
    void aBackupIsMadeOnlyWhenSomethingChanged()
    {
        Fixture_ f{};
        f.write(u"Novel/a.txt"_s, "a");

        VaultArchiver archiver(
            f.vault(),
            &f.store,
            f.snapshotsDir,
            f.backupsDir,
            nullptr);

        archiver.backUpNow();
        waitForBackup_(archiver);
        QCOMPARE(lastBackupOutcome_(archiver), VaultArchives::Outcome::Made);

        archiver.backUpNow();
        waitForBackup_(archiver);
        QCOMPARE(
            lastBackupOutcome_(archiver),
            VaultArchives::Outcome::Unchanged);
        QCOMPARE(f.backups().size(), 1);

        f.write(u"Novel/a.txt"_s, "ab");
        archiver.backUpNow();
        waitForBackup_(archiver);
        QCOMPARE(lastBackupOutcome_(archiver), VaultArchives::Outcome::Made);
        QCOMPARE(f.backups().size(), 2);
    }

    // A failure is reported, and the next backup asked for is tried at once
    void aFailedBackupCanBeTriedAgain()
    {
        Fixture_ f{};

        VaultArchiver archiver(
            f.vault(),
            &f.store,
            f.snapshotsDir,
            f.backupsDir,
            nullptr);

        archiver.backUpNow();
        waitForBackup_(archiver);
        QCOMPARE(lastBackupOutcome_(archiver), VaultArchives::Outcome::Failed);
        QCOMPARE(archiver.lastBackupMs(), qint64(0));

        f.write(u"Novel/a.txt"_s, "a");
        archiver.backUpNow();
        waitForBackup_(archiver);
        QCOMPARE(lastBackupOutcome_(archiver), VaultArchives::Outcome::Made);
        QCOMPARE(f.backups().size(), 1);
    }

    // While Git holds the vault, or a folder holding it, a backup waits, and
    // runs when the hold is released. A hold elsewhere doesn't hold it back
    void aBackupWaitsWhileGitHoldsTheVault_data()
    {
        QTest::addColumn<QString>("held");
        QTest::addColumn<bool>("waits");

        QTest::newRow("the vault") << u"Novel"_s << true;
        QTest::newRow("a folder holding it") << QString{} << true;
        QTest::newRow("a folder in it") << u"Novel/notes"_s << true;
        QTest::newRow("a folder beside it") << u"Other"_s << false;
    }

    void aBackupWaitsWhileGitHoldsTheVault()
    {
        QFETCH(QString, held);
        QFETCH(bool, waits);

        Fixture_ f{};
        f.write(u"Novel/notes/a.txt"_s, "a");
        f.write(u"Other/b.txt"_s, "b");

        VaultArchiver archiver(
            f.vault(),
            &f.store,
            f.snapshotsDir,
            f.backupsDir,
            nullptr);

        auto held_key = f.key(held);
        f.store.holdAtOrUnder(held_key);

        archiver.backUpNow();
        QCOMPARE(archiver.isBackupWaiting(), waits);

        if (waits) {
            QTest::qWait(200);
            QVERIFY(f.backups().isEmpty());
        }

        f.store.releaseAtOrUnder(held_key);
        waitForBackup_(archiver);
        QCOMPARE(f.backups().size(), 1);
    }

    // A hold that begins while a backup runs stops it, leaving nothing, and
    // the backup runs again when the hold is released
    void aHoldStopsARunningBackupWhichRunsAgainAfter()
    {
        Fixture_ f{};

        QByteArray noise(16 * 1024 * 1024, Qt::Uninitialized);
        QRandomGenerator generator(7);
        generator.fillRange(
            reinterpret_cast<quint32*>(noise.data()),
            noise.size() / qsizetype(sizeof(quint32)));
        f.write(u"Novel/big.bin"_s, noise);

        VaultArchiver archiver(
            f.vault(),
            &f.store,
            f.snapshotsDir,
            f.backupsDir,
            nullptr);

        archiver.backUpNow();
        QVERIFY(archiver.isBackupRunning());

        f.store.holdAtOrUnder(f.vault());
        QTRY_VERIFY(!archiver.isBackupRunning());
        QVERIFY(archiver.isBackupWaiting());
        QVERIFY(!archiver.lastBackupResult());

        auto stray = QDir(f.backupsDir.toQString())
                         .entryList(QDir::Files | QDir::Hidden);
        QVERIFY(stray.isEmpty());

        f.store.releaseAtOrUnder(f.vault());
        QTRY_VERIFY_WITH_TIMEOUT(
            !archiver.isBackupWaiting() && !archiver.isBackupRunning(),
            30000);
        QCOMPARE(f.backups().size(), 1);
    }
};

QTEST_MAIN(VaultArchiverTest)

#include "VaultArchiverTest.moc"
