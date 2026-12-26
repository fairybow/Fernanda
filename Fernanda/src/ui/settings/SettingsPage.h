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
#include <QComboBox>
#include <QEvent>
#include <QFrame>
#include <QList>
#include <QObject>
#include <QPushButton>
#include <QScrollArea>
#include <QSlider>
#include <QString>
#include <QVBoxLayout>
#include <QWidget>

#include <Coco/Debug.h>

#include "core/vault/Vault.h"
#include "core/vault/VaultConfig.h"
#include "ui/UiConstants.h"
#include "ui/settings/SettingRow.h"
#include "ui/widgets/ToggleSwitch.h"

namespace Fernanda::Ui {

namespace Internal {

// Leaves the mouse wheel to the page, for the controls it's installed on. Qt
// passes a wheel event that a widget ignores up to its parent, and so to the
// scroll area.
//
// An object of its own rather than the page's eventFilter: a page may also
// watch the whole application (SettingsAppearancePage), and would then take the
// wheel from every widget there is
class WheelIgnorer_ : public QObject
{
public:
    explicit WheelIgnorer_(QObject* parentPage)
        : QObject(parentPage)
    {
    }

    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (event->type() == QEvent::Wheel) {
            event->ignore();
            return true;
        }

        return QObject::eventFilter(watched, event);
    }
};

} // namespace Internal

// The base of every page in the settings dialog: a scroll area over a single
// column of headings and rows, top-aligned by a trailing stretch, so a page
// that outgrows the dialog scrolls rather than squeezing its rows. The column
// and its helpers are all the pages have in common, and are all that's here.
//
// A page borrows the Vault (vault()), seeds each control from its config
// once, in its constructor, and connects each control straight to the
// Vault's setter — which applies the change wherever it shows and saves it
// (Vault::onConfigChanged_). Nothing flows back: a page is the only editor of
// most of its settings (one window per vault, one dialog per window, built
// once and hidden between uses), so those controls can't go stale. A hand edit
// of a config file is read only when the vault next opens. Five things on the
// pages can change other than by their own controls, and follow their owners
// instead: the General page's, which are App's, shared by every vault's
// dialog; the state of the vault's snapshots and backups on their pages, which
// a job changes as it runs; the Appearance page's accent colors, which are the
// themes' or the system's until the user chooses; its themes, since choosing
// one can choose the other; and its menu bar switch, which Ctrl+M flips from
// the window (see each)
class SettingsPage : public QScrollArea
{
    Q_OBJECT

public:
    SettingsPage(Vault* vault, QWidget* parentSettingsDialog)
        : QScrollArea(parentSettingsDialog)
        , vault_(vault)
    {
        setup_();
    }

    ~SettingsPage() override { TRACER; }

protected:
    [[nodiscard]] Vault* vault() const noexcept { return vault_; }

    // The parent for a control a page builds; addRow's row then takes it
    [[nodiscard]] QWidget* content() const noexcept { return content_; }

    // A section heading, below everything added so far
    void addHeading(const QString& title)
    {
        insert_(new SettingHeading(title, content_));
    }

    // A setting row, with the rule above it — the first row under a heading
    // included, whose rule is the line beneath the heading. Returns the row
    // for a page that needs to disable it (a setting that only applies while
    // another is on); most callers ignore it.
    //
    // No button in the control is ever the dialog's default
    // (clearAutoDefaults_), and the wheel never changes a setting
    // (leaveWheelToPage_)
    SettingRow*
    addRow(const QString& name, const QString& description, QWidget* control)
    {
        clearAutoDefaults_(control);
        leaveWheelToPage_(control);
        insert_(new SettingRule(Qt::Horizontal, content_));

        auto* row = new SettingRow(name, description, control, content_);
        insert_(row);
        return row;
    }

    // A switch and the row it sits in: the switch for a page that hangs other
    // rows on it, the row for one that is hung. Most callers ignore both
    struct SwitchRow
    {
        ToggleSwitch* toggle = nullptr;
        SettingRow* row = nullptr;
    };

    // One on/off setting: a row holding a switch seeded with checked, each
    // flip going to the given VaultConfig setter, through the Vault
    SwitchRow addSwitch(
        const QString& name,
        const QString& description,
        bool checked,
        bool (VaultConfig::*setter)(bool))
    {
        auto* toggle = new ToggleSwitch(content_);
        toggle->setChecked(checked);
        connect(
            toggle,
            &QAbstractButton::toggled,
            this,
            [this, setter](bool now_checked) {
                vault_->setConfig(setter, now_checked);
            });

        return { toggle, addRow(name, description, toggle) };
    }

    // Keep rows enabled only while toggle is on: now, and on every flip. A
    // disabled row greys its text and its control and takes no input. For a
    // switch that other rows hang on, as a status bar item's parts do
    void enableWith(ToggleSwitch* toggle, const QList<SettingRow*>& rows)
    {
        auto apply = [rows](bool enabled) {
            for (auto* row : rows) {
                row->setEnabled(enabled);
            }
        };

        apply(toggle->isChecked());
        connect(toggle, &QAbstractButton::toggled, this, apply);
    }

private:
    Vault* vault_ = nullptr;

    QWidget* content_ = new QWidget(this);
    QVBoxLayout* layout_ = new QVBoxLayout(content_);
    Internal::WheelIgnorer_* wheelIgnorer_ = new Internal::WheelIgnorer_(this);

    void setup_()
    {
        setFrameShape(QFrame::NoFrame);
        setWidgetResizable(true); // content tracks the page's width

        layout_->setContentsMargins(
            SETTINGS_PAGE_MARGIN,
            SETTINGS_PAGE_MARGIN,
            SETTINGS_PAGE_MARGIN,
            SETTINGS_PAGE_MARGIN);
        layout_->setSpacing(0);
        layout_->addStretch(1);

        setWidget(content_);
    }

    // The settings dialog has nothing for Enter to confirm. In a QDialog,
    // though, a push button is auto-default unless told otherwise: with
    // nothing else the default, one becomes it, Enter anywhere presses it,
    // and the style marks it in the accent. So no button in a row is
    // auto-default, the control itself included when it's a button
    static void clearAutoDefaults_(QWidget* control)
    {
        if (auto* button = qobject_cast<QPushButton*>(control)) {
            button->setAutoDefault(false);
        }

        for (auto* button : control->findChildren<QPushButton*>()) {
            button->setAutoDefault(false);
        }
    }

    // The wheel over a drop-down list or a slider scrolls the page, as it does
    // everywhere else on it, focused or not: a page scrolled past one would
    // otherwise change a setting unasked. An open list still scrolls.
    //
    // Neither takes the focus from the wheel, which Qt gives before the event
    // is sent, or a page scrolled past one would leave the arrow keys on it
    void leaveWheelToPage_(QWidget* control)
    {
        QList<QWidget*> wheeled{};

        if (qobject_cast<QComboBox*>(control) ||
            qobject_cast<QSlider*>(control)) {
            wheeled << control;
        }

        for (auto* combo_box : control->findChildren<QComboBox*>()) {
            wheeled << combo_box;
        }

        for (auto* slider : control->findChildren<QSlider*>()) {
            wheeled << slider;
        }

        for (auto* widget : wheeled) {
            widget->installEventFilter(wheelIgnorer_);

            if (widget->focusPolicy() == Qt::WheelFocus) {
                widget->setFocusPolicy(Qt::StrongFocus);
            }
        }
    }

    // Append above the trailing stretch, which keeps the column top-aligned
    void insert_(QWidget* widget)
    {
        layout_->insertWidget(layout_->count() - 1, widget);
    }
};

} // namespace Fernanda::Ui
