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

#include <optional>

#include <QByteArray>
#include <QFile>
#include <QFileDevice>
#include <QIODevice>
#include <QSaveFile>
#include <QString>
#include <Qt>

#include <Coco/Bool.h>
#include <Coco/Debug.h>
#include <Coco/Path.h>

// Stateless file IO, as free functions: JSON and text IO are functions, not an
// object. Kept in Fernanda rather than Coco until proven — the Coco::Disk relic
// is deliberately not used here
namespace Fernanda::Io {

using namespace Qt::StringLiterals;

// The whole file, or nullopt when it couldn't be read: missing, locked by
// another program, or failing partway. readAll returns whatever it got before a
// failure, so a file whose read fails is refused, never taken for a shorter
// one, which a save would then cut the real file down to. An empty QByteArray
// is a file that really is empty
inline std::optional<QByteArray> tryRead(const Coco::Path& path)
{
    if (path.isEmpty()) {
        DEBUG("Path empty!");
        return std::nullopt;
    }

    if (!path.exists()) {
        DEBUG("Path {} not found!", path.prettyQString());
        return std::nullopt;
    }

    QFile file(path.toQString());

    if (!file.open(QIODevice::ReadOnly)) {
        WARN(
            "Failed to open {} for reading (Error: {})!",
            path,
            file.errorString());
        return std::nullopt;
    }

    auto data = file.readAll();

    // A read that fails after some bytes sets no error, and only stops short
    if (file.error() != QFileDevice::NoError || !file.atEnd()) {
        WARN("Failed to read all of {} (Error: {})!", path, file.errorString());
        return std::nullopt;
    }

    return data;
}

// Like tryRead, for a caller that takes a file it can't read as an empty one
inline QByteArray read(const Coco::Path& path)
{
    return tryRead(path).value_or(QByteArray{});
}

COCO_BOOL(CreateDirs)

// QSaveFile writes to a temp file and renames on commit, so a crash mid-write
// never truncates the original. NB: that rename drops the path from
// QFileSystemWatcher, so BufferStore re-adds the path after its own write and
// recognizes the resulting change event as its own (BufferStore::writeModel_)
//
// createDirs has no default: whether a write may invent missing folders is a
// real choice at each call site. Config files say Yes (.fernanda/ or appData()
// may not exist yet); a buffer's write and a new file say No, so a folder
// deleted or moved outside Fernanda is never recreated behind the user
inline bool
write(const QByteArray& data, const Coco::Path& path, CreateDirs createDirs)
{
    if (path.isEmpty()) {
        DEBUG("Path empty!");
        return false;
    }

    if (createDirs) {
        auto parent_path = path.parent();

        if (!parent_path.exists()) {
            if (!Coco::mkpath(parent_path)) {
                WARN("Failed to create directory at {}!", parent_path);
                return false;
            }
        }
    }

    QSaveFile file(path.toQString());

    if (!file.open(QIODevice::WriteOnly)) {
        auto err = file.errorString();
        WARN(
            "Failed to open {} for writing (Error: {})!",
            path.prettyQString(),
            err);
        return false;
    }

    auto written = file.write(data);

    if (written != data.size()) {
        WARN("Failed to write all data to file at {}!", path.prettyQString());
        return false;
    }

    if (!file.commit()) {
        auto err = file.errorString();
        WARN(
            "Failed to commit file at {} (Error: {})!",
            path.prettyQString(),
            err);
        return false;
    }

    return true;
}

// Rename or move a file or folder. Refused, changing nothing, when something
// is already at newPath, unless it's the same entry spelled in another letter
// case. A change of case alone ("foo" to "Foo") is refused by QFile::rename
// where case is ignored, since the target exists (it's the same entry), so it
// goes through a temporary name in the same folder. When the second step
// fails, the entry is put back if it can be, so it's never left at the
// temporary name
inline bool rename(const Coco::Path& oldPath, const Coco::Path& newPath)
{
    auto old_name = oldPath.nameQString();
    auto new_name = newPath.nameQString();

    auto case_only = old_name != new_name &&
                     old_name.compare(new_name, Qt::CaseInsensitive) == 0;

    if (!case_only) {
        return Coco::rename(oldPath, newPath);
    }

    auto base = old_name + u".fernanda-rename"_s;
    auto temp = oldPath.parent() / base;
    auto n = 0;

    while (temp.exists()) {
        temp = oldPath.parent() / (base + QString::number(++n));
    }

    if (!Coco::rename(oldPath, temp)) {
        return false;
    }

    if (!Coco::rename(temp, newPath)) {
        Coco::rename(temp, oldPath);
        return false;
    }

    return true;
}

} // namespace Fernanda::Io
