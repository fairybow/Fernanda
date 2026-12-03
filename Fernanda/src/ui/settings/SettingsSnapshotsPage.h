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
#include <QUrl>
#include <QWidget>

#include <Coco/Debug.h>

#include "core/vault/Vault.h"
#include "core/vault/VaultArchiver.h"
#include "core/vault/VaultConfig.h"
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
// was taken, or that one is running or failed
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

        auto last_ms = archiver->lastSnapshotMs();
        auto last = QLocale().toString(
            QDateTime::fromMSecsSinceEpoch(last_ms),
            QLocale::ShortFormat);

        if (archiver->lastSnapshotFailed()) {
            return last_ms > 0
                       ? tr("The last snapshot couldn't be taken. The newest "
                            "is from %1.")
                             .arg(last)
                       : tr("The last snapshot couldn't be taken, and the "
                            "vault has none yet.");
        }

        return last_ms > 0 ? tr("Newest snapshot: %1.").arg(last)
                           : tr("No snapshots yet.");
    }
};

} // namespace Fernanda::Ui
