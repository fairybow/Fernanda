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
#include <QString>
#include <QStringView>
#include <QUrl>
#include <QtMinMax>

#include <Coco/Path.h>

#include "core/files/FileTypes.h"
#include "core/files/PathKey.h"
#include "views/text/MarkdownSyntax.h"

using namespace Qt::StringLiterals;

// Where a Markdown link goes, from its destination as written
// (MarkdownSyntax::Link), how a heading link finds its heading, and which file
// a file link opens. Free functions, tested without an editor; only
// linkedFile reads the disk. QtCore-only.
//
// A destination is a web address, a heading in the same file, or a path to a
// file. Only http, https, and mailto addresses are web addresses; any other
// scheme goes nowhere, as the system could hand it to a program
namespace Fernanda::MarkdownLinks {

struct Target
{
    enum class Kind
    {
        None,
        Web,     // value is the address, www. given http://
        Heading, // value is the heading's text, percent-decoded
        File,    // value is the path, percent-decoded, any #heading dropped
    };

    Kind kind = Kind::None;
    QString value{};
};

namespace Internal {

// The scheme a destination starts with (MarkdownSyntax::schemeLength),
// lowercased, or an empty string
[[nodiscard]] inline QString schemeOf_(QStringView destination)
{
    return destination.first(MarkdownSyntax::schemeLength(destination))
        .toString()
        .toLower();
}

[[nodiscard]] inline QString percentDecoded_(QStringView text)
{
    return QUrl::fromPercentEncoding(text.toUtf8());
}

} // namespace Internal

// A destination as written, less what isn't the destination: the angle
// brackets around one, or the title after one, with backslash escapes
// resolved
[[nodiscard]] inline QString destinationOf(QStringView written)
{
    auto text = written.trimmed();

    if (text.startsWith(u'<')) {
        auto close = text.indexOf(u'>');
        text = close < 0 ? text.sliced(1) : text.sliced(1, close - 1);
    } else {
        for (qsizetype i = 0; i < text.size(); ++i) {
            if (text[i] == u' ' || text[i] == u'\t') {
                text = text.first(i);
                break;
            }
        }
    }

    QString result{};
    result.reserve(text.size());

    for (qsizetype i = 0; i < text.size(); ++i) {
        if (text[i] == u'\\' && i + 1 < text.size() &&
            MarkdownSyntax::isEscapable(text[i + 1])) {
            ++i;
        }

        result += text[i];
    }

    return result;
}

[[nodiscard]] inline Target targetOf(QStringView destination)
{
    using Kind = Target::Kind;

    if (destination.isEmpty()) {
        return {};
    }

    if (destination.startsWith(u"www.", Qt::CaseInsensitive)) {
        return { Kind::Web, u"http://"_s + destination.toString() };
    }

    if (auto scheme = Internal::schemeOf_(destination); !scheme.isEmpty()) {
        if (scheme == u"http" || scheme == u"https" || scheme == u"mailto") {
            return { Kind::Web, destination.toString() };
        }

        return {};
    }

    if (destination.startsWith(u'#')) {
        auto heading = Internal::percentDecoded_(destination.sliced(1));
        return heading.isEmpty() ? Target{} : Target{ Kind::Heading, heading };
    }

    auto hash = destination.indexOf(u'#');
    auto path = Internal::percentDecoded_(
        hash < 0 ? destination : destination.first(hash));

    return path.isEmpty() ? Target{} : Target{ Kind::File, path };
}

// A heading's text, or a heading link's, in the form the two are matched in:
// lowercased, letters and digits kept, spaces and hyphens made hyphens, all
// else dropped, and hyphens trimmed from the ends. So "## My Heading!", "#My
// Heading", and GitHub's "#my-heading" all come to "my-heading". A heading's
// own `#` markers drop out
[[nodiscard]] inline QString headingSlug(QStringView text)
{
    QString slug{};
    slug.reserve(text.size());

    for (auto c : text) {
        if (c.isLetterOrNumber()) {
            slug += c.toLower();
        } else if (c == u' ' || c == u'\t' || c == u'-') {
            slug += u'-';
        }
    }

    qsizetype start = 0;
    auto end = slug.size();

    while (start < end && slug[start] == u'-') {
        ++start;
    }

    while (end > start && slug[end - 1] == u'-') {
        --end;
    }

    return slug.sliced(start, end - start);
}

// A heading line's text as a heading link names it, for headingSlug: the
// line from its markers on, less each link's destination and title, which a
// rendered heading doesn't show. So "## See [the notes](notes.md)" reads
// "## See [the notes]()", which slugs to GitHub's "see-the-notes". Empty for a
// line that isn't a heading
[[nodiscard]] inline QString
headingText(QStringView text, const MarkdownSyntax::Line& line)
{
    using MarkdownSyntax::Kind;

    if (line.headingLevel == 0) {
        return {};
    }

    auto start = text.size();
    QList<bool> hidden(text.size(), false);

    for (const auto& span : line.spans) {
        if (span.kind == Kind::Heading) {
            start = qMin(start, span.start);
        } else if (span.kind == Kind::LinkUrl) {
            for (auto i = span.start; i < span.start + span.length; ++i) {
                hidden[i] = true;
            }
        }
    }

    QString result{};
    result.reserve(text.size() - start);

    for (auto i = start; i < text.size(); ++i) {
        if (!hidden[i]) {
            result += text[i];
        }
    }

    return result;
}

// Where a file link's path may lead, in the order to look: from the vault's
// root for a path starting with /, as in Obsidian; beside the linking file,
// then from the vault's root, for any other. An absolute path from the
// system (C:/...) is itself. Nothing here touches the disk
[[nodiscard]] inline Coco::PathList fileLinkCandidates(
    const Coco::Path& linkingFolder,
    const Coco::Path& vaultRoot,
    const QString& path)
{
    if (path.startsWith(u'/')) {
        qsizetype start = 0;

        while (start < path.size() && path[start] == u'/') {
            ++start;
        }

        return { vaultRoot / Coco::Path(path.sliced(start)) };
    }

    Coco::Path relative(path);
    return { linkingFolder / relative, vaultRoot / relative };
}

// The file a file link opens, or an empty path: at each place the link may
// lead, in fileLinkCandidates' order, the file it names, else the first file
// by name that's named that before its extension, as Obsidian finds a note
// from a link without .md. So [Notes](Notes) opens Notes.md, or Notes.pdf
// before Notes.txt if those are what's there, the same one each time. Only
// types Fernanda opens count. Names match as PathKey compares them:
// regardless of case on Windows and macOS
[[nodiscard]] inline Coco::Path linkedFile(
    const Coco::Path& linkingFolder,
    const Coco::Path& vaultRoot,
    const QString& path)
{
    for (const auto& candidate :
         fileLinkCandidates(linkingFolder, vaultRoot, path)) {
        if (candidate.isFile() && FileTypes::isSupported(candidate)) {
            return candidate;
        }

        auto wanted = PathKey::of(candidate);
        auto files = Coco::filePaths(candidate.parent());
        std::sort(files.begin(), files.end());

        for (const auto& file : files) {
            if (FileTypes::isSupported(file) &&
                PathKey::of(file.parent() / file.stem()) == wanted) {
                return file;
            }
        }
    }

    return {};
}

} // namespace Fernanda::MarkdownLinks
