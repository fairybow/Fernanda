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

#include <QByteArray>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>
#include <QList>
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
// own, and that order. A plain value: it knows names, never what's on disk.
// Any folder not here is sorted by name.
//
// One rule does the work (arranged): entries listed for a folder come first,
// in the listed order, and the rest follow, by name. So a name whose file is
// gone does nothing, and keeps its place in case the file comes back, as when
// Git switches branches or a sync brings the order before the files.
//
// Entries are held as PathKeys, so names match as the platform's file systems
// match them, letter case ignored where they ignore it.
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

    // The orders in the file, or none when there's no file, or an empty one.
    // nullopt when the file is there but can't be read, or holds anything but
    // orders for this vault (Git's conflict marks, say). The caller must not
    // write over such a file, since what it held may still be recovered
    [[nodiscard]] static std::optional<FolderOrders>
    read(const Coco::Path& path, const PathKey& root)
    {
        if (!path.exists()) {
            return FolderOrders(root);
        }

        auto data = Io::tryRead(path);

        if (!data) {
            return std::nullopt;
        }

        auto orders = parsed_(*data, root);

        if (!orders) {
            WARN("The folder orders in {} are damaged!", path);
        }

        return orders;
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
        auto listed = entries_.constFind(folder);

        if (listed == entries_.cend()) {
            return entriesByName;
        }

        QHash<PathKey, qsizetype> positions{};

        for (const auto& entry : *listed) {
            positions.insert(entry, positions.size());
        }

        auto position_of = [&](const VaultTreeEntry& entry) {
            return positions.value(
                PathKey::of(folder.path() / entry.name),
                positions.size());
        };

        auto result = entriesByName;

        // Stable, so the entries not listed stay sorted by name
        std::stable_sort(
            result.begin(),
            result.end(),
            [&](const VaultTreeEntry& a, const VaultTreeEntry& b) {
                return position_of(a) < position_of(b);
            });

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

    // Follow a file or folder renamed or moved inside Fernanda. Renamed, it
    // keeps its place. Moved to another folder, it leaves its old one's order
    // and joins the new one's unlisted entries. A folder takes its own order,
    // and those of the folders inside it, along, or out of these when it
    // leaves the vault. Returns whether anything changed, and so whether there
    // is anything to save.
    //
    // For an entry inside the root. When the root itself moves, alone or in a
    // folder above it, use moveRoot
    bool applyRelocation(const PathKey& oldEntry, const PathKey& newEntry)
    {
        if (!oldEntry.isUnder(root_)) {
            return false;
        }

        // What's listed under the new name is left from an entry that's gone,
        // and isn't this one's. A change of letter case alone, where case is
        // ignored, has one key for both names, and nothing is left over
        auto changed = oldEntry != newEntry && forget_(newEntry);

        auto old_folder = PathKey::of(oldEntry.path().parent());
        auto new_folder = PathKey::of(newEntry.path().parent());

        if (auto it = entries_.find(old_folder); it != entries_.end()) {
            if (auto i = it->indexOf(oldEntry); i >= 0) {
                changed = true;

                if (old_folder == new_folder) {
                    it->replace(i, newEntry);
                } else {
                    removeAt_(it, i);
                }
            }
        }

        return rebase_(oldEntry, newEntry) || changed;
    }

    // The vault's folder is at root now, with everything in it. What's
    // written doesn't change, since it's relative to the root
    void moveRoot(const PathKey& root)
    {
        auto old_root = root_;
        root_ = root;
        rebase_(old_root, root);
    }

private:
    using Entries_ = QHash<PathKey, QList<PathKey>>;

    // The root's key in the JSON. No path relative to the root can be this
    static inline const QString ROOT_NAME_ = u"/"_s;

    PathKey root_;

    // By folder. No list is empty, and every folder is at or under the root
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
            const auto names = it.value().toArray();

            for (const auto& name : names) {
                auto entry = PathKey::of(folder.path() / name.toString());

                // Also refuses a value that isn't a string, which reads as an
                // empty name, and so as the folder itself
                if (!entry.isUnder(folder) ||
                    PathKey::of(entry.path().parent()) != folder) {
                    return std::nullopt;
                }

                entries << entry;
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

    // Drop an entry's place in its folder, and any orders at or under it
    bool forget_(const PathKey& entry)
    {
        auto changed = entries_.removeIf([&](Entries_::iterator it) {
            return it.key().isAtOrUnder(entry);
        }) > 0;

        auto folder = entries_.find(PathKey::of(entry.path().parent()));

        if (folder != entries_.end()) {
            if (auto i = folder->indexOf(entry); i >= 0) {
                removeAt_(folder, i);
                changed = true;
            }
        }

        return changed;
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
