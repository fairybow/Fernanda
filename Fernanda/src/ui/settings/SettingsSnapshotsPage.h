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
#include "core/vault/VaultConfig.h"
#include "ui/settings/ArchiveText.h"
#include "ui/settings/SettingRow.h"
#include "ui/settings/SettingsPage.h"
#include "ui/widgets/DisplaySlider.h"

namespace Fernanda::Ui {

// The settings dialog's Snapshots page: whether this vault's snapshots are
// taken, how often, and how many to keep (core/vault/VaultArchiver.h).
//
// The interval and the number to keep hang on the switch. The last row
// follows the vault's VaultArchiver, which can start or finish a snapshot
// while the page is open, so its description says when the newest snapshot
// was taken, or that one is running, failed, or wasn't taken, and what the
// last one left out
class SettingsSnapshotsPage : public SettingsPage
{
    Q_OBJECT

public:
    SettingsSnapshotsPage(Vault* vault, QWidget* parentSettingsDialog)
        : SettingsPage(vault, parentSettingsDialog)
    {
        setup_();
    }

    ~SettingsSnapshotsPage() override { TRACER; }

private:
    SettingRow* folderRow_ = nullptr;
    QPushButton* showFolderButton_ = nullptr;

    void setup_()
    {
        const auto& config = vault()->config();

        addHeading(tr("Snapshots"));

        auto item = addSwitch(
            tr("Take snapshots"),
            tr("Save a zipped copy of the whole vault every so often, while "
               "anything in it has changed, to bring back after a mistake or "
               "a loss. Snapshots are kept in %1, outside the vault.")
                .arg(vault()->archiver()->snapshotsDir().prettyQString()),
            config.snapshotsEnabled(),
            &VaultConfig::setSnapshotsEnabled);

        // Applies live while dragging; the Vault writes once it settles
        auto* interval = new DisplaySlider(
            VaultConfig::MIN_SNAPSHOT_INTERVAL,
            VaultConfig::MAX_SNAPSHOT_INTERVAL,
            config.snapshotInterval(),
            content());
        connect(
            interval,
            &DisplaySlider::valueChanged,
            this,
            [this](int value) {
                vault()->setConfig(&VaultConfig::setSnapshotInterval, value);
            });
        auto* interval_row = addRow(
            tr("Take a snapshot every"),
            tr("Minutes between snapshots."),
            interval);

        auto* kept = new DisplaySlider(
            VaultConfig::MIN_SNAPSHOTS_KEPT,
            VaultConfig::MAX_SNAPSHOTS_KEPT,
            config.snapshotsKept(),
            content());
        connect(kept, &DisplaySlider::valueChanged, this, [this](int value) {
            vault()->setConfig(&VaultConfig::setSnapshotsKept, value);
        });
        auto* kept_row = addRow(
            tr("Snapshots to keep"),
            tr("The vault's oldest snapshot is deleted when a new one would go "
               "past this number."),
            kept);

        enableWith(item.toggle, { interval_row, kept_row });

        setupFolderRow_();
    }

    // Show folder, with the state of the vault's snapshots as the row's
    // description (showState_)
    void setupFolderRow_()
    {
        auto* archiver = vault()->archiver();

        showFolderButton_ = new QPushButton(tr("Show folder"), content());

        connect(showFolderButton_, &QPushButton::clicked, this, [archiver] {
            QDesktopServices::openUrl(
                QUrl::fromLocalFile(archiver->snapshotsDir().toQString()));
        });

        folderRow_ = addRow(tr("Snapshots folder"), {}, showFolderButton_);

        connect(
            archiver,
            &VaultArchiver::changed,
            this,
            &SettingsSnapshotsPage::showState_);

        showState_();
    }

    // Show folder waits for the first snapshot of any vault, which makes the
    // folder
    void showState_()
    {
        auto* archiver = vault()->archiver();

        folderRow_->setDescription(stateText_(archiver));
        showFolderButton_->setEnabled(archiver->snapshotsDir().isDir());
    }

    [[nodiscard]] QString stateText_(const VaultArchiver* archiver) const
    {
        if (archiver->isSnapshotRunning()) {
            return tr("Taking a snapshot…");
        }

        QStringList lines{};
        const auto& result = archiver->lastSnapshotResult();

        if (result) {
            auto outcome = outcomeText_(*result);

            if (!outcome.isEmpty()) {
                lines << outcome;
            }
        }

        auto last_ms = archiver->lastSnapshotMs();

        lines
            << (last_ms > 0
                    ? tr("Newest snapshot: %1.")
                          .arg(
                              QLocale().toString(
                                  QDateTime::fromMSecsSinceEpoch(last_ms),
                                  QLocale::ShortFormat))
                    : tr("No snapshots yet."));

        if (result) {
            auto skipped = ArchiveText::skipped(
                tr("Left out of snapshots:"),
                result->skipped);

            if (!skipped.isEmpty()) {
                lines << skipped;
            }
        }

        return lines.join(u'\n');
    }

    // Why the last snapshot tried wasn't taken, or nothing when it was, or
    // when nothing had changed
    [[nodiscard]] QString
    outcomeText_(const VaultArchives::Result& result) const
    {
        switch (result.outcome) {
        case VaultArchives::Outcome::TooLarge:
            return tr("No snapshot was taken: the vault holds %1, over the %2 "
                      "limit.")
                .arg(
                    ArchiveText::size(result.bytes, 1),
                    ArchiveText::size(ARCHIVE_MAX_VAULT_BYTES, 0));
        case VaultArchives::Outcome::NoRoom:
            return tr(
                "No snapshot was taken: there isn't enough free space "
                "on the disk for one.");
        case VaultArchives::Outcome::Failed:
            return tr("The last snapshot couldn't be taken.");
        case VaultArchives::Outcome::Made:
        case VaultArchives::Outcome::Unchanged:
        case VaultArchives::Outcome::Stopped:
            break;
        }

        return {};
    }
};

} // namespace Fernanda::Ui
