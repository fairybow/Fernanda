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
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QString>

#include <Coco/Debug.h>
#include <Coco/Path.h>

#include "core/files/Io.h"
#include "core/files/UniqueChildPath.h"

// The JSON layer over Fernanda::Io: JsonIo parses and serializes, and Io moves
// the bytes. Every JSON file Fernanda keeps holds an object, so objects go in
// and come out, and QJsonDocument stays an internal detail. Stateless free
// functions, like Io itself.
//
// A file that's there but gives nothing must not be written over as if it had
// been empty. What its owner does instead depends on what the file holds:
//
//   - One the user would mend, or that's shared through Git (a vault's
//     settings, its folder orders, its writing history) is left as it is, and
//     not written: folder orders until the file reads again, the others until
//     the vault next opens. Its owner uses tryRead.
//   - One Fernanda can't go on without saving (fernanda.json, workspace.json)
//     is moved out of the way. Its owner uses readOrSetAside
namespace Fernanda::JsonIo {

using namespace Qt::StringLiterals;

enum class Status
{
    Missing,
    Read,

    // Its bytes were read, and aren't a JSON object
    Damaged,

    // It's there, but couldn't be opened or read to its end, as when another
    // program has it locked. What it holds may be fine
    Unreadable
};

// The object is empty unless the status is Read
struct ReadResult
{
    Status status = Status::Missing;
    QJsonObject object{};
};

// Read a file, and say what came of it. An empty file reads as an empty object,
// since it holds nothing to lose
[[nodiscard]] inline ReadResult tryRead(const Coco::Path& path)
{
    if (!path.exists()) {
        return { Status::Missing };
    }

    auto data = Io::tryRead(path);

    if (!data) {
        return { Status::Unreadable };
    }

    if (data->isEmpty()) {
        return { Status::Read };
    }

    QJsonParseError parse_error{};
    auto document = QJsonDocument::fromJson(*data, &parse_error);

    if (parse_error.error != QJsonParseError::NoError) {
        WARN(
            "Malformed JSON in {} (Error: {})!",
            path,
            parse_error.errorString());
        return { Status::Damaged };
    }

    if (!document.isObject()) {
        WARN("JSON root in {} is not an object!", path);
        return { Status::Damaged };
    }

    return { Status::Read, document.object() };
}

// Like tryRead, for a caller that takes a file it can't read as an empty one,
// and never writes it
[[nodiscard]] inline QJsonObject read(const Coco::Path& path)
{
    return tryRead(path).object;
}

// Move a damaged file into a new folder beside it, "damaged", or "damaged 1"
// and so on when that's taken, so no earlier one is replaced. It keeps its own
// name, so what ignores the file (a vault's .gitignore names workspace.json)
// ignores it there too. Returns where it is now, or an empty path when it
// couldn't be moved
[[nodiscard]] inline Coco::Path setAside(const Coco::Path& path)
{
    auto folder = uniqueChildPath(path.parent(), u"damaged"_s, {});
    auto moved = folder / path.nameQString();

    if (!Coco::mkpath(folder)) {
        WARN("Failed to create directory at {}!", folder);
        return {};
    }

    if (!Io::rename(path, moved)) {
        WARN("Failed to move the damaged file {} to {}!", path, moved);
        Coco::rmdir(folder);
        return {};
    }

    WARN("Moved the damaged file {} to {}", path, moved);
    return moved;
}

struct SetAsideResult
{
    QJsonObject object{};

    // False when the file is still there, unread: it couldn't be opened, or it
    // was damaged and couldn't be moved
    bool canWrite = true;

    // Where a damaged file was moved to. Empty when none was
    Coco::Path damagedFile{};
};

// Read a file, moving it out of the way if it's damaged
[[nodiscard]] inline SetAsideResult readOrSetAside(const Coco::Path& path)
{
    auto result = tryRead(path);

    switch (result.status) {
    case Status::Damaged: {
        auto moved = setAside(path);
        return { .canWrite = !moved.isEmpty(), .damagedFile = moved };
    }
    case Status::Unreadable:
        return { .canWrite = false };
    case Status::Missing:
    case Status::Read:
        break;
    }

    return { .object = result.object };
}

// Serialize the object and hand the bytes to Io::write (atomic via QSaveFile).
// Indented so the committed vault files stay diffable and hand-editable;
// harmless for the machine-local fernanda.json. Returns Io::write's result — it
// already logs a failed write, and leaves any existing file untouched on a
// failed commit
inline bool write(
    const QJsonObject& object,
    const Coco::Path& path,
    Io::CreateDirs createDirs)
{
    auto bytes = QJsonDocument(object).toJson(QJsonDocument::Indented);
    return Io::write(bytes, path, createDirs);
}

} // namespace Fernanda::JsonIo
