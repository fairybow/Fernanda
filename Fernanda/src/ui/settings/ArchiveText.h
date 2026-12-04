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

#include <QCoreApplication>
#include <QList>
#include <QLocale>
#include <QString>
#include <QStringList>
#include <QtTypes>

#include "core/CoreConstants.h"
#include "core/vault/VaultArchives.h"

// Text the Snapshots and Backups pages share about an archive: sizes, and the
// files and folders an archive left out
namespace Fernanda::Ui::ArchiveText {

namespace Internal {

// How many left-out files are named before the rest are counted
constexpr qsizetype MAX_SKIPPED_NAMED_ = 5;

} // namespace Internal

// A size as people read one ("2 GB", "2.3 GB"), in the user's locale, with
// the decimal places asked for: none for a limit, which is a round number,
// and one for a size measured
[[nodiscard]] inline QString size(qint64 bytes, int decimals)
{
    return QLocale().formattedDataSize(
        bytes,
        decimals,
        QLocale::DataSizeTraditionalFormat);
}

// The files and folders an archive left out, one line each after lead, with
// why. Only the first few are named, and the rest counted. Empty when nothing
// was left out
[[nodiscard]] inline QString
skipped(const QString& lead, const QList<VaultArchives::Skipped>& skipped)
{
    if (skipped.isEmpty()) {
        return {};
    }

    QStringList lines{ lead };
    auto named = qMin(skipped.size(), Internal::MAX_SKIPPED_NAMED_);

    for (qsizetype i = 0; i < named; ++i) {
        const auto& item = skipped.at(i);
        auto path = item.isFolder ? item.path + u'/' : item.path;

        switch (item.reason) {
        case VaultArchives::SkipReason::UnzippableName:
            lines << QCoreApplication::translate(
                         "ArchiveText",
                         "• %1 (zip files can't hold \"\\\" in a name)")
                         .arg(path);
            break;
        case VaultArchives::SkipReason::TooLarge:
            lines << QCoreApplication::translate(
                         "ArchiveText",
                         "• %1 (over %2)")
                         .arg(path, size(ARCHIVE_SKIP_FILE_BYTES, 0));
            break;
        }
    }

    auto rest = skipped.size() - named;

    if (rest > 0) {
        lines << QCoreApplication::translate(
            "ArchiveText",
            "…and %Ln more.",
            nullptr,
            int(rest));
    }

    return lines.join(u'\n');
}

} // namespace Fernanda::Ui::ArchiveText
