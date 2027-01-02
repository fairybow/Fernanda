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

#include <QByteArray>
#include <QFileSystemWatcher>
#include <QHash>
#include <QList>
#include <QObject>
#include <QSet>
#include <QString>
#include <QtTypes>

#include <Coco/Debug.h>
#include <Coco/Path.h>
#include <Coco/Time.h>

#include "core/CoreConstants.h"
#include "core/files/FileTypes.h"
#include "core/files/Io.h"
#include "core/files/PathKey.h"
#include "core/files/UniqueChildPath.h"
#include "core/vault/Recovery.h"
#include "core/vault/Rescue.h"
#include "core/vault/VaultName.h"
#include "core/vault/VaultTreeModel.h"
#include "models/AbstractFileModel.h"
#include "models/ImageFileModel.h"
#include "models/PdfFileModel.h"
#include "models/text/TextFileModel.h"

namespace Fernanda {

using namespace Qt::StringLiterals;

// Every open file's buffer, one per file however many vaults and windows show
// it: a map of buffers keyed by PathKey, a watcher over their files, and the
// autosave that writes them. GUI-free. App owns the one store and lends it to
// every Vault and VaultWindow.
//
// The map also keeps the most recently closed text files' buffers, so a file
// reopened after its last tab closed (or was replaced) has its undo history
// back. Kept buffers are saved and watched like open ones, and follow renames,
// moves, and outside changes the same way.
//
// Which files a window may open is the window's to decide
// (VaultWindow::vaultOf_); the store holds whatever it's asked to. A Vault's
// rename, move, and trash tell the store what moved or went, so every buffer
// at or under an entry follows it, whichever vault's window shows it. Around
// those disk operations the store also lets go of every vault tree's folder
// watches inside the entry, since vaults can nest and another vault's tree
// may hold one (unwatchAtOrUnder says why that matters).
//
// The store owns all buffer IO. Models are pure buffers: the store reads bytes
// and hands them to setData() on open, and reads data() back to write. One
// place writes, so one place suppresses the watcher's self-write.
//
// Unsaved text leaves memory only once it's on disk, in its own file or in a
// copy. Two folders, given at construction, take the copies:
//
// - Recovery, while a file can't be saved and its buffer is still here. The
//   copy is kept up to date, and deleted once the file is saved (saveModel_)
// - Rescue copies, when the text is about to have no buffer, or the user is
//   closing what shows it (rescue), and when a change from outside Fernanda is
//   taken in over it. If this folder can't be written, recovery takes these too
//
// When neither can be written, whatever would have dropped the text waits: an
// outside change isn't taken in, and a buffer whose file went stays, and both
// are tried again with the next save. A closing window asks which of its text
// is in no file and no copy (stranded), and only the user can let that go.
//
// See docs/Architecture.md, "Saving" and "Watching the filesystem".
class BufferStore : public QObject
{
    Q_OBJECT

public:
    BufferStore(
        const Coco::Path& rescueDir,
        const Coco::Path& recoveryDir,
        QObject* parentApp)
        : QObject(parentApp)
        , rescueDir_(rescueDir)
        , recovery_(recoveryDir)
    {
        setup_();
    }

    ~BufferStore() override { TRACER; }

    // Asked by openModel when a text file doesn't decode cleanly as UTF-8: true
    // opens it anyway, false refuses the open. Given the file's key and the raw
    // bytes, so a GUI caller can name the file and preview the damage. A plain
    // callable keeps the store GUI-free — the window supplies the prompt
    using ConfirmLossyOpen =
        std::function<bool(const PathKey& key, const QByteArray& data)>;

    // Return the buffer for this file, creating it if needed: the dedup point
    // that gives a file open twice, or in two windows, one model.
    //
    // Returns nullptr for a file Fernanda won't open: an empty key, an
    // unsupported type, an unreadable file (gone since listed, or locked), or
    // non-UTF-8 text whose open the caller declined, or whose original couldn't
    // be copied first. This is the AUTHORITATIVE refusal: the tree's and
    // FileSwitcher's hiding is advisory, and every open path comes through
    // here.
    //
    // confirmLossyOpen is asked only on a fresh read that fails to decode. An
    // open buffer returns before that, so it never prompts twice
    [[nodiscard]] AbstractFileModel*
    openModel(const PathKey& key, const ConfirmLossyOpen& confirmLossyOpen)
    {
        if (key.isEmpty()) {
            WARN("Refusing to open a file with no path!");
            return nullptr;
        }

        // A kept closed buffer (keepClosed_) is about to have a view again, so
        // it leaves the list, and later closes can't free it from under its
        // view
        if (auto it = models_.constFind(key); it != models_.constEnd()) {
            keptClosed_.removeOne(it.value());
            return it.value();
        }

        // Refuse BEFORE the read: an unsupported file may be large (a video)
        // and there is no reason to pull it into memory just to discard it
        auto type = FileTypes::typeOf(key.path());
        if (type == FileTypes::Type::Unsupported) {
            WARN("Refusing to open unsupported file type: {}", key.path());
            return nullptr;
        }

        // Refuse what can't be read — deleted since it was listed (a switcher
        // snapshot, a tree click racing a delete) or locked by another
        // program. A buffer built over nothing opens empty, and the first
        // keystroke would autosave it back into existence, or over the locked
        // original once the lock clears. tryRead, unlike read, tells an empty
        // file from a failed read, and has already logged which failure
        auto data = Io::tryRead(key.path());
        if (!data) {
            WARN("Refusing to open unreadable file: {}", key.path());
            return nullptr;
        }

        // Text that isn't valid UTF-8 — usually an older encoding like
        // Windows-1252, or a binary under a text extension. Fernanda does no
        // conversion, so the caller decides: open anyway, or refuse. Asked
        // before a model exists, so a declined file never becomes a buffer
        auto decodes_lossily =
            type == FileTypes::Type::Text && !TextFileModel::isValidUtf8(*data);

        if (decodes_lossily && !confirmLossyOpen(key, *data)) {
            INFO("Declined opening non-UTF-8 file: {}", key.path());
            return nullptr;
        }

        // Opened, the file is saved as UTF-8 below, and the characters that
        // can't be read are gone from it. So the file is copied as it is first,
        // or not opened
        if (decodes_lossily) {
            auto original = copyOriginal_(key, *data);
            emit rescued(original);

            if (!original.failed.isEmpty()) {
                return nullptr;
            }
        }

        // Dispatch by file type. The dedup above means one buffer per file
        // regardless of type
        auto* model = makeModel_(key, type);

        model->setData(*data);
        models_.insert(key, model);
        lastDiskHash_.insert(key, qHash(*data));

        // Start watching now that a buffer exists. Removed again on eviction or
        // external deletion; dropped and re-added around our own writes in
        // writeModel_ so a save isn't read back as an external change
        watcher_->addPath(key.path().toQString());

        // An accepted lossy open is committed NOW, not on the first edit: the
        // write replaces the undecodable bytes with the U+FFFD the buffer
        // already shows, so disk becomes valid UTF-8 and matches the buffer —
        // and every later open, eviction, and workspace restore sees a clean
        // file with nothing to ask. Marked dirty first because setData left it
        // clean and writeModel_ leaves the flag alone on failure: a failed
        // write must stay dirty so autosave retries it, not sit clean and
        // unsaved where no autosave pass looks
        if (decodes_lossily) {
            model->setModified(true);

            if (saveModel_(model) != WriteResult_::Settled) {
                onModelContentChanged_();
            }
        }

        // Every edit re-arms the debounce. Connected AFTER setData so the
        // initial load — which emits contentChanged through setText — doesn't
        // arm it. (Harmless if it did: writes are isModified-guarded and
        // setData left the buffer clean.) All models feed one pair of timers,
        // so any edit anywhere drives the shared debounce/ceiling
        connect(
            model,
            &AbstractFileModel::contentChanged,
            this,
            &BufferStore::onModelContentChanged_);

        // Last view closed → save, then keep or free the buffer. The base model
        // counts its own views (GUI-free) and fires this on the 1->0 edge; the
        // lambda re-derives the map key inside onLastViewClosed_
        connect(model, &AbstractFileModel::lastViewClosed, this, [this, model] {
            onLastViewClosed_(model);
        });

        // With nothing unsaved, by a save, a reload, or an undo back to what
        // was last saved, the buffer needs no recovery copy.
        //
        // And a buffer its last view's close couldn't save (onLastViewClosed_)
        // stays with no view until it is saved some other way: written by a
        // later save, or reloaded with Git's version when a hold is released.
        // Then it's closed as its last view's close would have closed it
        connect(
            model,
            &AbstractFileModel::modificationChanged,
            this,
            [this, model](bool modified) {
                if (!modified) {
                    recovery_.drop(model->key());
                    letGo_.remove(model->key());
                    maybeCloseSavedViewless_(model);
                }
            });

        DEBUG(
            this,
            "Opened model for {} (total: {})",
            key.path(),
            models_.size());

        return model;
    }

    // Write every modified buffer back to disk. Returns the keys of the files
    // that FAILED to write (empty == all good; a buffer whose file is gone from
    // disk doesn't count), so a caller can name them.
    //
    // Synchronous, and skips buffers already matching disk. Used by App's quit
    // and focus-loss flushes; the while-typing autosave uses autosave_ below.
    // Deliberately does NOT touch the autosave timers — this is pure buffer IO
    QList<PathKey> flush()
    {
        QList<PathKey> failed{};

        for (auto* model : models_) {
            if (flushOne_(model) == WriteResult_::Failed) {
                failed << model->key();
            }
        }

        return failed;
    }

    // The same, for only these files: the ones a closing window shows
    // (VaultWindow::closeEvent, which names any failure in the one surviving
    // prompt and refuses the close), so a file only another window shows can't
    // hold this one open. A key with no buffer is passed over
    QList<PathKey> flush(const QList<PathKey>& keys)
    {
        QList<PathKey> failed{};

        for (const auto& key : keys) {
            auto* model = models_.value(key);

            if (model && flushOne_(model) == WriteResult_::Failed &&
                !failed.contains(key)) {
                failed << key;
            }
        }

        return failed;
    }

    // --- Rescue copies -------------------------------------------------------
    //
    // A copy of a buffer's unsaved text, written into a new folder in the
    // rescue folder, named for the moment it was made. Inside it, a file is
    // at its path inside the innermost vault that holds it, under that vault
    // folder's name, or at its full path when no vault holds it. A copy holds
    // exactly what a save would have written. The buffer stays as it is, and
    // keeps trying its own file.
    //
    // When the rescue folder can't be written, the copy is left in the recovery
    // folder instead (Rescue::recovered).
    //
    // A buffer with nothing unsaved is passed over, and so is one whose
    // unsaved text was already copied as it is now, while that copy is still
    // where it was written, so a window's close and its views closing make one
    // copy between them

    // These files' buffers, for a window closing over files that won't save.
    // A key with no buffer is passed over. The caller says what it did. Only
    // copies that went to the recovery folder are announced, since a caller
    // asks its question before it can know that
    Rescue rescue(const QList<PathKey>& keys)
    {
        return rescueInto_(keys, newRescueFolder_());
    }

    // The same, into a folder of its own inside dir, somewhere the user chose
    // because nowhere else could be written
    Rescue rescueTo(const Coco::Path& dir, const QList<PathKey>& keys)
    {
        return rescueInto_(
            keys,
            dir / (u"Fernanda "_s + newRescueFolder_().nameQString()));
    }

    // The files whose unsaved text is in no file and no copy, after trying to
    // keep each in recovery: for a closing window, of those it shows (shown)
    // and those no window does, which are everyone's to ask about. Files only
    // another window shows are left to that one, and so are those the user has
    // let go of (letGo)
    [[nodiscard]] QList<PathKey> stranded(const QList<PathKey>& shown)
    {
        QList<PathKey> keys{};

        for (auto* model : models_) {
            auto key = model->key();

            if ((model->viewCount() == 0 || shown.contains(key)) &&
                isStranded_(model)) {
                keys << key;
            }
        }

        return keys;
    }

    // The same of every file, for a logout, which closes every window
    [[nodiscard]] QList<PathKey> stranded()
    {
        QList<PathKey> keys{};

        for (auto* model : models_) {
            if (isStranded_(model)) {
                keys << model->key();
            }
        }

        return keys;
    }

    // The user closed a window knowing these files' text is saved nowhere, so
    // the next to close doesn't ask about it again. The buffers stay, and keep
    // trying. More typing in one counts as new text
    void letGo(const QList<PathKey>& keys)
    {
        for (const auto& key : keys) {
            if (auto* model = models_.value(key)) {
                letGo_.insert(key, qHash(model->data()));
            }
        }
    }

    // Fernanda is closing, and can't tell the user about copies any more. So
    // everything there's still to tell goes in the recovery folder, which the
    // next launch tells of (rescueLastSession): text still unsaved, and the
    // copies in untold, which were announced too late to be shown. One that
    // can't be moved stays in the rescue copies folder, safe but never told of
    void leaveForNextLaunch(const QList<Rescue>& untold)
    {
        for (auto* model : models_) {
            if (model->isModified()) {
                recover_(model);
            }
        }

        for (const auto& rescue : untold) {
            for (const auto& copy : rescue.copies) {
                moveToRecovery_(copy);
            }
        }
    }

    // At launch, before any file is opened: move what the last session left in
    // the recovery folder to the rescue copies folder, each copy in a folder
    // named for when it was first made, and filed as any rescue copy is.
    // vaultRoots are the vaults Fernanda knows, since none is open yet. A copy
    // of what its file holds was saved after all, and is only deleted. One that
    // can't be moved stays (Rescue::recovered), and is tried again next launch
    Rescue rescueLastSession(const QList<PathKey>& vaultRoots)
    {
        Rescue result{};
        const auto leftovers = recovery_.leftovers();

        for (const auto& leftover : leftovers) {
            auto bytes = Io::tryRead(leftover.path);

            if (!bytes) {
                result.recovered << Rescue::Copy{ leftover.key, leftover.path };
                continue;
            }

            if (fileHolds_(leftover.key.path(), *bytes)) {
                recovery_.remove(leftover.path);
                continue;
            }

            auto folder = rescueDir_ / leftover.folderName;
            auto planned = folder / filedPath_(leftover.key, vaultRoots);

            // Already there: an earlier launch moved it, and couldn't delete it
            // from recovery
            auto moved_before = fileHolds_(planned, *bytes);

            auto path = moved_before ? planned
                                     : uniqueChildPath(
                                           planned.parent(),
                                           planned.stemQString(),
                                           planned.extQString());

            if (!moved_before &&
                !Io::write(*bytes, path, Io::CreateDirs::Yes)) {
                result.recovered << Rescue::Copy{ leftover.key, leftover.path };
                continue;
            }

            recovery_.remove(leftover.path);

            result.copies << Rescue::Copy{ leftover.key, path };
            result.folder = result.folder.isEmpty() || result.folder == folder
                                ? folder
                                : rescueDir_;
        }

        return result;
    }

    // --- Following a Vault's file operations ---------------------------------
    //
    // A Vault renames, moves, and trashes entries on disk; these keep the
    // buffers at or under an entry in step, and every vault's tree with them,
    // since vaults can nest and any of them may show the entry. Each works on
    // every buffer at or under the key, so a folder's whole contents follow it

    // A vault's file tree, which the functions below reach along with the
    // buffers. Every Vault adds its own at construction; it leaves the list
    // when it's destroyed
    void addTree(VaultTreeModel* tree)
    {
        trees_ << tree;

        connect(tree, &QObject::destroyed, this, [this, tree] {
            trees_.removeOne(tree);
        });
    }

    // Drop every watch inside the entry before the disk op. The buffers'
    // watches, so the entry's disappearance isn't read as an outside deletion
    // that closes its views. And every tree's folder watches, the acting
    // vault's and any other's: on Windows each is a directory handle, and a
    // handle inside a folder stops it being renamed, moved, or trashed,
    // whichever vault's window holds it.
    //
    // rewatchAtOrUnder undoes it all when the disk op fails. When it succeeds,
    // applyRelocation or applyRemoval updates every tree, which watches its
    // folders again where they now are, and re-arms the buffers' watches
    void unwatchAtOrUnder(const PathKey& entry)
    {
        for (auto* model : modelsAtOrUnder_(entry)) {
            watcher_->removePath(model->key().path().toQString());
        }

        for (auto* tree : trees_) {
            tree->releaseWatches(watchedPathIn_(tree, entry));
        }
    }

    void rewatchAtOrUnder(const PathKey& entry)
    {
        for (auto* model : modelsAtOrUnder_(entry)) {
            rewatch_(model);
        }

        for (auto* tree : trees_) {
            tree->restoreWatches(watchedPathIn_(tree, entry));
        }
    }

    // Free the kept closed buffers (keepClosed_) at or under entry, except
    // those at or under any of keepRoots. For a vault no window shows any
    // more: on Windows a kept buffer's watch holds its file's folder open, so
    // the vault's folders couldn't be renamed or deleted outside Fernanda
    // until newer closes pushed its buffers out. A kept buffer is saved and
    // shown by no view, so freeing one loses only its undo history. A buffer
    // with unsaved text and no view is never on the kept list, so it stays
    void
    freeKeptAtOrUnder(const PathKey& entry, const QList<PathKey>& keepRoots)
    {
        const auto kept = keptClosed_;

        for (auto* model : kept) {
            auto key = model->key();

            if (!key.isAtOrUnder(entry)) {
                continue;
            }

            auto under_kept_root = std::any_of(
                keepRoots.cbegin(),
                keepRoots.cend(),
                [&key](const PathKey& root) { return key.isAtOrUnder(root); });

            if (under_kept_root) {
                continue;
            }

            keptClosed_.removeOne(model);
            freeModel_(model);
        }
    }

    // Before a disk op moves something to entry: a buffer there, or under it,
    // whose file is gone was deleted outside Fernanda, and the watcher hasn't
    // reported it yet. It's discarded as that report would discard it, so no
    // key holds two buffers after the move. False when one has unsaved text
    // that can't be copied; the move must then not go ahead
    [[nodiscard]] bool discardGoneAtOrUnder(const PathKey& entry)
    {
        for (auto* model : modelsAtOrUnder_(entry)) {
            if (!model->key().path().exists() && !discardModel_(model)) {
                return false;
            }
        }

        return true;
    }

    // After the disk op moved oldEntry to newEntry. Every tree moves its row
    // (VaultTreeModel::applyRelocation), keeping the entry and what's under it
    // expanded and selected; a tree left to its watcher would re-list and show
    // a new, collapsed entry. Then every buffer at or under the entry is
    // re-keyed and its views retitle, after the trees, so views already show
    // the new place.
    //
    // A tree whose vault folder is at or under the entry has no row to move:
    // the vault went with it. After a case-only change, where case is ignored,
    // its folder is still there, so its watches are restored. App moves that
    // Vault on entryRelocated, announced last, and the tree watches again from
    // there (Vault::moveRoot)
    void applyRelocation(const PathKey& oldEntry, const PathKey& newEntry)
    {
        for (auto* tree : trees_) {
            auto root = tree->root();

            if (PathKey::of(root).isAtOrUnder(oldEntry)) {
                if (root.isDir()) {
                    tree->restoreWatches(root);
                }

                continue;
            }

            tree->applyRelocation(
                spelledIn_(tree, oldEntry),
                spelledIn_(tree, newEntry));
        }

        for (auto* model : modelsAtOrUnder_(oldEntry)) {
            rekeyModel_(model, oldEntry, newEntry);
        }

        emit entryRelocated(oldEntry, newEntry);
    }

    // Write every modified buffer at or under the entry, for whatever reads
    // the files from disk next: a trash, so the trashed copy holds the latest
    // text, Git, so a status sees the text on screen, and a vault's snapshots
    // and backups, so they hold it too. A viewless dirty buffer (a failed
    // eviction flush) gets its retry here. A failed write doesn't stop the
    // rest; false when any failed, having logged which. A buffer whose file is
    // already gone isn't a failure. Before a trash, call this before
    // unwatchAtOrUnder: a write drops and re-adds its own watch, which would
    // undo an earlier unwatch
    [[nodiscard]] bool flushAtOrUnder(const PathKey& entry)
    {
        auto all_written = true;

        for (auto* model : modelsAtOrUnder_(entry)) {
            if (flushOne_(model) == WriteResult_::Failed) {
                WARN(
                    "Couldn't save {} while saving everything in {}!",
                    model->key().path(),
                    entry.path());
                all_written = false;
            }
        }

        return all_written;
    }

    // While something outside Fernanda rewrites files at or under entry (a Git
    // switch, pull, or discard), the store leaves their buffers alone.
    //
    // Autosave doesn't write them, so typing stays in the buffer, with a copy
    // in recovery (Recovery) until the release. An autosave would find the
    // other program's write and take it in, which could be before it was
    // finished, and again after. A buffer whose last view closes isn't written
    // either: it stays in the store until the release (onLastViewClosed_).
    // Writes asked for outright (a flush, a window closing) still happen, so
    // text is never dropped, and a file gone meanwhile is never written back
    // (writeModel_).
    //
    // The watcher's reports wait for the release too (reconcileOne_). A file
    // removed and put back (a discard trashes it, Git restores it) would
    // otherwise be taken for deleted if a pass fell between the two, closing
    // its buffer and every view on it.
    //
    // Holds may overlap, from two windows over one repository; each is released
    // once. What each held file holds now is noted, so the release can tell
    // which changed. Announced (holdStarted), so a vault's snapshot or backup
    // reading files there can stop
    void holdAtOrUnder(const PathKey& entry)
    {
        Hold_ hold{};
        hold.entry = entry;

        for (auto* model : modelsAtOrUnder_(entry)) {
            if (auto disk = Io::tryRead(model->key().path())) {
                hold.diskHashes.insert(model->key(), qHash(*disk));
            }
        }

        holds_ << hold;
        emit holdStarted(entry);
    }

    // The end of a hold. Each held file that changed during it, and each the
    // watcher reported meanwhile, is first taken in as the watcher would take
    // it (reconcileOne_): a changed file is adopted as one undoable change,
    // so typing made meanwhile is what Ctrl+Z brings back, and a file gone
    // closes its buffer. A file that didn't change is left alone, so typing
    // in it stays. Then autosave writes what's left modified. A file another
    // hold still covers waits for that one's release. Announced last
    // (holdReleased), so a vault's waiting backup can start, and its tree can
    // read the folders' orders again
    void releaseAtOrUnder(const PathKey& entry)
    {
        auto it = std::find_if(
            holds_.cbegin(),
            holds_.cend(),
            [&entry](const Hold_& hold) { return hold.entry == entry; });

        if (it == holds_.cend()) {
            return;
        }

        auto hold = *it;
        holds_.erase(it);

        QSet<PathKey> changed{};

        for (auto h = hold.diskHashes.cbegin(); h != hold.diskHashes.cend();
             ++h) {
            auto disk = Io::tryRead(h.key().path());

            if (!disk || qHash(*disk) != h.value()) {
                changed << h.key();
            }
        }

        for (const auto& key : std::exchange(heldChanges_, {})) {
            changed << key;
        }

        for (const auto& key : changed) {
            reconcileOne_(key.path());
        }

        for (auto* model : modelsAtOrUnder_(entry)) {
            if (model->isModified()) {
                onModelContentChanged_();
                break;
            }
        }

        emit holdReleased(entry);
    }

    // Whether a hold covers the entry, anything inside it, or a folder that
    // holds it: whether something outside Fernanda may be rewriting files in
    // it now
    [[nodiscard]] bool overlapsHold(const PathKey& entry) const
    {
        return std::any_of(
            holds_.cbegin(),
            holds_.cend(),
            [&entry](const Hold_& hold) {
                return hold.entry.isAtOrUnder(entry) ||
                       entry.isAtOrUnder(hold.entry);
            });
    }

    // After a trash: the entry's row leaves every tree, and the buffers at or
    // under it follow their files, so every view on them closes, in every
    // window. A tree whose vault folder was inside the entry has no row for
    // it and does nothing; App closes that vault's window when it hears
    // entryRemoved, announced last. Returns how many buffers went. One whose
    // unsaved text can't be copied stays (discardModel_)
    qsizetype applyRemoval(const PathKey& entry)
    {
        for (auto* tree : trees_) {
            tree->applyRemoval(spelledIn_(tree, entry));
        }

        qsizetype discarded = 0;

        for (auto* model : modelsAtOrUnder_(entry)) {
            if (discardModel_(model)) {
                ++discarded;
            }
        }

        emit entryRemoved(entry);
        return discarded;
    }

    // Adjust the while-typing autosave: the debounce (write this long after
    // typing pauses), the ceiling (write ANYWAY this long into unbroken
    // input), and the retry (try again this long after a save that failed). Not
    // a saved setting yet
    void setAutosaveTiming(int debounceMs, int ceilingMs, int retryMs)
    {
        autosaveDebounceMs_ = debounceMs;
        autosaveCeilingMs_ = ceilingMs;
        autosaveRetryMs_ = retryMs;
    }

signals:
    // A rename or move took oldEntry to newEntry, and every tree and buffer
    // has followed it: a Vault's, or App's rename of a vault's folder from
    // Manage Vaults. The entry may have been, or held, a vault's folder: App
    // moves that vault to follow it
    void entryRelocated(const PathKey& oldEntry, const PathKey& newEntry);

    // The same for a trash, once every tree and buffer has let the entry go.
    // A vault whose folder was in it has its window closed by App
    void entryRemoved(const PathKey& entry);

    // A buffer was written to its file: an autosave, a flush, any save.
    // Emitted from inside the write, which may be inside a caller's flush,
    // so a slot that would save or flush again should be queued
    void fileWritten(const PathKey& key);

    // A hold began or ended (holdAtOrUnder, releaseAtOrUnder)
    void holdStarted(const PathKey& entry);
    void holdReleased(const PathKey& entry);

    // Copies made on the store's own account: a buffer's last view closed and
    // its save failed, a buffer with unsaved text was dropped because its file
    // went, a change from outside was taken in over unsaved text, or a file
    // that isn't UTF-8 was opened or taken in. Failures are included for a last
    // view's close, and for an open, which they refuse. For rescue, emitted
    // only as it says
    void rescued(const Rescue& rescue);

private:
    // Where rescue copies go. Made when the first copy is written
    Coco::Path rescueDir_;

    // Copies of unsaved text whose file can't be saved (saveModel_), and of
    // what the rescue folder can't take (copyOut_)
    Recovery recovery_;

    // A buffer's last rescue copy: a hash of the bytes copied and where they
    // went, so the same unsaved text isn't copied twice while that copy is
    // there
    struct RescuedCopy_
    {
        size_t hash = 0;
        Coco::Path path{};
    };

    // Each buffer's last rescue copy, keyed like models_. Dropped when the
    // buffer is saved (its text is then on disk), discarded, or freed
    QHash<PathKey, RescuedCopy_> rescuedCopies_{};

    // A hash of the unsaved text the user closed a window over, knowing it was
    // saved nowhere (letGo)
    QHash<PathKey, size_t> letGo_{};

    // Keyed by each file's PathKey. Models are parented to the store. A model
    // is freed when its file is deleted on disk (external deletion, below) or
    // trashed in-app (applyRemoval) — both through discardModel_ — or once its
    // last view has closed, in any window: at once for a buffer that isn't
    // text, and for text once KEPT_CLOSED_BUFFERS newer closed ones push it out
    // (onLastViewClosed_). A buffer with unsaved text is never freed that way:
    // it waits, with no view, until it's saved (maybeCloseSavedViewless_)
    QHash<PathKey, AbstractFileModel*> models_{};

    // Closed text buffers kept for reopening, oldest first (keepClosed_). Each
    // is also in models_, saved, and shown by no view
    QList<AbstractFileModel*> keptClosed_{};

    // Watches the absolute path of every open file. Only files we hold buffers
    // for — the trees' folders are each VaultTreeModel's own watcher's concern
    QFileSystemWatcher* watcher_ = new QFileSystemWatcher(this);

    // Every Vault's tree (addTree), for its folder watches around a disk op
    QList<VaultTreeModel*> trees_{};

    // A hash of what each buffer's file held when the store last read or wrote
    // it, keyed like models_. The reconcile pass compares disk against this,
    // not the live buffer. So our own save's echo, or a check that finds
    // nothing new (rewatch_), leaves typing alone however far it has moved on,
    // and a genuine later change (different bytes, different hash) is never
    // mistaken for either. A one-shot "ignore the next event" flag would not
    // do: on a platform that sends no echo it lingers and eats the next real
    // change, where a hash can't be "used up". Entries are dropped when a
    // buffer is discarded or freed
    QHash<PathKey, size_t> lastDiskHash_{};

    // An entry whose buffers autosave leaves alone (holdAtOrUnder),
    // and what each held buffer's file held when the hold began
    struct Hold_
    {
        PathKey entry{};
        QHash<PathKey, size_t> diskHashes{};
    };

    // One per hold, so overlapping holds of one entry each count
    QList<Hold_> holds_{};

    // Files the watcher reported while a hold covered them, taken in at the
    // release (releaseAtOrUnder)
    QSet<PathKey> heldChanges_{};

    [[nodiscard]] bool isHeld_(const AbstractFileModel* model) const
    {
        const auto key = model->key();

        return std::any_of(
            holds_.cbegin(),
            holds_.cend(),
            [&key](const Hold_& hold) { return key.isAtOrUnder(hold.entry); });
    }

    // Watcher events are coalesced here and processed one debounce later, so a
    // git checkout or Dropbox sync rewriting many watched files becomes one
    // reconcile pass, not N — and one collapse sweep, not many. Absolute paths,
    // as QFileSystemWatcher reports them
    QSet<QString> pendingChanged_{};
    Coco::Time::Debouncer* watchReconcileTimer_ =
        Coco::Time::newDebouncer(this, &BufferStore::reconcileChanges_);

    // Long enough to swallow a burst of filesystem events, short enough to feel
    // immediate
    int watchReconcileMs_ = 250;

    // Hybrid autosave. The debounce restarts on every edit and fires on the
    // pause; the ceiling is armed once per burst and never restarted, so it
    // still fires under input that never pauses — a held key. Both single-shot,
    // both call autosave_, which stops both — so whichever fires first wins the
    // burst
    Coco::Time::Debouncer* autosaveDebounceTimer_ =
        Coco::Time::newDebouncer(this, &BufferStore::autosave_);
    Coco::Time::Debouncer* autosaveCeilingTimer_ =
        Coco::Time::newDebouncer(this, &BufferStore::autosave_);

    // The numbers aren't settled. 1000 ms coalesces a typing burst; the 3000 ms
    // ceiling bounds worst-case unsaved time under unbroken input. A writer's
    // inter-keystroke gaps are usually under the debounce, so the ceiling — not
    // the debounce — sets the save cadence during active writing; tune the
    // ceiling to change that
    int autosaveDebounceMs_ = 1000;
    int autosaveCeilingMs_ = 3000;

    // How long after a failed autosave the next is tried, if no edit brings it
    // sooner. Whatever stopped it (a locked file, a full disk) may have cleared
    int autosaveRetryMs_ = 10 * 1000;

    void setup_()
    {
        // fileChanged drives external reload and deletion — coalesced, since
        // one git checkout can fire many at once
        connect(
            watcher_,
            &QFileSystemWatcher::fileChanged,
            this,
            &BufferStore::queueReconcile_);
    }

    // The concrete-model factory. The type is decided by FileTypes::typeOf —
    // extension-based, like Obsidian's own dispatch; no IO decides it, and
    // magic-byte sniffing buys little for the types we open. There is no
    // fallthrough to text: openModel has already refused Unsupported, so
    // reaching that case here is a bug
    [[nodiscard]] AbstractFileModel*
    makeModel_(const PathKey& key, FileTypes::Type type)
    {
        switch (type) {
        case FileTypes::Type::Text:
            return new TextFileModel(key, this);
        case FileTypes::Type::Pdf:
            return new PdfFileModel(key, this);
        case FileTypes::Type::Image:
            return new ImageFileModel(key, this);
        case FileTypes::Type::Unsupported:
            break;
        }

        ASSERT(false, "makeModel_ reached with an unsupported type!");
        return nullptr;
    }

    // Open buffers whose file is AT entry (a file relocation) or UNDER it (a
    // folder's). Collected before any mutation so the relocate loop can re-key
    // safely. PathKey::isAtOrUnder compares whole names, so "notes/a.txt" is
    // not under "notes/a"
    [[nodiscard]] QList<AbstractFileModel*>
    modelsAtOrUnder_(const PathKey& entry) const
    {
        QList<AbstractFileModel*> out{};

        for (auto it = models_.constBegin(); it != models_.constEnd(); ++it) {
            if (it.key().isAtOrUnder(entry)) {
                out << it.value();
            }
        }

        return out;
    }

    // Re-key one buffer after the disk rename. oldBase and newBase are the
    // renamed entry's keys, the file's own or its folder's; the buffer's key
    // below oldBase moves under newBase. The map key, disk hash, and watch
    // move, then the identity, which retitles the views.
    //
    // No other buffer is at the new key: the disk op refuses an existing
    // target, and discardGoneAtOrUnder cleared any whose file was gone.
    //
    // Each entry is removed before it's put back: after a case-only change,
    // where case is ignored, the keys are equal, and inserting first would keep
    // the old spelling
    void rekeyModel_(
        AbstractFileModel* model,
        const PathKey& oldBase,
        const PathKey& newBase)
    {
        auto old_key = model->key();
        auto new_key = old_key.rebased(oldBase, newBase);

        ASSERT(
            models_.value(new_key, model) == model,
            "A buffer moved onto another's key!");

        models_.remove(old_key);
        models_.insert(new_key, model);

        auto hash = lastDiskHash_.take(old_key);
        lastDiskHash_.insert(new_key, hash);

        if (rescuedCopies_.contains(old_key)) {
            auto copy = rescuedCopies_.take(old_key);
            rescuedCopies_.insert(new_key, copy);
        }

        recovery_.rekey(old_key, new_key);
        model->renameTo(new_key);
        rewatch_(model);
    }

    // Watch a buffer's file again after a disk op released its watch
    // (unwatchAtOrUnder), and check it against disk. A change another program
    // made just before the op is never reported, or is reported at a path the
    // file has left, and a buffer with nothing to save wouldn't find it
    void rewatch_(const AbstractFileModel* model)
    {
        auto path = model->key().path().toQString();
        watcher_->addPath(path);
        queueReconcile_(path);
    }

    // What writeModel_ did. Settled: nothing in the buffer is unsaved. Its text
    // was written, or another program had changed the file, and that was taken
    // in instead. Failed: its text is still unsaved, because the file couldn't
    // be read or written, or because it holds an outside change that can't be
    // taken in until this text is copied. FileGone isn't a save failure: the
    // file was deleted or moved outside Fernanda — or its folder was — and the
    // watcher hasn't reported it. Callers that report failures leave it out
    enum class WriteResult_
    {
        Settled,
        Failed,
        FileGone
    };

    // Write a buffer to its file, or, when that can't be done, keep its text in
    // the recovery folder. Every save comes through here: autosave, a flush,
    // and a last view's close
    WriteResult_ saveModel_(AbstractFileModel* model)
    {
        auto result = writeModel_(model);

        if (result != WriteResult_::Settled) {
            recover_(model);
        }

        return result;
    }

    // Keep a buffer's unsaved text in the recovery folder. Text already in a
    // rescue copy is on disk, and isn't copied again. Returns whether the text
    // is in one or the other
    bool recover_(const AbstractFileModel* model)
    {
        auto key = model->key();
        auto bytes = model->data();

        return isRescued_(key, qHash(bytes)) || recovery_.keep(key, bytes);
    }

    // Whether a buffer has unsaved text that can't be put on disk anywhere, and
    // that the user hasn't let go of
    [[nodiscard]] bool isStranded_(const AbstractFileModel* model)
    {
        if (!model->isModified() || recover_(model)) {
            return false;
        }

        auto it = letGo_.constFind(model->key());
        return it == letGo_.constEnd() || it.value() != qHash(model->data());
    }

    // Whether a file is there and holds just these bytes
    [[nodiscard]] static bool
    fileHolds_(const Coco::Path& path, const QByteArray& bytes)
    {
        if (!path.exists()) {
            return false;
        }

        auto disk = Io::tryRead(path);
        return disk && *disk == bytes;
    }

    // Whether the buffer's last rescue copy holds these bytes, and is still
    // where it was written
    [[nodiscard]] bool isRescued_(const PathKey& key, size_t hash) const
    {
        auto it = rescuedCopies_.constFind(key);

        return it != rescuedCopies_.constEnd() && it->hash == hash &&
               it->path.exists();
    }

    // The single write site: every save comes through here (saveModel_), so the
    // hash the watcher's reports are checked against (lastDiskHash_) is
    // recorded, and a failure reported, in one place. On failure the model
    // stays dirty, and the next save retries.
    //
    // It only OVERWRITES. A live buffer's file is always on disk, so a missing
    // one was deleted or moved outside Fernanda, perhaps with a parent folder,
    // which may raise no fileChanged for it. Writing would recreate it, and
    // with CreateDirs its folders. Instead its path is queued for
    // reconcileChanges_, which discards the buffer and closes its views, as
    // Obsidian does. Not here, since callers iterate models_; and the debounce
    // lets a brief disappearance (a git checkout) come back first
    WriteResult_ writeModel_(AbstractFileModel* model)
    {
        auto key = model->key();
        auto abs = key.path();
        auto q_abs = abs.toQString();

        if (!abs.exists()) {
            if (abs.parent().exists()) {
                WARN(
                    this,
                    "Save skipped — {} is gone from disk!",
                    abs.prettyQString());
            } else {
                WARN(
                    this,
                    "Save skipped — the folder holding {} is gone from disk!",
                    abs.prettyQString());
            }

            queueReconcile_(q_abs);
            return WriteResult_::FileGone;
        }

        // Capture once: the bytes we write and the bytes we hash must be
        // identical, and data() is a real conversion for text (prime -> UTF-8)
        auto bytes = model->data();

        // Look before writing. Another program may have changed the file since
        // the store last read or wrote it, with the watcher's report still on
        // its way, or never coming, as from some network drives. Its change is
        // taken in as that report would take it, which copies this buffer's
        // text first. A file that can't be read might hold such a change, so
        // it isn't written over
        auto disk = Io::tryRead(abs);

        if (!disk) {
            CRITICAL(
                this,
                "Save FAILED for {}: can't read what it would replace. Buffer "
                "kept dirty!",
                abs.prettyQString());
            return WriteResult_::Failed;
        }

        if (qHash(*disk) != lastDiskHash_.value(key) && *disk != bytes) {
            watcher_->addPath(q_abs);

            return adoptOutsideChange_(model, *disk) ? WriteResult_::Settled
                                                     : WriteResult_::Failed;
        }

        // Drop the watch across our own write. On Windows QSaveFile's atomic
        // commit-rename can fail with a sharing violation if the watcher engine
        // holds a transient handle, and the rename drops the watch anyway.
        // Re-add after
        watcher_->removePath(q_abs);

        // CreateDirs::No closes the gap between the check above and here
        if (!Io::write(bytes, abs, Io::CreateDirs::No)) {
            // The old file may still be on disk (nothing replaced it), so
            // restore the watch before bailing. Buffer kept dirty
            if (abs.exists()) {
                watcher_->addPath(q_abs);
            }

            CRITICAL(
                this,
                "Save FAILED for {} — buffer kept dirty!",
                abs.prettyQString());
            return WriteResult_::Failed;
        }

        // Hash exactly what we wrote, then re-watch. reconcileChanges_
        // compares disk to this, so our own save — and its watcher echo — is
        // recognized and ignored no matter what the buffer does next
        lastDiskHash_.insert(key, qHash(bytes));
        rescuedCopies_.remove(key);
        watcher_->addPath(q_abs);

        model->setModified(false);
        DEBUG(this, "Save succeeded for {}!", abs.prettyQString());

        emit fileWritten(key);
        return WriteResult_::Settled;
    }

    // A buffer's file is gone — deleted externally (reconcileChanges_) or
    // trashed in-app (applyRemoval). One step for both, since they're the
    // same event from different sources. No off-disk buffers, so the buffer
    // follows the file: drop it from the map, stop watching, forget its
    // disk hash, announce (every view on it self-closes — this window's
    // pop-outs, and every window for a common file), free. Each view's late
    // lastViewClosed then lands on onLastViewClosed_'s stale-signal guard. A
    // kept closed buffer leaves keptClosed_ with it.
    //
    // A buffer with unsaved text (typing the file's deletion beat to disk, or
    // a drive pulled out) is copied first, so nothing typed goes with it. If it
    // can't be copied, the buffer and its views stay, and this returns false.
    // The next save finds the file gone and brings it back here
    bool discardModel_(AbstractFileModel* model)
    {
        if (!copyUnsaved_(model, Rescue::Reason::NotSaved)) {
            WARN(
                this,
                "{} is gone, and its unsaved text can't be copied. Buffer "
                "kept!",
                model->key().path());
            return false;
        }

        auto key = model->key();

        models_.remove(key);
        keptClosed_.removeOne(model);
        watcher_->removePath(key.path().toQString());
        lastDiskHash_.remove(key);
        rescuedCopies_.remove(key);
        recovery_.drop(key);
        letGo_.remove(key);
        model->notifyRemovedFromDisk();
        model->deleteLater();
        return true;
    }

    // A model's last view closed (as when its last tab closes, or a tab's file
    // is replaced). Tab close does no IO itself; this is where a closed file's
    // unsaved text is written. Then a text buffer is kept (keepClosed_), so
    // its undo history is there if the file is reopened, and any other buffer
    // is freed, since undo is the only reason to keep one.
    //
    // A buffer with unsaved text that can't be written now stays in the map
    // with no view, outside keptClosed_, so nothing frees it until it's saved
    // (maybeCloseSavedViewless_):
    //   - Its file is held (holdAtOrUnder): Git may be rewriting it. The
    //     release takes Git's version in as an undoable change, or autosave
    //     writes the buffer if Git left the file alone
    //   - The write failed: writeModel_ logged it, the text is copied (rescue),
    //     and autosave and the exit sweeps retry it
    //   - Its file is gone: the reconcile pass writeModel_ queued discards it,
    //     copying the text first
    //
    // SAFE because a view firing this always reaches a live store: the store
    // is App's child and outlives every window close, and at quit,
    // ~QApplication reaps top-level windows before ~QObject reaps App's
    // children. So no closingDown() guard is needed
    void onLastViewClosed_(AbstractFileModel* model)
    {
        // Stale-signal guard. External deletion (reconcileChanges_) already
        // dropped this model from the map and deleteLater'd it; its views then
        // self-close on removedFromDisk, and the LAST one firing lastViewClosed
        // lands here on a model already gone. The identity check additionally
        // refuses to touch a DIFFERENT model re-inserted under the same key
        // (delete + recreate + reopen) off an old model's late signal
        auto it = models_.constFind(model->key());

        if (it == models_.constEnd() || it.value() != model) {
            return;
        }

        if (model->isModified() && isHeld_(model)) {
            return;
        }

        if (model->isModified()) {
            auto result = saveModel_(model);

            if (result == WriteResult_::Failed) {
                auto rescue = rescueModels_(
                    { model },
                    Rescue::Reason::NotSaved,
                    newRescueFolder_());

                if (!rescue.isEmpty()) {
                    emit rescued(rescue);
                }
            }

            if (result != WriteResult_::Settled) {
                return;
            }
        }

        if (!model->isUserEditable()) {
            freeModel_(model);
            return;
        }

        keepClosed_(model);
    }

    // Keep a closed text buffer for reopening, newest last, and free the
    // oldest past KEPT_CLOSED_BUFFERS. A kept buffer leaves the list when it
    // gains a view again (openModel) or its file goes (discardModel_), so
    // every buffer on it is shown by no view. Nothing edits a buffer with no
    // view, and a reload from disk leaves it unmodified, so every one is
    // saved too
    void keepClosed_(AbstractFileModel* model)
    {
        keptClosed_ << model;

        DEBUG(
            this,
            "Kept closed model for {} (kept: {})",
            model->key().path(),
            keptClosed_.size());

        while (keptClosed_.size() > KEPT_CLOSED_BUFFERS) {
            auto* oldest = keptClosed_.takeFirst();

            ASSERT(
                oldest->viewCount() == 0,
                "A kept closed buffer has a view!");
            ASSERT(
                !oldest->isModified(),
                "A kept closed buffer has unsaved text!");

            freeModel_(oldest);
        }
    }

    // A buffer just saved, by a write or a reload, that no view shows and that
    // isn't kept: one onLastViewClosed_ couldn't save. It's closed now as its
    // last view's close would have closed it: kept if it's text, else freed.
    //
    // On the next tick, since the save may be one of several in a loop over
    // models_ (flush, autosave_), which freeing a buffer would break. And
    // looked at again then: by that time the file may have been reopened, so
    // the buffer has a view again, or the buffer discarded, which the model
    // as context and onLastViewClosed_'s own check cover
    void maybeCloseSavedViewless_(AbstractFileModel* model)
    {
        if (model->viewCount() > 0 || keptClosed_.contains(model)) {
            return;
        }

        Coco::Time::onNextTick(model, [this, model] {
            if (model->viewCount() == 0 && !model->isModified() &&
                !keptClosed_.contains(model)) {
                onLastViewClosed_(model);
            }
        });
    }

    // Drop a buffer no view shows, its text on disk, from the store, and free
    // it
    void freeModel_(AbstractFileModel* model)
    {
        auto key = model->key();

        models_.remove(key);
        watcher_->removePath(key.path().toQString());
        lastDiskHash_.remove(key);
        rescuedCopies_.remove(key);
        model->deleteLater();

        DEBUG(
            this,
            "Freed viewless model for {} (total: {})",
            key.path(),
            models_.size());
    }

    // rescue and rescueTo
    Rescue rescueInto_(const QList<PathKey>& keys, const Coco::Path& folder)
    {
        QList<AbstractFileModel*> models{};

        for (const auto& key : keys) {
            if (auto* model = models_.value(key)) {
                models << model;
            }
        }

        auto result = rescueModels_(models, Rescue::Reason::NotSaved, folder);

        if (!result.recovered.isEmpty()) {
            Rescue elsewhere{};
            elsewhere.reason = result.reason;
            elsewhere.recovered = result.recovered;
            emit rescued(elsewhere);
        }

        return result;
    }

    // Copy each modified buffer's unsaved text into folder (the rescue copies
    // comment above). The folder is made with the first copy, so a rescue with
    // nothing to copy leaves nothing behind
    Rescue rescueModels_(
        const QList<AbstractFileModel*>& models,
        Rescue::Reason reason,
        const Coco::Path& folder)
    {
        Rescue result{};
        result.reason = reason;

        for (auto* model : models) {
            if (!model->isModified()) {
                continue;
            }

            auto key = model->key();
            auto bytes = model->data();
            auto hash = qHash(bytes);

            if (isRescued_(key, hash)) {
                continue;
            }

            auto path = copyOut_(key, key, bytes, folder, result);

            if (!path.isEmpty()) {
                rescuedCopies_.insert(key, { hash, path });
            }
        }

        return result;
    }

    // Copy a file as it is on disk, for one that isn't UTF-8, before Fernanda
    // saves over it. Beside any copy of its unsaved text, and named apart from
    // it: "Notes (original).txt"
    [[nodiscard]] Rescue
    copyOriginal_(const PathKey& key, const QByteArray& bytes)
    {
        Rescue result{};
        result.reason = Rescue::Reason::NotUtf8;

        auto path = key.path();
        auto place = PathKey::of(
            path.parent() /
            (path.stemQString() + u" (original)"_s + path.extQString()));

        copyOut_(key, place, bytes, newRescueFolder_(), result);
        return result;
    }

    // Write one copy and add it to result: into folder, a rescue's, or, when
    // that refuses it, into the recovery folder, to stay there. key is the file
    // it's a copy of, and place where it's filed, as if it were a file there.
    // Returns where it went, empty when both refused
    Coco::Path copyOut_(
        const PathKey& key,
        const PathKey& place,
        const QByteArray& bytes,
        const Coco::Path& folder,
        Rescue& result)
    {
        auto planned = folder / rescuePathOf_(place);
        auto path = uniqueChildPath(
            planned.parent(),
            planned.stemQString(),
            planned.extQString());

        if (Io::write(bytes, path, Io::CreateDirs::Yes)) {
            recovery_.drop(place);
            result.folder = folder;
            result.copies << Rescue::Copy{ key, path };
            INFO(this, "Rescue copy of {} written to {}", key.path(), path);
            return path;
        }

        if (recovery_.keep(place, bytes)) {
            auto kept = recovery_.release(place);
            result.recovered << Rescue::Copy{ key, kept };
            WARN(
                this,
                "Couldn't write a rescue copy of {} to {}. It's in {}!",
                key.path(),
                path,
                kept);
            return kept;
        }

        CRITICAL(this, "Couldn't write a copy of {} anywhere!", key.path());
        result.failed << key;
        return {};
    }

    // The folder a rescue made now writes into, named for this moment
    [[nodiscard]] Coco::Path newRescueFolder_() const
    {
        return rescueDir_ / Coco::Time::nowQString(u"yyyy-MM-dd HH-mm-ss"_s);
    }

    // Copy a buffer's unsaved text, if it has any, because the buffer is about
    // to lose it, and announce the copy. Returns whether the buffer may: false
    // when the text couldn't be copied. That isn't announced, since the buffer
    // keeps the text, and every retry would say it again
    [[nodiscard]] bool
    copyUnsaved_(AbstractFileModel* model, Rescue::Reason reason)
    {
        auto result = rescueModels_({ model }, reason, newRescueFolder_());

        if (!result.failed.isEmpty()) {
            return false;
        }

        if (!result.isEmpty()) {
            emit rescued(result);
        }

        return true;
    }

    // Put a copy from the rescue copies folder in the recovery folder instead,
    // and delete the folders it leaves empty
    void moveToRecovery_(const Rescue::Copy& copy)
    {
        auto bytes = Io::tryRead(copy.path);

        // Filed by the copy's own name, which a copy of an original has apart
        // from its file's (copyOriginal_)
        auto place =
            PathKey::of(copy.key.path().parent() / copy.path.nameQString());

        // Released first, so this is a copy of its own, not the buffer's
        // latest text
        recovery_.release(place);

        if (!bytes || !recovery_.keep(place, *bytes)) {
            return;
        }

        auto kept = recovery_.release(place);

        if (auto it = rescuedCopies_.find(copy.key);
            it != rescuedCopies_.end() && it->path == copy.path) {
            it->path = kept;
        }

        Coco::remove(copy.path);
        auto folder = copy.path.parent();

        while (folder.isUnder(rescueDir_) && Coco::rmdir(folder)) {
            folder = folder.parent();
        }
    }

    // Where a file's copy goes inside a rescue's folder (filedPath_), by the
    // vaults open now. A file in none of them had its window close before its
    // text was copied
    [[nodiscard]] Coco::Path rescuePathOf_(const PathKey& key) const
    {
        QList<PathKey> roots{};

        for (auto* tree : trees_) {
            roots << PathKey::of(tree->root());
        }

        return filedPath_(key, roots);
    }

    // Under the name of the innermost vault holding the file (the longest root
    // above it), at its path inside that vault, so copies read as the vaults
    // do. A file in none of the vaults goes at its full path, so it can't be
    // mistaken for another
    [[nodiscard]] static Coco::Path
    filedPath_(const PathKey& key, const QList<PathKey>& vaultRoots)
    {
        PathKey innermost{};

        for (const auto& root_key : vaultRoots) {
            if (key.isUnder(root_key) &&
                (innermost.isEmpty() || root_key.isUnder(innermost))) {
                innermost = root_key;
            }
        }

        if (innermost.isEmpty()) {
            return Recovery::pathInside(key);
        }

        return Coco::Path(vaultName(innermost.path())) /
               key.relativeTo(innermost);
    }

    // Either timer fired: write every dirty buffer, and stop BOTH — whichever
    // fired cancels the other, so a burst produces one write. A buffer that
    // fails is left dirty, its text kept in recovery (saveModel_), and tried
    // again at the next edit or after autosaveRetryMs_. A held one is only kept
    // in recovery: the hold's release starts its save. No prompt here: the
    // visible prompt lives on close, where it can still refuse
    void autosave_()
    {
        TRACER;

        autosaveDebounceTimer_->stop();
        autosaveCeilingTimer_->stop();

        auto any_unsaved = false;

        for (auto* model : models_) {
            if (!model->isModified()) {
                continue;
            }

            if (isHeld_(model)) {
                recover_(model);
                continue;
            }

            if (saveModel_(model) != WriteResult_::Settled) {
                any_unsaved = true;
            }
        }

        if (any_unsaved) {
            autosaveDebounceTimer_->start(autosaveRetryMs_);
        }
    }

    // Where an entry's folder watches are in one tree: the entry itself, or,
    // when the entry holds that tree's vault folder, the whole tree. A tree
    // with nothing listed there does nothing (VaultTreeModel::releaseWatches)
    [[nodiscard]] static Coco::Path
    watchedPathIn_(const VaultTreeModel* tree, const PathKey& entry)
    {
        auto root = tree->root();

        return PathKey::of(root).isUnder(entry) ? root
                                                : spelledIn_(tree, entry);
    }

    // The entry as one tree spells it: the tree's own root, then the entry's
    // path below that root. A tree finds its rows by comparing names exactly,
    // and where letter case is ignored, two vaults' roots may spell the
    // folders above them differently: one opened as "C:/Users/me/x", another
    // as "c:/users/me/x/y". Below a root, every tree lists the same folders
    // from disk, so the names agree. An entry outside the tree is returned as
    // it is, and the tree finds nothing there
    [[nodiscard]] static Coco::Path
    spelledIn_(const VaultTreeModel* tree, const PathKey& entry)
    {
        auto root = tree->root();
        auto root_key = PathKey::of(root);

        if (entry == root_key) {
            return root;
        }

        if (entry.isUnder(root_key)) {
            return root / entry.relativeTo(root_key);
        }

        return entry.path();
    }

    // Write one buffer if it's modified. One that isn't is Settled already
    WriteResult_ flushOne_(AbstractFileModel* model)
    {
        return model->isModified() ? saveModel_(model) : WriteResult_::Settled;
    }

    // Every edit re-arms the debounce so the write lands after typing pauses.
    // The ceiling is armed once per burst and never restarted, so it still
    // fires under input that never leaves a gap — Obsidian's hybrid: save when
    // editing stops, but save ANYWAY if it never does
    void onModelContentChanged_()
    {
        autosaveDebounceTimer_->start(autosaveDebounceMs_);

        if (!autosaveCeilingTimer_->isActive()) {
            autosaveCeilingTimer_->start(autosaveCeilingMs_);
        }
    }

    // Check a file against disk a moment from now, with any others queued by
    // then (reconcileChanges_). The watcher's every report comes here, our own
    // write's echo included, since the check recognizes that by its hash rather
    // than us trying to guess which event it is. The path is absolute
    void queueReconcile_(const QString& path)
    {
        pendingChanged_ << path;
        watchReconcileTimer_->start(watchReconcileMs_);
    }

    // Process one coalesced burst of external changes. Snapshot and clear
    // first, so events that land while we work re-arm the next pass cleanly
    // rather than being dropped
    void reconcileChanges_()
    {
        TRACER;

        const auto changed = pendingChanged_;
        pendingChanged_.clear();

        for (const auto& changed_path : changed) {
            reconcileOne_(changed_path);
        }
    }

    // One file the watcher reported, or a held file at its release: take in
    // what's on disk if it differs from what this store last read or wrote
    // there. A file a hold covers is set aside for the release (holdAtOrUnder)
    void reconcileOne_(const Coco::Path& path)
    {
        auto key = PathKey::of(path);

        auto it = models_.constFind(key);

        if (it == models_.constEnd()) {
            return; // not a file we hold a buffer for
        }

        auto* model = it.value();

        if (isHeld_(model)) {
            heldChanges_ << key;
            return;
        }

        // External deletion: the buffer follows the file, through the same
        // discard an in-app trash uses
        if (!path.exists()) {
            DEBUG(
                this,
                "External deletion: {} — closing views",
                path.prettyQString());
            discardModel_(model);
            return;
        }

        // The file exists and changed. Read it — but never ACT on a failed
        // read (a file locked mid-write by the external tool): treating
        // that as "now empty" could clobber the buffer. Re-add the watch (a
        // rename may have dropped it) and defer to the next pass, when the
        // tool's final rename will have fired another event
        auto disk = Io::tryRead(path);

        if (!disk) {
            watcher_->addPath(path.toQString());
            queueReconcile_(path.toQString());
            return;
        }

        // An external editor's atomic-rename save can also drop our watch;
        // re-add before any branch below returns
        watcher_->addPath(path.toQString());

        auto disk_hash = qHash(*disk);

        // Nothing new: disk still holds what this store last read or wrote.
        // True regardless of how far the buffer has advanced, which is why we
        // compare to the hash and not to the live buffer
        if (lastDiskHash_.value(key) == disk_hash) {
            return;
        }

        // A genuine external change. If the tool wrote exactly what we
        // already hold, there is nothing to do — sync the hash and move
        // on, so a no-op change is silent
        if (*disk == model->data()) {
            lastDiskHash_.insert(key, disk_hash);
            DEBUG(
                this,
                "External no-op (disk == buffer): {}",
                path.prettyQString());
            return;
        }

        adoptOutsideChange_(model, *disk);
    }

    // Take in a file another program changed, over whatever the buffer holds.
    // Found by the watcher's pass (reconcileOne_), or by a save, which looks
    // before it writes (writeModel_).
    //
    // Returns false, changing nothing, when what it would replace can't be
    // copied first. The file keeps the change, and it's found again by the next
    // save, which never writes over it
    bool adoptOutsideChange_(AbstractFileModel* model, const QByteArray& disk)
    {
        auto path = model->key().path();

        // Typing not yet saved is copied before the change replaces it, so it
        // outlives the undo history that also keeps it
        if (!copyUnsaved_(model, Rescue::Reason::ChangedOutside)) {
            WARN(
                this,
                "External change waits — unsaved text can't be copied: {}",
                path.prettyQString());
            return false;
        }

        // An external tool re-encoded the file out of UTF-8. There's no GUI
        // here to ask, so it's adopted like any external change: the
        // undecodable sequences become U+FFFD in the buffer and reach disk
        // at the next edit. The file is copied as it is first, so the
        // characters they stood for aren't lost
        if (FileTypes::typeOf(path) == FileTypes::Type::Text &&
            !TextFileModel::isValidUtf8(disk)) {
            auto original = copyOriginal_(model->key(), disk);

            if (!original.failed.isEmpty()) {
                return false;
            }

            emit rescued(original);

            WARN(
                this,
                "External change isn't valid UTF-8 — adopting lossily: {}",
                path.prettyQString());
        }

        // Adopt the external change. reloadContent routes through the prime
        // as an UNDOABLE replace, so Ctrl+Z reverts it and the next
        // autosave rewrites the buffer — the escape hatch that lets us
        // adopt without prompting. A dirty buffer's unsaved edits are exactly
        // what undo restores, and were copied above, so nothing is lost that
        // the user can't get back. (If a future case ever needs to BLOCK an
        // external rewrite — a merge in progress, a protected file — the gate
        // goes here, on model->isModified().)
        DEBUG(this, "External change — reload: {}", path.prettyQString());
        model->reloadContent(disk);
        lastDiskHash_.insert(model->key(), qHash(disk));
        model->notifyReloaded();
        return true;
    }
};

} // namespace Fernanda
