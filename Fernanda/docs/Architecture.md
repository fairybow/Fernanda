# Architecture

How Fernanda is put together, and why. For what it does, see [Features.md](Features.md); for what it doesn't do yet, [Future.md](Future.md); for code conventions, [CodeStyle.md](CodeStyle.md).

This document covers what spans several files: who owns what, what is guaranteed, and the reasoning that no single header can hold. Each class's own header comment covers the rest.

> [!NOTE]
> Fernanda is developed with AI assistance. I decide what Fernanda does and how it's designed, and I review and test every change before it goes in. [TODO.md](TODO.md) tracks known bugs and what the tests don't yet cover.
>
> Every push that changes more than documentation builds Fernanda and runs its [test suite](../tests) on Linux and macOS, with the Linux build using AddressSanitizer and UndefinedBehaviorSanitizer. I run the tests on Windows before pushing.
>
> If you find a problem, in the app, the code, or their documentation, please [open an issue](https://github.com/fairybow/Fernanda/issues).

## Principles

Two rules decide most questions, in this order:

1. **Sane.** Conventional C++ and Qt. Code should be predictable to anyone who knows the language and the framework.
2. **Simple.** Nothing more complex than the problem requires. No abstraction, indirection, or generality without a concrete consumer.

When the two conflict, sane wins.

Four structural commitments follow from them:

- **No off-disk buffers.** Every open document is a file that exists on disk. This is what makes unconditional autosave possible, and it removes save prompts, modified markers, and untitled-document naming.
- **No singletons and no service locator.** "Only one exists" and "reachable from anywhere" are different properties. Each object is owned by whatever owns the data it describes, and is handed to whoever needs it.
- **No signal relays.** A signal is emitted by the object that owns the fact. It is not echoed up a chain of parents. Where an action belongs to a distant owner, the owner creates the action and hands the pointer down.
- **One process.** `App` is a `QApplication`, and every open vault lives inside it. A second launch hands its arguments to the running instance and exits. The running instance doesn't act on them yet (`App::onRelaunch`).

Obsidian is the behavioral reference. Where Fernanda's intended behavior is unclear, Obsidian's is looked up and either matched or diverged from on purpose. The divergences are listed in [Features.md](Features.md).

## Source layout

Everything is under `Fernanda/src/`, in the `Fernanda` namespace. Apart from `Main.cpp`, the code is header-only. The tests sit beside it in `Fernanda/tests/`; see "Tests" in [CodeStyle.md](CodeStyle.md).

| Folder | Holds |
|---|---|
| `src/` | `Main.cpp`, `App`, and the log window |
| `core/` | Constants shared by the folders below, the keys of `workspace.json`, and a window's recent files |
| `core/app/` | What `App` owns: the app's settings file and folders, the actions it owns and the action ids, launch arguments, the interface language, the bundled fonts, the custom themes, the list of known vaults with its order, and the check that the build's own macros are defined |
| `core/dist/` | The version and publication details, the update check, and whether Fernanda runs from the Microsoft Store package |
| `core/files/` | File keys, the types Fernanda opens and imports, file IO (plain, JSON, and zip), numbering a taken name, and reading Word documents |
| `core/git/` | The repository a vault is in, and reading what `git` prints: status, diffs, remote addresses, branch names as they're typed, and the folder Git refuses to trust |
| `core/spell/` | Spellcheck: the dictionaries, the word rules, and the vault's word lists |
| `core/vault/` | `Vault`, the buffer store and what a rescue of unsaved text reports, the vault tree model, the vault's configuration, its name, its snapshots and backups, and its `.fernanda` folder |
| `core/writing/` | The focus timer and its rules, the writing history, and the word and character counts |
| `models/` | One buffer class per file type, and the prime document |
| `views/` | One view class per file type, and the parts only views use: the text editor with its selection handles and typing helpers, the find bar and the search functions behind it, what counts as a web address, the zoom control with its state, and the PDF page view with its recoloring |
| `ui/` | The windows and what they open directly: workspace persistence, Go to File, the vault picker, importing, the status bar items. Also the application's style, and the palettes made from a vault's themes |
| `ui/tabs/` | The split tree, its leaves, the tab bar and its buttons, the new-tab page |
| `ui/sidebar/` | The sidebar and its page buttons, the file trees, the common drawer, the vault switcher, the settings and focus timer buttons |
| `ui/settings/` | The settings dialog, its pages, their rows and round color swatches, and the text the Snapshots and Backups pages share |
| `ui/git/` | The sidebar's Git page with its branch and sync buttons, the New Branch dialog, the changes list's delegate, and the diff's tab |
| `ui/widgets/` | Controls that know nothing of the app: the accent color's shades, mixing and judging colors, glyph rendering, the glyph button, the flat-button wash, keeping hover in step with the pointer, the menu button, a menu item's shortcut hint, the context menu of read-only text, the splitter whose dividers light up, the toggle switch, the slider, name checking, the row labels shared by the file tree and Go to File |

Folders are for finding files; they don't set namespaces. Everything under `ui/` is in `Fernanda::Ui`, whatever its subfolder; everything else is in `Fernanda`.

Includes run one way, from the top of this list down:

- `App` includes anything.
- `ui/` includes `views/`, `models/`, and `core/`.
- `views/` includes `models/` and `core/`. From `ui/` it takes only `ui/widgets/`.
- `ui/widgets/` takes nothing from the app but `ui/UiConstants.h`, which itself includes nothing of Fernanda's.
- `core/` and `models/` include each other, and nothing from `views/` or `ui/`.

`Vault`, `BufferStore`, and everything they own create no window or widget and refer to none, so the data layer can't come to depend on one. They are not limited to QtCore: a text buffer is a `QTextDocument` with a plain-text layout (QtGui and QtWidgets), an image buffer holds a `QPixmap`, and a PDF buffer a `QPdfDocument`. `VaultTreeModel` and the configuration types are QtCore only.

[Coco](https://github.com/fairybow/Coco), a submodule, supplies paths (`Coco::Path`), logging, debounce timers, the countdown the focus timer runs on, and the single-instance guard. [Hunspell](https://github.com/hunspell/hunspell), also a submodule and pinned to a release tag, checks spelling. It has no CMake build of its own, so Fernanda's CMake builds its sources as a static library, with its warnings off. [miniz](https://github.com/richgel999/miniz), a submodule pinned to a release tag too, reads and writes zip files, for importing Word documents and for snapshots and backups. It's built from its sources the same way, though it has a CMake build: that build writes Release into the build type when none is set. It's built without its own file functions, so archives are read and written only through Qt (`QFile`, and `QSaveFile` for a write that's whole or absent), and without zlib's names, which it would otherwise put in the global namespace of every file that includes it.

## Ownership

```mermaid
flowchart TD
    App["App : QApplication"]

    App -->|owns, exactly one| BS["BufferStore"]
    App -->|owns, 0..1| CV["Vault (common)"]
    App -->|owns, 0..N| VA["Vault A"]
    App -->|owns, 0..N| VB["Vault B"]
    App -.->|tracks| WA["VaultWindow A"]
    App -.->|tracks| WB["VaultWindow B"]

    WA -.->|borrows| VA
    WB -.->|borrows| VB
    WA -.->|borrows| CV
    WB -.->|borrows| CV
    WA -.->|borrows| BS
    WB -.->|borrows| BS
    VA -.->|borrows| BS
    VB -.->|borrows| BS
    CV -.->|borrows| BS
```

| Owner | Owns |
|---|---|
| `App` | The `BufferStore`, the Common Vault's `Vault` when there is one, every project `Vault`, `AppConfig`, the app-wide actions, the spelling dictionaries (`SpellCheckers`), the update checker (`Updater`), the interface language (`Translations`), the custom themes (`Themes`). Tracks each `VaultWindow` and the `ManageVaults` window |
| `BufferStore` | Every open file's buffer, and the most recently closed text files', the watcher over their files, the autosave timers. Keeps a list of every vault's `VaultTreeModel`, which it doesn't own, and announces each rename, move, and trash it follows |
| `Vault` | Its `VaultTreeModel`, its `VaultConfig`, its dictionary and ignored words, its `WritingHistory`, its `.fernanda/` folder. Borrows the store |
| `BaseWindow` | The window's `TabPaneTree`, its action registry, its status bar |
| `VaultWindow` | Its `Sidebar`, its `WorkspaceFile`, its settings dialog, its writing history dialog while it shows, its `FocusTimer`, its `GitRepository`, and the creation of its pop-outs. Borrows its vault, the Common Vault (if there is one), and the store |
| `PopoutWindow` | Nothing of its own. Its `VaultWindow` wires it |

**`App` owns every `Vault`.** If windows owned their vaults, `Vault` would have two kinds of owner: `App` for the common one, a window for the rest. Owning them all in one place makes the Common Vault an ordinary `Vault` with a role, which `App` can give to any vault, or to none (see "The Common Vault").

**One store for every buffer.** A file has one buffer however many windows show it and however many vaults contain it: vaults may nest, and a project vault may contain the Common Vault. If each vault kept its own buffers, a file inside two vaults would have two, each autosaving over the other and each reloading the other's saves as outside changes, and a rename in one vault would discard the other's buffer with its unsaved text. So `App` makes one `BufferStore` before any `Vault` and lends it to every `Vault` and every window. A `Vault` keeps what is its folder's alone: the tree, the settings, and the dictionary.

**One `Vault` per folder.** `App` enforces it, comparing folders after resolving them through symlinks (see "Identity"). The Common Vault can be opened as a window of its own, and that window is given the `Vault` that `App` already holds. A vault set as the Common Vault while it's open in a window becomes the Common Vault as it is. A second `Vault` over one folder would split its settings and dictionary between two objects. Because of this, "is this window the Common Vault's own?" is a pointer comparison everywhere it is asked.

**Windows are tracked, not owned.** They are parentless top-level widgets that delete themselves on close. `App` holds pointers to them and reacts to their `destroyed` signal.

## Lifetimes

These rules are easy to break and expensive to rediscover.

- **`destroyed` arrives from a half-dead object.** It is emitted from `~QObject`, after the derived parts are gone, so the sender can't be cast back to its type. A handler that needs to know which window died captures something that outlives it. `App` captures the window's `Vault`, not its path: the vault's folder may have moved while the window was open.
- **A child's signals can reach a parent whose destructor has finished.** A widget deletes its children in `~QWidget`, after its own class's destructor has run, and Qt cuts a receiver's connections only in its `~QObject`, later still. So a parent's handler for a child's `destroyed` can run on an object that is no longer its own type, and reading any of its members then is undefined behavior. A parent that handles its children's `destroyed` cuts those connections in its own destructor, as `TabPaneLeaf` does with its pages. `App` cuts the `BufferStore`'s connections to itself the same way: the store is its child, and windows torn down in `~QApplication`, after `~App`, can still make it emit.
- **A `Vault` is disposed with `deleteLater`, never `delete`.** `destroyed` is emitted before the object's children are deleted, so the window's views and sidebar may still be alive and connected to the vault. Deferring puts the vault's deletion after the window is fully gone.
- **The Common Vault's `Vault` is never disposed by a window closing** while it's the Common Vault. It belongs to `App`, and other windows still show its tree. When another vault is set, or none, the old one is disposed at once if no window holds it, and otherwise with its window.
- **Buffers watch `destroyed`; views don't call back.** A buffer counts its views by connecting to each one's `destroyed`. No view destructor calls into its buffer, so teardown order doesn't matter.
- **A view always outlives its reach into the store.** The store is `App`'s and never dies with a window, and at quit Qt destroys top-level windows before `App`'s children. So the last view closing always finds a live `BufferStore`.
- **`App` decides when to quit.** Quit-on-last-window is off. The app quits when no vault window is open and the vault picker isn't up.
- **Quit goes through each window's close.** The Quit action closes each vault window in turn and stops at the first refusal. It never calls `quit()` directly, which would skip the final save and the chance to refuse.
- **Pop-outs are siblings of their vault window,** not Qt children: a child window can never be stacked behind its parent. The vault window keeps a list of its pop-outs and closes them itself.
- **Raw pointers are the default.** A pointer that can outlive its target is cleared from that target's `destroyed`. On the single GUI thread this is equivalent to `QPointer`.
- **Nothing is logged during `App`'s construction.** Logging starts in `App::init`.

## Windows and views

```mermaid
flowchart TD
    VW["VaultWindow : BaseWindow"]
    PO["PopoutWindow : BaseWindow"]

    VW -->|owns| SB["Sidebar"]
    SB --> FT["VaultFileTree (this vault)"]
    SB --> DR["Drawer: VaultFileTree (Common Vault, if any)"]
    SB --> VS["VaultSwitcher + settings button"]

    VW -->|owns| T1["TabPaneTree"]
    PO -->|owns| T2["TabPaneTree"]
    VW -.->|creates, wires, closes| PO

    T1 --> L1["TabPaneLeaf"]
    T1 --> L2["TabPaneLeaf"]
    T2 --> L3["TabPaneLeaf"]

    L1 -->|page| V1["TextFileView"]
    L2 -->|page| V2["NewTabPage"]
    L3 -->|page| V3["PdfFileView"]
```

- **`BaseWindow`** is what both window types share: a `TabPaneTree`, the action registry, the status bar, and the actions any window can perform itself (undo and redo, zoom, find and replace, and the clipboard and selection commands).
- **`VaultWindow`** adds the sidebar, file opening, workspace persistence, and the settings dialog. It is the only place pop-outs are created, and it wires every pop-out's tree the same way it wires its own.
- **`PopoutWindow`** adds nothing. It has no close logic, because it has no state: buffers live in the `BufferStore`.

### The composition rule

`VaultWindow` composes components and never reaches inside them. Each component handles its own interaction and emits a signal that states intent: the file tree emits "open this path" or "rename this to that", and the sidebar sends it to the vault that tree shows. If the window ever reads a component's internals, the rule is broken.

This is what keeps a main window from accumulating one method per interaction in the app.

Two exceptions, each because the alternative is a relay:

- **`WorkspaceFile` is handed the sidebar's file trees and drawer** (`Sidebar::fileTree`, `commonTree`, `commonDrawer`), since each serializes and restores itself (see "Workspace"). The window only passes them on.
- **The window talks to the sidebar's Git page directly** (`Sidebar::gitPage`): it sets which files the page may open, takes the page's requests for a diff or a file, and asks whether the page is showing. Those requests are about tabs, which are the window's, and the page owns the facts, so the signals come from it rather than being echoed by the sidebar.

### Pages

A tab's content is a page, and a page is a plain `QWidget`. `TabPaneLeaf` and `TabPaneTree` never learn what kind of page they hold.

- A file view is an `AbstractFileView`, one view of one file. Each file type has its own subclass.
- A new tab holds a `NewTabPage`. It is not a file view: a tab with no file has no buffer, and a placeholder buffer would be exactly the off-disk buffer the design rules out. Choosing a file replaces the page in place.
- What a tab needs from its page travels on the page widget: the title is its window title, and pin state, the tab's mark (which glyph, as an SVG path), the tab's history (see "Tab history"), and the path its header shows are properties read through small helper headers. They follow the page through reorders, drags between panes and windows, and restore, with nothing else carrying them.
- Anything that asks "which file is in this tab?" casts the page to `AbstractFileView` and handles null.

`TextFileView` can't itself be a `QPlainTextEdit`, since views share the `AbstractFileView` base. It holds one: `TextEditor`, a `QPlainTextEdit` subclass that draws the line-number gutter, margins, highlight, and selection handles, runs the typing helpers, and styles Markdown and Fountain.

- **The editor's parts get its events first.** `SelectionHandles` and `TypingHelpers` are plain classes the editor owns, not widgets or event filters. The editor offers them each mouse event or key press before handling it, and one they take goes no further.
- **The editor alone sets its pointer** (`TextEditor::updatePointer_`): the I-beam, a selection handle's open or closed hand, which `SelectionHandles` only reports (`isHovering`, `isDragging`), and the pointing hand over a link while Ctrl is held. The link hand is the application's override pointer, pushed once and popped once, on any way out: the pointer leaving the link, Ctrl let go, the editor hidden or destroyed, or Fernanda losing the focus. A widget's own pointer is shown only while Qt believes the mouse is in that widget, and Qt loses track of that when the widget under a pressed mouse is replaced, as following a link does, and the mouse's back button does on its press: it stops sending Enter and Leave, and leaves the old widget's pointer on screen. For the same reason, whether the pointer is over the text is asked of where it is (`QApplication::widgetAt`), and Ctrl is heard through an application event filter for as long as the editor is shown, not from entering to leaving.
- **Markdown's panels are painted, not formatted.** Fenced code blocks, quotes, and inline code have rounded panels behind them, which the editor paints from each visible line's syntax before the text (`paintMarkdownPanels_`, `paintInlineCodePanels_`). A run of lines shares one panel, and a panel that continues past the view's edge is drawn on past it, so only real ends are rounded.
- **A typing helper's change is one edit block** in the view's document. The document reports a block as one change, so it reaches the buffer as one edit, and the buffer undoes it in one step. Replace All works the same way.

- **The handles need room inside the viewport.** They are painted into it, so they scroll with the text, and nothing there can be drawn past its edges. The space between the text and the editor's sides is therefore split: the document's margin (`TEXT_DOCUMENT_MARGIN`, wide enough for a handle's bulb, set when the document is built) is inside the viewport, and the rest of `TEXT_SIDE_PADDING`, with the left/right margin setting, is viewport margin outside it. Qt applies a document margin on all four sides, so it is also the space above the first line. A handle under the last visible row can still be cut off by the viewport's bottom until the text scrolls.

### Tab history

Each tab has its own back and forward history, as in Obsidian.

- **It's a value on the page widget,** a `TabHistory` held as a property (`ui/tabs/TabHistory.h`), as the pin and the mark are. So it follows the tab through reorders, drags, and pop-outs, and the tree and leaves never learn of it. It isn't saved in `workspace.json`.
- **An entry is data, not a widget:** a file's key and its view's own state (`AbstractFileView::writeViewState`, as the workspace saves it), or a diff's change. Keeping the earlier pages alive, hidden, would put them in every search of a window's views (the files a closing window saves, those `workspace.json` lists, the views a rename or a Common Vault change looks at again) and keep a copy of each text file's document per page. A page left behind is destroyed like any other.
- **Undo comes back because the store keeps the buffer,** not because the history holds it. A text buffer is kept a while after its last view closes (see "One buffer per file"), so a view rebuilt from an entry finds its undo history, as one reopened from the file tree does.
- **`VaultWindow` records and steps,** since it's what builds pages. When a page takes over a tab (`openReplacingActive_`, and a new tab turning into a file), the replaced page's history passes to its replacement, with the replaced page recorded. A new tab records nothing. Opening the file the active tab already shows only focuses it, so the history never gains a step that goes nowhere. A step builds the next entry's page, through `makeView_` for a file, and drops any entry that can't be built (a file gone, or out of the window's vaults; a diff with no repository) before trying the next.
- **Renames are followed** where the recent files are: on the store's `entryRelocated`, every page's history in the window and its pop-outs is rebased. A file deleted outside Fernanda is left in, and passed over when stepped to.
- **The actions are each window's own,** minted in `BaseWindow` with the shared ones, so a pop-out has them and their keys. Only `VaultWindow` can build a page, so it connects its own and each pop-out's (see "Actions").
- **The mouse's back and forward buttons trigger the same actions,** after making the pane under the pointer active (`TabPaneTree::activateLeafContaining`), so they step that pane's tab. A press goes to the widget under the pointer, which may take it before its window hears it, so each window filters the application's events and takes the presses aimed at itself. Taking them stops Qt passing them up to each parent, which the filter would see again. A quick second press arrives as a double-click and counts as a press; releases do nothing.

### The pane's header

Each pane (`TabPaneLeaf`) has a header over its pages (`TabHeader`, Obsidian's tab title bar), showing the current page.

- **One per pane, not per page.** Everything it shows comes from the page widget or its tab: the title on the tab, the history, the tab's mark, and the path (`PagePath`, a property as the mark is). So the leaf stays ignorant of page types. Whoever knows the path sets it: `VaultWindow` for a file view, when it's made and in `reconsiderView_`, which runs after every move and Common Vault change; a diff page for itself, as it sets its own mark.
- **It's part of the page area, not the tab row.** It sits inside the leaf's main stack, above the page stack, so it hides with the underlay when the pane is empty, and its strip counts as page, not tab bar, when a tab is dropped.
- **A change under the current page is drawn when asked** (`TabPaneTree::refreshPageHeader`), as a changed mark is: there's no signal for a property. A page becoming current is drawn then.
- **An arrow is an intent, like the + button.** The leaf passes it to the tree, which makes the pane active and focuses its page, then emits `tabStepRequested`; `VaultWindow` connects that for its own tree and each pop-out's.
- **How wide each part of the path is drawn is a pure function** (`Breadcrumbs::fit`), tested on its own. The header measures and draws. A part given its full width is drawn whole, not passed to `elidedText`: that measures in fractions of a pixel, where `horizontalAdvance` rounds, so it can cut a text short at its own rounded width.
- **Hidden by a vault setting.** `BaseWindow::applyConfig` passes it to the tree, which applies it to every leaf and remembers it for each new one.

## The split tree

`TabPaneTree` is the pane area of a window: nested `QSplitter`s as branches, `TabPaneLeaf`s as leaves, each leaf holding a tab bar and its pages.

```mermaid
flowchart TD
    Root["QSplitter (horizontal)"]
    Root --> A["TabPaneLeaf"]
    Root --> Sub["QSplitter (vertical)"]
    Sub --> B["TabPaneLeaf"]
    Sub --> C["TabPaneLeaf"]
```

- **The tree is a widget that owns its root splitter; it is not the root itself.** Splitting the root against its orientation means wrapping it in a new splitter. Owning the root lets it be swapped while the window's central widget, and every pointer to it, stays put.
- **Split.** A split in the splitter's own orientation adds a pane beside the target, halving only the target's space. A split across it wraps the target in a new splitter.
- **Collapse.** A leaf with no tabs is removed, unless it is the last one. A splitter left with one child is unwrapped. Skipping this leaves invisible one-child splitters that corrupt saved layouts.
- **The active leaf follows keyboard focus.** The tree watches application focus changes and ignores any outside itself, so leaves need no "I'm active" signal and each window's tree is independent.
- **A window focuses its active page on first show.** A hidden widget can't take focus, so focusing pages during restore does nothing. `BaseWindow` does it once the window is shown.
- **A tab press focuses its page after the bar handles it.** `QTabBar::tabBarClicked` fires before the bar changes the current tab, and the change moves focus again, so `TabBar` emits its own `tabPressed` afterward.
- **The tree reports its active page.** The status bar follows that signal, not focus, because closing a tab or restoring a layout doesn't reliably move focus.
- **A page is replaced by showing the new one first, then removing the old.** The stack moves focus from the page it stops showing into the one it starts showing. Removed first, the old, focused page would leave the stack to pick another page itself, and focus would go along the focus chain, into another pane in a split, which would then become the active one.
- **Restore builds a detached tree and swaps it in at the end.** Collapse handling is suspended during a restore; otherwise the half-built tree reports itself empty, which closes a restoring pop-out before it is shown.

### Dragging tabs

A tab drag uses Qt's drag and drop for one thing: delivering drop events across top-level windows. Nothing is serialized.

- The drag's payload is a marker. The target reads the dragged page from the source tree, which Qt provides for a drag within one process.
- The page moves only when a drop is accepted. Until then the source tab stays where it is, so the source pane is never empty mid-drag.
- A drag is valid only within one vault's window family: the vault window and its pop-outs. Each tree carries its family's identity, and a drop on another family's window is refused.
- A drop that no pane accepts pops the tab out into a new window.
- Drop zones are a pane's tab bar (add the tab), its four edges (split), and its center (currently the same as no zone).

A file dragged from a file tree uses a separate private format carrying absolute paths. The tree views accept it to move an entry; the split tree accepts it, files only, to open one. Because the format is private, nothing can be dragged out of the app.

## Documents

### One buffer per file

The `BufferStore` keeps one buffer for each open file, keyed by the file's `PathKey`. Every view of that file, in any tab, pane, or window, shares it, so a file open in two windows is one buffer, and live sync between windows needs no mechanism of its own. The same holds for a file inside two vaults: it has one key, so it has one buffer.

When a buffer's last view closes, in any window, the buffer is saved. Then a text buffer is kept, undo history and all, among the most recently closed (`KEPT_CLOSED_BUFFERS`), so a file reopened, or gone back to in a tab's history, can undo what was typed before; past the limit, the oldest is freed. Any other buffer is freed at once, since undo is the only reason to keep one. A kept buffer stays in the store's map, watched and following renames and outside changes as an open one does, and leaves the list when it gains a view again or its file goes. When a vault closes for good (its window closes, or it stops being the Common Vault with no window of its own), `App` has the store free the kept buffers inside it, except those inside a vault still open: on Windows a buffer's watch holds its folder open, which would otherwise stop the vault's folder being renamed or deleted outside Fernanda after it closed.

A buffer whose text can't be written then is never freed this way. It stays, shown by no view, until a later save: one whose save failed, whose text is first copied to the rescue folder (see "Rescue copies"), and one whose file Git holds (see "Autosave and the watcher hold off while Git rewrites files", under Git). When its modified flag clears, by a later write or by a hold's release taking in Git's version, the store closes it as its last view's close would have, on the next turn of the event loop, since the save may be one of several in a loop over the store's buffers.

Closing a tab does no file IO. It destroys a view, not a buffer.

### File identity

A file is identified by its `PathKey`: its absolute path, normalized (see "Identity"). A model holds its key; nothing in a model or a view points at a `Vault`.

Which vault a file belongs to is a question each window asks, not something the file carries: in a window, a file inside the window's own vault is that vault's, even when the Common Vault contains it too, and otherwise it is the Common Vault's when that contains it (`VaultWindow::vaultOf_`). Opening, the guest mark on a tab, and `workspace.json` all go by that answer. So one buffer can be a project file in one window and a Common Vault file in another.

The answer can change under an open tab. Vaults nest, so one vault's window can rename or move a file another window shows, out of that window's vaults or from one of them to the other; and the Common Vault can change. Each view's window asks again a tick after its buffer reports a rename, by which time `App` has followed any moved vaults, and for every tab when the Common Vault changes:

- **In neither of its vaults:** the view closes. The buffer stays open in any window that still shows it. If none does, the last view's final save writes any unsaved text to the file's new place, so a move never loses typing.
- **In the other of its two vaults:** the guest mark is set or cleared. A tab draws its mark only when it gains a page, so the window asks the tab to draw it again (`TabPaneTree::refreshPageIcon`).
- **Either way,** the window schedules a workspace save, since `workspace.json` holds the old path.

The file trees hand out absolute paths; the sidebar makes them keys.

### Buffers

`AbstractFileModel` is the base: its key, its bytes in and out, modified state, undo, and the view count. A buffer does no file IO. The store reads bytes and gives them to the buffer, and takes bytes from it to write.

| Class | Holds |
|---|---|
| `TextFileModel` | The prime document, the file's line ending style and byte order mark |
| `PdfFileModel` | The file's bytes and one parsed PDF document, shared by every view |
| `ImageFileModel` | The file's bytes and one decoded image, shared by every view |

Which class a file gets is decided by its extension, from one table in `core/files/FileTypes.h`. The same table decides what the file trees and Go to File list, so they can't disagree with what the vault will open. `BufferStore::openModel` refuses anything not in the table before reading it; that refusal is the authority, and the hiding upstream is a courtesy.

What can be imported comes from `core/files/ImportTypes.h`. Its table lists only the types converted on import (a Word document, read by `Docx.h`), and every type `FileTypes` lists is copied in unchanged, so the two can't disagree about what a copy may bring into a vault. Converted types stay out of `FileTypes`, which would otherwise list them in the trees as files Fernanda opens. `Vault::copyFile` refuses anything `FileTypes` doesn't list.

PDF and image buffers share no base beyond `AbstractFileModel`. What they have in common is one byte array.

### The prime document

Qt gives a text document one layout, and an editor installs its own. Two editors on one document would share one layout, and so one wrap width. Qt has no supported way around this.

```mermaid
flowchart TD
    M["TextFileModel"]
    M -->|owns| P["Prime QTextDocument"]
    M -->|owns| U["The one undo stack"]

    V1["TextFileView 1"] -->|owns| D1["QTextDocument"]
    V2["TextFileView 2"] -->|owns| D2["QTextDocument"]

    M -.->|tracks| D1
    M -.->|tracks| D2
```

So each text view owns a document of its own, and the buffer owns one more, the prime, which no view displays. An edit in any view's document is applied to the prime and to every other view's document.

- The prime belongs to no view, so closing any view, in any order, leaves the content intact.
- Applying an edit to another view's document makes that document report an edit too. A guard around the fan-out stops the echo.
- **A view's document is formatted before it is shared.** Qt reports a change to a document's format (its margin, for one) as a change to all of its text, removed and added again unchanged. Made to a registered view document, that would be routed as an edit: an undo step, a modified file, and an autosave. So everything about a view document's format is set when it is built (`TextEditor::buildDocument`), before `PrimeDocument::registerView`. Settings that change later, like the font and the tab width, are the editor's and don't touch the document's format.
- **A change that leaves the text as it was is not an edit.** As a backstop, the buffer drops a view's change that removes and adds the same text, so a format change made after registration still goes nowhere.
- **Styling is never an edit.** `TextHighlighter` styles each block's layout, as Markdown or as Fountain, not the document's character formats, and restyling reports only that the contents changed, which nothing routes. The word counter and the cursor position hear that as a change and refresh, the counter once its wait is over, so a restyle costs them one recount at most. Detaching a highlighter, though, reports a change to all of the text. So each view's document has one for its whole life, made with the document by `buildDocument` and owned by it, and its syntax is switched rather than the highlighter removed. Two highlighters on one document can't share it: each replaces a block's whole set of formats when it runs, so the second would wipe the first's. Owned by anything else, it could be destroyed before its document, as a view is torn down, and its detach would reach handlers whose objects were already gone.
- **A Fountain line can be restyled by the line below it.** A scene heading and a transition need a blank line after them, and a cue needs text after it, so the highlighter keeps on each block whether the line after it was blank when it was styled. After an edit it compares that with the line now below the first line the edit touched, and restyles that line if they differ. Qt restyles the lines an edit reaches, and those below while their block state changes, so nothing else would reach the line above. Restyling isn't an edit (see above), so it doesn't run again for that line, and it reaches no other view or the buffer.
- **Which syntax a view styles is the view's to decide** (`TextFileView::syntaxFor_`), from its file's extension and the vault's Style Markdown and Style Fountain switches. It asks again when its buffer reports a rename, so a file converted between plain text and Markdown, or renamed to `.fountain`, restyles every open view of it, with nothing else told. Its font is chosen the same way, a Markdown or Fountain file's own font whether it's styled or not. When the syntax changes, the view sets it plain first, then sets the accent switch, the markup opacity, and the font, then the new syntax, so the file is styled once, in the font it's shown in and with its own syntax's accent.
- **A followed link to a file goes to the window** (`TextFileView::fileLinkActivated`), since a view doesn't know its vault. The window finds the file from the linking file's vault (`MarkdownLinks::linkedFile`) and opens it on a queued connection, once the click is done, because opening it in the view's own tab replaces the view that was clicked. A text view's zoom works the same way: it asks for the vault's font size to change (`fontSizeStepRequested`), and the window changes the setting, which every text view then applies.
- Undo lives on the prime alone. See "Undo and redo" below.
- A reload is its own undo step. Qt folds an insertion into the one before it when the two touch and the document is marked modified, so text typed at the end of reloaded text would otherwise undo together with the reload. `TextFileModel` clears the modified flag straight after a reload, because the buffer matches disk again, and that is also what keeps the two apart.
- After every routed change the prime checks each view's document against its own and resets one that differs, since the prime is what gets saved. Every build compares lengths; a debug build compares the text too. Nothing known causes a difference.
- Each of the user's edits is announced once, with the change it made to the word count, however many views it reaches. See "Writing history".
- Find and replace work in one view's document. A replacement is an edit there like any other, so it reaches the prime and the other views the same way. Replace all is one edit block, which a document reports as one change, so it is one undo step.
- Text is read from a document through a lossless path. Qt's plain-text accessor rewrites no-break spaces and some separators, which would silently change a file on its first save. Copying follows the same rule: the editor builds the clipboard's text itself, as plain text only, since Qt's own copy makes the same rewrites and adds rich formats.

### Undo and redo

Undo belongs to the buffer, not to a view: a buffer has one undo stack, shared by every view of the file, so an undo made in any view reverses the buffer's last edit, wherever it was made, and every view follows. A view only asks for it.

- **A view asks for an undo, and names itself.** The window's Undo and Redo dispatch to its active view (`AbstractFileView::undo`), as zoom and find do; a view that can't undo inherits an inert one. A view's own context menu calls that view's.
- **The model's `undo` takes the requester.** `AbstractFileModel::undo(const QObject* requester)` is inert on the base, kept there for any editable type, text or not. The requester is whatever identifies a view to its model.
- **The requester changes nothing about what is undone.** It is only reported, so that whatever cares which view an undo came from (the writing history) can tell. The stack is the same whoever asks.
- **`nullptr` names no one:** the undo still happens.

### Undo and redo in text

```mermaid
flowchart TD
    WA["Window's Undo / Redo"] -->|"active view"| TV["TextFileView::undo"]
    CM["The view's context menu"] -->|"its own view"| TV
    TV -->|"undo(localDocument)"| M["TextFileModel"]
    M -->|"undo(document)"| P["PrimeDocument"]
    P -->|"replays the change"| D["Every view's document"]
    P -->|"userEdited: requester, word delta"| VW["Each view's connection in VaultWindow"]
```

A text buffer's stack is the prime's, since each view edits a document of its own (see "The prime document"), and everything below follows from that. A view's document has undo disabled: with a stack each, a view would undo only the edits typed in it, and the views would drift apart.

- **The editor gives up the undo and redo keys** (`TextFileView`'s event filter), so the window's actions handle them and the editor's own, empty stack never does.
- **The requester is the view's local document.** `TextFileView::undo` names its local document (`TextFileView::localDocument`, the document its editor shows, not the prime). `TextFileModel` turns the requester back into a document (`qobject_cast`) and hands it to the prime. Anything that isn't a document names no one, and the undo is credited to no view.
- **The prime undoes itself, then replays the change out** to every view's document, as it does any change of its own (`replayPrimeOperation_`). The views' documents never see an undo, only an edit arriving, so the prime also tells the focused editor where the change was (`cursorPositionHint`).
- **An undo is announced as the user's edit** (`userEdited`), naming the requester as its source, just as a typed edit names the view document it was typed in. One comparison, made by each view's connection, then credits either kind once (see "Writing history").
- **The requester is a document, not a view,** because a typed edit can only name a document: the prime hears it from the view's document and knows nothing of the view, and models don't know views at all. Each `TextFileView` makes one document for its editor, which lives exactly as long as the view, so the document stands for the view.

## Saving

Nothing here is user-facing. There is no modified marker and no save command. A buffer's modified flag exists only so a save pass can skip buffers that already match disk.

### One write site

Every save, whatever triggered it, goes through one private function in `BufferStore`. That is where the write is fingerprinted for the watcher, where a failure is logged, and where a missing file is detected. A failed write leaves the buffer modified, so the next trigger retries it.

| Trigger | Where |
|---|---|
| Typing | `BufferStore`: one debounce and one ceiling timer for every buffer |
| App loses focus | `App` |
| A window closes | `VaultWindow`, before it accepts the close: the files its views show, in it and its pop-outs |
| Quit | `App`: every buffer, including one no window shows, then a rescue copy of whatever is still unsaved |
| OS logout | `App`, as at quit. Logout never delivers a close event |
| A buffer's last view closes | `BufferStore` |
| A snapshot or backup starts | `VaultArchiver`: every buffer in its vault, so the archive holds the text on screen |

The debounce restarts on every edit and fires when typing pauses. The ceiling starts once per burst and is never restarted, so it still fires under input that never pauses. Whichever fires first saves every modified buffer. One pair for the whole app is enough: one writer types one burst at a time.

A window close saves only the files the window shows, so a file that fails to save in another window can't hold this one open. A buffer no window shows that still has unsaved text (its last view's save failed, or its file was held by Git) is written on focus loss and at quit. Each of these exit paths also writes its vault's pending settings change and writing history (`Vault::saveConfigNow`, `Vault::saveHistoryNow`).

### A save never creates

A buffer's file is always on disk. If it is missing at save time, it was deleted or moved outside Fernanda and the watcher hasn't said so yet. The save writes nothing, creates no folders, and hands the path to the watcher's reconcile, which closes the buffer. This is not reported as a save failure.

The same rule holds one level up: a workspace save never creates a missing vault folder.

File IO takes an explicit create-folders argument at every call. Only three kinds of write pass yes: configuration and history writes, whose folders may not exist yet; Go to File's create (`Vault::createFileAt`), which makes the folders in the path the user typed; and rescue copies, written into a folder of their own outside the vaults. None recreates a missing vault folder. Snapshots and backups don't go through file IO: `Zip::write` writes them, into folders of their own outside the vaults, which `VaultArchives` makes first.

### Save failure

Automatic saves log a failure and retry. A window close is the one moment a failure is both visible and still refusable: the window lists the files and asks whether to stay open, which is the default, or close with rescue copies of their unsaved text.

### Rescue copies

Unsaved text that can't reach its own file is copied to `Documents/Fernanda/.rescue-copies` (`AppDirs::rescueCopies`), so it isn't lost with its buffer or with the process.

- **The store makes them,** since it does every buffer's IO. It's given the folder at construction, so tests give it a temporary one.
- **When.** A window closing with copies (`BufferStore::rescue`, for the files its flush failed). Quit and logout, after the final flush (`rescueAll`), which also catches a file found gone before the watcher said so, which a flush doesn't count as a failure. And on the store's own account: a last view's failed save, any buffer with unsaved text dropped because its file went, a drive unplugged among them, and unsaved text an outside change is taken in over (the reconcile, a Git hold's release included). Every way a buffer is dropped goes through one discard, which copies first, so no buffer with unsaved text leaves the store without a copy.
- **A copy is what a save would write.** Each rescue writes into a new folder named for its moment. A file goes under the name of the innermost vault holding it (the store's trees give the roots; `vaultName`, see "Identity"), at its path in that vault, so restoring is copying back. A file no tree holds goes at its full path, its root a folder (only a drive letter's colon is dropped, since a colon can be part of a name elsewhere): a window closing within the reconcile's wait after its files went is gone, with its vault's tree, before the discard copies them. A taken name gets a number.
- **The same text is copied once.** The store keeps each buffer's last copy: a hash of its bytes and its path. A window's close, its views' saves failing again as they close, and the quit after it all ask for the same text, and only the first writes it. The skip holds only while the copy is still at its path, so a copy the user deletes is made again, and a successful save forgets the record.
- **A copy doesn't settle the buffer.** It stays modified and keeps retrying its own file.
- **Who tells the user.** A rescue asked for outright is the caller's to tell: the window's question has already named the folder. The store announces its own (`rescued`), and `App` gathers them into one message on the next tick (`RescueNotice`), which lists copies made for an outside change apart, by the reason each `Rescue` carries. While quitting, and for the quit's and logout's own copies, `App` records the folders, and the files it couldn't copy, in `fernanda.json`, and shows them at the next launch.
- **Beside the vaults, not in app data.** The uninstall notes call app data safe to remove, and uninstalling the Microsoft Store version deletes its app data. The Store version's app data is also redirected into the package's own storage, so a path named there may not be where a file manager finds it.
- **Named with a dot,** so a vault opened on `Documents/Fernanda` itself doesn't list the folder in its tree (`FileTypes::isHiddenName`). On macOS and Linux a file manager hides it too, so whatever tells the user about it offers to show it.

### Snapshots and backups

Zip files of a whole vault: snapshots on a schedule, pruned, and backups on request, kept. `VaultArchives` (`core/vault/VaultArchives.h`) is stateless free functions: walking the vault, naming, listing and pruning snapshots, the unchanged check, and writing. `VaultArchiver`, one per `Vault` and owned by it, decides when.

- **On a thread of their own.** A job takes only paths and runs on a `QThread`, so zipping a large vault doesn't hold up typing. Every stage can stop partway: the walk asks before each item, the unchanged check and `Zip::write` between the pieces of each file. So closing a window or quitting doesn't wait for a large vault. A stopped or failed write leaves nothing, since the zip is written through a `QSaveFile`.
- **One job per vault, and one backup waiting.** A backup asked for while a job runs waits for it. A snapshot that comes due then is skipped, and the next is due an interval later. A stopped backup waits to run again; a stopped snapshot is left to its next turn.
- **Saved first.** Before a job starts, `BufferStore::flushAtOrUnder` writes the vault's unsaved text, so the archive holds what's on screen. A failed write doesn't stop the others. A file that won't save goes in as it is on disk, and its buffer keeps the text.
- **Not while Git rewrites files.** A job never starts while a `BufferStore` hold covers the vault, a folder holding it, or one inside it (`overlapsHold`), and one running stops when such a hold begins (`holdStarted`). A stopped backup waits, and runs when the hold is released (`holdReleased`). So an archive never holds a switch or pull half done, and the save before a job never writes over what Git is writing.
- **Unchanged is checked against the archive itself, by content.** A vault holds what an archive does when it has the same files and folders, and each file the same size and the same CRC-32, which a zip stores for every entry (`Zip::fileCrc32` reads a file's). Times aren't compared: a zip keeps them in local time, to an even second. An edit that kept a file's size within those two seconds read as no change, and a time a zip reads back wrong (one in the hour repeated when daylight saving time ends, or before 1980) read as a change every time, so an idle vault filled its snapshots with copies of one state. The cost is reading every file at each check; the vault limit bounds it. A snapshot is compared with the vault's newest; a backup with the last one this `VaultArchiver` made, kept only in memory, so the first after a launch is always made. A failed backup leaves that one as the one to compare with.
- **Limits** (`VaultArchives::Limits`, from `CoreConstants.h`). A file over `ARCHIVE_SKIP_FILE_BYTES` is left out. If the rest come to more than `ARCHIVE_MAX_VAULT_BYTES`, nothing is made, and that's settled before the unchanged check reads anything. A changed vault is written only if `ARCHIVE_MIN_FREE_BYTES` would stay free on the archive's disk with every file uncompressed, so archives never take the room that saving and rescue copies need; a disk whose free space can't be read is taken to have room. An unchanged vault needs no room, so it still reads as unchanged on a full disk. Snapshots and backups keep to the same limits, so a backup never holds what a snapshot wouldn't.
- **Snapshots are scheduled at runtime only.** The first is due `SNAPSHOT_MIN_DELAY_MS` after the vault opens, and each after it an interval after the last try. Nothing on disk is read to schedule them: the unchanged check keeps a relaunch or an idle vault from adding any.
- **Flat folders, named for the vault.** A snapshot's name carries a tag, six hex digits of a SHA-1 of the vault's resolved path, so two vaults with one name prune only their own. Nothing records where a vault was: a renamed or moved vault gets a new tag, and its older snapshots stay, never pruned. Backups have no tag; nothing but the user reads them back. A name is read from its end, so a vault's name may hold underscores.
- **What's left out:** `.git`; each `.fernanda/workspace.json`, which changes with every tab and scroll, so every snapshot would be new; folders linked into the vault; both archive folders, if the vault holds them; files over the file limit; and files and folders whose names a zip can't hold (`Zip::isEntryName`), which on macOS and Linux means a name with a `\` in it. The last two are what the user would expect to find, so each archive's result lists them (`VaultArchives::Skipped`), and the settings pages name them. A vault whose own name a zip can't hold (`a:b`, where a zip reads `a:` as a drive) has `Vault` as its archives' top folder.
- **One entry at a time across archives.** miniz stores an entry's time in local time and, outside MSVC, finds it with `localtime`, which returns one buffer shared by every thread. Two vaults' jobs can run at once (the Common Vault's and a project vault's first, 30 seconds after launch), so `Zip` adds entries under one mutex, and a file can't be stored with another vault's time.
- **Beside the vaults, named with a dot,** as rescue copies are, for the same reasons.
- **The cost on Windows.** Qt opens a file for reading without letting it be replaced, so a save that lands while a job reads that file fails and is retried, and a rename or move of a folder holding it can be refused. Each file is open only while it's read.

### Byte-faithful text

A text file is written back as it was read, apart from the user's edits. The prime document holds only `\n` and no byte order mark; `TextFileModel` records both on load and restores them on the way out. The one exception is a file that wasn't valid UTF-8 and that the user chose to open anyway: it is rewritten as UTF-8 at once, so the question never needs asking again.

## Watching the filesystem

Two kinds of watcher track different things with different lifetimes.

- **The buffer watcher**, one in the `BufferStore`, watches each open file, for as long as it is open.
- **Each tree model's watcher** watches each folder a view of that vault's tree has listed.

### Open files

Change events are collected and handled together a moment later, so a Git checkout that rewrites many files is one pass.

For each changed path:

- **Gone:** the buffer is discarded and its views close themselves, in every window. Unsaved text is copied first (see "Rescue copies").
- **Bytes equal to what Fernanda last wrote:** ignored. The store records a hash of each write, and compares disk against that hash, not against the live buffer, which typing may have moved on.
- **Bytes equal to the buffer:** ignored.
- **Anything else:** reloaded into the buffer as one undoable edit. Unsaved text the reload replaces is copied first (see "Rescue copies").

Two details matter on every platform. Many programs save by writing a temporary file and renaming it, which drops the path from the watcher, so a path is re-added after any change. And Fernanda's own saves work the same way, so the watch is removed around each write and restored after.

While Git rewrites files, the store holds them (`holdAtOrUnder`): what the watcher reports about a held file waits until the hold is released, and is handled then (see "Autosave and the watcher hold off while Git rewrites files", under Git).

### Vault folders

When Fernanda becomes the active application again, `App` checks that every open vault's folder still exists. A missing vault has its window closed, and a missing Common Vault is unset, since where its folder went can't be known. The watchers aren't relied on for this: whether a folder's own removal is reported varies by platform.

A folder can also move from inside Fernanda. Vaults nest, so a rename, move, or trash in one vault can take another open vault's folder, or the Common Vault's, with it; and Manage Vaults renames a vault's own folder. Fernanda knows both ends of such a move, so a vault follows its folder and stays open:

- **The store announces it.** `BufferStore` emits `entryRelocated` or `entryRemoved` once every tree and buffer has followed the entry. Manage Vaults' rename goes through the store too (`App::renameVaultFolder_`), as a `Vault`'s own rename does: the store releases every watch inside the folder, `Io::rename` renames it, and the store applies the move.
- **A rename or move is followed at once,** in `App`'s slot for the announcement (`App::followVaults_`). Every known vault's record at or under the entry takes its folder's new path. Every live `Vault` there, the Common Vault and each one with a window, moves to the new place (`Vault::moveRoot`): its root, its tree, which watches its listed folders again there, and where its settings and dictionary are written. `App`'s open-vaults map is keyed again, and for the Common Vault, `commonVaultPath` follows. A change of letter case alone, where case is ignored, is followed the same way.
- **Every copy of a root follows `rootMoved`:** the vault switcher's, the Common Vault drawer's title, `WorkspaceFile`'s, the settings dialog's title and label, and the writing history dialog's vault name. The window also looks for the vault's repository again. A tree view keeps no copy; it asks its model.
- **It's done before anything else reacts.** Each window looks at its relocated tabs a tick later (`VaultWindow::makeView_`), and by then their files must be in the moved vaults, or their tabs would close. And no event loop runs in between, so no window can be activated with its record and its root out of step: activation records a vault's use by its root's path, adding a record it doesn't find.
- **Paths held elsewhere are followed by their holders.** A `PathKey` is a value and doesn't change under its holder. Besides `App`'s map, a window's recent files are rebased when the store announces a move (`RecentFiles::rebase`). What the window holds by pointer, its `Vault`, needs nothing.
- **A trash waits a tick,** so the vault operation and the window that started it have finished before any window closes. Then one message says the folders went to the trash, and the windows close as in the outside case. A trashed Common Vault is unset.

## The vault tree model

`VaultTreeModel` is one model per vault, owned by the `Vault`. Every tree view of that vault sits on it: the vault's own tree, and for the Common Vault the drawer in every window. Expansion and selection belong to each view.

**Why the vault owns it.** On Windows, a watched folder is an open handle, and a handle on a folder blocks renaming, moving, or deleting any folder above it. Qt's own file system model keeps a private watcher with no way to release a folder, so one model per tree view meant Fernanda's own folder operations failed whenever any tree had listed a subfolder. Owning the model gives the `Vault` control of the watcher that holds the handles.

- **Listing is lazy and synchronous.** A folder is read the first time a view asks for its children.
- **The watched set is the listed set.** There is no separate record.
- **Hidden and unsupported entries are never listed,** so they are never watched. Nothing under `.git/` holds a handle.
- **A node stores only its name.** A path is built by walking up to the root, so renaming or moving a folder changes one node.
- **Outside changes re-list the folder as a diff.** Unchanged entries keep their nodes, so views keep their expansion and selection. A re-list that finds nothing to do is harmless, so the model needs no suppression of its own writes.
- **Fernanda's own operations update the model directly.** Before a rename, move, or delete, the store releases the watches at or under the entry in every vault's tree, not only the acting vault's: vaults can nest, and another vault's window may have listed a folder inside the entry. Afterward it moves or removes the node in every tree. A moved folder's node is the same object, so it stays expanded in every view, in every vault's window. Left to its own watcher, another vault's tree would re-list the folder and see a new, collapsed entry.
- **Each tree is handed the entry in its own spelling.** A tree finds its rows by comparing names exactly, and where letter case is ignored, two vaults' roots may spell the folders above them differently. So the store rebuilds the entry from the tree's own root and the part of the entry below it. Below a root every tree lists the same folders from disk, so those names agree.
- **A tree whose vault folder is the entry, or inside it, has no row for it.** The whole vault went with the entry. After a rename or move, `App` moves its `Vault` to the new place; after a trash, it closes the vault's window (see "Vault folders"). After a change of letter case alone, where case is ignored, the folder is still there, and the store gives the tree its watches back before `App` moves it to the new spelling.
- **A tree's root can move** (`VaultTreeModel::moveRoot`). No node changes, so every view keeps its expansion and selection, and the listed folders are watched again under the new root. Every path the model hands out is built from the root, so a tree view asks the model for it each time rather than keep a copy.
- **Paths are typed.** Views read a `Coco::Path` and an is-folder flag from the model, not Qt item roles.

Outside programs are still blocked from renaming a folder that Fernanda has listed a subfolder of. See "Watching a whole vault through one handle" in [Future.md](Future.md).

## Identity

**A vault is its path.** Nothing identifying is stored in the vault folder. The known-vaults list, the open-vaults map in `App`, and saved workspaces all resolve by path. The open-vaults map is keyed by `PathKey`, so any spelling of an open folder finds its window, and the known-vaults list matches its records by `PathKey` (see "The known-vaults list"). This matches Obsidian, whose vault ids are opaque handles in a per-machine file.

The cost is that a vault moved outside Fernanda is a new vault. One moved inside Fernanda is followed, since Fernanda knows both ends of the move (see "Vault folders"). The benefit is that a copied vault folder is simply a second vault, with nothing to collide.

**A file is its `PathKey`.** `Coco::Path` compares paths as written, so a trailing slash, `.` and `..` segments, and letter case make two spellings of one file differ. `Coco::Path` is deliberately not canonical on construction: that would make it impossible to name a path that doesn't exist yet, and would put a filesystem call in a value type. `PathKey` (`core/files/PathKey.h`) is the normalized form every buffer and file operation goes by:

- **Made from the path alone.** `.` and `..` are removed, and the path is written in its pretty form (below). Nothing asks the disk, so a file that doesn't exist yet (a new file, a rename's target) has the key it will have once it does. A relative path gives an empty key.
- **Letter case is compared as the platform's file systems do.** On Windows and macOS, which ignore case by default, keys compare case-folded; elsewhere exactly. Qt reports a path in the case it was written, not the case on disk, so this can't be settled by asking. The path keeps the case it was written in, for display and for file operations.
- **Symlinks are not followed.** A file reached through a symlinked folder keeps a path inside the vault the link sits in, so a folder linked into a vault works as part of it, as in Obsidian. The cost is that a file reachable two ways through a link has two keys, and so two buffers. Obsidian asks for the same thing: link targets "fully disjoint from the vault root or any other symlink targets".
- **Vault roots are resolved through symlinks, once.** `App` resolves a vault's folder (`Coco::Path::canonical`) before it looks for an open `Vault`, so one folder reached two ways is one `Vault`, and every key made under a root starts from the same spelling.

**A path is normalized, not refused.** Every public `Vault` function takes keys. `Vault::contains` asks whether a key is the root or inside it, and creating, renaming, moving, and trashing all answer to it. Because a key is normalized, `<vault>/a/../..` is outside the vault and refused, and `<vault>/a/./b` is simply `<vault>/a/b`, the same file and the same buffer.

- A rename's new name must be a single name.
- A path read from `workspace.json` must be relative and plain before it is joined to a root, so a hand-edited entry can't name a file outside its vault.
- `BufferStore::openModel` doesn't ask which vault a key is in. Which files a window may open is the window's to decide: one inside either of its vaults.

`workspace.json` stores each tab and recent file as a vault label and a path relative to that vault's root: "this" for a file inside the window's vault, "common" otherwise.

**A vault's name is only what it's called** (`vaultName`, `core/vault/VaultName.h`). It's the vault folder's name. A drive's root has none, so it goes by the drive's label, else its letter (`E` for `E:/`), else `Vault`. The label comes first because Windows can give a removable drive another letter each time it's plugged in. The name is always usable as one part of a path, and isn't translated, since it names rescue copies' folders and archives, and a vault's snapshots are found by their names. Identity doesn't change with it: a drive back under another letter is another vault, and its old record shows as missing, named by its letter, since the label can't be read without the drive. Manage Vaults doesn't offer Rename for a vault with no folder name.

**A path written as text is in its pretty form** (`Coco::Path::prettyQString`), in `workspace.json`, in `fernanda.json`, in a `PathKey`, and on screen: the root as the platform reads it (a UNC root keeps its two slashes), then the names, joined by single forward slashes, with none at the end. It is built from the path's own parts, so the platform decides what a separator is; on Linux and macOS a backslash is part of a name. `.` and `..` are kept. Reading the text back names the same path; a Windows device path (`\\?\...`), where `/` isn't a separator, is kept as written for that reason.

## The Common Vault

The Common Vault is a role, not a place: one known vault whose files every window shows in a drawer beside its own, and whose dictionary applies in every vault. Any vault can have the role, or none.

- **`fernanda.json` records it in one key, `commonVaultPath`, with three states.** Absent: the first run hasn't set one up, so it makes `Documents/Fernanda/Common Vault` and sets it. `null`: the user unset it, or its folder went. A path: the Common Vault. Once one has been set up, the user's choice stands, including a choice of none.
- **It is always a known vault.** Setting a path that isn't listed adds a record for it, and `AppConfig` refuses to forget the Common Vault's record: it is unset first.
- **A Common Vault whose folder is gone is unset,** at launch or when Fernanda becomes active, and stays unset until the user sets another. Its record stays, listed as missing.
- **It changes in one place.** `App::setCommonVault_` takes a path, or none. It keeps one `Vault` per folder: a vault open in a window becomes the Common Vault as it is. The old one stays with its window as an ordinary vault, or is disposed if it has none. Then each window is told (`VaultWindow::setCommonVault`):
  - the sidebar's drawer is replaced or removed, and `WorkspaceFile` observes the new one;
  - every view moves its connection from the old Common Vault's `wordsChanged` to the new one's, and takes its words again. Each view is disconnected from the old Common Vault by name, since the old one may be the window's own vault, whose connections stay;
  - every tab is looked at again, as for a moved file: one in neither of the window's vaults closes, and the rest are marked as guests or not.
- **It follows its folder when Fernanda moves it,** as every vault does (see "Vault folders"): a rename in Manage Vaults, or a rename or move from a containing vault's tree. Its `Vault` moves first, so its files are still a Common Vault's when the windows look at their tabs, and its own window, if open, stays open. A trash unsets it.
- **The drawer's title is the Common Vault's folder name.** The header paints only the box glyph (`COMMON_DRAWER_LABEL`), so the name is its tooltip and accessible name, and is painted if the label is switched on. It follows a move and a change of Common Vault.

## Configuration and persistence

All of it but a vault's dictionary is JSON, read and written by stateless free functions (`core/files/JsonIo.h` over `core/files/Io.h`, which writes atomically). A missing or unreadable file reads as an empty object, so callers fall to their defaults.

| What | File | Type | Owner |
|---|---|---|---|
| Known vaults, the Common Vault, session, last-used folders (new vault, import), update settings, the version whose beta warning was muted, interface language, rescue copies made at the last exit and not yet told | `fernanda.json` in the app data folder | `AppConfig` | `App` |
| Per-vault settings | `.fernanda/settings.json`, `.fernanda/appearance.json` | `VaultConfig` | `Vault` |
| The user's custom themes | `Documents/Fernanda/.themes/*.json`, read only | `Themes` | `App` |
| Window and tab layout | `.fernanda/workspace.json` | `WorkspaceFile` | `VaultWindow` |
| A vault's dictionary | `.fernanda/dictionary.txt`, one word per line | `WordList` | `Vault` |
| A vault's writing history | `.fernanda/history/<id>.json`, one per machine | `WritingHistory` | `Vault` |

- **Each config type holds its own defaults.** A missing key falls to the default. There is no chain of fallbacks between vault and app settings.
- **Only set keys are written.** The Common Vault's is the exception: once set up, it is always written, as `null` when unset, since an absent key means the first run hasn't set one up.
- **Config types are plain values, not `QObject`s.** `Vault` announces a settings change with one signal, and saves a moment later so a dragged slider writes once, or at once when a window closes or Fernanda quits.
- **A vault setting changes one way.** `Vault::setConfig` takes the `VaultConfig` setter to call and the value. It announces and saves only if that setter reports a change, so no setting has code of its own in `Vault` to get wrong.
- **Settings are applied from the window's vault.** A Common Vault file in a project window takes the project's settings. A tab can only move within one window family, so a view's settings source never changes.
- **The Microsoft Store version's app data is filed by Windows.** For a packaged app, Windows creates a new file under AppData in the package's own storage, which uninstalling removes, and reads and writes a file already there in place. Once the package's copy of a file exists, it hides the real one. So the Store version uses the downloaded version's `fernanda.json` if it's there before the Store version first writes one, and its own from then on otherwise. Fernanda does nothing about it: `AppDirs` names the same paths in both versions.
- **`ui/UiConstants.h`, `views/ViewConstants.h`, and `core/CoreConstants.h` are not configuration.** They hold values tuned in code and constants shared between classes: in `CoreConstants.h`, the update check's timing, the Git timeouts, the writing history's idle limit, how many closed text buffers the store keeps, and the least delay before a snapshot.

### The known-vaults list

`fernanda.json` holds one array of vaults, each with its path, when it was last used, and whether it is open.

- The last-used time orders the list. Activating a vault's window updates it in memory; it reaches disk at exit.
- The open flag is the session: at launch, every vault flagged open whose folder exists is reopened, oldest first, so the most recent ends up in front. If none qualifies, the vault picker is shown.
- The flag is kept live: set on open, cleared on close. The last vault to close keeps it, and so does every vault open at quit.
- **Records are matched by `PathKey`, and one folder has one record.** A touch, an open, a rename, or a forget finds a folder's record by any spelling. A file with two records for one folder has them merged when it's loaded, and a record renamed onto a folder that already has one is merged with it: the more recent timestamp, and open if either was.
- A record keeps the spelling it was made with until it's renamed. A case-only rename that leaves a vault in place renames its record to the new spelling.
- A record follows its folder when the folder is renamed or moved inside Fernanda (see "Vault folders"). After an outside move it is shown as missing.

`App` derives a display entry per vault on demand (`VaultEntry`: name, missing, open, is-common) and hands the picker and each vault switcher a function that returns the current list, most recently used first. The picker can show it by name instead (`VaultOrder`, kept in `fernanda.json` as `vaultOrder` and written only when it isn't the recent order). The order is the picker's alone, so the picker sorts its own copy and the switchers keep the recent order. "Open" means a window holds the vault. It is not the same as "a `Vault` object exists", which for the Common Vault is true even with no window, and which is why is-common is a separate flag.

### Workspace

`WorkspaceFile` knows where things go in `workspace.json` and when to save. It doesn't know what a page is.

- **Each piece is an opaque blob made by its producer.** Window geometry, the sidebar splitter, the split tree, each file tree's expansion, and the drawer serialize and restore themselves. `WorkspaceFile` only places them.
- **The window translates pages.** `VaultWindow` gives `WorkspaceFile` functions to describe a page as JSON, build a page from JSON, and list and create pop-outs. The split tree calls the first two as it walks, so it never learns what a page is either.
- **A view writes its own state.** Each view type reads and writes its own keys (cursor, scroll, zoom) inside an object the window doesn't inspect.
- **State is captured at save time.** Cursor and scroll are read when a save runs, not tracked as they change. Saves are debounced off layout, geometry, and expansion changes, and forced on window close and at exit.
- **Restore runs before the window is shown,** and observation starts after it, so rebuilding the layout doesn't schedule a save of what was just read.
- **Scroll is applied after first show.** A scrollbar has no range until the view is laid out.
- **Recent files follow the active page.** `VaultWindow` records the file of each page that becomes active, in any of its trees, in a `RecentFiles` list. The list is written at save time and schedules no save of its own; it is restored after the tabs, so restoring them doesn't reorder it. Files gone from disk are dropped when it is written.
- **Every key is declared in `core/WorkspaceKeys.h`.**

## Spelling

```mermaid
flowchart TD
    App["App"] -->|owns| SC["SpellCheckers"]
    SC -->|owns, one per language| C["SpellChecker (Hunspell)"]
    V["Vault"] -->|owns| W["dictionary + ignored words (WordList)"]
    VW["VaultWindow::makeView_"] -.->|hands over| E["TextEditor"]
    E -.->|borrows| C
```

- **One checker per language, shared by every vault.** A dictionary takes a moment and several megabytes to load, so `SpellCheckers` loads one the first time a language is asked for and keeps it. Dictionaries are read from the dictionaries folder in the app data folder, where any pair of `.aff` and `.dic` files is a language. A language must be a single file name, as a path read from `workspace.json` must be plain, so a hand-edited setting can't name a file outside the folder; anything else is treated as not installed. Hunspell reads from disk, so the bundled ones are copied out of the resources at launch, and a file already there is never replaced.
- **A checker's answers never change,** because nothing is added to it after it loads. So it keeps every answer, and the editor can ask about each word in view at every paint.
- **A vault's own words are held apart from the checker.** A checker shared by every vault can't hold one vault's words. `Vault` holds its dictionary (from `.fernanda/dictionary.txt`) and its ignored words as `WordList`s, which apply Hunspell's rule for added words: lowercase also accepts capitals, capitals accept only themselves.
- **The window's vault decides, as for settings.** `VaultWindow::makeView_` hands each text view the checker for its vault's language (none while spellcheck is off) and one combined list: its vault's dictionary and ignored words, and the Common Vault's dictionary, if there is one. It hands them over again on `configChanged`, on `wordsChanged` from either vault, and when the Common Vault changes.
- **Views don't know their vault.** Add to dictionary and Ignore leave the view as signals, which `makeView_` connects to the window's vault.
- **Adding a word reads the file first.** The file, with the word added, becomes the dictionary, so a hand edit made while the vault is open isn't written over. A file that exists but can't be read is never written.
- **One rule judges a word.** `core/spell/Misspelling.h` takes the checker and the combined list, for the underlines and for the context menu. The checker is asked first, since it remembers its answers and most words are in the dictionary. Holding the vault's words apart has a cost that this rule pays: Hunspell accepts a possessive or a hyphenated word by its own rules, from its own words alone, so the rule tries an accepted word's possessive, and a hyphenated word's parts, itself. Add to dictionary and Ignore store a possessive without its 's for the same reason.
- **The default language comes from the system.** A vault that hasn't chosen a language checks the one `VaultConfig::defaultSpellcheckLanguage` gives for the system's locale: British English for English outside the United States, US English in it or with no locale set, and the locale's own name (`uk_UA`) for any other language, installed or not. `VaultConfig` doesn't know what's installed and needn't: a language with no dictionary is shown as not installed and checks nothing, which is better than checking it against another language's dictionary. It is the one default in `VaultConfig` not fixed at compile time, so an unset vault follows the computer it's opened on. A setter that leaves the resolved value unchanged stores nothing, as for every setting, so choosing the language already shown doesn't keep it in the vault.
- **A dictionary Qt can't convert is known without loading it.** `SpellChecker` reads the encoding an affix file declares and tests it with the same converters a checker is built with, so Settings can mark such a dictionary and can't disagree with the checker about which ones work.
- **One rule finds the words.** `core/spell/SpellWords.h` decides what a word is, for the underlines and for the context menu. It is not the word counter's rule: a count wants "e.g." as one word, a spelling check wants its parts.
- **One rule finds web addresses.** `views/text/WebAddress.h` styles a bare address in Markdown and leaves its words out of spellchecking in every file. The editor finds a line's addresses once at each paint, then asks of each word whether it's in one. Looking around each word instead read the same text again for every word, and took seconds on a long line without spaces.
- **Underlines are painted by the editor,** over the text and for the visible blocks only, as search highlights are. Nothing is stored about the text, so an edit needs no bookkeeping: the next paint finds the words again.
- **Styled Markdown skips code and link addresses, and styled Fountain cues and scene prefixes.** The highlighter keeps each line's parse on its block (`TextHighlighter::markdownLineOf`, `fountainLineOf`), and the underlines read it there (`TextEditor::isSpellCheckedIn_`), as do the Markdown panels and link lookups. Qt highlights every block an edit reaches, the lines below a fence included, so a line is parsed once per edit rather than at every paint, and what's painted always agrees with the styling.

## The focus timer

```mermaid
flowchart TD
    VW["VaultWindow"] -->|owns| FT["FocusTimer"]
    FT -->|owns| FC["FocusCycle"]
    FC -->|holds| CD["Coco::Time::Countdown"]
    VW -->|owns| SB["Sidebar"]
    SB -->|owns| B["FocusTimerButton"]
    B -.->|borrows| FT
```

- **The rules are a plain value, given the time.** `FocusCycle` decides which period comes next, when a long break is due, and what pause, skip, and reset do. It holds no clock and no timer: every call that depends on the time takes it as an argument, so `FocusCycleTest` runs whole cycles on made-up times without waiting. It keeps each period as an end time (`Coco::Time::Countdown`), not as ticks counted, so nothing drifts however late it's asked.
- **A period ends only when told to.** `FocusCycle::tick` ends a period that has run out, once, however late the tick comes. Nothing starts on its own.
- **`FocusTimer` gives the cycle the time.** It passes `Coco::Time::epoch()`, and runs a one-second ticker only while a period runs. It announces each change, and a period's end, and decides nothing itself.
- **The wall clock, not a monotonic one.** Whether a monotonic clock counts while the computer sleeps differs by platform. The wall clock counts on everywhere, so a period that ran out during sleep ends on waking, on every platform. Setting the system clock by hand moves the timer; daylight saving time doesn't touch it.
- **One timer per vault window, set from the vault's settings.** The window owns it, so it stops with the window, and two vault windows run two timers. The window gives it new lengths on each `configChanged`, which apply from the next period, and resets it while the setting is off. A `Vault` couldn't own it: the Common Vault's lives on with no window, where a timer would run unseen.
- **The button reads and drives the timer directly.** The `Sidebar` shows it while the vault's setting is on, following `configChanged` itself, so the window never reaches into it. The button repaints on the timer's `changed`, and when a period ends it flashes its own window (`QApplication::alert`). Pop-outs have no sidebar and so no button.

## Writing history

```mermaid
flowchart LR
    TV["TextFileView"] -->|"edits its document"| P["PrimeDocument"]
    P -->|"userEdited: source, word delta"| VW["VaultWindow"]
    VW -->|recordEdit| V["Vault"]
    V -->|owns| H["WritingHistory"]
    V -->|historyChanged| D["WritingHistoryDialog"]
```

- **An edit is measured where it enters the buffer.** Before `PrimeDocument` applies a view's edit to the prime, it counts the words on the prime's lines the removed text sits on; after, the words on the lines the added text sits on. A word never spans a line (`TextCounts`), so the difference is the edit's exact change to the count, a word split or joined at either end included, and it costs the size of the edit, not of the document. The edit is announced once (`userEdited`), after it has reached every view, naming the view document it was typed in.
- **Undo and redo are measured on the whole document,** counted before and after, since what they change isn't known until they're done. They are announced naming the view document that asked for them (see "Undo and redo"). Loading text and replacing it from disk go through other paths and announce nothing, which keeps outside changes, Git's included, out of the history. Undoing a reload is the user's undo, and is counted.
- **The window credits each edit to its own vault,** as it applies its own vault's settings to a file from the Common Vault. Every view of the buffer, in every window, hears each edit. Each view's connection compares the edit's source with its own local document, so an edit typed in a view, or an undo or redo asked for there, is credited once, by the window holding that view, pop-outs included. Nothing depends on which window is active or which view has focus.
- **The rules are a plain value, given the time.** `WritingHistory` keeps, per local date, the net change in words, the gains alone (words written), and the active time: each gap between edits no longer than `WRITING_IDLE_LIMIT_MS`, counted toward the day of the edit that ends it. Every edit is recorded, one that changes no count included, since each is activity. Like `FocusCycle`, it takes the time as an argument, so `WritingHistoryTest` runs on made-up times. The last edit's time isn't saved: each launch starts a new stretch.
- **One file per machine.** The `Vault` reads `.fernanda/history/` when it opens. Its own machine's file becomes the history's own days; the rest are other machines', added into every figure and never written. No two machines ever write the same file, so a sync tool or a Git merge has nothing to reconcile.
- **Only files named as Fernanda names them are read** as other machines': 16 lowercase hex digits and `.json`. A sync tool's copy of a file is named after it ("… (conflicted copy).json"), and counting it would count that machine's writing twice.
- **A damaged file of this machine's is left alone.** Fernanda never writes an empty one, so if its own file is there but reads as nothing (a merge conflict, a hand edit gone wrong), history is off for the session: nothing is recorded, and the file is never written over, so whatever it held is still there to mend. A missing file is no damage: the history starts empty.
- **A machine's file is named by a hash of Fernanda's own ID, keyed by the machine's ID:** the first 16 hex digits of an HMAC-SHA256 of a fixed string of Fernanda's (`HISTORY_APP_ID_`), keyed by `QSysInfo::machineUniqueId`. That is how systemd derives an ID for one application from the machine's (`sd_id128_get_machine_app_specific`), and systemd asks that the machine ID itself never be exposed. The ID can't be recovered from the name, which matters in a vault that may be published. Fernanda's string must never change: every machine's file would be renamed, and its old file counted as another machine's. A system with no machine ID records nothing.
- **Saved on a timer that isn't restarted.** The first unsaved edit starts it and later ones leave it running, so steady typing still saves every 30 seconds. Every exit path saves too. A save writes nothing once the vault's folder is gone, so it can't bring the folder back. Each write is announced (`Vault::fileWritten`), for a Git page showing the vault's repository.

## Git

```mermaid
flowchart TD
    VW["VaultWindow"] -->|owns| GR["GitRepository"]
    VW -->|owns| SB["Sidebar"]
    SB -->|owns| GP["GitPage"]
    GP -.->|borrows| GR
    VW -->|places| DP["GitDiffPage tabs"]
    DP -.->|borrows| GR
    GR -.->|borrows| BS["BufferStore"]
    GR -->|runs, one at a time| G["git"]
```

- **The installed `git`, not a library.** `GitRepository` runs `git` through `QProcess`, asynchronously, and reads its output. Fernanda gains no dependency to build on every platform, and Git's own configuration and sign-in (credential managers, SSH agents) work as they do in a terminal. A machine without Git shows no Git page.
- **One `GitRepository` per vault window, owned by it.** The window decides when to ask: it detects the repository when the vault opens, when its folder moves, and when the window comes forward, which also reads the status again. The Git page reads it again when it shows. So does a file in the repository saved, renamed, moved, or trashed from Fernanda, while the Git page or a diff tab shows: `BufferStore` announces each write of a buffer (`fileWritten`), and the window's own `Vault` each write of its own (`Vault::fileWritten`: its settings, dictionary, writing history, and new files), and the window reads the status on the next turn of the event loop, since a write can come from inside a flush, a status's own included. Only the window's own vault is heard, since those are the writes made from that window; another vault's, inside the same repository, shows when the window next comes forward. A new folder isn't announced: Git doesn't list an empty one. A save runs no `git` while nothing of Git's shows. Two windows over one repository have one each; the repository on disk is the shared state. Nothing runs `git` on a timer, and nothing reaches the remote unless the sync button is clicked.
- **One command at a time, in a queue.** Git locks the index for most commands, so two at once could fail each other. A command's answer is handled whole before the next command starts: one asked for meanwhile, from a slot of a signal the answer emits (a diff tab reading its diff on `statusChanged`), waits its turn, since it could otherwise be the next step of an operation the answer is about to drop. A detection, status, branch list, or remote list asked for while the same kind waits adds nothing. A diff asked for while the same file's waits replaces it; diffs of different files are each answered, since several diff tabs can show at once. A commit, discard, switch, or sync is one operation of several steps: a step that fails drops the rest, and the status is read again either way. A switch to another branch and a discard each start with a status read of their own (see below). One operation waits for another, and `busyChanged` says when one starts or ends, so every control that would start one follows it.
- **Every command runs with `core.fsmonitor` off, `core.quotePath` off, and `--literal-pathspecs`, with no terminal prompt and nothing on standard input** beyond paths passed there. A repository's own config can name a program for `git status` to run as its file monitor, and a vault can come from anyone. Diffs also run with `--no-ext-diff` and `--no-textconv`, for the same reason and to show the file's own lines. Other programs a repository's config can name still run, as they do for any Git client: a clean filter, when a status or a diff reads a changed file, and hooks, when a commit or a switch runs them. On macOS and Linux, `git` runs in a session of its own (`setsid`), with no terminal: otherwise `ssh` asks for a key's passphrase on the terminal Fernanda was started from, where no one is looking. A command that wants to ask something fails rather than waiting for an answer no one can type.
- **Only the network is timed out.** A pull is a `fetch` then `merge --ff-only` with the upstream, as `git pull` is, so only the fetch, like a push, reaches the network and is stopped after `GIT_NETWORK_TIMEOUT_MS`. Neither touches the working tree, so stopping one leaves no file half written. A step that rewrites files is never stopped for time, and a window closing waits `GIT_REWRITE_EXIT_WAIT_MS` for one, against `GIT_EXIT_WAIT_MS` for anything else, before stopping it.
- **Saved first.** Status, commit, discard, switch, and pull each have `BufferStore` save every modified buffer at or under the repository's folder, so Git sees the text on screen. If one can't be saved, the operation doesn't run. A status still does, and reports the file as it is on disk.
- **Autosave and the watcher hold off while Git rewrites files.** A switch, a pull, and a discard can rewrite open files. Just before such a step starts, everything open in the repository is saved again, so Git sees what was typed since the operation was asked for and refuses rather than overwrite it. A save that fails there doesn't stop the step: the buffer keeps its text, and the release below adopts whatever Git wrote. Then `BufferStore` holds the repository's files until the step ends (`holdAtOrUnder`); a discard holds them from just before its first file goes to the trash until it ends. While held, autosave doesn't write them: an autosave landing between Git's write and the watcher's reconcile would otherwise write the old text back over Git's, and the watcher would take that write for Fernanda's own, so a pulled change would be silently reverted. And what the watcher reports about them waits: a discard trashes a file and Git then restores it, and a watcher pass between the two would take the file for deleted and close its tabs. Typing goes on in the buffer meanwhile. When the hold is released, each held file that changed, and each the watcher reported, is checked against disk as the watcher would check it: one Git changed is adopted as an undoable change, so Ctrl+Z brings back what was typed, one gone closes its tabs, and the rest is written as usual. A tab's last view closing writes nothing to a held file either: the buffer stays in the store, shown by no view, and the release takes Git's version in as an undoable change, or writes the typing if Git left the file alone. Writes asked for outright (a window closing, a flush) still happen, since text must never be dropped, but never to a file that's gone, so one can't bring back a file Git removed.
- **A repository Git doesn't trust is offered for trust, never trusted unasked.** Git refuses one owned by another user, since its config and hooks can run programs. Its message is translated, but its last line is the command that would trust the folder, naming `safe.directory` and the folder as Git wants it; `GitSafeDirectory` reads the folder from it. `GitRepository` keeps it (`untrustedFolder`), the sidebar offers the Git page, and the page shows GitHub Desktop's notice and button. Only the button runs `git config --global --add safe.directory`, the one command that writes outside the repository, after which the repository is looked for again.
- **The root is spelled the vault's way.** Git is asked how far up the repository is (`rev-parse --show-cdup`), and the root is made by walking up from the vault's folder. Git's own answer (`--show-toplevel`) resolves symlinks above the folder, as macOS's temporary folders have, and keys made from it wouldn't match the store's, so the save would miss every buffer.
- **Commits leave the index alone.** The checked files are committed with `commit --only`, which takes those paths as they are on disk and leaves what's staged for other files staged and out of the commit. Git itself refuses this kind of commit during a merge. A file Git doesn't track yet is added first, and stays added if the commit then fails.
- **Discarding trashes each file from where it is.** Git keeps no copy of changes never committed, so they go to the system trash first, and the trash records where a file was trashed from: putting it back puts it in the vault. A file in the last commit goes to the trash and Git restores it in place; a file not in it goes to the trash and leaves the index. The hold above keeps a restored file's tabs open while it's missing, and its release takes in the restored text as one undoable change. Each file goes whole or not at all: one the trash refuses is left as it was and named afterwards (`discarded`), and if the trash refuses every file, nothing is discarded. Conflicted files are left out, since discarding one would leave a merge underway that the Git page can't finish. So are submodules: their changes are in a repository of their own, and Git can only reset one to the recorded commit (`submodule update --force`, as GitHub Desktop does), throwing away the edits inside it rather than sending them to the trash. A path that is a folder, as when a folder stands where a deleted file was, goes to the trash whole: `restore` would otherwise delete it, and everything in it, for good.
- **A discard acts on the status as it is when it runs.** The page names the files asked about, by path, and its question can stay up for any length of time while the files change from elsewhere. So the discard's first step is a status read, after everything open is saved, and each file is discarded as that reading has it: one no longer changed is skipped, and one conflicted by then is left out. Decided from an older status, a path could be one Git no longer has, and given it, `restore` restores none of the files, all of them already in the trash. Everything open is saved again just before the first file goes to the trash, so typing since goes there with the rest.
- **One `restore`, then one `rm --cached`.** However many files there are, Git runs at most those two commands, each given every path (`--pathspec-from-file`). The restore goes first: if the window closes between the two, the last commit's versions are back and only new files are left in the index, where the other order would leave the restored files missing. A step that fails after files went to the trash leaves them there, and `discardFailed` says so, so the page can say to discard the files still listed, which finishes: a file that's missing has nothing more to send to the trash. A file already missing, as a deleted one is, doesn't count as sent to the trash.
- **Switching is refused while a tracked file has uncommitted changes,** by a status read as the operation's first step, after everything open is saved, so a change typed a moment before counts. The status the page last showed can be older than that. Untracked files don't count, since Git leaves them where they are on every branch. A new branch isn't checked: it starts where the current one is, so its changes stay as they are. **A pull isn't checked:** Git takes in the commits only when none touches a file with changes, or an untracked file in the way, and otherwise stops before changing anything, so changes elsewhere stay as they are, as GitHub Desktop leaves them. Files a switch or a pull rewrites reach open tabs when the hold is released, as the watcher would bring any outside change.
- **Reading Git's output is plain functions, tested on their own.** `GitStatus` reads porcelain v2 status, `GitDiff` reads unified diffs (each hunk to the line counts its `@@` line gives) and marks the words that changed in paired lines, `GitRemote` reads a remote's address, `GitRefName` fixes a branch name as it's typed, and `GitSafeDirectory` reads the folder from Git's refusal of a repository it doesn't trust. `GitRepository` runs `git` and asks them. `GitStatus` leaves out a folder holding a repository of its own, which Git lists as one untracked entry without looking inside: committing it would record only a pointer to that repository's commit, and discarding it would trash it whole, its history included. A submodule is listed, and marked (`Entry::submodule`), from its record's `sub` field, which starts with `S`. `GitRepositoryTest` runs the real `git` in a temporary folder, with a bare repository standing in for a remote, and reads no configuration but each repository's own.
- **The Git page is a page of the sidebar.** `SidebarPages` is a row of flat glyph buttons over a `QStackedWidget`, as a `QTabWidget` would be without its tab bar: the file tree and the common drawer are its first page, and the Git page is added while the vault's setting is on and the repository is found, or Git refuses to trust it. Its buttons show only while there's more than one page. The `Sidebar` adds and removes the Git page itself, from `configChanged` and `foundChanged`, as it shows the focus timer's button. The window registers the toggle action, for its key and menu item; the `Sidebar` connects it and enables it, since the pages are the sidebar's. The rest of the window works as usual while the Git page shows.
- **A diff is its own kind of tab, not a file view.** `BufferStore` keeps one model per file, which loads, watches, and saves it; a diff is read from Git and never edited, and its file's key is already its text model's. `GitDiffPage` is a plain page, as `NewTabPage` is, carrying its title and its diff mark as any page does, and placed by the same code as a file (`VaultWindow::placePage_`). It reads its diff only while it shows. The workspace drops page types it doesn't know, so diff tabs aren't restored. A diff tab can move to a pop-out, which closes with its window, so the repository it borrows outlives it.
- **Diff tints and change marks are fixed colors,** not palette roles: the palette has no role for added or removed. The diff's tints have an alpha, so they tint a light page and a dark one alike.

## Opening and creating vaults

Divided by who touches vault folders on disk.

| Step | Owner |
|---|---|
| Offer create, open, and the known vaults | `ManageVaults` |
| Gather a name and location | `NewVaultDialog` |
| Create a vault's folder | `ManageVaults` |
| Gather a vault's new name | `RenameDialog`, shown by `ManageVaults` |
| Rename a vault's folder | `App` |
| Offer setting or unsetting the Common Vault | `ManageVaults` |
| Set or unset the Common Vault | `App` |
| Create `.fernanda/` | `Vault`, when constructed |
| Check whether the vault is already open | `App` |
| Construct the `Vault` and its window | `App` |
| Update the known-vaults list | `App` |

**Every source of a vault path arrives at one slot in `App`,** which takes a folder that already exists. The picker creates a new vault's folder before asking. One entry point means a mistyped path from any future source can't silently create a vault.

**Validation in a dialog is advisory; the operation is the authority.** The new-vault and rename dialogs, and Go to File's line under its field, check names as they are typed, to say what is wrong. The folder can still appear or vanish before the operation runs, so the operation's own result decides. Both checks are needed.

**Go to File picks; it doesn't create.** A pick for a file that isn't there yet says so, and `VaultWindow` creates it with `Vault::createFileAt` before opening it. The switcher reads the disk only to ask whether the typed file exists. It never writes. `createFileAt` makes the folders in the typed path, where `createUntitledFile` (Ctrl+N, New file) refuses a missing folder rather than recreate one deleted outside Fernanda.

`ManageVaults` is a modeless window that deletes itself on close, not a modal dialog: it has to coexist with open vault windows, and `App` raises, closes, and reacts to it like any window.

## Actions

Every user-facing command is a `QAction` in its window's registry, keyed by a stable id from `core/app/ActionIds.h`.

- **An id names the thing acted on, never the menu it sits in.** Menus move, and ids will be saved in hotkey settings and shown in a command palette. `document.undo` is named for the document because undo reverses in every view of it.
- **An action is created where it can be performed.** `App` creates Quit and Manage Vaults, connects each once, and hands every window the set. A window adopts them to show them and to bind their shortcuts. It never forwards a "triggered" signal.
- **Every action is added to its window,** so its shortcut works with the menu bar hidden. The menu bar only displays.
- **An action that changes a setting changes it through the `Vault`.** Toggle Menu Bar calls `Vault::setConfig` rather than showing or hiding the bar, and the window applies the setting on `configChanged`, so the setting is the only record of the bar's state, and it's saved. A settings page sets its controls from the config once, and the dialog is hidden between uses, not rebuilt, so a control whose setting an action also changes follows `configChanged` itself: the Appearance page's menu bar switch. Toggle Menu Bar, its menu item, and the switch aren't built on macOS, where the system owns the menu bar and Cmd+M is Minimize; the setting is still read and saved there, so a vault synced from another computer keeps it.
- **Sharing one action between windows is safe.** A window shortcut fires only in the active window.
- **An action a window can't carry out is connected by the window that can.** `tab.back` and `tab.forward` are minted by `BaseWindow`, so a pop-out has them, but only `VaultWindow` can build the pages they step to. It connects its own and each pop-out's as it wires the pop-out, reading them through `BaseWindow::action`, which is public for this. Nothing is forwarded.
- **The editor's context menu has its own Undo and Redo,** which ask that editor's own view (`TextFileView::undo`). The window's actions mean "undo in the active pane", which would be the wrong view, and the wrong document, for an editor that isn't active.
- **Clipboard and selection commands follow keyboard focus.** The `text.` actions (cut, copy, paste, delete, select all) act on the text widget that has focus, the editor or a text field, and on nothing else. A menu doesn't take focus, so from the Edit menu they reach the field the user was in. Their keys are not bound to the window: every text widget handles them itself, and a window binding would fire only when something else had focus, taking Del from the file tree. The menu shows each key as a hint that binds nothing.

## Checking for updates

Fernanda tells the user about a newer release and links to it. It doesn't download or install anything; see [Future.md](Future.md) for why.

- **The decision is apart from the request.** `core/dist/UpdateCheck.h` holds free functions, tested in `UpdateCheckTest`: Semantic Versioning precedence, and the newest release in GitHub's list that is newer than the running version. `Updater` fetches the list and asks. Versions are compared by precedence, never as strings or by the order GitHub lists releases in.
- **A release's version is its tag.** `release.yml` requires the tag to be "v" plus `VERSION_FULL_STRING`, so the tag alone says whether a release is a prerelease. A prerelease build is offered prereleases; a stable build is only if `STABLE_BUILDS_SEE_PRERELEASES` says so.
- **One `Updater`, owned by `App` and handed down.** `App` passes it to each `VaultWindow`, which passes it to its settings dialog and its pop-outs. The General page and every window's status-bar notice read it and follow its signals directly. `App` saves its two settings, whether it checks on its own and which version's notice was dismissed, to `fernanda.json`.
- **The installer sets the default for checking on its own.** The Windows installer's "Check for updates automatically" box, when unchecked, writes `install.ini` beside the executable. `AppConfig` reads it as the default for that setting, and writes the setting to `fernanda.json` only when it differs from that default. The installer runs elevated, for every user, so it records the choice for the install rather than editing anyone's `fernanda.json`: a per-user path, resolved under elevation, names whichever account approved it, and the file would need merging, not overwriting, on an upgrade.
- **The General page follows the `Updater`'s signals.** Its settings are `App`'s, shared by every vault's dialog, so it can't seed its controls once as a vault page does.
- **An automatic check that fails is only logged,** and the state goes back to what it was. A check the user asked for reports why it failed. One check runs at a time.
- **The notice's click belongs to `VaultWindow`.** It wires the notice in its own status bar and in each pop-out's: dismiss the notice, which hides it in every window, and open the vault's settings on General.
- **The Microsoft Store version never checks.** The Store updates it, and allows no other way to update. `Msix::runsFromPackage()` (`core/dist/Msix.h`) asks Windows whether the process has a package identity. When it does, `App` never starts the `Updater`, so its state stays unchecked and no notice can show, and the General page shows the version without the update controls. The setting in `fernanda.json` is left as it was, so a downloaded version sharing the file keeps its choice.

## The Microsoft Store package

The Store sells an MSIX package, which Partner Center signs on submission. `.github/scripts/BuildMsix.ps1` builds it from a deployment (the exe and what `windeployqt` put beside it), with the manifest template and the images in `.github/msix/`.

- **The release builds it in a job of its own.** The `windows` job uploads its deployment, and the `msix` job packages it. The release doesn't wait for `msix`, so a failed package never holds it up, and re-running `msix` alone packages the exe that was released.
- **The package is submitted by hand.** It stays on the release's run as the `windows-msix` artifact, and is uploaded to a new submission in Partner Center, which keeps the price as it is set there. It isn't attached to the GitHub release: it's unsigned until Partner Center signs it, and Windows won't install an unsigned package.
- **Each version goes to the Store once.** The Store takes only a higher version, written `Major.Minor.Build.Revision` with the revision 0. `BuildMsix.ps1` writes Fernanda's version there as `Major.Minor.Patch.0`, so a prerelease label has no place, and a prerelease and the release with its numbers would be one version. `release.yml` decides which releases get a package: every stable release, and before 1.0, a prerelease whose label ends in `.0`.
- **The C++ runtime is in the package,** beside the exe, rather than taken from Microsoft's runtime package. Windows looks for a DLL beside the exe first, so the runtime is the one Fernanda and Qt were built against, not whichever version the machine has.
- **The images have one index.** Windows chooses each image's size from `resources.pri`. `makepri`'s default configuration puts each scale in an index of its own, for the separate resource packages of a bundle; a single package reads only `resources.pri`, so `BuildMsix.ps1` removes that part of the configuration.
- **The identity never changes.** The manifest's `Identity` and `PublisherDisplayName` are the product's in Partner Center. The Store matches every submission to the product by them, and Windows files the app's data under them.

## Translations

Every user-facing string is wrapped in `tr()` where it is used, in a class with `Q_OBJECT` (or in `QCoreApplication::translate` with a named context, where there is no such class). `lupdate` files each string under its class's name, and that is the context it is looked up in at run time.

- **The catalogs are embedded.** `qt_add_translations` builds a `.qm` file from each `.ts` file and embeds it under `:/i18n`, beside Qt's own `qtbase_<lang>.qm` from the Qt install. Every platform loads them from the same place, and nothing is installed. `APP_LANGUAGES` in `CMakeLists.txt` lists the languages; `Translations` finds them at run time by looking in `:/i18n`, so there is no second list.
- **English has a catalog too.** `Translation_en.ts` holds only plural forms, so that `tr("%Ln word(s)", nullptr, n)` reads "1 word" and "2 words".
- **Translators are installed before any text is made.** Text is set once, as each widget and action is built, so `App::init` loads `fernanda.json`, installs the translators, and only then builds its actions and windows. For the same reason a new language setting takes effect at the next launch.
- **Relaunch is Quit, then a new process.** The General page's Relaunch triggers an `App` action that quits by the usual path (so every window closes and saves, and a failed save asks before its window closes) and marks the quit as a restart. `main` starts the next copy only after `App` and its single-instance guard (`Coco::StartCop`) are destroyed: a copy started while the guard still listens would hand itself to this one and exit. An AppImage restarts from the path in `APPIMAGE`, since the folder it runs from is unmounted when it exits.
- **The language is the setting, or the system's.** `Translations::pick` takes the saved setting if it is available, otherwise the first of the system's preferred languages that is, otherwise English. Numbers and dates follow the system's regional format regardless; only text follows the language.
- **`lupdate` is a manual step.** It rewrites the tracked `.ts` files, so it isn't part of the build; see "Translations" in [CodeStyle.md](CodeStyle.md). `lrelease` is, so a `.ts` change reaches the app on the next build.

## Dialogs and event loops

A dialog run with `exec()` spins a nested event loop on its caller's stack. If the caller is destroyed inside that loop, the return lands in freed memory.

- The settings dialog is window-modal and opened without `exec()`: Quit can be triggered from inside it and deletes its window.
- The licenses dialog is window-modal over Manage Vaults, opened without `exec()`, and deletes itself when closed.
- The writing history dialog is modeless, opened with `show()`, and deletes itself when closed. Its window owns it, so it stays above that window and closes with it, and holds one at a time: either window's word counter brings the open one forward rather than making another.
- Go to File, the non-UTF-8 warning (`LossyOpenPrompt`, asked from inside `VaultWindow::makeView_`), and the save-failure question on a window close, with its follow-up when copies can't be made (`VaultWindow::askToCloseWithCopies_` and `showRescueFailure_`, from inside `closeEvent`), use `exec()`, and are application-modal so that no other window can close their host meanwhile: Quit from another window can't reach `App` while one is up.
- The other dialogs run with `exec()` (the new-vault and rename dialogs, the file tree's delete confirmation) set no modality of their own, so `exec()` makes them application-modal, with the same effect.
- **The vault-folder check waits while a nested event loop runs.** Modality blocks input, not activation, and `App::checkVaultFolders_` runs when Fernanda becomes active and may close a window. A window closed inside a nested loop (a dialog's `exec()`, a drag) is deleted with that loop still on its stack, since a deferred delete runs in the loop it was posted from, and its children go with it, a dialog on the stack included. So while `QThread::loopLevel()` is above 1 the check only marks itself pending, and runs on the next focus change (`focusWindowChanged`), which a closing dialog brings. If that change arrives while the dialog's loop is still unwinding, the check waits for the next activation instead. A dialog opened with `open()` runs no loop of its own and holds nothing up.
- The Git page's confirmations and failure messages and the New Branch dialog are opened with `open()` and delete themselves when closed.
- **What the app says at launch belongs to no window.** The beta warning (`BetaAlert`) and the message about rescue copies made at the last exit (`RescueNotice`) have no parent, so they have the system's colors, as Manage Vaults does, and Qt centers them on the screen. Over a vault's window, they were centered on the size it had before it was maximized, which Qt still reports at launch.
- **A message box meant to block every window is shown with `show()`, not `open()`,** which always makes it window-modal, and so blocks nothing when it has no parent. `BetaAlert` and `RescueNotice` run no loop either way. A rescue message can come from inside a tab's close or the watcher's reconcile, and starts no loop there.
- No dialog is shown while a window is being constructed. Workspace restore, which runs then, refuses a file that would need a prompt.
- The settings dialog has no default button. In a `QDialog` every push button is auto-default unless told otherwise, so one would become the default, take the accent, and be pressed by Enter anywhere in the dialog. `SettingsPage::addRow` turns auto-default off for every button in a row's control, so a page's buttons need nothing of their own.

## Painting

### The style

`Ui::Style` draws every standard control. It is a `QProxyStyle` over Qt's Fusion, and `App` installs it for the whole application before any window exists, so it replaces whatever a `-style` argument asks for.

- **Fusion on every platform.** Fernanda looks the same everywhere, and Fusion draws every control from the palette alone. The palette is what carries a vault's themes and follows the system's light or dark mode (see "Themes"), so everything Fusion draws does too, on Windows 10 as well.
- **Shapes in the style, colors in the palette.** The style decides shape, spacing, and which palette color goes where; it introduces no colors of its own, apart from the menu's shadow, which is black at a low alpha, and the current line's band, which it puts in the palette for the editor to read. A shade the palette has no role for (a hover, a selected row, a divider) is the palette's text color at a low alpha, a wash, so it lands right over any background, light or dark.
- **Every number the style draws with is a knob** in `ui/UiConstants.h`, prefixed `STYLE_` and grouped by what it shapes. Layout values that belong to a widget rather than the style (the tab height, the margins around the sidebar's footer) sit with that widget's other constants.
- **A widget that paints itself uses the style's drawing, not a copy of it.** One that should look like a flat button asks the style for a tool button's panel through `ui/widgets/ButtonWash.h`. One that fills a shape of its own takes the color from `Style::buttonWash` or `Style::divider`, or mixes it from palette colors with `Colors::blend` (`ui/widgets/Colors.h`).
- **Every one-pixel line is drawn by `Style::drawHairline`**: splitter handles, the marks between tabs, menu separators, the collapsed drawer's edge, and the settings rules (`SettingRule`). It draws the line a whole number of device pixels thick, the scale rounded down and at least one, as browsers draw a 1px border, centered on where the line goes. A line one logical pixel thick, filled or drawn with a pen, is 1.25 device pixels at 125%, and Qt, drawing without antialiasing, fills the device rows whose centers fall inside it: one row or two, depending on where the line lands. Lines meant to match came out in two thicknesses at any fractional scale. A band a whole number of rows thick covers exactly that many, wherever it lands. A rule is a widget one logical pixel thick with the line down its middle, so the line stays inside the widget's clip, which Qt also rounds to whole device pixels.
- **A divider that lights up is painted thicker, never laid out thicker** (`ui/widgets/Splitter.h`). At a width of one pixel, `QSplitter` makes the handle five wide to the mouse, over the widgets beside it, and masks its painting to one. Lit, `Splitter`'s handle opens the mask to the thicker line. It can't stay open: a widget lying over the editor would stop Qt scrolling the text by moving pixels. Before the mask narrows again, the handle repaints at once, since Qt doesn't draw an opaque widget again where only a mask has uncovered it. Every splitter the user can drag is a `Splitter`.
- **A combo box's drop-down list is drawn as a menu.** Fusion has Qt fill the list's window with the menu panel, so the style treats that window as it does a menu's: see-through and frameless (`polish`), its frame the menu's shadow margin and border, and wider than the box on each side (`STYLE_COMBO_POPUP_OVERHANG`) so the rows' text lines up with the box's. The window's class is private to Qt, so `Style` knows it as a popup whose parent is a combo box that can't be typed in. A combo box is also `STYLE_FIELD_H_PADDING` wider than Qt would make it: Qt's own allowance after the text follows the scroll bar's width, which Fernanda's thin scroll bars leave at nothing.
- **Checkboxes and framed text boxes are the style's.** A checkbox, a `QCheckBox`'s or an item view's, is a rounded square, filled with the accent when it's on. A framed `QPlainTextEdit` or `QTextEdit` is drawn as a field is, its text far enough inside to clear the rounded corners; the text editor and the diff are frameless, and untouched. It keeps the accent whether or not its window or its list is active, as everything accented does.
- **A widget that moves under a still pointer has its hover brought up to date** (`ui/widgets/HoverSync.h`). Qt works out which widget is under the mouse only when the mouse moves, so a widget that moves or resizes beneath it, or was disabled as the pointer passed, keeps a wash it shouldn't, or lacks one it should. `HoverSync::sync` hands the window a mouse move at the pointer, so Qt sends the Enter and Leave events a real move would; setting the under-mouse flag by hand would leave Qt's own record behind, and a widget it never saw entered would never be sent the Leave that clears it. `HoverSync::follow` does this whenever a widget moves, resizes, or is enabled or disabled within its parent: the Git page's branch and sync buttons. The Common Vault drawer's header moves with its drawer, not within it, so the drawer calls `sync` itself.
- **A scrollable item view keeps its hovered row in step while a scroll bar is dragged** (`HoverSync::followScrollBars`). An item view hovers a row only when its viewport is sent a hover event. While a scroll bar is dragged, the scroll bar has the mouse, so the viewport is sent none, and the view re-hovers only when it scrolls, and only with the pointer over it. A pointer moved off the rows without a scroll, or let go outside the view, would leave a row lit. `followScrollBars` watches the view's scroll bars and, on each move with a button held, sends the view the hover a real move would (`syncView`, or `clearView` when the pointer isn't over the viewport). Every scrollable item view calls it where it's set up: the Git changes list, the file trees, Go to File, Manage Vaults, and the settings nav
- **In a list, an item's text keeps the tree's margin from an icon before it.** A list's text otherwise keeps the list's wider margin from whatever is before it, which leaves a name well away from its icon. Its outer margin is unchanged, so an icon lines up with the other rows' text. After a checkbox, a row's text starts as far from it as a `QCheckBox`'s label starts from its box, which `Style` asks of itself, so a list's checked rows line up under a `QCheckBox` above them, box under box and text under text, as the Git page's rows do under its check-all box.
- **In a light palette, the window color is moved toward the page's**, in `Style::polish(QPalette&)`. Qt passes the application's palette through it whenever it builds one, including after a light or dark switch.

### Following the palette

- Icons are Lucide SVGs, rendered and tinted through `ui/widgets/Glyph.h`. Each consumer keeps a small cache keyed on everything that affects the render, and asks it for the glyph each time it paints, so a new palette re-renders it.
- **Glyphs are drawn four times larger and scaled down** (`Glyph::render`). Lucide's stroke is a twelfth of the glyph, so a 12-pixel glyph at 100% scale has a 1-pixel stroke, and Qt draws lines that thin with a separate stroker that puts them half a pixel off, spreads each evenly over two pixels, and drops round caps: an X or a chevron comes out lopsided. Drawn larger, every stroke goes through the ordinary stroker, and scaling down averages each block into the coverage the glyph has at its own size. Two alternatives were tried and rejected. Shifting the drawing half a pixel does nothing for diagonals (it moves them along themselves) and blurs the glyphs whose lines fall on odd units, such as the pin and the vault mark. Drawing a glyph one pixel smaller, so its middle lines land on pixels, sharpens a + or a chevron and blurs a file or folder. No one glyph size is sharp at every scale either: a + at 12 is soft at 100% and sharp at 125%, at 13 the reverse
- **Anything rendered once keeps the colors of the moment.** A widget that holds a rendered glyph (a tab's icon) renders it again when its palette, its style, or its window's activation changes. This is why a page carries which glyph marks its tab, not a rendered icon.
- **A palette change reaches a parent before its children.** A widget reacting to its own palette change reads its own palette: a child's still holds the old one.
- Colors come from palette roles, each named by a constant in `ui/UiConstants.h` (or `views/ViewConstants.h`, for the editor and zoom parts), so a tint can be changed in one place. A fixed color is an exception, for something no role means (an error, a line added or removed) or something that must look the same whatever the theme.
- The tree model carries no icons. The tree's delegate and view paint the glyphs, extension labels, and chevrons, which keeps the model free of GUI types.

### Themes

A vault's themes and accents (`VaultConfig`) become two palettes per window, made by the free functions in `ui/ThemePalettes.h` and set by `BaseWindow::applyPalettes_`: the window's on the window itself, and the editor's on each pane's pages, header, and current tab (`TabPaneLeaf::setEditorPalette`). Nothing else in the app knows about themes; a widget reads its palette.

- **One order for each part's accent** (`ThemePalettes::accent`): the vault's choice, the custom theme's, the system's. Neither part takes anything from the other.
- **A palette holds only what was chosen.** Qt fills in the rest from the widget's parent, then from the application's palette. So a window on System with no accent chosen has an empty palette, and Qt keeps it current by itself. An editor's palette always sets its accent, since one left unset would come from the window. An editor on System in a window that isn't sets every color, for the same reason, and is made again when the application's palette changes.
- **Light and dark are Fernanda's own palettes,** in the colors Qt uses on Windows. Qt has one light or dark mode for the whole application, and two vaults, or one window's two parts, may differ.
- **A palette stops at a window unless told otherwise.** `Style::polish` sets `Qt::WA_WindowPropagation` on every window with a parent, so dialogs and menus take their vault's palette and follow a change while open. Fonts pass down the same way, so a menu opened on the page, or on text with a font of its own, is given the window as its parent. Tooltips are left out, and keep the system's.
- **A combo box's list needs its colors set outright.** Qt gives the list the application's palette whenever it makes the list or a palette changes, and its rows take the application's menu colors over any the list only inherits. `Style::eventFilter` gives the list its combo box's palette with every color marked as set.
- **A title bar is matched by asking Windows** (`ui/windows/TitleBars.h`), since Qt colors every one for the application's mode. `App` makes `TitleBars` on Windows alone. macOS and Linux title bars are left alone.
- **The accent is one color, and its shades are Fernanda's** (`ui/widgets/Accent.h`). Windows offers lighter and darker shades beside its accent, and Qt uses one of them, which a color chosen in Settings wouldn't have. Fernanda reads the color itself, and works out the faded, hovered, and pressed shades and the black or white of a label on it from any accent alike. `Accent::apply` sets the three roles that hold it: `Accent` at full strength, `Link` the same, and `Highlight` faded, since Qt draws selected text from that. The accent is the same in an active and an inactive window.
- **`Themes` holds the custom themes** (`core/app/Themes.h`): the shipped ones, compiled in from `resources/themes/`, with the user's from `Documents/Fernanda/.themes` over them by name. It watches the folder and announces any change, and each window makes its palettes again. A file with neither section usable keeps what it last gave, so an editor caught halfway through a save doesn't flash the window back to System. The folder is made only when the user asks to see it. One made by hand while Fernanda runs is read, and watched, once they do.
- **A theme file sets a few colors, and the rest are worked out** by moving the background toward the text (the `THEME_` strengths in `ui/UiConstants.h`). A theme can't leave a control half colored, and a new control needs nothing from the theme files already made.

### PDF pages

`PdfPageView` lays out, renders, and paints a PDF's pages itself, from Qt PDF's `QPdfDocument` and `QPdfPageRenderer`. `PdfFileView` holds it as `TextFileView` holds its editor, and keeps the zoom state, the saved state, and the load-failure message.

- **The layout is QPdfView's:** 6 px around the pages and 3 px between, and 100% at the primary screen's logical DPI. Saved zoom factors and scroll positions from before mean the same place.
- **Fit to width can't chase the scroll bar.** The pages are laid out for the viewport's full width, and again a vertical scroll bar narrower if they're then too tall for it. The choice turns only on the full-width layout, never on whether the bar is shown, so a bar showing or hiding (which `QAbstractScrollArea` does after the layout, in a queued call) can't change it.
- **One render request out per page.** A page whose render was asked for at another size, or is in old colors, is drawn as it is, scaled, until its new render lands, and asked for again only then. A render is judged by the size it was asked for, not the image's own, so a page PDFium can't render isn't asked for again on every paint. During a resize, the renderer works on what's on screen, never on a queue of sizes already gone. A render answering any other request is dropped; a reload replaces the renderer.
- **Pages are recolored, not drawn in other colors.** The view's palette is the editor theme's, so it says whether a page is dark and what the theme's colors are. It doesn't say whether those are a custom theme's, which a page takes only if the vault asks for them, so `PdfFileView` works out from the vault's settings whether a light page is recolored, and whether a dark one takes the palette's colors or the regular dark ones. PDFium renders as it always does, and each render is recolored on a pool thread (`QtConcurrent`) before it's kept (`PdfRecolor`). The continuation belongs to the view, so it's dropped if the view is gone. Every pixel is recolored, pictures included: Qt PDF says nothing of where a page's pictures are. A change of palette, or of the setting, makes kept renders stale only when the pages' own two colors change, so a palette that changes nothing on the page has nothing rendered again.
- **A zoom or a resize holds a spot.** The point a zoom is anchored on, or the top of the view for a resize, is turned into a page and a place on it, as fractions of the page, before the new layout, and scrolled back under the point after. At fit to width, a resize resizes every page, so without this the view would drift to another page.

## Coming from Hearth

Fernanda is the successor to [Hearth](https://github.com/fairybow/Hearth) and reuses parts of it. Most differences follow from two decisions: no off-disk buffers, and one kind of workspace.

| Hearth | Fernanda |
|---|---|
| `FileService`, one map of buffers | `BufferStore`, one map for every vault and window |
| `FileMeta` | `PathKey`. Title overrides and on-disk checks existed for unsaved files and are gone |
| `TabWidget` | `TabPaneLeaf` |
| A flat row of splits | `TabPaneTree`, nested in both directions |
| Services, a bus, commands, hooks | Direct calls between known objects, and Qt signals from the object that owns the fact |
| Tiered settings | One config type per scope, no inheritance |
| Views set up in a second phase | A view builds its widget in its constructor and hands it to the base |

## Rejected approaches

Each of these was built or seriously considered. They are recorded so they aren't tried again without new information.

- **An id stored in the vault folder.** Built, then removed. It survives a moved folder, but a copied folder carries the same id, and telling a copy from a move needs a registry to arbitrate. Path identity is simpler and is what Obsidian does.
- **A file system model per tree view.** Qt's model works until a folder is renamed, moved, or deleted on Windows; see "The vault tree model".
- **Releasing and reloading the tree models around each folder operation.** A workaround for the above. Every tree collapsed and re-expanded on each operation, and the model became replaceable under the views.
- **A conflict banner for outside changes.** Built, then removed. It could only appear when a buffer was modified at the moment an outside change landed, which frequent saves make rare, and the reload is undoable anyway.
- **A one-time "ignore the next change" flag for the vault's own writes.** On a platform that sent no change event, the flag stayed set and swallowed the next real change. A hash of what was written can't be used up.
- **A save timer per buffer.** One pair for the whole app coalesces just as well.
- **Buffers kept by each `Vault`, and a file named by its vault and a path inside it** (`FileRef`). Built, then replaced by the `BufferStore` and `PathKey`. A file inside two vaults (nested vaults, or a project vault containing the Common Vault) had a buffer in each: each autosave came back to the other as an outside change, reloaded as an undo step, and a rename or delete in one vault discarded the other's buffer with up to three seconds of typing.
- **Following symlinks for every key.** A folder linked into a vault would have had keys outside the vault: its tabs marked as guests, dropped from `workspace.json`, and its files refused by the vault's own operations. Only vault roots are resolved; see "Identity".
- **Releasing only the acting vault's tree watches around a folder operation.** Another vault's window that had listed a folder inside the entry kept a handle on it, and the operation failed on Windows. And left to re-list on its own, that tree collapsed the moved folder.
- **Refusing a folder operation that would take another open vault's folder.** It would have kept every `Vault`'s root fixed, but a vault folder moved from inside Fernanda would then be stuck, where one moved in a file manager is simply handled.
- **Closing a vault whose folder was moved from inside another vault,** as for an outside move, and opening it again from its new place. Built, then replaced by following it. A settings change saved in the half second after it was lost, written to the old place, and the Common Vault needed a second `Vault` at the new place and its own rules. Fernanda knows both ends of its own moves, and every window holds its vault by pointer, so moving one `Vault`'s root, and having the copies of it follow, keeps everything else as it was.
- **A `PathKey` that updates itself when its folder moves,** so that whatever holds one follows a move without being told. A key is a value, copied into hash keys and lists, and a hash can't have its keys change under it. So its holders would still need telling. Each long-lived holder of a path follows a move itself instead (see "Vault folders").
- **A Common Vault at a fixed place, recreated empty when its folder went.** Built, then replaced by the role. A moved or renamed Common Vault left its files behind as ordinary files and a new, empty folder in its place. A case-only rename on Windows and macOS was re-spelled for the session but reverted at the next launch, and two spellings split its record in two. Recreating needed a settings and dictionary reset of its own.
- **Refusing to rename, move, or trash the Common Vault's folder from inside Fernanda.** Considered when the fixed-place rules had grown unwieldy. Every `Vault` would have needed the Common Vault's root to refuse with, and outside moves would still have needed handling. A role that follows its folder, and is unset when its folder goes, was simpler.
- **A window re-sending the Common Vault's `wordsChanged` to its views,** so that a change of Common Vault would be one reconnection. Built, then replaced: it was a signal relay, against the principle. Each view connects to the Common Vault directly, and the window moves those connections when the Common Vault changes.
- **One writing history file per vault, written by every machine.** Two machines syncing the vault would each write it, and a sync tool or a Git merge would have to reconcile the two, or keep one and drop the other's days. Scrivener's writing history, kept in one synced project, is reported to lose whole days this way. With a file per machine, each is only ever written by one.
- **A machine's ID as its history file's name.** systemd asks that the machine ID be treated as confidential and never used directly, and a vault's `.fernanda` folder may be published with it. The name is a hash keyed by the ID instead.
- **Crediting an undo to the active view of the active window.** Built, then replaced. An undo named no view, so each view's connection had to judge whether the undo was its own, which held only if whatever asked for it also made its window active and its view focused. A context menu opened on a window in the background, as macOS allows, would have matched no view. The view that asks now names itself.
- **Announcing a vault's own writes through `BufferStore`,** so that every window would hear them. Considered for the Git page's refresh. The store keeps buffers, and a vault's settings, dictionary, and history aren't buffers; the vault announces its own writes, and its own window hears them.
- **Keeping a tab's earlier pages alive, hidden, as its history.** It would have kept everything about a page (a find bar's search, say) and undo without the store's help. But hidden pages would be found by every search of a window's views, each holding its own copy of its file's text, and a drag would carry a stack of widgets. An entry is data instead (see "Tab history").
- **History entries holding their buffers alive.** A count of holds beside the count of views would have tied a buffer's lifetime to tabs' histories. The store keeping the last closed text buffers does the same for history and for files closed and reopened, and leaves the history as plain data.
- **Comparing archives by modified time.** Built, then replaced by comparing contents. A zip keeps an entry's time in local time, to an even second, so a quick edit that kept a file's size was missed, and a time a zip reads back wrong (the hour repeated when daylight saving time ends, a year before 1980) made every snapshot new, pushing out the vault's real history.
- **A base class for PDF and image buffers.** They share one member.
- **QPdfView for PDFs.** Its rendering, page cache, and layout are private, and it fills every page with a fixed white, so it couldn't show a page in other colors. A resize at fit to width threw away every rendered page, so pages flashed white, and a page rendered at an old size could be kept as current. Links to other places in the document scrolled only to the top of their page, and web links went nowhere.
- **Inverting a PDF view's colors after it paints,** by drawing white over it in the difference blend mode. Every color comes out as its opposite (red as cyan), the page turns black rather than the dark theme's background, and it depends on the order QPdfView paints in.
- **A graphics effect on a PDF view,** recoloring the whole viewport as it's drawn. Every pixel would be recolored on every frame while scrolling, on the GUI thread.
- **Recoloring PDF pages on the GUI thread.** Built, then moved to a pool thread. A large page took around 13 ms in a release build and 90 ms in a debug one, all of it time the window couldn't respond.
- **A placeholder buffer for empty tabs.** An off-disk buffer by another name.
- **A separate object tracking views per buffer.** The buffer already is that record, and the store's map already is the registry.
- **A central table of hotkeys consulted when actions are created.** A window created before a rebind would keep its old keys either way. Defaults stay where each action is created, and a rebinding layer will walk each window's registry.
- **A table of settings in `VaultConfig`** (rows of key, type, default, and range, read by key). It would remove the per-setting getter, setter, and read and write lines, but callers would lose typed getters like `config.lineNumbers()`, and the file as it stands is long but plain.
- **Search highlights as the editor's extra selections.** Qt checks every extra selection against every paragraph and line it paints, so the cost grows faster than the number in view, and a single letter matches hundreds of times on a screen of prose. The editor paints one rectangle per visible match itself.
- **`QTextDocument::find` for search.** It builds a cursor per match and took a hundred times as long as searching each line's text directly, on a common word in a long file. The search runs on every keystroke in the find field.
- **A focus timer in a window floating over the desktop.** Wayland lets an application neither place its windows nor keep one on top, macOS hides a tool window while the application isn't active, and on Windows it covers other programs. The button lives in the sidebar instead.
- **Focus timer settings kept for the whole app, with one timer.** One timer would need one set of lengths, and with two vaults open there's no good answer to whose. Per vault, the settings work like every other vault setting. See [Future.md](Future.md) for one timer as a possibility.
- **`QSettings`.** The app-level data is structured, the vault files are meant to be read and diffed, and INI-style settings are what grew Hearth's tiered settings.
- **A process-wide pixmap cache for icons.** A global store, against the no-singletons rule.
- **Each platform's own style.** The Windows styles draw parts of themselves in colors of their own rather than the palette's, and Windows 10's has no dark mode. Fusion draws from the palette alone, so one style follows light and dark everywhere.
- **One accent color for the window and the editor.** Built, then replaced by one for each. With the two themed apart, one color had to read on two backgrounds, and a dark green that suits a green window is lost on a black page. Letting the editor's theme set its own and fall back to the window's was built next, and had the same trouble wherever the fallback was used: a Dark page in a green window still got the green. With no fallback between the parts, there is one rule to learn.
- **Setting Qt's color scheme for Light and Dark** (`QStyleHints::setColorScheme`). Considered. It's one mode for the whole application, so two vaults couldn't differ, nor a window and its editor.
- **Compound edits opened on the buffer** (Hearth's way of grouping a typing helper's steps into one undo). An edit block in the view already arrives as one edit.
- **An event filter for the typing helpers** (Hearth's `KeyFilters`). The editor already overrides its key handling, so offering the key there first is one call and keeps the order with Qt's own handling plain.
- **Painting selection handles on an overlay widget.** Hearth's approach. The overlay had to be realigned with the editor on every update; painted by the editor, the handles scroll with the text.
- **A Move Vault command** (Obsidian's, in its vault switcher), moving a vault's folder somewhere the user picks. Built, then removed: on Windows, programs outside Fernanda that hold a handle inside the folder stop it being moved, even right after launch. A vault's folder moved from the file tree of a vault that contains it is followed instead (see "Vault folders"), and one moved in a file manager is opened from its new place. See "No Move Vault command" in [Features.md](Features.md).
- **Backups in a folder per vault, found by a `vault.json` in it, and followed when the vault moved.** Built, then removed. Every lookup read every folder's record, every move Fernanda made had to rewrite one, and a closed vault renamed from Manage Vaults left its record behind anyway. A tag made from the path needs nothing stored, and leaves a moved vault's older snapshots for the user to keep or delete.
- **Backups made on request counted toward the number kept.** Built, then replaced. A backup the user chose could be pruned by the next automatic one, which is the loss Scrivener's users report of its number to keep. Snapshots, made on a schedule, are pruned; backups never are.
- **Comparing file times with the time in an archive's name.** Built, then replaced. The name keeps whole seconds, so a file saved in the second before the archive read as newer, and a sync that keeps a file's time from another computer wrote an older time that read as unchanged. A match with each entry's stored time catches both.
- **A flag set on every change to a vault, for "nothing changed since the last backup".** Considered. Every way a vault changes (a save, a create, a rename, a delete, an outside change) would need to set it, and one missed would refuse a real backup. The check snapshots already use needs nothing new.
- **Rescue copies flat in their folder, with a list of where each came from.** Considered so that no copy's place would depend on which vaults were open. Restoring would have meant looking up each file in the list; copies laid out as their vaults are can be copied back as they are, and a file whose vault has gone goes at its full path.
- **Discarding by trashing a copy, so the file is never missing.** Built, then replaced. The trash records where an item was trashed from, and no system lets a program say otherwise, so putting the copy back put it in a temporary folder in Fernanda's data folder, where no one would look for it. The file itself goes to the trash now, and the store's hold keeps its tabs open while it's missing.
- **The Git view taking the window's place.** The first Git view swapped out the sidebar and tabs, GitHub Desktop's layout in Fernanda's window. With the tabs out of sight, the window's own actions had to be locked while it showed, and it needed a diff pane, a top bar, and a branch list of its own beside the sidebar and tabs it hid. As a page of the sidebar, with diffs in tabs, it uses what the window already has, and the window works as usual.
- **A diff as a file model and view.** `BufferStore` keeps one model per file key, which loads, watches, and saves the file; a diff would need a second model under the same key, or a key of its own for something that isn't a file. A plain page, as the new tab page is, needs neither.
- **Submitting the Store package from the release.** Built, then removed. The Store's submission API replaces a whole submission, price included, and reads a price set per market in Partner Center back as `Base`, which it refuses to take back. The Microsoft Store Developer CLI stops rather than send that, and its way around it (`--priceId`) sets one base price and isn't guaranteed to keep the per-market ones, Ukraine's free price among them. A submission made in Partner Center keeps the price as it is.
- **Character backgrounds behind Markdown code.** Built, then replaced by painted panels (see "Windows and views"). A character's background is a square block that stops at the last character, so it could neither round its corners nor fill a code block's width.
- **The link hand as the viewport's own pointer,** set on Enter and cleared on Leave. Built, then replaced by the override pointer (see "Windows and views"). On Windows a hand stayed on screen after a link replaced the view, and Ctrl went unheard after the mouse's back button did: Qt had lost track of which widget the mouse was in.
- **Merriweather and Merriweather Sans as the defaults, bundled as variable fonts.** Built, then replaced by static Literata and Lato. A variable font's named instances came out as families of their own on Windows ("Merriweather Black 18pt"), which the font list had to be taught to hide, and which weight a variable font draws for regular and bold is left to each platform's font matching. Neither Merriweather is hinted, and both thin their strokes where a curve meets a stem, so at 12 pt on a 100% display their letters came out thin and blocky. Literata isn't hinted either, but it keeps its joins at full weight, and it held up at 12 pt as the default before. Lato is hinted. A bundled font should be static, and should hold up at 12 pt on a 100% display, which a font without hinting does only if it's drawn for it. PT Serif and PT Sans, hinted by hand, came between, and were dropped for how PT Serif looked, not how it rendered.
- **A Markdown highlighter owned by its editor.** Built, then moved to its document. The editor made it before the document, so as a view was torn down the highlighter went first, detached from the still-living document, and the change that reported reached the find bar's handler after the find bar was gone. A use-after-free, found as a crash.
- **Hiding Markdown's marks, as Obsidian's Live Preview does.** Considered first. `QPlainTextEdit` lays out every character and can't skip some, so hiding means shrinking marks to nothing through their format, which is fragile across fonts and display scaling, or an editor with a text layout of Fernanda's own. Marks dimmed in place, as ghostwriter does, give most of the calm with nothing moving. See [Future.md](Future.md) for hiding as a possibility.
- **A library (libgit2) in place of the installed `git`.** A dependency to build and ship on every platform, and sign-in, which Git's credential managers and SSH agents already handle, would become Fernanda's to do. Calling `git` costs only needing it installed.
- **GitHub Desktop's way of marking changed words:** one stretch from the first changed character to the last, skipped for a line of 1,024 characters or more. In prose a paragraph is one line, so two small edits far apart would mark nearly all of it, and most paragraphs would be skipped. Words are compared instead, with a limit on how large a comparison may grow.
- **`git diff --word-diff` for the changed words.** It prints words between markers rather than the lines the view is built on, needs a second run of `git` per file, and takes its idea of a word from the repository's config.
- **One file of named strings for translation** (Hearth's `Tr.h`: a function per string, all under one context). It would put all the text in one place and keep `lupdate` from filing a string under the wrong class. But every string would move away from the code that shows it, each would need a name kept in step with its text, and one context would merge strings that a language may need to translate differently (a tab's "Close" and the find bar's "Close"). Seeing all the text in one place is what Qt Linguist and the `.ts` files already give, and Linguist offers an existing translation when the same English comes up again. `tr()` where the text is used is how Qt expects it to be done. `lupdate`'s misreadings are rare and easy to spot; see "Translations" in [CodeStyle.md](CodeStyle.md).
