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

#include <algorithm>

#include <QChar>
#include <QList>
#include <QStringView>
#include <QtMinMax>
#include <QtTypes>

// Which stretches of a line of Markdown are which part of its syntax, for
// styling it in place. Free functions, so the rules are in one place and can be
// tested without an editor. QtCore-only.
//
// One line at a time, as a syntax highlighter works. The only thing carried
// from one line to the next is whether a fenced code block is open (Fence),
// which the highlighter keeps as the block's state. Following from that:
//
// - Emphasis, code, and links are found within one line. CommonMark lets them
//   run across a line break inside a paragraph; here they don't
// - Headings are `#` headings only. A heading made by underlining a line with
//   `===` or `---` restyles the line above it, which a line-by-line pass can't
//   do; a `---` line is styled as a rule
// - A fence opens and closes only at the left edge (up to three spaces in), not
//   inside a quote or a list item
// - A line can't show the list item it's nested in, so quote markers, list
// markers, and task boxes are found after any indent, by spaces or tabs. A line
// of indented code that starts with `- ` shows a list marker
//
// Within a line, emphasis follows CommonMark's delimiter rules: whether a run
// of `*` or `_` can open or close depends on what's either side of it, `_`
// never opens or closes inside a word, and the rule of three applies. Code
// spans and backslash escapes come first, and nothing inside them is syntax.
// A link's destination is never emphasis, so `_` in a URL stays as typed.
//
// Also styled: `~~strikethrough~~` (GitHub's) and `==highlight==` (Obsidian's),
// each with exactly two marks a side; quotes, list markers, and task boxes;
// rules; inline links and images, `<https://...>` links, and bare web
// addresses (GitHub's), which are found before emphasis as well.
//
// Not styled: reference links, tables, HTML, footnotes, math, and indented code
// blocks
namespace Fernanda::MarkdownSyntax {

enum class Kind
{
    Marker,     // syntax characters, shown muted
    ListMarker, // a list item's `-`, `*`, `+`, or number
    TaskBox,    // a task's `[ ]`, `[x]`, or `[X]`
    Heading,    // a whole heading line, its markers included
    Quote,      // what follows a line's quote markers, to the line's end
    Emphasis,
    Strong,
    Strikethrough,
    Highlight,
    Code,       // a code span with its backticks, or a fenced block's line
    LinkMarker, // a link's brackets and parentheses, or an address's `<` `>`
    LinkText,   // what a link shows
    LinkUrl,    // a link's destination and title
    Url,        // a web address shown as itself: in angle brackets, or bare
};

// A stretch of a line, in UTF-16 code units as QString indexes them. Spans can
// overlap: a heading holds its markers, and strong text inside emphasis is in
// both
struct Span
{
    qsizetype start = 0;
    qsizetype length = 0;
    Kind kind = Kind::Marker;
};

// An open fenced code block's fence: its character (a backtick or a tilde) and
// how many of them there are. The block closes on a fence of the same
// character at least as long
struct Fence
{
    char16_t mark = 0; // 0 when no fence is open
    qsizetype length = 0;

    [[nodiscard]] bool isOpen() const noexcept { return mark != 0; }
    friend bool operator==(const Fence&, const Fence&) = default;
};

// A link that can be followed: the stretch of the line it covers, frame
// included, and its destination as written, any title too. An inline link's
// destination is what's between its parentheses, an angle-bracket link's what's
// between its brackets, and a bare address's the address itself
struct Link
{
    qsizetype start = 0;
    qsizetype length = 0;
    qsizetype destinationStart = 0;
    qsizetype destinationLength = 0;
};

// What one line holds
struct Line
{
    int headingLevel = 0; // 1 to 6, or 0 for a line that isn't a heading
    QList<Span> spans{};  // in no particular order
    Fence fence{};        // the fence open after this line

    // Angle-bracket links, then inline links and images, then bare addresses,
    // each by where it starts; a link or image comes before anything in its
    // text
    QList<Link> links{};

    // Whether the line is part of a fenced code block, its fences included,
    // and whether it is quoted. Kept apart from the spans so an empty line in
    // either counts too
    bool codeBlock = false;
    bool quote = false;
};

// Whether a backslash before c escapes it: c is ASCII punctuation, as
// CommonMark has it
[[nodiscard]] inline bool isEscapable(QChar c)
{
    return c.unicode() < 128 && (c.isPunct() || c.isSymbol());
}

// The length of the URI scheme text starts with, its colon left out, or 0 for
// none: an ASCII letter, then 1 to 31 ASCII letters, digits, `+`, `.`, or `-`,
// then a colon. A single letter isn't one, so a Windows drive (C:) isn't taken
// for a scheme
[[nodiscard]] inline qsizetype schemeLength(QStringView text)
{
    qsizetype length = 0;

    while (length < text.size() && text[length] != u':') {
        auto c = text[length];
        auto is_ascii_letter =
            (c >= u'a' && c <= u'z') || (c >= u'A' && c <= u'Z');
        auto is_ascii_digit = c >= u'0' && c <= u'9';

        if (length == 0 ? !is_ascii_letter
                        : !(is_ascii_letter || is_ascii_digit || c == u'+' ||
                            c == u'.' || c == u'-')) {
            return 0;
        }

        if (++length > 32) {
            return 0;
        }
    }

    return length < text.size() && length >= 2 ? length : 0;
}

namespace Internal {

// Large enough for any fence typed by hand, small enough that the state fits
// an int
constexpr qsizetype MAX_FENCE_LENGTH_ = 1 << 20;

// CommonMark's Unicode whitespace
[[nodiscard]] inline bool isWhitespace_(QChar c) { return c.isSpace(); }

// CommonMark's Unicode punctuation: general category P or S
[[nodiscard]] inline bool isPunctuation_(QChar c)
{
    return c.isPunct() || c.isSymbol();
}

[[nodiscard]] inline bool isSpaceOrTab_(QChar c)
{
    return c == u' ' || c == u'\t';
}

// How many of c in a row start at from, stopping at to
[[nodiscard]] inline qsizetype
runLength_(QStringView line, qsizetype from, qsizetype to, QChar c)
{
    auto end = from;

    while (end < to && line[end] == c) {
        ++end;
    }

    return end - from;
}

// How many spaces in a row start at from
[[nodiscard]] inline qsizetype spacesAt_(QStringView line, qsizetype from)
{
    return runLength_(line, from, line.size(), u' ');
}

inline void
add_(QList<Span>& spans, qsizetype start, qsizetype length, Kind kind)
{
    if (length > 0) {
        spans << Span{ start, length, kind };
    }
}

// The fence a line opens, if it opens one: up to three spaces, then three or
// more backticks or tildes. After backticks, the rest of the line (the info
// string) may hold no backtick
[[nodiscard]] inline Fence openingFence_(QStringView line)
{
    auto at = spacesAt_(line, 0);

    if (at > 3 || at >= line.size()) {
        return {};
    }

    auto mark = line[at];

    if (mark != u'`' && mark != u'~') {
        return {};
    }

    auto length = runLength_(line, at, line.size(), mark);

    if (length < 3) {
        return {};
    }

    if (mark == u'`' && line.sliced(at + length).contains(u'`')) {
        return {};
    }

    return { mark.unicode(), qMin(length, MAX_FENCE_LENGTH_) };
}

// Whether a line closes the open fence: up to three spaces, then the fence's
// character at least as many times as it opened with, then only spaces or tabs
[[nodiscard]] inline bool closesFence_(QStringView line, const Fence& open)
{
    auto at = spacesAt_(line, 0);

    if (at > 3) {
        return false;
    }

    auto length = runLength_(line, at, line.size(), open.mark);

    if (length < open.length) {
        return false;
    }

    for (auto i = at + length; i < line.size(); ++i) {
        if (!isSpaceOrTab_(line[i])) {
            return false;
        }
    }

    return true;
}

// Whether the rest of the line from at is a rule: three or more of one of `*`,
// `-`, or `_`, with nothing else but spaces and tabs
[[nodiscard]] inline bool isRule_(QStringView line, qsizetype at)
{
    if (at >= line.size()) {
        return false;
    }

    auto mark = line[at];

    if (mark != u'*' && mark != u'-' && mark != u'_') {
        return false;
    }

    auto count = 0;

    for (auto i = at; i < line.size(); ++i) {
        if (line[i] == mark) {
            ++count;
        } else if (!isSpaceOrTab_(line[i])) {
            return false;
        }
    }

    return count >= 3;
}

// The length of the list marker at at, or 0 for none: `-`, `*`, or `+`, or up
// to nine digits and then `.` or `)`. Either is followed by a space, a tab, or
// the end of the line
[[nodiscard]] inline qsizetype listMarkerLength_(QStringView line, qsizetype at)
{
    if (at >= line.size()) {
        return 0;
    }

    auto ends_marker = [&](qsizetype after) {
        return after == line.size() || isSpaceOrTab_(line[after]);
    };

    auto c = line[at];

    if (c == u'-' || c == u'*' || c == u'+') {
        return ends_marker(at + 1) ? 1 : 0;
    }

    auto end = at;

    while (end < line.size() && end - at < 9 && line[end] >= u'0' &&
           line[end] <= u'9') {
        ++end;
    }

    if (end == at || end >= line.size() ||
        (line[end] != u'.' && line[end] != u')')) {
        return 0;
    }

    return ends_marker(end + 1) ? end + 1 - at : 0;
}

// Whether a task box (`[ ]`, `[x]`, or `[X]`) starts at at, followed by a
// space, a tab, or the end of the line
[[nodiscard]] inline bool isTaskBox_(QStringView line, qsizetype at)
{
    if (at + 3 > line.size() || line[at] != u'[' || line[at + 2] != u']') {
        return false;
    }

    auto inside = line[at + 1];

    if (inside != u' ' && inside != u'x' && inside != u'X') {
        return false;
    }

    return at + 3 == line.size() || isSpaceOrTab_(line[at + 3]);
}

// Whether line[from, to) after a `<` is an angle-bracket link's destination: a
// scheme (schemeLength), its colon, and no spaces or angle brackets
[[nodiscard]] inline bool
isAutolink_(QStringView line, qsizetype from, qsizetype to)
{
    auto scheme_length = schemeLength(line.sliced(from, to - from));

    if (scheme_length == 0) {
        return false;
    }

    for (auto i = from + scheme_length + 1; i < to; ++i) {
        if (isWhitespace_(line[i]) || line[i] == u'<') {
            return false;
        }
    }

    return true;
}

// The bracket or parenthesis that closes the one at open, counting nested
// pairs and passing over literal characters, or -1 for none before to
[[nodiscard]] inline qsizetype matchingClose_(
    QStringView line,
    qsizetype open,
    qsizetype to,
    const QList<bool>& literal)
{
    auto opener = line[open];
    auto closer = opener == u'[' ? u']' : u')';
    auto depth = 0;

    for (auto i = open; i < to; ++i) {
        if (literal[i]) {
            continue;
        }

        if (line[i] == opener) {
            ++depth;
        } else if (line[i] == closer && --depth == 0) {
            return i;
        }
    }

    return -1;
}

// A run of emphasis marks that may still open or close
struct Delimiter_
{
    qsizetype position = 0;
    qsizetype length = 0; // how many of its marks are still unused
    qsizetype originalLength = 0;
    QChar mark{};
    bool canOpen = false;
    bool canClose = false;
    int segment = 0; // 0 for the line, or 1 more than the index of a link
};

// Whether an opener and a closer of the same mark can pair. `~` and `=` pair
// two with two. For `*` and `_`, CommonMark's rule of three: when either run
// could both open and close, the two runs' lengths may not add up to a
// multiple of three unless both lengths are one
[[nodiscard]] inline bool
canPair_(const Delimiter_& opener, const Delimiter_& closer)
{
    if (opener.mark == u'~' || opener.mark == u'=') {
        return opener.length == 2 && closer.length == 2;
    }

    if ((opener.canClose || closer.canOpen) &&
        (opener.originalLength + closer.originalLength) % 3 == 0) {
        return opener.originalLength % 3 == 0 && closer.originalLength % 3 == 0;
    }

    return true;
}

[[nodiscard]] inline Kind kindOf_(QChar mark, qsizetype used)
{
    if (mark == u'~') {
        return Kind::Strikethrough;
    }

    if (mark == u'=') {
        return Kind::Highlight;
    }

    return used == 2 ? Kind::Strong : Kind::Emphasis;
}

// CommonMark's "process emphasis" over one segment's delimiters: each closer,
// left to right, pairs with the nearest opener of its mark before it. The
// opener's marks are used from its right end, the closer's from its left, two
// at a time where both have two. Delimiters between a pair can no longer pair
inline void
processEmphasis_(QList<Delimiter_>& delimiters, int segment, QList<Span>& spans)
{
    qsizetype c = 0;

    while (c < delimiters.size()) {
        auto& closer = delimiters[c];

        if (closer.segment != segment || !closer.canClose ||
            closer.length == 0) {
            ++c;
            continue;
        }

        qsizetype found = -1;

        for (auto o = c - 1; o >= 0; --o) {
            const auto& opener = delimiters.at(o);

            if (opener.segment == segment && opener.canOpen &&
                opener.length > 0 && opener.mark == closer.mark &&
                canPair_(opener, closer)) {
                found = o;
                break;
            }
        }

        if (found < 0) {
            ++c;
            continue;
        }

        auto& opener = delimiters[found];
        auto used = (opener.length >= 2 && closer.length >= 2) ? 2 : 1;

        auto content_start = opener.position + opener.length;
        auto closer_marks =
            closer.position + (closer.originalLength - closer.length);

        add_(spans, content_start - used, used, Kind::Marker);
        add_(spans, closer_marks, used, Kind::Marker);
        add_(
            spans,
            content_start,
            closer_marks - content_start,
            kindOf_(closer.mark, used));

        opener.length -= used;
        closer.length -= used;

        for (auto i = found + 1; i < c; ++i) {
            if (delimiters[i].segment == segment) {
                delimiters[i].length = 0;
            }
        }

        if (closer.length == 0) {
            ++c;
        }
    }
}

// The length of a bare web address's prefix (http://, https://, or www., in
// any case) at line[at], or 0 if none starts there. One starts where the text
// does, or after whitespace or one of *_~(
[[nodiscard]] inline qsizetype
bareUrlPrefixLength_(QStringView line, qsizetype from, qsizetype at)
{
    if (at > from) {
        auto before = line[at - 1];

        if (!isWhitespace_(before) && before != u'*' && before != u'_' &&
            before != u'~' && before != u'(') {
            return 0;
        }
    }

    for (auto prefix : { u"https://", u"http://", u"www." }) {
        QStringView prefix_view(prefix);

        if (line.sliced(at).startsWith(prefix_view, Qt::CaseInsensitive)) {
            return prefix_view.size();
        }
    }

    return 0;
}

// Where a bare web address running over line[start, end) really ends: before
// any trailing ?!.,:*_~'" and any trailing ) without a ( to close
[[nodiscard]] inline qsizetype
bareUrlEnd_(QStringView line, qsizetype start, qsizetype end)
{
    while (end > start) {
        auto last = line[end - 1];

        if (QStringView(u"?!.,:*_~'\"").contains(last)) {
            --end;
            continue;
        }

        if (last == u')') {
            auto address = line.sliced(start, end - start);

            if (address.count(u')') > address.count(u'(')) {
                --end;
                continue;
            }
        }

        break;
    }

    return end;
}

// The spans and links of line[from, to), text that is neither a heading's
// markers nor a block's
inline void
parseInline_(QStringView line, qsizetype from, qsizetype to, Line& result)
{
    if (from >= to) {
        return;
    }

    auto& spans = result.spans;

    // Characters that can't be syntax any more: escaped, in code, or already
    // part of a link's frame
    QList<bool> literal(line.size(), false);

    auto set_literal = [&](qsizetype start, qsizetype end) {
        for (auto i = start; i < end; ++i) {
            literal[i] = true;
        }
    };

    // Escapes, code spans, and angle-bracket links, left to right: whichever
    // starts first wins
    for (auto i = from; i < to;) {
        auto c = line[i];

        if (c == u'\\' && i + 1 < to && isEscapable(line[i + 1])) {
            add_(spans, i, 1, Kind::Marker);
            set_literal(i, i + 2);
            i += 2;
            continue;
        }

        if (c == u'`') {
            auto length = runLength_(line, i, to, u'`');
            auto close = i + length;

            while (close < to) {
                if (line[close] != u'`') {
                    ++close;
                    continue;
                }

                auto close_length = runLength_(line, close, to, u'`');

                if (close_length == length) {
                    break;
                }

                close += close_length;
            }

            // The backticks are code as well as markers, as a fence is, so
            // they share the span's face and panel
            if (close < to) {
                add_(spans, i, close + length - i, Kind::Code);
                add_(spans, i, length, Kind::Marker);
                add_(spans, close, length, Kind::Marker);
                set_literal(i, close + length);
                i = close + length;
            } else {
                set_literal(i, i + length);
                i += length;
            }

            continue;
        }

        if (c == u'<') {
            auto close = i + 1;

            while (close < to && line[close] != u'>') {
                ++close;
            }

            if (close < to && isAutolink_(line, i + 1, close)) {
                add_(spans, i, 1, Kind::LinkMarker);
                add_(spans, i + 1, close - i - 1, Kind::Url);
                add_(spans, close, 1, Kind::LinkMarker);
                result.links << Link{ i, close + 1 - i, i + 1, close - i - 1 };
                set_literal(i, close + 1);
                i = close + 1;
                continue;
            }
        }

        ++i;
    }

    // Links and images: [text](destination), with ! before for an image, found
    // as CommonMark's "look for link or image" finds them. Each `[` or `![`
    // goes on a stack. A `]` takes the nearest, and makes a link or an image of
    // it if a destination in parentheses follows; otherwise both are text. A
    // link can hold no other link, so once one is found, every `[` still open
    // before it can no longer open one. An image doesn't do that, so a link can
    // hold an image (a badge), and an image's text can hold a link.
    //
    // Each one's text is a segment of its own for emphasis, as CommonMark
    // processes it before the text around it. They are applied in the order
    // they start, so an inner segment takes its characters from the outer one,
    // and an outer link comes before what's in its text in the line's list
    struct Opener_
    {
        qsizetype position = 0; // the `[`
        bool image = false;
        bool active = true;
    };

    struct Found_
    {
        qsizetype frameStart = 0;     // the `[`, or the `!` before it
        qsizetype textEnd = 0;        // the `]`
        qsizetype destinationEnd = 0; // the `)`
    };

    QList<Opener_> openers{};
    QList<Found_> found{};

    for (auto i = from; i < to;) {
        if (literal[i]) {
            ++i;
            continue;
        }

        if (line[i] == u'[') {
            auto image = i > from && line[i - 1] == u'!' && !literal[i - 1];
            openers << Opener_{ i, image, true };
            ++i;
            continue;
        }

        if (line[i] != u']' || openers.isEmpty()) {
            ++i;
            continue;
        }

        auto opener = openers.takeLast();

        if (!opener.active || i + 1 >= to || line[i + 1] != u'(' ||
            literal[i + 1]) {
            ++i;
            continue;
        }

        auto destination_end = matchingClose_(line, i + 1, to, literal);

        if (destination_end < 0) {
            ++i;
            continue;
        }

        found << Found_{ opener.image ? opener.position - 1 : opener.position,
                         i,
                         destination_end };

        if (!opener.image) {
            for (auto& earlier : openers) {
                if (!earlier.image) {
                    earlier.active = false;
                }
            }
        }

        i = destination_end + 1;
    }

    std::sort(found.begin(), found.end(), [](const Found_& a, const Found_& b) {
        return a.frameStart < b.frameStart;
    });

    QList<int> segment_of(line.size(), 0);
    auto segments = 0;

    for (const auto& link : found) {
        auto text_start = line[link.frameStart] == u'!' ? link.frameStart + 2
                                                        : link.frameStart + 1;

        add_(
            spans,
            link.frameStart,
            text_start - link.frameStart,
            Kind::LinkMarker);
        add_(spans, text_start, link.textEnd - text_start, Kind::LinkText);
        add_(spans, link.textEnd, 2, Kind::LinkMarker);
        add_(
            spans,
            link.textEnd + 2,
            link.destinationEnd - link.textEnd - 2,
            Kind::LinkUrl);
        add_(spans, link.destinationEnd, 1, Kind::LinkMarker);

        result.links << Link{ link.frameStart,
                              link.destinationEnd + 1 - link.frameStart,
                              link.textEnd + 2,
                              link.destinationEnd - link.textEnd - 2 };

        set_literal(link.frameStart, text_start);
        set_literal(link.textEnd, link.destinationEnd + 1);

        ++segments;

        for (auto t = text_start; t < link.textEnd; ++t) {
            segment_of[t] = segments;
        }
    }

    // Bare web addresses, as GFM finds them: http://, https://, or www., where
    // the text starts or after whitespace or one of *_~(, running to
    // whitespace or <, less trailing punctuation and any ) that closes
    // nothing. Not in a link's text, and taken before emphasis, so the marks
    // in an address are its own
    for (auto i = from; i < to;) {
        auto prefix = literal[i] || segment_of[i] != 0
                          ? 0
                          : bareUrlPrefixLength_(line, from, i);

        if (prefix == 0) {
            ++i;
            continue;
        }

        auto end = i;

        while (end < to && !literal[end] && !isWhitespace_(line[end]) &&
               line[end] != u'<') {
            ++end;
        }

        end = bareUrlEnd_(line, i, end);

        if (end - i <= prefix) {
            i += prefix;
            continue;
        }

        add_(spans, i, end - i, Kind::Url);
        result.links << Link{ i, end - i, i, end - i };
        set_literal(i, end);
        i = end;
    }

    // Runs of emphasis marks, and whether each can open or close. A line's
    // ends count as whitespace
    QList<Delimiter_> delimiters{};

    for (auto i = from; i < to;) {
        auto mark = line[i];

        if (literal[i] ||
            (mark != u'*' && mark != u'_' && mark != u'~' && mark != u'=')) {
            ++i;
            continue;
        }

        auto length = 0;

        while (i + length < to && line[i + length] == mark &&
               !literal[i + length]) {
            ++length;
        }

        if ((mark == u'~' || mark == u'=') && length != 2) {
            i += length;
            continue;
        }

        auto before = i > 0 ? line[i - 1] : QChar(u' ');
        auto after = i + length < line.size() ? line[i + length] : QChar(u' ');

        auto left_flanking = !isWhitespace_(after) &&
                             (!isPunctuation_(after) || isWhitespace_(before) ||
                              isPunctuation_(before));
        auto right_flanking = !isWhitespace_(before) &&
                              (!isPunctuation_(before) ||
                               isWhitespace_(after) || isPunctuation_(after));

        Delimiter_ delimiter{};
        delimiter.position = i;
        delimiter.length = length;
        delimiter.originalLength = length;
        delimiter.mark = mark;
        delimiter.segment = segment_of[i];

        if (mark == u'_') {
            delimiter.canOpen =
                left_flanking && (!right_flanking || isPunctuation_(before));
            delimiter.canClose =
                right_flanking && (!left_flanking || isPunctuation_(after));
        } else {
            delimiter.canOpen = left_flanking;
            delimiter.canClose = right_flanking;
        }

        delimiters << delimiter;
        i += length;
    }

    // Each link's text first, then the line around the links
    for (auto segment = 1; segment <= segments; ++segment) {
        processEmphasis_(delimiters, segment, spans);
    }

    processEmphasis_(delimiters, 0, spans);
}

} // namespace Internal

// The state a syntax highlighter keeps for a line, from the fence open after
// it, and back. 0 means no fence is open, as does any negative number, which
// is a block's state before it has been highlighted
[[nodiscard]] inline int toBlockState(const Fence& fence)
{
    if (!fence.isOpen()) {
        return 0;
    }

    auto length = qMin(fence.length, Internal::MAX_FENCE_LENGTH_);
    return static_cast<int>(length) * 2 + (fence.mark == u'~' ? 1 : 0);
}

[[nodiscard]] inline Fence fromBlockState(int state)
{
    if (state <= 0) {
        return {};
    }

    return { (state & 1) ? u'~' : u'`', state / 2 };
}

// Whether a word at [start, start + length) of a parsed line is prose, to be
// spell-checked. Code, a link's destination, and a web address aren't: a word
// with any of its characters in one is left alone
[[nodiscard]] inline bool
isSpellChecked(const Line& line, qsizetype start, qsizetype length)
{
    for (const auto& span : line.spans) {
        if (span.kind != Kind::Code && span.kind != Kind::LinkUrl &&
            span.kind != Kind::Url) {
            continue;
        }

        if (start < span.start + span.length && span.start < start + length) {
            return false;
        }
    }

    return true;
}

// The syntax of one line, given the fence left open by the line before it. The
// line holds no line break
[[nodiscard]] inline Line parseLine(QStringView line, const Fence& openFence)
{
    using Internal::add_;

    Line result{};
    auto size = line.size();

    // A fenced code block's lines are code, its fences included, so the
    // fences share the block's face. The fences are markers too
    if (openFence.isOpen()) {
        result.codeBlock = true;
        add_(result.spans, 0, size, Kind::Code);

        if (Internal::closesFence_(line, openFence)) {
            add_(result.spans, 0, size, Kind::Marker);
        } else {
            result.fence = openFence;
        }

        return result;
    }

    if (auto fence = Internal::openingFence_(line); fence.isOpen()) {
        result.codeBlock = true;
        add_(result.spans, 0, size, Kind::Marker);
        add_(result.spans, 0, size, Kind::Code);
        result.fence = fence;
        return result;
    }

    // Quote markers, list markers, and task boxes may follow any run of
    // spaces and tabs, as a nested list's do, since a line alone can't show
    // the item it's nested in. A rule or a heading may be indented up to three
    // spaces; indented further, or with a tab, it is text
    auto blanks_end = [&](qsizetype at) {
        while (at < size && Internal::isSpaceOrTab_(line[at])) {
            ++at;
        }

        return at;
    };

    qsizetype indent_start = 0;
    auto at = blanks_end(0);

    // Quotes, nested to any depth, each `>` taking one space after it
    while (at < size && line[at] == u'>') {
        add_(result.spans, at, 1, Kind::Marker);
        result.quote = true;
        ++at;

        if (at < size && line[at] == u' ') {
            ++at;
        }

        indent_start = at;
        at = blanks_end(at);
    }

    if (result.quote) {
        add_(result.spans, indent_start, size - indent_start, Kind::Quote);
    }

    auto indent = at - indent_start;
    auto block_marker =
        indent <= 3 && Internal::spacesAt_(line, indent_start) == indent;

    // A rule before a list marker, since `- - -` and `* * *` are rules
    if (block_marker && Internal::isRule_(line, at)) {
        add_(result.spans, at, size - at, Kind::Marker);
        return result;
    }

    // A heading may follow a list marker
    if (auto length = Internal::listMarkerLength_(line, at); length > 0) {
        add_(result.spans, at, length, Kind::ListMarker);
        at += length;
        block_marker = true;

        if (at < size && Internal::isSpaceOrTab_(line[at])) {
            ++at;
        }

        if (Internal::isTaskBox_(line, at)) {
            add_(result.spans, at, 3, Kind::TaskBox);
            at += 3;
        }
    }

    auto content_start = at;
    auto content_end = size;

    // A heading: one to six `#`, then a space, a tab, or the end of the line.
    // A closing run of `#`, after a space or alone, is a marker too
    auto hashes = block_marker ? Internal::runLength_(line, at, size, u'#') : 0;

    if (hashes >= 1 && hashes <= 6 &&
        (at + hashes == size || Internal::isSpaceOrTab_(line[at + hashes]))) {
        result.headingLevel = static_cast<int>(hashes);
        add_(result.spans, at, size - at, Kind::Heading);
        add_(result.spans, at, hashes, Kind::Marker);

        content_start = at + hashes;

        while (content_end > content_start &&
               Internal::isSpaceOrTab_(line[content_end - 1])) {
            --content_end;
        }

        auto closing = content_end;

        while (closing > content_start && line[closing - 1] == u'#') {
            --closing;
        }

        if (closing < content_end &&
            (closing == content_start ||
             Internal::isSpaceOrTab_(line[closing - 1]))) {
            add_(result.spans, closing, content_end - closing, Kind::Marker);
            content_end = closing;
        }
    }

    Internal::parseInline_(line, content_start, content_end, result);
    return result;
}

} // namespace Fernanda::MarkdownSyntax
