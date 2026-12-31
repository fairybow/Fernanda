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
#include <QMessageBox>
#include <QString>
#include <QStringList>

#include <Coco/Path.h>

#include "core/vault/VaultDotDir.h"
#include "core/vault/VaultName.h"

// The message saying that a settings file couldn't be read, and what became of
// it (AppConfig::load, VaultConfig::load). App gathers what there is to say and
// decides when it shows. Free functions, as RescueNotice is
namespace Fernanda::SettingsNotice {

using namespace Qt::StringLiterals;

// fernanda.json was damaged, and is now at damagedFile
[[nodiscard]] inline QString appSettingsReplaced(const Coco::Path& damagedFile)
{
    return QCoreApplication::translate(
               "SettingsNotice",
               "Fernanda's own settings file was damaged, so Fernanda has "
               "started a new one. It listed your vaults. Their folders and "
               "files aren't affected: open each one again in Manage "
               "Vaults.\n\nThe damaged file was moved here:\n%1")
        .arg(damagedFile.prettyQString());
}

// fernanda.json is at file, and nothing is saved to it
[[nodiscard]] inline QString appSettingsUnread(const Coco::Path& file)
{
    return QCoreApplication::translate(
               "SettingsNotice",
               "Fernanda's own settings file couldn't be read. Another program "
               "may have it locked. It lists your vaults, so they won't be "
               "shown, and changes to that list and to Fernanda's own settings "
               "won't be kept. Your vaults' folders and files aren't "
               "affected.\n\nQuit Fernanda, make sure no other program is "
               "using the file, then start Fernanda again:\n%1")
        .arg(file.prettyQString());
}

// files are the names of those in the vault at root that nothing is saved to
[[nodiscard]] inline QString
vaultSettingsUnread(const Coco::Path& root, const QStringList& files)
{
    QString list{};

    for (const auto& name : files) {
        auto file = vaultDotDir(root) / name;
        list += u"\n\u2022 "_s + file.prettyQString();
    }

    return QCoreApplication::translate(
               "SettingsNotice",
               "Some settings for the vault \"%1\" couldn't be read:%2\n\nA "
               "settings file can be damaged (by a merge conflict, say) or "
               "locked by another program. Fernanda leaves it as it is and "
               "uses the default settings in its place, and changes to those "
               "settings won't be kept. Fix or delete it, then restart "
               "Fernanda.")
        .arg(vaultName(root), list);
}

// Shown rather than run, so nothing waits on it, and with no parent, since the
// window in front at launch may be another message, about to close. It deletes
// itself when closed
inline void open(const QStringList& paragraphs)
{
    auto* box = new QMessageBox;
    box->setAttribute(Qt::WA_DeleteOnClose);
    box->setIcon(QMessageBox::Warning);
    box->setWindowModality(Qt::ApplicationModal);
    box->setTextFormat(Qt::PlainText);
    box->setTextInteractionFlags(Qt::TextSelectableByMouse);

    box->setWindowTitle(
        QCoreApplication::translate(
            "SettingsNotice",
            "Couldn't Read Settings"));
    box->setText(paragraphs.join(u"\n\n"_s));

    auto* ok = box->addButton(QMessageBox::Ok);
    box->setDefaultButton(ok);
    box->setEscapeButton(ok);

    box->show();
}

} // namespace Fernanda::SettingsNotice
