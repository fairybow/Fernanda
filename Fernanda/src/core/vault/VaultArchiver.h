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

#include <atomic>
#include <functional>
#include <utility>

#include <QList>
#include <QObject>
#include <QThread>
#include <QtMinMax>
#include <QtTypes>

#include <Coco/Debug.h>
#include <Coco/Path.h>
#include <Coco/Time.h>

#include "core/CoreConstants.h"
#include "core/files/PathKey.h"
#include "core/vault/BufferStore.h"
#include "core/vault/VaultArchives.h"
#include "core/vault/VaultConfig.h"

namespace Fernanda {

// A vault's snapshots and backups (core/vault/VaultArchives.h), made on a
// thread of their own, so zipping a large vault doesn't hold up typing. Owned
// by the Vault, so a vault's snapshots are taken whether or not a window shows
// it: the Common Vault's files are edited from every window.
//
// Snapshots: the first is due SNAPSHOT_MIN_DELAY_MS after the vault opens,
// and each after it an interval after the last try. Nothing on disk is read
// to schedule them: a snapshot is skipped when the vault holds what its
// newest snapshot does, so opening the vault again, or leaving it idle, adds
// none.
//
// Backups: made when the user asks (backUpNow). Nothing is made when the
// vault holds what the last backup made this run does; the first backup after
// Fernanda starts, or after one that failed, is always made.
//
// One job runs at a time, and at most one backup waits. Before either starts,
// the vault's unsaved text is saved, so the archive holds what's on screen.
// Neither starts while Git rewrites files in the vault (a BufferStore hold
// over it), and one running stops when such a hold begins, so an archive never
// holds a switch or pull half done:
//   - a snapshot that comes due while a job runs or Git holds the vault is
//     skipped, and the next is due an interval later
//   - a backup asked for then waits, and starts when the job ends or the
//     hold is released
//   - a stopped backup waits to run again; a stopped snapshot is left to its
//     next turn
//
// A failure is logged and remembered (lastSnapshotFailed, lastBackupFailed)
// until that kind succeeds or finds nothing changed. Destroying the archiver
// stops a running job and waits for its thread; a stopped job leaves nothing
// behind
class VaultArchiver : public QObject
{
    Q_OBJECT

public:
    // snapshotsDir and backupsDir hold every vault's snapshots and backups
    // (AppDirs::snapshots and AppDirs::backups). bufferStore is App's, which
    // outlives every Vault
    VaultArchiver(
        const PathKey& root,
        BufferStore* bufferStore,
        const Coco::Path& snapshotsDir,
        const Coco::Path& backupsDir,
        QObject* parentVault)
        : QObject(parentVault)
        , root_(root)
        , bufferStore_(bufferStore)
        , snapshotsDir_(snapshotsDir)
        , backupsDir_(backupsDir)
    {
        setup_();
    }

    ~VaultArchiver() override
    {
        TRACER;
        stopping_ = true;

        if (thread_) {
            thread_->wait();
        }
    }

    // Takes the vault's snapshot settings and works out when the next
    // snapshot is due. Nothing is due while they're off. A lower number to
    // keep applies at the next snapshot, so dragging its slider deletes
    // nothing
    void apply(const VaultConfig& config)
    {
        snapshotsEnabled_ = config.snapshotsEnabled();
        snapshotIntervalMs_ = qint64(config.snapshotInterval()) * 60 * 1000;
        snapshotsKept_ = config.snapshotsKept();
        scheduleSnapshot_();
    }

    // The vault moved, by Fernanda's doing (Vault::moveRoot). Its snapshots
    // from here on carry its new tag; those taken before stay where they are
    void setRoot(const PathKey& root)
    {
        if (root == root_) {
            return;
        }

        root_ = root;
        readLastSnapshot_();
        emit changed();
    }

    // Backs the vault up as soon as nothing is in the way: at once, or when
    // the running job ends or Git's hold is released. Asking again while one
    // waits or runs adds nothing
    void backUpNow()
    {
        if (backupWaiting_ || job_ == Job_::Backup) {
            return;
        }

        backupWaiting_ = true;
        startWaitingBackup_();
        emit changed();
    }

    [[nodiscard]] bool isSnapshotRunning() const noexcept
    {
        return job_ == Job_::Snapshot;
    }

    [[nodiscard]] bool isBackupRunning() const noexcept
    {
        return job_ == Job_::Backup;
    }

    // Asked for, and waiting for the running job or Git's hold
    [[nodiscard]] bool isBackupWaiting() const noexcept
    {
        return backupWaiting_;
    }

    // When the vault's newest snapshot was taken (epoch ms, to the second), or
    // 0 if it has none
    [[nodiscard]] qint64 lastSnapshotMs() const noexcept
    {
        return lastSnapshotMs_;
    }

    // Whether the last snapshot tried failed. Cleared by one that's taken or
    // finds nothing changed
    [[nodiscard]] bool lastSnapshotFailed() const noexcept
    {
        return lastSnapshotFailed_;
    }

    // When the last backup made since Fernanda started was made (epoch ms), or
    // 0 if none has been
    [[nodiscard]] qint64 lastBackupMs() const noexcept { return lastBackupMs_; }

    // Whether the last backup asked for failed. Cleared by the next that's
    // made or finds nothing changed
    [[nodiscard]] bool lastBackupFailed() const noexcept
    {
        return lastBackupFailed_;
    }

    // Whether the last backup asked for found nothing changed since the one
    // before it, and so made nothing
    [[nodiscard]] bool lastBackupUnchanged() const noexcept
    {
        return lastBackupUnchanged_;
    }

    // The folders every vault's snapshots and backups are in
    [[nodiscard]] Coco::Path snapshotsDir() const { return snapshotsDir_; }
    [[nodiscard]] Coco::Path backupsDir() const { return backupsDir_; }

signals:
    // A job started, waited, or finished, or the vault moved. Read the getters
    // for what changed
    void changed();

private:
    enum class Job_
    {
        None,
        Snapshot,
        Backup
    };

    PathKey root_;
    BufferStore* bufferStore_;
    Coco::Path snapshotsDir_;
    Coco::Path backupsDir_;

    bool snapshotsEnabled_ = false;
    qint64 snapshotIntervalMs_ =
        qint64(VaultConfig::DEFAULT_SNAPSHOT_INTERVAL) * 60 * 1000;
    int snapshotsKept_ = VaultConfig::DEFAULT_SNAPSHOTS_KEPT;

    qint64 lastSnapshotMs_ = 0;
    qint64 lastTryMs_ = 0;
    bool lastSnapshotFailed_ = false;

    // The last backup made since Fernanda started, which the next is compared
    // with. Kept only while Fernanda runs
    Coco::Path lastBackup_{};
    qint64 lastBackupMs_ = 0;
    qint64 runningBackupMs_ = 0;
    bool lastBackupFailed_ = false;
    bool lastBackupUnchanged_ = false;
    bool backupWaiting_ = false;

    // The running job's thread, and what it found. result_ is written on that
    // thread and read only once it has finished. stopping_ is read on it, and
    // set by a hold over the vault, or by the destructor
    Job_ job_ = Job_::None;
    QThread* thread_ = nullptr;
    VaultArchives::Result result_{};
    std::atomic<bool> stopping_{ false };

    Coco::Time::Delayer* snapshotTimer_ =
        Coco::Time::newDelayer(this, &VaultArchiver::onSnapshotDue_);

    void setup_()
    {
        readLastSnapshot_();

        connect(
            bufferStore_,
            &BufferStore::holdStarted,
            this,
            &VaultArchiver::onHoldStarted_);

        connect(
            bufferStore_,
            &BufferStore::holdReleased,
            this,
            &VaultArchiver::startWaitingBackup_);
    }

    void readLastSnapshot_()
    {
        auto vault_snapshots = VaultArchives::snapshots(snapshotsDir_, root_);
        lastSnapshotMs_ =
            vault_snapshots.isEmpty() ? 0 : vault_snapshots.last().takenAtMs;
    }

    // Fernanda's archive folders, left out of the vault's archives if the
    // vault holds them
    [[nodiscard]] QList<PathKey> leftOut_() const
    {
        return { PathKey::of(snapshotsDir_), PathKey::of(backupsDir_) };
    }

    // A job is running, or Git is rewriting files in the vault
    [[nodiscard]] bool isBusy_() const
    {
        return thread_ || bufferStore_->overlapsHold(root_);
    }

    // The next snapshot: an interval after the last try, at least
    // SNAPSHOT_MIN_DELAY_MS from now, and no more than an interval from now,
    // in case the clock was set back. With no try yet, that's as soon as the
    // least delay allows. While a job runs, its end schedules the next
    void scheduleSnapshot_()
    {
        snapshotTimer_->stop();

        if (!snapshotsEnabled_ || thread_) {
            return;
        }

        auto wait = lastTryMs_ + snapshotIntervalMs_ - Coco::Time::epoch();

        snapshotTimer_->start(
            int(qBound(
                qint64(SNAPSHOT_MIN_DELAY_MS),
                wait,
                snapshotIntervalMs_)));
    }

    void onSnapshotDue_()
    {
        auto taken_at = Coco::Time::epoch();
        lastTryMs_ = taken_at;

        if (isBusy_()) {
            DEBUG("Skipped a snapshot of {} while busy", root_.path());
            scheduleSnapshot_();
            return;
        }

        saveFirst_();

        start_(
            Job_::Snapshot,
            [root = root_,
             snapshots_dir = snapshotsDir_,
             taken_at,
             keep = snapshotsKept_,
             left_out = leftOut_(),
             this] {
                return VaultArchives::takeSnapshot(
                    root,
                    snapshots_dir,
                    taken_at,
                    keep,
                    left_out,
                    [this] { return stopping_.load(); });
            });
    }

    void startWaitingBackup_()
    {
        if (!backupWaiting_ || isBusy_()) {
            return;
        }

        backupWaiting_ = false;
        saveFirst_();
        runningBackupMs_ = Coco::Time::epoch();

        start_(
            Job_::Backup,
            [root = root_,
             backups_dir = backupsDir_,
             made_at = runningBackupMs_,
             last_backup = lastBackup_,
             left_out = leftOut_(),
             this] {
                return VaultArchives::makeBackup(
                    root,
                    backups_dir,
                    made_at,
                    last_backup,
                    left_out,
                    [this] { return stopping_.load(); });
            });
    }

    // Unsaved text in the vault goes to disk, so the archive holds it. A file
    // that can't be saved is archived as it is on disk; its buffer keeps the
    // text, and the store's own retries and rescue copies look after it
    void saveFirst_()
    {
        [[maybe_unused]] auto saved = bufferStore_->flushAtOrUnder(root_);
    }

    void start_(Job_ job, const std::function<VaultArchives::Result()>& work)
    {
        snapshotTimer_->stop();
        job_ = job;
        stopping_ = false;

        thread_ = QThread::create([this, work] { result_ = work(); });
        thread_->setParent(this);

        connect(
            thread_,
            &QThread::finished,
            this,
            &VaultArchiver::onJobFinished_);

        thread_->start();
        emit changed();
    }

    // A hold over the vault, a folder holding it, or one inside it stops the
    // running job, which may be reading the files Git is about to rewrite
    void onHoldStarted_(const PathKey& entry)
    {
        if (!thread_) {
            return;
        }

        if (entry.isAtOrUnder(root_) || root_.isAtOrUnder(entry)) {
            DEBUG("Stopping the running job on {} for Git", root_.path());
            stopping_ = true;
        }
    }

    void onJobFinished_()
    {
        thread_->deleteLater();
        thread_ = nullptr;

        auto job = std::exchange(job_, Job_::None);

        if (job == Job_::Snapshot) {
            onSnapshotFinished_();
        } else {
            onBackupFinished_();
        }

        emit changed();
        startWaitingBackup_();
        scheduleSnapshot_();
    }

    void onSnapshotFinished_()
    {
        switch (result_.outcome) {
        case VaultArchives::Outcome::Made:
            INFO("Took a snapshot of {}: {}", root_.path(), result_.archive);
            lastSnapshotFailed_ = false;
            break;
        case VaultArchives::Outcome::Unchanged:
            DEBUG("{} is unchanged since its last snapshot", root_.path());
            lastSnapshotFailed_ = false;
            break;
        case VaultArchives::Outcome::Failed:
            WARN("Failed to take a snapshot of {}!", root_.path());
            lastSnapshotFailed_ = true;
            break;
        case VaultArchives::Outcome::Stopped:
            break;
        }

        readLastSnapshot_();
    }

    void onBackupFinished_()
    {
        switch (result_.outcome) {
        case VaultArchives::Outcome::Made:
            INFO("Backed up {}: {}", root_.path(), result_.archive);
            lastBackup_ = result_.archive;
            lastBackupMs_ = runningBackupMs_;
            lastBackupFailed_ = false;
            lastBackupUnchanged_ = false;
            break;
        case VaultArchives::Outcome::Unchanged:
            DEBUG("{} is unchanged since its last backup", root_.path());
            lastBackupFailed_ = false;
            lastBackupUnchanged_ = true;
            break;
        case VaultArchives::Outcome::Failed:
            WARN("Failed to back up {}!", root_.path());
            lastBackupFailed_ = true;
            lastBackupUnchanged_ = false;
            break;
        case VaultArchives::Outcome::Stopped:
            backupWaiting_ = true;
            break;
        }
    }
};

} // namespace Fernanda
