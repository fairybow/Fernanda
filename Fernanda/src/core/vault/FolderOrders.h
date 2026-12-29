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
#include <utility>

#include <QByteArray>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>
#include <QList>
#include <QSet>
#include <QString>
#include <QtTypes>

#include <Coco/Debug.h>
#include <Coco/Path.h>

#include "core/files/Io.h"
#include "core/files/JsonIo.h"
#include "core/files/PathKey.h"
#include "core/vault/VaultTreeNode.h"

namespace Fernanda {

using namespace Qt::StringLiterals;

// The folders of a vault whose entries the user has put in an order of their
// own, and that order. It knows names, never what's on disk.
//
// Names in a folder's order come first, and the rest follow, by name
// (arranged). A name whose file is gone keeps its place, in case the file comes
// back, as when Git switches branches.
//
// VaultTreeModel fills an order in: it starts with everything the folder shows,
// not only the entry dragged, and later changes add what has appeared since
// (addShown). Until then, an entry made outside Fernanda goes by name.
//
// In JSON, each folder's path from the vault's root ("/" for the root itself)
// holds the names in it, in order
class FolderOrders
{
public:
    explicit FolderOrders(const PathKey& root)
        : root_(root)
    {
    }

    // Take the orders in the file in place of these: none when there's no file,
    // or an empty one. Returns false when the file is there but its orders
    // couldn't be had, and the caller must not write over it:
    //
    //   - It can't be opened, as when another program has it locked. What it
    //     holds may be fine, so these orders stay as they are.
    //   - It holds anything but orders for this vault (Git's conflict marks,
    //     say). These become none
    [[nodiscard]] bool read(const Coco::Path& path)
    {
        if (!path.exists()) {
            entries_.clear();
            return true;
        }

        auto data = Io::tryRead(path);

        if (!data) {
            return false;
        }

        auto orders = parsed_(*data, root_);

        if (!orders) {
            WARN("The folder orders in {} are damaged!", path);
            entries_.clear();
            return false;
        }

        entries_ = orders->entries_;
        return true;
    }

    bool write(const Coco::Path& path, Io::CreateDirs createDirs) const
    {
        QJsonObject json{};

        for (auto it = entries_.cbegin(); it != entries_.cend(); ++it) {
            QJsonArray names{};

            for (const auto& entry : it.value()) {
                names << entry.path().nameQString();
            }

            auto folder = it.key().relativeTo(root_).prettyQString();
            json[folder.isEmpty() ? ROOT_NAME_ : folder] = names;
        }

        return JsonIo::write(json, path, createDirs);
    }

    [[nodiscard]] bool isCustom(const PathKey& folder) const
    {
        return entries_.contains(folder);
    }

    // The entries of a folder, given sorted by name, in the order to show
    // them in
    [[nodiscard]] QList<VaultTreeEntry> arranged(
        const PathKey& folder,
        const QList<VaultTreeEntry>& entriesByName) const
    {
        auto order = entries_.constFind(folder);

        if (order == entries_.cend()) {
            return entriesByName;
        }

        QHash<PathKey, qsizetype> positions{};

        for (const auto& entry : *order) {
            positions.insert(entry, positions.size());
        }

        // Each entry's position is looked up once, not at every comparison,
        // since making a key isn't free
        QList<std::pair<qsizetype, VaultTreeEntry>> positioned{};

        for (const auto& entry : entriesByName) {
            auto key = PathKey::of(folder.path() / entry.name);
            positioned.emplaceBack(
                positions.value(key, positions.size()),
                entry);
        }

        // Stable, so the entries not in the order stay sorted by name
        std::stable_sort(
            positioned.begin(),
            positioned.end(),
            [](const auto& a, const auto& b) { return a.first < b.first; });

        QList<VaultTreeEntry> result{};

        for (const auto& [position, entry] : positioned) {
            result << entry;
        }

        return result;
    }

    // Give a folder this order, in place of any it had. Every entry is
    // directly inside the folder. An empty order is no order
    void set(const PathKey& folder, const QList<PathKey>& entries)
    {
        if (entries.isEmpty()) {
            entries_.remove(folder);
            return;
        }

        entries_.insert(folder, entries);
    }

    // Sort a folder by name again. The folders inside it keep their orders
    void clear(const PathKey& folder) { entries_.remove(folder); }

    // Add whatever a folder shows that isn't in its order yet, after what is,
    // as it's shown. Entries not in the order go by name among themselves, so
    // one would change places when renamed, and an entry newly added to the
    // order would pass it. Called before a change that adds to a folder's
    // entries, or renames one. Does nothing for a folder without an order.
    // Returns whether anything changed, and so whether there is anything to
    // save
    bool addShown(const PathKey& folder, const QList<VaultTreeEntry>& shown)
    {
        auto it = entries_.find(folder);

        if (it == entries_.end()) {
            return false;
        }

        QSet<PathKey> in_order(it->cbegin(), it->cend());
        auto changed = false;

        for (const auto& entry : shown) {
            auto key = PathKey::of(folder.path() / entry.name);

            if (!in_order.contains(key)) {
                it->append(key);
                changed = true;
            }
        }

        return changed;
    }

    // A file or folder was made inside Fernanda. In a folder with an order it
    // goes last. It's a new entry, so a place or an order left under its name
    // by one that's gone isn't taken up. Returns whether anything changed
    bool applyAddition(const PathKey& entry)
    {
        auto changed = removeOrdersAtOrUnder_(entry);
        return append_(entry) || changed;
    }

    // Follow a file or folder renamed or moved inside Fernanda. Renamed, it
    // keeps its place. Moved to another folder, it leaves its old one's order
    // and goes last in the new one's, if that has one. A folder's own order,
    // and those inside it, go with it, or are dropped when it leaves the vault.
    // As for a new entry, what's left under the new name isn't taken up.
    // Returns whether anything changed.
    //
    // Either end can be outside the root, since vaults nest. When the root
    // itself moves, use moveRoot
    bool applyRelocation(const PathKey& oldEntry, const PathKey& newEntry)
    {
        // A change of letter case alone, where case is ignored, has one key
        // for both names, so nothing under the new one is left over
        auto changed = oldEntry != newEntry && removeOrdersAtOrUnder_(newEntry);

        auto old_folder = PathKey::of(oldEntry.path().parent());
        auto same_folder = old_folder == PathKey::of(newEntry.path().parent());

        if (auto it = entries_.find(old_folder); it != entries_.end()) {
            if (auto i = it->indexOf(oldEntry); i >= 0) {
                changed = true;

                if (same_folder) {
                    if (oldEntry != newEntry) {
                        it->removeAll(newEntry);
                    }

                    it->replace(it->indexOf(oldEntry), newEntry);
                } else {
                    removeAt_(it, i);
                }
            }
        }

        changed = rebase_(oldEntry, newEntry) || changed;
        return (!same_folder && append_(newEntry)) || changed;
    }

    // The vault's folder is at root now, with everything in it. What's
    // written doesn't change, since it's relative to the root
    void moveRoot(const PathKey& root)
    {
        auto old_root = root_;
        root_ = root;
        rebase_(old_root, root);
    }

    // Names are compared as PathKeys are, so where letter case is ignored, two
    // spellings of one name are equal
    bool operator==(const FolderOrders& other) const = default;

private:
    using Entries_ = QHash<PathKey, QList<PathKey>>;

    // The root's key in the JSON. No path relative to the root can be this
    static inline const QString ROOT_NAME_ = u"/"_s;

    PathKey root_;

    // By folder. No list is empty or has an entry twice, and every folder is at
    // or under the root. PathKeys, so names match as the platform's file
    // systems match them, letter case ignored where they ignore it
    Entries_ entries_{};

    [[nodiscard]] static std::optional<FolderOrders>
    parsed_(const QByteArray& data, const PathKey& root)
    {
        FolderOrders orders(root);

        if (data.isEmpty()) {
            return orders;
        }

        QJsonParseError error{};
        auto document = QJsonDocument::fromJson(data, &error);

        if (error.error != QJsonParseError::NoError || !document.isObject()) {
            return std::nullopt;
        }

        const auto json = document.object();

        for (auto it = json.constBegin(); it != json.constEnd(); ++it) {
            auto folder = it.key() == ROOT_NAME_
                              ? root
                              : PathKey::of(root.path() / it.key());

            if (!folder.isAtOrUnder(root) || !it.value().isArray()) {
                return std::nullopt;
            }

            QList<PathKey> entries{};
            QSet<PathKey> seen{};
            const auto names = it.value().toArray();

            for (const auto& name : names) {
                auto entry = PathKey::of(folder.path() / name.toString());

                // Also refuses a value that isn't a string, which reads as an
                // empty name, and so as the folder itself
                if (!entry.isUnder(folder) ||
                    PathKey::of(entry.path().parent()) != folder) {
                    return std::nullopt;
                }

                // A merge can leave a name in two places. The first counts,
                // since everything here relies on an entry having one
                if (!seen.contains(entry)) {
                    seen.insert(entry);
                    entries << entry;
                }
            }

            orders.set(folder, entries);
        }

        return orders;
    }

    // Take one entry out of a folder's order, and the order with it when that
    // was the last
    void removeAt_(Entries_::iterator folder, qsizetype index)
    {
        folder->removeAt(index);

        if (folder->isEmpty()) {
            entries_.erase(folder);
        }
    }

    // Put an entry last in its folder's order, if it has one, in place of
    // anything there under its name
    bool append_(const PathKey& entry)
    {
        auto folder = entries_.find(PathKey::of(entry.path().parent()));

        if (folder == entries_.end()) {
            return false;
        }

        folder->removeAll(entry);
        folder->append(entry);
        return true;
    }

    // Drop the order of a folder, and those of the folders inside it
    bool removeOrdersAtOrUnder_(const PathKey& entry)
    {
        return entries_.removeIf([&](Entries_::iterator it) {
            return it.key().isAtOrUnder(entry);
        }) > 0;
    }

    // Move the orders at or under oldBase to newBase, dropping any that end up
    // outside the root
    bool rebase_(const PathKey& oldBase, const PathKey& newBase)
    {
        auto changed = false;
        Entries_ rebased{};

        for (auto it = entries_.cbegin(); it != entries_.cend(); ++it) {
            if (!it.key().isAtOrUnder(oldBase)) {
                rebased.insert(it.key(), it.value());
                continue;
            }

            changed = true;
            auto folder = it.key().rebased(oldBase, newBase);

            if (!folder.isAtOrUnder(root_)) {
                continue;
            }

            QList<PathKey> entries{};

            for (const auto& entry : it.value()) {
                entries << entry.rebased(oldBase, newBase);
            }

            rebased.insert(folder, entries);
        }

        entries_ = rebased;
        return changed;
    }
};

} // namespace Fernanda
