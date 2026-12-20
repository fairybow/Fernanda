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

// Which element of a Fountain screenplay a line is, and which stretches of it
// are which part of its syntax, for styling it in place. Free functions, so the
// rules are in one place and can be tested without an editor. QtCore-only.
//
// The rules are Fountain 1.1's (fountain.io/syntax). One line at a time, as a
// syntax highlighter works, given two things from outside the line: what the
// lines before it left (State), which the highlighter keeps as the block's
// state, and whether the line after it is blank. A scene heading needs a blank
// line on both sides, a transition too, and a character cue a blank line
// before and text after, so the line after decides those three.
//
// Following from that:
//
// - The title page is `key: value` lines at the very start, up to the first
//   blank line. Any key counts, as the spec says, so a script that opens with
//   `FADE IN:` opens with a title page
// - A boneyard (`/* */`) runs across any number of lines. A note (`[[ ]]`) runs
//   across lines too, but a blank line ends one left open, as the spec has
//   syntax stop at a double line break. A line held wholly in either is passed
//   over: what came before it carries on after it
// - Emphasis is found within one line, as the spec has it: `*italic*`,
//   `**bold**`, `***bold italic***`, and `_underline_`. A mark opens before a
//   character that isn't whitespace and closes after one, and `_` doesn't open
//   or close inside a word. A backslash escapes `*`, `_`, or itself
// - A character cue's line holds no notes, boneyard, or emphasis
namespace Fernanda::FountainSyntax {

// What a line is, as a whole. Fernanda never reads it, since the styling
// works from the spans, and the preview and printing are planned on
// fountain.h. It's kept for the tests, which check a script line by line
// against it
enum class Element
{
    Blank,
    Action,
    SceneHeading,
    Character,
    Dialogue,
    Parenthetical,
    Transition,
    Centered,
    Lyrics,
    PageBreak,
    Section,
    Synopsis,
    TitlePage,
    Boneyard, // a line held wholly in a boneyard
    Note,     // a line held wholly in a note
};

enum class Kind
{
    Marker,        // syntax characters, shown muted
    SceneHeading,  // the heading, scene number left out
    ScenePrefix,   // INT., EXT., EST., INT./EXT, INT/EXT, or I/E
    SceneNumber,   // `#1A#`, its `#` included
    Character,     // the name in a cue
    Extension,     // a cue's parenthetical, like `(V.O.)`
    Parenthetical, // a parenthetical line in dialogue
    Transition,
    Lyrics,
    Section,
    Synopsis,
    TitleKey, // a title page key, its colon included
    Emphasis,
    Strong,
    Underline,
    Note,     // a note, its brackets included
    Boneyard, // boneyard, its `/*` and `*/` included
};

// A stretch of a line, in UTF-16 code units as QString indexes them. Spans can
// overlap: a scene heading holds its prefix, and strong text inside emphasis
// is in both
struct Span
{
    qsizetype start = 0;
    qsizetype length = 0;
    Kind kind = Kind::Marker;
};

// Where in the document a line is: before anything but blank lines, in the
// title page, or past it
enum class Part
{
    Start,
    TitlePage,
    Body,
};

// What the lines before one leave for it. The first line's is the default: the
// document's start, after a blank line, so a first line can be a scene heading
// or a cue
struct State
{
    Part part = Part::Start;
    bool blank = true;     // the line before was blank, or there was none
    bool dialogue = false; // the line before was a cue, dialogue, or a
                           // parenthetical, so this one can continue it
    bool boneyard = false; // a boneyard is open
    bool note = false;     // a note is open

    friend bool operator==(const State&, const State&) = default;
};

// What one line holds
struct Line
{
    Element element = Element::Blank; // for the tests (Element)
    QList<Span> spans{};              // in no particular order
    State after{};                    // what this line leaves for the next
};

// Whether a line is blank: empty, or nothing but whitespace. Exactly two
// spaces isn't, since that's how Fountain keeps a blank line inside dialogue or
// a note
[[nodiscard]] inline bool isBlank(QStringView line)
{
    if (line == u"  ") {
        return false;
    }

    for (auto c : line) {
        if (!c.isSpace()) {
            return false;
        }
    }

    return true;
}

// The state as a block's int and back. The default state is 0, and a block with
// no state yet (-1) reads as the default. A part no state is written with reads
// as the body
[[nodiscard]] inline int toBlockState(const State& state)
{
    return static_cast<int>(state.part) | (state.blank ? 0 : 4) |
           (state.dialogue ? 8 : 0) | (state.boneyard ? 16 : 0) |
           (state.note ? 32 : 0);
}

[[nodiscard]] inline State fromBlockState(int state)
{
    if (state < 0) {
        return {};
    }

    State result{};
    result.part = (state & 3) == 3 ? Part::Body : static_cast<Part>(state & 3);
    result.blank = (state & 4) == 0;
    result.dialogue = (state & 8) != 0;
    result.boneyard = (state & 16) != 0;
    result.note = (state & 32) != 0;
    return result;
}

namespace Internal {

[[nodiscard]] inline bool isSpaceOrTab_(QChar c)
{
    return c == u' ' || c == u'\t';
}

// The first index at or after from that isn't a space or tab, or to
[[nodiscard]] inline qsizetype
skipBlanks_(QStringView line, qsizetype from, qsizetype to)
{
    while (from < to && isSpaceOrTab_(line[from])) {
        ++from;
    }

    return from;
}

// The end of [from, to) with trailing spaces and tabs left out
[[nodiscard]] inline qsizetype
trimEnd_(QStringView line, qsizetype from, qsizetype to)
{
    while (to > from && isSpaceOrTab_(line[to - 1])) {
        --to;
    }

    return to;
}

inline void
add_(QList<Span>& spans, qsizetype start, qsizetype length, Kind kind)
{
    if (length > 0) {
        spans << Span{ start, length, kind };
    }
}

inline void claim_(QList<bool>& literal, qsizetype from, qsizetype to)
{
    for (auto i = from; i < to; ++i) {
        literal[i] = true;
    }
}

// Whether [from, to) has an uppercase letter and no lowercase one, as a cue's
// name and a transition must. Scripts without case have neither, so a line in
// one isn't taken for a cue; `@` forces it
[[nodiscard]] inline bool
isUppercase_(QStringView line, qsizetype from, qsizetype to)
{
    auto upper = false;

    for (auto i = from; i < to; ++i) {
        if (line[i].isLower()) {
            return false;
        }

        upper = upper || line[i].isUpper();
    }

    return upper;
}

// The length of the scene heading prefix at at, its dot included, or 0. A
// prefix is followed by a dot or a space, and matched in any case
[[nodiscard]] inline qsizetype
scenePrefixLength_(QStringView line, qsizetype at, qsizetype to)
{
    static constexpr QStringView PREFIXES_[] = { u"INT./EXT", u"INT/EXT",
                                                 u"I/E",      u"INT",
                                                 u"EXT",      u"EST" };

    auto rest = line.sliced(at, to - at);

    for (auto prefix : PREFIXES_) {
        if (!rest.startsWith(prefix, Qt::CaseInsensitive) ||
            rest.size() == prefix.size()) {
            continue;
        }

        auto next = rest[prefix.size()];

        if (next == u'.') {
            return prefix.size() + 1;
        }

        if (next == u' ') {
            return prefix.size();
        }
    }

    return 0;
}

// Where a scene number (`#1A#`) at the end of [from, to) starts, or -1. Its
// content is letters, digits, dashes, and periods
[[nodiscard]] inline qsizetype
sceneNumberStart_(QStringView line, qsizetype from, qsizetype to)
{
    if (to - from < 3 || line[to - 1] != u'#') {
        return -1;
    }

    for (auto i = to - 2; i >= from; --i) {
        auto c = line[i];

        if (c == u'#') {
            return i < to - 2 ? i : -1;
        }

        if (!(c.isLetterOrNumber() || c == u'-' || c == u'.')) {
            return -1;
        }
    }

    return -1;
}

// A run of `*` or `_` that might open or close emphasis
struct Delimiter_
{
    qsizetype position = 0;
    qsizetype length = 0;
    QChar mark{};
    bool canOpen = false;
    bool canClose = false;
};

// Emphasis in [from, to), among the characters not yet claimed. Closers are
// taken left to right, each pairing with the nearest opener of its mark before
// it. Two `*` a side make strong text and one emphasis, so `***` is both;
// `_` underlines one at a time. A pair's marks are muted, and the runs between
// them can no longer pair
inline void parseEmphasis_(
    QStringView line,
    qsizetype from,
    qsizetype to,
    const QList<bool>& literal,
    QList<Span>& spans)
{
    QList<Delimiter_> delimiters{};

    for (auto i = from; i < to;) {
        auto c = line[i];

        if (literal[i] || (c != u'*' && c != u'_')) {
            ++i;
            continue;
        }

        auto end = i;

        while (end < to && line[end] == c && !literal[end]) {
            ++end;
        }

        auto before = i > from ? line[i - 1] : QChar(u' ');
        auto after = end < to ? line[end] : QChar(u' ');

        Delimiter_ delimiter{ i, end - i, c };
        delimiter.canOpen = !after.isSpace();
        delimiter.canClose = !before.isSpace();

        if (c == u'_') {
            delimiter.canOpen = delimiter.canOpen && !before.isLetterOrNumber();
            delimiter.canClose =
                delimiter.canClose && !after.isLetterOrNumber();
        }

        delimiters << delimiter;
        i = end;
    }

    for (qsizetype c = 0; c < delimiters.size();) {
        auto& closer = delimiters[c];

        if (closer.length == 0 || !closer.canClose) {
            ++c;
            continue;
        }

        auto o = c - 1;

        while (o >= 0 && (delimiters[o].length == 0 || !delimiters[o].canOpen ||
                          delimiters[o].mark != closer.mark)) {
            --o;
        }

        if (o < 0) {
            ++c;
            continue;
        }

        auto& opener = delimiters[o];
        auto use =
            closer.mark == u'*' && opener.length >= 2 && closer.length >= 2 ? 2
                                                                            : 1;

        auto kind = closer.mark == u'_' ? Kind::Underline
                    : use == 2          ? Kind::Strong
                                        : Kind::Emphasis;

        auto content_start = opener.position + opener.length;
        add_(spans, content_start - use, use, Kind::Marker);
        add_(spans, closer.position, use, Kind::Marker);
        add_(spans, content_start, closer.position - content_start, kind);

        opener.length -= use;
        closer.position += use;
        closer.length -= use;

        for (auto between = o + 1; between < c; ++between) {
            delimiters[between].length = 0;
        }

        if (closer.length == 0) {
            ++c;
        }
    }
}

// The inline syntax of [from, to): backslash escapes, notes, and boneyard, then
// emphasis (unless it's left out) among what they leave. A note or a boneyard
// still open at the line's end is left open in after
inline void parseInline_(
    QStringView line,
    qsizetype from,
    qsizetype to,
    QList<bool>& literal,
    QList<Span>& spans,
    State& after,
    bool emphasis)
{
    for (auto i = from; i < to; ++i) {
        if (literal[i]) {
            continue;
        }

        auto c = line[i];
        auto next = i + 1 < to ? line[i + 1] : QChar{};

        if (c == u'\\' && (next == u'*' || next == u'_' || next == u'\\')) {
            add_(spans, i, 1, Kind::Marker);
            claim_(literal, i, i + 2);
            ++i;
            continue;
        }

        auto boneyard = c == u'/' && next == u'*';
        auto note = c == u'[' && next == u'[';

        if (!boneyard && !note) {
            continue;
        }

        auto close = line.indexOf(boneyard ? u"*/" : u"]]", i + 2);
        auto kind = boneyard ? Kind::Boneyard : Kind::Note;

        add_(spans, i, 2, Kind::Marker);

        if (close < 0 || close + 2 > to) {
            add_(spans, i, to - i, kind);
            claim_(literal, i, to);
            (boneyard ? after.boneyard : after.note) = true;
            break;
        }

        add_(spans, close, 2, Kind::Marker);
        add_(spans, i, close + 2 - i, kind);
        claim_(literal, i, close + 2);
        i = close + 1;
    }

    if (emphasis) {
        parseEmphasis_(line, from, to, literal, spans);
    }
}

// A cue from from to to: the name, then any extension in parentheses, then any
// `^` marking dual dialogue. Whether the name is a natural cue's (uppercase) is
// the caller's to check
struct Cue_
{
    qsizetype nameEnd = 0;
    qsizetype extensionStart = -1;
    qsizetype bodyEnd = 0; // where the extension ends, `^` left out
    qsizetype caret = -1;
};

[[nodiscard]] inline Cue_ cueOf_(QStringView line, qsizetype from, qsizetype to)
{
    Cue_ cue{};
    cue.bodyEnd = to;

    if (to > from && line[to - 1] == u'^') {
        cue.caret = to - 1;
        cue.bodyEnd = trimEnd_(line, from, to - 1);
    }

    cue.nameEnd = cue.bodyEnd;

    for (auto i = from; i < cue.bodyEnd; ++i) {
        if (line[i] == u'(') {
            cue.extensionStart = i;
            cue.nameEnd = trimEnd_(line, from, i);
            break;
        }
    }

    return cue;
}

inline void addCue_(QList<Span>& spans, qsizetype nameStart, const Cue_& cue)
{
    add_(spans, nameStart, cue.nameEnd - nameStart, Kind::Character);

    if (cue.extensionStart >= 0) {
        add_(
            spans,
            cue.extensionStart,
            cue.bodyEnd - cue.extensionStart,
            Kind::Extension);
    }

    if (cue.caret >= 0) {
        add_(spans, cue.caret, 1, Kind::Marker);
    }
}

// Whether a line, at the document's start, opens a title page: a key that
// doesn't start with whitespace, then a colon
[[nodiscard]] inline bool isTitleKeyLine_(QStringView line)
{
    return !line.isEmpty() && !line.front().isSpace() && line.indexOf(u':') > 0;
}

// A title page line: a key and its colon, then its value, or a value on its
// own line, indented
inline void
parseTitleLine_(QStringView line, QList<bool>& literal, Line& result)
{
    result.element = Element::TitlePage;
    qsizetype value_start = 0;

    if (!isSpaceOrTab_(line.front())) {
        auto colon = line.indexOf(u':');

        if (colon > 0) {
            add_(result.spans, 0, colon + 1, Kind::TitleKey);
            claim_(literal, 0, colon + 1);
            value_start = colon + 1;
        }
    }

    parseInline_(
        line,
        value_start,
        line.size(),
        literal,
        result.spans,
        result.after,
        true);
}

// A line held in a boneyard or a note the line before left open, up to its
// close. Returns where the rest of the line starts, or the line's size when
// it's held to its end
[[nodiscard]] inline qsizetype
parseHeld_(QStringView line, QList<bool>& literal, Line& result, bool boneyard)
{
    auto kind = boneyard ? Kind::Boneyard : Kind::Note;
    auto close = line.indexOf(boneyard ? u"*/" : u"]]");

    if (close < 0) {
        add_(result.spans, 0, line.size(), kind);
        return line.size();
    }

    add_(result.spans, 0, close + 2, kind);
    add_(result.spans, close, 2, Kind::Marker);
    claim_(literal, 0, close + 2);
    (boneyard ? result.after.boneyard : result.after.note) = false;
    return close + 2;
}

} // namespace Internal

// Whether a word at [start, start + length) of a parsed line is prose, to be
// spell-checked. A scene heading's prefix, a scene number, and a cue's name and
// extension aren't: a word with any of its characters in one is left alone
[[nodiscard]] inline bool
isSpellChecked(const Line& line, qsizetype start, qsizetype length)
{
    for (const auto& span : line.spans) {
        if (span.kind != Kind::ScenePrefix && span.kind != Kind::SceneNumber &&
            span.kind != Kind::Character && span.kind != Kind::Extension) {
            continue;
        }

        if (start < span.start + span.length && span.start < start + length) {
            return false;
        }
    }

    return true;
}

// The syntax of one line, given what the lines before it left and whether the
// line after it is blank (or there is none). The line holds no line break
[[nodiscard]] inline Line
parseLine(QStringView line, const State& before, bool blankAfter)
{
    using Internal::add_;

    Line result{};
    result.after = before;
    auto& after = result.after;

    auto size = line.size();
    QList<bool> literal(size, false);

    // Inside a boneyard, or a note, that the line before left open. A blank
    // line ends a note but not a boneyard. A line held to its end is passed
    // over; what follows a close on the same line is dialogue in dialogue, and
    // action elsewhere
    if (before.boneyard || (before.note && !isBlank(line))) {
        auto rest =
            Internal::parseHeld_(line, literal, result, before.boneyard);
        auto rest_start = Internal::skipBlanks_(line, rest, size);

        if (rest_start == size) {
            result.element =
                before.boneyard ? Element::Boneyard : Element::Note;
            return result;
        }

        result.element = before.dialogue ? Element::Dialogue : Element::Action;
        Internal::parseInline_(
            line,
            rest,
            size,
            literal,
            result.spans,
            after,
            true);
        after.blank = false;
        return result;
    }

    if (isBlank(line)) {
        result.element = Element::Blank;
        after.blank = true;
        after.dialogue = false;
        after.note = false;

        if (after.part == Part::TitlePage) {
            after.part = Part::Body;
        }

        return result;
    }

    after.blank = false;

    if (after.part == Part::Start) {
        after.part =
            Internal::isTitleKeyLine_(line) ? Part::TitlePage : Part::Body;
    }

    if (after.part == Part::TitlePage) {
        after.dialogue = false;
        Internal::parseTitleLine_(line, literal, result);
        return result;
    }

    auto start = Internal::skipBlanks_(line, 0, size);
    auto end = Internal::trimEnd_(line, start, size);

    // Two spaces: a blank line kept inside dialogue, or else an action line
    if (start == end) {
        result.element = before.dialogue ? Element::Dialogue : Element::Action;
        return result;
    }

    auto first = line[start];
    auto second = start + 1 < end ? line[start + 1] : QChar{};

    // Text after its marks, with notes, boneyard, and emphasis
    auto inline_from = [&](qsizetype from, qsizetype to) {
        Internal::claim_(literal, 0, from);
        Internal::parseInline_(
            line,
            from,
            to,
            literal,
            result.spans,
            after,
            true);
    };

    if (first == u'!') {
        result.element = Element::Action;
        add_(result.spans, start, 1, Kind::Marker);
        after.dialogue = false;
        inline_from(start + 1, size);
        return result;
    }

    // Dialogue continues to the next blank line, with parentheticals and
    // lyrics among it
    if (before.dialogue) {
        after.dialogue = true;

        if (first == u'~') {
            result.element = Element::Lyrics;
            add_(result.spans, start, 1, Kind::Marker);
            add_(result.spans, start, end - start, Kind::Lyrics);
            inline_from(start + 1, size);
        } else if (first == u'(' && line[end - 1] == u')') {
            result.element = Element::Parenthetical;
            add_(result.spans, start, end - start, Kind::Parenthetical);
            inline_from(start, size);
        } else {
            result.element = Element::Dialogue;
            inline_from(0, size);
        }

        return result;
    }

    after.dialogue = false;

    if (first == u'=') {
        auto equals = start;

        while (equals < end && line[equals] == u'=') {
            ++equals;
        }

        if (equals == end && end - start >= 3) {
            result.element = Element::PageBreak;
            add_(result.spans, start, end - start, Kind::Marker);
            return result;
        }

        result.element = Element::Synopsis;
        add_(result.spans, start, 1, Kind::Marker);
        add_(result.spans, start, end - start, Kind::Synopsis);
        inline_from(start + 1, size);
        return result;
    }

    if (first == u'#') {
        auto hashes = start;

        while (hashes < end && line[hashes] == u'#') {
            ++hashes;
        }

        result.element = Element::Section;
        add_(result.spans, start, hashes - start, Kind::Marker);
        add_(result.spans, start, end - start, Kind::Section);
        inline_from(hashes, size);
        return result;
    }

    if (first == u'@') {
        auto cue = Internal::cueOf_(line, start + 1, end);
        result.element = Element::Character;
        add_(result.spans, start, 1, Kind::Marker);
        Internal::addCue_(result.spans, start + 1, cue);
        after.dialogue = true;
        return result;
    }

    if (first == u'~') {
        result.element = Element::Lyrics;
        add_(result.spans, start, 1, Kind::Marker);
        add_(result.spans, start, end - start, Kind::Lyrics);
        inline_from(start + 1, size);
        return result;
    }

    if (first == u'>') {
        if (end - start >= 2 && line[end - 1] == u'<') {
            result.element = Element::Centered;
            add_(result.spans, start, 1, Kind::Marker);
            add_(result.spans, end - 1, 1, Kind::Marker);
            Internal::claim_(literal, end - 1, end);
            inline_from(start + 1, end - 1);
            return result;
        }

        result.element = Element::Transition;
        add_(result.spans, start, 1, Kind::Marker);
        add_(result.spans, start, end - start, Kind::Transition);
        inline_from(start + 1, size);
        return result;
    }

    // A scene heading: forced with one leading period before a letter or a
    // digit, or a prefix with blank lines on both sides. A scene number at
    // its end is kept apart
    auto forced_heading = first == u'.' && second.isLetterOrNumber();
    auto prefix =
        forced_heading ? 0 : Internal::scenePrefixLength_(line, start, end);

    if (forced_heading || (prefix > 0 && before.blank && blankAfter)) {
        result.element = Element::SceneHeading;
        auto heading_end = end;

        if (auto number = Internal::sceneNumberStart_(line, start, end);
            number >= 0) {
            add_(result.spans, number, end - number, Kind::SceneNumber);
            add_(result.spans, number, 1, Kind::Marker);
            add_(result.spans, end - 1, 1, Kind::Marker);
            Internal::claim_(literal, number, end);
            heading_end = Internal::trimEnd_(line, start, number);
        }

        add_(result.spans, start, heading_end - start, Kind::SceneHeading);
        add_(result.spans, start, prefix, Kind::ScenePrefix);

        if (forced_heading) {
            add_(result.spans, start, 1, Kind::Marker);
        }

        inline_from(forced_heading ? start + 1 : start, heading_end);
        return result;
    }

    // A transition: uppercase, ending in `TO:` with nothing after it, and
    // blank lines on both sides. A space after the colon makes the line
    // action, as the spec offers for a line that only looks like one
    if (before.blank && blankAfter && line.endsWith(u"TO:") &&
        Internal::isUppercase_(line, start, size)) {
        result.element = Element::Transition;
        add_(result.spans, start, end - start, Kind::Transition);
        inline_from(start, size);
        return result;
    }

    // A cue: an uppercase name with at least one letter, after a blank line
    // and before text
    if (before.blank && !blankAfter) {
        auto cue = Internal::cueOf_(line, start, end);

        if (Internal::isUppercase_(line, start, cue.nameEnd)) {
            result.element = Element::Character;
            Internal::addCue_(result.spans, start, cue);
            after.dialogue = true;
            return result;
        }
    }

    // Anything else is action, its indentation kept
    result.element = Element::Action;
    inline_from(0, size);
    return result;
}

} // namespace Fernanda::FountainSyntax
