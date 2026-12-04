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

#include <QDateTime>
#include <QDesktopServices>
#include <QLocale>
#include <QPushButton>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QWidget>

#include <Coco/Debug.h>

#include "core/CoreConstants.h"
#include "core/vault/Vault.h"
#include "core/vault/VaultArchiver.h"
#include "core/vault/VaultArchives.h"
#include "ui/settings/ArchiveText.h"
#include "ui/settings/SettingRow.h"
#include "ui/settings/SettingsPage.h"

namespace Fernanda::Ui {

// The settings dialog's Backups page: Back up now, for this vault
// (core/vault/VaultArchiver.h), and Show folder. Backups have no settings.
//
// Back up now stays enabled while a backup waits or runs, as Check for
// updates does: asking again adds nothing, and disabling the button would
// move focus off it. The last row follows the vault's VaultArchiver, which
// starts and finishes the backup while the page is open, so its description
// says when the last backup was made, or that one is waiting, running, failed,
// found nothing changed, or wasn't made, and what the last one left out
class SettingsBackupsPage : public SettingsPage
{
    Q_OBJECT

public:
    SettingsBackupsPage(Vault* vault, QWidget* parentSettingsDialog)
        : SettingsPage(vault, parentSettingsDialog)
    {
        setup_();
    }

    ~SettingsBackupsPage() override { TRACER; }

private:
    SettingRow* lastBackupRow_ = nullptr;
    QPushButton* showFolderButton_ = nullptr;

    void setup_()
    {
        auto* archiver = vault()->archiver();

        addHeading(tr("Backups"));

        auto* back_up_now = new QPushButton(tr("Back up now"), content());

        connect(back_up_now, &QPushButton::clicked, this, [archiver] {
            archiver->backUpNow();
        });

        addRow(
            tr("Back up now"),
            tr("Save a zipped copy of the whole vault in %1, outside the "
               "vault. Fernanda never deletes backups.")
                .arg(archiver->backupsDir().prettyQString()),
            back_up_now);

        showFolderButton_ = new QPushButton(tr("Show folder"), content());

        connect(showFolderButton_, &QPushButton::clicked, this, [archiver] {
            QDesktopServices::openUrl(
                QUrl::fromLocalFile(archiver->backupsDir().toQString()));
        });

        lastBackupRow_ = addRow(tr("Last backup"), {}, showFolderButton_);

        connect(
            archiver,
            &VaultArchiver::changed,
            this,
            &SettingsBackupsPage::showState_);

        showState_();
    }

    // Show folder waits for the first backup of any vault, which makes the
    // folder
    void showState_()
    {
        auto* archiver = vault()->archiver();

        lastBackupRow_->setDescription(stateText_(archiver));
        showFolderButton_->setEnabled(archiver->backupsDir().isDir());
    }

    [[nodiscard]] QString stateText_(const VaultArchiver* archiver) const
    {
        if (archiver->isBackupRunning()) {
            return tr("Backing up…");
        }

        if (archiver->isBackupWaiting()) {
            return tr("Waiting to back up…");
        }

        const auto& result = archiver->lastBackupResult();

        if (!result) {
            return tr("None made since Fernanda started.");
        }

        auto last_ms = archiver->lastBackupMs();
        auto last = QLocale().toString(
            QDateTime::fromMSecsSinceEpoch(last_ms),
            QLocale::ShortFormat);

        QStringList lines{ outcomeText_(*result, last) };
        auto made = result->outcome == VaultArchives::Outcome::Made ||
                    result->outcome == VaultArchives::Outcome::Unchanged;

        if (!made && last_ms > 0) {
            lines << tr("The last one made is from %1.").arg(last);
        }

        auto skipped =
            ArchiveText::skipped(tr("Left out of backups:"), result->skipped);

        if (!skipped.isEmpty()) {
            lines << skipped;
        }

        return lines.join(u'\n');
    }

    // What the last backup asked for did. last is when the last one made was
    [[nodiscard]] QString
    outcomeText_(const VaultArchives::Result& result, const QString& last) const
    {
        switch (result.outcome) {
        case VaultArchives::Outcome::Made:
            return tr("Made %1.").arg(last);
        case VaultArchives::Outcome::Unchanged:
            return tr("Nothing has changed since the last backup, from %1.")
                .arg(last);
        case VaultArchives::Outcome::TooLarge:
            return tr("No backup was made: the vault holds %1, over the %2 "
                      "limit.")
                .arg(
                    ArchiveText::size(result.bytes, 1),
                    ArchiveText::size(ARCHIVE_MAX_VAULT_BYTES, 0));
        case VaultArchives::Outcome::NoRoom:
            return tr(
                "No backup was made: there isn't enough free space on "
                "the disk for one.");
        case VaultArchives::Outcome::Failed:
        case VaultArchives::Outcome::Stopped:
            break;
        }

        return tr("The last backup couldn't be made.");
    }
};

} // namespace Fernanda::Ui
