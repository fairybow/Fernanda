# Changelog

[Skip to release entries](#releases)

---

# Boilerplate

(See [build_release_text.py](https://github.com/fairybow/Fernanda/blob/main/.github/scripts/build_release_text.py))

<!-- release-preamble-start -->

**Fernanda is a plain-text writing app for fiction, poetry, and long projects.**

This is a soft release. For a full feature list, see [Features.md](https://github.com/fairybow/Fernanda/blob/main/Fernanda/docs/Features.md). For past release details, see [CHANGELOG.md](https://github.com/fairybow/Fernanda/blob/main/CHANGELOG.md)

> [!WARNING]
> You should not trust your writing entirely to beta versions of this software. Regardless, always make regular backups of your work.

<!-- release-preamble-end -->

<!-- release-known-issues-start -->

## Known Issues

- A file changed outside Fernanda (by a sync client or Git) less than a second before an autosave can be written over by that save
- If `fernanda.json` or a vault's `settings.json` or `appearance.json` has a mistake in it (a stray comma, say), Fernanda falls back to defaults and overwrites the file at the next change, losing what was in it
- Starting Fernanda while it's already open doesn't bring its window forward
- Switching branches is refused while you have uncommitted changes. Commit or discard them first. Setting them aside (stashing) is planned
- A pull only fast-forwards: if you've committed on two computers, the next pull is refused and nothing is merged
- The Git page has no commit history yet, and no way to undo or amend a commit. Both are planned
- A vault reads its settings only when it opens. If a discard, pull, or sync changes them on disk, the open vault keeps its old settings, and your next settings change writes them back over the new ones. Writing history from other computers is likewise read only when the vault opens
- Discard all changes over a great many files can freeze the window for a moment
- The Linux AppImage doesn't start on Ubuntu 22.04, Debian 12, Linux Mint 21, or other distros of that age. It runs on Ubuntu 24.04, Debian 13, Fedora 38 and later, and Arch
- The Spanish translation is an unreviewed draft
- On Linux without a compositing window manager, menus and drop-down lists may show dark corners outside their rounded edges
- On macOS and Linux, a window's title bar isn't matched to its theme
- With **Use theme colors in PDFs** on, colored text in a PDF can be hard to read in a strongly colored dark theme, such as Snooze
- File paths, and web addresses without `http://`, `https://`, or `www.`, are spellchecked piece by piece, so parts like "github" and "com" are marked
- Spelling suggestions can take a moment to appear for a long or badly garbled word
- Pop-out windows can reopen behind their vault window
- Closing all windows at once from the Windows taskbar reopens only one vault on the next launch
- A file that can be reached two ways, through a symlinked folder and directly, is two documents, which can save over each other
- macOS and Linux builds are not well-tested

<!-- release-known-issues-end -->

<!-- release-footer-start -->

## Installation

**Windows:** Download and run the installer below.

**macOS:** Download the `.dmg`, open it, and drag Fernanda to Applications.

**Linux:** Download the `.AppImage`, make it executable (`chmod +x`), and run.

> [!NOTE]
> **Windows:** This build is unsigned, so Windows Defender SmartScreen will likely show a warning. Click **More info -> Run anyway** to proceed.
>
> **macOS:** This build is unsigned. You may need to right-click and select **Open** the first time, or allow it in **System Settings -> Privacy & Security**.

## Updating

**Windows:** Download the newest installer, ensure Fernanda is closed, then run the installer and install to the same directory (default `C:/Program Files`), overwriting.

**macOS:** Replace the app in Applications with the new version from the `.dmg`.

**Linux:** Replace the old `.AppImage` with the new one.

## Uninstalling

**Windows:** Run the uninstaller (`unins000.exe`) or remove via **Add or Remove Programs** as usual.

**macOS:** Drag Fernanda from Applications to the Trash.

**Linux:** Delete the `.AppImage`.

Uninstalling leaves these folders in place. The first holds only app data and is safe to remove. Each vault's `.fernanda/` holds its settings, the words you've added to its dictionary, and its writing history. `Documents/Fernanda/` holds your writing, any rescue copies of changes Fernanda couldn't save, your vaults' snapshots and backups, and your custom themes: delete it only if you mean to. They're in `.rescue-copies`, `.snapshots`, `.backups`, and `.themes`, which macOS and Linux hide unless hidden files are shown.

| Folder | Location | Contents |
|---|---|---|
| App data | `AppData/Local/Fernanda` (Windows), `~/Library/Application Support/Fernanda` (macOS), `~/.local/share/Fernanda` (Linux) | Known vaults, session, logs, spelling dictionaries |
| Default vault location | `Documents/Fernanda/` | Your vaults, the Common Vault, rescue copies (`.rescue-copies`), snapshots and backups (`.snapshots`, `.backups`), and custom themes (`.themes`) |
| Per-vault settings | `.fernanda/` inside each vault | Settings, layout, the vault's dictionary, and writing history |

## Platforms

Windows (x64), macOS (ARM), and Linux (x86_64).

> [!NOTE]
> macOS and Linux builds are available but not well-tested. Bug reports are welcome!

## Privacy

Fernanda never sends your writing anywhere. The only thing it sends on its own is a daily check with GitHub for a newer version, which you can turn off when installing on Windows or in Settings → General. See the [privacy statement](https://github.com/fairybow/Fernanda/blob/main/PRIVACY.md).

:heart:

<!-- release-footer-end -->

---

# Notes

- For release note links: use `blob/main` for evergreen links; use `blob/<tag>` for links to a specific release's snapshot!
- For diffing against previous release: `https://github.com/fairybow/Fernanda/compare/<tag>...main.diff`
- Release commands:

```
git tag v0.0.0-beta.0 [must match tag part of entry title (see below)]
git push origin v0.0.0-beta.0
```

---

# Release Entry Template

```
# 0.0.0-beta.0 (Title) - tag v0.0.0-beta.0

## What's New?

- ...
```

---

<a id="releases"></a>

# 0.33.0-beta.0 (Matching Themes) - tag v0.33.0-beta.0

## What's New?

**Match themes.** Choose a theme for the window or the editor, and the other now changes with it, if it has one by that name. This is on to begin with, and changes nothing until you next choose a theme. To mix themes freely, turn off **Settings → Appearance → Match themes**.

(To put **Pocket (Shell)** or **Snooze (Shell)** around their respective themes, choose the shell last. Those are only for the window, so the editor, without a name match, will stay as is.)

**Two more custom themes.** **Hearth**, cream and orange on dark brown, and **Oxblood**, cream and rose on dark red.

**Smaller changes.**

- Long lists in Settings, such as the fonts, show 12 rows at a time and scroll, rather than filling the screen

**Fixed.**

- The current line highlight could have a thin gap where the text ended
- Text marked with Markdown's highlighting (`==like this==`) lost its yellow background while the cursor was on its line

See [Themes and accent colors](https://github.com/fairybow/Fernanda/blob/v0.33.0-beta.0/Fernanda/docs/Features.md#themes-and-accent-colors) for the details.

---

# 0.32.0-beta.0 (Themes) - tag v0.32.0-beta.0

## What's New?

**Themes.** In **Settings → Appearance**, the window and the editor each have a theme, chosen for each vault: **System** (the default, following your computer's light or dark mode), **Light**, **Dark**, or **Custom**. A dark window can hold a light page, or the other way around.

**Ten custom themes.** Choose **Custom**, then pick one from the list beside it.

- **Cuttlefish**, purple-black ink and teal on white paper, and **Kraken**, its dark counterpart
- **Lapis**, beige and gold on deep blue, and **Limestone**, its light counterpart
- **Pocket** and **Pocket (Alt)**, an early handheld game's screen, with **Pocket (Shell)** to go around it
- **Snooze** and **Snooze (Alt)**, an alarm clock's display, with **Snooze (Shell)** to go around it

**Make your own theme.** A theme is a short file of colors. Click **Show folder** in **Settings → Appearance**, and save a file like this one there as `Moss.json`. It's now in the list as Moss.

```json
{
    "window": {
        "background": "#20281f",
        "text": "#d8e0cc"
    },
    "editor": {
        "background": "#2a3428",
        "text": "#d8e0cc",
        "accent": "#a3c585"
    }
}
```

Edit the file while Fernanda is open, and the new colors show each time you save it, with no restart. If a mistake keeps it from being used, such as a missing comma, you see **System**'s colors until you fix it. Everything but `background` and `text` is optional. [Custom themes](https://github.com/fairybow/Fernanda/blob/v0.32.0-beta.0/Fernanda/docs/Features.md#custom-themes) lists every color, and what's used for one you leave out.

**Accent colors.** The window and the editor each have one, set under their themes. The window's is used for buttons, switches, and pins, and the editor's for headings, links, and selected text. Each follows its theme, or your system's accent if the theme has none, until you choose one.

**PDFs follow the editor's theme.** They're now recolored when the editor is dark, whatever your system is set to, unless **PDFs follow dark mode** is off. Turn on **Use theme colors in PDFs** to see them in a custom theme's own colors.

**Smaller changes.**

- The pin, close, and new tab buttons are larger, and switches that are off are easier to see in dark mode
- The line between two panels lights up when you point at it to resize them
- Web addresses starting with `http://`, `https://`, or `www.` are no longer spellchecked in any file, in quotation marks or brackets too
- Accents and selected text no longer fade when another window is in front
- The current line highlight is a faint shade of the editor's accent, no longer red on a dark page. A custom theme can set its own
- Scrolling through Settings no longer changes the lists and sliders under the pointer
- The beta warning, and the message about rescue copies when Fernanda starts, open in the middle of the screen

**Fixes.**

- Fernanda could crash if a file was deleted by another program while the right-click menu of its tab, its text, or a link in a PDF was open. With other tabs open, the tab menu could close or pin the wrong one
- A spelling suggestion could be inserted in the wrong place if the file was changed by another program while the menu was open

See [Themes and accent colors](https://github.com/fairybow/Fernanda/blob/v0.32.0-beta.0/Fernanda/docs/Features.md#themes-and-accent-colors) for the details.

---

# 0.31.0-beta.0 (Markup Styling and PDF Dark Mode) - tag v0.31.0-beta.0

## What's New?

**Markdown, styled as you write.** `.md` and `.markdown` files show their formatting in place, much as ghostwriter does, with the marks left in view, faded.

- Headings are bold and sized by level, emphasis is italic, and strong text is bold. In an italic font, emphasis is upright
- Code is in mononoki on a rounded panel, with nothing inside it styled, and quotes sit on a panel of their own
- Headings, emphasis, code, quotes, and list markers are in the accent color. Links and task boxes are in the link color, with a link's address faded
- Bare web addresses, `~~strikethrough~~`, Obsidian's `==highlight==`, and nested list items (tabs or spaces) are styled too
- Spelling isn't checked in code, link addresses, or web addresses
- **Settings → Editor** has **Style Markdown**, with **Large headings** and **Accent color**, and **Markup opacity** for how strongly the marks show

**Fountain, styled as you write.** `.fountain` screenplays are styled the same way, by Fountain 1.1's rules.

- Scene headings and sections are bold and in the accent color, character cues bold, transitions bold and dimmed, and lyrics italic
- Scene numbers, cue extensions, parentheticals, synopses, notes, and boneyard are dimmed
- `*italic*`, `**bold**`, and `_underline_` are styled within a line
- Spelling isn't checked in scene heading prefixes, scene numbers, or character names
- **Settings → Editor** has **Style Fountain**, with **Accent color**

**Fonts for Markdown and Fountain.** Markdown files have a font of their own, Lato by default, and Fountain screenplays have theirs, Courier Prime. Change either under **Settings → Appearance**, or turn it off with **Use the text font for Markdown** or **Use the text font for Fountain**. (Literata remains the text font default.)

**Following links in Markdown.** Ctrl+click a link to follow it (Cmd+click on macOS), with Shift for a new tab, or right-click it for **Open link** and **Copy link address**. Web addresses open in your browser, `#heading` links jump to the heading, and file links open in the same tab, so the back arrow returns you. A link without an extension finds the file by name.

**Markdown for new files.** **Settings → Editor → New files** makes a vault's new files Markdown, from the file tree, Ctrl+N, and Go to File. The tree then labels `.txt` files instead of `.md`.

**Changing the font size.** Ctrl+wheel over the text, or Ctrl+= and Ctrl+-, changes the vault's font size one point at a time. Ctrl+0 sets it back to 12.

**Converting between plain text and Markdown.** Right-click a file in a file tree for **Convert to Markdown** or **Convert to plain text**. Open tabs stay open, change extension, restyle, and keep their undo. If a file of the new name already exists, the conversion is refused.

**PDFs in dark mode.** In dark mode, PDF pages are recolored to match: white paper becomes the dark background, and black text becomes light. Other colors keep their hue with their lightness flipped (red stays red, dark blue turns light blue), and pictures are flipped too. Turn it off for a vault in **Settings → Appearance → PDFs follow dark mode**. Switching the system between light and dark recolors open PDFs.

**Links in PDFs.** Click a link to follow it. Web addresses open in your browser, and links to other places in the PDF scroll there. Resting the pointer on a link shows its address, and right-clicking offers **Open link** and **Copy link address**.

**Smoother PDF zoom.**

- Ctrl+wheel zooms toward the pointer, and other zooms hold the middle of the view
- The first step out of fit starts from the size shown, not from 100%
- Pages no longer flash white on a resize, and a resize keeps your place
- A PDF changed outside Fernanda reloads where you were

See [Features.md](https://github.com/fairybow/Fernanda/blob/v0.31.0-beta.0/Fernanda/docs/Features.md#markdown), [Fountain](https://github.com/fairybow/Fernanda/blob/v0.31.0-beta.0/Fernanda/docs/Features.md#fountain), and [PDFs and images](https://github.com/fairybow/Fernanda/blob/v0.31.0-beta.0/Fernanda/docs/Features.md#pdfs-and-images) for the details.

---

# 0.30.0-beta.0 (Snapshots and Backups) - tag v0.30.0-beta.0

## What's New?

**Rescue copies.** When your latest changes can't be saved to their file (a full disk, a file another program has locked, a drive unplugged), Fernanda now copies them to `Documents/Fernanda/.rescue-copies` and tells you, so nothing you typed is lost.

- Closing a window whose files won't save asks whether to keep it open or close it and keep copies. Before, the window couldn't close until they saved
- A tab closed over a file that won't save, and a file with unsaved typing that's deleted outside Fernanda or on a drive that goes away, are copied too, with a message and a **Show Folder** button. Before, that typing was lost
- Unsaved typing that a change from outside Fernanda replaces (another editor, a sync, Git) is copied too. The change is still taken in, and Undo still brings the typing back. Before, Undo was the only way back, until Fernanda closed
- Changes that still won't save when you quit or log out are copied, and Fernanda tells you about them the next time it starts
- Each rescue goes in its own dated folder, with your files under their vault's name, at their place in the vault, so restoring is copying back. Copies are never deleted for you

See [Features.md](https://github.com/fairybow/Fernanda/blob/v0.30.0-beta.0/Fernanda/docs/Features.md#rescue-copies) for the details.

**Snapshots and backups.** While a vault is open, Fernanda now saves a zipped copy of it every 15 minutes, if anything in it has changed, to `Documents/Fernanda/.snapshots`, and keeps the 20 newest. **Back up now**, in Settings → Backups, saves one to `Documents/Fernanda/.backups` whenever you want a restore point, and those are never deleted.

- Settings → Snapshots turns them off, or changes how often and how many to keep
- Unsaved text is saved first, so a copy holds what's on screen. Git's own folder and the window layout are left out
- Files over 500 MB are left out, and a vault whose other files come to more than 2 GB isn't copied. Nothing is written if it would leave less than 1 GB free on the disk. The settings pages say when this happens, and name what was left out
- Unzip one to get the vault's folder back as it was

See [Features.md](https://github.com/fairybow/Fernanda/blob/v0.30.0-beta.0/Fernanda/docs/Features.md#snapshots) for the details.

**Back and forward in a tab.** Each tab now keeps its own history, as in Obsidian. **Navigate back** (Ctrl+Alt+Left, or your mouse's back button) takes a tab back to what it showed before, at the same cursor, scroll, and zoom, and **Navigate forward** (Ctrl+Alt+Right, or the forward button) returns. Both are in the View menu too, and work in pop-outs and in pinned tabs.

Each pane now has a header over its tab, as Obsidian's tab title bar does: back and forward arrows, greyed when there's nowhere to go, and the path of the file it shows, from the vault's root. In a narrow pane the file's name keeps its full width and the folders shorten around it. Your mouse's back and forward buttons step the pane under the pointer, even one you haven't clicked into yet. To hide the header, turn off **Settings → Appearance → Show tab title bar**.

- Opening a file over a tab and going back is no longer a loss: the last 20 text files closed or replaced keep their undo history, so Ctrl+Z still undoes what you typed before
- A file deleted since is skipped, and a renamed or moved one is followed. Diff tabs are part of the history too
- A tab's history lasts while it's open and isn't kept between launches, as in Obsidian

**Importing files.** **File → Import…**, or **Import** in a file tree's right-click menu, brings files into the vault from anywhere on your computer, one or several at a time, at the vault root or in the folder you right-clicked. Text files, PDFs, and images are copied in unchanged. Word documents (`.docx`) are converted to plain text, each as a `.txt` file with the document's name.

- One import can mix types, and a name that's taken gets a number
- In a Word document, each paragraph becomes a line, with tabs and line breaks kept. Tracked changes come in as if accepted, fields as the text they show, text boxes after the paragraph they're anchored to, and tables row by row
- Footnotes and endnotes are marked in the text as `[1]`, `[2]`, and so on, in the order they appear, and listed after it
- The dialog opens in the folder you last imported from
- Formatting, list numbers and bullets, headers and footers, comments, and images are left behind
- A file that can't be imported leaves nothing behind, and one message lists every file that didn't import and why
- Zip files are read with [miniz](https://github.com/richgel999/miniz), now listed under **Settings → General → Licenses**

See [Features.md](https://github.com/fairybow/Fernanda/blob/v0.30.0-beta.0/Fernanda/docs/Features.md#importing) for the details.

**The menu bar is remembered.** Each vault now remembers whether its window shows the menu bar, so it stays as you left it the next time the vault opens. Ctrl+M and **View → Toggle Menu Bar** still show and hide it, and there's a new switch for it in **Settings → Appearance → Show menu bar**. On macOS, where the menus are in the system's menu bar, the switch and Ctrl+M (Cmd+M there) are left out.

**Fixed**

- Dragging a scroll bar could leave a row lit after the pointer had moved off it, in the file trees, the Git page's changes list, Go to File, Manage Vaults, and Settings' list of pages. While a scroll bar is dragged, the list only notices the pointer when it scrolls, so moving off the rows without scrolling, or letting go outside the list, left the last row highlighted. Lists now follow the pointer for the whole drag
- Hovering a tab hid the divider on its right but kept the one on its left, so the hover looked lopsided. A hovered tab now keeps both dividers
- Switching to the Git page selected the first changed file. Now nothing is selected until you click a file, and clicking below the files, or on the header beside the count, clears the selection
- Opening the file already showing in the current tab (double-clicking it in the file tree, or choosing it in Go to File) put the cursor and scroll back at the top. The tab now keeps its place
- Closing a file's last tab while a Git switch, pull, or discard was running wrote what you'd typed over the version Git was bringing in. Fernanda now keeps your typing until Git finishes, then takes in Git's version, and Ctrl+Z brings your typing back
- A vault opened on a drive's root showed a blank name in Manage Vaults and the vault menu, and a different name in each other place. It's now named for the drive's label, or its letter if it has none, everywhere, and Manage Vaults no longer offers to rename it
- **Create new vault** and **Open folder as vault** opened their dialogs beside the program when the folder you last used had since been deleted, renamed, or unplugged. They now start in `Documents/Fernanda` instead

---

# 0.29.0-beta.0 (Git Discard All and Writing History) - tag v0.29.0-beta.0

## What's New?

**Writing history.** Fernanda now keeps track of how much you write in each vault, today and over the vault's life. Open it from **File → Writing History…**, or click the word counter in the status bar.

- **Net words** (words added minus words deleted), **words written** (words added, with nothing taken off for cutting), and **time writing**, for today and over the vault's life, along with how many days you've written
- Every edit you make counts: typing, pasting, cutting, find and replace, undo, and redo. Changes made outside Fernanda (including by Git) don't count
- Writing counts toward the vault whose window it's done in, pop-outs included, so a Common Vault file edited in a project's window counts toward the project
- The dialog doesn't block any window, so it can stay open while you write, and its figures update as you go
- Each computer keeps its own record in the vault's `.fernanda/history/`, so a vault synced between computers, or committed with Git, adds up the writing done on all of them. Each file is named with a code made from its computer's machine ID, and the ID can't be worked out from the code

See [Features.md](https://github.com/fairybow/Fernanda/blob/v0.29.0-beta.0/Fernanda/docs/Features.md#writing-history) for the details, and for how it compares with Scrivener's Writing History.

**Discard all changes.** Right-click the header above the Git page's changes list (the box that checks every file, and its count) for **Discard all changes…**, as in GitHub Desktop. It discards every listed file, checked or not. It always asks first, with Cancel as the default, and the question names the files when there are ten or fewer, or else gives their count.

- Conflicted files and submodules are left out, and the question says how many
- When the vault is inside a larger repository, the question says how many of the files are outside the vault
- A file the trash refuses (on a network share, for instance) is left as it was, and a message names it. If Git stops partway, a message says so, and discarding the files still listed finishes the job

**Discarded files can be restored to the vault.** A discarded file now goes to the system trash from the vault itself, so restoring it from the trash puts it back in the vault with its changes. Before, a copy went to the trash, and restoring it put it in a temporary folder. On macOS, Finder offers no Put Back for anything an app moves to the trash: drag it back instead.

**British English spellcheck.** Fernanda now comes with a British English dictionary alongside US English, for writers in the UK and in most Commonwealth countries (Singapore, Australia, India, and elsewhere). Choose it per vault in **Settings → Editor**, under the spelling language.

- A vault you haven't chosen a language for now starts in your system's language: British English if your system is set to English anywhere but the United States, and US English in the United States
- Another language starts as itself too. If Fernanda has no dictionary for it, it's listed as not installed and nothing is checked, rather than checking your writing against an English dictionary. Put its Hunspell dictionary's two files in the dictionaries folder (**Open folder**, beside the language list) and it starts working
- Vaults with a language already chosen are unchanged

**Git**

- The Git page and diff tabs now update when Fernanda writes its own files in the vault (its settings, dictionary, and writing history), not only when the window comes forward

**Microsoft Store.** Fernanda is now [in the Microsoft Store](https://apps.microsoft.com/detail/9NJMQV8QR056). Buying it there supports Fernanda's development. It stays free here, and the two are the same app.

**Issues.** Bug reports and feature requests now have their own forms. If something doesn't work, or you'd like Fernanda to do something it doesn't, please [open an issue](https://github.com/fairybow/Fernanda/issues/new/choose).

**Fixed**

- A file changed from elsewhere while a discard question was up (committed from a terminal, say) could make the discard fail after every file had already gone to the trash, leaving them missing from the vault. A discard now reads Git's status when you confirm
- A window closing partway through a discard could leave the files it was restoring missing from the vault
- Discarding a changed submodule sent its whole folder to the trash, including the edits and untracked files inside it
- At a display scale like 125% or 150%, some lines came out thicker than others: the rules in Settings and Writing History, menu separators, the lines between panes, and the marks between tabs. They're now all the same thickness
- With more than one window open, quitting from another window, or coming back to Fernanda after a vault's folder was deleted, while the warning for a file that isn't UTF-8 or the "Couldn't save" message was up could crash Fernanda. Those two messages now block every window until they're answered, and a vault whose folder is gone is closed only once no dialog is open

---

# 0.28.0-beta.0 (A New Number) - tag v0.28.0-beta.0

## What's New?

**Version 0.28.** The original Fernanda, from years ago, reached version 0.27.1, and some download sites and package managers still list it as the newest Fernanda. This release jumps past it, so they know this Fernanda is the newer one. The number is the only thing that jumped: this release follows 0.12.0-beta.0.

**A website.** Fernanda now has a home at [fernanda.fairybow.com](https://fernanda.fairybow.com).

**Coming to the Microsoft Store.** Fernanda will also be sold in the Microsoft Store, as a way to support its development. It stays free here, and the two are the same app. The Store keeps its own version up to date, so that version doesn't check GitHub for updates; the [privacy statement](https://github.com/fairybow/Fernanda/blob/v0.28.0-beta.0/PRIVACY.md) says so.

- The macOS build is now made on macOS 15, since GitHub has retired the macOS 14 machines that made it

---

# 0.12.0-beta.0 (Git and Focus Timer) - tag v0.12.0-beta.0

## What's New?

**Git.** For a vault inside a Git repository, Fernanda can now show what's changed, commit it, and work with branches and the remote. It does what GitHub Desktop does, in Fernanda's own sidebar and tabs, using the Git installed on your computer. Without Git, or for a vault in no repository, nothing changes.

- **Files** and **Git** buttons appear at the top of the sidebar when the vault is in a repository. Ctrl+Shift+G, or **View → Git**, switches between them. The rest of the window works as usual while the Git page shows
- The Git page lists every changed file, with a colored mark for added, modified, deleted, or renamed. Double-click a file to open its diff in a tab: removed lines in red, added in green, and the words that changed marked within each line. A diff follows its file as you type and save
- Check the files you want, write a summary, and **Commit to *branch*** (or Ctrl+Enter). Only the checked files are committed
- Right-click a file to **Discard changes**. It always asks first, and a copy of what's discarded goes to the system trash. A tab showing the file reloads in place, so Ctrl+Z there brings the changes back
- The branch button switches branches, makes a new one (taking your uncommitted changes along), switches to a branch from the remote, and opens GitHub's page for a new pull request
- The sync button does what GitHub Desktop's does: publishes a new branch, pulls when commits are waiting, pushes when there are commits to send, or else fetches, with how many commits are waiting (↓) and to send (↑) beside it. A pull keeps your uncommitted changes
- Typing while Git updates your files is never written over what Git brings in. If Git changes the file you're typing in, the tab shows Git's version, and Ctrl+Z brings back what you typed
- Fernanda never contacts the remote on its own: only when you click the sync button. Signing in is left to Git, through whatever credential manager or SSH agent it's set up with
- A repository owned by another user on your computer, as one on an exFAT USB drive often is, shows GitHub Desktop's **Trust repository** button instead of the changes (though note that, at this moment, Fernanda is not hardened to work with removable drive content)
- **Show Git**, in Settings → Git, turns it off for a vault

See [Features.md](https://github.com/fairybow/Fernanda/blob/v0.12.0-beta.0/Fernanda/docs/Features.md#git) for everything the Git page does, and where it differs from GitHub Desktop (our exemplar for Git UI behavior).

**Focus timer.** A timer for writing in focus periods, with a short break after each and a longer one after several. It's off until you turn it on for a vault, in Settings → Focus timer.

- A button beside the gear at the bottom of the sidebar. Click it to start, pause, or resume. A ring around it empties as the period runs
- Right-click it to skip to the next period or reset, and to see the time left and how many focus periods you've completed (though at the moment, the time left does not update in place)
- When a period ends, the next one waits for a click, and Fernanda's taskbar entry flashes if you're in another program
- Focus is 25 minutes, a short break 5, and a long break 15, after every fourth focus period. All of these can be changed in Settings

**Privacy**

- Fernanda has a [privacy statement](https://github.com/fairybow/Fernanda/blob/main/PRIVACY.md). In short: your writing never leaves your computer (aside from going to a repo, if you're using Git), and the only thing Fernanda sends on its own is the daily update check
- The Windows installer now shows the privacy statement and asks whether to check for updates automatically

**Beta alert**

- Each beta now opens with a reminder not to trust your writing entirely to a beta version, and to keep backups. "Don't show this again for this version" silences it until the next release

---

# 0.11.0-beta.0 (Common Vault Rework and Nested Vaults) - tag v0.11.0-beta.0

## What's New?

**The Common Vault is now a role any vault can have.** Right-click a vault in **Manage Vaults** and choose **Set as Common Vault**, or **Unset Common Vault** to have none. Every open window follows at once. Your current Common Vault stays the Common Vault.

- If the Common Vault's folder is deleted, or moved outside Fernanda, it's no longer recreated empty: there's no Common Vault until you set one
- Hovering over the drawer's header shows the Common Vault's name

**Nested vaults work together.** Vaults can sit inside one another, and a project vault can contain the Common Vault. Every window now shares one set of open files, so vaults that overlap stay in step:

- A file inside two open vaults is one document in every window. Before, each vault kept its own copy, so their autosaves could overwrite each other, and a rename in one could lose a few seconds of typing in the other
- Renaming, moving, or deleting a file or folder from either vault carries every window's tabs with it. A folder expanded in one window stays expanded after another window moves it
- A file moved out of a vault from another vault's window has its tabs closed in that vault's windows, and unsaved typing goes with the file. A file moved between a window's vault and the Common Vault gains or loses its Common Vault mark in place
- Renaming or moving a folder that holds another vault keeps that vault open at its new place, with its tabs, settings, dictionary, and spot in the vault list. Deleting one closes the vault's window at once, with a message

**Manage Vaults**

- **Rename** works on open vaults and the Common Vault too, which stay open under the new name. It checks the new name as you type, and allows a change of letter case alone
- A button beside **Recent vaults** lists vaults by name, A to Z or Z to A, or most recently used first. Your choice is kept
- A vault whose folder is missing no longer has a taller row

**File tree**

- **New file** and **New folder** open the folder they're made in, and select the new entry
- Clicking anywhere off a row's highlight clears the selection

**Fixed**

- A vault on a network share (`\\server\share`) showed as missing after a relaunch
- On Linux and macOS, a backslash in a file name was taken for a folder separator
- On Windows and macOS, one folder opened by two letter cases opened two windows
- Names Windows reserves, such as `COM¹`, were allowed in some places
- A rename onto the name of a file just deleted outside Fernanda could leave the deleted file open
- Opening or closing the Common Vault drawer could leave a row lit under the pointer

---

# 0.10.1-beta.0 (New Icon) - tag v0.10.1-beta.0

## What's New?

- A refined icon: the ring's colors now blend with a long, soft middle, and its edges are a darker shade of the same colors

---

# 0.10.0-beta.0 (Fernanda) - tag v0.10.0-beta.0

## What's New?

**Suzuri is now Fernanda.** Another writing app already uses the name Suzuri, so this one goes back to the name its earliest versions had. Nothing about how the app works has changed.

- A new icon
- **Fixed:** on macOS, the app's icon file held only a 16-pixel image, so the app showed a blurry or generic icon. It now has every size up to 1024 pixels
- The app's folders now carry the new name: its settings and data live in a `Fernanda` folder, new vaults go in `Documents/Fernanda/`, and each vault keeps its settings in `.fernanda/`

### Coming from Suzuri

Fernanda installs as a new app, next to Suzuri rather than over it, and doesn't pick up Suzuri's settings on its own. To carry everything over:

1. **Windows:** uninstall Suzuri, then install Fernanda. **macOS:** replace Suzuri in Applications with Fernanda. **Linux:** replace the Suzuri AppImage with the Fernanda one
2. In each vault, rename the `.suzuri` folder to `.fernanda`. It holds the vault's settings, layout, and dictionary
3. To keep your list of vaults and your other settings, copy the app data folder `Suzuri` to `Fernanda` (in `AppData/Local` on Windows, `~/Library/Application Support` on macOS, `~/.local/share` on Linux), then rename `suzuri.json` inside it to `fernanda.json`. (You may also want to rename paths within that JSON that reference the old name)

Your vaults themselves can stay where they are. If you skip step 3, open them again from **Manage Vaults**.

---

# 0.9.1-beta.0 (Fixes) - tag v0.9.1-beta.0

## What's New?

- **Fixed:** typing a space after punctuation that had gone before a closing bracket or quote gave two spaces: `(word), ` and a space became `(word),  `. That space now counts as the one you'd type next, and Enter there no longer leaves a space at the end of the line
- **Fixed:** closing a window with tabs open ran code on part of the window that had already been taken apart. No problems were seen from it, but it was the kind of mistake that can cause a crash
- Suzuri's description, shown in the Windows file properties and the Linux app menu, now reads "A plain-text writing app for fiction, poetry, and long projects"

---

# 0.9.0-beta.0 (Typing Helpers) - tag v0.9.0-beta.0

## What's New?

Suzuri can now help with brackets, quotes, and the punctuation after them as you type. Both helpers are on by default, and each can be turned off in **Settings → Editor → Behavior**, along with a switch for both.

- **Auto-pair brackets and quotes.** Typing `(`, `[`, `{`, a quote, or a backtick adds its closing match, when the cursor is at the end of a line or before a space or another closer. Before a word, you get just the opening character, so you can wrap text that's already there
  - Straight quotes don't pair after a letter or a number, so `don't` and `5'` are typed as they are
  - Curly quotes and guillemets (`“”`, `‘’`, `«»`, `‹›`) pair with their own closers
  - Typing the closer that was added steps over it, and Backspace between an empty pair deletes both
  - With text selected, typing an opening character wraps the text in the pair
- **Step past closing punctuation.** A second space typed just before a closing bracket or quote moves past it: `(word |)` becomes `(word) |`
  - Enter does the same when only closing characters are left on the line, so a paragraph that ends inside a bracket or quote ends after it
  - A comma, period, question mark, exclamation mark, semicolon, or colon typed straight after goes before the space: `(word), `
- Each of these undoes in one step

Also in this release:

- **Fixed:** a selection handle at the very start or end of a line was cut off by the edge of the text area
- **Fixed:** on the Editor settings page, Enter opened the dictionaries folder, as **Open folder** had become the page's default button. No button in Settings is a default now
- **Fixed:** the **Options** heading in Settings lit up on hover, as if it could be chosen
- The text in the editor now starts slightly lower on the page, leaving room for the selection handles

---

# 0.8.1-beta.0 (Fixes) - tag v0.8.1-beta.0

## What's New?

- **Fixed:** drop-down lists (in Settings, for example) showed a second, square edge around their rounded one, and could be too narrow for their longest choice. They're now drawn like the menus: rounded, with a soft shadow, and as wide as their box
- **Fixed:** a drop-down box's longest choice could lose its last character, as in "English (United States)"
- **Fixed:** clicking **Check for updates** moved the keyboard focus to the next setting

---

# 0.8.0-beta.0 (Languages) - tag v0.8.0-beta.0

## What's New?

Suzuri can now be used in another language, starting with Spanish.

- **Settings → General → Language** chooses the language of Suzuri's menus, settings, and messages. **System default** uses your system's language when Suzuri has it, and English otherwise
- **A new language takes effect when Suzuri starts again.** After you choose one, a **Relaunch** button appears next to the list. It closes Suzuri as Quit does and reopens it in the new language
- Text that Qt draws itself, such as the buttons in standard dialogs, follows the language too. Numbers and dates keep your system's format
- **The Spanish translation is a first draft** and hasn't been reviewed yet. Expect some awkward or mistaken wording

Also in this release:

- **Fixed:** at 100% display scaling, the X on tabs and the arrows in the file tree were drawn lopsided

---

# 0.7.0-beta.0 (Updates) - tag v0.7.0-beta.0

## What's New?

Suzuri can now tell you when a newer version is out.

- **Settings → General** is a new page. It shows the version you have and a **Check for updates** button. When a newer version is out, it names it, and **Open release page** takes you to the download
- **Suzuri checks on its own,** a few seconds after it starts and then once a day while it runs. To stop it, turn off **Check for updates automatically** in General. A check is one request to GitHub for the list of releases, and sends nothing about you or your files
- **A "download arrow" icon appears in the status bar** of every window when a newer version is found. Click it to see the update in General. It then stays hidden until a still newer version comes out
- Suzuri doesn't download or install updates itself. To update, download the installer from the release page and run it, just as you installed Suzuri

---

# 0.6.0-beta.0 (New Look) - tag v0.6.0-beta.0

## What's New?

Suzuri has a new look: flat, quiet, and rounded, and the same on Windows, macOS, and Linux.

- **Light and dark follow your system,** including when you switch while Suzuri is running. Your system's accent color marks the default button, a focused field, and the selected row in a list
- **Tabs:** the current tab is the color of the page below it, and the others are quieter until you hover over them
- **The sidebar** is lighter in light mode. Rows in the file tree get a soft highlight on hover and when selected, and a folder's highlight takes in its arrow. The Common Vault drawer's header highlights on hover too
- **Menus** are rounded, with a soft shadow
- **Go to File** has roomier rows, and the selected one is marked with a bar in the accent color
- **The editor** keeps a little space between the text and the pane's edges. The current line highlight is a soft blue on a light page and a muted red on a dark one
- Scroll bars are thin and have no arrows. The find bar sits on the page in the page's color

Also in this release:

- **Fixed:** the Common Vault mark on a tab now changes color with a light or dark switch

---

# 0.5.0-beta.0 (Go to File) - tag v0.5.0-beta.0

## What's New?

Go to File (Ctrl+O) can now take you back to recent files and create new ones.

- **Recent files come first.** With nothing typed, the files you've opened most recently are listed at the top, newest first and labeled RECENT, followed by every other file. If the top one is the file you're already in, the next one is selected, so Ctrl+O then Enter takes you back to the file before. Recent files are remembered per vault
- Common Vault files are now labeled COMMON instead of marked with an icon
- **Create a file by typing its name.** Enter creates it when nothing matches; Shift+Enter creates it even when something does. Hold Ctrl as well to open it in a new tab. A line under the search field shows what will be created, or what's wrong with the name
- Type a path to put the new file in folders, which are made if they don't exist yet (`drafts/Chapter 2`). New files are `.txt` unless you name them `.md`, `.markdown`, or `.fountain`. If the file already exists, it opens instead

Also in this release:

- **Fixed:** focus now lands in the editor after restoring a session, on the first click of a tab, and after dragging a tab to another pane or window
- A spelling language in a hand-edited `settings.json` must now be a plain dictionary name. Anything else is treated as not installed

---

# 0.4.0-beta.0 (Licenses) - tag v0.4.0-beta.0

## What's New?

Suzuri now credits everything it's built with.

- **Licenses**, under the version in Manage Vaults, lists Suzuri and everything it's built on or bundles: Qt, Hunspell, the English dictionary, the four bundled fonts, and the Lucide icons. Choose one to read its full license text
- Suzuri's own license, the GNU GPL v3, is first in the list

---

# 0.3.0-beta.0 (Edit Menu) - tag v0.3.0-beta.0

## What's New?

The rest of the usual editing commands are now in the menus.

- **Cut, Copy, Paste, Delete, and Select All** are in the Edit menu (Ctrl+M shows the menu bar) and in the text editor's right-click menu
- In the Edit menu they act on whatever text you're in, so they work in the find field as well as the editor
- In the right-click menu, commands that can't apply are greyed out: Cut and Copy with nothing selected, Paste with nothing on the clipboard
- **Copying keeps your text exactly as it is.** No-break spaces and other special characters used to be changed on the way to the clipboard. Copied text is now plain text only, so when you paste into Word or an email it takes on that document's formatting instead of bringing the editor's font with it

Also in this release:

- Selection handles now only appear (if enabled) once you've finished making a selection, when you let go of the mouse

---

# 0.2.0-beta.0 (Spellcheck) - tag v0.2.0-beta.0

## What's New?

Suzuri now has spellcheck.

- Misspelled words get a red wavy underline. The word you're typing isn't marked until you move on from it
- **Right-click** a marked word for up to five suggestions. Choosing one replaces the word, and one undo puts it back. Suggestions keep your apostrophe style, straight or curly
- **Add to dictionary** saves the word to the vault's own dictionary, `.suzuri/dictionary.txt`, which travels with the vault. Words added to the Common Vault's dictionary are accepted in every vault
- **Ignore** accepts a word until the vault is closed
- Added words are accepted in their possessive and hyphenated forms too: with "Pangloss" added, so are "Pangloss's" and "Pangloss-like" accepted
- US English is included. For another language, put a Hunspell dictionary (the `.aff` and `.dic` files LibreOffice uses) in Suzuri's dictionaries folder. **Settings → Editor → Spelling** has a button that opens it
- Checking can be turned off, and the language chosen, separately for each vault

Each vault checks one language at a time right now.

Also in this release:

- **Fixed:** the text editor's right-click menu opened to the left of the pointer when line numbers or a margin were on

---

# 0.1.0-beta.0 (Find and Replace) - tag v0.1.0-beta.0

## What's New?

Suzuri can now find and replace text in a file.

- **Ctrl+F** opens a find bar across the top of the text. Matches are highlighted as you type, and the bar shows which one you're on and how many there are
- **Ctrl+H** opens it with a second row for replacing. The arrow at the left of the bar shows or hides that row
- Enter or F3 goes to the next match, Shift+Enter or Shift+F3 to the previous
- **Match case** and **Whole word** narrow the search. Whole word leaves longer words alone, so replacing "fart" won't touch "farthing"
- **Replace all** changes every match at once, and one undo takes it all back
- Each tab has its own find bar, so two panes on the same file can search for different things

The search is for plain text in one file. Patterns and searching a whole vault aren't built yet.

Also in this release:

- The README now has a screenshot, a feature list, and build instructions

---

# 0.0.0-beta.1 (Soft Release) - tag v0.0.0-beta.1

## What's New?

A small release of fixes and safeguards.

- **Fixed:** on Windows, vaults, folders, and files with names outside the system's code page (emoji, and some accented or non-Latin letters) weren't handled correctly. Paths are now Unicode all the way through
- A vault now refuses any path that would step outside its folder, such as one containing `..`. Nothing in the app could produce one, but a hand-edited or damaged `workspace.json` could, and Suzuri would have opened and saved a file outside the vault
- If the views of a file open in more than one tab ever disagree about its text, Suzuri now notices and resets the view to the text that is being saved. No cause for this is known. It's a safety net
- Suzuri now has automated tests for its file handling, run on Linux and macOS for every change

---

# 0.0.0-beta.0 (Initial Release) - tag v0.0.0-beta.0

## What's New?

This is Suzuri's first public release.

Suzuri is a plain-text writing app for long-form fiction. Its design follows Obsidian: a vault is just a folder on your computer, and everything you write stays in ordinary files you own.

It's a hobby project, the writing app I've wanted for myself, and I hope to keep working on it for a long time. This release is the starting point: vaults, a file tree, tabs and split panes, pop-out windows, and autosave.
