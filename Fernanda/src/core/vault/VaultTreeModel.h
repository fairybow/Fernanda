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
#include <optional>
#include <unordered_map>
#include <unordered_set>

#include <QAbstractItemModel>
#include <QCollator>
#include <QDir>
#include <QDirIterator>
#include <QFileSystemWatcher>
#include <QList>
#include <QModelIndex>
#include <QObject>
#include <QString>
#include <QVariant>

#include <Coco/Bool.h>
#include <Coco/Debug.h>
#include <Coco/Path.h>
#include <Coco/Time.h>

#include "core/files/FileTypes.h"
#include "core/files/Io.h"
#include "core/files/PathKey.h"
#include "core/vault/FolderOrders.h"
#include "core/vault/VaultDotDir.h"
#include "core/vault/VaultTreeNode.h"

namespace Fernanda {

using namespace Qt::StringLiterals;

// The vault's file tree: one per Vault, owned by it, shared by every view of
// that vault. Expansion and selection live in the views. QtCore only, so the
// Vault stays GUI-free.
//
// A folder is read the first time its children are asked for, and is "listed",
// and watched, from then on. Hidden and unsupported entries are left out.
// Folders come first, then names in natural, case-insensitive order, unless the
// user has arranged the folder (FolderOrders, which the model owns).
//
// The Vault's own disk operations update the model directly (the Vault-facing
// section below). Outside changes are re-listed as a diff against disk. See
// docs/Architecture.md, "The vault tree model"
class VaultTreeModel : public QAbstractItemModel
{
    Q_OBJECT

public:
    VaultTreeModel(const Coco::Path& root, QObject* parentVault)
        : QAbstractItemModel(parentVault)
        , root_(root)
        , orders_(PathKey::of(root))
    {
        setup_();
    }

    ~VaultTreeModel() override
    {
        TRACER;
        delete rootNode_;
    }

    using QObject::parent;

    [[nodiscard]] Coco::Path root() const noexcept { return root_; }

    // The absolute path of an entry. The invalid index is the vault root
    [[nodiscard]] Coco::Path pathOf(const QModelIndex& index) const
    {
        return absolutePathOf_(nodeOf_(index));
    }

    // Answered from the listing, not the disk — no stat. The invalid index
    // (the root) is a directory
    [[nodiscard]] bool isDir(const QModelIndex& index) const
    {
        return nodeOf_(index)->entry.isDir;
    }

    // The entry's own name, extension included — what a file's display text
    // leaves off. Answered from the listing. The invalid index (the root)
    // has an empty name
    [[nodiscard]] Coco::Path nameOf(const QModelIndex& index) const
    {
        return nodeOf_(index)->entry.name;
    }

    // The index of an entry by absolute path, listing any unlisted folder on
    // the way down. Invalid if the path is outside the vault, the root itself,
    // or not shown (missing on disk, hidden, or unsupported). Synchronous, so
    // expansion restore can expand straight through a saved chain
    [[nodiscard]] QModelIndex indexOf(const Coco::Path& absolute)
    {
        auto node = findNode_(absolute, Fetch_::Yes);
        if (!node || node == rootNode_) {
            return {};
        }

        return indexOfNode_(node);
    }

    // Whether a folder shows its entries in the user's own order. The invalid
    // index is the vault root. False for a file
    [[nodiscard]] bool hasOrder(const QModelIndex& index) const
    {
        return isDir(index) && orders_.isCustom(PathKey::of(pathOf(index)));
    }

    // Read the folders' orders from their file again, and show every listed
    // folder in its order. For when something outside Fernanda may have changed
    // the file: nothing watches it. A file that can't be opened just now leaves
    // the orders as they are (FolderOrders::read)
    void reloadOrders()
    {
        auto orders = orders_;
        canWriteOrders_ = orders.read(orderPath_());

        if (orders == orders_) {
            return;
        }

        orders_ = orders;
        arrangeSubtree_(rootNode_);
        emit ordersChanged();
    }

    // Put an entry right before another in the same folder, or last when before
    // is empty, or is no longer there. A folder sorted by name takes the order
    // it shows now, with this one change. The order becomes exactly what the
    // folder shows, so a name kept there for an entry that's gone is dropped.
    // Returns false, leaving the folder as it was, if the order couldn't be
    // saved, as when the file is damaged or locked
    bool place(const Coco::Path& entry, const Coco::Path& before)
    {
        auto folder = entry.parent();

        return changeOrderOf_(folder, [&] {
            QList<PathKey> keys{};
            auto entry_key = PathKey::of(entry);

            for (const auto& shown : shownEntries_(folder)) {
                auto key = shown.keyIn(folder);

                if (key != entry_key) {
                    keys << key;
                }
            }

            auto at = keys.indexOf(PathKey::of(before));
            keys.insert(at < 0 ? keys.size() : at, entry_key);
            orders_.set(PathKey::of(folder), keys);
            return true;
        });
    }

    // Sort a folder by name again, dropping its order. The folders inside it
    // keep theirs. A folder already sorted by name writes nothing. Returns as
    // place does
    bool sortByName(const Coco::Path& folder)
    {
        return changeOrderOf_(folder, [&] {
            return orders_.clear(PathKey::of(folder));
        });
    }

    // --- Vault-facing: around the Vault's own disk operations ---------------
    //
    // Each takes absolute paths. An entry the model hasn't listed has no row
    // and no watch, so there may be nothing to do for it, except in the
    // folders' orders, which follow every addition and relocation, listed or
    // not

    // Stop watching every listed folder at or under absolute, so no directory
    // handle of ours sits inside an entry about to be moved, renamed, or
    // trashed. A file holds none, so it's a no-op
    void releaseWatches(const Coco::Path& absolute)
    {
        if (auto node = findNode_(absolute, Fetch_::No)) {
            unwatchSubtree_(node);
        }
    }

    // Undo releaseWatches after a disk operation that failed and left the
    // entry where it was. What changed there meanwhile shows too
    // (rewatchAndRelistSubtree_)
    void restoreWatches(const Coco::Path& absolute)
    {
        if (auto node = findNode_(absolute, Fetch_::No)) {
            rewatchAndRelistSubtree_(node);
        }
    }

    // An entry was created on disk. Re-listing its folder inserts it in its
    // place and applies the hide rules — one listing of one folder
    void applyAddition(const Coco::Path& absolute)
    {
        changeOrders_([&] {
            auto key = PathKey::of(absolute);
            auto added = addShownExcept_(absolute.parent(), key);
            return orders_.applyAddition(key) || added;
        });

        auto parent = findNode_(absolute.parent(), Fetch_::No);
        if (parent && parent->listed) {
            relist_(parent);
        }
    }

    // An entry left disk (trashed). Its node and every listed folder beneath
    // it go; releaseWatches has already dropped their watches. Its place, and a
    // folder's order, are kept, for when it's put back
    void applyRemoval(const Coco::Path& absolute)
    {
        auto node = findNode_(absolute, Fetch_::No);
        if (!node || node == rootNode_) {
            return;
        }

        removeChild_(node->parent, rowOf_(node));
    }

    // An entry was renamed or moved on disk, after releaseWatches. The node
    // itself moves — same object, new name and parent — so every view keeps it
    // and its descendants expanded and selected: QTreeView holds both as
    // persistent indices, which follow a moved row. Then its listed folders
    // are watched again at their new paths, and re-listed
    // (rewatchAndRelistSubtree_).
    //
    // If the destination folder isn't listed, a partial listing can't take a
    // new row, so the node is removed instead; the destination lists fresh
    // when first expanded (and no view had it expanded, or it'd be listed). An
    // entry that wasn't listed at its old place just appears at its new one
    void applyRelocation(
        const Coco::Path& absoluteOld,
        const Coco::Path& absoluteNew)
    {
        auto root_key = PathKey::of(root_);
        auto old_key = PathKey::of(absoluteOld);
        auto new_key = PathKey::of(absoluteNew);

        if (old_key.isUnder(root_key) || new_key.isUnder(root_key)) {
            // A rename by letter case alone, where case is ignored, is to the
            // same key, so the entry's place is under it already
            auto except = old_key == new_key ? PathKey{} : new_key;

            changeOrders_([&] {
                auto added = addShownExcept_(absoluteNew.parent(), except);
                return orders_.applyRelocation(old_key, new_key) || added;
            });
        }

        auto node = findNode_(absoluteOld, Fetch_::No);
        auto new_parent = findNode_(absoluteNew.parent(), Fetch_::No);
        auto parent_listed = new_parent && new_parent->listed;

        if (!node || node == rootNode_) {
            if (parent_listed) {
                relist_(new_parent);
            }
            return;
        }

        // The disk refuses a taken name, so another row with the new name is
        // for an entry deleted outside Fernanda that the watcher hasn't
        // reported. A re-list matches rows by name, and would keep both
        if (parent_listed) {
            auto stale = childNamed_(new_parent, absoluteNew.name());

            if (stale && stale != node) {
                removeChild_(new_parent, rowOf_(stale));
            }
        }

        VaultTreeEntry entry{ absoluteNew.name(), node->entry.isDir };

        if (!parent_listed || !isShown_(entry)) {
            removeChild_(node->parent, rowOf_(node));
            return;
        }

        moveNode_(node, new_parent, entry);
        rewatchAndRelistSubtree_(node);
    }

    // The vault's folder is at root now, moved or spelled anew with everything
    // in it (Vault::moveRoot). The nodes stay, so every view keeps its
    // expansion and selection. Every path the model hands out is built from the
    // root, so they all take the new one. A watch is compared in the exact
    // string it was added with, so each listed folder is watched again under
    // the new root, and re-listed (rewatchAndRelistSubtree_)
    void moveRoot(const Coco::Path& root)
    {
        unwatchSubtree_(rootNode_);
        root_ = root;
        orders_.moveRoot(PathKey::of(root));
        rewatchAndRelistSubtree_(rootNode_);
    }

    // --- QAbstractItemModel ------------------------------------------------

    [[nodiscard]] QModelIndex
    index(int row, int column, const QModelIndex& parent) const override
    {
        if (!hasIndex(row, column, parent)) {
            return {};
        }

        return createIndex(row, column, nodeOf_(parent)->children.at(row));
    }

    [[nodiscard]] QModelIndex parent(const QModelIndex& child) const override
    {
        if (!child.isValid()) {
            return {};
        }

        return indexOfNode_(nodeOf_(child)->parent);
    }

    [[nodiscard]] int rowCount(const QModelIndex& parent) const override
    {
        if (parent.column() > 0) {
            return 0;
        }

        return static_cast<int>(nodeOf_(parent)->children.size());
    }

    [[nodiscard]] int columnCount(const QModelIndex&) const override
    {
        return 1;
    }

    // A file shows its stem: the extension is the badge's job
    // (VaultTreeItemDelegate). A folder shows its whole name, since
    // "Draft v1.0" has an "extension" too
    [[nodiscard]] QVariant
    data(const QModelIndex& index, int role) const override
    {
        if (!index.isValid() || role != Qt::DisplayRole) {
            return {};
        }

        const auto& entry = nodeOf_(index)->entry;
        return entry.isDir ? entry.name.toQString() : entry.name.stemQString();
    }

    // Nothing is editable (rename runs through the Vault) and nothing carries
    // model drag-and-drop (the tree starts its own QDrag)
    [[nodiscard]] Qt::ItemFlags flags(const QModelIndex& index) const override
    {
        if (!index.isValid()) {
            return Qt::NoItemFlags;
        }

        auto item_flags = Qt::ItemIsEnabled | Qt::ItemIsSelectable;
        if (!isDir(index)) {
            item_flags |= Qt::ItemNeverHasChildren;
        }

        return item_flags;
    }

    // An unlisted folder claims children so its expand arrow shows; once
    // listed, the arrow reflects what it holds (QFileSystemModel's behavior)
    [[nodiscard]] bool hasChildren(const QModelIndex& parent) const override
    {
        auto node = nodeOf_(parent);
        if (!node->entry.isDir) {
            return false;
        }

        return !node->listed || !node->children.isEmpty();
    }

    [[nodiscard]] bool canFetchMore(const QModelIndex& parent) const override
    {
        auto node = nodeOf_(parent);
        return node->entry.isDir && !node->listed;
    }

    void fetchMore(const QModelIndex& parent) override
    {
        if (canFetchMore(parent)) {
            list_(nodeOf_(parent));
        }
    }

signals:
    // Some folder's order changed, or a folder gained or lost one (hasOrder).
    // Any rows that moved were announced as rows are
    void ordersChanged();

    // The folders' orders were written to their file, at key
    void ordersWritten(const PathKey& key);

private:
    COCO_BOOL(Fetch_)

    static inline const QString ORDER_FILE_NAME_ = u"order.json"_s;

    Coco::Path root_;

    // The folders shown in an order of the user's own. None while their file
    // is damaged
    FolderOrders orders_;

    // Whether the file was read the last time it was asked for. Until it is,
    // it's never written over
    bool canWriteOrders_ = false;

    VaultTreeNode* rootNode_ = new VaultTreeNode({ {}, true }, nullptr);

    QFileSystemWatcher* watcher_ = new QFileSystemWatcher(this);

    // Folders reported changed, re-listed together one debounce later so a git
    // checkout or a sync burst is one pass, not N — the same coalescing, and
    // the same interval, as the BufferStore's buffer reconcile
    Coco::PathList pendingDirs_{};
    Coco::Time::Debouncer* reconcileTimer_ =
        Coco::Time::newDebouncer(this, &VaultTreeModel::reconcile_);
    int reconcileMs_ = 250;

    QCollator collator_{};

    void setup_()
    {
        collator_.setNumericMode(true);
        collator_.setCaseSensitivity(Qt::CaseInsensitive);

        connect(
            watcher_,
            &QFileSystemWatcher::directoryChanged,
            this,
            &VaultTreeModel::onDirectoryChanged_);

        reloadOrders();

        // The root is listed (and watched) up front. No view exists yet, so
        // the insert signals reach no one
        list_(rootNode_);
    }

    [[nodiscard]] Coco::Path orderPath_() const
    {
        return vaultDotDir(root_) / ORDER_FILE_NAME_;
    }

    // Make one change to the folders' orders, and write them. The file is read
    // first, so an order that arrived meanwhile, from a sync or from Git, isn't
    // written over. change makes it in orders_, and returns whether it changed
    // anything. While the file is damaged, or can't be opened, nothing is
    // changed or written, so what it holds isn't lost. Returns whether the file
    // has the orders as they now are
    template <typename ChangeT> bool changeOrders_(const ChangeT& change)
    {
        reloadOrders();

        if (!canWriteOrders_) {
            return false;
        }

        if (!change()) {
            return true;
        }

        emit ordersChanged();
        auto path = orderPath_();

        if (!ensureVaultDotDir(root_) ||
            !orders_.write(path, Io::CreateDirs::No)) {
            return false;
        }

        emit ordersWritten(PathKey::of(path));
        return true;
    }

    // Change one folder's order as the user asked, and show it. change is as in
    // changeOrders_. One that can't be saved is undone
    template <typename ChangeT>
    bool changeOrderOf_(const Coco::Path& folder, const ChangeT& change)
    {
        // Taken inside the change, once the file has been read again. Not set
        // when the change was refused, which leaves nothing to undo
        std::optional<FolderOrders> before{};

        auto saved = changeOrders_([&] {
            before = orders_;
            return change();
        });

        if (!saved && before) {
            orders_ = *before;
            emit ordersChanged();
        }

        if (auto node = findNode_(folder, Fetch_::No)) {
            arrangeSubtree_(node);
        }

        return saved;
    }

    // Add everything a folder shows to its order, if it has one
    // (FolderOrders::addShown), but the entry at except, if there is one: the
    // change being made gives that one its place
    bool addShownExcept_(const Coco::Path& folder, const PathKey& except)
    {
        auto folder_key = PathKey::of(folder);

        if (!orders_.isCustom(folder_key)) {
            return false;
        }

        auto shown = shownEntries_(folder);

        shown.removeIf([&](const VaultTreeEntry& entry) {
            return entry.keyIn(folder) == except;
        });

        return orders_.addShown(folder_key, shown);
    }

    // What a folder shows, or would, in order. A folder nothing has listed is
    // read from disk
    [[nodiscard]] QList<VaultTreeEntry> shownEntries_(const Coco::Path& folder)
    {
        auto node = findNode_(folder, Fetch_::No);

        if (node && node->listed) {
            return childEntries_(node);
        }

        return arranged_(folder, readEntries_(folder));
    }

    [[nodiscard]] static QList<VaultTreeEntry>
    childEntries_(const VaultTreeNode* dir)
    {
        QList<VaultTreeEntry> entries{};

        for (auto child : dir->children) {
            entries << child->entry;
        }

        return entries;
    }

    [[nodiscard]] VaultTreeNode* nodeOf_(const QModelIndex& index) const
    {
        if (!index.isValid()) {
            return rootNode_;
        }

        return static_cast<VaultTreeNode*>(index.internalPointer());
    }

    [[nodiscard]] int rowOf_(const VaultTreeNode* node) const
    {
        return static_cast<int>(node->parent->children.indexOf(node));
    }

    [[nodiscard]] QModelIndex indexOfNode_(VaultTreeNode* node) const
    {
        if (node == rootNode_) {
            return {};
        }

        return createIndex(rowOf_(node), 0, node);
    }

    [[nodiscard]] Coco::Path absolutePathOf_(const VaultTreeNode* node) const
    {
        if (node == rootNode_) {
            return root_;
        }

        return absolutePathOf_(node->parent) / node->entry.name;
    }

    [[nodiscard]] VaultTreeNode*
    childNamed_(const VaultTreeNode* dir, const Coco::Path& name) const
    {
        for (auto child : dir->children) {
            if (child->entry.name == name) {
                return child;
            }
        }

        return nullptr;
    }

    // Walk from the root to an absolute path, one component at a time. With
    // Fetch_::Yes an unlisted folder on the way is listed; with Fetch_::No the
    // walk stops there (the watcher only cares about what's already listed)
    [[nodiscard]] VaultTreeNode*
    findNode_(const Coco::Path& absolute, Fetch_ fetch)
    {
        if (!absolute.isAtOrUnder(root_)) {
            return nullptr;
        }

        auto node = rootNode_;

        // lexicallyRelative answers "." for the root itself
        for (const auto& part : absolute.lexicallyRelative(root_).toStd()) {
            if (part == ".") {
                continue;
            }

            if (!node->entry.isDir) {
                return nullptr;
            }

            if (!node->listed) {
                if (!fetch) {
                    return nullptr;
                }

                list_(node);
            }

            node = childNamed_(node, Coco::Path(part));
            if (!node) {
                return nullptr;
            }
        }

        return node;
    }

    [[nodiscard]] bool
    lessThan_(const VaultTreeEntry& a, const VaultTreeEntry& b) const
    {
        if (a.isDir != b.isDir) {
            return a.isDir;
        }

        auto a_name = a.name.toQString();
        auto b_name = b.name.toQString();
        auto order = collator_.compare(a_name, b_name);

        // Names the collator calls equal ("1" and "01") still need one order,
        // or a re-list could swap them each time
        return order != 0 ? order < 0 : a_name < b_name;
    }

    [[nodiscard]] QList<VaultTreeEntry>
    byName_(QList<VaultTreeEntry> entries) const
    {
        std::sort(
            entries.begin(),
            entries.end(),
            [this](const VaultTreeEntry& a, const VaultTreeEntry& b) {
                return lessThan_(a, b);
            });

        return entries;
    }

    // A folder's entries in the order it shows them
    [[nodiscard]] QList<VaultTreeEntry> arranged_(
        const Coco::Path& folder,
        const QList<VaultTreeEntry>& entries) const
    {
        return orders_.arranged(PathKey::of(folder), byName_(entries));
    }

    // Hidden entries and unsupported files never enter the model
    [[nodiscard]] static bool isShown_(const VaultTreeEntry& entry)
    {
        if (FileTypes::isHiddenName(entry.name.toQString())) {
            return false;
        }

        return entry.isDir || FileTypes::isSupported(entry.name);
    }

    // One folder's shown entries, unsorted. QDirIterator's file info comes from
    // the directory read itself, so isDir costs no extra stat. Entries with the
    // Windows hidden attribute are skipped (no QDir::Hidden), as
    // QFileSystemModel's default filter and Coco::walkFilePaths also do
    [[nodiscard]] QList<VaultTreeEntry>
    readEntries_(const Coco::Path& dir) const
    {
        QList<VaultTreeEntry> entries{};
        QDirIterator it(
            dir.toQString(),
            QDir::AllEntries | QDir::NoDotAndDotDot);

        while (it.hasNext()) {
            auto info = it.nextFileInfo();
            VaultTreeEntry entry{ Coco::Path(info.fileName()), info.isDir() };

            if (isShown_(entry)) {
                entries << entry;
            }
        }

        return entries;
    }

    // First listing of a folder: read, insert every row, start watching
    void list_(VaultTreeNode* dir)
    {
        auto absolute = absolutePathOf_(dir);
        auto entries = arranged_(absolute, readEntries_(absolute));

        if (!entries.isEmpty()) {
            beginInsertRows(
                indexOfNode_(dir),
                0,
                static_cast<int>(entries.size()) - 1);

            for (const auto& entry : entries) {
                dir->children << new VaultTreeNode(entry, dir);
            }

            endInsertRows();
        }

        dir->listed = true;

        if (!watcher_->addPath(absolute.toQString())) {
            WARN("Couldn't watch folder {}!", absolute);
        }
    }

    // Re-list a listed folder against disk: drop children that are gone (or
    // flipped between file and folder), insert the new ones, and put every row
    // in its place. Children that didn't change keep their nodes — and with
    // them every view's expansion and selection. Hashed lookups keep the
    // matching linear: every autosave in the folder lands here (QSaveFile's
    // temp-then-rename is a directory change), and a daily-notes folder can
    // hold thousands
    void relist_(VaultTreeNode* dir)
    {
        auto absolute = absolutePathOf_(dir);
        auto entries = arranged_(absolute, readEntries_(absolute));

        std::unordered_map<Coco::Path, bool> is_dir_on_disk{};
        for (const auto& entry : entries) {
            is_dir_on_disk.emplace(entry.name, entry.isDir);
        }

        for (auto row = dir->children.size() - 1; row >= 0; --row) {
            const auto& entry = dir->children.at(row)->entry;
            auto it = is_dir_on_disk.find(entry.name);

            if (it == is_dir_on_disk.end() || it->second != entry.isDir) {
                removeChild_(dir, static_cast<int>(row));
            }
        }

        std::unordered_set<Coco::Path> kept_names{};
        for (auto child : dir->children) {
            kept_names.insert(child->entry.name);
        }

        // Each new one goes to its own row in entries, which is its place
        // unless a kept one is out of order
        for (qsizetype row = 0; row < entries.size(); ++row) {
            if (!kept_names.contains(entries.at(row).name)) {
                insertChild_(dir, entries.at(row), static_cast<int>(row));
            }
        }

        // A kept one is out of order when the folder's order changed under it:
        // a file made over one just deleted outside, or a folder renamed while
        // the orders' file can't be opened
        arrangeRows_(dir, entries);
    }

    // Move dir's rows into the order of entries, which are the same ones. A row
    // already in its place costs one comparison, since every re-list comes here
    void arrangeRows_(VaultTreeNode* dir, const QList<VaultTreeEntry>& entries)
    {
        // Each row in turn takes the child that belongs there, moved up from
        // below
        for (qsizetype row = 0; row < entries.size(); ++row) {
            auto from = row;

            while (dir->children.at(from)->entry != entries.at(row)) {
                ++from;
            }

            if (from != row) {
                moveNodeTo_(
                    dir->children.at(from),
                    dir,
                    static_cast<int>(row),
                    entries.at(row));
            }
        }
    }

    // Put every listed folder at or under node in its order. Nothing is read
    // from disk
    void arrangeSubtree_(VaultTreeNode* node)
    {
        if (!node->listed) {
            return;
        }

        arrangeRows_(
            node,
            arranged_(absolutePathOf_(node), childEntries_(node)));

        for (auto child : node->children) {
            arrangeSubtree_(child);
        }
    }

    // Where entry goes among dir's children, not counting `except` (a node
    // about to move, which mustn't be compared against itself)
    [[nodiscard]] int rowFor_(
        const VaultTreeNode* dir,
        const VaultTreeEntry& entry,
        const VaultTreeNode* except) const
    {
        auto entries = childEntries_(dir);

        if (except->parent == dir) {
            entries.removeOne(except->entry);
        }

        entries << entry;

        return static_cast<int>(
            arranged_(absolutePathOf_(dir), entries).indexOf(entry));
    }

    void insertChild_(VaultTreeNode* dir, const VaultTreeEntry& entry, int row)
    {
        beginInsertRows(indexOfNode_(dir), row, row);
        dir->children.insert(row, new VaultTreeNode(entry, dir));
        endInsertRows();
    }

    // Give node a new entry (name), or the one it has, at a row of a new or the
    // same parent, counted without it. Qt's move signals want the destination
    // in before-the-move rows: within one parent, a node moving down lands one
    // past where it will end up, and a "move" to its own row is no move at all
    // (beginMoveRows refuses it), which only needs the rename
    void moveNodeTo_(
        VaultTreeNode* node,
        VaultTreeNode* newParent,
        int newRow,
        const VaultTreeEntry& entry)
    {
        auto old_parent = node->parent;
        auto old_row = rowOf_(node);
        auto same_parent = old_parent == newParent;

        if (same_parent && newRow == old_row) {
            node->entry = entry;
            return;
        }

        beginMoveRows(
            indexOfNode_(old_parent),
            old_row,
            old_row,
            indexOfNode_(newParent),
            same_parent && newRow > old_row ? newRow + 1 : newRow);

        old_parent->children.removeAt(old_row);
        node->entry = entry;
        node->parent = newParent;
        newParent->children.insert(newRow, node);

        endMoveRows();
    }

    // Give node a new entry (name) under a new or the same parent, at its
    // place there
    void moveNode_(
        VaultTreeNode* node,
        VaultTreeNode* newParent,
        const VaultTreeEntry& entry)
    {
        moveNodeTo_(node, newParent, rowFor_(newParent, entry, node), entry);

        auto index = indexOfNode_(node);
        emit dataChanged(index, index, { Qt::DisplayRole });
    }

    void removeChild_(VaultTreeNode* dir, int row)
    {
        auto child = dir->children.at(row);
        unwatchSubtree_(child);

        beginRemoveRows(indexOfNode_(dir), row, row);
        dir->children.removeAt(row);
        endRemoveRows();

        delete child;
    }

    // Compared in the exact string form the watch was added with
    [[nodiscard]] bool isWatched_(const VaultTreeNode* node) const
    {
        return watcher_->directories().contains(
            absolutePathOf_(node).toQString());
    }

    // Watch every listed folder at or under node again, and re-list each. For
    // folders whose watches were released (releaseWatches) or lost
    // (reconcile_): a change made just before, or while nothing watched, is
    // never reported, or is reported at a path the folder has left. Watched
    // first, so a change made during the re-list is reported. Files are never
    // listed, so they're skipped by the same test
    void rewatchAndRelistSubtree_(VaultTreeNode* node)
    {
        if (!node->listed) {
            return;
        }

        if (!isWatched_(node)) {
            auto absolute = absolutePathOf_(node);
            if (!watcher_->addPath(absolute.toQString())) {
                WARN("Couldn't watch folder {}!", absolute);
            }
        }

        relist_(node);

        for (auto child : node->children) {
            rewatchAndRelistSubtree_(child);
        }
    }

    // Every listed folder at or under node stops being watched. Files are
    // never listed, so they're skipped by the same test
    void unwatchSubtree_(const VaultTreeNode* node)
    {
        if (!node->listed) {
            return;
        }

        watcher_->removePath(absolutePathOf_(node).toQString());

        for (auto child : node->children) {
            unwatchSubtree_(child);
        }
    }

    void onDirectoryChanged_(const QString& path)
    {
        Coco::Path dir(path);
        if (!pendingDirs_.contains(dir)) {
            pendingDirs_ << dir;
        }

        reconcileTimer_->start(reconcileMs_);
    }

    // Re-list each changed folder that is still listed and still on disk.
    // Looked up fresh per folder, since an earlier re-list in this pass may
    // have removed it. A folder that's gone is skipped here — its parent,
    // always listed and so always watched, reports the removal.
    //
    // Qt drops a watch when its folder vanishes. A folder back on disk by now
    // (deleted and recreated inside one debounce) kept its node through its
    // parent's diff, but nothing watches it or its listed subfolders, and
    // their contents may be anything: each is re-watched and re-listed
    void reconcile_()
    {
        const auto dirs = pendingDirs_;
        pendingDirs_.clear();

        for (const auto& dir : dirs) {
            auto node = findNode_(dir, Fetch_::No);
            if (!node || !node->listed || !dir.isDir()) {
                continue;
            }

            if (!isWatched_(node)) {
                rewatchAndRelistSubtree_(node);
                continue;
            }

            relist_(node);
        }
    }
};

} // namespace Fernanda
