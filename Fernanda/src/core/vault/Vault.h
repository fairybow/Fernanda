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

#include <type_traits>

#include <QByteArray>
#include <QCryptographicHash>
#include <QFile>
#include <QFileDevice>
#include <QJsonObject>
#include <QList>
#include <QMessageAuthenticationCode>
#include <QObject>
#include <QRegularExpression>
#include <QString>
#include <QStringList>
#include <QSysInfo>

#include <Coco/Debug.h>
#include <Coco/Path.h>
#include <Coco/Time.h>

#include "core/files/FileTypes.h"
#include "core/files/Io.h"
#include "core/files/JsonIo.h"
#include "core/files/PathKey.h"
#include "core/files/UniqueChildPath.h"
#include "core/spell/WordList.h"
#include "core/vault/BufferStore.h"
#include "core/vault/VaultArchiver.h"
#include "core/vault/VaultConfig.h"
#include "core/vault/VaultDotDir.h"
#include "core/vault/VaultTreeModel.h"
#include "core/writing/WritingHistory.h"

namespace Fernanda {

using namespace Qt::StringLiterals;

// The GUI-free model side of a vault: a root directory, the file tree every
// view of this vault shares, the vault's settings, dictionary, writing
// history, snapshots, and backups, and creating, renaming, moving, and trashing
// inside it. No GUI types. Owned by App; borrowed by a VaultWindow.
//
// Open files' buffers aren't the Vault's. They live in the BufferStore App
// lends every Vault, one per file however many vaults contain it, and each
// file operation here tells the store what it moved or removed, so a buffer
// follows its file whichever vault's window shows it.
//
// Files are named by PathKey: absolute, so a key means the same file whichever
// vault or window holds it. Paths relative to the root are only for showing
// and saving (the switcher's rows, workspace.json).
//
// See docs/Architecture.md, "Saving" and "Watching the filesystem".
class Vault : public QObject
{
    Q_OBJECT

public:
    // root is used as given. App resolves it through symlinks first, so one
    // folder is one Vault however it was reached. bufferStore is App's, and
    // outlives every Vault. snapshotsDir and backupsDir are where the vault's
    // snapshots and backups go, beside every other vault's (AppDirs::snapshots
    // and AppDirs::backups)
    Vault(
        const Coco::Path& root,
        BufferStore* bufferStore,
        const Coco::Path& snapshotsDir,
        const Coco::Path& backupsDir,
        QObject* parentApp)
        : QObject(parentApp)
        , rootKey_(PathKey::of(root))
        , root_(rootKey_.path())
        , bufferStore_(bufferStore)
        , archiver_(new VaultArchiver(
              rootKey_,
              bufferStore,
              snapshotsDir,
              backupsDir,
              this))
    {
        setup_();
    }

    ~Vault() override { TRACER; }

    [[nodiscard]] Coco::Path root() const noexcept { return root_; }

    // The root as a key, for asking whether a key is this vault's
    [[nodiscard]] PathKey rootKey() const { return rootKey_; }

    // The vault's file tree, shared by every tree view of this vault in every
    // window. Views borrow it; the Vault owns it
    [[nodiscard]] VaultTreeModel* treeModel() const noexcept
    {
        return treeModel_;
    }

    // Is this the root or something inside it? Every public function that
    // takes a key answers to this, or to its stricter form (inside, and not
    // the root itself). A key is normalized, so "<root>/a/../.." is a key
    // outside the root and refused here
    [[nodiscard]] bool contains(const PathKey& key) const
    {
        return key.isAtOrUnder(rootKey_);
    }

    // Every file this vault shows — the FileSwitcher's listing. Walked fresh on
    // each call: no index and no watcher, so the list is a snapshot of the
    // moment it's asked for. Agrees with the trees by construction — the same
    // two predicates VaultTreeModel lists by. A hidden folder (.fernanda/,
    // .git/) is pruned, never walked; a file must be neither hidden nor
    // unsupported. Unsorted
    [[nodiscard]] QList<PathKey> visibleFiles() const
    {
        auto absolutes =
            Coco::walkFilePaths(root_, [](const Coco::Path& subdir) {
                return !FileTypes::isHiddenName(subdir.nameQString());
            });

        QList<PathKey> result{};

        for (const auto& absolute : absolutes) {
            if (FileTypes::isHiddenName(absolute.nameQString())) {
                continue;
            }

            if (!FileTypes::isSupported(absolute)) {
                continue;
            }

            result << PathKey::of(absolute);
        }

        return result;
    }

    // Write a pending settings change now, rather than when its timer fires.
    // Every exit path calls this beside flushing the buffers, so a change made
    // a moment before a close or a quit isn't lost. A failure isn't reported —
    // a settings file is never worth refusing a close over, and Io logged it
    void saveConfigNow()
    {
        if (configSaveTimer_->isActive()) {
            saveConfig_();
        }
    }

    // Write pending writing history now, rather than when its timer fires.
    // Called beside saveConfigNow on every exit path, for the same reason
    void saveHistoryNow()
    {
        if (historySaveTimer_->isActive()) {
            saveHistory_();
        }
    }

    // Create a new empty file / new folder inside a directory (a vault folder,
    // or the vault root) and return its key (empty on failure). There are no
    // off-disk buffers, so the file exists on disk before any buffer opens it.
    // The caller gives the extension: the new-file type of the window asking
    // (VaultConfig::newFileExtension), whose vault this may not be
    PathKey createUntitledFile(const PathKey& dir, const QString& extension)
    {
        return createFile_(dir, UNTITLED_NAME_, extension, QString{});
    }

    // Create a plain-text file named stem, with .txt, inside a directory,
    // holding text as UTF-8, and return its key (empty on failure). For text
    // read out of another format (an import), which is plain text whatever
    // type new files are
    PathKey
    createTextFile(const PathKey& dir, const QString& stem, const QString& text)
    {
        return createFile_(dir, stem, u".txt"_s, text);
    }

    // Copy a file from anywhere, byte for byte, into a directory under its own
    // name, and return the copy's key (empty on failure). The extension is
    // kept as it is, letter case included. A taken name gets a number, and the
    // stem is made visible first (visibleStem_). Only a type Fernanda opens is
    // copied, so nothing lands in the vault that the trees would hide. A file
    // already in the vault is copied like any other, with its unsaved text.
    // The copy is writable, even when the source isn't
    PathKey copyFile(const PathKey& dir, const Coco::Path& source)
    {
        if (!contains(dir)) {
            WARN("Can't copy a file into {}: outside the vault!", dir.path());
            return {};
        }

        if (!FileTypes::isSupported(source)) {
            WARN("Can't copy {}: not a type Fernanda opens!", source);
            return {};
        }

        // The copy is read from disk, so an open buffer of the source is
        // written first, in whichever vault it's open. If that write fails,
        // the copy is refused rather than made from older text than the
        // window shows. A source no buffer holds has nothing to write
        if (!bufferStore_->flushAtOrUnder(PathKey::of(source))) {
            WARN("Copy refused — {} couldn't be saved first!", source);
            return {};
        }

        auto absolute = uniqueChildPath(
            dir.path(),
            visibleStem_(source.stemQString()),
            source.extQString());

        // QFile::copy makes no folders, so a folder deleted before the copy
        // stays deleted, and the copy fails
        if (!Coco::copy(source, absolute)) {
            WARN("Failed to copy {} to {}!", source, absolute);
            return {};
        }

        // QFile::copy copies permissions, and on Windows the read-only
        // attribute, so a copy of a locked file (from a disc, or marked
        // read-only) couldn't be saved over once edited. The copy is the
        // vault's own file, so it's made writable. A failure leaves the copy,
        // which did succeed, as it is
        auto absolute_string = absolute.toQString();

        if (!QFile::setPermissions(
                absolute_string,
                QFile::permissions(absolute_string) |
                    QFileDevice::WriteOwner)) {
            WARN("Failed to make the copy at {} writable!", absolute);
        }

        treeModel_->applyAddition(absolute);

        auto key = PathKey::of(absolute);
        emit fileWritten(key);
        return key;
    }

    PathKey createFolder(const PathKey& dir)
    {
        if (!contains(dir)) {
            WARN("Can't create a folder in {}: outside the vault!", dir.path());
            return {};
        }

        auto absolute = uniqueChildPath(dir.path(), UNTITLED_NAME_, QString{});

        if (!Coco::mkdir(absolute)) {
            WARN("Failed to create a new folder at {}!", absolute);
            return {};
        }

        treeModel_->applyAddition(absolute);
        return PathKey::of(absolute);
    }

    // Create an empty file at a full key, making any missing folders above it:
    // Go to File's create, where the user typed the folders
    // (createUntitledFile's folder must exist). The vault's own folder is never
    // recreated.
    //
    // Returns false, making nothing, for a key outside the vault, with a hidden
    // name below the root, not a text file, or already there. Also false if
    // the disk refuses (a part of the path is a file); folders made before
    // that stay, and the watcher finds them.
    //
    // The tree is told the highest entry made, so a new folder appears with
    // the file in it; the tree can't place a file whose folder has no row
    bool createFileAt(const PathKey& key)
    {
        if (!key.isUnder(rootKey_)) {
            WARN("Can't create {}: not a path inside the vault!", key.path());
            return false;
        }

        auto relative = key.relativeTo(rootKey_);

        for (auto part = relative; !part.isEmpty(); part = part.parent()) {
            if (FileTypes::isHiddenName(part.nameQString())) {
                WARN(
                    "Can't create {}: a name begins with a period!",
                    key.path());
                return false;
            }
        }

        auto absolute = key.path();

        if (FileTypes::typeOf(absolute) != FileTypes::Type::Text) {
            WARN("Can't create {}: not a text file!", absolute);
            return false;
        }

        if (!root_.isDir()) {
            WARN("Can't create {}: the vault folder is gone!", absolute);
            return false;
        }

        if (absolute.exists()) {
            WARN("Can't create {}: it already exists!", absolute);
            return false;
        }

        auto highest = absolute;

        for (auto folder = absolute.parent();
             PathKey::of(folder).isUnder(rootKey_) && !folder.exists();
             folder = folder.parent()) {
            highest = folder;
        }

        if (!Io::write(QByteArray{}, absolute, Io::CreateDirs::Yes)) {
            WARN("Failed to create a new file at {}!", absolute);
            return false;
        }

        treeModel_->applyAddition(highest);
        emit fileWritten(key);
        return true;
    }

    // Rename a file or folder in place — same parent, new leaf name. entry is
    // an existing entry in this vault; newLeaf is its new on-disk name (a
    // file's extension is already reattached by the caller — the tree hides
    // it). Returns the new key (empty on failure). A rename is a relocation
    // whose parent doesn't change, so it funnels through relocate_ (below)
    // exactly as a move does — the disk op, watcher suppression, and buffer
    // re-keying are shared. Declines cleanly on a locked entry, never corrupts.
    //
    // newLeaf must be one name. Anything with a separator, a "." or "..", or a
    // root would make this a move, and is refused
    PathKey rename(const PathKey& entry, const QString& newLeaf)
    {
        auto leaf = Coco::Path(newLeaf);

        if (leaf.isEmpty() || !leaf.isPlain() || leaf.name() != leaf) {
            WARN(
                "Can't rename {} to {}: not a single name!",
                entry.path(),
                leaf);
            return {};
        }

        return relocate_(entry, PathKey::of(entry.path().parent() / newLeaf));
    }

    // Move an entry of this vault into destDir (a tree folder, or the root for
    // a drop on empty space), keeping its name. It's a rename with a new parent
    // (relocate_), so open buffers at or under it are re-keyed. Returns the new
    // key, or an empty one on refusal (a name collision, a locked entry, an
    // invalid target); never corrupts.
    //
    // The guards below back up the tree's, which ignore these drops, so a race
    // or a non-tree caller can't force a bad move. relocate_ checks vault
    // scope. A drop into the entry's own parent is the tree's to filter; here
    // it would turn a harmless nothing into a spurious warning
    PathKey move(const PathKey& entry, const PathKey& destDir)
    {
        if (!destDir.path().isDir()) {
            WARN("Move target {} is not a directory!", destDir.path());
            return {};
        }

        // Nothing can move into itself or its own descendant. isAtOrUnder
        // compares whole names (no false prefix hit) and covers the
        // entry-onto-itself case in the same call. Only folders can fail this:
        // the destination is a directory, and a directory is never at or under
        // a file
        if (destDir.isAtOrUnder(entry)) {
            WARN("Can't move {} into itself or a descendant!", entry.path());
            return {};
        }

        return relocate_(
            entry,
            PathKey::of(destDir.path() / entry.path().name()));
    }

    // Put an entry of this vault right before another in the same folder, or
    // last when before is empty, giving the folder an order of its own if it
    // has none (VaultTreeModel::place). Nothing on disk moves. Returns false,
    // changing nothing, if the order couldn't be saved
    bool place(const PathKey& entry, const PathKey& before)
    {
        if (!entry.isUnder(rootKey_)) {
            WARN("Can't place {}: not inside the vault!", entry.path());
            return false;
        }

        return treeModel_->place(entry.path(), before.path());
    }

    // Sort a folder by name again, in place of its own order. Returns as place
    // does
    bool sortByName(const PathKey& folder)
    {
        if (!contains(folder)) {
            WARN("Can't sort {}: outside the vault!", folder.path());
            return false;
        }

        return treeModel_->sortByName(folder.path());
    }

    // Move a file or folder to the system trash. entry is an existing entry in
    // this vault — never the root. Every open buffer at or under it is
    // flushed first, so the trashed copy holds the latest text, then discarded
    // once the entry is gone: the same step the watcher's deletion branch
    // takes, so every view on those buffers, in every window, closes.
    //
    // Returns false with nothing changed on disk or in any buffer. One bool,
    // but each refusal logs its own reason, so the log says which it was: out
    // of scope, the root, already gone, a failed flush (the store names the
    // file), or the system trash refusing. There is no local-trash fallback
    bool moveToTrash(const PathKey& entry)
    {
        // Same authority relocate_ holds: an entry outside this vault isn't
        // this vault's to remove
        if (!contains(entry)) {
            WARN("Trash refused — {} is outside the vault!", entry.path());
            return false;
        }

        // The tree never offers the root, but this is the one place a future
        // caller has to be stopped from trashing the whole vault. Keys are
        // normalized, so every spelling of the root compares equal here
        if (entry == rootKey_) {
            WARN("Trash refused — {} is the vault root!", entry.path());
            return false;
        }

        auto absolute = entry.path();

        // Named here rather than left to read as the system trash refusing.
        // If it held open buffers, the watcher's deletion branch handles them
        if (!absolute.exists()) {
            WARN("Trash refused — {} no longer exists!", absolute);
            return false;
        }

        // Flush BEFORE unwatching (BufferStore::flushAtOrUnder says why). Any
        // failure refuses the whole delete before disk is touched — trashing a
        // file whose buffer never reached it would lose that text. Every
        // buffer under the entry is the store's, so a file open only in
        // another vault's window, where the vaults nest, is saved too
        if (!bufferStore_->flushAtOrUnder(entry)) {
            WARN("Trash refused — {} couldn't be saved first!", absolute);
            return false;
        }

        // Unwatch before the disk op, as relocate_ does: every watch inside
        // the entry, buffers' and trees' (BufferStore::unwatchAtOrUnder says
        // why). A flush's own watcher echo may still be queued; by the time
        // it's reconciled the buffer is gone from the store, so it's skipped
        bufferStore_->unwatchAtOrUnder(entry);

        if (!Coco::moveToTrash(absolute)) {
            bufferStore_->rewatchAtOrUnder(entry);

            WARN(
                "Trash refused — the system trash wouldn't take {}!",
                absolute);
            return false;
        }

        // No event-loop turn between the disk op and here, so no autosave tick
        // can write a buffer back into the gap and resurrect the entry
        auto discarded = bufferStore_->applyRemoval(entry);

        DEBUG(
            this,
            "Moved {} to the system trash ({} open buffer(s) discarded)",
            absolute,
            discarded);

        return true;
    }

    // The vault's folder is at root now: a rename or move inside Fernanda
    // took it, or a folder holding it, there. Only App calls this
    // (App::followVaults_). The folder is the same, with everything in it, so
    // the Vault carries on: its root, its tree and every path they hand out,
    // and where its settings and words are written, all take the new place,
    // and rootMoved is announced so the windows' own copies follow. A change
    // of letter case alone, where case is ignored, is a move to a new
    // spelling of the same place.
    //
    // An empty key is refused. The root the vault already has, spelled the
    // same, changes nothing and announces nothing
    void moveRoot(const PathKey& root)
    {
        if (root.isEmpty()) {
            WARN("Can't move vault {} to an empty path!", root_);
            return;
        }

        if (root.path() == root_) {
            return;
        }

        rootKey_ = root;
        root_ = rootKey_.path();
        treeModel_->moveRoot(root_);
        archiver_->setRoot(rootKey_);

        INFO(this, "Vault folder now at {}", root_);
        emit rootMoved();
    }

    // --- Per-vault settings --------------------------------------------------

    // The vault's config, loaded at construction. Read-only here: every change
    // goes through setConfig below, so each one is announced and saved and
    // none can slip past both
    [[nodiscard]] const VaultConfig& config() const noexcept { return config_; }

    // Change one setting: setter is the VaultConfig setter to call, value what
    // to give it. The one way a setting changes, so each change is announced
    // and saved. Only a real change (VaultConfig's setters report it) announces
    // configChanged and arms the save, so re-picking the current font writes
    // nothing.
    //
    // std::type_identity_t keeps value out of deduction: ValueT comes from the
    // setter alone, and value converts to it
    template <typename ValueT>
    void setConfig(
        bool (VaultConfig::*setter)(ValueT),
        std::type_identity_t<ValueT> value)
    {
        if ((config_.*setter)(value)) {
            onConfigChanged_();
        }
    }

    // --- Snapshots and backups -----------------------------------------------

    // The vault's snapshots and backups: when the last were made, whether one
    // is running, and backing up on request. Follows the vault's settings and
    // its moves on its own; the settings pages read and drive it directly
    [[nodiscard]] VaultArchiver* archiver() const noexcept { return archiver_; }

    // --- Spelling ------------------------------------------------------------

    // The vault's own dictionary: words to take as correctly spelled in this
    // vault, kept in .fernanda/dictionary.txt and committed with the vault.
    // Read at construction; a change made to the file by hand shows the next
    // time the vault opens, or at the next addToDictionary
    [[nodiscard]] const WordList& dictionary() const noexcept
    {
        return dictionary_;
    }

    // Words to take as correctly spelled until the vault closes. Never saved
    [[nodiscard]] const WordList& ignoredWords() const noexcept
    {
        return ignoredWords_;
    }

    // Add a word to the dictionary and its file. The file is read again first
    // and becomes the dictionary with the word added, so a word added or
    // removed by hand since the vault opened is kept as the file has it. A file
    // that is there but can't be read is not written over: the word is added
    // for this session only. Announces wordsChanged
    void addToDictionary(const QString& word)
    {
        auto path = dictionaryPath_();
        auto on_disk = WordList::read(path);

        if (!on_disk) {
            WARN("Couldn't read {}; adding the word for now only", path);

            if (dictionary_.insert(word)) {
                emit wordsChanged();
            }

            return;
        }

        if (on_disk->insert(word) && ensureVaultDotDir(root_) &&
            on_disk->write(path)) {
            emit fileWritten(PathKey::of(path));
        }

        if (*on_disk != dictionary_) {
            dictionary_ = *on_disk;
            emit wordsChanged();
        }
    }

    void ignoreWord(const QString& word)
    {
        if (ignoredWords_.insert(word)) {
            emit wordsChanged();
        }
    }

    // --- Writing history -----------------------------------------------------

    // Words written and time spent writing in this vault, per day, from every
    // machine that has written here. Read at construction: this machine's
    // file and every other machine's, from .fernanda/history/
    [[nodiscard]] const WritingHistory& history() const noexcept
    {
        return history_;
    }

    // Record an edit made in this vault's window that changed the word count
    // by wordDelta, now. An edit that changed no count is still recorded, as
    // time spent writing. A change to the history is announced at once
    // (historyChanged), and saved a while after the first unsaved edit, and by
    // saveHistoryNow, rather than after each one. Nothing is recorded when the
    // system gives no machine ID to name this machine's file by, or when that
    // file is there but couldn't be read
    void recordEdit(int wordDelta)
    {
        if (historyFileName_.isEmpty()) {
            return;
        }

        if (!history_.recordEdit(Coco::Time::epoch(), wordDelta)) {
            return;
        }

        emit historyChanged();

        if (!historySaveTimer_->isActive()) {
            historySaveTimer_->start(historySaveMs_);
        }
    }

signals:
    // The config changed in memory. Every view this vault's windows host
    // re-applies from config() — VaultWindow::makeView_ connects each one — and
    // so does each window's status bar (BaseWindow::applyConfig). Fires before
    // the (debounced) save, so the change shows at once
    void configChanged();

    // The dictionary or the ignored words changed. Each text view this vault's
    // windows host takes the words again — VaultWindow::makeView_ connects
    // each one — and so does every text view of every vault when the changed
    // vault is the Common Vault
    void wordsChanged();

    // The writing history changed (recordEdit), for a WritingHistoryDialog
    // showing it
    void historyChanged();

    // root() and rootKey() have moved, or are spelled anew (moveRoot), for
    // anything that keeps its own copy of the root
    void rootMoved();

    // The vault wrote a file of its own at key: its settings (key is the
    // .fernanda folder, since both settings files are written together), its
    // dictionary, its writing history, its folders' orders, or a new file.
    // Buffers are written by the store, which announces them itself
    // (BufferStore::fileWritten). A new folder isn't announced, since Git
    // doesn't see an empty one
    void fileWritten(const PathKey& key);

private:
    PathKey rootKey_;
    Coco::Path root_; // rootKey_'s path, declared after it to be made from it
    BufferStore* bufferStore_;
    VaultArchiver* archiver_; // Made from rootKey_, so declared after it

    // Per-vault settings, read at construction and saved a beat after the last
    // change: a dragged size slider changes it many times a second, and one
    // write per settle is enough. A pending save is also forced by
    // saveConfigNow, which every exit path calls
    VaultConfig config_{};
    Coco::Time::Debouncer* configSaveTimer_ =
        Coco::Time::newDebouncer(this, &Vault::saveConfig_);
    int configSaveMs_ = 500;

    // The name a new file or folder takes when it's given none. Deliberately
    // not translated: this is on-disk identity, and the user renames it from
    // the tree
    static inline const QString UNTITLED_NAME_ = u"Untitled"_s;

    static inline const QString DICTIONARY_FILE_NAME_ = u"dictionary.txt"_s;

    WordList dictionary_{};
    WordList ignoredWords_{};

    // Each machine keeps its own history file in .fernanda/history/, so two
    // machines syncing the vault never write the same file. This machine's
    // file is named by machineHistoryFileName_; empty when it has no name, or
    // when its file is there but can't be read, either of which turns history
    // off. Saved at most once per historySaveMs_ while writing: the timer
    // starts at the first unsaved edit and isn't restarted by later ones, so
    // steady typing still saves
    static inline const QString HISTORY_DIR_NAME_ = u"history"_s;

    // Fernanda's own ID, hashed under each machine's ID to name its history
    // file (machineHistoryFileName_). Changing it renames every machine's
    // file, so each machine's history would be counted twice: once under the
    // old name, as another machine's
    static constexpr auto HISTORY_APP_ID_ = "Fernanda writing history";

    // How many hex digits of the hash a history file's name keeps
    static constexpr qsizetype HISTORY_NAME_DIGITS_ = 16;

    WritingHistory history_{};
    QString historyFileName_{};
    Coco::Time::Delayer* historySaveTimer_ =
        Coco::Time::newDelayer(this, &Vault::saveHistory_);
    int historySaveMs_ = 30 * 1000;

    // Lists and watches the folders the tree views have opened. The store's
    // watcher tracks the files it holds buffers for; this one the folders the
    // trees show
    VaultTreeModel* treeModel_ = new VaultTreeModel(root_, this);

    void setup_()
    {
        ensureVaultDotDir(root_);
        config_.load(root_);
        dictionary_ = WordList::read(dictionaryPath_()).value_or(WordList{});
        loadHistory_();
        archiver_->apply(config_);

        // So the store can let go of this tree's folder watches around any
        // vault's disk operation, where the vaults nest
        bufferStore_->addTree(treeModel_);

        connect(
            treeModel_,
            &VaultTreeModel::ordersWritten,
            this,
            &Vault::fileWritten);

        // A switch, pull, or discard may have rewritten the folders' orders
        connect(
            bufferStore_,
            &BufferStore::holdReleased,
            treeModel_,
            &VaultTreeModel::reloadOrders);
    }

    [[nodiscard]] Coco::Path dictionaryPath_() const
    {
        return vaultDotDir(root_) / DICTIONARY_FILE_NAME_;
    }

    [[nodiscard]] Coco::Path historyDir_() const
    {
        return vaultDotDir(root_) / HISTORY_DIR_NAME_;
    }

    // This machine's history file name: an HMAC-SHA256 of Fernanda's own ID
    // (HISTORY_APP_ID_), keyed by the system's machine ID, shortened. This is
    // how systemd derives an ID for one application from the machine's
    // (sd_id128_get_machine_app_specific). The same machine always gets the
    // same name, and the machine ID itself is never written: a vault may be
    // shared or published, and systemd asks that the ID never be exposed.
    // Empty when the system gives no ID
    [[nodiscard]] static QString machineHistoryFileName_()
    {
        auto machine_id = QSysInfo::machineUniqueId();

        if (machine_id.isEmpty()) {
            return {};
        }

        auto hash = QMessageAuthenticationCode::hash(
            QByteArray(HISTORY_APP_ID_),
            machine_id,
            QCryptographicHash::Sha256);

        return QString::fromLatin1(hash.toHex().left(HISTORY_NAME_DIGITS_)) +
               u".json"_s;
    }

    // Whether a file in the history folder is named as machineHistoryFileName_
    // names one: the hex digits of a hash, then ".json"
    [[nodiscard]] static bool isMachineHistoryFileName_(const QString& name)
    {
        static const QRegularExpression pattern(
            u"^[0-9a-f]{%1}\\.json$"_s.arg(HISTORY_NAME_DIGITS_));

        return pattern.match(name).hasMatch();
    }

    // This machine's file becomes the history's own days, and every other
    // machine's file in the folder is read in beside them. A missing folder or
    // file reads as no history.
    //
    // A file of this machine's that is there but reads as nothing is damaged
    // (a merge conflict, say): Fernanda never writes an empty one. History is
    // turned off rather than writing over it, so the file is left as it was,
    // for the user to mend.
    //
    // Only files named as Fernanda names them are other machines'. A sync
    // tool's copy of a file, named after it ("... (conflicted copy).json"),
    // would otherwise count that machine's writing twice
    void loadHistory_()
    {
        auto own_name = machineHistoryFileName_();

        if (own_name.isEmpty()) {
            WARN("The system gives no machine ID; writing history is off!");
            return;
        }

        auto dir = historyDir_();
        auto own_path = dir / own_name;
        auto own = JsonIo::tryRead(own_path);

        if (own.object.isEmpty() && own.status != JsonIo::Status::Missing) {
            WARN("Couldn't read {}; writing history is off!", own_path);
        } else {
            historyFileName_ = own_name;
            history_ = WritingHistory::fromJson(own.object);
        }

        QList<QJsonObject> others{};
        auto files = Coco::filePaths(dir, QStringList{ u"*.json"_s });

        for (const auto& path : files) {
            auto name = path.nameQString();

            if (name != own_name && isMachineHistoryFileName_(name)) {
                others << JsonIo::read(path);
            }
        }

        history_.setOtherMachines(others);
    }

    // The timed history write, also forced by saveHistoryNow. Only this
    // machine's file is written. Nothing is written once the vault's folder is
    // gone (ensureVaultDotDir), so a save can't recreate it
    void saveHistory_()
    {
        historySaveTimer_->stop();

        if (!ensureVaultDotDir(root_)) {
            return;
        }

        auto path = historyDir_() / historyFileName_;

        if (JsonIo::write(history_.toJson(), path, Io::CreateDirs::Yes)) {
            emit fileWritten(PathKey::of(path));
        }
    }

    // Create a file named stem with an extension inside a directory, holding
    // text as UTF-8, and return its key (empty on failure). A taken name gets
    // a number, and the stem is made visible first (visibleStem_)
    PathKey createFile_(
        const PathKey& dir,
        const QString& stem,
        const QString& extension,
        const QString& text)
    {
        if (!contains(dir)) {
            WARN("Can't create a file in {}: outside the vault!", dir.path());
            return {};
        }

        auto absolute =
            uniqueChildPath(dir.path(), visibleStem_(stem), extension);

        // CreateDirs::No: a folder deleted before the create (between a
        // right-click and the click, or while an import ran) stays deleted,
        // and the create fails
        if (!Io::write(text.toUtf8(), absolute, Io::CreateDirs::No)) {
            WARN("Failed to create a new file at {}!", absolute);
            return {};
        }

        treeModel_->applyAddition(absolute);

        auto key = PathKey::of(absolute);
        emit fileWritten(key);
        return key;
    }

    // A stem as a new file takes it: any periods it begins with are dropped,
    // so the file isn't hidden, and a stem left empty becomes UNTITLED_NAME_
    [[nodiscard]] static QString visibleStem_(const QString& stem)
    {
        auto base = stem;

        while (base.startsWith(u'.')) {
            base.remove(0, 1);
        }

        if (base.trimmed().isEmpty()) {
            return UNTITLED_NAME_;
        }

        return base;
    }

    // The shared core of rename (in-place) and move (new parent): both relocate
    // an entry from oldKey to newKey, and everything past the target path is
    // identical. The store's watches on every buffer AT or UNDER the old path
    // are dropped BEFORE the disk op, or the disappearance of `old` reports as
    // an external deletion and closes its views. They're restored on a failed
    // disk op, where nothing else changes, and re-armed under the new path by
    // the re-key. Returns the new key (empty on failure)
    PathKey relocate_(const PathKey& oldKey, const PathKey& newKey)
    {
        // Both ends must be inside this vault, or a buffer would be keyed, and
        // workspace.json would save a path, outside it. The tree already
        // refuses these, but this is the authoritative refusal the callers are
        // entitled to assume
        if (!contains(oldKey) || !contains(newKey)) {
            WARN(
                "Relocation of {} to {} leaves the vault!",
                oldKey.path(),
                newKey.path());
            return {};
        }

        auto old_path = oldKey.path();
        auto new_path = newKey.path();

        // A file deleted outside Fernanda a moment ago may still have a buffer
        // at the new place. Its unsaved text is copied before it makes way
        if (!bufferStore_->discardGoneAtOrUnder(newKey)) {
            WARN(
                "Relocation to {} refused — unsaved text there can't be "
                "copied!",
                newKey.path());
            return {};
        }

        // Every watch inside the entry goes first, the buffers' and every
        // vault tree's, this one's included (BufferStore::unwatchAtOrUnder
        // says why)
        bufferStore_->unwatchAtOrUnder(oldKey);

        if (!Io::rename(old_path, new_path)) {
            bufferStore_->rewatchAtOrUnder(oldKey);

            WARN("Failed to relocate {} to {}!", old_path, new_path);
            return {};
        }

        // Every vault's tree, this one's included, then the buffers
        bufferStore_->applyRelocation(oldKey, newKey);

        DEBUG(this, "Relocated {} -> {}", old_path, new_path);
        return newKey;
    }

    // A setter changed the config: show it now, write it a beat later.
    // Restarting the timer on each change coalesces a slider drag into one
    // write once it settles
    void onConfigChanged_()
    {
        archiver_->apply(config_);
        emit configChanged();
        configSaveTimer_->start(configSaveMs_);
    }

    // The debounced settings write, also forced by saveConfigNow. Stops the
    // timer so a forced write doesn't repeat when the timer would have fired
    void saveConfig_()
    {
        configSaveTimer_->stop();

        if (config_.save(root_)) {
            emit fileWritten(PathKey::of(vaultDotDir(root_)));
        }
    }
};

} // namespace Fernanda
