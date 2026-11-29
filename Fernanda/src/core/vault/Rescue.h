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

// What one rescue did (BufferStore::rescue): the copies it wrote of unsaved
// text that couldn't be saved to its own files, and the files it couldn't copy
// either. A buffer whose unsaved text was already copied as it is now, to a
// copy that's still there, is in neither list
struct Rescue
{
    struct Copy
    {
        PathKey key{};
        Coco::Path path{};
    };

    // The folder this rescue wrote into, inside the rescue copies folder.
    // Empty when nothing was copied
    Coco::Path folder{};

    QList<Copy> copies{};
    QList<PathKey> failed{};

    [[nodiscard]] bool isEmpty() const
    {
        return copies.isEmpty() && failed.isEmpty();
    }
};

} // namespace Fernanda
