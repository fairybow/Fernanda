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

#include <QVariant>
#include <QWidget>

namespace Fernanda::Ui {

// Whether a page shows no header (TabHeader) over it, whatever the vault's
// setting. Like the pin (PagePin), it lives on the page widget, a dynamic
// property since the page types share only QWidget, so TabPaneLeaf reads it
// knowing nothing of page types. A page decides for itself: a new tab page
// hides it unless TAB_HEADER_ON_NEW_TAB_PAGE says otherwise, since a new tab
// never has anywhere to step back or forward to

inline constexpr auto PAGE_HIDES_HEADER_PROPERTY = "fernanda_pageHidesHeader";

[[nodiscard]] inline bool pageHidesHeader(QWidget* page)
{
    return page && page->property(PAGE_HIDES_HEADER_PROPERTY).toBool();
}

inline void setPageHidesHeader(QWidget* page, bool hides)
{
    if (page) {
        page->setProperty(PAGE_HIDES_HEADER_PROPERTY, hides);
    }
}

} // namespace Fernanda::Ui
