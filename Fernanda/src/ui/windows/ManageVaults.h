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
#include <functional>
#include <utility>

#include <QAction>
#include <QCollator>
#include <QDesktopServices>
#include <QDialog>
#include <QEvent>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QList>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QPalette>
#include <QPoint>
#include <QPushButton>
#include <QSize>
#include <QUrl>
#include <QVBoxLayout>
#include <QWidget>

#include <Coco/Debug.h>
#include <Coco/Path.h>

#include "core/app/VaultEntry.h"
#include "core/app/VaultOrder.h"
#include "ui/UiConstants.h"
#include "ui/UiUtility.h"
#include "ui/dialogs/AboutPanel.h"
#include "ui/dialogs/NewVaultDialog.h"
#include "ui/dialogs/RenameDialog.h"
#include "ui/widgets/Glyph.h"
#include "ui/widgets/HoverSync.h"
#include "ui/windows/VaultOrderButton.h"

namespace Fernanda::Ui {

using namespace Qt::StringLiterals;

class ManageVaults : public QWidget
{
    Q_OBJECT

public:
    // Two live providers, not cached values: ManageVaults can stay open while
    // vaults are opened from elsewhere, so it reads App's current state at
    // click/refresh time. startDirProvider yields the create/open MRU dir;
    // vaultsProvider yields the MRO vaults list for the recents column.
    // vaultRenamer renames a vault's folder in place, from its old root to its
    // new one, and says whether it did: App's, so every vault's rename goes
    // through App. vaultOrder is the list's order to start in, App's saved one
    ManageVaults(
        std::function<Coco::Path()> startDirProvider,
        std::function<QList<VaultEntry>()> vaultsProvider,
        std::function<bool(const Coco::Path&, const Coco::Path&)> vaultRenamer,
        VaultOrder vaultOrder,
        QAction* quitAction)
        : QWidget(nullptr)
        , startDirProvider_(std::move(startDirProvider))
        , vaultsProvider_(std::move(vaultsProvider))
        , vaultRenamer_(std::move(vaultRenamer))
        , vaultOrder_(vaultOrder)
    {
        setup_(quitAction);
    }

    ~ManageVaults() override { TRACER; }

    // Rebuild the recents column from the live provider. App connects this to
    // its vaultsChanged signal, so a picker left open reflects a vault opened,
    // closed, removed, or renamed under it. Cheap and wholesale — the list is
    // short. In the order the button shows
    void refreshRecents()
    {
        recentsList_->clear();

        const auto entries = ordered_(vaultsProvider_());

        if (entries.isEmpty()) {
            auto placeholder = new QListWidgetItem(tr("No recent vaults yet."));
            placeholder->setFlags(placeholder->flags() & ~Qt::ItemIsEnabled);
            recentsList_->addItem(placeholder);
            return;
        }

        for (const auto& entry : entries) {
            recentsList_->addItem(buildRecentItem_(entry));
        }
    }

signals:
    void openOrMakeVaultRequested(const Coco::Path& vaultRoot);

    // Remove-from-list: a registry edit, not a filesystem one — the folder is
    // untouched, only the recents entry is dropped. App owns recents, so this
    // routes there rather than ManageVaults editing AppConfig
    void forgetVaultRequested(const Coco::Path& vaultRoot);

    // Make the vault at vaultRoot the Common Vault, or have none. App owns the
    // choice (it's saved in fernanda.json) and every window's drawer, so these
    // route there
    void commonVaultSetRequested(const Coco::Path& vaultRoot);
    void commonVaultUnsetRequested();

    // The order button moved the list to a new order. App keeps it in
    // fernanda.json, so the next Manage Vaults starts in it
    void vaultOrderChanged(VaultOrder order);

protected:
    // The missing rows' glyph is tinted from the palette when the list is
    // built, so a new palette (the system switching between light and dark)
    // builds the list again
    void changeEvent(QEvent* event) override
    {
        QWidget::changeEvent(event);

        if (event->type() == QEvent::PaletteChange && recentsList_) {
            refreshRecents();
        }
    }

private:
    // Yields the directory the create/open dialogs should start in — the
    // create/open MRU dir, or Documents on first run. A live provider, not a
    // cached value: ManageVaults can stay open while vaults are opened from
    // elsewhere, so it reads App's current value at click time rather than
    // snapshotting a stale one at construction
    std::function<Coco::Path()> startDirProvider_;

    // Yields the MRO vaults list for the recents column. Same live-read
    // rationale as startDirProvider_ — App owns the data, this reads it fresh
    std::function<QList<VaultEntry>()> vaultsProvider_;

    // Renames a vault's folder. App's, since App owns the vaults, open or not,
    // and everything that follows a folder when it's renamed
    std::function<bool(const Coco::Path&, const Coco::Path&)> vaultRenamer_;

    VaultOrder vaultOrder_;

    VaultOrderButton* orderButton_ = nullptr;
    QListWidget* recentsList_ = nullptr;

    // Item-data roles for a recents row: the open target (at UserRole) plus the
    // three derived flags the context menu gates on. Stashed at build time and
    // refreshed whenever refreshRecents rebuilds the list (on vaultsChanged),
    // so a right-click reads current state without re-scanning the provider
    static constexpr int RootRole_ = Qt::UserRole;
    static constexpr int MissingRole_ = Qt::UserRole + 1;
    static constexpr int OpenRole_ = Qt::UserRole + 2;
    static constexpr int CommonRole_ = Qt::UserRole + 3;

    void setup_(QAction* quitAction)
    {
        // TODO: Should all instances of delete on close be applied in the class
        // itself or from the outside?
        setAttribute(Qt::WA_DeleteOnClose);

        setupUi_();

        // A fixed size, but never less than the layout needs: a fixed size
        // smaller than that squeezes the columns, and a label with a picture
        // in it (the About panel's icon) is cut off rather than refused
        setFixedSize(QSize(MANAGE_VAULTS_WIDTH, MANAGE_VAULTS_HEIGHT)
                         .expandedTo(minimumSizeHint()));

        addAction(quitAction);
    }

    void setupUi_()
    {
        // Left column is icon, version, and buttons. Right side is the Recent
        // Vaults list

        auto root_layout = new QHBoxLayout(this);
        root_layout->setContentsMargins(48, 48, 48, 48);
        root_layout->setSpacing(48);

        root_layout->addLayout(buildMainColumn_(), 1);
        root_layout->addLayout(buildRecentsColumn_(), 1);
    }

    QVBoxLayout* buildMainColumn_()
    {
        auto column_layout = new QVBoxLayout;
        column_layout->setSpacing(12);
        column_layout->addStretch();

        column_layout->addWidget(new AboutPanel(this));

        column_layout->addSpacing(24);

        column_layout->addWidget(
            Ui::buildPushButton(
                tr("Create new vault"),
                this,
                &ManageVaults::onNewVaultClicked_));

        column_layout->addWidget(
            Ui::buildPushButton(
                tr("Open folder as vault"),
                this,
                &ManageVaults::onOpenFolderAsVaultClicked_));

        column_layout->addStretch();

        return column_layout;
    }

    QVBoxLayout* buildRecentsColumn_()
    {
        // The recents list reads App's vaults list via the provider. Entries
        // can point at folders that have since moved or been deleted, so
        // buildRecentItem_ marks a missing state (an alert icon, disabled row)
        // rather than assuming every path resolves
        auto column_layout = new QVBoxLayout;
        column_layout->setSpacing(12);

        // The title, and the order button level with it at the list's right
        orderButton_ = new VaultOrderButton(vaultOrder_, this);
        connect(
            orderButton_,
            &VaultOrderButton::clicked,
            this,
            &ManageVaults::onVaultOrderClicked_);

        auto title_layout = new QHBoxLayout;
        title_layout->addWidget(new QLabel(tr("Recent vaults"), this));
        title_layout->addStretch();
        title_layout->addWidget(orderButton_);
        column_layout->addLayout(title_layout);

        recentsList_ = new QListWidget(this);

        // Only a missing row has an icon. The icon size is the glyph's, so its
        // name sits beside the glyph; left unset, the list makes room for the
        // largest size the icon offers. And every row gets one height: the
        // style lays out a row with an icon a couple of pixels taller than one
        // without, however small the icon
        recentsList_->setIconSize(QSize(
            MANAGE_VAULTS_MISSING_ICON_EXTENT,
            MANAGE_VAULTS_MISSING_ICON_EXTENT));
        recentsList_->setUniformItemSizes(true);

        // The hovered row follows the pointer while the scroll bar is dragged
        HoverSync::followScrollBars(recentsList_);

        // Activation (double-click / Enter) opens; a stray single click while
        // scanning the list shouldn't launch a window. Single-click-to-open is
        // a one-line switch to itemClicked if we want Obsidian's exact feel
        connect(
            recentsList_,
            &QListWidget::itemActivated,
            this,
            &ManageVaults::onRecentActivated_);

        // Per-row actions live in a right-click menu, Obsidian-style, so the
        // fixed layout is untouched. A disabled (missing) row still yields an
        // item to itemAt and still emits this, so remove-from-list reaches a
        // moved/deleted vault — which is exactly when you want it
        recentsList_->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(
            recentsList_,
            &QWidget::customContextMenuRequested,
            this,
            &ManageVaults::onRecentsContextMenu_);

        column_layout->addWidget(recentsList_, 1);

        refreshRecents();

        return column_layout;
    }

    // One row. Text is the vault name; the open target and the three gate flags
    // ride in item data. A missing folder gets the warning glyph and is
    // disabled, so it can't activate — the teeth of the missing state
    QListWidgetItem* buildRecentItem_(const VaultEntry& entry)
    {
        auto item = new QListWidgetItem(entry.name);
        item->setData(RootRole_, entry.root.toQString());
        item->setData(MissingRole_, entry.missing);
        item->setData(OpenRole_, entry.open);
        item->setData(CommonRole_, entry.isCommon);

        if (entry.missing) {
            item->setIcon(missingIcon_());
            item->setToolTip(
                tr("Folder not found — %1").arg(entry.root.prettyQString()));
            item->setFlags(item->flags() & ~Qt::ItemIsEnabled);
        } else {
            item->setToolTip(entry.root.prettyQString());
        }

        return item;
    }

    // The warning glyph, tinted as the disabled row's name is. Given for the
    // Disabled mode too, since the row is always disabled: the style would
    // otherwise grey the tinted glyph a second time
    [[nodiscard]] QIcon missingIcon_() const
    {
        auto pixmap = Glyph::render(
            u":/lucide/TriangleAlert.svg"_s,
            MANAGE_VAULTS_MISSING_ICON_EXTENT,
            recentsList_->palette().color(
                QPalette::Disabled,
                MANAGE_VAULTS_MISSING_ICON_ROLE),
            recentsList_->devicePixelRatioF());

        QIcon icon{};
        icon.addPixmap(pixmap, QIcon::Normal);
        icon.addPixmap(pixmap, QIcon::Disabled);
        return icon;
    }

    // The vaults in the list's order. The provider gives them most recently
    // used first. By name, they're compared as the file tree compares names
    // (letter case ignored, a number in a name read as a number), and two
    // with one name by their paths, so they keep one order
    [[nodiscard]] QList<VaultEntry> ordered_(QList<VaultEntry> entries) const
    {
        if (vaultOrder_ == VaultOrder::Recent) {
            return entries;
        }

        QCollator collator{};
        collator.setNumericMode(true);
        collator.setCaseSensitivity(Qt::CaseInsensitive);

        auto before = [&collator](const VaultEntry& a, const VaultEntry& b) {
            if (auto by_name = collator.compare(a.name, b.name); by_name != 0) {
                return by_name < 0;
            }

            return collator.compare(
                       a.root.prettyQString(),
                       b.root.prettyQString()) < 0;
        };

        if (vaultOrder_ == VaultOrder::NameAscending) {
            std::sort(entries.begin(), entries.end(), before);
        } else {
            std::sort(
                entries.begin(),
                entries.end(),
                [&before](const VaultEntry& a, const VaultEntry& b) {
                    return before(b, a);
                });
        }

        return entries;
    }

    // Recent, then name A to Z, then Z to A, then recent again
    void onVaultOrderClicked_()
    {
        switch (vaultOrder_) {
        case VaultOrder::Recent:
            vaultOrder_ = VaultOrder::NameAscending;
            break;
        case VaultOrder::NameAscending:
            vaultOrder_ = VaultOrder::NameDescending;
            break;
        case VaultOrder::NameDescending:
            vaultOrder_ = VaultOrder::Recent;
            break;
        }

        orderButton_->setOrder(vaultOrder_);
        refreshRecents();

        emit vaultOrderChanged(vaultOrder_);
    }

    void onNewVaultClicked_()
    {
        NewVaultDialog dialog(this, startDirProvider_());

        // The dialog's validation is advisory; mkdir is authoritative. The
        // target can appear between the two, so re-exec on failure with the
        // error inline and the user's input preserved
        while (dialog.exec() == QDialog::Accepted) {
            auto root = dialog.vaultRoot();

            if (Coco::mkdir(root)) {
                emit openOrMakeVaultRequested(root);
                return;
            }

            dialog.setError(tr("Could not create a folder there."));
        }
    }

    void onOpenFolderAsVaultClicked_()
    {
        auto dir =
            Coco::getDir(this, tr("Open folder as vault"), startDirProvider_());
        if (dir.isEmpty()) {
            return; // cancelled
        }

        emit openOrMakeVaultRequested(dir);
    }

    void onRecentActivated_(QListWidgetItem* item)
    {
        // Disabled (missing) items don't activate, but re-stat anyway: the list
        // can be stale, and onOpenOrMakeVaultRequested_ requires the root to
        // exist. This is the same signal the picker's own buttons emit, so
        // every source converges on App's one slot
        auto root = Coco::Path(item->data(RootRole_).toString());
        if (!root.exists()) {
            return;
        }

        emit openOrMakeVaultRequested(root);
    }

    // Build the per-row menu on demand from the item's stashed flags. A
    // condition that gates an item greys it: rename, reveal, and Set as Common
    // Vault grey on a missing folder, and remove-from-list while the vault is
    // open.
    //
    // The Common Vault's row offers Unset Common Vault in place of Set as
    // Common Vault and remove-from-list: it can be removed once it's unset, on
    // the next right-click. Gating is enforced here AND upstream (App's guarded
    // slots, AppConfig refusing to forget the Common Vault): the UI shows
    // what's possible, and what shouldn't slip through is refused there
    void onRecentsContextMenu_(const QPoint& pos)
    {
        auto item = recentsList_->itemAt(pos);
        if (!item) {
            return;
        }

        // The empty-recents placeholder carries no path — no menu for it
        auto root_string = item->data(RootRole_).toString();
        if (root_string.isEmpty()) {
            return;
        }

        auto root = Coco::Path(root_string);
        auto missing = item->data(MissingRole_).toBool();
        auto open = item->data(OpenRole_).toBool();
        auto is_common = item->data(CommonRole_).toBool();

        QMenu menu(this);

        // Rename is a folder op, so there must be a folder to rename, and one
        // with a name: a drive's root has none, and Fernanda doesn't rename
        // drives. An open vault, or the Common Vault, follows its folder to
        // the new name (App::followVaults_)
        auto rename_action = menu.addAction(tr("Rename…"));
        rename_action->setEnabled(!missing && !root.nameQString().isEmpty());

        connect(rename_action, &QAction::triggered, this, [this, root] {
            onRenameVault_(root);
        });

        // Reveal is purely local — no registry, no App — and only meaningful
        // for a folder that's actually there
        auto reveal_action = menu.addAction(tr("Reveal in file explorer"));
        reveal_action->setEnabled(!missing);
        connect(reveal_action, &QAction::triggered, this, [root] {
            QDesktopServices::openUrl(QUrl::fromLocalFile(root.toQString()));
        });

        menu.addSeparator();

        if (is_common) {
            auto unset_action = menu.addAction(tr("Unset Common Vault"));
            connect(unset_action, &QAction::triggered, this, [this] {
                emit commonVaultUnsetRequested();
            });
        } else {
            auto set_action = menu.addAction(tr("Set as Common Vault"));
            set_action->setEnabled(!missing);
            connect(set_action, &QAction::triggered, this, [this, root] {
                emit commonVaultSetRequested(root);
            });

            // Remove-from-list drops the recents entry only (files untouched).
            // Disabled on an open vault — an on-screen vault shouldn't vanish
            // from the list under itself — but enabled on a missing one, the
            // case it's most for
            menu.addSeparator();

            auto remove_action = menu.addAction(tr("Remove from list"));
            remove_action->setEnabled(!open);
            connect(remove_action, &QAction::triggered, this, [this, root] {
                emit forgetVaultRequested(root);
            });
        }

        menu.exec(recentsList_->viewport()->mapToGlobal(pos));
    }

    // Gather a new name and have App rename the folder. The dialog checks the
    // name as it's typed, by the same rules as a new vault's (UserTextEntry),
    // and against the folders beside it; like those, the checks are advisory,
    // and the rename is the authority. On success the list refreshes with the
    // new name, through vaultsChanged; on failure the folder is unchanged, so
    // we just report and leave the list alone
    void onRenameVault_(const Coco::Path& oldRoot)
    {
        auto name = oldRoot.nameQString();

        RenameDialog
            dialog(this, tr("Rename vault"), oldRoot.parent(), name, name, {});

        if (dialog.exec() != QDialog::Accepted) {
            return;
        }

        if (!vaultRenamer_(oldRoot, oldRoot.parent() / dialog.newLeaf())) {
            QMessageBox::warning(
                this,
                tr("Rename vault"),
                tr("Couldn't rename the folder. It may be in use or "
                   "read-only."));
        }
    }
};

} // namespace Fernanda::Ui
