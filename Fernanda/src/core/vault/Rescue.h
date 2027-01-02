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

#include <QList>

#include <Coco/Path.h>

#include "core/files/PathKey.h"

namespace Fernanda {

// What one rescue did (BufferStore::rescue): the copies it wrote, why, and the
// files it couldn't copy. A buffer whose unsaved text was already copied as it
// is now, to a copy that's still there, is in none of the lists
struct Rescue
{
    struct Copy
    {
        PathKey key{};
        Coco::Path path{};
    };

    // Why the copies were made, or tried.
    //
    // - NotSaved: unsaved text couldn't be saved to its file
    // - ChangedOutside: the file changed outside Fernanda before the text was
    //   saved, and the change was taken in over it
    // - NotUtf8: the file itself, as it was on disk, since Fernanda can't keep
    //   every character in it
    enum class Reason
    {
        NotSaved,
        ChangedOutside,
        NotUtf8
    };

    Reason reason = Reason::NotSaved;

    // The folder this rescue wrote into, inside the rescue copies folder, or
    // that folder itself when it wrote into several. Empty when nothing was
    // copied there
    Coco::Path folder{};

    // Written to the rescue copies folder
    QList<Copy> copies{};

    // In the recovery folder (Recovery), since the rescue copies folder refused
    // them
    QList<Copy> recovered{};

    // Neither folder took them
    QList<PathKey> failed{};

    [[nodiscard]] bool isEmpty() const
    {
        return copies.isEmpty() && recovered.isEmpty() && failed.isEmpty();
    }
};

} // namespace Fernanda
