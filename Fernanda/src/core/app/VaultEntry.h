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

#include <QString>

#include <Coco/Path.h>

namespace Fernanda {

// One row of the vaults list, as ManageVaults and each window's VaultSwitcher
// show it. App builds the list from AppConfig's recentVaults each time it's
// asked for, working out everything but root as it does, so the two always
// agree. There's no id: a vault is its path
struct VaultEntry
{
    Coco::Path root{};     // the vault's folder, and what the row opens
    QString name{};        // the name shown (vaultName)
    bool missing = false;  // the folder has moved or been deleted
    bool open = false;     // a window holds this vault
    bool isCommon = false; // this row is the Common Vault
};

} // namespace Fernanda
