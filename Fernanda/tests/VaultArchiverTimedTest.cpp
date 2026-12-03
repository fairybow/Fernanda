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
#include <QObject>
#include <QSignalSpy>
#include <QString>
#include <QTemporaryDir>
#include <QTest>
#include <QtTypes>

#include <Coco/Path.h>

#include "core/CoreConstants.h"
#include "core/files/Io.h"
#include "core/files/PathKey.h"
#include "core/vault/VaultArchiver.h"
#include "core/vault/VaultArchives.h"
#include "core/vault/VaultConfig.h"

using namespace Fernanda;
using namespace Qt::StringLiterals;

// When a vault's snapshots are taken (core/vault/VaultArchiver.h): the first
// one SNAPSHOT_MIN_DELAY_MS after the vault opens, and none while they're off.
// Each test waits out that delay, so they're kept apart from the tests of
// what a snapshot holds (VaultArchivesTest).
//
// Qt Test runs every private slot as a test
class VaultArchiverTimedTest : public QObject
{
    Q_OBJECT

private:
    // Time enough past the least delay for a small vault's snapshot to finish
    static constexpr int WAIT_MS_ = SNAPSHOT_MIN_DELAY_MS + 10 * 1000;

    struct Fixture_
    {
        QTemporaryDir folder{};
        QTemporaryDir snapshotsFolder{};
        Coco::Path snapshotsDir{ snapshotsFolder.path() };

        [[nodiscard]] PathKey vault() const
        {
            return PathKey::of(Coco::Path(folder.filePath(u"Novel"_s)));
        }

        void write(const QString& relative, const QByteArray& bytes) const
        {
            QVERIFY(
                Io::write(
                    bytes,
                    Coco::Path(folder.filePath(relative)),
                    Io::CreateDirs::Yes));
        }
    };

private slots:
    // A vault's first snapshot comes soon after it opens, whatever the
    // interval, and the settings page hears that it started and finished
    void aSnapshotIsTakenSoonAfterTheVaultOpens()
    {
        Fixture_ f{};
        f.write(u"Novel/a.txt"_s, "a");

        VaultArchiver archiver(f.vault(), f.snapshotsDir, nullptr);
        QSignalSpy changes(&archiver, &VaultArchiver::changed);

        VaultConfig config{};
        QVERIFY(config.setSnapshotInterval(VaultConfig::MAX_SNAPSHOT_INTERVAL));
        archiver.apply(config);

        QTRY_COMPARE_WITH_TIMEOUT(
            VaultArchives::snapshots(f.snapshotsDir, f.vault()).size(),
            1,
            WAIT_MS_);
        QTRY_VERIFY(!archiver.isRunning());

        QVERIFY(changes.size() >= 2);
        QVERIFY(archiver.lastSnapshotMs() > 0);
        QVERIFY(!archiver.lastSnapshotFailed());
    }

    // With snapshots off, none is taken
    void noSnapshotIsTakenWhileTheyreOff()
    {
        Fixture_ f{};
        f.write(u"Novel/a.txt"_s, "a");

        VaultArchiver archiver(f.vault(), f.snapshotsDir, nullptr);

        VaultConfig config{};
        QVERIFY(config.setSnapshotsEnabled(false));
        archiver.apply(config);

        QTest::qWait(WAIT_MS_);

        QVERIFY(VaultArchives::snapshots(f.snapshotsDir, f.vault()).isEmpty());
        QCOMPARE(archiver.lastSnapshotMs(), qint64(0));
    }
};

QTEST_GUILESS_MAIN(VaultArchiverTimedTest)

#include "VaultArchiverTimedTest.moc"
