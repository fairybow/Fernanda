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

#include <QObject>
#include <QThread>
#include <QtMinMax>
#include <QtTypes>

#include <Coco/Debug.h>
#include <Coco/Path.h>
#include <Coco/Time.h>

#include "core/CoreConstants.h"
#include "core/files/PathKey.h"
#include "core/vault/VaultArchives.h"
#include "core/vault/VaultConfig.h"

namespace Fernanda {

// A vault's snapshots, taken on a thread of their own
// (VaultArchives::takeSnapshot), so zipping a large vault doesn't hold up
// typing. Owned by the Vault, so a vault's snapshots are taken whether or not
// a window shows it: the Common Vault's files are edited from every window.
//
// The first snapshot is due SNAPSHOT_MIN_DELAY_MS after the vault opens, and
// each after it an interval after the last try. Nothing on disk is read to
// schedule them: a snapshot is skipped when the vault holds what its newest
// snapshot does, so opening the vault again, or leaving it idle, adds none.
// One runs at a time.
//
// A failure is logged and remembered (lastSnapshotFailed) until a snapshot is
// taken or finds nothing changed, and the next is due an interval later, as
// usual. Destroying the archiver stops a running snapshot and waits for its
// thread; a stopped snapshot leaves nothing behind
class VaultArchiver : public QObject
{
    Q_OBJECT

public:
    // snapshotsDir holds every vault's snapshots (AppDirs::snapshots)
    VaultArchiver(
        const PathKey& root,
        const Coco::Path& snapshotsDir,
        QObject* parentVault)
        : QObject(parentVault)
        , root_(root)
        , snapshotsDir_(snapshotsDir)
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

    [[nodiscard]] bool isRunning() const noexcept { return thread_ != nullptr; }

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

    // The folder every vault's snapshots are in
    [[nodiscard]] Coco::Path snapshotsDir() const { return snapshotsDir_; }

signals:
    // A snapshot started or finished, or the vault moved. Read the getters for
    // what changed
    void changed();

private:
    PathKey root_;
    Coco::Path snapshotsDir_;

    bool snapshotsEnabled_ = false;
    qint64 snapshotIntervalMs_ =
        qint64(VaultConfig::DEFAULT_SNAPSHOT_INTERVAL) * 60 * 1000;
    int snapshotsKept_ = VaultConfig::DEFAULT_SNAPSHOTS_KEPT;

    qint64 lastSnapshotMs_ = 0;
    qint64 lastTryMs_ = 0;
    bool lastSnapshotFailed_ = false;

    // The running snapshot's thread, and what it found. result_ is written on
    // that thread and read only once it has finished. stopping_ is read on it
    QThread* thread_ = nullptr;
    VaultArchives::Result result_{};
    std::atomic<bool> stopping_{ false };

    Coco::Time::Delayer* snapshotTimer_ =
        Coco::Time::newDelayer(this, &VaultArchiver::takeSnapshot_);

    void setup_() { readLastSnapshot_(); }

    void readLastSnapshot_()
    {
        auto vault_snapshots = VaultArchives::snapshots(snapshotsDir_, root_);
        lastSnapshotMs_ =
            vault_snapshots.isEmpty() ? 0 : vault_snapshots.last().takenAtMs;
    }

    // The next snapshot: an interval after the last try, at least
    // SNAPSHOT_MIN_DELAY_MS from now, and no more than an interval from now,
    // in case the clock was set back. With no try yet, that's as soon as the
    // least delay allows. While a snapshot runs, its end schedules the next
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

    void takeSnapshot_()
    {
        if (thread_) {
            DEBUG("A snapshot of {} is already running", root_.path());
            return;
        }

        snapshotTimer_->stop();

        auto taken_at = Coco::Time::epoch();
        lastTryMs_ = taken_at;

        thread_ = QThread::create([this,
                                   root = root_,
                                   snapshots_dir = snapshotsDir_,
                                   taken_at,
                                   keep = snapshotsKept_] {
            result_ = VaultArchives::takeSnapshot(
                root,
                snapshots_dir,
                taken_at,
                keep,
                [this] { return stopping_.load(); });
        });

        thread_->setParent(this);

        connect(
            thread_,
            &QThread::finished,
            this,
            &VaultArchiver::onSnapshotFinished_);

        thread_->start();
        emit changed();
    }

    void onSnapshotFinished_()
    {
        thread_->deleteLater();
        thread_ = nullptr;

        switch (result_.outcome) {
        case VaultArchives::Outcome::Taken:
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
        emit changed();
        scheduleSnapshot_();
    }
};

} // namespace Fernanda
