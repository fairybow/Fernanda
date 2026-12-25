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

// Finds web addresses typed into text as themselves. Free functions, tested
// without an editor. QtCore-only.
//
// An address starts with http://, https://, or www., in any case, and runs to
// whitespace or a <, less any trailing ?!.,:*_~'" and any trailing ) that
// closes nothing. What it may follow depends on what it's found for:
//
// - lengthAt, for styling Markdown (MarkdownSyntax), goes by GitHub's rule: an
//   address follows whitespace or one of *_~(, or starts the text. One in
//   quotation marks isn't styled
// - find, for leaving addresses out of spellchecking in any text (TextEditor),
//   takes one after anything but a letter or a digit, such as a quotation mark,
//   a dash, or a bracket, and ends it at a quotation mark too
namespace Fernanda::WebAddress {

// An address's place in its line, in UTF-16 code units, as QString indexes them
struct Range
{
    qsizetype start = 0;
    qsizetype length = 0;
};

namespace Internal {

[[nodiscard]] inline bool endsRun_(QChar c) { return c.isSpace() || c == u'<'; }

// Straight or typographic. A plain apostrophe isn't one: an address can have it
[[nodiscard]] inline bool isQuotationMark_(QChar c)
{
    return c == u'"' || c.category() == QChar::Punctuation_InitialQuote ||
           c.category() == QChar::Punctuation_FinalQuote;
}

// The length of the prefix at text[at], or 0 if there is none
[[nodiscard]] inline qsizetype prefixLength_(QStringView text, qsizetype at)
{
    for (auto prefix : { u"https://", u"http://", u"www." }) {
        QStringView prefix_view(prefix);

        if (text.sliced(at).startsWith(prefix_view, Qt::CaseInsensitive)) {
            return prefix_view.size();
        }
    }

    return 0;
}

// The length of the address in text, which starts with its prefix and ends
// where the address at most does, or 0 if there's nothing after the prefix
[[nodiscard]] inline qsizetype
trimmedLength_(QStringView text, qsizetype prefix)
{
    auto end = text.size();

    // How many more ) there are than (
    auto unopened = text.count(u')') - text.count(u'(');

    while (end > 0) {
        auto last = text[end - 1];

        if (last == u')' && unopened > 0) {
            --unopened;
        } else if (!QStringView(u"?!.,:*_~'\"").contains(last)) {
            break;
        }

        --end;
    }

    return end > prefix ? end : 0;
}

} // namespace Internal

// The length of the address that starts at text[at], by GitHub's rule, or 0 if
// none does. A prefix with nothing after it is none
[[nodiscard]] inline qsizetype lengthAt(QStringView text, qsizetype at)
{
    if (at > 0 && !text[at - 1].isSpace() &&
        !QStringView(u"*_~(").contains(text[at - 1])) {
        return 0;
    }

    auto prefix = Internal::prefixLength_(text, at);

    if (prefix == 0) {
        return 0;
    }

    auto end = at + prefix;

    while (end < text.size() && !Internal::endsRun_(text[end])) {
        ++end;
    }

    return Internal::trimmedLength_(text.sliced(at, end - at), prefix);
}

// Every address in one line's text, in order, for spellchecking
[[nodiscard]] inline QList<Range> find(QStringView text)
{
    QList<Range> addresses{};

    for (qsizetype at = 0; at < text.size();) {
        auto prefix = at > 0 && text[at - 1].isLetterOrNumber()
                          ? 0
                          : Internal::prefixLength_(text, at);

        if (prefix == 0) {
            ++at;
            continue;
        }

        auto end = at + prefix;

        while (end < text.size() && !Internal::endsRun_(text[end]) &&
               !Internal::isQuotationMark_(text[end])) {
            ++end;
        }

        auto length =
            Internal::trimmedLength_(text.sliced(at, end - at), prefix);

        if (length > 0) {
            addresses << Range{ at, length };
        }

        at = end;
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
