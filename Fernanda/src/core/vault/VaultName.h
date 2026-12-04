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

#include <QChar>
#include <QStorageInfo>
#include <QString>

#include <Coco/Path.h>

// The name a vault goes by: wherever a list, title, or message names it, and
// in the folders and files named for it (rescue copies, snapshots, backups).
// Only a name: a vault is still known by its path, so a drive that comes back
// under another letter is another vault, and its old record shows as missing.
// See docs/Architecture.md, "Identity"
namespace Fernanda {

using namespace Qt::StringLiterals;

namespace Internal {

// Usable as one part of a path on this computer: not empty, not "." or "..",
// and no separator, colon, or control character
[[nodiscard]] inline bool isNamePart_(const QString& name)
{
    if (name.isEmpty() || name == u"." || name == u"..") {
        return false;
    }

    for (const auto& c : name) {
        if (c == u'/' || c == u'\\' || c == u':' ||
            c.category() == QChar::Other_Control) {
            return false;
        }
    }

    return true;
}

// The name of a folder that has none of its own, a drive's root: the drive's
// label, else its letter ("E" for "E:/"), else "Vault". A label is preferred,
// since Windows can give a removable drive another letter each time it's
// plugged in. "Vault" isn't translated, since it goes into file names, and a
// vault's snapshots are found by their names
[[nodiscard]] inline QString
rootName_(const QString& volumeLabel, const QString& rootPath)
{
    if (isNamePart_(volumeLabel)) {
        return volumeLabel;
    }

    auto is_drive = (rootPath.size() == 2 || rootPath.size() == 3) &&
                    rootPath.at(1) == u':' &&
                    (rootPath.size() == 2 || rootPath.at(2) == u'/');

    if (is_drive) {
        auto letter = rootPath.at(0).unicode();
        auto is_letter = (letter >= u'a' && letter <= u'z') ||
                         (letter >= u'A' && letter <= u'Z');

        if (is_letter) {
            return rootPath.left(1).toUpper();
        }
    }

    return u"Vault"_s;
}

} // namespace Internal

// The vault's folder name, or, for a drive's root, Internal::rootName_. Never
// empty, and always usable as one part of a path on this computer
[[nodiscard]] inline QString vaultName(const Coco::Path& root)
{
    auto folder_name = root.nameQString();

    if (!folder_name.isEmpty()) {
        return folder_name;
    }

    QStorageInfo storage(root.toQString());
    auto label = storage.isValid() ? storage.name() : QString{};

    return Internal::rootName_(label, root.prettyQString());
}

} // namespace Fernanda
