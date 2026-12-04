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

#include <limits>

#include <QByteArray>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileDevice>
#include <QIODevice>
#include <QList>
#include <QObject>
#include <QRegularExpression>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>
#include <QtTypes>

#include <Coco/Path.h>
#include <Coco/Time.h>

#include "core/files/Io.h"
#include "core/files/PathKey.h"
#include "core/files/Zip.h"
#include "core/vault/VaultArchives.h"

using namespace Fernanda;
using namespace Qt::StringLiterals;

// Zipped copies of whole vaults (core/vault/VaultArchives.h): what an archive
// holds and leaves out, how snapshots are named, listed, and pruned in their
// flat folder, how vaults with one name keep apart, when an unchanged vault
// takes no snapshot, what's left out when a zip can't hold its name or a file
// is too large, when a vault is too large or the disk too full for one, and how
// backups are named and compared with the last.
// Each test works in its own temporary folder.
//
// Archive times are whole seconds an hour from now, fixed for each test, so
// a time written into a name and the one expected can't straddle a second
//
// Qt Test runs every private slot as a test
class VaultArchivesTest : public QObject
{
    Q_OBJECT

private:
    // Large enough that no test comes near pruning, unless it means to
    static constexpr int KEEP_ALL_ = 100;

    struct Fixture_
    {
        QTemporaryDir folder{};

        // The limits every archive in the test keeps to. The real ones are
        // far past anything a test writes, so a test about them sets its own
        VaultArchives::Limits limits{};

        // A whole, even second an hour from now. Even, so a file given this
        // time is stored in a zip with exactly this time
        qint64 baseMs = (Coco::Time::epoch() / 2000 + 1800) * 2000;

        // The base and whole seconds after it
        [[nodiscard]] qint64 at(int seconds) const
        {
            return baseMs + qint64(seconds) * 1000;
        }

        [[nodiscard]] Coco::Path absolute(const QString& relative) const
        {
            return Coco::Path(folder.filePath(relative));
        }

        [[nodiscard]] PathKey key(const QString& relative) const
        {
            return PathKey::of(absolute(relative));
        }

        [[nodiscard]] Coco::Path snapshotsDir() const
        {
            return absolute(u"snapshots"_s);
        }

        [[nodiscard]] Coco::Path backupsDir() const
        {
            return absolute(u"backups"_s);
        }

        // Both archive folders, as VaultArchiver leaves them out
        [[nodiscard]] QList<PathKey> leftOut() const
        {
            return { PathKey::of(snapshotsDir()), PathKey::of(backupsDir()) };
        }

        void write(const QString& relative, const QByteArray& bytes) const
        {
            QVERIFY(Io::write(bytes, absolute(relative), Io::CreateDirs::Yes));
        }

        void makeFolder(const QString& relative) const
        {
            QVERIFY(QDir(folder.path()).mkpath(relative));
        }

        // A snapshot of the vault at relative, taken at takenAtMs
        [[nodiscard]] VaultArchives::Result
        take(const QString& relative, qint64 takenAtMs, int keep) const
        {
            return VaultArchives::takeSnapshot(
                key(relative),
                snapshotsDir(),
                takenAtMs,
                keep,
                leftOut(),
                limits,
                {});
        }

        // A snapshot of "vaults/Novel", taken at takenAtMs
        [[nodiscard]] VaultArchives::Result
        take(qint64 takenAtMs, int keep = KEEP_ALL_) const
        {
            return take(u"vaults/Novel"_s, takenAtMs, keep);
        }

        // A backup of "vaults/Novel", made at madeAtMs and compared with
        // lastBackup
        [[nodiscard]] VaultArchives::Result
        backUp(qint64 madeAtMs, const Coco::Path& lastBackup = {}) const
        {
            return VaultArchives::makeBackup(
                key(u"vaults/Novel"_s),
                backupsDir(),
                madeAtMs,
                lastBackup,
                leftOut(),
                limits,
                {});
        }
    };

    // Each entry of the archive as its name, with "/" after a folder
    [[nodiscard]] static QStringList names_(const Coco::Path& archive)
    {
        QStringList names{};
        auto listed = Zip::listEntries(archive);

        for (const auto& info : listed.value_or(QList<Zip::EntryInfo>{})) {
            names << info.name + (info.isFolder ? u"/"_s : QString{});
        }

        return names;
    }

    // The names of a vault's snapshots, oldest first
    [[nodiscard]] static QStringList
    listed_(const Coco::Path& snapshotsDir, const PathKey& root)
    {
        QStringList names{};

        for (const auto& snapshot :
             VaultArchives::snapshots(snapshotsDir, root)) {
            names << snapshot.path.nameQString();
        }

        return names;
    }

    // The folder's entries, sorted
    [[nodiscard]] static QStringList contents_(const Coco::Path& folder)
    {
        auto names =
            QDir(folder.toQString())
                .entryList(
                    QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot);
        names.sort();
        return names;
    }

    [[nodiscard]] static QString stamp_(qint64 takenAtMs)
    {
        return QDateTime::fromMSecsSinceEpoch(takenAtMs).toString(
            u"yyyy-MM-dd_HH-mm-ss"_s);
    }

    // The tag in a snapshot's name
    [[nodiscard]] static QString tagOf_(const Coco::Path& snapshot)
    {
        static const QRegularExpression pattern(u"_([0-9a-f]{6})\\.zip$"_s);
        return pattern.match(snapshot.nameQString()).captured(1);
    }

    static void setModified_(const Coco::Path& path, qint64 epochMs)
    {
        QFile file(path.toQString());
        QVERIFY(file.open(QIODevice::ReadWrite));
        QVERIFY(file.setFileTime(
            QDateTime::fromMSecsSinceEpoch(epochMs),
            QFileDevice::FileModificationTime));
    }

private slots:
    // Every file and folder, hidden ones and types Fernanda doesn't open
    // included, under a folder named for the vault
    void aSnapshotHoldsTheWholeVault()
    {
        Fixture_ f{};
        f.write(u"vaults/Novel/a.txt"_s, "a");
        f.write(u"vaults/Novel/notes/b.md"_s, "b");
        f.write(u"vaults/Novel/.fernanda/settings.json"_s, "{}");
        f.write(u"vaults/Novel/picture.xyz"_s, "x");
        f.makeFolder(u"vaults/Novel/empty"_s);

        auto result = f.take(f.at(0));

        QCOMPARE(result.outcome, VaultArchives::Outcome::Made);
        QCOMPARE(
            names_(result.archive),
            QStringList(
                { u"Novel/"_s,
                  u"Novel/.fernanda/"_s,
                  u"Novel/.fernanda/settings.json"_s,
                  u"Novel/a.txt"_s,
                  u"Novel/empty/"_s,
                  u"Novel/notes/"_s,
                  u"Novel/notes/b.md"_s,
                  u"Novel/picture.xyz"_s }));
        QCOMPARE(
            Zip::readEntry(
                result.archive,
                u"Novel/notes/b.md"_s,
                Qt::CaseSensitive,
                1024)
                .value_or(QByteArray{}),
            QByteArray("b"));
    }

    // An empty vault is still a folder when unpacked
    void anEmptyVaultIsTakenAsAFolder()
    {
        Fixture_ f{};
        f.makeFolder(u"vaults/Novel"_s);

        auto result = f.take(f.at(0));

        QCOMPARE(result.outcome, VaultArchives::Outcome::Made);
        QCOMPARE(names_(result.archive), QStringList({ u"Novel/"_s }));
    }

    // .git, as a folder or a worktree's file, and every
    // .fernanda/workspace.json, in the vault or in a vault inside it. A file
    // named workspace.json anywhere else is kept
    void aSnapshotLeavesOutGitAndLayoutFiles()
    {
        Fixture_ f{};
        f.write(u"vaults/Novel/a.txt"_s, "a");
        f.write(u"vaults/Novel/.git/config"_s, "c");
        f.write(u"vaults/Novel/.fernanda/workspace.json"_s, "{}");
        f.write(u"vaults/Novel/inner/.git"_s, "gitdir: elsewhere");
        f.write(u"vaults/Novel/inner/.fernanda/workspace.json"_s, "{}");
        f.write(u"vaults/Novel/inner/workspace.json"_s, "{}");

        auto result = f.take(f.at(0));

        QCOMPARE(result.outcome, VaultArchives::Outcome::Made);
        QCOMPARE(
            names_(result.archive),
            QStringList(
                { u"Novel/"_s,
                  u"Novel/.fernanda/"_s,
                  u"Novel/a.txt"_s,
                  u"Novel/inner/"_s,
                  u"Novel/inner/.fernanda/"_s,
                  u"Novel/inner/workspace.json"_s }));
    }

    // A vault that holds Fernanda's archive folders doesn't take its archives
    // into its own: neither a snapshot nor a backup holds either folder
    void anArchiveLeavesOutTheArchiveFolders()
    {
        Fixture_ f{};
        f.write(u"Novel/a.txt"_s, "a");
        f.write(u"Novel/.backups/old.zip"_s, "z");

        auto snapshots_dir = f.absolute(u"Novel/.snapshots"_s);
        auto backups_dir = f.absolute(u"Novel/.backups"_s);
        QList<PathKey> left_out{ PathKey::of(snapshots_dir),
                                 PathKey::of(backups_dir) };

        auto snapshot = VaultArchives::takeSnapshot(
            f.key(u"Novel"_s),
            snapshots_dir,
            f.at(0),
            KEEP_ALL_,
            left_out,
            f.limits,
            {});
        auto backup = VaultArchives::makeBackup(
            f.key(u"Novel"_s),
            backups_dir,
            f.at(1),
            {},
            left_out,
            f.limits,
            {});

        QCOMPARE(snapshot.outcome, VaultArchives::Outcome::Made);
        QCOMPARE(backup.outcome, VaultArchives::Outcome::Made);
        QCOMPARE(
            names_(snapshot.archive),
            QStringList({ u"Novel/"_s, u"Novel/a.txt"_s }));
        QCOMPARE(
            names_(backup.archive),
            QStringList({ u"Novel/"_s, u"Novel/a.txt"_s }));
    }

    // A folder linked into the vault isn't followed. Windows makes a shortcut
    // file for QFile::link, not a link, so this runs elsewhere
    void aSnapshotLeavesOutLinkedFolders()
    {
#ifdef Q_OS_WIN
        QSKIP("QFile::link makes a shortcut on Windows");
#else
        Fixture_ f{};
        f.write(u"vaults/Novel/a.txt"_s, "a");
        f.write(u"elsewhere/b.txt"_s, "b");

        QVERIFY(
            QFile::link(
                f.absolute(u"elsewhere"_s).toQString(),
                f.absolute(u"vaults/Novel/linked"_s).toQString()));

        auto result = f.take(f.at(0));

        QCOMPARE(result.outcome, VaultArchives::Outcome::Made);
        QCOMPARE(
            names_(result.archive),
            QStringList({ u"Novel/"_s, u"Novel/a.txt"_s }));
#endif
    }

    // Named for the vault, the time, and a six-digit tag, in the snapshots
    // folder itself. A second snapshot in the same second is numbered
    void aSnapshotIsNamedForItsVaultTimeAndTag()
    {
        Fixture_ f{};
        f.write(u"vaults/Novel/a.txt"_s, "a");

        auto taken_at = f.at(0);
        auto first = f.take(taken_at);

        f.write(u"vaults/Novel/a.txt"_s, "ab");
        auto second = f.take(taken_at);

        auto tag = tagOf_(first.archive);
        auto expected = u"Novel_snapshot_"_s + stamp_(taken_at) + u'_' + tag;

        QCOMPARE(tag.size(), 6);
        QCOMPARE(first.archive.parent(), f.snapshotsDir());
        QCOMPARE(first.archive.nameQString(), expected + u".zip"_s);
        QCOMPARE(second.archive.nameQString(), expected + u" 1.zip"_s);
    }

    // Two vaults with one name get different tags, so each is pruned only to
    // its own count
    void vaultsWithOneNameKeepTheirOwnSnapshots()
    {
        Fixture_ f{};
        f.write(u"one/Novel/a.txt"_s, "a");
        f.write(u"two/Novel/a.txt"_s, "a");

        for (auto i = 0; i < 3; ++i) {
            f.write(u"one/Novel/a.txt"_s, QByteArray(i + 2, 'a'));
            f.write(u"two/Novel/a.txt"_s, QByteArray(i + 2, 'a'));

            QCOMPARE(
                f.take(u"one/Novel"_s, f.at(i), 2).outcome,
                VaultArchives::Outcome::Made);
            QCOMPARE(
                f.take(u"two/Novel"_s, f.at(i), 2).outcome,
                VaultArchives::Outcome::Made);
        }

        auto one =
            VaultArchives::snapshots(f.snapshotsDir(), f.key(u"one/Novel"_s));
        auto two =
            VaultArchives::snapshots(f.snapshotsDir(), f.key(u"two/Novel"_s));

        QCOMPARE(one.size(), 2);
        QCOMPARE(two.size(), 2);
        QVERIFY(tagOf_(one.last().path) != tagOf_(two.last().path));
        QCOMPARE(contents_(f.snapshotsDir()).size(), 4);
    }

    // A vault moved elsewhere, even under the same name, has a new tag: its
    // older snapshots aren't its own any more, and are never pruned
    void aMovedVaultLeavesItsSnapshotsBehind()
    {
        Fixture_ f{};
        f.write(u"vaults/Novel/a.txt"_s, "a");

        auto old_snapshot = f.take(f.at(0), 1).archive;

        QVERIFY(
            QDir().rename(
                f.absolute(u"vaults"_s).toQString(),
                f.absolute(u"moved"_s).toQString()));

        QVERIFY(listed_(f.snapshotsDir(), f.key(u"moved/Novel"_s)).isEmpty());

        f.write(u"moved/Novel/a.txt"_s, "ab");
        QCOMPARE(
            f.take(u"moved/Novel"_s, f.at(1), 1).outcome,
            VaultArchives::Outcome::Made);
        f.write(u"moved/Novel/a.txt"_s, "abc");
        QCOMPARE(
            f.take(u"moved/Novel"_s, f.at(2), 1).outcome,
            VaultArchives::Outcome::Made);

        QVERIFY(old_snapshot.exists());
        QCOMPARE(listed_(f.snapshotsDir(), f.key(u"moved/Novel"_s)).size(), 1);
    }

    // Oldest first, by the time in the name and then the number. Only the
    // vault's own name and tag count: another vault's snapshots, and files
    // Fernanda didn't name, aren't listed
    void snapshotsAreListedOldestFirst()
    {
        Fixture_ f{};
        f.write(u"vaults/Novel/a.txt"_s, "a");

        auto real = f.take(f.at(0)).archive;
        auto tag = tagOf_(real);
        QVERIFY(Coco::remove(real));

        auto other_tag = tag == u"000000"_s ? u"111111"_s : u"000000"_s;

        auto name = [&tag](const QString& stamp, const QString& rest) {
            return u"Novel_snapshot_"_s + stamp + u'_' + tag + rest;
        };

        f.write(
            u"snapshots/"_s + name(u"2026-01-02_10-00-00"_s, u".zip"_s),
            {});
        f.write(
            u"snapshots/"_s + name(u"2026-01-01_10-00-00"_s, u" 2.zip"_s),
            {});
        f.write(
            u"snapshots/"_s + name(u"2026-01-01_10-00-00"_s, u".zip"_s),
            {});
        f.write(
            u"snapshots/"_s + name(u"2026-01-01_10-00-00"_s, u" 1.zip"_s),
            {});
        f.write(
            u"snapshots/"_s + name(u"2026-13-01_10-00-00"_s, u".zip"_s),
            {});
        f.write(
            u"snapshots/Book_snapshot_2026-01-01_10-00-00_"_s + tag + u".zip"_s,
            {});
        f.write(
            u"snapshots/Novel_snapshot_2026-01-01_10-00-00_"_s + other_tag +
                u".zip"_s,
            {});
        f.write(u"snapshots/notes.txt"_s, {});

        QCOMPARE(
            listed_(f.snapshotsDir(), f.key(u"vaults/Novel"_s)),
            QStringList(
                { name(u"2026-01-01_10-00-00"_s, u".zip"_s),
                  name(u"2026-01-01_10-00-00"_s, u" 1.zip"_s),
                  name(u"2026-01-01_10-00-00"_s, u" 2.zip"_s),
                  name(u"2026-01-02_10-00-00"_s, u".zip"_s) }));
    }

    // The vault's oldest go until keep are left; nothing but its own
    // snapshots is touched, and at least one is always kept
    void pruningKeepsTheNewest()
    {
        Fixture_ f{};
        f.write(u"vaults/Novel/a.txt"_s, "a");

        auto real = f.take(f.at(0)).archive;
        auto tag = tagOf_(real);
        QVERIFY(Coco::remove(real));

        auto name = [&tag](const QString& stamp) {
            return u"Novel_snapshot_"_s + stamp + u'_' + tag + u".zip"_s;
        };

        f.write(u"snapshots/"_s + name(u"2026-01-01_10-00-00"_s), {});
        f.write(u"snapshots/"_s + name(u"2026-01-02_10-00-00"_s), {});
        f.write(u"snapshots/"_s + name(u"2026-01-03_10-00-00"_s), {});
        f.write(
            u"snapshots/Book_snapshot_2026-01-01_10-00-00_abcdef.zip"_s,
            {});
        f.write(u"snapshots/keep me.txt"_s, {});

        auto root = f.key(u"vaults/Novel"_s);

        QVERIFY(VaultArchives::pruneSnapshots(f.snapshotsDir(), root, 2));
        QCOMPARE(
            contents_(f.snapshotsDir()),
            QStringList(
                { u"Book_snapshot_2026-01-01_10-00-00_abcdef.zip"_s,
                  name(u"2026-01-02_10-00-00"_s),
                  name(u"2026-01-03_10-00-00"_s),
                  u"keep me.txt"_s }));

        QVERIFY(VaultArchives::pruneSnapshots(f.snapshotsDir(), root, 0));
        QCOMPARE(
            listed_(f.snapshotsDir(), root),
            QStringList({ name(u"2026-01-03_10-00-00"_s) }));
    }

    // Each snapshot taken prunes the vault's to keep
    void takingASnapshotPrunes()
    {
        Fixture_ f{};

        QStringList taken{};

        for (auto i = 0; i < 3; ++i) {
            f.write(u"vaults/Novel/a.txt"_s, QByteArray(i + 1, 'a'));
            auto result = f.take(f.at(i), 2);

            QCOMPARE(result.outcome, VaultArchives::Outcome::Made);
            taken << result.archive.nameQString();
        }

        QCOMPARE(
            listed_(f.snapshotsDir(), f.key(u"vaults/Novel"_s)),
            QStringList({ taken.at(1), taken.at(2) }));
    }

    // A vault that holds what its newest snapshot holds takes no snapshot.
    // Each row changes the vault, or doesn't, between two snapshots. Only
    // bytes count, not times: "touched" gives a.txt another time and the same
    // bytes; "later" and "earlier" rewrite it at the same size with a time
    // after or before the first, as an edit or a sync keeping another
    // computer's time would; "same time" rewrites it at the same size and
    // gives it back its first time, as an edit within a zip's two-second
    // step can look
    void anUnchangedVaultTakesNoSnapshot_data()
    {
        QTest::addColumn<QString>("change");
        QTest::addColumn<bool>("taken");

        QTest::newRow("nothing") << u"nothing"_s << false;
        QTest::newRow("layout file") << u"layout"_s << false;
        QTest::newRow("touched") << u"touched"_s << false;
        QTest::newRow("later") << u"later"_s << true;
        QTest::newRow("earlier") << u"earlier"_s << true;
        QTest::newRow("same time") << u"same"_s << true;
        QTest::newRow("file grown") << u"grown"_s << true;
        QTest::newRow("file added") << u"added"_s << true;
        QTest::newRow("file removed") << u"removed"_s << true;
        QTest::newRow("folder added") << u"folder"_s << true;
    }

    void anUnchangedVaultTakesNoSnapshot()
    {
        QFETCH(QString, change);
        QFETCH(bool, taken);

        Fixture_ f{};
        auto a = f.absolute(u"vaults/Novel/a.txt"_s);

        f.write(u"vaults/Novel/a.txt"_s, "abc");
        f.write(u"vaults/Novel/b.txt"_s, "b");
        f.write(u"vaults/Novel/.fernanda/workspace.json"_s, "{}");
        setModified_(a, f.at(-10));

        QCOMPARE(f.take(f.at(0)).outcome, VaultArchives::Outcome::Made);

        if (change == u"layout"_s) {
            f.write(u"vaults/Novel/.fernanda/workspace.json"_s, "{ }");
        } else if (change == u"touched"_s) {
            setModified_(a, f.at(100));
        } else if (change == u"same"_s) {
            f.write(u"vaults/Novel/a.txt"_s, "xyz");
            setModified_(a, f.at(-10));
        } else if (change == u"later"_s) {
            f.write(u"vaults/Novel/a.txt"_s, "xyz");
            setModified_(a, f.at(1));
        } else if (change == u"earlier"_s) {
            f.write(u"vaults/Novel/a.txt"_s, "xyz");
            setModified_(a, f.at(-100));
        } else if (change == u"grown"_s) {
            f.write(u"vaults/Novel/a.txt"_s, "abcd");
        } else if (change == u"added"_s) {
            f.write(u"vaults/Novel/c.txt"_s, "c");
        } else if (change == u"removed"_s) {
            QVERIFY(
                QFile::remove(f.absolute(u"vaults/Novel/b.txt"_s).toQString()));
        } else if (change == u"folder"_s) {
            f.makeFolder(u"vaults/Novel/empty"_s);
        }

        QCOMPARE(
            f.take(f.at(2)).outcome,
            taken ? VaultArchives::Outcome::Made
                  : VaultArchives::Outcome::Unchanged);
    }

    // A file with a time a zip reads back wrong doesn't make every snapshot a
    // new one: a time before 1980, which a zip can't hold, or one in the hour
    // repeated when daylight saving time ends (2026-11-01, 1:30 EDT, which
    // reads back wrong where that hour repeats)
    void anOddFileTimeTakesNoExtraSnapshot_data()
    {
        QTest::addColumn<qint64>("modifiedMs");

        QTest::newRow("before 1980")
            << QDateTime(QDate(1975, 1, 1), QTime(12, 0)).toMSecsSinceEpoch();
        QTest::newRow("repeated hour") << qint64(1793511000) * 1000;
    }

    void anOddFileTimeTakesNoExtraSnapshot()
    {
        QFETCH(qint64, modifiedMs);

        Fixture_ f{};
        f.write(u"vaults/Novel/a.txt"_s, "a");
        setModified_(f.absolute(u"vaults/Novel/a.txt"_s), modifiedMs);

        QCOMPARE(f.take(f.at(0)).outcome, VaultArchives::Outcome::Made);
        QCOMPARE(f.take(f.at(2)).outcome, VaultArchives::Outcome::Unchanged);
    }

    // A file or folder whose name a zip can't hold, one with a "\" in it, is
    // left out and reported, and the rest of the vault is still taken. A
    // folder is reported once, for everything in it
    void aNameAZipCantHoldIsSkipped()
    {
#ifdef Q_OS_WIN
        QSKIP("Windows file names can't hold a backslash");
#endif
        Fixture_ f{};
        f.write(u"vaults/Novel/a.txt"_s, "a");
        f.write(u"vaults/Novel/b\\c.txt"_s, "b");
        f.write(u"vaults/Novel/d\\e/f.txt"_s, "f");

        auto result = f.take(f.at(0));

        QCOMPARE(result.outcome, VaultArchives::Outcome::Made);
        QCOMPARE(
            names_(result.archive),
            QStringList({ u"Novel/"_s, u"Novel/a.txt"_s }));
        QCOMPARE(result.skipped.size(), 2);
        QCOMPARE(result.skipped.at(0).path, u"b\\c.txt"_s);
        QVERIFY(!result.skipped.at(0).isFolder);
        QCOMPARE(result.skipped.at(1).path, u"d\\e"_s);
        QVERIFY(result.skipped.at(1).isFolder);
        QCOMPARE(
            result.skipped.at(0).reason,
            VaultArchives::SkipReason::UnzippableName);

        // Still reported when nothing else changed
        auto unchanged = f.take(f.at(2));
        QCOMPARE(unchanged.outcome, VaultArchives::Outcome::Unchanged);
        QCOMPARE(unchanged.skipped.size(), 2);
    }

    // A vault folder named as a drive would be ("a:b") can't be an archive's
    // top folder, which goes by "Vault" instead. The archive keeps the vault's
    // name
    void aVaultNameAZipCantHoldIsTakenAsVault()
    {
#ifdef Q_OS_WIN
        QSKIP("Windows file names can't hold a colon");
#endif
        Fixture_ f{};
        f.write(u"vaults/a:b/x.txt"_s, "x");

        auto result = f.take(u"vaults/a:b"_s, f.at(0), KEEP_ALL_);

        QCOMPARE(result.outcome, VaultArchives::Outcome::Made);
        QVERIFY(result.archive.nameQString().startsWith(u"a:b_snapshot_"_s));
        QCOMPARE(
            names_(result.archive),
            QStringList({ u"Vault/"_s, u"Vault/x.txt"_s }));
    }

    // A file over the file limit is left out and reported, and doesn't count
    // toward the vault's size; the rest of the vault is still taken
    void aFileOverTheLimitIsSkipped()
    {
        Fixture_ f{};
        f.limits.maxFileBytes = 10;
        f.limits.maxVaultBytes = 10;
        f.write(u"vaults/Novel/a.txt"_s, "small");
        f.write(u"vaults/Novel/sub/large.bin"_s, QByteArray(20, 'x'));

        auto result = f.take(f.at(0));

        QCOMPARE(result.outcome, VaultArchives::Outcome::Made);
        QCOMPARE(
            names_(result.archive),
            QStringList({ u"Novel/"_s, u"Novel/a.txt"_s, u"Novel/sub/"_s }));
        QCOMPARE(result.bytes, qint64(5));
        QCOMPARE(result.skipped.size(), 1);
        QCOMPARE(result.skipped.at(0).path, u"sub/large.bin"_s);
        QVERIFY(!result.skipped.at(0).isFolder);
        QCOMPARE(
            result.skipped.at(0).reason,
            VaultArchives::SkipReason::TooLarge);
    }

    // A vault over the vault limit gets no snapshot and no backup, and its
    // size is reported
    void aVaultOverTheLimitIsntArchived()
    {
        Fixture_ f{};
        f.limits.maxVaultBytes = 10;
        f.write(u"vaults/Novel/a.txt"_s, "123456");
        f.write(u"vaults/Novel/b.txt"_s, "123456");

        auto snapshot = f.take(f.at(0));
        auto backup = f.backUp(f.at(0));

        QCOMPARE(snapshot.outcome, VaultArchives::Outcome::TooLarge);
        QCOMPARE(snapshot.bytes, qint64(12));
        QVERIFY(snapshot.archive.isEmpty());
        QCOMPARE(backup.outcome, VaultArchives::Outcome::TooLarge);
        QVERIFY(contents_(f.snapshotsDir()).isEmpty());
        QVERIFY(contents_(f.backupsDir()).isEmpty());
    }

    // With too little room left on the disk, nothing is written. An unchanged
    // vault needs no room, so it's still found unchanged
    void aFullDiskGetsNoArchive()
    {
        Fixture_ f{};
        f.write(u"vaults/Novel/a.txt"_s, "a");
        QCOMPARE(f.take(f.at(0)).outcome, VaultArchives::Outcome::Made);

        f.limits.minFreeBytes = std::numeric_limits<qint64>::max() / 2;
        QCOMPARE(f.take(f.at(2)).outcome, VaultArchives::Outcome::Unchanged);

        f.write(u"vaults/Novel/a.txt"_s, "ab");
        QCOMPARE(f.take(f.at(4)).outcome, VaultArchives::Outcome::NoRoom);
        QCOMPARE(f.backUp(f.at(4)).outcome, VaultArchives::Outcome::NoRoom);
        QCOMPARE(contents_(f.snapshotsDir()).size(), 1);
        QVERIFY(contents_(f.backupsDir()).isEmpty());
    }

    // A stopped snapshot leaves no archive, and prunes nothing
    void aStoppedSnapshotLeavesNothing()
    {
        Fixture_ f{};
        f.write(u"vaults/Novel/a.txt"_s, "a");

        auto first = f.take(f.at(0), 1);
        f.write(u"vaults/Novel/a.txt"_s, "ab");

        auto stopped = VaultArchives::takeSnapshot(
            f.key(u"vaults/Novel"_s),
            f.snapshotsDir(),
            f.at(1),
            1,
            f.leftOut(),
            f.limits,
            [] { return true; });

        QCOMPARE(stopped.outcome, VaultArchives::Outcome::Stopped);
        QVERIFY(stopped.archive.isEmpty());
        QCOMPARE(
            contents_(f.snapshotsDir()),
            QStringList({ first.archive.nameQString() }));
    }

    // A vault folder that isn't there fails, and makes no archive folder
    void aMissingVaultFails()
    {
        Fixture_ f{};

        QCOMPARE(f.take(f.at(0)).outcome, VaultArchives::Outcome::Failed);
        QCOMPARE(f.backUp(f.at(0)).outcome, VaultArchives::Outcome::Failed);
        QVERIFY(!f.snapshotsDir().exists());
        QVERIFY(!f.backupsDir().exists());
    }

    // Named for the vault and the time, with no tag, in the backups folder
    // itself. A second backup in the same second is numbered
    void aBackupIsNamedForItsVaultAndTime()
    {
        Fixture_ f{};
        f.write(u"vaults/Novel/a.txt"_s, "a");

        auto made_at = f.at(0);
        auto first = f.backUp(made_at);
        auto second = f.backUp(made_at);
        auto expected = u"Novel_backup_"_s + stamp_(made_at);

        QCOMPARE(first.outcome, VaultArchives::Outcome::Made);
        QCOMPARE(first.archive.parent(), f.backupsDir());
        QCOMPARE(first.archive.nameQString(), expected + u".zip"_s);
        QCOMPARE(second.archive.nameQString(), expected + u" 1.zip"_s);
        QCOMPARE(
            names_(first.archive),
            QStringList({ u"Novel/"_s, u"Novel/a.txt"_s }));
    }

    // A backup compared with the last finds nothing changed, and makes
    // nothing; a change, or a last backup that's gone, makes one. Backups are
    // never pruned
    void aBackupIsMadeOnlyWhenTheVaultChanged()
    {
        Fixture_ f{};
        f.write(u"vaults/Novel/a.txt"_s, "a");

        auto first = f.backUp(f.at(0));
        QCOMPARE(first.outcome, VaultArchives::Outcome::Made);

        auto unchanged = f.backUp(f.at(2), first.archive);
        QCOMPARE(unchanged.outcome, VaultArchives::Outcome::Unchanged);
        QVERIFY(unchanged.archive.isEmpty());

        f.write(u"vaults/Novel/a.txt"_s, "ab");
        auto second = f.backUp(f.at(4), first.archive);
        QCOMPARE(second.outcome, VaultArchives::Outcome::Made);

        QVERIFY(Coco::remove(second.archive));
        auto third = f.backUp(f.at(6), second.archive);
        QCOMPARE(third.outcome, VaultArchives::Outcome::Made);

        QCOMPARE(
            contents_(f.backupsDir()),
            QStringList(
                { first.archive.nameQString(), third.archive.nameQString() }));
    }
};

QTEST_GUILESS_MAIN(VaultArchivesTest)

#include "VaultArchivesTest.moc"
