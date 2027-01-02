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
#include <QHash>
#include <QString>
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
// nowhere else, and what it holds at launch is what the last session couldn't
// save.
//
// It isn't for the user to browse, unlike the rescue copies folder, which is
// where copies they're told about go. When that folder can't be written, a
// copy is left here in its place (release).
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

        if (!Coco::remove(copy.path) && copy.path.exists()) {
            WARN("Couldn't delete the recovery copy at {}!", copy.path);
        }

        removeEmptyFolders_(copy.path.parent());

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
