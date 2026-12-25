# Store Listing

The Microsoft Store listing's text, kept here so it changes with the app. Each section is one field in Partner Center, under the product's Store listings (English). The Store shows plain text: no Markdown, links, or bullets of its own, so paste the text inside each block as it stands. The images uploaded with it are beside this file.

The package itself, and how it's built, are in `.github/msix/` and `.github/scripts/BuildMsix.ps1`.

## Product name

Fernanda (the reserved name; chosen from the drop-down)

## Short description

Shown at the top of the listing. Up to 1,000 characters, but some views show only the first 270, so it stays under that.

```
A writing app for fiction, poetry, and long projects, where everything you write stays in plain-text files you own.
```

## Description

Required. Up to 10,000 characters. The features list below shows beside it, so this says what Fernanda is for rather than listing everything.

The first sentence marks "open-source" with an asterisk, and the last paragraph is its footnote: Fernanda is free on GitHub, so no one buys it without knowing. It says "open-source" rather than "free" up front, since "free" beside a price could read as a claim about the price. It names GitHub but gives no address: Paint.NET's listing, which has sold a paid edition beside its free download for years, frames a purchase as support and doesn't point to the free download at all, so an address would go further than any listing known to pass certification.

```
Fernanda is open-source* software built for writing projects: novels, poetry, collections. A project is a vault, and a vault is just a folder on your computer. Everything you write stays in plain-text files you own, which any other program can open. Fernanda adds one hidden folder for its settings and leaves the rest alone.

There's no Save command and nothing to lose. Every file exists on disk from the moment it's created, and changes are written as you type. Your text is written back exactly as it was read, line endings and special characters included.

Its design follows Obsidian's, so if you've used Obsidian, vaults, tabs, splits, Go to File, and the settings will feel familiar. Where Fernanda differs, it's for long-form prose: plain .txt files come first, a Common Vault holds the notes and research every project shares, and Git is built in for writers who keep their work in a repository.

Fernanda never sends your writing anywhere on its own. Git reaches your repository's remote only when you click to sync.

Fernanda is still in beta, and new features should arrive somewhat regularly. Keep backups of your work.

Fernanda is an independent project and isn't affiliated with or endorsed by Obsidian.

The pictures were taken on Linux. On Windows, Fernanda looks much the same, with a title bar at the top of each window.

*Fernanda is free and open source, under the GNU GPL, and you can download it from GitHub at no cost. If you buy it here, you're supporting its development directly, and I love you for it. You also get easy installation and automatic updates through the Microsoft Store, with every new feature and fix. In Ukraine, Fernanda is free in the Microsoft Store.
```

## What's new in this version

Update per release. Summarize CHANGELOG entry. Up to 1,500 characters.

Last uploaded version: 0.32.0-beta.0

```
New: Themes. The window and the editor each have one, chosen for each vault: follow your system, stay light, stay dark, or pick a custom theme.

New: Ten custom themes, from ink on paper (Cuttlefish) and its dark counterpart (Kraken) to an early handheld game's screen (Pocket) and an alarm clock's display (Snooze).

New: Make your own theme. It's a short file of colors, saved in the folder that Settings > Appearance > Show folder opens. Edit it while Fernanda is open, and the new colors show each time you save.

New: Accent colors for the window and the editor. Each follows its theme until you choose one.

PDFs now go dark with the editor's theme, and can take on a custom theme's colors. Web addresses are no longer spellchecked in any file. The pin, close, and new tab buttons are larger.

Full details: github.com/fairybow/Fernanda/releases
```

## Product features

Up to 20, each up to 200 characters. Partner Center adds the bullets.

```
A vault is a folder: open any folder and start writing
No Save command: every change is written to disk as you type
Your text comes back exactly as it went in, line endings and special characters included
Tabs, split panes, and pop-out windows, with one file open in as many as you like, in sync
A Common Vault shared by every project, for templates, notes, and reference material
A file tree and Go to File, with drag-and-drop moves and delete to the Recycle Bin
Markdown and Fountain screenplays styled as you write, with their marks left in view and the file saved exactly as typed
Find and replace, and spellcheck as you write, with a dictionary of your own words for each vault
Files changed by other programs, Git, or a sync service reload in place, as one undo step
Git built in: see what changed, commit, branch, and sync, using the Git on your computer
A focus timer for writing in focus periods, with short and long breaks
Writing history for each vault: words written, net words, and time spent writing, from every computer you write on
PDFs and images open beside your text, with PDFs recolored to match a dark theme
Themes and accent colors for the window and the editor, chosen separately, with ten custom themes and a simple way to make your own
A word counter, fonts chosen for prose, brackets and quotes that pair as you type, and settings kept per vault
In English, with a Spanish translation in progress
Zipped snapshots of each vault every 15 minutes, and backups whenever you ask
Rescue copies: changes that can't be saved are copied somewhere safe, so nothing you typed is lost
Back and forward in every tab, at the same cursor, scroll, and zoom
Import text files, PDFs, images, and Word documents, converted to plain text
```

## Keywords

Up to 7 terms, each up to 40 characters, and 21 different words in all. Not shown to customers.

```
novel writing software
poetry writing tool
long-form prose editor
plain text editor
distraction free writing
fiction writing
manuscript
```

## Screenshots

At least one, and up to ten, each at least 1366 × 768 and at most 3840 × 2160. Each window is centered on the brand gradient, with a soft shadow. They were taken on Linux, which the description says (see "Screenshots" in [Branding.md](../Fernanda/docs/Branding.md)). The files are in this folder, numbered in upload order. `pages/assets/screenshots/` has the same ten without the gradient:

| File | Shows |
| --- | --- |
| `01-WindowComposite.png` | The vault window, split diagonally between light and dark |
| `02-ThemesComposite.png` | One window in diagonal bands, a custom theme in each |
| `03-VaultLight.png`, `04-VaultDark.png` | A chapter open beside the file tree and the Common Vault drawer |
| `05-SplitLight.png`, `06-SplitDark.png` | Two panes: a chapter and a PDF |
| `07-GitComposite.png` | The Git page, with a chapter's changes open, split between light and dark |
| `08-SettingsLight.png`, `09-SettingsDark.png` | Settings, on the Appearance page |
| `10-ThemesGallery.png` | Eight windows, each in a custom theme, with their names |

## Store logos

Made from `Fernanda/resources/icons/designs/Fernanda.svg`, and in this folder too. Where a slot gives two sizes, it takes exactly one of them, and the larger is used.

| Slot | File |
| --- | --- |
| 9:16 Poster art, the main logo on Windows | `PosterArt-1440x2160.png`: the ring on the brand gradient |
| 1:1 Box art | `BoxArt-2160.png`: the ring on the brand gradient |
| Store display images: 1:1 App tile icon, 300 × 300 | `AppTileIcon-300.png`: the ring on transparency |
| Store display images: 1:1, 150 × 150 | `AppTileIcon-150.png` |
| Store display images: 1:1, 71 × 71 | `AppTileIcon-71.png` |

The trailer, the 16:9 Super hero art, and the Xbox images stay empty. The hero art is only needed with a trailer, and Fernanda isn't offered on Xbox.

## Additional information

| Field | Value |
| --- | --- |
| Copyright and trademark info | Copyright (C) 2026 fairybow |
| Additional license terms | https://github.com/fairybow/Fernanda/blob/main/LICENSE |
| Developed by | fairybow |

A single URL in the license terms field shows as a link. Leaving it empty would put the app under Microsoft's Standard Application License Terms instead, which add restrictions the GPL doesn't allow.

## Pricing and availability

Every market, at a base price of $4.99, which Partner Center converts into each market's currency. Ukraine is its own market group at a price of 0, so it's free there. There's no free trial: the free download already lets anyone try it.

## Properties

| Field | Value |
| --- | --- |
| Category | Productivity |
| Privacy policy URL | https://github.com/fairybow/Fernanda/blob/main/PRIVACY.md |
| Website | https://github.com/fairybow/Fernanda |
| Support contact | https://github.com/fairybow/Fernanda/issues |

## Age ratings

The questionnaire asks what the app contains and what it lets people do. For Fernanda the answer to each is no: it has no violence, sexual content, language, gambling, or drugs of its own; people don't talk to, share with, or find each other through it; it doesn't share a location; and it sells nothing inside the app. What a user writes is their own files, not content the app shows others. This should give the lowest rating in every region.
