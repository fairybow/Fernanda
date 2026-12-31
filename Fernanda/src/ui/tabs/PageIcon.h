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
#include <QVariant>
#include <QWidget>

namespace Fernanda::Ui {

// A page's tab mark: the small glyph its tab draws before the title. Like the
// pin (PagePin), it's a property of the page widget, so it goes wherever the
// page does: a reorder, a move to another leaf or window, a restore.
//
// It names an SVG resource, not a rendered icon. The leaf renders it in its own
// colors, and again when they change (TabPaneLeaf::changeEvent).
//
// What a mark means is up to whoever sets it: VaultWindow marks a view of a
// file from the other of its two vaults (applyGuestMark_), and GitDiffPage
// marks itself. The leaf reads it when a tab gains a page. A property has no
// change signal, so a mark changed later is drawn when the window asks
// (TabPaneTree::refreshPageIcon)

inline constexpr auto PAGE_ICON_PATH_PROPERTY = "fernanda_pageIconPath";

// Empty when the page has no mark
[[nodiscard]] inline QString pageIconPath(QWidget* page)
{
    return page ? page->property(PAGE_ICON_PATH_PROPERTY).toString()
                : QString{};
}

// An empty path clears the mark
inline void setPageIconPath(QWidget* page, const QString& svgPath)
{
    if (page) {
        page->setProperty(PAGE_ICON_PATH_PROPERTY, svgPath);
    }
}

} // namespace Fernanda::Ui
