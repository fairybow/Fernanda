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

#include <QByteArray>
#include <QDir>
#include <QDirIterator>
#include <QHash>
#include <QList>
#include <QString>
#include <QtGlobal>
#include <QtTypes>

#include <Coco/Debug.h>
#include <Coco/Path.h>
#include <Coco/Time.h>

#include "core/files/Io.h"
#include "core/files/PathKey.h"
#include "core/files/UniqueChildPath.h"

namespace Fernanda {

using namespace Qt::StringLiterals;

// The recovery folder, in app data: where unsaved text is kept on disk while
// its own file can't take it, so a crash or a power cut loses no more of it
// than of any other typing. BufferStore decides what goes in and when.
//
// A file has one copy, written over as its text changes (keep) and deleted
// once the text is safe elsewhere (drop). So the folder holds only text that's
// nowhere else, and what it holds at launch (leftovers) is what the last
// session couldn't save, whether it quit or crashed. That makes the folder its
// own record of what there is to tell the user: nothing else has to be written
// for it, or cleared after.
//
// It isn't for the user to browse, unlike the rescue copies folder, which is
// where copies they're told about go. When that folder can't be written, or
// when it's too late to tell them, a copy is left here in its place (release).
//
// Copies go in a folder named for the moment its first one was made, each at
// its file's full path (pathInside), so a copy says which file it's of, and
// never lands on one from another session
class Recovery
{
public:
    explicit Recovery(const Coco::Path& dir)
        : dir_(dir)
    {
    }

    // Write a file's unsaved text, over its last copy if it has one. Nothing is
    // written when that copy already holds it. False when the disk refuses,
    // leaving the last copy as it was
    bool keep(const PathKey& key, const QByteArray& bytes)
    {
        auto hash = qHash(bytes);
        auto copy = copies_.value(key);

        if (!copy.path.isEmpty() && copy.hash == hash && copy.path.exists()) {
            return true;
        }

        if (copy.path.isEmpty()) {
            copy.path = newPathFor_(key);
        }

        if (!Io::write(bytes, copy.path, Io::CreateDirs::Yes)) {
            WARN("Couldn't keep unsaved text of {} in recovery!", key.path());
            return false;
        }

        copy.hash = hash;
        copies_.insert(key, copy);
        return true;
    }

    // The text is safe elsewhere: delete the file's copy, and the folders left
    // empty. Does nothing for a file with no copy
    void drop(const PathKey& key)
    {
        auto copy = copies_.take(key);

        if (copy.path.isEmpty()) {
            return;
        }

        remove(copy.path);

        if (copies_.isEmpty()) {
            folder_ = {};
        }
    }

    // Leave the file's copy where it is for good: nothing here writes over it
    // or deletes it again. Later copies go in a new folder, so one of the same
    // file can have its own name there. Returns where the copy is, empty for a
    // file with none
    Coco::Path release(const PathKey& key)
    {
        folder_ = {};
        return copies_.take(key).path;
    }

    // The file was renamed or moved. Its copy follows, so it still says which
    // file it's of. If the copy can't be moved, it stays, and is still the
    // file's
    void rekey(const PathKey& oldKey, const PathKey& newKey)
    {
        auto copy = copies_.take(oldKey);

        if (copy.path.isEmpty()) {
            return;
        }

        auto path = newPathFor_(newKey);

        if (Coco::mkpath(path.parent()) && Coco::rename(copy.path, path)) {
            removeEmptyFolders_(copy.path.parent());
            copy.path = path;
        }

        copies_.insert(newKey, copy);
    }

    // A copy found in the folder, rather than made by this object
    struct Leftover
    {
        // The file it's a copy of
        PathKey key{};

        // The dated folder it's in, by name
        QString folderName{};

        Coco::Path path{};
    };

    // Every copy an earlier session left. Asked at launch, before this object
    // has made any of its own
    [[nodiscard]] QList<Leftover> leftovers() const
    {
        QList<Leftover> found{};

        // Hidden ones too: on macOS and Linux, a file may have been inside a
        // folder whose name starts with a dot
        const auto paths = Coco::paths(
            dir_,
            {},
            QDir::Files | QDir::Hidden,
            QDirIterator::Subdirectories);

        for (const auto& path : paths) {
            auto inside =
                path.prettyQString().mid(dir_.prettyQString().size() + 1);
            auto slash = inside.indexOf(u'/');

            // Not in a dated folder, so nothing put here by keep
            if (slash < 0) {
                continue;
            }

            found << Leftover{ fileAt_(inside.mid(slash + 1)),
                               inside.left(slash),
                               path };
        }

        return found;
    }

    // Delete a copy by its path, and the folders left empty
    void remove(const Coco::Path& path) const
    {
        if (!Coco::remove(path) && path.exists()) {
            WARN("Couldn't delete the recovery copy at {}!", path);
        }

        removeEmptyFolders_(path.parent());
    }

    // A file's full path as a relative one, its root a folder: "C:/Novel/a.md"
    // becomes "C/Novel/a.md", "//server/share/a.md" "server/share/a.md", and
    // "/home/a.md" "home/a.md". Only a drive letter's colon goes, since a colon
    // can be part of a name outside Windows
    [[nodiscard]] static Coco::Path pathInside(const PathKey& key)
    {
        auto path = key.path().prettyQString();

        if (path.size() > 1 && path[0].isLetter() && path[1] == u':') {
            path.remove(1, 1);
        }

        while (path.startsWith(u'/')) {
            path.remove(0, 1);
        }

        return path;
    }

private:
    // A hash of the bytes written, and where they are
    struct Copy_
    {
        size_t hash = 0;
        Coco::Path path{};
    };

    Coco::Path dir_;

    // The dated folder new copies go in. Empty until one is needed
    Coco::Path folder_{};

    QHash<PathKey, Copy_> copies_{};

    // The file pathInside gave this path for. On Windows a first folder of one
    // letter is a drive, and any other a network server
    [[nodiscard]] static PathKey fileAt_(const QString& inside)
    {
#ifdef Q_OS_WIN
        if (inside.size() > 1 && inside[0].isLetter() && inside[1] == u'/') {
            return PathKey::of(inside.left(1) + u':' + inside.mid(1));
        }

        return PathKey::of(u"//"_s + inside);
#else
        return PathKey::of(u"/"_s + inside);
#endif
    }

    [[nodiscard]] Coco::Path newPathFor_(const PathKey& key)
    {
        if (folder_.isEmpty()) {
            folder_ = uniqueChildPath(
                dir_,
                Coco::Time::nowQString(u"yyyy-MM-dd HH-mm-ss"_s),
                QString{});
        }

        auto planned = folder_ / pathInside(key);

        return uniqueChildPath(
            planned.parent(),
            planned.stemQString(),
            planned.extQString());
    }

    // Up from folder, each folder that's empty, the recovery folder included.
    // rmdir refuses one that isn't
    void removeEmptyFolders_(const Coco::Path& folder) const
    {
        auto current = folder;

        while (current.isAtOrUnder(dir_) && Coco::rmdir(current)) {
            current = current.parent();
        }
    }
};

} // namespace Fernanda
