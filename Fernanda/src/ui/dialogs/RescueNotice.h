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
#include <QCoreApplication>
#include <QDesktopServices>
#include <QList>
#include <QMessageBox>
#include <QObject>
#include <QPushButton>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QWidget>

#include <Coco/Path.h>

#include "core/app/AppDirs.h"
#include "core/vault/Rescue.h"

// The message saying that unsaved text was copied to the rescue copies folder
// (BufferStore's rescue copies), so a writer knows the copies exist and where.
// App decides when it shows: as soon as copies are made while Fernanda runs,
// or at the next launch for copies made as it closed. Free functions, as
// BetaAlert is
namespace Fernanda::RescueNotice {

using namespace Qt::StringLiterals;

namespace Internal {

[[nodiscard]] inline QString bulleted_(QStringList lines)
{
    lines.removeDuplicates();

    auto bullet = u"\n\u2022 "_s;
    return bullet + lines.join(bullet);
}

// One folder is shown itself; several, by the folder that holds them
[[nodiscard]] inline Coco::Path folderToShow_(const QList<Coco::Path>& folders)
{
    if (folders.isEmpty()) {
        return {};
    }

    return folders.size() == 1 ? folders.first() : AppDirs::rescueCopies();
}

// Window-modal over parent (application-modal with none), shown rather than
// run, so nothing waits on it. show(), not open(), which would make it
// window-modal either way and, with no parent, block nothing. It deletes itself
// when closed. Show Folder opens the folder in the system's file manager, and
// is left out when there is no folder to show
inline void
open_(QWidget* parent, const QString& text, const Coco::Path& folder)
{
    auto* box = new QMessageBox(parent);
    box->setAttribute(Qt::WA_DeleteOnClose);
    box->setIcon(QMessageBox::Warning);
    box->setWindowModality(parent ? Qt::WindowModal : Qt::ApplicationModal);
    box->setTextFormat(Qt::PlainText);
    box->setTextInteractionFlags(Qt::TextSelectableByMouse);

    box->setWindowTitle(
        QCoreApplication::translate("RescueNotice", "Rescue Copies"));

    box->setText(text);

    if (!folder.isEmpty()) {
        auto* show = box->addButton(
            QCoreApplication::translate("RescueNotice", "Show Folder"),
            QMessageBox::ActionRole);

        QObject::connect(show, &QAbstractButton::clicked, box, [folder] {
            QDesktopServices::openUrl(QUrl::fromLocalFile(folder.toQString()));
        });
    }

    auto* ok = box->addButton(QMessageBox::Ok);
    box->setDefaultButton(ok);
    box->setEscapeButton(ok);

    box->show();
}

} // namespace Internal

// Copies made while Fernanda runs: a tab closed over a file that wouldn't
// save, a file with unsaved text deleted outside Fernanda or on a drive that
// went away, or a file changed outside Fernanda over unsaved text. Names each
// file copied, and each that couldn't be, by why
inline void openForRescues(QWidget* parent, const QList<Rescue>& rescues)
{
    QStringList not_saved{};
    QStringList changed_outside{};
    QStringList not_saved_uncopied{};
    QStringList changed_outside_uncopied{};
    QList<Coco::Path> folders{};

    for (const auto& rescue : rescues) {
        auto changed = rescue.reason == Rescue::Reason::ChangedOutside;
        auto& copied = changed ? changed_outside : not_saved;
        auto& uncopied =
            changed ? changed_outside_uncopied : not_saved_uncopied;

        for (const auto& copy : rescue.copies) {
            copied << copy.key.path().prettyQString();
        }

        for (const auto& key : rescue.failed) {
            uncopied << key.path().prettyQString();
        }

        if (!rescue.folder.isEmpty() && !folders.contains(rescue.folder)) {
            folders << rescue.folder;
        }
    }

    auto any_copied = !not_saved.isEmpty() || !changed_outside.isEmpty();

    if (!any_copied && not_saved_uncopied.isEmpty() &&
        changed_outside_uncopied.isEmpty()) {
        return;
    }

    QStringList paragraphs{};

    if (!not_saved.isEmpty()) {
        paragraphs << QCoreApplication::translate(
                          "RescueNotice",
                          "Fernanda couldn't save your latest changes to "
                          "these files, so it saved copies of them in "
                          "Rescue Copies:%1")
                          .arg(Internal::bulleted_(not_saved));
    }

    if (!changed_outside.isEmpty()) {
        paragraphs << QCoreApplication::translate(
                          "RescueNotice",
                          "These files changed outside Fernanda before "
                          "your latest changes to them were saved. The "
                          "files now hold the outside changes, so "
                          "Fernanda saved copies of your versions in "
                          "Rescue Copies, and Undo brings them back:%1")
                          .arg(Internal::bulleted_(changed_outside));
    }

    if (!not_saved_uncopied.isEmpty()) {
        paragraphs << QCoreApplication::translate(
                          "RescueNotice",
                          "Fernanda couldn't save your latest changes to "
                          "these files, or make copies of them, so those "
                          "changes may be lost:%1")
                          .arg(Internal::bulleted_(not_saved_uncopied));
    }

    if (!changed_outside_uncopied.isEmpty()) {
        paragraphs << QCoreApplication::translate(
                          "RescueNotice",
                          "These files changed outside Fernanda before "
                          "your latest changes to them were saved, and "
                          "Fernanda couldn't make copies of your versions. "
                          "Undo in each file still brings them back, so "
                          "copy them somewhere safe before closing it:%1")
                          .arg(Internal::bulleted_(changed_outside_uncopied));
    }

    if (any_copied) {
        paragraphs << QCoreApplication::translate(
            "RescueNotice",
            "The copies are kept until you delete them.");
    }

    Internal::open_(
        parent,
        paragraphs.join(u"\n\n"_s),
        Internal::folderToShow_(folders));
}

// Copies made as Fernanda last closed, at quit or logout, told at the next
// launch. A folder deleted since is left out. They can be from several vaults,
// so this has no parent, as BetaAlert has none
inline void openForLastExit(
    const QList<Coco::Path>& folders,
    const QList<Coco::Path>& failedFiles)
{
    QList<Coco::Path> existing{};

    for (const auto& folder : folders) {
        if (folder.isDir()) {
            existing << folder;
        }
    }

    QStringList failed{};

    for (const auto& file : failedFiles) {
        failed << file.prettyQString();
    }

    if (existing.isEmpty() && failed.isEmpty()) {
        return;
    }

    QStringList paragraphs{};

    if (existing.isEmpty()) {
        paragraphs << QCoreApplication::translate(
                          "RescueNotice",
                          "When Fernanda last closed, it couldn't save your "
                          "latest changes to these files, or make copies of "
                          "them, so those changes may be lost:%1")
                          .arg(Internal::bulleted_(failed));
    } else {
        paragraphs << QCoreApplication::translate(
            "RescueNotice",
            "When Fernanda last closed, it couldn't save your latest changes "
            "to some files, so it saved copies of them in Rescue Copies.");

        if (!failed.isEmpty()) {
            paragraphs << QCoreApplication::translate(
                              "RescueNotice",
                              "It couldn't make copies of these files either, "
                              "so their latest changes may be lost:%1")
                              .arg(Internal::bulleted_(failed));
        }

        paragraphs << QCoreApplication::translate(
            "RescueNotice",
            "The copies are kept until you delete them.");
    }

    Internal::open_(
        nullptr,
        paragraphs.join(u"\n\n"_s),
        Internal::folderToShow_(existing));
}

} // namespace Fernanda::RescueNotice
