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

#include <QAbstractButton>
#include <QAction>
#include <QComboBox>
#include <QDesktopServices>
#include <QHBoxLayout>
#include <QPushButton>
#include <QString>
#include <QWidget>
#include <QtMinMax>

#include <Coco/Debug.h>

#include "core/app/Translations.h"
#include "core/dist/Msix.h"
#include "core/dist/Publication.h"
#include "core/dist/Updater.h"
#include "core/dist/Version.h"
#include "core/vault/Vault.h"
#include "ui/UiConstants.h"
#include "ui/settings/SettingRow.h"
#include "ui/settings/SettingsPage.h"
#include "ui/widgets/ToggleSwitch.h"

namespace Fernanda::Ui {

// The settings dialog's General page, Obsidian's: the running version, a check
// for a newer one, whether Fernanda checks on its own, and the interface
// language. Fernanda doesn't download or install updates; a found one is linked
// to its release page. The Microsoft Store version (Msix) never checks,
// since the Store updates it, so its page has the version and the language
// only.
//
// Unlike the other pages, nothing here belongs to the vault. The settings are
// App's (Updater, Translations), so every vault's General page shows the same
// ones, and each follows its owner's signals rather than seeding itself once:
// another vault's dialog can change them, and a check finishes while the page
// is open
class SettingsGeneralPage : public SettingsPage
{
    Q_OBJECT

public:
    SettingsGeneralPage(
        Vault* vault,
        Updater* updater,
        Translations* translations,
        QAction* restartAction,
        QWidget* parentSettingsDialog)
        : SettingsPage(vault, parentSettingsDialog)
        , updater_(updater)
        , translations_(translations)
        , restartAction_(restartAction)
    {
        setup_();
    }

    ~SettingsGeneralPage() override { TRACER; }

private:
    Updater* updater_ = nullptr;
    Translations* translations_ = nullptr;

    // App's Relaunch, which quits as Quit does and starts Fernanda again
    QAction* restartAction_ = nullptr;

    SettingRow* versionRow_ = nullptr;
    QPushButton* openRelease_ = nullptr;
    ToggleSwitch* automatic_ = nullptr;
    QComboBox* language_ = nullptr;
    QPushButton* relaunch_ = nullptr;

    void setup_()
    {
        addHeading(tr("App"));

        if (Msix::runsFromPackage()) {
            setupStoreVersionRow_();
        } else {
            setupVersionRow_();
            setupAutomaticRow_();
        }

        setupLanguageRow_();
    }

    [[nodiscard]] QString versionText_() const
    {
        return tr("Current version: %1 (%2)")
            .arg(VERSION_FULL_QSTRING, PUB_RELEASE_NAME_QSTRING);
    }

    // The version alone. A row takes a control, and this one has nothing to
    // hold
    void setupStoreVersionRow_()
    {
        addRow(
            versionText_(),
            tr("Updates come from the Microsoft Store."),
            new QWidget(content()));
    }

    // The version, with the last check's result under it, and the buttons
    // that check and open a release found
    void setupVersionRow_()
    {
        auto* control = new QWidget(content());
        auto* control_layout = new QHBoxLayout(control);
        control_layout->setContentsMargins(0, 0, 0, 0);

        openRelease_ = new QPushButton(tr("Open release page"), control);
        control_layout->addWidget(openRelease_);

        auto* check = new QPushButton(tr("Check for updates"), control);
        control_layout->addWidget(check);

        connect(openRelease_, &QPushButton::clicked, this, [this] {
            QDesktopServices::openUrl(updater_->release().pageUrl);
        });

        // Check stays enabled while a check runs. Asking again starts no
        // second one (Updater::check), and disabling the button would move
        // focus off it to the next control
        connect(check, &QPushButton::clicked, updater_, &Updater::check);

        // The description is the check's result, which showState_ fills in
        versionRow_ = addRow(versionText_(), {}, control);

        connect(
            updater_,
            &Updater::stateChanged,
            this,
            &SettingsGeneralPage::showState_);

        showState_();
    }

    void setupAutomaticRow_()
    {
        automatic_ = new ToggleSwitch(content());
        automatic_->setChecked(updater_->checksAutomatically());

        connect(
            automatic_,
            &QAbstractButton::toggled,
            updater_,
            &Updater::setChecksAutomatically);

        connect(updater_, &Updater::settingsChanged, this, [this] {
            automatic_->setChecked(updater_->checksAutomatically());
        });

        addRow(
            tr("Check for updates automatically"),
            tr("Check when Fernanda starts, then once a day. Fernanda only "
               "tells you about an update; it downloads nothing."),
            automatic_);
    }

    // The system's language first, then each there's a translation for, by
    // its own name. A saved language that's no longer available shows as the
    // system's, which is what the app falls back to. Relaunch shows while the
    // choice differs from the language in use, since a choice takes effect
    // only when Fernanda starts again
    void setupLanguageRow_()
    {
        auto* control = new QWidget(content());
        auto* control_layout = new QHBoxLayout(control);
        control_layout->setContentsMargins(0, 0, 0, 0);

        relaunch_ = new QPushButton(tr("Relaunch"), control);
        control_layout->addWidget(relaunch_);

        language_ = new QComboBox(control);
        language_->setSizeAdjustPolicy(QComboBox::AdjustToContents);
        language_->setMaxVisibleItems(COMBO_MAX_VISIBLE_ITEMS);
        control_layout->addWidget(language_);

        language_->addItem(tr("System default"), QString{});

        for (const auto& language : Translations::available()) {
            language_->addItem(Translations::displayName(language), language);
        }

        showLanguage_();

        connect(language_, &QComboBox::activated, this, [this](int index) {
            translations_->setSetting(language_->itemData(index).toString());
        });

        connect(
            translations_,
            &Translations::settingChanged,
            this,
            &SettingsGeneralPage::showLanguage_);

        connect(
            relaunch_,
            &QPushButton::clicked,
            restartAction_,
            &QAction::trigger);

        addRow(
            tr("Language"),
            tr("The language of Fernanda's menus, settings, and messages. "
               "Takes effect the next time Fernanda starts."),
            control);
    }

    void showLanguage_()
    {
        auto index = language_->findData(translations_->setting());
        language_->setCurrentIndex(qMax(0, index));
        relaunch_->setVisible(translations_->needsRestart());
    }

    void showState_()
    {
        auto state = updater_->state();

        versionRow_->setDescription(stateText_(state));
        openRelease_->setVisible(state == Updater::State::Available);
    }

    [[nodiscard]] QString stateText_(Updater::State state) const
    {
        switch (state) {
        case Updater::State::Checking:
            return tr("Checking for updates...");
        case Updater::State::UpToDate:
            return tr("Fernanda is up to date.");
        case Updater::State::Available:
            return tr("Version %1 is available.")
                .arg(updater_->release().version);
        case Updater::State::Failed:
            return tr("Couldn't check for updates: %1")
                .arg(updater_->failure());
        case Updater::State::Unchecked:
        default:
            return tr("Not checked yet.");
        }
    }
};

} // namespace Fernanda::Ui
