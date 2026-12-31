# Features

Current version: 0.33.0-beta.0

What Fernanda does today. For what is planned, undecided, or deliberately left out, see [Future.md](Future.md). For how it is built, see [Architecture.md](Architecture.md).

## Vaults

A vault is a folder on your computer. Fernanda adds one hidden folder to it, `.fernanda/`, and otherwise leaves it alone: your files stay ordinary files that any other program can open.

- A vault can live anywhere. Opening a folder as a vault is all it takes to make one
- Several vaults can be open at once, each in its own window
- Quitting and relaunching reopens every vault that was open, with its windows, tabs, and layout
- Vaults may be nested inside one another, and may sit inside a Git repository. A project vault may even contain the Common Vault
- A file inside two open vaults is one document in every window. Renaming, moving, or deleting it from either vault carries every window's tabs with it, and a folder expanded in one window stays expanded after another window renames or moves it. Each vault keeps its own [order](#custom-order) for the folders they share
- A file moved out of a vault from another vault's window has its tabs closed in that vault's windows, and keeps them wherever it is still inside the window's vault. Typing not yet saved goes with the file
- Renaming or moving a vault's folder from the file tree of a vault that contains it keeps the vault open at its new place: its window, tabs, settings, dictionary, recent files, and entry in the vault list all follow. So does renaming or moving a folder that holds other vaults' folders
- Deleting a folder that holds another open vault closes that vault's window, with a message, as when its folder is deleted outside Fernanda
- One Fernanda process holds every open vault
- A folder linked into a vault (a symlink or junction) works as part of the vault. A file that can be reached two ways, through a link and directly, is two documents, which can save over each other. Keep a linked folder's target outside every vault, as Obsidian also asks

### The Common Vault

One vault can be shared by every project: the Common Vault, for templates, notes, and reference material you want within reach whatever you are working on.

- On first launch, Fernanda makes one at `Documents/Fernanda/Common Vault`
- Any vault can be the Common Vault: right-click it in Manage Vaults and choose Set as Common Vault. Unset Common Vault leaves you with none
- Every vault window shows it in a collapsible drawer under the vault's own file tree. Hovering over the drawer's header shows the Common Vault's name. The Common Vault's own window has no drawer
- A Common Vault file open in two windows is one document: an edit in one appears in the other as you type
- Tabs holding a Common Vault file are marked with a box icon, in the windows of vaults that don't contain the Common Vault. In a vault that does, its files are that vault's own. The icon follows its file: a file moved between the Common Vault and a window's own vault gains or loses it in place
- Words in its dictionary are accepted in every vault
- Can be opened as a window of its own, from the vault switcher
- Setting another Common Vault, or none, takes effect at once in every window: drawers appear or go, and a tab on a file that no longer belongs to either of its window's vaults closes
- Renaming it in Manage Vaults, or renaming or moving its folder from a vault that contains it, keeps it the Common Vault at the new place. Its own window, if open, stays open
- If its folder is deleted or moved outside Fernanda, or deleted from a vault that contains it, there is no Common Vault until you set one
- A Common Vault whose folder can't be found at launch, such as one on a drive that isn't connected, is unset as if the folder were gone. Set it again from Manage Vaults

### Manage Vaults

The vault picker. It opens on first launch, whenever there is no vault to reopen, and from the vault switcher or the File menu.

- Create new vault (a name and a location)
- Open folder as vault
- Both start in the folder the last vault was made in or opened from, or in `Documents/Fernanda` the first time or when that folder is gone
- Recent vaults, most recently used first, or by name, A to Z or Z to A. The button beside the list's title moves between the three orders, and the one chosen is kept. A vault whose folder is gone is shown as missing
- Right-click a vault to rename it, reveal it in the file explorer, set it as the Common Vault, or remove it from the list. Removing never touches the folder. The Common Vault's own entry offers Unset Common Vault in place of Set and Remove
- Renaming a vault renames its folder. A vault that is open, and the Common Vault, stay open under the new name
- A vault that is open can't be removed from the list until its window is closed. The Common Vault is removed by unsetting it, then removing it
- A new name is checked as you type, by the same rules as a new vault's
- A vault opened on a drive's root goes by the drive's label, or its letter if it has none, and can't be renamed from Manage Vaults. A drive that comes back under another letter is a new vault to Fernanda: open it again from its new letter. Its old entry is listed as missing, by its letter
- **Licenses**, under the version, lists Fernanda and everything it is built on or bundles (Qt, Hunspell, miniz, the dictionary, the fonts, and the icons), each with its license text

### Vault switcher

At the bottom of the sidebar. Lists your other vaults, most recently used first, opens the Common Vault (when there is one), and opens Manage Vaults. Choosing a vault that is already open brings its window forward.

## Saving

There is no Save command and no unsaved state.

- Every file exists on disk from the moment it is created. There are no untitled, in-memory documents
- Changes are written about a second after you stop typing, and at least every three seconds while you keep typing
- Everything is also written when Fernanda loses focus, on quit, and on logout. A window that closes writes the files it shows, and a snapshot or backup writes its vault's files first
- If a file can't be saved when its window closes, the window names the files and asks: keep it open, to close it again once the problem is fixed, or close it and keep copies of your latest changes (see [Rescue copies](#rescue-copies)). Keeping it open is the default
- Text is written back exactly as it was read, apart from your edits: line endings (LF or CRLF), a byte order mark, no-break spaces, and other special characters are preserved. A new file uses LF

### Rescue copies

When your latest changes can't be saved to their file (a full disk, a file another program has locked, a drive unplugged), Fernanda copies them to `Documents/Fernanda/.rescue-copies`, so nothing you typed is lost.

Fernanda never discards your writing without saving it, copying it to Rescue Copies, or telling you which files it couldn't. Two things are beyond it: a crash or power cut can lose the last few seconds of typing, which autosave hadn't reached yet; and if neither your file nor your Documents folder can be written, nothing can be saved, though Fernanda names the files.

Copies are made:

- When you close a window whose files won't save, and choose **Close and Keep Copies**
- When you close a file's last tab and it won't save
- When a file with changes not yet saved is deleted outside Fernanda, or the drive it's on goes away
- When a file with changes not yet saved is changed outside Fernanda (by another editor, a sync, or Git). The outside change is still taken in, and Undo brings your changes back too
- When you quit or log out with changes that still won't save

What you get:

- Each time, the copies go in a new folder named for the date and time. Inside it, each file is under its vault's folder name, at its place in the vault, exactly as it would have been saved. So a copy is a piece of your vault, and restoring it is copying it back
- A file whose vault's window had already closed when it was copied (closed within a moment of its drive going away, say) is at its full path instead, the drive or root a folder: `D/Novel/Chapter 1.md`
- A message names the files, with a **Show Folder** button. Copies made as Fernanda quits, or as you log out, are announced the next time it starts. A window you closed with copies says where they'll go before it closes
- If a copy can't be made either, the message names the files whose latest changes may be lost. For a file changed outside Fernanda, it says instead that Undo in the file still brings your changes back, so you can copy them somewhere safe before you close it
- The same changes are copied once, however many times Fernanda tries. If you delete a copy while its changes are still unsaved, they're copied again
- Your files themselves are left as they were last saved, and Fernanda keeps trying to save them while it runs
- Copies are never deleted for you. The folder sits beside your vaults, not in Fernanda's app data, so uninstalling Fernanda leaves it
- The folder's name starts with a dot, so it doesn't show in a vault's file tree, even one opened on `Documents/Fernanda` itself, and it sorts above your vaults. On macOS and Linux that hides it in the file manager too: use **Show Folder**, or show hidden files (Cmd+Shift+. in Finder, Ctrl+H in most Linux file managers)

### Snapshots

While a vault is open, Fernanda saves a zipped copy of the whole vault every 15 minutes, if anything in it has changed, to `Documents/Fernanda/.snapshots`. They're for getting back to where you were after a mistake or a loss: a file deleted or written over, a paste over a chapter, a sync gone wrong. Turn them off, or change how often and how many, in Settings → Snapshots.

- The first comes about 30 seconds after a vault opens, so each time you open it begins with a copy from before you've written anything
- A snapshot is skipped when nothing in the vault has changed since its newest one, so leaving a vault open, or opening it again, adds none
- Each vault keeps its 20 newest. When a new one would go past that, the oldest is deleted. How often (5 minutes to 4 hours) and how many (1 to 100) are the vault's own settings
- Every vault's snapshots, the Common Vault's included, go in the one folder, each named for its vault, when it was taken, and a short tag that tells apart vaults with the same name: `Novel_snapshot_2026-12-02_15-27-00_3f9a1c.zip`
- A vault that's renamed or moved gets a new tag and starts again from none. Its older snapshots stay in the folder and are never deleted for you; delete them yourself when you no longer want them
- Unzipping a snapshot gives back the vault's folder as it was. Restoring a file is copying it out
- The Snapshots page says when the newest was taken, or that the last one failed or wasn't taken and why (the next is tried at its usual time), names what the last one left out, and has **Show folder**

### Backups

**Back up now**, in Settings → Backups, saves a zipped copy of the whole vault to `Documents/Fernanda/.backups`, named for the vault and the time: `Novel_backup_2026-12-02_15-27-00.zip`. Backups are restore points of your choosing, and are never deleted for you.

- Nothing is made when nothing in the vault has changed since the last backup you made, and the page says so. Fernanda remembers that backup only while it runs, so the first backup after it starts is always made. A file counts as changed when its contents have, whatever its date says
- To back up the Common Vault, open it as a vault
- The page says when you last backed up since Fernanda started, or that a backup is waiting, running, failed, or wasn't made and why, names what the last one left out, and has **Show folder**

### What snapshots and backups hold

- Every file and folder in the vault, hidden ones and types Fernanda doesn't open included. Unsaved text is saved first, so a copy holds what's on screen
- Left out: `.git` (a repository keeps its own history, and can be far larger than the writing in it), each `.fernanda/workspace.json` (the window layout), folders linked into the vault, and the snapshots and backups folders themselves, if the vault holds them
- Also left out, and named on the Snapshots and Backups pages: files over 500 MB, and, on macOS and Linux, files and folders with a `\` in their names, which zip files can't hold
- A vault whose other files come to more than 2 GB gets no snapshots or backups, and the pages say so. Keep large files (video, audio, game folders) outside your vaults
- Nothing is written when it would leave less than 1 GB free on the disk, so a copy never takes the room your saves need. The pages say so
- While Git is switching branches, pulling, or discarding changes in the vault, neither is made, so a copy never holds a switch half done. A snapshot that comes due then is skipped, and one already running stops and leaves nothing; the next comes at its usual time. A backup waits, and is made once Git finishes, with what it brought in
- A backup asked for while a snapshot runs waits for it
- On Windows, while either is being made, Fernanda can refuse to rename, move, or delete a folder, if a file in it is being read just then. Try again once it's done
- The folders sit beside your vaults, not in Fernanda's app data, so uninstalling Fernanda leaves them. Like `.rescue-copies`, their names start with a dot: on macOS and Linux the file manager hides them, so use **Show folder**, or show hidden files
- Snapshots and backups are made on this computer and kept on its disk. They don't replace backing up your computer, or keeping a copy somewhere else

## Changes made outside Fernanda

Files are expected to be edited elsewhere too: in another editor, by Git, by a sync client.

- A file changed outside Fernanda reloads in place. The reload is one undo step, so Ctrl+Z brings back what you had. Changes not yet saved are copied first (see [Rescue copies](#rescue-copies))
- Fernanda also looks at a file each time it's about to save it. So a change it hasn't heard of yet, or never would, as on some network drives, is taken in the same way and not saved over
- A file deleted, moved, or renamed outside Fernanda has its tabs closed, in every window. Changes not yet saved are copied first (see [Rescue copies](#rescue-copies))
- Files and folders created, renamed, or removed outside Fernanda appear in the file trees on their own. In a folder with a [custom order](#custom-order), new ones go last
- If an open vault's folder is deleted or moved, Fernanda tells you and closes that vault's window when you return to it. It never recreates the folder. If it was the Common Vault's, there is no Common Vault until you set one
- A vault folder moved or renamed outside Fernanda is a new vault to Fernanda: open it again from its new place. Its settings and layout travel with it
- Many files changing at once (a Git checkout, a sync) are handled as one pass
- On Windows, while Fernanda is open, other programs can't rename or delete a folder if one of its subfolders has been expanded in a file tree, or holds an open file or one of the last 20 text files closed. Fernanda's own rename, move, and delete are unaffected

## Files

### Supported types

| Kind | Extensions |
|---|---|
| Text | `.txt`, `.md`, `.markdown`, `.fountain` |
| PDF | `.pdf` |
| Image | `.png`, `.jpg`, `.jpeg`, `.gif`, `.bmp`, `.tif`, `.tiff`, `.webp` |

Other files are hidden from the file trees and from Go to File, and can't be opened. So are files and folders whose names begin with a dot.

A file name with a period and no real extension (`Chapter 1. The Start`) is read as having an unsupported extension, so the file is hidden.

Text files are read as UTF-8. A text file that isn't valid UTF-8 (an old Windows-1252 manuscript, say) brings up a warning before anything changes, with a preview of the affected lines. Open Anyway converts it to UTF-8 on the spot, with the unreadable characters replaced by �; Cancel leaves the file untouched.

### File tree

- Folders first, then names in natural order (`Chapter 2` before `Chapter 10`), unless you put a folder in an order of your own (see [Custom order](#custom-order))
- File names are shown without their extension. Every type but the one the vault makes new files as shows its extension at the right edge of the row (`MD`, `PDF`, `FOUNTAIN`): `.txt` goes unlabeled, or `.md` once new files are Markdown. A Common Vault tree follows the window it's in
- Expanded folders are remembered per vault
- Double-click a file to open it
- Right-click a file: Open in new tab, Open to the right, Open in new window, Rename, Delete. A `.txt` file also has Convert to Markdown, and a Markdown file Convert to plain text (see [Markdown](#markdown))
- Right-click a folder: New file, New folder, Import, Rename, Delete. One in a custom order also has Sort by name
- Right-click empty space: New file, New folder, Import (at the vault root), and Sort by name when the vault's top level is in a custom order
- New file and New folder open the folder they're made in, and select the new entry. A new file opens in the editor too
- New files are plain text (`.txt`), or Markdown (`.md`) if **Settings → Editor → New files** says so. The setting is the window's vault's, so a new file in the Common Vault's tree takes it too. An imported Word document is always `.txt`
- Click anywhere off the rows to clear the selection
- Drag a file or folder onto a folder to move it there, or onto empty space to move it to the vault root. Folders expand when hovered and the tree scrolls while dragging
- Drag a file or folder between two others in its folder to rearrange them
- Drag a file onto an editor pane to open it there
- Delete always asks first, and moves the entry to the system trash. If the trash refuses it (a network share, for instance), nothing is deleted. On macOS, Finder offers no Put Back for anything an app moves to the trash: drag it back instead
- Names are checked as you type for characters and names the operating system forbids

### Custom order

Any folder, and the top level of the vault, can be put in an order of your own, such as the order of a draft's chapters.

- Drag a file or folder between two others in the same folder. A line shows where it will land. That first drag is all it takes: there's nothing to turn on
- The first drag sets the place of everything the folder shows, not only of what you dragged
- Drag something at the vault's top level onto the empty space under the files to put it last. That puts the top level in a custom order too
- Files and folders mix freely, so a prologue can come before Part One
- Each folder is ordered on its own. The folders inside it, and every other folder, stay sorted by name until you rearrange them too
- A folder in a custom order has a mark at the right edge of its row. The vault's top level has no row, so no mark
- Something dragged into a folder already in a custom order can be dropped right where you want it. A folder sorted by name sorts it by name with the rest: only rearranging a folder's own contents gives it a custom order
- On a folder's row, the top and bottom edges mean beside the folder, and the middle means into it. To drop something just below an open folder that's the last in its own folder, close it first
- New files and folders go last, and so do imported files. Renaming something in Fernanda keeps its place
- A folder renamed or moved in Fernanda keeps its order. So does one restored from the system trash. A new folder with an old one's name starts sorted by name
- Something renamed outside Fernanda goes last, since all Fernanda can see is that one name went and another came. Several new things that came from outside are sorted by name among themselves
- Something that goes missing and comes back, restored from the trash or by a Git switch, returns to its place, unless you've rearranged its folder in the meantime
- **Sort by name,** in the right-click menu, goes back to sorting by name. It asks first, since the order can't be brought back
- The order is kept in the vault, in `.fernanda/order.json`, so it travels with the vault. Fernanda reads it again after a Git switch, pull, or discard, and whenever you come back to Fernanda
- If the file is damaged (by a merge conflict, say), every folder is sorted by name, and Fernanda leaves the file alone until it's fixed or deleted. If a merge leaves a name in one folder twice, its first place counts
- If the file can't be opened, as when another program has it locked, folders stay in the order they were in. If that happens as the vault opens, they're sorted by name until you next come back to Fernanda with the file free
- If the order can't be saved when you drag something, a message says so and the folder's order stays as it was. Something dragged in from another folder is still moved, and goes after everything in the order
- Renaming, moving, or making something still works while the order can't be saved, but its place isn't kept, and no message says so. It goes after everything in the order, at once or when Fernanda next reads the file. Drag it back to where it was. A folder renamed or moved then also loses its own custom order, and those of the folders inside it, and is sorted by name
- When vaults are nested, each keeps its own orders for the folders they share. A folder moved from the outer vault into the inner one arrives there sorted by name. Something made from the outer vault's window counts as coming from outside in the inner one: if its name is one the inner vault's order still holds a place for, it takes that place, and a folder takes the order kept under its name
- Files are never renamed or moved to order them, so other programs still list them by name. For an order that shows everywhere, start names with numbers: `00 - Prologue`, `01 - Chapter 1`, `02 - Chapter 2`
- Go to File doesn't follow it

### Importing

File → Import…, or Import in a file tree's right-click menu, brings files from anywhere on the computer into the vault: at the vault root from the File menu, or in the folder that was right-clicked. Several can be chosen at once, of any importable types. Each file's extension decides what happens to it:

- A file Fernanda opens (see [Supported types](#supported-types)) is copied in unchanged, byte for byte, under its own name
- A Word document (`.docx`) is converted to plain text, as a `.txt` file with the document's name
- Any other file is refused, even one typed into the dialog's name box

Whatever the type:

- A name that's taken gets a number (`Chapter 1 1.txt`, `map 1.png`). A name beginning with a period loses it, so the file isn't hidden
- A file already in the vault can be imported too, as a numbered copy. If it's open with typing not yet saved, it's saved first, so the copy holds what the window shows
- A copy can be edited even when the file it came from is read-only
- The dialog opens in the folder files were last imported from, in any window, or in Documents the first time or when that folder is gone
- One imported file opens, replacing the current tab unless it's pinned. Several open nothing, so a batch doesn't fill the window with tabs. Either way the file tree selects the last one
- A file that can't be imported leaves nothing in the vault. One message lists every file that didn't import and why

#### Word documents

- Each paragraph becomes a line. Tabs and line breaks are kept
- Tracked changes come in as if accepted, and fields as the text they show (a page number, a date). A paragraph or table row deleted whole leaves no line, and two paragraphs joined by deleting the break between them come in as one line
- A field inside another field's code (a merge field tested by an IF, say) is part of that code, so only the outer field's result comes in
- A paragraph whose end is hidden joins the next one, as Word shows it. This is how Word's style separator runs a heading into the text after it
- A text box's text follows the paragraph it's anchored to, and a table's text comes row by row
- Footnotes and endnotes are marked in the text as `[1]`, `[2]`, and so on, numbered together in the order they appear in the imported text, and listed after the text, one per line. A text box's notes come after those of the paragraph it's anchored to, as its text does
- Formatting is left behind: italics, bold, and headings, and list numbers and bullets. So are headers and footers, comments, images, and equations. Text hidden directly is left out; text hidden through a style comes in
- A footnote with a custom mark in place of its number comes in with both: `[1]*`
- Ruby (furigana, from Word's Phonetic Guide) comes in Aozora Bunko's plain-text notation, the one Japanese novels use: `｜漢字《かんじ》`, with the base after `｜` and the reading inside `《 》`
- Old `.doc` files aren't supported. Save them as `.docx` in Word first

### Go to File

Ctrl+O, or "Go to file" on a new tab. A search field over every file in the vault and the Common Vault.

- Type any words, in any order. Each must appear somewhere in the file's path
- Matches in the file name rank above matches in the folder path
- With nothing typed, the files you opened most recently come first, newest first and labeled RECENT, followed by every other file. If the top one is the file you're in, the next is selected, so Ctrl+O then Enter goes back to the previous file
- Enter opens the file in the current tab. Ctrl+Enter opens it in a new tab
- Common Vault files are labeled COMMON. A file the window's own vault also contains is listed once, as the window's own
- Recent files are remembered per vault
- To create a file, type its name: Enter creates it when nothing matches, and Shift+Enter creates it even when something does. Hold Ctrl as well to open it in a new tab. A line under the field says which file Enter or Shift+Enter would create, or what is wrong with the name
- A new file's name counts from the vault's root, and `/` puts it in folders, which are made if they're missing (`drafts/Chapter 2`). A name without `.txt`, `.md`, `.markdown`, or `.fountain` gets the vault's new-file type, `.txt` unless set to Markdown. If the file is already there, it opens instead
- New files go in the window's own vault, never the Common Vault (unless that is the window's vault)

## Tabs, panes, and windows

- Opening a file replaces what is in the current tab, unless that tab is pinned. Opening the file the current tab already shows leaves it where it is, keeping its place
- Each tab keeps its own history of what it has shown. **Navigate back** (Ctrl+Alt+Left, the mouse's back button, or the back arrow in the pane's header) takes the tab to what it showed before, at the same cursor, scroll, and zoom, and **Navigate forward** (Ctrl+Alt+Right, the mouse's forward button, or the forward arrow) returns. The keys and the View menu step the current tab; the mouse buttons step the tab of the pane under the pointer, and an arrow its own pane's. They work in pop-outs and in pinned tabs, which stay pinned. Opening something new in the tab after going back clears what was ahead, as in a browser
- A file that's gone, or no longer in the window's vaults, is passed over on the way back or forward. A renamed or moved one is followed. Diffs are kept in the history too
- A tab's history lasts while the tab is open, and isn't kept between launches
- The last 20 text files closed, or replaced in their tab, keep their undo history while their vault is open, so after reopening one, or going back to it, Ctrl+Z undoes what was typed before
- A new tab opens empty, offering to create a file or go to one
- Each pane has a header over its tab (Obsidian's tab title bar): the back and forward arrows, greyed when there's nowhere to go, then the path of the file it shows, from the root of its vault as the file tree shows it. The folders are muted and the file's name is not. A Common Vault file in a project's window starts with the box icon, as its tab does; a diff shows its path in the repository, with the diff icon. Hover over the path to see it whole, extension included
- In a narrow pane the name keeps its full width while there's room for it. The folders share what's left, each shortened to a few letters if need be, and when even that doesn't fit, the innermost go first, with "…" in their place
- Settings → Appearance → Show tab title bar hides the header in every pane of the vault's windows
- A new tab shows no header: it never has anywhere to go back or forward to
- The same file can be open in any number of tabs, panes, and windows. All of them stay in sync and share one undo history
- Right-click a tab to close, pin, or unpin it. A pinned tab keeps its file when another is opened and shows a pin in place of its close button
- Drag a tab along the bar to reorder it, onto another pane's bar to move it there, onto the edge of a pane to split that pane, or anywhere else to pop it out into its own window
- Panes split side by side and stacked, to any depth. A pane closes when its last tab does
- Pop-out windows have panes and tabs of their own. They belong to their vault's main window and close with it, or when their last tab closes
- A vault's main window has a menu bar (File, Edit, View), hidden until shown. Ctrl+M, View → Toggle Menu Bar, and Settings → Appearance → Show menu bar each show or hide it, and the vault remembers which. Pop-outs have none. On macOS the menus are in the system's menu bar, which is always shown, so there is no switch and no Ctrl+M
- Window positions and sizes, the pane layout, tabs, pins, and each tab's cursor, scroll, and zoom are saved per vault and restored on the next launch

## Editor

Plain text. Markdown files and Fountain screenplays are styled as you write, with their marks left in view (see [Markdown](#markdown) and [Fountain](#fountain)).

- Undo and redo
- Cut, copy, paste, delete, and select all, from the keyboard, the Edit menu, or the right-click menu. In the Edit menu they act on whatever text has the keyboard focus, so they work in the find field too
- Copying takes the text exactly as it is, as plain text: no-break spaces and other special characters come along unchanged, and nothing of the editor's font goes with it
- Line numbers (off by default)
- Line wrapping (on by default)
- Left/right margin, as a percentage of the editor's width
- Tab width, in spaces
- Center on scroll: keeps the cursor mid-view and lets the text scroll past its end
- Current line highlight
- Double-click a run of spaces or tabs to select the whole run
- Selection handles: a draggable handle under each end of a selection, for adjusting it. They appear once the selection is made: when the mouse button is let go
- Typing helpers (on by default), each with its own switch and one switch for both:
  - **Auto-pair brackets and quotes.** Typing `(`, `[`, `{`, a quote, or a backtick adds its closer, when what follows is a space, the end of the line, or another closer; before a word it types just the opener. Straight quotes don't pair after a letter or digit, so `don't` and `5'` are left alone. Curly quotes and guillemets (`“”`, `‘’`, `«»`, `‹›`) pair with their own closers. Typing a closer that was added this way steps over it, Backspace between an empty pair deletes both, and typing an opener with text selected wraps the text
  - **Step past closing punctuation.** A second space typed just before a closing bracket or quote moves past it: `(word |)` becomes `(word) |`. Enter does the same when only closers are left on the line. A comma, period, question mark, exclamation mark, semicolon, or colon typed straight after goes before the space: `(word), `. That space is the one you'd type next, so a space typed there adds nothing, and Enter drops it
  - Each change undoes in one step
- Font family, size, bold, and italic for the text, and a family of their own for Markdown files and for Fountain screenplays, unless **Use the text font for Markdown** or **Use the text font for Fountain** is on. Size, bold, and italic apply to all three. Literata (the text default), Lato (the Markdown default), Courier Prime (the Fountain default), mononoki, and OpenDyslexic are bundled
- Ctrl+wheel over the text, or Ctrl+= and Ctrl+-, changes the font size a point at a time, between 8 and 48. The size is the vault's, so every text view follows, and Settings shows it. Ctrl+0 sets it back to 12

## Markdown

`.md` and `.markdown` files are styled in place, as ghostwriter does, while you write. The marks stay where you typed them, faded in the accent color, so nothing moves as the cursor goes by. The file stays plain text, and is written back exactly as it was.

- Headings (`#` to `######`) are bold, larger by level, and in the accent color, with their `#`s faded
- `*emphasis*` and `_emphasis_` are italic, `**strong**` and `__strong__` bold, and both in the accent color. In an italic font, emphasis is upright, as in print
- `~~strikethrough~~` is struck through, and `==highlight==` has a yellow marker behind it, as in Obsidian
- Code, inline between backticks or in a fenced block (```` ``` ```` or `~~~`), is in mononoki and the accent color, on a rounded panel. Inline code's panel takes in its backticks. Nothing inside code is styled
- A quote's text is in the accent color, and its lines share a rounded panel, as a fenced block's do. The `>` marks are faded
- List markers (`-`, `*`, `+`, `1.`) are bold and in the accent color, and task boxes (`[ ]`, `[x]`) in the link color. A nested item's are styled after any indent, by tabs or spaces, as are quote marks. Rules (`***`, `---`) are faded
- A link or image's brackets and text are in the link color, and its address, in `(...)`, is the link color faded. A web address in `<...>`, brackets included, or bare (`https://…`, `www.…`) is in the link color too
- Emphasis follows CommonMark's rules: `snake_case` stays as typed, as do stars with spaces on both sides
- Spelling isn't checked in code or in a link's address
- **Settings → Editor → Style Markdown** turns styling off for the vault, leaving Markdown files plain. **Large headings** and **Accent color** turn off the larger sizes and the color; with the color off, the marks are the text's color, faded, and list markers and task boxes are faded like them. **Markup opacity** sets how strongly the marks show, 40% unless changed, for Markdown and Fountain alike
- Markdown files are shown in their own font (see [Editor](#editor)), styled or not
- **Convert to Markdown** and **Convert to plain text**, in a file tree's right-click menu, change a file between `.txt` and `.md` (a `.markdown` file becomes `.txt`). The text is untouched, open tabs stay open and restyle, and undo is kept. A conversion is refused if a file of the new name is already there
- Each line is styled on its own: emphasis, code, and links that run across a line break aren't styled, and neither are headings made by underlining a line with `===` or `---` (a `---` line is styled as a rule). Tables, footnotes, HTML, math, reference links, and indented code blocks are left as typed, though a line of indented code that starts with `- ` shows a list marker

### Links

Links are followed in styled Markdown, and in PDFs (see [PDFs and images](#pdfs-and-images)).

- **Ctrl+click a link** (Cmd+click on macOS) to follow it, with Shift for a new tab. While Ctrl is held, the pointer is a hand over a link. Right-click a link for **Open link** and **Copy link address**
- A web address (`http`, `https`, or `mailto`) opens in the system's browser. Other schemes go nowhere
- A heading link (`[Scenes](#scenes)`) moves to the heading in the same file. Headings are matched GitHub's way, so case, punctuation, and spaces against hyphens don't matter: `#my-heading` finds `## My Heading!`. A link in a heading counts by the text it shows: `## See [the notes](notes.md)` is found by `#see-the-notes`. A link that matches no heading does nothing
- A link to a file opens it in the link's own tab, so the tab's back arrow returns to the link. In a pinned tab, or with Shift, it opens in a new tab. A link to the file it's in does nothing in its own tab, and in a new tab opens the file again, as Obsidian does
- A file link's path starting with `/` is from the vault's root. Any other is looked for beside the linking file, then from the vault's root. Spaces can be written as `%20`, or the path put in `<...>`
- A link without an extension opens the file of that name, as Obsidian does: `[Notes](Notes)` opens `Notes.md`, and if there are several, the first by name, the same one each time. Other Markdown apps, GitHub's included, need the extension
- A link to a heading in another file (`Notes.md#scene-two`) opens the file at its top. A link to a file that isn't there, or outside the window's vaults, goes nowhere

## Fountain

`.fountain` files are styled in place by Fountain 1.1's rules (fountain.io), as Markdown files are: the marks stay where you typed them, faded in the accent color, and the file is written back exactly as it was.

- Scene headings are bold and in the accent color: a line starting with `INT`, `EXT`, `EST`, `INT./EXT`, `INT/EXT`, or `I/E`, in any case, with a blank line before and after, or any line forced with a leading `.` (`.FLASHBACK`). A scene number at the end (`#12A#`) is dimmed
- Sections (`#`, `##`, and so on) are bold and in the accent color too, with their `#`s faded. Synopses (`= ...`) are dimmed
- A character cue is bold: a line in capitals, with at least one letter, after a blank line and with text right below it, or any line forced with `@` (`@McCLANE`). Its extension (`(V.O.)`, `(cont'd)`) is dimmed, and a dual dialogue `^` faded
- Dialogue runs from a cue to the next blank line. Parentheticals in it are dimmed, and lyrics (`~`) are italic, in dialogue or out
- Transitions are bold and dimmed: a line in capitals ending in `TO:`, with a blank line before and after, or any line forced with `>`. `>Centered<` text has its marks faded, as do page breaks (`===`) and forced action (`!`)
- `*italic*`, `**bold**`, `***bold italic***`, and `_underline_` are styled within a line, as the spec has it. A backslash escapes a mark. In an italic font, italic is upright, as in print
- Notes (`[[...]]`) and boneyard (`/* ... */`) are dimmed, and can run across lines. A blank line ends a note left open; a boneyard runs until it's closed
- The title page is the `Key: value` lines at the very start, up to the first blank line, with their keys dimmed. As the spec says, any key counts, so a script whose first line is `FADE IN:` opens with a title page, even after blank lines. A script without a title page starts with a line that has no colon
- Spelling isn't checked in a scene heading's prefix, a scene number, or a cue's name and extension
- **Settings → Editor → Style Fountain** turns styling off for the vault, leaving Fountain files plain. **Accent color** turns off the color of scene headings, sections, and marks, which are then the text's color, faded. What's dimmed is the text's color, faded to the same **Markup opacity** as the marks
- Fountain files are shown in their own font, Courier Prime by default (see [Editor](#editor)), styled or not
- Whether a line is a scene heading, a transition, or a cue depends on the lines around it, so typing on the line below, or clearing it, can restyle the line above
- Fountain files aren't offered as a new-file type, and there's no conversion to or from them. Name a file `.fountain` to make one, or rename one to change it

## Find and replace

Ctrl+F opens a find bar across the top of the text, and Ctrl+H opens it with a second row to replace with. The arrow at the left of the bar shows or hides that row. Each tab has its own bar: two panes on one file can search for different things.

- Matches are highlighted as you type, and the search goes to the first one at or after the cursor. The bar shows which match it is on and how many there are ("3 of 17")
- Enter or F3 goes to the next match, Shift+Enter or Shift+F3 to the previous. Both wrap around the ends of the file
- Opening the bar with text selected on one line searches for that text
- **Match case** and **Whole word** narrow the search. Whole word leaves longer words alone: "Al" is not found in "Although"
- The search is for the text as typed, with no wildcards. A space also matches a no-break space, and the other way round
- **Replace** changes the match the search is on and moves to the next. If the cursor is not on a match, the first press only moves to one
- **Replace all** changes every match at once and says how many. One undo takes it all back
- Highlights follow the text as it changes, and stay until the bar is closed
- Esc closes the bar and leaves the last match selected
- A search covers the one file. Nothing about it is saved

## Spelling

Misspelled words are underlined with a red wave as you write. Spelling is checked against a Hunspell dictionary, the format LibreOffice uses. US English and British English are bundled.

- The word you are typing isn't marked until the cursor leaves it
- Right-click a marked word for up to five suggestions. Choosing one replaces the word, and one undo puts it back. A suggestion takes the word's apostrophe, straight or curly. If the file is changed by another program while the menu is open, choosing one does nothing
- Spelling suggestions can take a moment to appear for a long or badly garbled word
- **Add to dictionary** adds the word to the vault's own dictionary. Words in the Common Vault's dictionary are accepted in every vault
- **Ignore** accepts the word in this vault until the vault is closed
- A possessive is added or ignored without its 's: choosing either on "Pangloss's" takes "Pangloss"
- A word added in lowercase is also accepted capitalized and in capitals. One added with capitals is accepted as written and in capitals only
- An added or ignored word is accepted as a possessive too, and as a part of a hyphenated word: with "Pangloss" added, so are "Pangloss's" and "Pangloss-like"
- "don't" and "well-known" are each checked as one word. A hyphenated word is accepted when each of its parts is
- Words with a digit in them aren't checked, and neither is Chinese or Japanese text
- A web address isn't checked, in any file: one that starts with `http://`, `https://`, or `www.`, in quotation marks or brackets too. It ends at a space, a `<`, or a quotation mark, so a word straight after a closing quote is still checked, but a word joined to an address by a hyphen is skipped with it. An address without one of those, like `github.com`, and a file path are checked piece by piece. In styled Markdown, words in code and in a link's address aren't checked either
- A vault's dictionary is `.fernanda/dictionary.txt`, one word per line, and can be edited by hand. A hand edit takes effect when the vault is next opened, or when a word is next added from the menu
- Checking can be turned off, and the language chosen, per vault in Settings
- Until a language is chosen, a vault checks your system's language. English anywhere but the United States (the United Kingdom, Singapore, Australia, India, Canada, and so on) is British English. Another language whose dictionary isn't in the dictionaries folder is listed as not installed, and nothing is checked until its dictionary is added; it is then used without choosing it. Such a vault follows the computer it's opened on, so the same vault can check British English on one computer and US English on another. Choosing a language keeps it in the vault; to keep the one already shown, choose another and then switch back
- For another language, put its dictionary's two files (`.aff` and `.dic`) in Fernanda's dictionaries folder. The Open folder button beside the language list opens it. A dictionary the vault names but the folder doesn't have is listed as not installed, and nothing is checked
- A dictionary in a text encoding Fernanda can't convert is listed as an unsupported encoding, and nothing is checked while it is chosen. UTF-8 and Latin-1 (ISO 8859-1) dictionaries always work; whether others do depends on how Qt was built

## PDFs and images

Read-only views.

- Zoom with Ctrl+wheel, Ctrl+= and Ctrl+-, or the control floating over the view. Ctrl+0 resets to fit. Ctrl+wheel zooms toward the pointer; the others keep the middle of the view in place. The first step out of fit starts from the size shown
- PDFs: all pages in one scrolling view, fitted to width when first opened. Resizing the window or a pane keeps the page at the top of the view in place. A PDF changed outside Fernanda reloads where you were
- PDFs are recolored when the editor's theme is dark: white paper becomes dark grey, and black text becomes white. A light theme leaves them as they are. Other colors keep their hue. Their lightness is flipped, so red stays red and dark blue becomes light blue. Pictures are recolored with the rest of the page
- Two switches in **Settings → Appearance** change this for the vault:
  - **PDFs follow dark mode** is on to begin with. Off, it leaves PDFs as they are in any dark theme
  - **Use theme colors in PDFs** is off to begin with. On, PDFs take a custom editor theme's background and text colors instead. A light custom theme's always show. A dark one's show only while **PDFs follow dark mode** is on too, since that switch decides whether a dark theme changes PDFs at all. Colored text can be hard to read in a strongly colored dark theme, such as Snooze
- PDF links: click a link to follow it. A web address (`http`, `https`, or `mailto`) opens in the system's browser; other schemes go nowhere. A link to another place in the PDF scrolls there. The pointer is a hand over a link that goes somewhere, and a link shows its address when the pointer rests on it. Right-click a link for **Open link** and **Copy link address**
- Images: fitted to the pane, and never enlarged past their real size by fitting. When zoomed in, drag to pan
- Animated GIF and WebP images play
- Photos are shown the right way up (EXIF orientation is applied)
- A file that can't be read shows a message in place of a blank view

## Status bar

Shown in vault windows and pop-outs, for the active text tab. Empty over a PDF, an image, or a new tab.

- Word counter: words and characters, and optionally lines. With text selected it reads "12 of 1,234 words". Click it for the vault's [writing history](#writing-history)
- Cursor position: line and column (off by default)
- Words: "don't", "well-known", "e.g.", and "1,000" each count as one. Dashes, slashes, and markup symbols are not words. Chinese and Japanese text counts one word per character
- Word counts run low for Thai, Lao, Khmer, and Myanmar text
- Characters count what you see: an emoji or an accented letter is one. Spaces are included, line breaks are not
- Lines are paragraphs, not wrapped rows
- An arrow at its left appears when a newer version of Fernanda is out (see [Updates](#updates)). The status bar shows while it does, even with both items switched off

## Writing history

How much you've written in a vault, today and over its life. Open it from File → Writing History…, or click the word counter in the status bar.

- **Net words**: words added minus words deleted. Below zero on a day of mostly cutting
- **Words written**: words added, not counting any deleted. A day you write 500 words and cut 200 shows 500 here and 300 as net words. It counts how much each edit grew the text, so typing 8 words over a selection of 5 adds 3
- **Time writing**: time spent editing, in hours and minutes ("1 h 04 min"). Each gap between edits of up to 5 minutes counts; a longer pause counts nothing
- **Days written**, over the vault's life: the days with any writing recorded
- Every edit you make counts: typing, pasting, cutting, find and replace, undo, and redo. Undoing typed words takes them off net words but not off words written
- Opening a file doesn't count, and neither do changes made outside Fernanda, a Git pull, switch, or discard included. Undoing one of those does count, as an edit of yours
- Writing counts toward the vault whose window it's done in, pop-outs included. A Common Vault file edited in a project's window counts toward the project
- A day runs from midnight to midnight, local time. A gap across midnight counts toward the new day
- The dialog blocks no window, so it can stay open while you write in any of the vault's windows, and its figures update as you go. Left open past midnight, it moves on to the new day within a minute
- Each computer keeps its own record in `.fernanda/history/`, so a vault synced between computers, or committed with Git, adds up the writing done on all of them, and no two computers ever write the same file. Each file is named with a code made from its computer's machine ID, from which the ID can't be recovered
- Only files named that way are read, so a sync tool's copy of one ("… (conflicted copy).json") isn't counted twice
- If this computer's file is damaged (a Git merge conflict in it, say), Fernanda leaves it as it is and records nothing until the vault is next opened with the file mended
- Saved within 30 seconds of writing, and when the window closes or Fernanda quits
- On a system that reports no machine ID, nothing is recorded

## Focus timer

A timer for writing in focus periods, with a short break after each and a longer one after several, after the Pomodoro technique. Off until you turn it on for a vault, in Settings → Focus timer.

- A button beside the gear at the bottom of the sidebar. Its icon is a stopwatch for focus and a cup for a break, and a ring around it empties as the period runs. Paused, the ring is grey
- Click it to start, pause, or resume. Right-click it to skip to the next period or to reset, and to see the time left and how many focus periods you've completed. Hovering over it shows the same
- When a period ends, the ring fills and the next period waits for a click: nothing starts on its own. If you're in another program, Fernanda's taskbar entry flashes. There is no sound
- A long break follows every fourth focus period. A skipped focus period doesn't count toward it
- Focus is 25 minutes, a short break 5, and a long break 15. All three, and how many focus periods come before a long break, can be changed in Settings. A new length applies from the next period
- Each vault's window has a timer of its own. Pop-outs don't show one
- The timer stops when its window closes, and nothing about it is saved. Turning it off resets it
- Time passes while the computer sleeps: a period that ran out meanwhile ends when it wakes

## Git

For a vault inside a Git repository, Fernanda can show the repository's changes, commit them, and work with its branches and its remote. It does what GitHub Desktop does, in Fernanda's own sidebar and tabs. It uses the Git installed on your computer. Without Git, or for a vault in no repository, none of this shows.

- When the vault is in a repository, two buttons appear at the top of the sidebar: Files and Git. Git shows the repository's page in the sidebar; Files goes back to the file tree and the Common Vault. The current one is shaded. Without a repository the buttons aren't there, and the sidebar looks as it always has
- Ctrl+Shift+G, or View → Git, switches between the two
- The rest of the window works as usual while the Git page shows
- The repository is the one the vault's folder is in, found as Git finds it, by looking upward. It may hold more than the vault (other vaults, or files Fernanda doesn't open), and the Git page shows every change in it
- Git refuses to work in a repository owned by another user on your computer, as one on a USB drive formatted exFAT, a network share, or WSL often is. The Git page then says so, as GitHub Desktop does, with a **Trust repository** button, which adds the folder to `safe.directory` in your own Git settings. Trust it only if you trust its owner: a repository's own settings can run programs
- Show Git, in Settings → Git, turns it off for a vault. It starts on
- The Git page reads the repository again each time it shows, whenever the window comes forward, and when a file in the repository is saved, renamed, moved, or trashed in Fernanda while the Git page or a diff shows

### Changes and diffs

- The Git page lists every changed file by name, with its folder after it in muted letters and a mark at the right in the change's color: green for added, amber for modified, red for deleted, blue for renamed, and a warning triangle for a file left conflicted by a merge. A file's name always shows whole while there's room for it: the folder is shortened first, from its start, and left out when nothing of it would fit
- A folder inside the repository that holds a Git repository of its own isn't listed
- A submodule is listed, as GitHub Desktop lists it, when it points at another commit than the one recorded or has changes inside it
- The list keeps Git's order, as GitHub Desktop's does: the changed files Git already tracks, then the new ones, each group by path
- A file renamed or moved outside Git (in Fernanda's file tree, say) shows as two entries, the old name deleted and the new one added, as GitHub Desktop shows it. Committing both records the rename: Git and GitHub show it as one once it's committed
- Double-click a file, or press Enter, to open its diff in a tab, over the current tab unless that one is pinned, as a file opens from the file tree. Right-click for Open in new tab, Open to the right, and Open in new window
- No file is selected until you click one, since a selection opens nothing: only a double-click or Enter opens a diff. The selected file stays selected while you switch to Files and back. Click below the files, or on the header beside the count, to clear the selection
- Right-click a file for **Open file** too, which opens the file itself in a new tab (for a file in the window's vaults that Fernanda can open). If it's already the current tab, it's just shown
- A diff's tab is marked with a diff glyph, a file with plus and minus, so it isn't taken for the file's own tab. Removed lines are red and added lines green, each with its line numbers in the old file and the new one. Within a changed line, the words that changed are marked more strongly. A line rewritten almost entirely gets no word marks, since nearly every word would have them. Lines wrap to the width of the tab, and the text is in the vault's font
- When a file ends without a line break, the diff says so under its last line
- A diff follows its file: it updates as the file is saved in Fernanda, and when the window comes forward after a change made elsewhere, keeping its place, and says there are no changes once the file is committed or discarded. Right-click for Copy and Select All
- Diff tabs can be pinned, split, and moved to other windows, like any tab, but aren't restored on the next launch

### Commits

- Each file has a checkbox, and the box above them checks or clears all of them and gives the count. A file unchecked stays unchecked until it's checked again, or until it's committed
- The commit box, at the bottom of the Git page, takes a summary, which is required, and a description. "Commit to *branch*", or Ctrl+Enter anywhere in the box, commits the checked files. Everything open is saved first
- Only the checked files are committed. A file staged from a terminal and left unchecked stays staged

### Discarding

- Right-click a file for **Discard changes…**. Right-click the header above the list (the box that checks every file, and its count) for **Discard all changes…**, which discards every listed file, checked or not. Each always asks first, and Cancel is the default. The question for all changes names the files when there are ten or fewer, and otherwise gives their count
- The changed file goes to the system trash, and the version from the last commit takes its place. A tab showing it reloads in place, so Ctrl+Z there brings the changes back too. A file that isn't in the last commit goes to the trash, and its tab closes. A renamed file goes to the trash, and its old name comes back as it was. A deleted file just comes back
- A discarded file restored from the system trash goes back into the vault, over the last commit's version, so the changes come back. On macOS, Finder offers no Put Back for anything an app moves to the trash: drag it back instead
- When the vault is inside a larger repository, the question for all changes says how many of the files are outside the vault: the list covers the whole repository
- A file changed from elsewhere while the question is up (committed from a terminal, say) is discarded as it is when you confirm. One with nothing left to discard is skipped
- A file the trash refuses (on a network share, for instance) is left as it was, and a message names it. If the trash refuses every file, nothing is discarded
- If Git stops partway, after files have gone to the trash, a message says so. The changes are in the trash, and discarding the files still listed finishes
- Discard all changes takes in the vault's own `.fernanda` files too, as GitHub Desktop takes in every changed file. A `.fernanda/.gitignore` not yet committed goes to the trash with the rest, and Fernanda doesn't write it again, so the workspace file then shows as a change. Restore the `.gitignore` from the trash, or commit it to keep it
- A conflicted file isn't discarded, on its own or with all changes, and the question for all changes says how many are left. Settling a conflict is left to Git
- A submodule isn't discarded either, and the question for all changes says how many are left. Its changes are in a repository of its own. To discard edits inside it through the trash, open its folder as a vault: its Git page is the submodule's own. From a terminal, `git submodule update -- <folder>` puts it back on the commit this repository records, keeping any commits made in it, and `git -C <folder> restore .` throws away the edits inside it for good
- A file deleted and replaced by a folder of the same name comes back, and the folder goes to the trash with everything in it

### Branches

- The branch button, at the top of the Git page, names the current branch. Click it for a menu: the local branches, with the current one checked; under **Remote branches**, the branches on the remote that have no local copy; **New branch…**; and **Create pull request**, when there's one to make
- Choosing a local branch switches to it. Choosing a remote one makes a local branch that tracks it, and switches to that
- New branch… asks for a name and makes the branch from the current one, then switches to it, taking any uncommitted changes along. The name is fixed as you type, as GitHub Desktop fixes it: spaces and characters Git refuses become hyphens, and a line under the field says what the branch will be called. Git still checks the name, and a name it refuses keeps the dialog open with Git's reason
- **Create pull request** shows for a branch published to a remote on github.com, when it isn't the remote's default branch. It opens GitHub's page for a new pull request in your browser
- Switching branches is refused while a file Git tracks has uncommitted changes, including any typed a moment before: commit or discard them first. New files Git doesn't track yet don't count
- Files a switch or a pull changes reload in their tabs, as any change made outside Fernanda does, and a tab on a file the other branch doesn't have closes
- Typing while a switch, pull, or discard runs is never written over what Git brings in. If Git changes the file you're typing in, the tab shows Git's version, and Ctrl+Z brings back what you typed

### Syncing

- The sync button, right of the branch button, does what GitHub Desktop's does, in the same order: it publishes a branch the remote doesn't have (or no longer has), pulls when commits are waiting, pushes when there are commits to send, or else fetches. Its glyph says which, with how many commits are waiting (↓) and to send (↑) beside it
- Hover over it to see what it will do and when the repository last fetched. The glyph turns while it runs
- The remote is the one the branch tracks, otherwise `origin`, otherwise the only remote there is. With none, the button is disabled
- Fernanda never fetches, pulls, or pushes on its own. Nothing contacts the remote until you click
- A pull keeps your uncommitted changes, as GitHub Desktop's does: the commits come in around them, and the changes list still shows only your own. If an incoming commit changes a file you've changed, nothing is pulled and Git names the file: commit or discard it first
- A pull only fast-forwards. If the branches have both moved on, the pull is refused, with Git's reason, and nothing is merged
- Signing in to the remote is left to Git. A credential manager Git is set up with works as it does from a terminal, and so does an SSH agent. Anything that would ask for a password or a key's passphrase in a terminal fails instead
- Reaching the remote is stopped if it hasn't finished after two minutes. A pull is stopped only while it fetches, never while it updates your files, so they're never left half updated

### Where it differs from GitHub Desktop

- It lives in the sidebar, and each diff opens in a tab, rather than in a window of its own
- Diff lines wrap, since a paragraph of prose is one line. Desktop's run off to the right
- Each changed word in a line is marked. Desktop marks one stretch from the first changed character to the last, and nothing in a line of 1,024 characters or more
- No fetch on a timer. Desktop fetches every hour
- The branch list has no filter
- A commit leaves what's staged for unchecked files staged. Desktop unstages everything before it commits, so a file staged from a terminal and left unchecked comes out unstaged
- A folder holding a repository of its own isn't listed. Desktop lists it as a new file, and committing it records only a pointer to that other repository's current commit
- No stash. Switching with changes is refused, where Desktop offers to set the changes aside, or bring them along. A pull that would change a file you've changed is refused, where Desktop offers to set the changes aside and pull
- No history, no merges, no amending, and no committing part of a file
- Discarding never deletes without the trash. When the trash refuses a file, Desktop offers to discard its changes permanently; Fernanda leaves the file as it was
- Discard all changes leaves conflicted files out. Desktop discards them too, which keeps this branch's side and leaves the merge underway
- Submodules aren't discarded. Desktop resets one to the commit this repository records (`git submodule update --force`), which throws away the edits inside it for good
- A folder standing where a deleted file was goes to the trash when the file is discarded. Desktop has Git put the file back, which deletes the folder and everything in it for good
- Discard all changes is only on the list's header. Fernanda has no Branch menu, so there's no Ctrl+Shift+Backspace
- The list takes one selection, so there's no discarding several selected files at once
- No file is selected at first, and selecting one shows nothing, since a diff opens in a tab on a double-click. Desktop selects a file from the start and shows its diff beside the list

## Look

Fernanda draws its own interface, the same on every operating system: flat and quiet, with rounded corners, in the colors of the vault's themes.

- The current tab is the color of the page below it
- Menus are rounded, with a soft shadow, and so are the drop-down lists of choices in Settings
- A long drop-down list, such as the fonts, shows 12 rows at a time and scrolls. A list opens below its box, or above where there's no room
- The current line highlight is the editor's accent, faint, or a custom theme's own color for it (see [Theme colors](#theme-colors))
- The line between two panels that can be resized (the sidebar and the editor, the files and the Common Vault, two panes) thickens and takes the window's accent under the pointer and while it's dragged. Nothing moves to make room for it. A line that can't move, such as the one over a closed Common Vault, stays as it is
- Accents and selected text look the same whether or not their window is the one in front
- Tooltips are in the system's colors, whatever the window's theme
- On macOS and Linux, a window's title bar isn't matched to its theme. On Windows, it's light or dark as the theme is
- On Linux without a compositing window manager, menus and drop-down lists may show dark corners outside their rounded edges

### Themes and accent colors

A vault has two themes, in Settings → Appearance: one for the **window** (the sidebar, the tab row, the status bar, menus, and dialogs) and one for the **editor** (the page, the header over it, and the current tab). Each has an accent color.

Each theme is one of four choices, shown as circles:

- **System**: the system's light or dark mode, changing with it while Fernanda is running. A new vault starts here
- **Light** or **Dark**, whatever the system is set to
- **Custom**: the theme picked in the list beside the circles. The list is available while Custom is chosen, and keeps its pick when it isn't

**Match themes**, on to begin with, keeps the two together: choosing either part's theme chooses it for both.

- A custom theme is matched by name. If it doesn't color the other part, the other part stays as it is. So to put a shell around a screen, choose Pocket for either part, then Pocket (Shell) for the window. Choosing another editor theme later, such as Pocket (Alt), changes the window to match, so choose the shell again after it
- Turning the switch on or off changes neither theme. It counts from the next one you choose
- The accent colors you choose aren't matched. Each part keeps its own
- Off, nothing set for one part changes the other

An accent color marks what's on, chosen, or a link:

- The **window's**: a dialog's default button, switches, checked boxes, sliders, a focused text field, the bar beside a selected row, pins, the focus timer's ring, the update notice, the line between two panels while it's resized, and the highlight or line where a dragged tab or file will land
- The **editor's**: headings, links, and the other styling of Markdown and Fountain, selected text, search matches, selection handles, the current line highlight, and the current tab's pin. A custom theme can set its own colors for selected text and the current line

Each accent is the first of these there is:

1. The color you chose for that part, with the round swatch
2. The accent of that part's custom theme
3. The system's accent color

A color you choose stays through any change of theme. The arrow beside the swatch goes back to the theme's.

Themes and accents show everywhere at once, pop-outs and open dialogs included.

### Custom themes

Fernanda comes with these:

| Theme | Colors | For |
|---|---|---|
| Cuttlefish | Purple-black ink and teal on white paper | Window and editor |
| Kraken | White ink and teal on soft black, the dark counterpart to Cuttlefish | Window and editor |
| Lapis | Beige and gold on deep blue | Window and editor |
| Limestone | Deep blue and brown on beige, the light counterpart to Lapis | Window and editor |
| Hearth | Cream and orange on dark brown | Window and editor |
| Oxblood | Cream and rose on dark red | Window and editor |
| Pocket | An early handheld game's screen, grey-green | Window and editor |
| Pocket (Alt) | The same, bright green | Window and editor |
| Pocket (Shell) | The handheld's grey plastic, to go around either | Window |
| Snooze | An alarm clock's display, amber | Window and editor |
| Snooze (Alt) | The same, red | Window and editor |
| Snooze (Shell) | The clock's wooden case, to go around either | Window |

#### Making a theme

1. Click **Show folder**, in Settings → Appearance. It opens `Documents/Fernanda/.themes`, and makes it the first time. If you make the folder yourself while Fernanda is open, click **Show folder** once so Fernanda reads it
2. Save a `.json` file there. The file's name is the theme's name, so `Moss.json` is Moss
3. Choose **Custom** for the window or the editor, and pick the theme from the list. It's offered in every vault. With **Match themes** on, a theme with both sections is chosen for both

```json
{
    "window": {
        "background": "#20281f",
        "text": "#d8e0cc",
        "accent": "#a3c585"
    },
    "editor": {
        "background": "#2a3428",
        "text": "#d8e0cc",
        "accent": "#a3c585"
    }
}
```

For more to start from, there's a set of [rainbow themes](../../.github/scripts/screenshots/rainbow-themes), from red to violet. They don't come with Fernanda: save any of the files in the themes folder to use it, or change its colors to make your own.

A theme can have a `window` section, an `editor` section, or both, and is offered for the parts it has. A section needs a `background` and a `text`, and the rest is optional.

**Changes show as soon as the file is saved,** in every open vault that uses the theme, with no restart. A section whose `background` or `text` is missing or can't be read isn't used, and neither is any of a file with, say, a missing comma. What it colored looks as System does until the file is fixed, and the theme is listed as not available.

#### Theme colors

In the last column, a color "10% toward the text" is the section's `background` moved that far toward its `text`.

| Color | In | Is | Left out |
|---|---|---|---|
| `background` | Both | What's behind everything | The section isn't used |
| `text` | Both | Text, and a few icons, such as a tab's close button | The section isn't used |
| `mutedText` | Both | Quieter text, such as descriptions, folder names, and line numbers, and most icons | 70% toward the text |
| `accent` | Both | That part's accent color (see [Themes and accent colors](#themes-and-accent-colors)) | The system's accent |
| `fields` | `window` | Boxes to type in, menus, and drop-down lists | 6% toward the text |
| `selection` | `editor` | The band behind selected text, and, at a quarter strength, behind search matches | The editor's accent, at 35% strength. Search matches are the same color, fainter |
| `selectedText` | `editor` | Selected text. Used only with `selection` | The same as `text` |
| `lineHighlight` | `editor` | The current line highlight | The editor's accent, at 18% strength |

- An accent you choose in Settings is used in place of the theme's `accent`, so it changes the selected text and the current line highlight too, unless the theme sets `selection` or `lineHighlight`. Those stay whatever accent you choose
- Neither section borrows from the other. An editor with no `accent` takes the system's, not the window's
- A color can be written `#rrggbb`, `#rgb`, or as a name, such as `navy` (the web's color names). One that can't be read, or that has transparency, is ignored, as if it were left out, and noted in the log
- Some colors are always worked out from the section's own: buttons are 10% toward the text, the lines between things 20%, and disabled text 45%. The titles of tabs that aren't the current one are the window's `text`, faded. Selected text in the window's own boxes, such as Go to File, is on the window's accent, faded
- Some are the same in every theme: the spelling underline, Markdown's `==highlight==`, and the Git page's and diffs' colors for added, changed, and removed
- To change one of Fernanda's own themes, make a file with its name. Yours is used in its place, all of it, until you delete the file. That includes one with a mistake in it, which looks as System does rather than as the theme it replaces
- A vault keeps the names of its themes, not their colors. On a computer that doesn't have the theme, it's listed as not available, and that part looks as System does until the theme is there. PDFs do the same

## Settings

Ctrl+, or the gear beside the vault switcher. Settings belong to the vault and apply as you change them, apart from General's, which belong to Fernanda as a whole. The scroll wheel always scrolls the page, and never changes a list or a slider it passes over.

- **General**: the version, Check for updates, whether Fernanda checks on its own, and the interface language. The Microsoft Store version has the version and the language only (see [Updates](#updates))
- **Editor**: line numbers, wrap lines, left/right margin, highlight current line, selection handles, style Markdown (large headings, accent color), style Fountain (accent color), markup opacity, new files (plain text or Markdown), tab width, center on scroll, double-click selects whitespace, typing helpers (auto-pair brackets and quotes, step past closing punctuation), check spelling, spelling language
- **Appearance**: match themes, window theme and accent, editor theme and accent, the themes folder (see [Themes and accent colors](#themes-and-accent-colors)), text font, Markdown font and Fountain font (or use the text font for either), bold, italic, font size, show tab title bar, show menu bar (not on macOS), PDFs follow dark mode, use theme colors in PDFs
- **Status bar**: the word counter and the cursor position, and which parts of each to show
- **Focus timer**: whether it shows, the lengths of focus and of each break, and how many focus periods come before a long break
- **Git**: whether the Git page shows in the sidebar, for a vault in a repository
- **Snapshots**: whether they're taken, how often, and how many to keep (see [Snapshots](#snapshots))
- **Backups**: Back up now (see [Backups](#backups))

A Common Vault file opened in a project's window uses that project's settings.

## Updates

Fernanda tells you when a newer version is out. It doesn't download or install it: to update, download the installer from the release page and run it, as you installed Fernanda.

The Microsoft Store version is the exception: the Store keeps it up to date, so it never checks, and nothing below applies to it. Its General page shows the version, with "Updates come from the Microsoft Store."

- Settings → General shows the version you have and a Check for updates button. When a newer version is out, it names it, and Open release page takes you to it
- Fernanda also checks on its own, a few seconds after it starts and then once a day while it runs. A check is one request to GitHub for the list of releases. It sends nothing from your vaults or files, but like any web request it shows GitHub your IP address, and it names Fernanda's version. The [privacy statement](../../PRIVACY.md) has the details
- "Check for updates automatically", in General, turns this off. The Windows installer asks too: its answer is the starting point for everyone who uses that install, and the switch in General changes it for you. The macOS and Linux builds have no installer, so there it starts on
- When a newer version is found, an arrow appears in the status bar of every window. Clicking it opens General. It then stays hidden until a still newer version comes out
- While Fernanda is in beta, every release counts, betas included
- While Fernanda is in beta, it warns at launch not to trust your writing entirely to a beta, and to keep backups. "Don't show this again for this version" silences it until the next version

## The Microsoft Store version

The same app, for Windows (x64), installed and updated through the Microsoft Store. It differs from the downloaded version in where it keeps its own settings, and in updates (see [Updates](#updates)).

- On its first launch, it uses the downloaded version's settings and vault list, if they're on the computer
- Otherwise it keeps its own, apart from the downloaded version's, and from then on always uses those, even if the downloaded version is installed later. The two then each keep their own
- Uninstalling it removes only its own settings and vault list. The downloaded version's, and your vaults, are never touched
- Only one Fernanda runs at a time, whichever version: starting one while the other is open does nothing

## Language

Fernanda's menus, settings, and messages are in English and Spanish.

- By default Fernanda uses your system's language, if it's one of these, and English otherwise
- Settings → General → Language picks one instead. The change takes effect the next time Fernanda starts, and a Relaunch button beside the setting restarts Fernanda to apply it, saving everything first as Quit does
- Standard parts of dialogs, such as their Cancel buttons, follow the same language
- Numbers and dates keep your system's regional format whatever the language

## What Fernanda keeps in a vault

| File | Holds | Meant to be committed or synced? |
|---|---|---|
| `.fernanda/settings.json` | Editor, spelling, status bar, focus timer, Git, and snapshot settings | Yes |
| `.fernanda/dictionary.txt` | Words added to the vault's dictionary | Yes |
| `.fernanda/order.json` | The folders you've put in a custom order, and the order of each. Only there once you've arranged one | Yes |
| `.fernanda/appearance.json` | Themes and accent colors, whether the themes are matched, font settings, whether tabs show their title bar, whether the menu bar shows, whether PDFs follow dark mode, and whether they use the theme's colors | Yes |
| `.fernanda/workspace.json` | Window, pane, and tab layout | No, it is specific to one machine |
| `.fernanda/history/` | Writing history, one file per computer | Yes |
| `.fernanda/.gitignore` | Ignores `workspace.json` | Yes |

Deleting `.fernanda/` while the vault is closed resets its settings, layout, dictionary, custom orders, and writing history, and nothing else.

The list of known vaults, and which of them is the Common Vault, is kept outside any vault, in Fernanda's application data folder. So are the spelling dictionaries, in its `dictionaries` folder. The bundled ones are copied there on launch if they're missing, and never overwritten.

Snapshots, backups, rescue copies, and your custom themes are kept outside every vault too, beside the default vaults in `Documents/Fernanda`.

### Damaged settings files

- If `settings.json` or `appearance.json` can't be read (a merge conflict in it, say, or another program has it locked), Fernanda says so when the vault opens and uses the default settings in its place. It leaves the file as it is, so changes to those settings aren't kept until you fix or delete the file and restart Fernanda. No snapshots are deleted for being over the default number to keep
- If the window layout, `workspace.json`, is damaged, the vault opens without its tabs, and the damaged file is moved to `.fernanda/damaged/`
- If Fernanda's own settings file, `fernanda.json`, is damaged, Fernanda says so and starts a new one, and the damaged file is moved to a `damaged` folder beside it. The list of vaults starts again; the vaults themselves aren't touched
- If either of those two is locked by another program instead, it's left alone, and nothing is saved to it until Fernanda or the vault is next opened

## Keyboard shortcuts

| Action | Shortcut |
|---|---|
| New file | Ctrl+N |
| New folder | Ctrl+Shift+N |
| Go to file | Ctrl+O |
| Settings | Ctrl+, |
| Undo / Redo | Ctrl+Z / Ctrl+Y |
| Cut / Copy / Paste | Ctrl+X / Ctrl+C / Ctrl+V |
| Select all | Ctrl+A |
| Find | Ctrl+F |
| Find and replace | Ctrl+H |
| Next / previous match | F3 / Shift+F3 |
| Navigate back / forward in the current tab | Ctrl+Alt+Left / Ctrl+Alt+Right |
| Zoom in / out / reset (in a text view, the font size) | Ctrl+= / Ctrl+- / Ctrl+0 |
| Follow a link in Markdown (in a new tab) | Ctrl+click (Ctrl+Shift+click) |
| Follow a link in a PDF | Click |
| Switch the sidebar between the files and the Git page | Ctrl+Shift+G |
| Commit, on the Git page | Ctrl+Enter |
| Show or hide the menu bar (not on macOS) | Ctrl+M |
| Quit | Ctrl+Q |

The menu bar is hidden until shown, and each vault remembers whether it shows. Every shortcut works without it.

## Differences from Obsidian

Fernanda follows Obsidian's behavior wherever it has no reason not to. Where it differs:

- **Plain text first.** `.txt` is the default type (Obsidian doesn't open it), unless a vault makes new files Markdown. Markdown's own links are followed, but there are no wikilinks, backlinks, tags, or metadata, and renaming a file leaves links to it as written
- **Markdown's marks are always in view.** Obsidian's Live Preview hides them away from the cursor; Fernanda styles Markdown as Obsidian's Source mode does, with the marks faded. There is no reading view
- **Markdown styling can be turned off,** and its larger headings and accent color each have a switch. Obsidian always styles Markdown, even in Source mode, and takes sizes and colors from its theme
- **Converting between plain text and Markdown is built in.** Obsidian opens Markdown only; its community plugin Plain Text Editor adds the same conversion
- **Fountain screenplays are styled.** Obsidian doesn't open `.fountain` files; community plugins such as Fountain add them
- **Markdown is styled a line at a time.** Emphasis and links don't run across a line break, as CommonMark lets them within a paragraph, and only `#` headings are styled
- **A Common Vault shared by every vault** (see [The Common Vault](#the-common-vault)). Obsidian has no way to share files between vaults; its help advises against the symlinks people use for it
- **Vaults inside vaults are supported.** A file inside two open vaults is one document in every window, and the vaults' file operations keep every window in step. Obsidian's help has recommended against nesting vaults
- **Line endings are preserved.** Obsidian rewrites them to LF
- **A failed save doesn't simply close the window.** Closing a window whose files won't save asks first, and closes only with rescue copies of the unsaved text. Obsidian shows a notice and closes
- **Rescue copies** of changes that can't be saved. Obsidian has none; its File Recovery takes snapshots of files at intervals instead
- **Snapshots of the whole vault.** Obsidian's File Recovery snapshots each note on its own, every 5 minutes by default, keeps them for 7 days, and brings one back by copying its text out. Fernanda's are zip files of the whole vault, every type of file included, kept by number rather than by age, which any program can open. Both are kept outside the vault
- **Backups on request.** Obsidian has none built in; its help says File Recovery isn't a complete backup, and recommends backing up separately
- **A dropped file opens.** A file dragged onto an editor opens there; in Obsidian it inserts a link
- **Bold and italic font settings** for the text as a whole, since a plain-text file has no emphasis of its own. In an italic font, Markdown's emphasis is upright
- **A font of its own for Markdown,** Lato beside the text's Literata, and for Fountain, Courier Prime, unless the vault turns either off. Obsidian has one text font
- **Ctrl+wheel always changes the font size.** Obsidian's "Quick font size adjustment" is a setting, off by default, and only works with Ctrl held before the scroll starts. Ctrl+= and Ctrl+- change the font size in a text view; in Obsidian they zoom the whole window
- **A margin setting** in place of "Readable line length", and a switch to turn wrapping off
- **Find has Match case and Whole word.** Obsidian's search in a file has neither. Fernanda's highlights also stay while you edit, until the bar is closed
- **Go to File lists every file with nothing typed,** the recent ones first. Obsidian's Quick switcher lists only the recent ones
- **Files created from Go to File take the vault's new-file type,** `.txt` unless set to Markdown, unless the name has another text extension. Obsidian's are Markdown. They always start at the vault's root; Obsidian follows its "Default location for new notes" setting, whose default is also the root
- **Delete and Select All in the right-click menu.** Obsidian's editor menu has only Cut, Copy, and Paste
- **One spelling language per vault.** Obsidian can check several at once
- **A system language with no dictionary is shown as not installed.** Like Obsidian, a vault's spelling starts in the system's language. Where there's no dictionary for it, Obsidian shows it as chosen and checks nothing; Fernanda lists it as not installed, and checks it once its dictionary is put in the dictionaries folder
- **TIFF images** are supported. SVG and AVIF are not
- **Images zoom**, like PDFs
- **PDFs follow dark mode** unless the vault turns it off. Obsidian's PDF view has "Adapt to theme" in its display options, off until turned on, which makes them plain dark whatever the theme. Fernanda can use a custom theme's own colors instead, light or dark. Fernanda flips pictures' lightness with the rest of the page; Obsidian leaves pictures as they are
- **File and folder icons** in the file tree
- **Folders can be put in a custom order.** Obsidian's file explorer sorts by name or date, the whole vault at once; community plugins such as Manual Sorting add dragging files into an order
- **Clicking off the file tree's rows clears its selection.** Obsidian keeps a selection until another entry is clicked
- **Manage Vaults can list vaults by name.** Obsidian's vault list is always most recently used first
- **No fallback trash.** If the system trash refuses an entry, Fernanda declines; Obsidian moves it to a `.trash` folder in the vault
- **A vault whose folder vanishes has its window closed**, after a message, where Obsidian leaves an empty window open. This includes a vault folder deleted from inside another vault
- **No Move Vault command.** Obsidian's vault switcher can move a vault to another folder. In Fernanda, move the folder from the file tree of a vault that contains it, and the vault follows; or move it in your file manager, then open it from its new place
- **The mouse's back and forward buttons step the pane under the pointer.** Obsidian's step the current tab wherever the pointer is
- **The tab title bar's arrows have no list.** Right-clicking one of Obsidian's lists where it leads. Clicking its title doesn't rename the file, and its folders don't show themselves in the file tree, as Obsidian's do
- **A new tab has no tab title bar.** Obsidian shows one over its empty tab, though neither app can go back to an empty tab or forward from one
- **The tab title bar keeps the outermost folders.** Obsidian shortens every folder alike; where even shortened folders don't fit, Fernanda drops the innermost first
- **Undo outlasts a change made outside Fernanda.** Obsidian keeps the undo history of the last 20 files you've moved away from, unless the file was changed outside it. Fernanda keeps that of the last 20 text files closed or replaced, and an outside change to one is one more undo step, as it is for an open file
- **Licenses are in the app.** Obsidian lists its third-party credits on its help site
- **The window and the editor have a theme and an accent color each.** Obsidian has one of each for everything it shows. With **Match themes** on, as it is to begin with, choosing a theme for one chooses it for both
- **Custom themes are a few colors in a file, shared by every vault.** An Obsidian theme is a style sheet, kept in each vault, with a light and a dark version that its light or dark setting chooses between. A Fernanda theme has one look, chosen in place of light or dark, and there's no list of other people's themes to install from
- **Resetting an accent color goes back to the theme's,** or to the system's where the theme has none
- **A switch for the menu bar.** On Windows and Linux, whether Obsidian shows its menu bar comes with its window frame style, a setting for every vault that takes a restart. Fernanda's shows or hides at once, with Ctrl+M or in Settings → Appearance, and each vault keeps its own
- **Stepping past closing punctuation** is Fernanda's own, as is the switch over both typing helpers
- **No Markdown pairing.** Obsidian's "Auto pair Markdown syntax" pairs `*`, `_`, and the like, and applies them to selected text. Fernanda pairs brackets and quotes only
- **A focus timer is built in.** Obsidian has none; community plugins add one, and some of them log each session to a note. Fernanda's settings are kept per vault, as a plugin's are, and it writes nothing into the vault
- **Writing history is built in.** Obsidian has none; community plugins such as Better Word Count keep the words typed today and totals for the vault. Fernanda's is kept per vault, in the vault, and adds up the writing from every computer the vault is synced to
- **Import is built in,** for any file Fernanda opens, which is copied in, and for Word documents, converted to plain text. Obsidian brings files in by dragging them onto its file explorer, which Fernanda doesn't do yet. Its Importer plugin has you pick a format before the files, and doesn't take Word documents; community plugins convert them to Markdown. Fernanda picks what to do from each file's extension, so one import can mix types
- **Git is built in.** Obsidian has none; its community plugin Obsidian Git adds commits, pulls, and pushes, which it can also run on a schedule. Fernanda's Git page does what GitHub Desktop does, and contacts the remote only when you click
- **Updates aren't installed for you.** Fernanda says a newer version is out and links to it. Obsidian downloads updates itself and applies them when it restarts

## Differences from Scrivener

Obsidian has nothing made for long writing projects, so for those features Scrivener is the comparison. Where Fernanda has one:

- **A folder is sorted by name until you arrange it.** Scrivener's Binder is always in the order you put it in, with no names to fall back on. In Fernanda the files are ordinary files in ordinary folders, so the order is kept beside them, and other programs don't see it
- **Writing history keeps words written as well as net words.** Scrivener's Writing History keeps net words alone, worked out from the change in the project's total, so a day spent rewriting can show little or nothing. Fernanda also keeps the words each edit added, which deleting doesn't take away
- **Writing time is recorded.** Scrivener's Writing History records words and characters
- **Each computer keeps its own record, and the records are added up.** A vault synced between computers, or committed with Git, shows the writing done on all of them, and no two computers write the same file. Scrivener keeps one history inside the project, and people syncing a project between devices report days that come out as zero or a handful of words
- **Word documents come in as plain text.** Scrivener's File → Import → Files keeps a Word document's formatting, as rich text, and its Import and Split cuts one into several documents at a separator. Fernanda keeps the words, with footnotes and endnotes as numbered notes after the text, one document to one file

## Known limits

Limits of one feature are in its section. These belong to none.

- Starting Fernanda while it's already open doesn't bring its window forward
- Right-to-left layouts are not supported
- macOS and Linux builds exist but are not well tested
