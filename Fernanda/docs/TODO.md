# TODO

Bugs and code chores. Features that aren't built yet are in [Future.md](Future.md); conventions are in [CodeStyle.md](CodeStyle.md).


## Current (sort later)

- [ ] In-app way to diff snapshots AND backups against the current text, so a user can know more readily which saved version might have the state they want back, if they do
- [ ] Shrink CV icon on tabs (but not the pin nor the close or add buttons)
- [ ] No way to collapse an expanded empty folder
- [ ] Need a way to collapse and expand sidebar easily
- [ ] Consider different CV icon?
- [ ] Maybe: Workspaces vs Workspace, and the ability to switch between them within the same vault
- [ ] Scroll bar menu uses editor font
- [ ] Context menu corners are cut off
- [ ] I'd like a context menu on the splitter handles that provides a perfect centering
- [ ] Gloss (name?) file for mapping/planning translations
- [ ] Can't click out of Git commit summary/description fields when clicking elsewhere in the Git panel
- [ ] Git summary doesn't prepopulate when there's only one file (should do as Desktop does, and say "Update settings.json" for example)
- [ ] .themes folder doesn't rebuild if deleted. Probably should. The others, .backups and .snapshots have triggers to rebuild, but that one doesn't
- [x] Let writers put files and folders in an order of their own. Built as custom order, by dragging in the file tree (see "Custom order" in [Features.md](Features.md))
- [ ] Corkboards (now that folders have an order of their own, see "A corkboard" in [Future.md](Future.md)): how would that work? Perhaps a corkboard file that's placed within a folder and then acts on that folder. So, a user has a folder for their chapters and they can add a corkboard to that folder and open it to add notes to files and rearrange? Is that good enough?
- [ ] Exporting a draft: would involve some sort of ongoing checked list that includes and orders files for the export
- [x] Switch in settings to match themes when available. Switching either would try and find the same-named theme in the other and switch that also. **Match themes**, on by default
- [ ] Accept gradients for window color
- [x] Make excessively long drop downs smaller and scrollable, and begin them (where cursor is) at selected value. A long list now shows 12 rows (`COMBO_MAX_VISIBLE_ITEMS`), then scrolls. It opens below its box, scrolled to the selected value, rather than with that value under the cursor (see "Rejected approaches" in [Architecture.md](Architecture.md))
- [x] The current line highlight could have a hairline gap where the line's text ended, at any display scale. Qt paints a full-width extra selection in two pieces, behind the text and after it, whose edges don't always meet. The editor now paints it as one rectangle before the text (`TextEditor::paintLineHighlight_`)
- [ ] In Spanish, "Temporizador de concentración" (Focus timer) is too wide for the settings dialog's list of pages, so it's cut off and the list gets a horizontal scroll bar. The list could be made as wide as its longest name
- [x] Accent color, defaulting to the system's, on switches, important buttons, and pins. Built as one for the window and one for the editor (see "Themes and accent colors" in [Features.md](Features.md))
- [x] Ability to set window and editor to system, dark, light, or custom, separately. **Settings → Appearance**
- [x] Re: the above: how to choose when to use PDF dark mode? By the editor's theme: a PDF is recolored when the page it's on is dark, a custom theme's included. **Use theme colors in PDFs**, off by default, uses a custom theme's own colors, light or dark
- [ ] Maybe: A global settings window which can be used to overwrite all vaults' settings? Or simply supplant them without overwriting? (See "Settings for every vault at once" in [Future.md](Future.md))
- [ ] Go through Fernanda's code for functions general enough to belong in Coco, such as the color ones in `ui/widgets/Colors.h` and `ui/widgets/Accent.h`
- [ ] JP UI text
- [x] Merriweather and Merriweather Sans looked thin and blocky at the 12 pt default on a 100% display, the tops of curved letters most of all. Google's builds carry no hinting, so nothing snaps a thin stroke to the pixel grid at 16 pixels, and Merriweather thins its strokes where a curve meets a stem. Replaced by Literata, which keeps its joins at full weight, and Lato, which is hinted (see "Rejected approaches" in [Architecture.md](Architecture.md))
- [x] Change branding/site font when decided. Literata stays the brand's typeface, and the text default
- [ ] Currently, clicking links to Markdown headers puts the header center screen. Should it go to top (if possible) instead?
- [x] Settings toggle for default new tab file type (TXT or MD). **Settings → Editor → New files**
- [x] Make the MD links followable (browser or within document itself). See "Links" in [Features.md](Features.md)
- [x] Background for code blocks / lines. Painted panels behind code blocks, quotes, and inline code
- [x] Different default font for MD vs TXT? Lato for Markdown beside Literata, and Courier Prime for Fountain
- [x] Potentially swap no-TXT indicator to no-MD indicator when switching new file type. The tree leaves the new-file type unlabeled
- [x] A link inside another link's text (`[a [b](c) d](e)`) was styled, and followed, as the outer link, to `e`, with `[b](c)` as its text. CommonMark lets no link contain another: the inner `[b](c)` is the link, and the outer brackets and `(e)` are plain text. Links are now found as CommonMark finds them, with a stack of open brackets, so the innermost link wins. An image can still sit in a link's text (`[![alt](img.png)](page)`), and a link in an image's
- [x] A nested list item's marker wasn't styled when indented by a tab or four spaces, as nested items usually are. The parser took CommonMark's three-space limit for every block marker, and counted no tabs. A line alone can't show the item it's nested in, so quote marks, list markers, and task boxes are now found after any run of spaces and tabs; headings, rules, and fences keep the limit
- [ ] Maybe bold and dim all MD tokens (like even asterisks on italics and > on quotes and ` on code etc), and then also flip them when the editor is in bold (even the headings, which don't flip right now)
- [ ] Fix website title in search results
- [ ] Dev toggle in UiConstants for a hairline above status bar
- [ ] Hunt for too-narrow tests and remove them if needed
- [ ] Maybe: Ctrl+wheel over a PDF or an image zooms one step per wheel event, while a text view adds the wheel up into whole notches before changing the font size (`TextEditor::wheelEvent`). A precision trackpad sends many small events, so PDFs and images zoom far faster on one than the font size changes. Worth matching if it feels off
- [x] Automatic dark mode conversion for PDF? Built: in dark mode, a PDF's pages are recolored to match, switched per vault in Settings → Appearance (see "PDFs and images" in [Features.md](Features.md))
- [x] Update MS Store description and ensure doc aligns
- [x] Ensure website is linked in MS Store over GitHub (maybe)
- [x] Add writing history to README, MS Store, and webpage
- [ ] Scrivener comparisons in README? (Probably later, when there's more to compare)
- [x] At a fractional display scale (125%, 150%), some one-pixel lines came out thicker than others: the rules in the settings and Writing History dialogs, menu separators, splitter handles, and the marks between tabs. Each was one logical pixel thick, which Qt fills as one device row or two depending on where it lands. They're now drawn a whole number of device pixels thick (`Hairline::draw`; see "The style" in [Architecture.md](Architecture.md))
- [ ] Condense code comments. The longest are class comments: nine run to 250 words or more, `TextEditor`'s and `TypingHelpers`' the longest
- [x] Trim [Architecture.md](Architecture.md), about 25,000 words. Now under 14,000: it keeps the rules that span files and the approaches rejected, and leaves the rest to the headers (see "Docs" in [CodeStyle.md](CodeStyle.md))
- [ ] Places where logging would be useful but is missing
- [x] The Writing History dialog, left open past midnight, kept showing the previous day under Today until the next edit updated it. It now checks the date once a minute, which also catches a computer that slept through midnight, where a timer set for midnight might not
- [x] Dragging a list's scroll bar left a row's hover wash behind: in the Git changes list, the file trees, Go to File, Manage Vaults, and the settings nav. While a scroll bar is dragged it has the mouse, so the list is sent no hover events, and it hovers the row under the pointer only when it scrolls. Moved off the rows without scrolling, or let go outside the list, the pointer left a row lit that it had never left as far as Qt knew. Each list now follows the pointer during a drag (`HoverSync::followScrollBars`)
- [x] Switching to the Git page selected the first changed file. Given the focus, a list with no current row makes its first row current without selecting it, and the page, rebuilding on the fresh status, kept the current row as if it were the selection. It now keeps the selection, and leaves no current row when nothing is selected. Clicking below the files, or on the header beside the count, clears the selection
- [ ] Have installer(s) remove old or outdated files in app data directory? (Is this wise, on the off chance a user has put their own files in the directory? I would say this is a hard maybe, leaning toward don't do)
- [ ] Re: menu and context menu items: for items that are not always doable (like Git page's discard, when a hold is active), I'd like to have a consistent rationale (documented) and implementation (visible? enabled vs disabled?)
- [x] PDF pages flashed white when the window or a pane was resized. QPdfView threw away every rendered page on a resize at fit to width, and drew each page white until it rendered again. `PdfPageView` draws the old render, scaled, until the new one lands
- [x] Resizing a PDF at fit to width moved the view to another page. Every page above the view resized while the scroll position stayed put, so widening a pane by a tenth in the middle of a long PDF carried the view several pages on. A resize now holds the spot at the top of the view, as a zoom holds its anchor
- [x] Daily/lifetime words typed per vault. Built as the Writing History dialog (see "Writing history" in [Features.md](Features.md))
- [ ] Exporting functionality (may be a dialog (saved as config, so setup persists) where user can set a "root" for their export - so it doesn't include notes and the like; would perhaps be a draggable (for custom ordering) list of the files, with checkboxes (unselect = exclude from export), for essentially "compiling" to single file?)
- [ ] May want to subdivide core folder further (like add "vault"?); possibly ui as well

## Bugs

- [x] On Windows, the pointing hand over a Markdown link stayed on screen after following the link, and after going back with the mouse's back button, Ctrl no longer brought the hand up until the mouse moved, or the I-beam stayed instead. Both replace the view under the pointer during a mouse press, after which Qt stopped sending the new view Enter and Leave and kept showing the old widget's pointer. The link hand is now the application's override pointer, and the editor asks where the pointer is rather than waiting for Enter (see "The text editor" in [Architecture.md](Architecture.md))
- [x] A heading holding a link (`## See [the notes](notes.md)`) wasn't found by the link GitHub would write for it (`#see-the-notes`): the heading was matched with its link's destination in its text. It's now matched by what it shows (`MarkdownLinks::headingText`)
- [x] Turning off selection handles in Settings while a handle had the open hand left that hand on the text until the mouse moved over it. The editor now sets the viewport's own pointer from the handles whenever it looks again, wherever the mouse is

- [x] A vault on a drive's root had no name of its own, and each place filled it in differently: blank in Manage Vaults and the vault menus, "Vault" in the vault switcher and archive names, "Common Vault" in the drawer, its path in Settings and Writing History, and nothing in rescue copies, which went straight into the rescue folder. Every place now asks `vaultName` (see "Identity" in [Architecture.md](Architecture.md)). Manage Vaults offered Rename for it, which could only fail; it's now disabled
- [x] On macOS and Linux, a file or folder with a `\` in its name, or a vault folder named like `a:b`, failed `Zip::isEntryName`, so every snapshot and backup of that vault failed, and a debug build stopped at the assertion 30 seconds after the vault opened. Such files are now left out and named on the settings pages, and such a vault's archives have `Vault` as their top folder
- [x] The archive unchanged check compared modified times as a zip stores them, in local time to an even second. A same-size edit within two seconds of the last archive read as no change, and a file dated in the hour repeated when daylight saving time ends, or before 1980, read as changed every time, so an idle vault took a new identical snapshot every interval until its real ones were pruned away. It now compares contents (CRC-32)

- [x] Two dialogs run with `exec()`, the non-UTF-8 warning (`LossyOpenPrompt`) and the save-failure message on a window close (now `VaultWindow::askToCloseWithCopies_`), were window-modal, so Quit from another window, or the missing-folder check when Fernanda becomes active, could close their window while the dialog's event loop was on its stack. A deferred delete runs in the loop it was posted from, so the window, and the dialog on the stack with it, would have been deleted before `exec()` returned. Both are now application-modal, and the folder check waits until no nested event loop runs (see "Dialogs and event loops" in [Architecture.md](Architecture.md)), which also covers Go to File and the tree's delete confirmation
- [ ] Unverified on macOS: whether Quit from the Dock or the application menu still reaches `App` while an application-modal dialog is up. If it does, it closes windows under a running `exec()` as the old window-modal dialogs allowed
- [ ] Unverified on Windows: whether the native file dialog (Import, Create new vault, Open folder as vault) keeps Fernanda's other windows from taking clicks, as Qt's own dialog does on Linux. If it doesn't, setting or unsetting the Common Vault in Manage Vaults during an Import from its drawer would delete the drawer's tree and the old Common Vault's `Vault` under the dialog, and the import would use them when the dialog returns. The fix would be for `App::setCommonVault_` to wait out nested event loops as the missing-folder check does
- [ ] The Linux AppImage doesn't start on Ubuntu 22.04, Debian 12, Linux Mint 21, or other distros of that age. It carries no `libstdc++`, and Fernanda, built with g++ 13, needs `GLIBCXX_3.4.31`, which those distros' g++ 12 library doesn't have (the bundled Qt needs only `3.4.29`, and nothing needs a glibc newer than 2.34). It does start on Ubuntu 24.04, Debian 13, Fedora 38 and later, and Arch. Building with g++ 12 isn't an option, since Coco uses `<format>`. Until it's fixed, the README and release notes should give the minimum. The fix is to bundle g++ 13's `libstdc++` and `libgcc_s` and have the AppImage's launcher use them only when the system's are older, since an older `libstdc++` forced on a newer system breaks graphics drivers built against the system's. Linking `libstdc++` statically would leave two C++ runtimes in one process, Fernanda's and Qt's
- [ ] The AppImage bundles only Qt's X11 platform plugin, so on a Wayland desktop Fernanda runs through XWayland, which can be blurry with fractional scaling. Bundling the Wayland plugin is a change to the AppImage step in `release.yml`
- [ ] On macOS, a window's title bar follows the system, not the window's theme, so a light theme has a dark title bar in dark mode. AppKit colors one by its window's appearance (`NSWindow.appearance`), which would go in `TitleBars`
- [x] Sidebar page switch buttons need constant for padding between the buttons (right now they're completely adjacent)
- [x] Switch line highlights (in editor, not diff) back to QPalette roles? The editor now reads the palette's `AlternateBase`, which holds a faint shade of the editor's accent, or a custom theme's own highlight if it sets one
- [ ] Would very much like a way to update the FocusTimer's current time in the context menu and tooltip in real time
- [ ] Perhaps change FocusTimer icon to hourglass
- [x] May want to allow clicking to left or right of file in tree to also clear selection (right now clearing selection only works when clicking below all files in a tree)
- [ ] VaultSwitcher's menu should open upward
- [ ] Closing every window from the Windows taskbar (right-click the icon, Close all windows) reopens only one vault next launch. To Fernanda the closes look like closing each window by hand, which clears that vault's open flag while another is still open; only the last keeps it. Pop-outs can be lost the same way, if one closes before its vault window saves the layout. A short grace period before a closed window's flag is cleared, dropped if the app quits first, would cover vault windows; pop-outs would need their layout kept for that time too
- [ ] "Go to file" on a new tab in a pop-out used to activate the main window and never return focus to the pop-out. Likely fixed now that the switcher opens over the page's own window: verify
- [ ] Pop-out Z-order isn't restored: a pop-out that was in front of its vault window comes back behind it. Vault windows restore in the right order among themselves, so this may be pop-outs only, and may not be fixable (which would be fine)
- [x] Opening the file already in the active tab replaced its view with a new one, so the cursor and scroll went back to the top. It's now only focused
- [x] A file made or deleted outside Fernanda within about a quarter of a second before Fernanda renamed or moved its folder was missing from the tree, or stayed in it, until something else in that folder changed. Its report was waiting under the folder's old path, or lost with the released watch. A folder watched again is now re-listed too (`VaultTreeModel::rewatchAndRelistSubtree_`)
- [x] An open file changed or deleted outside Fernanda within about a quarter of a second before Fernanda renamed or moved it, or its folder, kept its old text, or its tab, and the next edit saved over the other program's change. Open files are now checked against disk after a rename or move, or one that fails (`BufferStore::rewatch_`)
- [x] Another program saving an open file again with nothing changed in it could replace typing not yet saved, if Fernanda hadn't saved the file since opening it. The typing was one undo away, and copied. What a file held when it was opened is now remembered, as what was last saved already was
- [ ] Minor: dragging a file quickly from near its row's bottom edge moves the selection highlight down to the next row, though that row isn't selected
- [x] New file and New folder in a collapsed folder left it collapsed, so the new entry couldn't be seen. The tree that asked now opens the folders above it and selects it
- [x] Manage Vaults' row for a vault whose folder is missing was taller than the others, and its name sat far from its warning icon. The list sizes its icons to the glyph, gives every row one height, and `Style` keeps a list item's text the tree's margin from its icon
- [x] A file inside two open vaults (nested vaults, or a project vault containing the Common Vault) had a buffer in each. Each autosave came back to the other as an outside change and reloaded as an undo step, and a rename, move, or delete in one vault discarded the other's buffer, losing up to three seconds of typing. Buffers now live in one `BufferStore` for every vault and window, keyed by `PathKey` (see "One store for every buffer" in [Architecture.md](Architecture.md))
- [x] On Windows, renaming, moving, or deleting a folder failed when another vault's window had expanded a folder inside it, since that tree's watch is an open handle; and once that worked, the other window's tree collapsed the moved folder. The store now releases and updates every vault's tree around a folder operation
- [x] Moving, renaming, or trashing a folder that held another open vault's folder, from inside Fernanda, left that vault's window open over a missing folder, with a dead file tree, until Fernanda next became the active app. Its message then said the folder was moved outside Fernanda. The store now announces the operation and `App` handles it at once, saying where the folder went
- [x] A file moved out of a window's vaults from another vault's window kept its tab there, dropped from `workspace.json` at the next save, and a file moved between a window's two vaults kept its old guest mark. The window now closes or re-marks the tab
- [x] A vault on a network share (`\\server\share`) lost a slash when saved to `fernanda.json`, so it showed as missing after a relaunch; and on Linux and macOS a backslash in a file name was taken for a separator. `Coco::Path::prettyQString` now builds the path from its parts, keeping a UNC root
- [x] On Windows and macOS, one folder opened by two letter cases opened two windows and two `Vault`s. `App` keys its open vaults by `PathKey`
- [x] On Windows and macOS, renaming a folder by letter case alone, from inside a vault that contains other open vaults, left those vaults spelled the old way: in their windows, in the vault list, and in their file trees' paths. Each now moves to the new spelling everywhere (`Vault::moveRoot`)
- [x] A vault folder moved or renamed from inside another vault was then listed as missing. Its record now follows the folder
- [x] The known-vaults list could hold two records for one folder: a Common Vault re-spelled in one session came back twice after a relaunch, and a rename onto a folder already listed as missing added a second. `AppConfig` now matches records by `PathKey`, merges them on load, and merges a rename onto an existing record
- [x] Renaming a vault in Manage Vaults checked only for slashes, so a name like `CON`, or one ending in a dot, reached the rename. It now uses the same rules as creating a vault (`UserTextEntry`)
- [x] Manage Vaults checked a new name only after OK, so a refused name was lost and had to be typed again, and it refused a change of letter case alone on Windows and macOS as a folder already there. It now uses the tree's `RenameDialog`, which checks as you type
- [x] A settings change made in a vault's window in the half second before its folder was moved from inside another vault was lost: its save went to the old place, which was gone. Open vaults now follow their folders, so the save goes to the new place
- [x] A rename onto the name of a file just deleted outside Fernanda, before the deletion was reconciled, overwrote that file's buffer in the store and left it open with no entry. The stale buffer is now discarded first
- [x] Names like COM¹ or LPT³ were allowed, though Windows reads the superscript digits one, two, and three as digits and reserves those names as ports in every folder. `UserTextEntry` now refuses them, and `UserTextEntryTest` covers the name rules
- [x] Opening or closing the Common Vault drawer left hover where the cursor had been: the header kept its wash after moving away, and sometimes the common tree's first row stayed lit. Qt marks what's under the mouse only when the mouse moves, and a toggle moves the header and both trees under a still cursor. One tick after a toggle, the drawer now corrects its header's under-mouse flag, and both trees hover the row actually under the cursor (`HoverSync::syncView`)
- [x] Typing a space after punctuation that had gone before a step's space gave two spaces: `(word  , then` became `(word),  then`, and Enter there left a space at the end of the line. A space typed straight after that punctuation is now taken as the one already there, and Enter drops it
- [x] Closing a window with tabs ran each page's `destroyed` handler on a `TabPaneLeaf` whose destructor had already finished, reading a member of an object no longer of its type (undefined behavior, harmless in practice, found by UndefinedBehaviorSanitizer). The leaf now cuts its pages' connections in its destructor. CI runs the tests under the sanitizers too
- [x] Opening a text file added an invisible undo step and saved the file unchanged. Undoing past your own edits then replaced the whole text with itself, and the cursor jumped to the end of the file. The editor set its document's margin after the document was shared with the buffer, and Qt reports a format change as a change to all the text. The margin is now set before the document is shared, and the buffer ignores a change that leaves the text as it was
- [x] A selection handle at the start or end of a line was cut off by the side of the text area. The handles are painted into the viewport, and the text was only Qt's default 4 px document margin from its edge. Part of the side padding is now that margin (`TEXT_DOCUMENT_MARGIN`), wide enough for a handle
- [x] The Editor settings page's "Open folder" button was the dialog's default, so Enter on that page opened the dictionaries folder. A `QDialog` makes a push button auto-default unless told otherwise; `SettingsPage::addRow` now turns that off for every button in a row
- [x] The "Options" heading in the settings dialog took the hover wash, as if it could be chosen. An item view marks the row under the mouse as hovered even when it's disabled, so `Style` now gives a disabled row no hover wash
- [x] Clicking "Check for updates" moved focus to the next control. The button was disabled while a check ran, and a disabled widget gives up focus. It now stays enabled: asking again starts no second check
- [x] A combo box's drop-down list showed two edges, a rounded panel inside a square window, and was narrower than its box, cutting off "System default". `Style` now draws the list's window as a menu's
- [x] A combo box's drop-down list stayed in the system's colors in a window with another theme: white over a dark settings dialog. Qt gave the list the application's palette, not its box's, as it does any list opened as a menu. The lists no longer open that way
- [x] On Windows, a drop-down list flashed a black border as it opened. Qt rolled it open with a picture of the list, in a window that isn't see-through, so the list's shadow came out black. `Style` turns that animation off
- [x] The debug log's selected text was black on grey, it had a blue border while focused, and its scroll bar was black on black. It now reverses its colors for a selection, has no border, and uses the dark theme's scroll bar
- [x] A combo box's longest value could lose its last character ("English (United States)" at 125%). Qt left no room after the text once the scroll bars were made thin; `Style` adds `STYLE_FIELD_H_PADDING`
- [x] At 100% scale, the tab close X and the tree's chevrons were lopsided. At 12 pixels Lucide's stroke is 1 pixel, and Qt draws a line that thin with a stroker that misplaces it by half a pixel. `Glyph::render` now draws larger and scales down
- [x] Translations didn't work. Nothing installed a `QTranslator`, and both `.ts` files were empty, since the `update_translations` target that fills them had never been run. `Translations` now installs them at launch, and the `.ts` files are filled
- [x] A window's current tab didn't have focus after restore. The tab pages were focused while the window was still hidden, which a widget can't take, so `BaseWindow` now focuses the active page on its first show
- [x] After restore, the first click on a tab didn't focus its widget. Focus was moved on `QTabBar::tabBarClicked`, which comes before the bar changes the current tab, so the tab switch then took it. `TabBar` now reports a press after the bar has handled it
- [x] A dropped tab's window wasn't activated, so its page didn't get the keyboard. The tree now raises and activates its window after a drop
- [x] The text editor's context menu opened to the left of the pointer, by the width of the line-number gutter and the margin. Qt gives a scroll area's menu position in its viewport's coordinates, and it was mapped from the editor's
- [x] The spelling language in `settings.json` was used as a file name without being checked, so a hand-edited `../x` named a dictionary outside the dictionaries folder. `SpellCheckers` now takes only a single name, and treats anything else as not installed
- [x] A path with a `..` segment passed `Vault::contains`, so a rename or move could take an entry out of the vault, and `Vault::openModel` opened a `../` or absolute path from a hand-edited `workspace.json`. Paths are now normalized into keys, and one that climbs out of the vault is refused (see "Identity" in [Architecture.md](Architecture.md))
- [x] Log lines and log file names were stamped in UTC while reading as local time. `Coco::Time::now` labeled the UTC count as local without adding the offset; the timestamps now come from `QDateTime` in local time (`Coco::Time::nowQString`)
- [x] The first Git view looked and behaved unlike the rest of Fernanda: square sections with rounded hover washes, a description field without the summary's rounded corners, Fusion's checkboxes against the list's edge, muted change marks, a still loading glyph, and a branch list in a square popup that reopened on a second click, kept its hover wash after closing, built visibly, and selected the wrong branch after a new one was made. The Git page replaces it: `Style` draws checkboxes and framed text boxes, the change marks are colored, the branch list is a real menu like the vault switcher's, and the sync glyph turns while it runs
- [x] The Git view took the window's place, so the window's actions were locked while it showed, the word counter stayed up, and opening a file from it could open a second tab of the file already in front, with a small jump on closing it. Git is now a page of the sidebar and diffs are tabs, so the window works as usual, and Open file only shows a file that's already the current tab
- [x] Diffs didn't show that a file ends without a line break. The diff says so under its last line
- [x] A new branch's name was judged only by Git, on Create. It's now fixed as it's typed, as GitHub Desktop fixes it (`GitRefName`), and Git still has the last word
- [x] Hover washes left on a widget that moved from under a still cursor were fixed in two places with two copies of the same code. Only the Common Vault drawer's header needs it now: the Git branch list, which had the other copy, is a real menu, and a menu needs none
- [x] A branch switch or a pull was refused, or not, by the last status read, which could be older than the text on screen: a change typed since was carried to the other branch. The status is now read again as the operation's first step
- [x] Diff tabs and the Git page didn't follow saves, only the window coming forward, so a diff split beside its file never updated as it was typed. Both are now read again when a file in the repository is saved, renamed, moved, or trashed in Fernanda while either shows
- [x] A folder holding its own repository, which Git lists as one entry, was listed with no name: its diff failed, committing it recorded a pointer to the other repository, and discarding it trashed that repository whole. It's now left out
- [x] Discarding a changed submodule sent its whole folder to the trash, edits and untracked files inside it included, and Git then left the folder empty. `GitStatus` now marks submodules, and a discard leaves them out
- [x] A file marked to be added (`git add -N`) was taken as modified, so discarding it asked Git to restore it from a commit that doesn't have it
- [x] The Git page's right-click menu read its file by row when an item was chosen, so a status arriving while it was open could open another file's diff
- [x] Typing while a pull, a switch, or a discard ran could be autosaved over the file Git had just rewritten, in the moment before the watcher noticed Git's write. A pulled change was then silently reverted, as an uncommitted change. Everything open is now saved again just before Git rewrites files, and autosave holds off for the repository's files until it's done
- [x] A pull was one `git pull`, stopped as a whole after two minutes, and a window closing stopped any `git` after three seconds, so either could stop Git partway through updating files, leaving them half updated and the index locked. A pull is now a fetch, the only part timed out, then a merge; a window closing waits up to thirty seconds for a step that rewrites files
- [x] An SSH key's passphrase was asked for on the terminal Fernanda was started from, so a sync hung unseen until its time ran out. On macOS and Linux, `git` now runs with no terminal and fails at once
- [x] The Git page's file names were cut short as soon as the sidebar narrowed, since the folder's label took up to half of each row first. The name now has first claim, and the folder takes what's left, shortened from its start, or is left out
- [x] The Git page's rows had a wide gap between each checkbox and its name. A checked list row's text now starts as far from its box as a `QCheckBox`'s label does, so the rows line up under the check-all box, box under box and text under text
- [x] The Git page's row checkboxes followed the list's focus, not the window's: grey whenever anything else in the window had focus, and, before that, in the accent in an inactive window. The style now asks the checkbox's window whether it's active, so every checkbox dimmed only with its window. (Accents no longer dim at all)
- [x] A trust that failed, or that Git still refused after the config took it, left the Trust repository button disabled, so it couldn't be tried again. It works again after either
- [x] The Git page's branch and sync buttons kept, or lacked, a hover wash after the sync button's counts changed its width under a still pointer, or after being disabled while the pointer passed. `HoverSync` now hands the window a mouse move at the pointer whenever either moves, resizes, or is enabled; the Common Vault drawer's header uses the same, in place of its own copy
- [x] A repository Git refuses to trust (owned by another user, as on an exFAT drive) showed no Git page, as if there were no repository. It now shows GitHub Desktop's notice and Trust repository button
- [x] A pull was refused while any tracked file had uncommitted changes, even when the incoming commits touched none of them. Git already stops a pull that would change a file with changes, before changing anything, so the pull now goes ahead and keeps the changes, as GitHub Desktop's does
- [x] The discard question was wrong for a renamed file and a deleted one, and a refused pull always blamed branches that had both moved on
- [x] A switch refused by its changes check still ran. The check's status announced itself, and the branch button (or a diff tab) asked Git for something on hearing it; that ask started the next command in the queue, the switch, before the check had refused it. Where the changed files were the same on both branches, Git carried the changes across, and on a branch without the vault's `.fernanda/.gitignore` the switch took that file away. A command's answer is now handled whole before the next command starts
- [x] A switch or a new branch that couldn't be asked for (no repository, Git busy, no name) returned silently, leaving the New Branch dialog waiting for an answer
- [x] A discarded file restored from the system trash came back to a temporary folder in Fernanda's data folder, not to the vault: what went to the trash was a copy, and the trash records where an item was trashed from. The file itself now goes to the trash from the vault, and the store's hold keeps its tabs open until Git has restored it
- [x] A discard decided what to do with each file from the status the page showed when its question opened. A file changed since from a terminal (removed from the repository, or conflicted by a merge) made Git's one restore fail after every file was already in the trash, leaving them all missing from the vault, and the message said the changes weren't discarded. The status is now read as the discard's first step, and a failure after the trashing says what it left and how to finish
- [x] A window closing between a discard's two Git steps left the files it was to restore missing from the vault. The restore now runs first
- [x] A damaged or locked settings file was read as an empty one and then written over: `fernanda.json` at launch, losing the list of vaults; `workspace.json` at the next save; and a vault's `settings.json` and `appearance.json` at the next settings change. A vault set to keep more than 20 snapshots would also have had the rest deleted by the next one. See "Files that can't be read" in [Architecture.md](Architecture.md)
- [ ] Settings Fernanda doesn't know are dropped from a vault's `settings.json` and `appearance.json` at the next settings change, since only the ones it knows are written. An older version sharing a vault with a newer one loses the newer one's settings this way
- [ ] A vault reads `.fernanda/settings.json` and `appearance.json` only when it opens. When they change on disk (a Git discard, pull, or switch, a sync from another computer, a hand edit), the open vault keeps its old settings, and the next settings change writes them all back over the new ones. Check what Obsidian does when `.obsidian` changes outside it. `dictionary.txt` is read again before a word is added, but a word removed outside Fernanda counts as spelled right until the vault opens again
- [ ] Starting Fernanda while it's open hands its arguments to the running copy and exits, but the running copy does nothing with them (`App::onRelaunch` is a stub), so no window comes forward
- [ ] Unverified in the Microsoft Store version: the Editor page's Open folder button for the dictionaries folder, which is in app data. A packaged app's app data is redirected into the package's own storage, so the folder the button names may not be where File Explorer looks, and may be empty or missing there. Rescue copies are in Documents, which isn't redirected, for this reason among others

## Rough edges

- [ ] The downloaded and Microsoft Store versions share one single-instance key (`Coco::StartCop`, keyed by the app's name), so they can't run at the same time: whichever starts second hands off to the first and exits. Worth knowing when testing the two side by side

- [ ] Dragging **Markup opacity** restyles every open styled file on each tick of the slider: Qt parses every line again and lays it out again, though only a color changed. About 11 ms per 2,400 lines per view in an optimized build. Smooth in release with Big Fish open, choppy in a debug build. If it's choppy in release, `TextEditor` can restyle the lines in view on each tick and the whole document once the slider has been still for about 150 ms. Keep that to changes of color alone (the opacity, the accent, the palette): deferring a re-parse would leave link lookups, spelling, and the panels reading the old parse of lines off screen, and a font change needs the whole layout redone anyway
- [ ] The Git page's discard questions (one file's, and Discard all changes') are plain `QMessageBox`es, the first worded as the file tree's Delete prompt is, and may still look too square for their text. If so, the fix belongs to every message box (the style, or a dialog of Fernanda's own), not to this one alone
- [ ] All logged paths, decide if we want to use pretty string or not, and also if we want them quoted or not (and if we want a method for Path to add quotes or something instead of adjusting all fmt strings)
- [ ] Same for error report strings from outside Fernanda, like GitRepository's "result.error" usage, which should probably be quoted
- [ ] A vault's `.fernanda/settings.json`, `appearance.json`, `dictionary.txt`, and `order.json` are meant to be committed, so a setting changed, a word added, or a folder rearranged makes a tracked change, which stops a branch switch or a pull until it's committed or discarded
- [ ] A new, empty file made from the file tree isn't written by the store, so the Git page lists it only once the window next comes forward
- [ ] `Style` draws every framed `QPlainTextEdit` as a field, which takes in the log window and the licenses dialog's text: rounded, inset, with an accent border when focused. Check they look right
- [ ] Decide if all Lucide icons should be in constants file or only things accessed from multiple places (the latter being what I lean toward right now, as those *Constants files are for non-settings tweakable values (shared or unshared) or shared constants generally)
- [ ] The licenses dialog's Qt entry links to Qt's list of the libraries Qt itself bundles (PDFium in Qt PDF, among others) rather than showing their notices. Shipping their texts would mean collecting them from the Qt build in use
- [ ] Tabs can be dragged past the left or right end of the tab bar without starting a drag; may want to clamp them
- [ ] No auto-scroll while dragging a tab in an overflowing bar (close to impossible with Qt)
- [ ] Under the "C" locale (a Linux session with no locale set), the file tree doesn't read a number in a name as a number: "chapter 10" sorts before "chapter 2"
- [x] A vault whose root path was not plain (a trailing separator, a `.` or `..` segment) contained nothing by `Vault::contains`, so every create, rename, move, and delete in it was refused. Roots and every path under them are now normalized into keys
- [ ] The known-vaults list can show one folder twice: a vault once opened by a symlinked path, and the same folder by its resolved path, which is what `App` records now. Records are matched by `PathKey`, which doesn't follow symlinks
- [x] A buffer left with unsaved text when its last view closed (its save failed, or Git held its file) was shown by no tab, so nothing said it was unsaved, and if it never saved, its text went when Fernanda quit. A failed save there now makes a rescue copy, with a message, and quit copies whatever is still unsaved (see "Rescue copies" in [Features.md](Features.md)). A buffer Git holds is still shown by no tab until the hold's release takes in Git's version
- [x] A rescue copy made after its vault's window closed (the window closed within a moment of its files going) lost its folders: every copy went by its bare name, so two files of one name became `notes.md` and `notes 1.md`, with nothing saying which was which. Such a copy now goes at its full path
- [x] The store skipped copying text it had copied before even when that copy was gone, so text whose copy the user deleted, and that still couldn't be saved at quit, was lost without a word. The skip now holds only while the copy is still there
- [x] Unsaved typing replaced by an outside change (another editor, a sync, Git) was kept only in undo history, gone at quit or when the closed buffer was freed. It's now copied first
- [x] When unsaved typing replaced by an outside change couldn't be copied, the rescue message listed the file as one Fernanda couldn't save, whose changes may be lost, though nothing had failed to save and Undo still had them. Files that couldn't be copied are now listed by why, and these get a paragraph of their own that says Undo still brings the changes back
- [ ] A rescue copy at a full path (see above) can pass Windows' 260-character path limit when the file's own path is long, since the original path is spelled out under the rescue folder. Fernanda doesn't declare long-path support. The copy's failure is reported, but a file whose buffer is being discarded loses its unsaved text with it. Unverified how Qt behaves past the limit
- [x] Rescue copies were written to `Documents/Fernanda/Rescue Copies` even if that folder was inside an open vault (one opened on `Documents/Fernanda` itself), where they appeared in its file tree as the vault's own files. The folder is now `.rescue-copies`, which the tree doesn't list
- [x] A buffer like the one above, once saved, stayed in memory until quit rather than being freed in its turn. The store now closes it as its last view's close would have, when its modified flag clears
- [x] In a split, stepping back or forward in a tab made another pane the active one: replacing a page removed the focused page before showing the new one, and focus went along the focus chain into the other pane. The new page is now shown first
- [x] A pane's header could draw its path a few pixels past its width, cutting off the end of the file's name: a folder held at its minimum width lowered what the folders after it had to share, but those already judged against the higher share kept their full width. Minimums are now settled first
- [x] Reopening the diff already in the active tab replaced it with a new one, adding a step to the tab's history that went nowhere. It's now only focused, as a file is
- [ ] A discard sends its files to the trash one at a time, on the main thread, so Discard all changes over many files can freeze the window for a while. It slows GitHub Desktop too (desktop/desktop#10445). Measure on Windows with a few hundred files before moving it off the main thread
- [ ] A renamed file whose new path goes to the trash and whose old path the trash then refuses (recreated, and open in another program) is named as left as it was, though its new path is in the trash
- [ ] Discarding a symlink whose target is missing doesn't send it to the trash: `Coco::Path::exists` follows the link, so it reads as nothing there, and Git then resets it, losing the old target. A fix needs a `Coco::Path::isSymLink`
- [ ] Discarding new files leaves the folders they emptied, which the file tree still shows. Check what GitHub Desktop does
- [ ] Two windows over one repository each run their own Git operations. A switch in one can read the status in the moment a discard in the other has files in the trash, and be refused for changes that are about to go
- [ ] A tab closed with unsaved typing in the moment a discard has its file in the trash leaves the buffer in the store, shown by no window, until quit: the close's save finds the file gone and keeps the buffer, and the hold's release then takes in Git's restored text rather than closing it
- [ ] In a release build, `PrimeDocument` notices a view document out of step with the prime only when their lengths differ. An edit applied at the wrong position keeps the lengths equal and goes unnoticed until they diverge. A full comparison when a save reads the text would catch it before it reaches disk
- [ ] When `PrimeDocument` resets a view that was out of step, that view's cursor goes to the start of the file
- [ ] A pane whose files were all deleted between sessions is restored as an empty pane inside a split, where in use a pane closes with its last tab. `TabPaneTree::restore` builds the saved shape and prunes nothing. A split left with one child (by this, or by a hand-edited `workspace.json`) is kept the same way
- [ ] On Windows, deleting a folder that a tree has listed, from outside Fernanda, logs Qt's "FindNextChangeNotification failed ... (Access is denied.)" once per watched folder. Harmless: the rows still go
- [ ] When `Vault::addToDictionary` can't write `dictionary.txt`, the failure is only logged: the word is accepted until the vault closes and is gone the next time it opens, with nothing shown
- [ ] A bundled dictionary is copied to the dictionaries folder once and never replaced, so a newer one in a later release doesn't reach an existing install
- [x] If a file reloaded from disk while the editor's context menu was open, a suggestion chosen afterward was inserted wherever the word's cursor ended up, not over the word. It's now inserted only if the cursor still holds the word. A reload replaces the whole text, so any reload cancels the suggestion
- [x] A file deleted outside Fernanda while the right-click menu of its tab, its text, or a link in a PDF was open took its view away under the menu's event loop, which then returned into freed memory. The tab menu also acted on a tab's index, so if an earlier tab went, Close and Pin took the wrong one. These menus no longer run an event loop, and act on the page itself (see "Dialogs and event loops" in [Architecture.md](Architecture.md))
- [x] Scrolling a settings page with the pointer over a drop-down list or a slider changed the setting. The wheel is now left to the page (`SettingsPage::addRow`)
- [x] A theme file with a mistake in it kept the colors it last had until Fernanda closed, and lost them at the next launch. It's now shown as System at once, in PDFs too, and listed as not available
- [ ] Menus and drop-down lists are drawn rounded in a see-through window, which needs a compositor on Linux. Without one, the corners may show dark. `Style` could draw them square there instead. Under X11 with no compositor, a window drawn this way showed as a solid black box over Manage Vaults at first launch, where the beta warning opens
- [x] A web address was spellchecked piece by piece in plain text, in Fountain, and in Markdown with styling off. One that starts with `http://`, `https://`, or `www.` is now skipped in every file (`WebAddress`), whatever comes before it but a letter or a digit, so one in quotation marks or brackets is too. Styled Markdown keeps GitHub's narrower rule for what it colors as a link
- [ ] A web address without a prefix (`github.com`) or a file path is spellchecked piece by piece, so "github" and "com" are marked
- [x] The beta warning opened off center over a maximized window, since at launch Qt still reports the window's size from before it was maximized. With only Manage Vaults open, it blocked nothing. It and the launch message about rescue copies now belong to no window: centered on the screen, in the system's colors, and blocking every window until closed
- [x] A theme file with a mistake in it at launch was never reported: `App` made its `Themes` before logging started. It now loads them after (`Themes::load`)
- [x] The right-click menu over the text in Licenses was in the text's monospaced font, and Qt's own rather than Fernanda's. Licenses, the log, and the diff now share one (`ReadOnlyTextMenu`)
- [ ] Unverified: text in decomposed Unicode form (a letter followed by a separate combining accent) is probably marked as misspelled against a dictionary that stores the single-character form. If so, normalize a word before it is checked
- [x] A Word document's parts were found by their exact letter case, though the Open Packaging Conventions compare part names without it, so a zip holding `word/Document.xml` where the relationships name `word/document.xml` failed as not a Word document. `Zip::readEntry` now takes how to match, and the Word reader ignores case
- [x] The Word reader (`Docx.h`) recursed for each level of XML nesting with no limit, so a crafted document with tens of thousands of nested elements overflowed the stack (confirmed under AddressSanitizer). Past 256 levels the document is now refused as damaged
- [x] A table row deleted as a tracked change still came in from a Word document, though accepting the change removes it. The row is now skipped
- [x] A Word paragraph whose mark was hidden (Word's style separator, which runs a heading into the text after it) came in as its own line. It now joins the next, as a deleted mark does
- [x] A field nested in another field's instruction (a merge field inside an IF) came in as text beside the outer field's result. Everything in an instruction is now skipped, nested fields included
- [x] A Word note referenced inside a text box was numbered by its place in the document, so it came before the paragraph's own notes though its text box's lines come after the paragraph. Notes are now numbered in the order the imported text shows them
- [x] A copy made by Import kept its source's permissions, and on Windows its read-only attribute, so a copy of a read-only file couldn't be saved once edited. `Vault::copyFile` now makes the copy writable
- [x] Import's file dialog opened beside the executable, since it was given no folder. It now starts where files were last imported from, or in Documents. Create new vault and Open folder as vault did the same when their last-used folder was gone, and now fall back to `Documents/Fernanda`
- [x] A Word paragraph whose mark was a deleted tracked change came in as its own line: a paragraph deleted whole left an empty line, and two joined by deleting the break between them stayed apart. It now joins the next paragraph, as accepting the change does
- [x] Ruby in a Word document came in with its reading run into its base. It's now written in Aozora Bunko's notation
- [x] Importing a file that was open with typing not yet autosaved copied the older text on disk. `Vault::copyFile` now saves the file first, and refuses the copy if that save fails
- [x] A Word field hidden only in part lost track of where it ended: a hidden run was skipped whole, field marks included, so a field whose separate and end marks were hidden stayed open in its instruction and the rest of the document came in empty, and a hidden begin inside another field's instruction showed part of that instruction. A hidden run's field marks are now still read, and only its text is left out
- [x] Settings sliders whose ranges differed in digits (1 to 60 and 1 to 120) were different lengths, since each readout was as wide as its own largest number. Every readout now makes room for three digits (`DISPLAY_SLIDER_READOUT_DIGITS`)

## Before release

- [x] Make the Store listing's box art and take its screenshots ([MicrosoftStoreListing.md](../../microsoft-store/MicrosoftStoreListing.md))
- [x] `LogView` opens on every launch, for testing. Put it behind its command-line flag
- [x] `CHANGELOG.md` has only a placeholder release entry. Write the real notes before tagging
- [ ] Test the OS logout save path (`App::onCommitDataRequest_`)
- [ ] Add the Git page to `CHANGELOG.md`
- [ ] The Git hand pass, below, on Windows and macOS. Use a scratch repository on GitHub, so pushes and pulls are real, and a vault inside it with a few files
- [x] Need the remaining Edit menu and text editor context menu options (cut, copy, paste, select all, delete)
- [x] A warning at launch while Fernanda is in beta (`BetaAlert`), as Hearth had, which can be muted until the next version
- [x] A licenses dialog crediting what Fernanda bundles: Qt, Hunspell, the dictionaries, the fonts, and Lucide

### The Git hand pass

Run it once on each platform: on Windows signing in through Git Credential Manager over HTTPS, on macOS however Git is set up there. Each item is what should happen.

**Setup**

- [ ] A machine without Git: no Git page, no Files and Git buttons, and View → Git disabled
- [ ] An SSH remote with an agent running: fetch, pull, and push work
- [ ] An SSH remote whose key has a passphrase, with no agent, Fernanda started from a terminal (macOS): a sync fails at once with SSH's error rather than hanging
- [ ] Show Git off in Settings: the buttons go, and Git isn't run for the vault. On again: they come back

**Changes and diffs**

- [ ] A new, a modified, a deleted, and a renamed (`git mv`) file each show the right mark and folder
- [ ] Each one's diff is right, with changed words marked, and a file without a final line break says so
- [ ] A diff split beside its file updates as you type, keeping its place
- [ ] Saving, renaming, moving, and trashing from the file tree update the list while the Git page shows
- [ ] A folder holding its own repository (`git init` inside the vault) isn't listed
- [ ] A submodule with an edit inside it is listed as modified
- [ ] Open file, Open in new tab, Open to the right, and Open in new window each land where expected

**Commits**

- [ ] Only checked files are committed; an unchecked one stays unchecked across new statuses
- [ ] A file staged from a terminal and left unchecked stays staged and out of the commit
- [ ] The summary is required, the description is optional, and Ctrl+Enter commits from anywhere in the box
- [ ] A commit hook that fails shows its words, and nothing is committed

**Discarding**

- [ ] Discard a modified, a new, a renamed, and a deleted file. Each question says what will happen, and it does
- [ ] Each discarded file restored from the system trash goes back into the vault, and its changes with it
- [ ] With the discarded file open in a tab, Ctrl+Z there brings the changes back
- [ ] Discard all changes with ten files or fewer, and with more: the question names them, or gives their count, and every file is discarded
- [ ] Discard all changes with a conflicted file listed: it's left as it is, and the question says so
- [ ] Discard all changes with a changed submodule listed: it's left as it is, and the question says so. Its own right-click menu has no Discard changes…, and with only a submodule listed, Discard all changes is disabled
- [ ] Delete a tracked file and make a folder of the same name with a file in it, then discard the deleted file: it comes back, and the folder is in the trash with its file
- [ ] Discard all changes in a vault inside a larger repository: the question says how many files are outside the vault
- [ ] Leave a discard question up, commit one of its files from a terminal, then confirm: the rest are discarded, with no failure
- [ ] With `.git/index.lock` made by hand, discard a modified file: the message says Git stopped partway and the file is listed as deleted. Remove the lock and discard it again: it comes back, and the trash keeps the changes

**Branches**

- [ ] New branch, with a name that needs fixing (spaces, a colon): the note shows the fixed name, and the branch is made and switched to with the changes along
- [ ] Switch with no changes; switch with a tracked change, which is refused
- [ ] Type in a file and switch at once to a branch where that file differs: refused, and the text kept
- [ ] Switch to a remote branch: a local branch tracking it is made
- [ ] Create pull request opens GitHub's page for this branch, and isn't offered on the default branch

**Syncing**

- [ ] Publish a new branch, then push a commit
- [ ] Commit on GitHub, then fetch: the counts and the tooltip's "Last fetched" follow
- [ ] Pull with a change in another file: the commit comes in, and the change stays
- [ ] Pull with a change in the file the commit changes: refused, naming the file, with the text kept
- [ ] Click Pull and type at once in the file the commit changes: refused before it rewrites the file, with the text kept
- [ ] Commit on both GitHub and here, then pull: refused with the merging message
- [ ] Close the window during a push or a pull: it closes, and the repository works next time (no `index.lock` left)

**Elsewhere**

- [ ] A vault inside a repository that holds other vaults: every change is listed, and Open file is offered only for this window's files
- [ ] A repository on a USB drive formatted exFAT (or owned by another user): the trust notice shows, and Trust repository brings up the changes
- [ ] Two windows over one repository: committing in one shows in the other when it comes forward
- [ ] Light and dark mode, an inactive window, and 125% and 150% scaling: marks, checkboxes, and washes look right

## Code

- [x] `DocxTest.cpp` was never registered in `tests/CMakeLists.txt`, so neither CI nor CTest built or ran it. It's registered now
- [x] `Zip::write` let a name start with a drive letter (`C:x`), which an unpack on Windows would read as a path on that drive, and let two entries share a name. `Zip::isEntryName` refuses the first, and the write refuses the second
- [x] `GitRepository`'s class comment had lines broken short. Rewrapped
- [x] Cleanup from the Git review: the six operation-step kinds in `GitRepository` are one, the toggle action is `repository.togglePage`, unused `using` lines are gone, the Git constants sit under their comments, and paths aren't written to a `git` that failed to start
- [x] Remove the unused `GitBranchPlus` and `GitPullRequestArrow` icons from `Lucide.qrc` and `resources/lucide/`
- [ ] The Git page's branch and sync buttons are `VAULT_SWITCHER_HEIGHT` tall. A shared name for a menu button's height would say what it is
- [ ] Verify the `PrimeDocument` header, and rename it
- [ ] Rename `BaseWindow`'s protected members that have a trailing underscore
- [ ] Bring `MenuBuilder` over from Hearth (maybe into Coco)?
- [x] Decide on `private slots:`. It isn't used consistently, and using it properly would break up sections that are organized by purpose. Either remove the keyword everywhere or sort slots into it everywhere
- [ ] `SettingsEditorPage` has its own `hangOn_`, which does what `SettingsPage::enableWith` does, one row at a time. Use `enableWith`
- [ ] `GitPage::onDiscarded_` passes `leftOut.size()` to `tr` as it is, where `confirmDiscardAll_` casts its count with `int()`. Make them match
- [ ] `AbstractFileModel` has `notifyX()` functions that only emit a signal. Could they just be signals (perhaps named `notify...`)?
- [ ] Decide whether static helpers go before other functions, per access level
- [ ] A shared `TabPage` base for tab pages, holding title and pin state as typed members in place of the window title and a dynamic property. It would trade the leaf's property reads for a cast. Worth doing once a third such value appears
- [x] Run the tests on every push, for Fernanda and for Coco's smoke test. `release.yml` runs only on a version tag, and now builds the tests too: pass `-DAPP_BUILD_TESTS=OFF` there
- [ ] `AbstractFileView` has `setSpellChecker` and `setAcceptedWords`, which only `TextFileView` implements, and `VaultWindow::makeView_` already holds the `TextFileView` when it makes one. Wiring spelling there would take both off the base, and `hunspell.hxx` out of every view's includes
- [ ] Two tests decide whether a palette is dark: `Style` reads the window color, `TextEditor` the page color. Settle one rule with themes, which need it too. `views/` can't include `ui/Style.h`, so a shared one needs a home both can reach
- [ ] CI has no Windows job. Qt 6.11 installs on Windows only through the official installer, which needs a Qt account (see `release.yml`). Add the job once the open-source installer handles it
- [x] miniz converts each entry's time with `localtime` on macOS and Linux, which isn't safe from two threads at once, and two vaults' snapshots can run together (the Common Vault's and a project vault's first, 30 seconds after launch). ThreadSanitizer showed the race, and about one entry in 50,000 took another vault's file time under constant load. `Zip` now adds entries one at a time across archives. Windows uses `localtime_s`

## fountain.h

The C Fountain parser in `fairybow/fountain.h`, for the preview and printing in [Future.md](Future.md). Fernanda's styling doesn't use it. Each bug below was found by running the parser on a small input. 300,000 random inputs under AddressSanitizer and UndefinedBehaviorSanitizer found no memory errors.

- [ ] An action line ending in `*/` is taken for a boneyard's close, and dropped, with no boneyard open
- [ ] Text before `*/` on a boneyard's closing line is dropped: its end is worked out and never used
- [ ] A script that opens with `FADE IN:` loses that line. Any `word:` line starts a title page, and a key with no value prints nothing
- [ ] An unindented line in the title page that isn't `key: value` vanishes: the first pass accepts it and the second skips it
- [ ] Lines in a boneyard that start with `~`, `!`, or `@` come out as lyrics, action, and characters: those checks run before the one for being inside a boneyard
- [ ] `BOB (cont'd)` isn't a character: the whole line is checked for lowercase before the `(cont'd)` exception is reached, so the exception is dead code. Lowercase extensions such as `HANS (on the radio)` fail too, though Fountain 1.1 allows them
- [ ] A line of digits (`1984`) followed by text is a character. A name needs at least one letter
- [ ] `^` on a forced character (`@Hans ^`) makes no dual dialogue: the forced branch skips the check and flushes the group before it
- [ ] Scene headings and transitions don't need a blank line after them, as the spec says they do (a TODO in the code)
- [ ] Overlapping emphasis (`*a **b* c**`) is reported as crossed spans, so the HTML renderer writes crossed tags
- [ ] No backslash escapes: `\*not italic\*` comes out italic, backslashes kept
- [ ] `[[notes]]` across lines aren't found
- [ ] Multi-line action comes out as one block per line, though a comment says it's joined
- [ ] Dead code that `-Wall` reports: `fn_char_presence_`, `fn_valid_content_`, and the `invalid` variable in `fn_scan_marker_`
- [ ] A comment mentions "the C++ parser"; the README says it's translated from the Objective-C one
- [ ] Use the `.clang-format` Fernanda and Coco share
- [ ] Remove the `old/` folder
- [ ] A `tests/` folder whose tests assert results and can fail. `test_fountain.c` prints a parse and checks nothing

## Untested

What the tests in `Fernanda/tests/` don't reach.

- [ ] Stepping back and forward in a tab: `VaultWindow` building pages from a tab's history and passing it on, and `BaseWindow`'s filter for the mouse's back and forward buttons. The history's own rules are tested (`TabHistoryTest`), and the stepping was checked by hand
- [ ] The tab title bar (`TabHeader`): its arrows' states, and the path it draws. How the path's parts share the width is tested (`BreadcrumbFitTest`), as is where its setting is kept (`VaultConfigTest`), and the header was checked by hand
- [ ] `FocusTimer`'s ticker and signals, and the sidebar's focus timer button. The rules the timer runs are tested (`FocusCycleTest`)
- [ ] `Updater`'s request to GitHub and its handling of the reply. The decision it makes from the reply is tested (`UpdateCheckTest`)
- [ ] The installer's update-check choice: the Windows installer writing and removing `install.ini`, and `AppConfig` reading it as the default. A test would have to put a file beside its own executable, in the build folder
- [ ] A failed write: the buffer stays modified, and `BufferStore::flush` names the file. There is no portable way to make a write fail on demand. For the same reason, neither is a rescue copy made when a last view's save fails, a window closed with copies, or a rescue copy that can't be written. The copies themselves (where they go, at a full path too, what they hold, copying once, copying again when a copy is gone or after a save) are tested (`BufferStoreTest`), as are copies made when a file with unsaved text is deleted or changed outside (`BufferStoreTimedTest`). The failure paths were checked by hand on Linux, on a full and an unmounted disk
- [ ] The message about settings files that can't be read (`SettingsNotice`), and `WorkspaceFile` not saving over a locked `workspace.json`. Reading, moving a damaged file, and what isn't saved are tested (`JsonIoTest`, `AppConfigTest`, `VaultConfigTest`), and the messages were checked by hand
- [ ] `App`'s rescue messages: gathering the store's copies into one message, holding them while quitting, recording them at quit and logout, and the message at the next launch. What `fernanda.json` keeps for it is tested (`AppConfigTest`). Checked by hand
- [ ] `PdfPageView`: its layout, rendering, links, holding its place on a zoom or a resize, and keeping its place on a reload. The recoloring is tested (`PdfRecolorTest`), as are where its setting is kept (`VaultConfigTest`) and its teardown in a light and a dark palette (`ViewTeardownTest`), and the view was checked by hand
- [ ] The autosave debounce starting again on each edit. Proving it needs timing tight enough to fail on a slow machine
- [ ] A successful `Vault::moveToTrash`. It would put a file in the real system trash on every run. The store's part after the trash (`BufferStore::applyRemoval`) is tested
- [ ] A name listed in `order.json` in another letter case than its file's, as the file tree shows it. Where case is ignored, that's Windows and macOS. `FolderOrdersTest` covers the rule itself on each platform
- [ ] A folder order that can't be saved because the file is locked by another program, and the message the sidebar shows (`Sidebar::warnOrderNotSaved_`). Tested with stand-ins: the order being undone, with a file in the place of `.fernanda`, and the orders staying while the file can't be opened, with a folder in its place. The message was checked by hand with a damaged file
- [ ] That releasing another vault's tree watches lets a folder operation through on Windows. Linux and macOS watchers don't lock folders, so the tests can show the watches are given back after a failure, not that the release unblocks anything
- [ ] Which vault a window takes a file to be in (`VaultWindow::vaultOf_`): the guest mark, the workspace labels, Go to File listing a file once, and a window closing or re-marking a tab when another vault's window moves its file
- [ ] `App` following vaults whose folders were moved or renamed in-app (`App::followVaults_`, `App::renameVaultFolder_`), and closing one whose folder was trashed; setting and unsetting the Common Vault; and each window's response to a moved vault or a new Common Vault (`VaultWindow::setCommonVault`). The store's announcement, `Vault::moveRoot`, `RecentFiles::rebase`, and `AppConfig`'s records are tested
- [ ] The letter-case cases (an inner vault's root spelled in another case, and a rename by case alone above an inner vault) run only where case is ignored: on Windows and macOS
- [ ] A file that starts with two byte-order marks. On Qt 6.4 one is dropped on load, which the comment on the mark in `TextFileModel.h` says can't happen. Check it on the Qt in use
- [ ] Discarding a file that's on disk, which sends it to the real system trash, as `Vault::moveToTrash` would, and a file the trash refuses. `GitRepositoryTest` discards only files with nothing on disk to send there (deleted ones, and new or renamed ones whose files are gone), which covers the status read, what's done for each kind of change, and what a failure reports. The hold that keeps a trashed file's tabs open is tested (`BufferStoreTimedTest`)
- [ ] The Git page and diff tabs reading again after a save (`VaultWindow::onRepositoryChanged_`)
- [ ] The two-minute limit on a fetch or push (`GIT_NETWORK_TIMEOUT_MS`), and the waits when a window closes with `git` running (`GIT_EXIT_WAIT_MS`, `GIT_REWRITE_EXIT_WAIT_MS`). A test would need a remote that never answers
- [ ] Trusting a repository from the Git page. Git refuses only a folder owned by another user, which a test can't make without administrator rights. Reading Git's message is tested (`GitSafeDirectoryTest`)
- [ ] `git` running without a terminal (`setsid`), so an SSH key's passphrase fails at once. The tests sync over a local path, without SSH
- [ ] Signing in to a real remote, through a credential manager, and failing cleanly where Git would ask in a terminal. The tests sync with a bare repository in a temporary folder
- [ ] `WorkspaceFile`, and everything in `views/` and `ui/`, apart from `TextSearch`, the Markdown styling and links (`MarkdownSyntaxTest`, `TextHighlighterTest`, `MarkdownLinksTest`), Fountain's parsing and styling (`FountainSyntaxTest`, `TextHighlighterTest`), which words the editor checks, its line highlight, and its Ctrl+wheel (`TextEditorTest`), whether a text view styles its file and in which font (`TextFileViewTest`), how a PDF takes the editor's theme (`PdfFileViewTest`), the wheel over a settings page (`SettingsPageTest`), how choosing one theme chooses the other (`SettingsAppearancePageTest`), what a drag in the file tree would do at each point (`VaultTreeViewTest`), and each view closing cleanly (`ViewTeardownTest`). The find bar and the way `TextFileView` drives a search are among them, as are the misspelling underlines and the spelling items in the editor's context menu. Considered for `TabPaneTree`'s save and restore and left out: a mistake there costs a layout, not text, and shows on the next launch
- [ ] Re-running the release's `msix` job alone, from the same run's deployment
- [ ] What Windows closing the Store version for an update keeps: whether that close goes through Quit, so the open windows and their layout are saved, or ends the process. Can be tried by registering a package layout with a higher version over the running app with `Add-AppxPackage -Register <manifest> -ForceApplicationShutdown`, then checking the log for the quit and the next launch for the layout
- [ ] `Msix::runsFromPackage()` and the Store version's General page, which only a packaged run reaches. Checked by hand in a registered package
- [ ] Signing in to a remote through Git Credential Manager from the Microsoft Store version: the Git hand pass's sync, in the packaged app
- [ ] The macOS build's minimum version. Left to Qt, whose default for 6.11 is macOS 13: `otool -l Fernanda.app/Contents/MacOS/Fernanda | grep -A4 LC_BUILD_VERSION` should show `minos 13.0`. Needs a Mac
- [ ] On Windows, a save, or a rename or move of a folder, while a snapshot or backup reads a file in it. Qt opens a file for reading without letting it be replaced, so the save should fail and be retried, and the rename refused. Reasoned from Qt's code, not seen. The unchanged check now reads every file too, so this can happen even when nothing is written
- [ ] `Zip`'s entry mutex. Times aren't part of what `Zip` lists, so no test can see the race it closes. Checked with ThreadSanitizer on Linux
- [ ] A vault on a drive's root: its name from the drive's label or letter, and Rename disabled for it in Manage Vaults. Choosing the name is tested (`VaultNameTest`); a drive's root can't be made in a test
- [ ] Snapshot scheduling past the first: the interval after a try, a lowered interval, and a clock set back. The timed tests cover the first snapshot, the switch, and a backup waiting for a snapshot
- [ ] The link hand on Wayland. Without a mouse event to go by (Ctrl pressed with the mouse still, a view shown, focus back), the editor asks where the pointer is on screen and which widget is there (`QCursor::pos`, `QApplication::widgetAt`), which Wayland doesn't tell an app reliably. At worst the hand shows a mouse move late
- [ ] `TitleBars`, which calls Windows itself, and the themes on screen: checked by hand. The palettes and the theme files are tested (`ThemePalettesTest`, `ThemesTest`, `AccentTest`)

## Audits

Passes over the whole codebase against [CodeStyle.md](CodeStyle.md).

(These are standing.)

- Signals passed up parent chains
- Signals that only ever drive one slot in the same class
- Connections whose context isn't the object the slot reads (a lambda reading a child, connected with `this`)
- Helpers owned by something other than the object they're bound to (a syntax highlighter owned by its editor rather than its document)
- Consistent terms: what is a pane, a leaf, a view, a page
- Naming and casing of types, functions, and members, including trailing underscores on private members
- Parent parameters not named for their parent type/object
- Widgets that start without a parent and are inserted into one later: name the parameter to say so
- Constructor work outside `setup_`
- `const`, `[[nodiscard]]`, `[[maybe_unused]]`
- `QDir` where a `Coco::Path` function would do
- Paths held or passed as `QString`
- Unneeded `Coco::Path(...)` conversions
- Includes not using the full path from `src/`
- Blank lines inside namespace braces
- Public functions nothing outside the class calls
- Order of sections within classes
- C-style and function-style casts
- Ctors that could take 1 argument but aren't marked explicit (where applicable)
- Ctors with unnecessary default args (in the Qt style, `parent = nullptr`, but where a parent is always being supplied, so defaulting isn't needed)
- Helper classes used in one header that could move to its `Internal` namespace (`ZoomButton` in `ZoomControl.h`, for example)
- `TODO` comments in the source
- Things that could move into Coco
- Things that could be replaced with a call to Coco
- Wordy comments
