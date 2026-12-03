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

#pragma once

#include <algorithm>
#include <functional>
#include <optional>

#include <QByteArray>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QHash>
#include <QList>
#include <QRegularExpression>
#include <QString>
#include <QtMinMax>
#include <QtTypes>

#include <Coco/Debug.h>
#include <Coco/Path.h>

#include "core/CoreConstants.h"
#include "core/files/PathKey.h"
#include "core/files/UniqueChildPath.h"
#include "core/files/Zip.h"
#include "core/vault/VaultDotDir.h"

// Zipped copies of whole vaults, as stateless free functions: snapshots, taken
// on a schedule and pruned, and backups, made when the user asks and never
// deleted. Nothing here keeps state or a timer; a caller decides when to make
// one and passes the time. takeSnapshot and makeBackup take only paths, so
// they can run on a thread of their own.
//
// Backups go flat in a folder of their own that every vault shares, each
// named for its vault and the local time it was made
// ("Novel_backup_2026-12-02_15-27-00.zip"), with a number after the time if
// that name is taken. Nothing reads them back but the user.
//
// Snapshots go flat in one folder that every vault shares. Each is named for
// its vault, the local time it was taken, and a tag made from the vault's
// folder path ("Novel_snapshot_2026-12-02_15-27-00_3f9a1c.zip"), with a number
// after the tag if that name is taken. A vault's snapshots are the ones with
// its name and its tag, so two vaults with one name never prune each other's.
// Nothing records where a vault was: a vault moved or renamed gets a new tag,
// and its older snapshots stay in the folder, never pruned.
//
// A snapshot's age is read from its name, not from the file's modified time,
// which a copy changes. In the hour repeated when daylight saving time ends,
// two snapshots taken an hour apart can read as the other's age
namespace Fernanda::VaultArchives {

using namespace Qt::StringLiterals;

// One of a vault's snapshots: where it is, and when it was taken, to the
// second, as its name says. number is 0, or the number a taken name was given
struct Snapshot
{
    Coco::Path path{};
    qint64 takenAtMs = 0;
    int number = 0;
};

enum class Outcome
{
    Made,
    Unchanged,
    Stopped,
    Failed
};

struct Result
{
    Outcome outcome = Outcome::Failed;

    // The new archive, when one was made
    Coco::Path archive{};
};

namespace Internal {

inline const QString STAMP_FORMAT_ = u"yyyy-MM-dd_HH-mm-ss"_s;

// A snapshot as its file name gives it, with the vault name and tag that say
// whose it is
struct NamedSnapshot_
{
    Snapshot snapshot{};
    QString vaultName{};
    QString tag{};
};

// The name a vault goes by in its archives: its folder's name. A vault at the
// root of a drive has none, and goes by "Vault"
[[nodiscard]] inline QString vaultName_(const PathKey& root)
{
    auto name = root.path().nameQString();
    return name.isEmpty() ? u"Vault"_s : name;
}

// Six hex digits of the SHA-1 of the vault's path. qHash won't do: it's
// seeded differently each run, and the tag has to last between runs. App
// resolves a vault's root before making its key, so one folder is always
// spelled one way and has one tag
[[nodiscard]] inline QString tag_(const PathKey& root)
{
    auto hash = QCryptographicHash::hash(
        root.path().prettyQString().toUtf8(),
        QCryptographicHash::Sha1);

    return QString::fromLatin1(hash.toHex().left(6));
}

// The snapshot a file name names, or nothing if Fernanda didn't name it.
// Read from the end, so a vault name with underscores in it still parses
[[nodiscard]] inline std::optional<NamedSnapshot_>
snapshotNamed_(const Coco::Path& path)
{
    static const QRegularExpression pattern(
        uR"(^(.+)_snapshot_(\d{4}-\d{2}-\d{2}_\d{2}-\d{2}-\d{2})_([0-9a-f]{6})(?: (\d+))?\.zip$)"_s);

    auto match = pattern.match(path.nameQString());

    if (!match.hasMatch()) {
        return std::nullopt;
    }

    auto taken_at = QDateTime::fromString(match.captured(2), STAMP_FORMAT_);

    if (!taken_at.isValid()) {
        return std::nullopt;
    }

    auto number = match.hasCaptured(4) ? match.captured(4).toInt() : 0;

    return NamedSnapshot_{
        Snapshot{ path, taken_at.toMSecsSinceEpoch(), number },
        match.captured(1),
        match.captured(3)
    };
}

// A vault's own layout file (.fernanda/workspace.json, in the vault or in a
// vault inside it) is left out of archives. It changes with every tab, scroll,
// and window move, so keeping it would make every snapshot a new one, and it
// holds only how this machine last showed the vault
[[nodiscard]] inline bool isLayoutFile_(const QFileInfo& file)
{
    if (file.fileName() != QString::fromLatin1(WORKSPACE_FILE_NAME)) {
        return false;
    }

    Coco::Path folder(file.absolutePath());
    return folder == vaultDotDir(folder.parent());
}

// Does a file's modified time match the one its entry was stored with? A zip
// keeps times to an even second, rounding down, so the file's own time may be
// one second past the stored one
[[nodiscard]] inline bool isSameStoredTime_(qint64 fileSecs, qint64 storedSecs)
{
    auto difference = fileSecs - storedSecs;
    return difference == 0 || difference == 1;
}

} // namespace Internal

// The vault's snapshots in the folder, oldest first: those with its name and
// tag. Anything else there (another vault's snapshots, a file the user put
// there) isn't counted
[[nodiscard]] inline QList<Snapshot>
snapshots(const Coco::Path& snapshotsDir, const PathKey& root)
{
    QList<Snapshot> result{};

    if (!snapshotsDir.isDir()) {
        return result;
    }

    auto name = Internal::vaultName_(root);
    auto tag = Internal::tag_(root);

    for (const auto& path : Coco::filePaths(snapshotsDir)) {
        auto named = Internal::snapshotNamed_(path);

        if (named && named->vaultName == name && named->tag == tag) {
            result << named->snapshot;
        }
    }

    std::sort(
        result.begin(),
        result.end(),
        [](const Snapshot& a, const Snapshot& b) {
            if (a.takenAtMs != b.takenAtMs) {
                return a.takenAtMs < b.takenAtMs;
            }

            return a.number < b.number;
        });

    return result;
}

// What an archive of the vault holds, sorted by name: every file and folder in
// the vault, hidden ones included, under a top folder named for the vault, so
// unpacking an archive gives back a folder, even for an empty vault. Left out:
//   - .git, a folder or a worktree's file: a repository keeps its own history,
//     and can be far larger than the writing in it
//   - each .fernanda/workspace.json (Internal::isLayoutFile_)
//   - folders linked into the vault (symlinks and junctions), which can lead
//     anywhere, back into the vault included
//   - the folders in leftOut, where Fernanda keeps its archives, if the vault
//     holds them
//   - anything that isn't a file or folder, such as a link to nothing
[[nodiscard]] inline QList<Zip::Entry>
entries(const PathKey& root, const QList<PathKey>& leftOut)
{
    QList<Zip::Entry> result{};

    struct Pending_
    {
        Coco::Path folder{};
        QString name{};
    };

    auto top_name = Internal::vaultName_(root);
    result << Zip::Entry{ root.path(), top_name, true };

    QList<Pending_> pending{
        { root.path(), top_name }
    };

    while (!pending.isEmpty()) {
        auto current = pending.takeLast();

        QDirIterator it(
            current.folder.toQString(),
            QDir::Dirs | QDir::Files | QDir::Hidden | QDir::NoDotAndDotDot);

        while (it.hasNext()) {
            it.next();
            auto info = it.fileInfo();
            auto name = current.name + u'/' + info.fileName();
            Coco::Path path(it.filePath());

            if (info.fileName() == u".git"_s) {
                continue;
            }

            if (info.isDir()) {
                if (info.isSymLink() || info.isJunction()) {
                    continue;
                }

                if (leftOut.contains(PathKey::of(path))) {
                    continue;
                }

                result << Zip::Entry{ path, name, true };
                pending << Pending_{ path, name };
                continue;
            }

            if (!info.isFile() || Internal::isLayoutFile_(info)) {
                continue;
            }

            result << Zip::Entry{ path, name, false };
        }
    }

    std::sort(
        result.begin(),
        result.end(),
        [](const Zip::Entry& a, const Zip::Entry& b) {
            return a.name < b.name;
        });

    return result;
}

// Would an archive of these entries hold what the archive does? The same files
// and folders, and each file the same size, with the modified time its entry
// was stored with. Folders' times aren't compared: adding, removing, or
// renaming inside one shows in the names. An archive that can't be read isn't
// the same
[[nodiscard]] inline bool
isUnchanged(const QList<Zip::Entry>& entries, const Coco::Path& archive)
{
    auto listed = Zip::listEntries(archive);

    if (!listed || listed->size() != entries.size()) {
        return false;
    }

    QHash<QString, Zip::EntryInfo> by_name{};

    for (const auto& info : *listed) {
        by_name.insert(info.name, info);
    }

    for (const auto& entry : entries) {
        auto it = by_name.constFind(entry.name);

        if (it == by_name.constEnd() || it->isFolder != entry.isFolder) {
            return false;
        }

        if (entry.isFolder) {
            continue;
        }

        QFileInfo source(entry.source.toQString());
        auto modified_secs = entry.source.lastModifiedEpochMs() / 1000;

        if (source.size() != it->size ||
            !Internal::isSameStoredTime_(modified_secs, it->modifiedSecs)) {
            return false;
        }
    }

    return true;
}

namespace Internal {

// Writes the archive of the vault's entries, unless the vault holds what
// compareWith does (isUnchanged). compareWith may be empty, or name an
// archive that's gone: then the archive is written
[[nodiscard]] inline Result writeArchive_(
    const PathKey& root,
    const Coco::Path& folder,
    const QString& baseName,
    const Coco::Path& compareWith,
    const QList<PathKey>& leftOut,
    const std::function<bool()>& isCancelled)
{
    if (!root.path().isDir()) {
        WARN("Vault folder {} not found for an archive!", root.path());
        return {};
    }

    if (!Coco::mkpath(folder)) {
        WARN("Failed to make the archives folder {}!", folder);
        return {};
    }

    auto vault_entries = entries(root, leftOut);

    if (!compareWith.isEmpty() && isUnchanged(vault_entries, compareWith)) {
        return { Outcome::Unchanged, {} };
    }

    auto archive = uniqueChildPath(folder, baseName, u".zip"_s);

    if (!Zip::write(archive, vault_entries, isCancelled)) {
        auto stopped = isCancelled && isCancelled();
        return { stopped ? Outcome::Stopped : Outcome::Failed, {} };
    }

    return { Outcome::Made, archive };
}

} // namespace Internal

// Deletes the vault's oldest snapshots in the folder until keep are left (at
// least one). Deleted outright, not sent to the trash: they're copies, and the
// trash would fill with them. Only the vault's own snapshots are counted or
// deleted. False if one couldn't be deleted
inline bool
pruneSnapshots(const Coco::Path& snapshotsDir, const PathKey& root, int keep)
{
    auto vault_snapshots = snapshots(snapshotsDir, root);
    auto excess = vault_snapshots.size() - qMax(1, keep);
    auto all_deleted = true;

    for (qsizetype i = 0; i < excess; ++i) {
        auto path = vault_snapshots.at(i).path;

        if (!Coco::remove(path)) {
            WARN("Failed to delete the old snapshot {}!", path);
            all_deleted = false;
        }
    }

    return all_deleted;
}

// Takes a snapshot of the vault into snapshotsDir, named for takenAtMs, then
// prunes the vault's snapshots to keep. Nothing is taken when the vault holds
// what its newest snapshot does. leftOut names Fernanda's archive folders, so
// a vault that holds them doesn't take its archives into its own.
//
// isCancelled is asked as the zip is written (Zip::write); a stop leaves the
// folder as it was. Takes only paths, so it can run off the GUI thread
inline Result takeSnapshot(
    const PathKey& root,
    const Coco::Path& snapshotsDir,
    qint64 takenAtMs,
    int keep,
    const QList<PathKey>& leftOut,
    const std::function<bool()>& isCancelled)
{
    auto vault_snapshots = snapshots(snapshotsDir, root);
    auto newest =
        vault_snapshots.isEmpty() ? Coco::Path{} : vault_snapshots.last().path;
    auto stamp = QDateTime::fromMSecsSinceEpoch(takenAtMs).toString(
        Internal::STAMP_FORMAT_);

    auto result = Internal::writeArchive_(
        root,
        snapshotsDir,
        Internal::vaultName_(root) + u"_snapshot_"_s + stamp + u'_' +
            Internal::tag_(root),
        newest,
        leftOut,
        isCancelled);

    if (result.outcome == Outcome::Made) {
        pruneSnapshots(snapshotsDir, root, keep);
    }

    return result;
}

// Makes a backup of the vault in backupsDir, named for madeAtMs. Nothing is
// made when the vault holds what lastBackup does: the backup the caller made
// last, if any. leftOut and isCancelled are as takeSnapshot's
inline Result makeBackup(
    const PathKey& root,
    const Coco::Path& backupsDir,
    qint64 madeAtMs,
    const Coco::Path& lastBackup,
    const QList<PathKey>& leftOut,
    const std::function<bool()>& isCancelled)
{
    auto stamp = QDateTime::fromMSecsSinceEpoch(madeAtMs).toString(
        Internal::STAMP_FORMAT_);

    return Internal::writeArchive_(
        root,
        backupsDir,
        Internal::vaultName_(root) + u"_backup_"_s + stamp,
        lastBackup,
        leftOut,
        isCancelled);
}

} // namespace Fernanda::VaultArchives
