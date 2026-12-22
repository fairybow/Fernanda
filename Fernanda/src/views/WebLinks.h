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

#include <QStringView>

// Which links leave Fernanda for the system's browser or mail program. One
// rule for every view that follows links (MarkdownLinks, PdfPageView), so a
// Markdown file and a PDF can't disagree about what is safe to open.
// QtCore-only
namespace Fernanda::WebLinks {

// Whether a link with this scheme opens outside Fernanda: http, https, and
// mailto, in any case. Any other scheme goes nowhere, since the system could
// hand it to whatever program claims it (file, javascript, or an app's own)
[[nodiscard]] inline bool opensInBrowser(QStringView scheme)
{
    return scheme.compare(u"http", Qt::CaseInsensitive) == 0 ||
           scheme.compare(u"https", Qt::CaseInsensitive) == 0 ||
           scheme.compare(u"mailto", Qt::CaseInsensitive) == 0;
}

} // namespace Fernanda::WebLinks
