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
#include "core/files/PathKey.h"
#include "core/vault/Rescue.h"

// The message saying that unsaved text was copied to the rescue copies folder
// (BufferStore's rescue copies), so a writer knows the copies exist and where.
// App decides when it shows: as soon as copies are made while Fernanda runs,
// or at the next launch for writing left as it closed. Free functions, as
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
// went away, a file changed outside Fernanda over unsaved text, or a file that
// isn't UTF-8, copied as it was. Names each file copied, by why, then those
// whose copies went to the recovery folder, and those that couldn't be copied
inline void openForRescues(QWidget* parent, const QList<Rescue>& rescues)
{
    QStringList not_saved{};
    QStringList changed_outside{};
    QStringList not_utf8{};
    QStringList recovered{};
    QStringList not_saved_uncopied{};
    QStringList not_utf8_uncopied{};
    QList<Coco::Path> folders{};

    for (const auto& rescue : rescues) {
        auto original = rescue.reason == Rescue::Reason::NotUtf8;
        auto changed = rescue.reason == Rescue::Reason::ChangedOutside;
        auto& copied = original  ? not_utf8
                       : changed ? changed_outside
                                 : not_saved;
        auto& uncopied = original ? not_utf8_uncopied : not_saved_uncopied;

        for (const auto& copy : rescue.copies) {
            copied << copy.key.path().prettyQString();
        }

        for (const auto& copy : rescue.recovered) {
            recovered << copy.key.path().prettyQString();
        }

        for (const auto& key : rescue.failed) {
            uncopied << key.path().prettyQString();
        }

        if (!rescue.folder.isEmpty() && !folders.contains(rescue.folder)) {
            folders << rescue.folder;
        }
    }

    auto any_copied = !not_saved.isEmpty() || !changed_outside.isEmpty() ||
                      !not_utf8.isEmpty();

    if (!any_copied && recovered.isEmpty() && not_saved_uncopied.isEmpty() &&
        not_utf8_uncopied.isEmpty()) {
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

    if (!not_utf8.isEmpty()) {
        paragraphs << QCoreApplication::translate(
                          "RescueNotice",
                          "These files aren't in UTF-8, the only encoding "
                          "Fernanda reads, so some of their characters can't "
                          "be shown or saved. Fernanda kept copies of the "
                          "files as they were in Rescue Copies:%1")
                          .arg(Internal::bulleted_(not_utf8));
    }

    if (!recovered.isEmpty()) {
        paragraphs << QCoreApplication::translate(
                          "RescueNotice",
                          "Fernanda made copies of these files because your "
                          "latest changes couldn't be saved to them or were "
                          "about to be replaced. It couldn't write to Rescue "
                          "Copies, so the copies are in its recovery folder. "
                          "It will move them to Rescue Copies the next time it "
                          "starts, if it can:%1")
                          .arg(Internal::bulleted_(recovered));
    }

    if (!not_saved_uncopied.isEmpty()) {
        paragraphs << QCoreApplication::translate(
                          "RescueNotice",
                          "Fernanda couldn't save your latest changes to "
                          "these files, or make copies of them. It still has "
                          "them: leave Fernanda open, and open each file again "
                          "to see them:%1")
                          .arg(Internal::bulleted_(not_saved_uncopied));
    }

    if (!not_utf8_uncopied.isEmpty()) {
        paragraphs << QCoreApplication::translate(
                          "RescueNotice",
                          "Fernanda didn't open these files. They aren't in "
                          "UTF-8, so opening one saves over characters it "
                          "can't read, and Fernanda couldn't make copies of "
                          "them first:%1")
                          .arg(Internal::bulleted_(not_utf8_uncopied));
    }

    if (any_copied) {
        paragraphs << QCoreApplication::translate(
            "RescueNotice",
            "The copies are kept until you delete them.");
    }

    Internal::open_(
        parent,
        paragraphs.join(u"\n\n"_s),
        folders.isEmpty() && !recovered.isEmpty()
            ? AppDirs::recovery()
            : Internal::folderToShow_(folders));
}

// What the last session left, told at launch: writing that hadn't reached its
// files when Fernanda closed or crashed (BufferStore::rescueLastSession).
// Nothing when it left nothing. The files can be from several vaults, so this
// has no parent, as BetaAlert has none
inline void openForLastSession(const Rescue& rescue)
{
    if (rescue.isEmpty()) {
        return;
    }

    QStringList moved{};
    QStringList left{};

    for (const auto& copy : rescue.copies) {
        moved << copy.key.path().prettyQString();
    }

    for (const auto& copy : rescue.recovered) {
        left << copy.key.path().prettyQString();
    }

    QStringList paragraphs{};

    if (!moved.isEmpty()) {
        paragraphs << QCoreApplication::translate(
                          "RescueNotice",
                          "The last time Fernanda ran, some of your writing "
                          "didn't make it into these files. Fernanda kept "
                          "copies of it, and has put them in Rescue Copies:%1")
                          .arg(Internal::bulleted_(moved));

        paragraphs << QCoreApplication::translate(
            "RescueNotice",
            "The copies are kept until you delete them.");
    }

    if (!left.isEmpty()) {
        paragraphs << QCoreApplication::translate(
                          "RescueNotice",
                          "Fernanda has copies of your writing in these files "
                          "from the last time it ran, but couldn't move them "
                          "to Rescue Copies. They're still in its recovery "
                          "folder, and it will try again the next time it "
                          "starts:%1")
                          .arg(Internal::bulleted_(left));
    }

    Internal::open_(
        nullptr,
        paragraphs.join(u"\n\n"_s),
        moved.isEmpty() ? AppDirs::recovery() : rescue.folder);
}

// A logout or shutdown Fernanda asked the system to cancel, since these files'
// unsaved text can't be written anywhere
inline void
openForRefusedLogout(QWidget* parent, const QList<PathKey>& stranded)
{
    QStringList files{};

    for (const auto& key : stranded) {
        files << key.path().prettyQString();
    }

    Internal::open_(
        parent,
        QCoreApplication::translate(
            "RescueNotice",
            "Fernanda asked your computer not to log out or shut down yet. It "
            "couldn't save your latest changes to these files, or make copies "
            "of them anywhere, so they would be lost:%1\n\nClose the window "
            "to choose where to save copies.")
            .arg(Internal::bulleted_(files)),
        {});
}

} // namespace Fernanda::RescueNotice
