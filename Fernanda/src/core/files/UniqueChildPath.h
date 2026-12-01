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

#include <QString>

#include <Coco/Path.h>

namespace Fernanda {

// The path base + ext inside dir, or, when something is already there, the
// first of "base 1" + ext, "base 2" + ext, ... with nothing there. The base and
// extension are passed apart, so a name with a dot in it ("Draft.v2", an empty
// ext) is numbered at its end. An empty ext suits a folder
inline Coco::Path
uniqueChildPath(const Coco::Path& dir, const QString& base, const QString& ext)
{
    auto candidate = dir / (base + ext);
    auto n = 0;

    while (candidate.exists()) {
        candidate = dir / (base + u' ' + QString::number(++n) + ext);
    }

    return candidate;
}

} // namespace Fernanda
