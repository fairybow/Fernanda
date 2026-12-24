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
#include <QList>
#include <QStringView>
#include <QtTypes>

// Finds web addresses typed into text as themselves, as GitHub's Markdown does.
// One rule for all text: MarkdownSyntax styles an address by it, and the text
// editor leaves an address's words out of spellchecking by it, whatever the
// file's syntax. Free functions, tested without an editor. QtCore-only.
//
// An address starts with http://, https://, or www., in any case, where the
// text starts or after whitespace or one of *_~(. It runs to whitespace or a <,
// less any trailing ?!.,:*_~'" and any trailing ) that closes nothing
namespace Fernanda::WebAddress {

// An address's place in its line, in UTF-16 code units, as QString indexes them
struct Range
{
    qsizetype start = 0;
    qsizetype length = 0;
};

namespace Internal {

[[nodiscard]] inline bool endsRun_(QChar c) { return c.isSpace() || c == u'<'; }

// The length of the prefix at text[at], or 0 if no address can start there
[[nodiscard]] inline qsizetype prefixLength_(QStringView text, qsizetype at)
{
    if (at > 0) {
        auto before = text[at - 1];

        if (!before.isSpace() && !QStringView(u"*_~(").contains(before)) {
            return 0;
        }
    }

    for (auto prefix : { u"https://", u"http://", u"www." }) {
        QStringView prefix_view(prefix);

        if (text.sliced(at).startsWith(prefix_view, Qt::CaseInsensitive)) {
            return prefix_view.size();
        }
    }

    return 0;
}

} // namespace Internal

// The length of the address that starts at text[at], or 0 if none does. A
// prefix with nothing after it is none
[[nodiscard]] inline qsizetype lengthAt(QStringView text, qsizetype at)
{
    auto prefix = Internal::prefixLength_(text, at);

    if (prefix == 0) {
        return 0;
    }

    auto end = at + prefix;

    while (end < text.size() && !Internal::endsRun_(text[end])) {
        ++end;
    }

    // How many more ) there are than (
    auto address = text.sliced(at, end - at);
    auto unopened = address.count(u')') - address.count(u'(');

    while (end > at) {
        auto last = text[end - 1];

        if (last == u')' && unopened > 0) {
            --unopened;
        } else if (!QStringView(u"?!.,:*_~'\"").contains(last)) {
            break;
        }

        --end;
    }

    return end - at > prefix ? end - at : 0;
}

// Every address in one line's text, in order. What follows a < counts as the
// start of the text, so an address in angle brackets is found too
[[nodiscard]] inline QList<Range> find(QStringView text)
{
    QList<Range> addresses{};
    qsizetype run_start = 0;

    for (qsizetype at = 0; at < text.size();) {
        if (Internal::endsRun_(text[at])) {
            run_start = ++at;
            continue;
        }

        auto length = lengthAt(text.sliced(run_start), at - run_start);

        if (length == 0) {
            ++at;
            continue;
        }

        addresses << Range{ at, length };
        at += length;
    }

    return addresses;
}

// Whether any of a word at [start, start + length) is in one of a line's
// addresses
[[nodiscard]] inline bool
overlaps(const QList<Range>& addresses, qsizetype start, qsizetype length)
{
    for (const auto& address : addresses) {
        if (start < address.start + address.length &&
            address.start < start + length) {
            return true;
        }
    }

    return false;
}

} // namespace Fernanda::WebAddress
