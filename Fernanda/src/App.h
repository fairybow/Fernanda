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

#include <utility>

#include <QAction>
#include <QApplication>
#include <QHash>
#include <QIcon>
#include <QList>
#include <QMessageBox>
#include <QSessionManager>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QThread>
#include <QWidget>

#include <Coco/Debug.h>
#include <Coco/Path.h>
#include <Coco/Time.h>

#include "LogView.h"
#include "core/app/ActionIds.h"
#include "core/app/AppActions.h"
#include "core/app/AppConfig.h"
#include "core/app/AppDirs.h"
#include "core/app/BundledFonts.h"
#include "core/app/CMakeMacroGuard.h"
#include "core/app/Clargs.h"
#include "core/app/Themes.h"
#include "core/app/Translations.h"
#include "core/app/VaultEntry.h"
#include "core/app/VaultOrder.h"
#include "core/dist/Msix.h"
#include "core/dist/Publication.h"
#include "core/dist/Updater.h"
#include "core/dist/Version.h"
#include "core/files/Io.h"
#include "core/files/PathKey.h"
#include "core/spell/SpellCheckers.h"
#include "core/vault/BufferStore.h"
#include "core/vault/Rescue.h"
#include "core/vault/Vault.h"
#include "core/vault/VaultName.h"
#include "ui/Style.h"
#include "ui/dialogs/BetaAlert.h"
#include "ui/dialogs/RescueNotice.h"
#include "ui/dialogs/SettingsNotice.h"
#include "ui/windows/ManageVaults.h"
#include "ui/windows/VaultWindow.h"

#if defined(Q_OS_WIN)
#    include "ui/windows/TitleBars.h"
#endif

namespace Fernanda {

using namespace Qt::StringLiterals;

class App : public QApplication
{
    Q_OBJECT

public:
    App(int& argc, char** argv)
        : QApplication(argc, argv)
    {
        setup_();
    }

    // The store is App's child, so it outlives App's own destructor: Qt cuts
    // a receiver's connections only in ~QObject, and windows closing in
    // ~QApplication, after this, can still make the store emit. Its signals
    // must not reach slots of an App no longer of its type
    ~App() override
    {
        TRACER;
        disconnect(bufferStore_, nullptr, this, nullptr);
    }

    void init()
    {
        if (initialized_) {
            return;
        }

        // TODO: Open vaults and files passed as arguments
        auto args = arguments();

        initDebug_(args);

        // Before any window: a view built during session restore asks for a
        // bundled family (the default text font, Literata) as it's made, and
        // after logging so a font that fails to load is reported
        BundledFonts::registerFonts();

        // Before any window, which asks for its vault's themes as it's made,
        // and after logging, so a mistake in a theme is reported
        themes_.load();

        // Before any window too: a text view asks for its vault's dictionary
        // as it's made
        SpellCheckers::installBundled(AppDirs::dictionaries());

        // fernanda.json is machine-local; a missing file (first run) leaves
        // every value at its AppDirs default. Loaded before the Common Vault,
        // which it names
        appConfig_.load();

        // Before any text is made, App's actions included, since text is
        // translated as it's made. The language comes from fernanda.json
        translations_.install(appConfig_.language());
        checkAppSettings_();
        buildActions_();

        initCommonVault_();
        restoreSessionOrShowManageVaults_();
        maybeShowBetaAlert_();
        maybeShowLastExitRescues_();

        // The Store updates its own version, and allows no other way to
        // update, so the Store version never checks. The setting is left as it
        // was, for a downloaded version sharing fernanda.json
        if (!Msix::runsFromPackage()) {
            updater_.start(
                appConfig_.checksForUpdates(),
                appConfig_.dismissedUpdate());
        }

        initialized_ = true;
        DEBUG(this, "Initialized");
        DEBUG("Version: {}", applicationVersion());
    }

    // Build the vaults list on demand from the persisted recents: the single
    // source both surfaces read — ManageVaults' recents column directly, each
    // VaultSwitcher through a provider App threads down. name, missing, and
    // isCommon are derived here, once, rather than in each surface: name is the
    // folder's own name, missing is a stat (a recents path can point at a
    // folder since moved or deleted). Fresh each call — the list is short and
    // the surfaces rebuild on vaultsChanged / menu aboutToShow, so nothing to
    // cache
    [[nodiscard]] QList<VaultEntry> vaultEntries() const
    {
        const auto recents = appConfig_.recentVaults();

        // The Common Vault's root as its live Vault has it. With no Common
        // Vault it's an empty key, which no row matches — readVaults_ skips
        // blank-path records, and an empty key is never taken for a match
        // below
        const auto common_key =
            commonVault_ ? commonVault_->rootKey() : PathKey{};

        QList<VaultEntry> entries{};
        entries.reserve(recents.size());

        // open comes from openVaults_, not the disk: a recents path is open
        // while a window holds it. ManageVaults disables a row's remove while
        // its vault is open. Built fresh on each call, and the surfaces rebuild
        // on vaultsChanged, which fires on opens and closes.
        //
        // open doesn't mean a live Vault exists on the root. For a project
        // vault the two coincide, but the App-owned Common Vault outlives its
        // windows, so a closed Common Vault row still has a live Vault. That's
        // why isCommon is its own field, not inferred from open
        for (const auto& root : recents) {
            auto key = PathKey::of(root);

            entries << VaultEntry{ root,
                                   vaultName(root),
                                   !root.exists(),
                                   openVaults_.contains(key),
                                   !key.isEmpty() && key == common_key };
        }

        return entries;
    }

    // Whether the app quit to start again (the General page's Relaunch). Read
    // by main once the event loop has returned, after every window has closed
    // and saved
    [[nodiscard]] bool restartRequested() const noexcept
    {
        return restartRequested_;
    }

signals:
    // The vaults list OR its derived open-state changed — a vault opened,
    // closed, removed, renamed, or moved. A live ManageVaults rebuilds its
    // recents column and re-evaluates its per-row gates (remove-from-list
    // greys while a vault is open); the VaultSwitcher menus rebuild on
    // aboutToShow instead, so they don't need this. Fired from
    // onOpenOrMakeVaultRequested_ (after save) on open, from
    // onVaultWindowDestroyed_ on close, from onForgetVaultRequested_ on
    // remove, from setCommonVault_, and from followVaults_ when a rename or
    // move, in a vault's tree or in Manage Vaults, takes known vaults' folders
    // with it
    void vaultsChanged();

public slots:
    void onRelaunch([[maybe_unused]] const QStringList& args)
    {
        // TODO: Hand a relaunch's arguments to the running instance; remove
        // [[maybe_unused]]
    }

private:
    bool initialized_ = false;

    // Set by the graceful-exit handlers before they save the open set, and read
    // by onVaultWindowDestroyed_ so the teardown that follows doesn't clear the
    // very flags we just persisted
    bool quitting_ = false;

    // Set by onRestartRequested_ for main to read. Not to be confused with
    // onRelaunch, which is a second launch handing its arguments to this one
    bool restartRequested_ = false;

    // Set while checkVaultFolders_ has its message up, so switching away and
    // back meanwhile doesn't run the check again and stack a second box
    bool checkingVaultFolders_ = false;

    // Set when checkVaultFolders_ was held off by a nested event loop, so the
    // check runs when focus next moves (focusWindowChanged), as it does when a
    // dialog closes
    bool vaultFolderCheckPending_ = false;

    // Rescue copies the store made on its own account (onStoreRescued_) and
    // hasn't told the user about yet, shown together on the next tick, or
    // recorded for the next launch if Fernanda is quitting
    QList<Rescue> pendingRescues_{};
    bool rescueNoticeScheduled_ = false;

    // What there is to tell the user about settings files that couldn't be
    // read (SettingsNotice), shown together on the next tick
    QStringList pendingSettingsNotices_{};

    struct OpenVault_
    {
        Vault* vault = nullptr;
        Ui::VaultWindow* vaultWindow = nullptr;
    };

    AppConfig appConfig_{};
    Ui::ManageVaults* manageVaults_ = nullptr;

    // Every open file's buffer, for every vault and window. Made before any
    // Vault, which is given it, and a child of App, so it outlives every
    // window and every view of its buffers
    BufferStore* bufferStore_ =
        new BufferStore(AppDirs::rescueCopies(), AppDirs::recovery(), this);

    Vault* commonVault_ = nullptr;

    // Keyed by each vault's root as a PathKey, so every spelling of one folder
    // finds the one entry, letter case included where the platform ignores it
    QHash<PathKey, OpenVault_> openVaults_{};

    // The actions App owns and every window merely displays. Minted and
    // connected in buildActions_, filed under the ids the windows adopt them
    // by, and handed to each window at construction. Parented to App, so they
    // outlive every window
    AppActions appActions_{};

    // Every spelling dictionary in use, loaded once and shared by every
    // window. Windows borrow it; App outlives them all
    SpellCheckers spellCheckers_{ AppDirs::dictionaries() };

    // The custom themes, shipped and the user's, read once and shared by every
    // window. Windows borrow it; App outlives them all
    Themes themes_{ Coco::Path(":/themes"), AppDirs::themes() };

    // Whether a newer Fernanda has been released. Windows show what it found;
    // App saves its settings
    Updater updater_{};

    // The interface language. Installed in init; the General page changes the
    // setting, which App saves
    Translations translations_{};

    static void raiseWindow_(QWidget* window)
    {
        window->isMinimized() ? window->showNormal() : window->show();
        window->raise();
        window->activateWindow();
    }

    // A vault folder as App keys it: resolved through symlinks, so one folder
    // reached two ways is one Vault, and every file key made under it starts
    // from the same spelling. A folder that isn't there yet can't be resolved,
    // and is only normalized. Either way it's spelled as PathKey spells paths
    [[nodiscard]] static Coco::Path resolvedRoot_(const Coco::Path& root)
    {
        auto resolved = root.canonical();
        return PathKey::of(resolved.isEmpty() ? root : resolved).path();
    }

    void setup_()
    {
        // NB: Logging will not work in this function! (It's initialized in
        // App::init, called after construction)

        setOrganizationName(PUB_AUTHOR_QSTRING);
        setOrganizationDomain(PUB_DOMAIN_QSTRING);
        setApplicationName(PUB_APP_NAME_QSTRING);
        setApplicationVersion(VERSION_FULL_QSTRING);
        setDesktopFileName(PUB_APP_ID_QSTRING); // Wayland app_id → .desktop

#if defined(Q_OS_UNIX) && !defined(Q_OS_MACOS)

        // NB: Windows takes its window icon from IDI_ICON1 (Fernanda.rc) and
        // macOS from the bundle's icns; X11 has neither
        QIcon icon{};

        for (auto size : { 16, 22, 24, 32, 48, 64, 128, 256, 512 }) {
            icon.addFile(u":/icons/Fernanda-%1.png"_s.arg(size));
        }

        setWindowIcon(icon);

#endif

        // Before any window, so every widget is made in Fernanda's style. It
        // replaces whatever style a -style argument asked for
        setStyle(new Ui::Style);

#if defined(Q_OS_WIN)
        new Ui::TitleBars(this);
#endif

        // Fernanda's own menus have no icons. Qt's, in every box to type in, do
        setAttribute(Qt::AA_DontShowIconsInMenus);

        setQuitOnLastWindowClosed(false);

        connect(this, &App::aboutToQuit, this, &App::onAboutToQuit_);

        connect(
            this,
            &App::commitDataRequest,
            this,
            &App::onCommitDataRequest_);

        connect(
            this,
            &App::applicationStateChanged,
            this,
            &App::onApplicationStateChanged_);

        // A folder check held off by a nested event loop is retried when
        // focus next moves (checkVaultFolders_ says why it waits)
        connect(this, &App::focusWindowChanged, this, [this] {
            if (vaultFolderCheckPending_) {
                checkVaultFolders_();
            }
        });

        // Vaults follow a rename or move at once (followVaults_ says why); a
        // trash is handled a tick later (onVaultFoldersTrashed_ says why)
        connect(
            bufferStore_,
            &BufferStore::entryRelocated,
            this,
            &App::followVaults_);

        connect(
            bufferStore_,
            &BufferStore::entryRemoved,
            this,
            [this](const PathKey& entry) {
                Coco::Time::onNextTick(this, [this, entry] {
                    onVaultFoldersTrashed_(entry);
                });
            });

        connect(
            bufferStore_,
            &BufferStore::rescued,
            this,
            &App::onStoreRescued_);

        connect(
            &updater_,
            &Updater::settingsChanged,
            this,
            &App::onUpdaterSettingsChanged_);

        connect(
            &translations_,
            &Translations::settingChanged,
            this,
            &App::onLanguageChanged_);
    }

    // Wire the App-owned actions, from init, once the translators are in. One
    // connect each, for the whole program: a window adopts these pointers to
    // display them and to bind their shortcuts, and never relays a triggered
    // signal back up. Adding one here is all it takes — every window adopts the
    // set wholesale.
    //
    // Quit must route through the graceful close path, which can still REFUSE
    // on a failed write — onQuitRequested_ does that; qApp->quit() would skip
    // it. Ctrl+Q explicitly rather than QKeySequence::Quit, which is empty on
    // Windows. A shortcut only fires once its action is on a widget, which
    // adoptAction does, so these are inert until a window exists — which is
    // correct
    void buildActions_()
    {
        auto* quit = new QAction(tr("Quit"), this);
        quit->setShortcut(QKeySequence(u"Ctrl+Q"_s));
        connect(quit, &QAction::triggered, this, &App::onQuitRequested_);
        appActions_.insert(ActionIds::APP_QUIT, quit);

        auto* manage_vaults = new QAction(tr("Manage Vaults"), this);
        connect(
            manage_vaults,
            &QAction::triggered,
            this,
            &App::openManageVaults_);
        appActions_.insert(ActionIds::APP_MANAGE_VAULTS, manage_vaults);

        auto* restart = new QAction(tr("Relaunch"), this);
        connect(restart, &QAction::triggered, this, &App::onRestartRequested_);
        appActions_.insert(ActionIds::APP_RESTART, restart);
    }

    void initDebug_(const QStringList& args)
    {
        auto verbose = APP_DEBUG || args.contains(Clargs::VERBOSE);
        Coco::Debug::init(verbose, AppDirs::logs(), PUB_APP_NAME_STRING);

        if (APP_DEBUG || args.contains(Clargs::LOG_VIEW)) {
            auto log_view = new LogView;
            log_view->show();
        }
    }

    // The Common Vault, if there is one. The first run sets one up, made at
    // AppDirs::defaultCommonVault; after that there is one only while the
    // user has one set. A set one whose folder is gone is unset, and stays
    // unset until the user sets another: the folder was deleted or moved
    // outside Fernanda, and where it went can't be known. Its record stays,
    // listed as missing
    void initCommonVault_()
    {
        if (!appConfig_.isCommonVaultSetUp()) {
            appConfig_.setCommonVaultPath(
                resolvedRoot_(AppDirs::defaultCommonVault()));
            appConfig_.save();
        }

        auto path = appConfig_.commonVaultPath();
        if (path.isEmpty()) {
            return;
        }

        auto root = resolvedRoot_(path);

        if (!root.isDir()) {
            INFO("Common Vault folder {} is gone; unsetting it", root);
            appConfig_.setCommonVaultPath({});
            appConfig_.save();
            return;
        }

        commonVault_ = makeVault_(root);
    }

    // Every Vault is made here, so a vault whose settings couldn't be read is
    // told about however it was opened
    [[nodiscard]] Vault* makeVault_(const Coco::Path& root)
    {
        auto* vault = new Vault(
            root,
            bufferStore_,
            AppDirs::snapshots(),
            AppDirs::backups(),
            this);

        if (auto files = vault->config().unreadFiles(); !files.isEmpty()) {
            addSettingsNotice_(
                SettingsNotice::vaultSettingsUnread(root, files));
        }

        return vault;
    }

    void checkAppSettings_()
    {
        if (auto file = appConfig_.damagedFile(); !file.isEmpty()) {
            addSettingsNotice_(SettingsNotice::appSettingsReplaced(file));
        }

        if (auto file = appConfig_.unreadFile(); !file.isEmpty()) {
            addSettingsNotice_(SettingsNotice::appSettingsUnread(file));
        }
    }

    // Shown a tick later, once the window being opened is up, and with whatever
    // else is found by then: a launch opens several vaults at once
    void addSettingsNotice_(const QString& text)
    {
        pendingSettingsNotices_ << text;

        if (pendingSettingsNotices_.size() > 1) {
            return;
        }

        Coco::Time::onNextTick(this, [this] {
            SettingsNotice::open(std::exchange(pendingSettingsNotices_, {}));
        });
    }

    // Reopen every vault marked open whose folder still exists, oldest-used
    // first, so the most recent lands in front. open alone decides: it's set on
    // opening and cleared on closing, except for the last window or a quit, so
    // this reopens what was up at the last exit. Any existing folder is a valid
    // vault; a moved or deleted one is skipped. Each goes through
    // onOpenOrMakeVaultRequested_, and none is open yet, so none returns early.
    // When none qualifies (a fresh install, or every folder gone), the picker
    // shows instead of a guess
    void restoreSessionOrShowManageVaults_()
    {
        auto opened = false;

        for (const auto& root : appConfig_.openVaultPaths()) {
            if (!root.exists()) {
                continue;
            }

            onOpenOrMakeVaultRequested_(root);
            opened = true;
        }

        if (!opened) {
            openManageVaults_();
        }
    }

    // The beta warning, unless this version's was muted
    // (AppConfig::betaAlertMutedFor). A stable build has none
    void maybeShowBetaAlert_()
    {
        if (!VERSION_IS_PRERELEASE ||
            appConfig_.betaAlertMutedFor() == VERSION_FULL_QSTRING) {
            return;
        }

        BetaAlert::open([this] {
            appConfig_.setBetaAlertMutedFor(VERSION_FULL_QSTRING);
            appConfig_.save();
        });
    }

    // Rescue copies made as Fernanda last closed. Cleared as soon as shown, so
    // they're told once
    void maybeShowLastExitRescues_()
    {
        auto folders = appConfig_.unseenRescueFolders();
        auto failures = appConfig_.unseenRescueFailures();

        if (folders.isEmpty() && failures.isEmpty()) {
            return;
        }

        appConfig_.clearUnseenRescues();
        appConfig_.save();

        RescueNotice::openForLastExit(folders, failures);
    }

    // The store made copies on its own account, or couldn't
    // (BufferStore::rescued says when). Copies made in one pass (a deleted
    // folder's files, say) arrive one by one, so they're gathered and told in
    // one message a tick later. While quitting, they wait for onAboutToQuit_ to
    // record them for the next launch; a quit a window refuses tells them then
    void onStoreRescued_(const Rescue& rescue)
    {
        pendingRescues_ << rescue;

        if (!quitting_) {
            maybeScheduleRescueNotice_();
        }
    }

    // Over the active window, if any, a tick after the first copies arrive;
    // nothing when one is already scheduled or no copies wait. The message is
    // opened, not run, so it starts no event loop wherever the copies were
    // made. With no window left
    // (the last vault window's close is starting the quit), the copies wait
    // for onAboutToQuit_, rather than show in a box the quit takes away
    void maybeScheduleRescueNotice_()
    {
        if (rescueNoticeScheduled_ || pendingRescues_.isEmpty()) {
            return;
        }

        rescueNoticeScheduled_ = true;

        Coco::Time::onNextTick(this, [this] {
            rescueNoticeScheduled_ = false;

            if (quitting_ || pendingRescues_.isEmpty() ||
                (openVaults_.isEmpty() && !manageVaults_)) {
                return;
            }

            RescueNotice::openForRescues(
                activeWindow(),
                std::exchange(pendingRescues_, {}));
        });
    }

    // At quit and logout, after the final flush: copy whatever is still
    // unsaved, and record it, with every copy not yet told, for the next
    // launch. The caller saves fernanda.json
    void rescueForNextLaunch_()
    {
        pendingRescues_ << bufferStore_->rescueAll();

        for (const auto& rescue : std::exchange(pendingRescues_, {})) {
            if (!rescue.folder.isEmpty()) {
                appConfig_.addUnseenRescueFolder(rescue.folder);
            }

            for (const auto& key : rescue.failed) {
                appConfig_.addUnseenRescueFailure(key.path());
            }
        }
    }

    void openManageVaults_()
    {
        if (manageVaults_) {
            raiseWindow_(manageVaults_);
            return;
        }

        // Two live providers, read at click/refresh time rather than
        // snapshotted: the create/open MRU dir, and the MRO vaults list.
        // ManageVaults can outlive a vault open, so both must reflect App's
        // current state. Rename comes here too, so every vault's folder is
        // renamed the one way. The list starts in the order last chosen
        manageVaults_ = new Ui::ManageVaults(
            [this] { return appConfig_.newVaultMruDir(); },
            [this] { return vaultEntries(); },
            [this](const Coco::Path& oldRoot, const Coco::Path& newRoot) {
                return renameVaultFolder_(oldRoot, newRoot);
            },
            appConfig_.vaultOrder(),
            appActions_.value(ActionIds::APP_QUIT));

        connect(
            manageVaults_,
            &Ui::ManageVaults::openOrMakeVaultRequested,
            this,
            &App::onOpenOrMakeVaultRequested_);

        // Per-row actions on the recents column route back here:
        // remove-from-list, and setting or unsetting the Common Vault, are
        // registry edits App owns
        connect(
            manageVaults_,
            &Ui::ManageVaults::forgetVaultRequested,
            this,
            &App::onForgetVaultRequested_);

        connect(
            manageVaults_,
            &Ui::ManageVaults::commonVaultSetRequested,
            this,
            &App::setCommonVault_);

        connect(
            manageVaults_,
            &Ui::ManageVaults::commonVaultUnsetRequested,
            this,
            [this] { setCommonVault_({}); });

        connect(
            manageVaults_,
            &Ui::ManageVaults::vaultOrderChanged,
            this,
            &App::onVaultOrderChanged_);

        connect(
            manageVaults_,
            &QObject::destroyed,
            this,
            &App::onManageVaultsDestroyed_);

        // Keep a picker left open in sync when the list changes under it — a
        // vault opened from a CLI arg, removed via a row action, or renamed or
        // moved (followVaults_). onOpenOrMakeVaultRequested_ emits
        // vaultsChanged after each committed open; manageVaults_ as the
        // receiver auto-disconnects when it's destroyed
        connect(
            this,
            &App::vaultsChanged,
            manageVaults_,
            &Ui::ManageVaults::refreshRecents);

        manageVaults_->show();
    }

    // The final-save sweep for every teardown that isn't a window close —
    // aboutToQuit and OS logout — and for focus loss: every buffer, then every
    // vault's pending settings and writing history. The flush skips buffers
    // already matching disk, so calling this after the while-typing autosave
    // already caught everything is a cheap no-op. Failures can't be refused
    // here (unlike a window close), so the failure list is discarded — the
    // store already logged them and left the buffers dirty
    void flushAll_()
    {
        bufferStore_->flush();

        for (auto& entry : openVaults_) {
            if (entry.vault) {
                entry.vault->saveConfigNow();
                entry.vault->saveHistoryNow();
            }
        }

        if (commonVault_) {
            commonVault_->saveConfigNow();
            commonVault_->saveHistoryNow();
        }
    }

    void reloadFolderOrders_()
    {
        for (auto& entry : openVaults_) {
            if (entry.vault) {
                entry.vault->treeModel()->reloadOrders();
            }
        }

        if (commonVault_) {
            commonVault_->treeModel()->reloadOrders();
        }
    }

    // A vault's folder was deleted or moved outside Fernanda. The user contract
    // is "don't do that", so nothing follows the folder. An open vault's window
    // closes, the Common Vault's own included: its files are gone, so nothing
    // flushes (unsaved text is copied to the rescue folder as each buffer is
    // dropped), and its workspace isn't saved, since a missing root is never
    // recreated.
    // A Common Vault whose folder went is unset, as where it went can't be
    // known. One message comes first, as closing the last window quits.
    //
    // Runs when Fernanda is activated again, back from the file manager. The
    // watchers can't be relied on: on Windows, Fernanda's own watches often
    // stop Explorer taking the folder at all, and whether a folder's own
    // removal is reported varies by platform
    void checkVaultFolders_()
    {
        if (checkingVaultFolders_) {
            return;
        }

        // Closing a window while a nested event loop runs (a dialog's exec(), a
        // drag) deletes it with that loop still on its stack: the deferred
        // delete runs in the loop it was posted from, and takes the window's
        // children with it, a dialog on the stack included. Modality doesn't
        // help, since activation still arrives. So the check waits until only
        // the main loop runs. If focus moves while the closing dialog's loop
        // is still unwinding, the check waits for the next activation instead
        if (QThread::currentThread()->loopLevel() > 1) {
            vaultFolderCheckPending_ = true;
            return;
        }

        vaultFolderCheckPending_ = false;

        // A window already closed by an earlier pass is hidden but stays in
        // openVaults_ until its deferred delete runs, and an activation can
        // land in between — skip it, or it'd be announced twice
        QList<PathKey> missing_roots{};
        for (auto it = openVaults_.constBegin(); it != openVaults_.constEnd();
             ++it) {
            auto* window = it.value().vaultWindow;
            if (!it.key().path().isDir() && window && window->isVisible()) {
                missing_roots << it.key();
            }
        }

        const auto common_key =
            commonVault_ ? commonVault_->rootKey() : PathKey{};
        auto common_missing = commonVault_ && !common_key.path().isDir();

        if (missing_roots.isEmpty() && !common_missing) {
            return;
        }

        QStringList lines{};
        for (const auto& root : missing_roots) {
            if (root == common_key) {
                continue; // named below, with what happens next
            }

            lines << tr("The folder for vault \"%1\" was moved or deleted "
                        "outside %2, so its window will close.")
                         .arg(vaultName(root.path()), PUB_APP_NAME_QSTRING);
        }

        if (common_missing) {
            lines << tr("The Common Vault's folder, \"%1\", was moved or "
                        "deleted outside %2. There is no Common Vault until "
                        "you set one in Manage Vaults.")
                         .arg(
                             vaultName(common_key.path()),
                             PUB_APP_NAME_QSTRING);
        }

        closeVaultsWithoutFolders_(
            tr("Vault Folder Missing"),
            lines,
            missing_roots,
            common_missing);
    }

    // A rename or move took entry to newEntry, from a Vault or from Manage
    // Vaults (renameVaultFolder_). Vaults nest, so entry may be or hold vault
    // folders, the Common Vault's included. Each vault follows its folder, and
    // its window stays open; a case-only change, where case is ignored, is
    // followed the same way.
    //
    //   - Every known vault's record at or under entry takes the new path, open
    //     or not, keeping its recents place and open flag.
    //   - Every live Vault there (the Common Vault, and each with a window)
    //     moves (Vault::moveRoot); its tree and the windows' copies of its root
    //     follow through rootMoved.
    //   - openVaults_ is keyed again, since a QHash keeps the key an entry was
    //     inserted with.
    //   - AppConfig's Common Vault path follows, for the next launch.
    //
    // Runs as soon as the store announces the move, before anything else
    // reacts: each window checks its relocated tabs a tick later
    // (VaultWindow::makeView_), and their files must be in the moved vaults by
    // then or the tabs close. No event loop runs in between, so no window can
    // be activated (which records a vault's use by its root's path) while its
    // record and root disagree
    void followVaults_(const PathKey& entry, const PathKey& newEntry)
    {
        auto changed = false;

        for (const auto& root : appConfig_.recentVaults()) {
            auto key = PathKey::of(root);

            if (key.isAtOrUnder(entry)) {
                appConfig_.renameVault(
                    root,
                    key.rebased(entry, newEntry).path());
                changed = true;
            }
        }

        auto move = [&entry, &newEntry](Vault* vault) {
            auto key = vault->rootKey();

            if (!key.isAtOrUnder(entry)) {
                return false;
            }

            vault->moveRoot(key.rebased(entry, newEntry));
            return true;
        };

        if (commonVault_ && move(commonVault_)) {
            appConfig_.setCommonVaultPath(commonVault_->root());
            changed = true;
        }

        QList<PathKey> moved{};

        for (auto it = openVaults_.constBegin(); it != openVaults_.constEnd();
             ++it) {
            auto* vault = it.value().vault;

            if (!vault) {
                continue;
            }

            if (vault != commonVault_) {
                move(vault);
            }

            if (it.key().path() != vault->root()) {
                moved << it.key();
            }
        }

        for (const auto& key : moved) {
            auto open_vault = openVaults_.take(key);
            openVaults_.insert(open_vault.vault->rootKey(), open_vault);
        }

        if (changed) {
            appConfig_.save();
            emit vaultsChanged();
        }
    }

    // Manage Vaults' rename of a vault's folder, in place. No Vault does it,
    // since the vault may not be open, so it's done here as a Vault does its
    // own (Vault::relocate_): the store lets go of every watch inside the
    // folder, every buffer's and every tree's (once any buffer left at the new
    // place has made way), then the folder is renamed, and then the store moves
    // every tree's row and every buffer, and announces the move. From there
    // it's any other move of a folder holding vaults: the vault's record, and
    // its Vault if it's open or the Common Vault, follow it (followVaults_). On
    // failure the watches come back and nothing else changes
    bool
    renameVaultFolder_(const Coco::Path& oldRoot, const Coco::Path& newRoot)
    {
        auto old_key = PathKey::of(oldRoot);
        auto new_key = PathKey::of(newRoot);

        if (!bufferStore_->discardGoneAtOrUnder(new_key)) {
            WARN(
                "Renaming {} refused — unsaved text at {} can't be copied!",
                oldRoot,
                newRoot);
            return false;
        }

        bufferStore_->unwatchAtOrUnder(old_key);

        if (!Io::rename(oldRoot, newRoot)) {
            bufferStore_->rewatchAtOrUnder(old_key);

            WARN("Failed to rename vault folder {} to {}!", oldRoot, newRoot);
            return false;
        }

        bufferStore_->applyRelocation(old_key, new_key);

        INFO("Renamed vault folder {} -> {}", oldRoot, newRoot);
        return true;
    }

    // The in-app twin of checkVaultFolders_: a Vault's trash of entry took
    // other vaults' folders with it. Vaults nest, so a folder inside one vault
    // may hold another vault's folder, or the Common Vault's. Each is handled
    // as a folder deleted outside Fernanda: a vault's window closes, and a
    // Common Vault whose folder went is unset. Only the message differs,
    // saying the folder went to the trash. Called a tick after BufferStore
    // announces the trash, so the Vault and the window that acted have
    // finished before any window closes
    void onVaultFoldersTrashed_(const PathKey& entry)
    {
        const auto common_key =
            commonVault_ ? commonVault_->rootKey() : PathKey{};

        QList<PathKey> roots{};
        QStringList lines{};

        for (auto it = openVaults_.constBegin(); it != openVaults_.constEnd();
             ++it) {
            const auto& root = it.key();
            auto* window = it.value().vaultWindow;

            if (!window || !window->isVisible() || !root.isAtOrUnder(entry) ||
                root.path().isDir()) {
                continue;
            }

            roots << root;

            if (root == common_key) {
                continue; // named below, with what happens next
            }

            lines << tr("The folder for vault \"%1\" was moved to the trash, "
                        "so its window will close.")
                         .arg(vaultName(root.path()));
        }

        auto common_gone = commonVault_ && common_key.isAtOrUnder(entry) &&
                           !common_key.path().isDir();

        if (common_gone) {
            lines << tr("The Common Vault's folder, \"%1\", was moved to the "
                        "trash. There is no Common Vault until you set one in "
                        "Manage Vaults.")
                         .arg(vaultName(common_key.path()));
        }

        if (lines.isEmpty()) {
            return;
        }

        closeVaultsWithoutFolders_(
            tr("Vault Folder Deleted"),
            lines,
            roots,
            common_gone);
    }

    // Say in one message what happened, then close the window of each vault
    // in roots and, when unsetCommon, unset the Common Vault. The message
    // comes before anything closes, because closing the last window starts
    // the quit. checkingVaultFolders_ is set while it's up, so switching away
    // and back meanwhile doesn't run checkVaultFolders_ and stack a second one
    void closeVaultsWithoutFolders_(
        const QString& title,
        const QStringList& lines,
        const QList<PathKey>& roots,
        bool unsetCommon)
    {
        checkingVaultFolders_ = true;

        QMessageBox::warning(nullptr, title, lines.join(u"\n\n"_s));

        // Looked up again after the message: the box ran an event loop. Each
        // close runs the window's ordinary closeEvent, then WA_DeleteOnClose
        // and onVaultWindowDestroyed_ — which quits if it was the last
        for (const auto& root : roots) {
            if (auto it = openVaults_.constFind(root);
                it != openVaults_.constEnd() && it.value().vaultWindow) {
                it.value().vaultWindow->close();
            }
        }

        if (unsetCommon) {
            setCommonVault_({});
        }

        checkingVaultFolders_ = false;
    }

    // Make the vault at root the Common Vault, for every window, or have none
    // when root is empty. One Vault per folder: a vault open in a window is
    // that window's Vault, and becomes the Common Vault as it is. The old one
    // stays with its window, if it has one, as an ordinary vault; else it's
    // deleted, once every window has let it go. Each window replaces its
    // drawer and looks at its tabs again (VaultWindow::setCommonVault)
    void setCommonVault_(const Coco::Path& root)
    {
        auto* old_vault = commonVault_;
        Vault* new_vault = nullptr;

        if (!root.isEmpty()) {
            auto resolved = resolvedRoot_(root);
            auto key = PathKey::of(resolved);

            if (old_vault && old_vault->rootKey() == key) {
                return;
            }

            if (!resolved.isDir()) {
                WARN("Can't set {} as the Common Vault: no folder!", resolved);
                return;
            }

            if (auto it = openVaults_.constFind(key);
                it != openVaults_.constEnd()) {
                new_vault = it.value().vault;
            } else {
                new_vault = makeVault_(resolved);
            }
        } else if (!old_vault) {
            return;
        }

        commonVault_ = new_vault;
        appConfig_.setCommonVaultPath(
            new_vault ? new_vault->root() : Coco::Path{});
        appConfig_.save();

        for (const auto& open_vault : openVaults_) {
            if (open_vault.vaultWindow) {
                open_vault.vaultWindow->setCommonVault(commonVault_);
            }
        }

        if (old_vault && !hasWindow_(old_vault)) {
            freeKeptBuffersOf_(old_vault->rootKey());
            old_vault->deleteLater();
        }

        emit vaultsChanged();
    }

    // A vault is going away, so the store frees its kept closed buffers
    // (BufferStore::freeKeptAtOrUnder), but not those inside a vault still
    // open or the Common Vault: vaults nest. On the next tick, once the
    // closing window's views are gone, since each one's buffer joins the kept
    // list as its view goes, and a window's destroyed comes before its
    // children are deleted. The vaults still open are read then, too
    void freeKeptBuffersOf_(const PathKey& root)
    {
        Coco::Time::onNextTick(this, [this, root] {
            QList<PathKey> open_roots{};

            for (const auto& open_vault : openVaults_) {
                if (open_vault.vault) {
                    open_roots << open_vault.vault->rootKey();
                }
            }

            if (commonVault_) {
                open_roots << commonVault_->rootKey();
            }

            bufferStore_->freeKeptAtOrUnder(root, open_roots);
        });
    }

    [[nodiscard]] bool hasWindow_(const Vault* vault) const
    {
        for (const auto& open_vault : openVaults_) {
            if (open_vault.vault == vault) {
                return true;
            }
        }

        return false;
    }

    // The workspace twin of flushAll_: the exit paths that DON'T run each
    // window's closeEvent — a multi-window quit, an OS logout — still need
    // every open window's workspace.json written. saveWorkspaceNow flushes each
    // window's pending debounce synchronously. In the ordinary single-window
    // path this iterates nothing (the window already saved and left openVaults_
    // via its closeEvent), as flushAll_ reduces to the buffers no window
    // flushed
    void saveAllWorkspaces_()
    {
        for (auto& entry : openVaults_) {
            if (entry.vaultWindow) {
                entry.vaultWindow->saveWorkspaceNow();
            }
        }
    }

    // requestedRoot is resolved first, so the known-vaults list records one
    // spelling per folder, and the open-vaults map and the common-root check
    // below compare keys, so any spelling of an open folder finds it
    void onOpenOrMakeVaultRequested_(const Coco::Path& requestedRoot)
    {
        auto vaultRoot = resolvedRoot_(requestedRoot);
        auto root_key = PathKey::of(vaultRoot);

        if (auto it = openVaults_.constFind(root_key);
            it != openVaults_.constEnd()) {
            raiseWindow_(it.value().vaultWindow);
            return;
        }

        // One Vault per root. The common root opened as its own window reuses
        // App's common Vault rather than building a second over the same
        // folder, which would split the folder's settings and dictionary
        // between two objects. With one Vault this window's vault_ IS its
        // commonVault_, and every "is this the Common Vault?" question
        // downstream — the Sidebar's drawer, the FileSwitcher's second listing,
        // the tab indicator — answers itself
        auto* vault = (commonVault_ && root_key == commonVault_->rootKey())
                          ? commonVault_
                          : makeVault_(vaultRoot);

        // Import's starting folder is App's, shared by every window: read
        // when a dialog opens, and saved as soon as files are chosen
        auto window = new Ui::VaultWindow(
            vault,
            commonVault_,
            bufferStore_,
            [this] { return vaultEntries(); },
            Ui::ImportFolder{ [this] { return appConfig_.importMruDir(); },
                              [this](const Coco::Path& dir) {
                                  appConfig_.setImportMruDir(dir);
                                  appConfig_.save();
                              } },
            appActions_,
            &spellCheckers_,
            &updater_,
            &translations_,
            &themes_);

        openVaults_.insert(root_key, { vault, window });

        // Every committed create/open converges here, so this is the one
        // authoritative site for the persisted app state that tracks vault use.
        // One save covers three records: the new-vault MRU (the vault's PARENT
        // — the dir to start the next create/open in); this vault's last-used
        // timestamp, which touchVault bumps (upserting a first-time vault) to
        // order the recents list; and its open flag, set here and cleared on
        // close, so next launch restores the session. Only the construct branch
        // reaches here, so re-raising an already-open vault (the early return
        // above) doesn't run this — though its activation still bumps the
        // timestamp (onVaultWindowActivated_). vaultsChanged then refreshes any
        // surface showing the list
        appConfig_.setNewVaultMruDir(vaultRoot.parent());
        appConfig_.touchVault(vaultRoot);
        appConfig_.setVaultOpen(vaultRoot, true);
        appConfig_.save();

        emit vaultsChanged();

        connect(window, &QObject::destroyed, this, [this, vault] {
            onVaultWindowDestroyed_(vault);
        });

        // Follow focus so recency tracks the vault the user is actually in, not
        // just the last opened. Memory-only per activation; persisted at exit.
        // The vault's root is asked for each time, since it can move while
        // the window is open (followVaults_), and its record with it
        connect(window, &Ui::VaultWindow::windowActivated, this, [this, vault] {
            onVaultWindowActivated_(vault->root());
        });

        // A vault chosen from this window's switcher. Straight into the one
        // convergence point — switching to an open vault raises it, to a closed
        // one opens it, same as the picker
        connect(
            window,
            &Ui::VaultWindow::vaultSwitchRequested,
            this,
            &App::onOpenOrMakeVaultRequested_);

        window->show();

        if (manageVaults_) {
            manageVaults_->close();
        }
    }

    // The window's entry is found by its Vault, which is still whole here,
    // not by the window, whose own parts are already gone when destroyed is
    // emitted (docs/Architecture.md, "Lifetimes"), nor by the vault's root,
    // which can have moved while the window was open (followVaults_). One
    // window per Vault, so the Vault finds one entry. Its key is the root as
    // it is now, which is how its record is spelled
    void onVaultWindowDestroyed_(const Vault* vault)
    {
        PathKey root_key{};
        Coco::Path root{};
        OpenVault_ entry{};

        for (auto it = openVaults_.begin(); it != openVaults_.end(); ++it) {
            if (it.value().vault == vault) {
                root_key = it.key();
                root = it.key().path();
                entry = it.value();
                openVaults_.erase(it);
                break;
            }
        }

        // ~QObject emits destroyed BEFORE deleting its children, so the
        // window's views may still be alive. Their models are the store's, not
        // this Vault's, so disposing it can't free a buffer under a view. The
        // Common Vault is App's, not the window's: while it's the Common Vault
        // it outlives every window onto it, so closing its own window never
        // disposes it. Unset in the meantime, it's an ordinary vault, disposed
        // with its window
        if (entry.vault && entry.vault != commonVault_) {
            freeKeptBuffersOf_(root_key);
            entry.vault->deleteLater();
        }

        // Maintain the persisted open set on ordinary closes only. Clear this
        // vault's flag when another vault is still open; leave it set when it's
        // the last one closing, so it stays the reopen anchor (Obsidian marks
        // the last-used vault and never clears it on close). On a global quit
        // (quitting_) the exit handler already saved every open vault as open —
        // clearing here as the windows tear down would erase exactly the set
        // restore needs, so skip it
        if (!quitting_ && !openVaults_.isEmpty()) {
            appConfig_.setVaultOpen(root, false);
            appConfig_.save();
        }

        // A close changes derived open-state, so a picker left up re-enables
        // this row's remove-from-list. The entry left openVaults_ above, so
        // vaultEntries() already sees this vault as closed
        emit vaultsChanged();

        // Last vault gone. Quit unless the picker is up for the user to reopen
        if (openVaults_.isEmpty() && !manageVaults_) {
            quit();
        }
    }

    // A VaultWindow came to the front (initial show, alt-tab, click). Bump its
    // last-used timestamp so it sorts to the front of the recents list and, on
    // restore, stacks frontmost — the deliberate "last-used" (not merely
    // last-opened) choice, matching Obsidian's
    // switch-to-a-vault-makes-it-recent. This names no reopen target — the open
    // flag does that — it's purely recency for ordering. Memory only:
    // activation fires on every focus change and the timestamp is read only at
    // launch, so persisting each would churn fernanda.json for nothing; it
    // reaches disk at exit (onAboutToQuit_/ onCommitDataRequest_). Pop-out
    // activation isn't tracked; recency is vault-granular and the main window
    // covers the common case
    void onVaultWindowActivated_(const Coco::Path& vaultRoot)
    {
        appConfig_.touchVault(vaultRoot);
    }

    void onForgetVaultRequested_(const Coco::Path& vaultRoot)
    {
        // The picker gates this to closed vaults, but guard anyway — forgetting
        // an open vault would desync the list from openVaults_
        if (openVaults_.contains(PathKey::of(vaultRoot))) {
            return;
        }

        // One erase, no list surgery. forgetVault reports whether anything was
        // removed, so an unknown path is a no-op rather than a spurious save +
        // signal
        if (!appConfig_.forgetVault(vaultRoot)) {
            return;
        }

        appConfig_.save();

        emit vaultsChanged();
    }

    // Saved at once, as the other choices made in Manage Vaults are, rather
    // than left to the save at exit
    void onVaultOrderChanged_(VaultOrder order)
    {
        appConfig_.setVaultOrder(order);
        appConfig_.save();
    }

    void onManageVaultsDestroyed_()
    {
        manageVaults_ = nullptr;

        if (openVaults_.isEmpty()) {
            quit();
        }
    }

    // Ctrl+Q or File → Quit, from any window. Each vault window is closed
    // through its closeEvent, the one path that flushes, saves the workspace,
    // and can REFUSE on a failed write; never qApp->quit(), which skips all
    // three. quitting_ is set first so each window's destroyed handler keeps
    // the open set for the next launch, as onAboutToQuit_ does. When a window
    // refuses, quitting_ is cleared and the app stays up. The last window's
    // destroyed quits (onVaultWindowDestroyed_, onManageVaultsDestroyed_), so
    // this only closes the picker too, if it is open
    void onQuitRequested_()
    {
        quitting_ = true;

        const auto entries = openVaults_.values();
        for (const auto& entry : entries) {
            if (entry.vaultWindow && !entry.vaultWindow->close()) {
                quitting_ = false;
                maybeScheduleRescueNotice_();
                return;
            }
        }

        if (manageVaults_) {
            manageVaults_->close();
        }
    }

    // Quit by the usual path, then main starts Fernanda again once this copy is
    // gone. A quit refused over a failed write starts nothing
    void onRestartRequested_()
    {
        restartRequested_ = true;
        onQuitRequested_();

        if (!quitting_) {
            restartRequested_ = false;
        }
    }

    // Obsidian flushes on focus loss; mirror it. Mostly redundant with the
    // debounce (defocusing is itself a pause), but it closes the sliver where
    // you switch away within the debounce window, and it's a boundary a writer
    // hits constantly. Failures are discarded here: the store already logged
    // them, and an autosave-class trigger doesn't prompt. The dirty buffers
    // stay dirty and retry.
    //
    // Coming back, read each vault's folder orders again, since a sync or
    // another program may have changed them, and check every vault's folder is
    // still there
    void onApplicationStateChanged_(Qt::ApplicationState state)
    {
        if (state == Qt::ApplicationActive) {
            reloadFolderOrders_();
            checkVaultFolders_();
            return;
        }

        if (state != Qt::ApplicationInactive) {
            return;
        }

        flushAll_();
    }

    // The updater's two settings live in fernanda.json, written when either
    // changes
    void onUpdaterSettingsChanged_()
    {
        appConfig_.setChecksForUpdates(updater_.checksAutomatically());
        appConfig_.setDismissedUpdate(updater_.dismissedVersion());
        appConfig_.save();
    }

    void onLanguageChanged_()
    {
        appConfig_.setLanguage(translations_.setting());
        appConfig_.save();
    }

    void onAboutToQuit_()
    {
        // Every clean exit funnels through quit(), so this fires on all of them
        // — the last-window path, the Quit action, Cmd-Q. Mark quitting_ FIRST:
        // it tells the window-destroyed handlers firing during teardown to
        // leave the open flags alone, so the open set we save just below
        // survives to next launch. Then flush everything — in the normal path
        // each window already flushed the buffers it showed in its closeEvent,
        // so this reduces to any buffer no window showed (a viewless one whose
        // eviction flush failed) and the settings; a still-open window is
        // caught too. The save persists the open set and the last-used
        // timestamps bumped in memory on activation since the last open
        quitting_ = true;

        flushAll_();
        saveAllWorkspaces_();
        rescueForNextLaunch_();
        appConfig_.save();
    }

    // TODO: Test this path (an OS logout or shutdown)
    void onCommitDataRequest_([[maybe_unused]] QSessionManager& manager)
    {
        // OS logout/shutdown terminates us without delivering a single
        // closeEvent, so this is where open vaults get their final write — and
        // the canonical multi-vault exit, since it pre-empts the
        // close-each-window path with several vaults still open. Best-effort:
        // we save rather than cancel the shutdown — a failed write is logged,
        // and its text copied to the rescue folder, to be told at the next
        // launch. No quitting_ set here: any window teardown that could clear
        // the open flags runs during ~QApplication, after exec() returns, after
        // aboutToQuit — so onAboutToQuit_ has already set it. If the SM instead
        // hard-kills us right after this returns, nothing is destroyed and
        // there's nothing to guard
        flushAll_();
        saveAllWorkspaces_();
        rescueForNextLaunch_();
        appConfig_.save();
    }
};

} // namespace Fernanda
