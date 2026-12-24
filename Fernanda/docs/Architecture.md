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
| `core/app/` | What `App` owns: the app's settings and folders, its actions, the interface language, the bundled fonts, the custom themes, and the known vaults |
| `core/dist/` | The version, the update check, and whether this is the Microsoft Store package |
| `core/files/` | File keys, file types, file IO (plain, JSON, and zip), and reading Word documents |
| `core/git/` | The repository a vault is in, and reading what `git` prints |
| `core/spell/` | The dictionaries, the word rules, and the vault's word lists |
| `core/vault/` | `Vault`, the buffer store, the vault tree model, and a vault's configuration, name, and archives |
| `core/writing/` | The focus timer, the writing history, and the word counts |
| `models/` | One buffer class per file type, and the prime document |
| `views/` | One view class per file type, and the parts only views use: the text editor, the find bar, the zoom control, the PDF pages |
| `ui/` | The windows and what they open directly, the application's style, and the palettes made from a vault's themes |
| `ui/tabs/` | The split tree, its leaves, the tab bar, the pane's header, and the new-tab page |
| `ui/sidebar/` | The sidebar, the file trees, the common drawer, and the vault switcher |
| `ui/settings/` | The settings dialog, its pages, and their rows |
| `ui/git/` | The sidebar's Git page, its dialogs, and the diff's tab |
| `ui/widgets/` | Controls that know nothing of the app: colors, glyphs, buttons, switches, the splitter, and the like |

Folders are for finding files; they don't set namespaces. Everything under `ui/` is in `Fernanda::Ui`, whatever its subfolder; everything else is in `Fernanda`.

Includes run one way, from the top of this list down:

- `App` includes anything.
- `ui/` includes `views/`, `models/`, and `core/`.
- `views/` includes `models/` and `core/`. From `ui/` it takes only `ui/widgets/`.
- `ui/widgets/` takes nothing from the app but `ui/UiConstants.h`, which itself includes nothing of Fernanda's.
- `core/` and `models/` include each other, and nothing from `views/` or `ui/`.

`Vault`, `BufferStore`, and everything they own create no window or widget and refer to none, so the data layer can't come to depend on one. They aren't limited to QtCore: a text buffer is a `QTextDocument`, an image buffer holds a `QPixmap`, and a PDF buffer a `QPdfDocument`.

Three submodules, each pinned:

- [Coco](https://github.com/fairybow/Coco) supplies paths (`Coco::Path`), logging, debounce timers, the focus timer's countdown, and the single-instance guard.
- [Hunspell](https://github.com/hunspell/hunspell) checks spelling.
- [miniz](https://github.com/richgel999/miniz) reads and writes zip files, for Word documents, snapshots, and backups. It's built without its own file functions, so archives go through Qt.

`CMakeLists.txt` builds Hunspell and miniz from their sources, and says why.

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
| `BufferStore` | Every open file's buffer, and the most recently closed text files', the watcher over their files, the autosave timers. Keeps a list of every vault's `VaultTreeModel`, which it doesn't own |
| `Vault` | Its `VaultTreeModel`, its `VaultConfig`, its dictionary and ignored words, its `WritingHistory`, its `VaultArchiver`, its `.fernanda/` folder. Borrows the store |
| `BaseWindow` | The window's `TabPaneTree`, its action registry, its status bar |
| `VaultWindow` | Its `Sidebar`, its `WorkspaceFile`, its settings and writing history dialogs, its `FocusTimer`, its `GitRepository`, and the creation of its pop-outs. Borrows its vault, the Common Vault (if there is one), and the store |
| `PopoutWindow` | Nothing of its own. Its `VaultWindow` wires it |

**`App` owns every `Vault`.** If windows owned their vaults, `Vault` would have two kinds of owner: `App` for the common one, a window for the rest. Owning them all in one place makes the Common Vault an ordinary `Vault` with a role (see "The Common Vault").

**One store for every buffer.** Vaults may nest, and a project vault may contain the Common Vault. If each vault kept its own buffers, a file inside two vaults would have two, each autosaving over the other. So `App` makes one `BufferStore` before any `Vault` and lends it to every `Vault` and window. A `Vault` keeps what is its folder's alone.

**One `Vault` per folder.** `App` enforces it, comparing folders after resolving them through symlinks (see "Identity"). A second `Vault` over one folder would split its settings and dictionary between two objects. So the Common Vault opened as a window of its own is the `Vault` that `App` already holds, and "is this window the Common Vault's own?" is a pointer comparison everywhere it is asked.

**Windows are tracked, not owned.** They are parentless top-level widgets that delete themselves on close. `App` holds pointers to them and reacts to their `destroyed` signal.

## Lifetimes

These rules are easy to break and expensive to rediscover.

- **`destroyed` arrives from a half-dead object.** It is emitted from `~QObject`, after the derived parts are gone, so the sender can't be cast back to its type. A handler that needs to know which window died captures something that outlives it. `App` captures the window's `Vault`, not its path, which may have moved.
- **A child's signals can reach a parent whose destructor has finished.** A widget deletes its children in `~QWidget`, after its own class's destructor has run, and Qt cuts a receiver's connections only in `~QObject`, later still. A handler that runs in between reads members that are gone. So a parent that handles its children's `destroyed` cuts those connections in its own destructor, as `TabPaneLeaf` does with its pages and `App` with the `BufferStore`.
- **A `Vault` is disposed with `deleteLater`, never `delete`.** `destroyed` is emitted before the object's children are deleted, so the window's views and sidebar may still be alive and connected to the vault.
- **The Common Vault's `Vault` is never disposed by a window closing** while it's the Common Vault: other windows still show its tree. When another vault is set, or none, the old one is disposed at once if no window holds it, and otherwise with its window.
- **Buffers watch `destroyed`; views don't call back.** A buffer counts its views by connecting to each one's `destroyed`. No view destructor calls into its buffer, so teardown order doesn't matter.
- **A view always outlives its reach into the store.** The store never dies with a window, and at quit Qt destroys top-level windows before `App`'s children. So the last view closing always finds a live `BufferStore`.
- **`App` decides when to quit.** Quit-on-last-window is off. The app quits when no vault window is open and the vault picker isn't up.
- **Quit goes through each window's close,** in turn, and stops at the first refusal. It never calls `quit()` directly, which would skip the final save and the chance to refuse.
- **Pop-outs are siblings of their vault window,** not Qt children: a child window can never be stacked behind its parent. The vault window keeps a list of its pop-outs and closes them itself.
- **Raw pointers are the default.** A pointer that can outlive its target is cleared from that target's `destroyed`. On the single GUI thread this is equivalent to `QPointer`.
- **Nothing is logged during `App`'s construction.** Logging starts in `App::init`, so anything that may have a problem to report is loaded from there.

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

- **`BaseWindow`** is what both window types share: a `TabPaneTree`, the action registry, the status bar, and the actions any window can perform itself.
- **`VaultWindow`** adds the sidebar, file opening, workspace persistence, and the settings dialog. It is the only place pop-outs are created, and it wires every pop-out's tree the same way it wires its own.
- **`PopoutWindow`** adds nothing. It has no close logic, because it has no state: buffers live in the `BufferStore`.

### The composition rule

`VaultWindow` composes components and never reaches inside them. Each component handles its own interaction and emits a signal that states intent: the file tree emits "open this path" or "rename this to that", and the sidebar sends it to the vault that tree shows. This is what keeps a main window from accumulating one method per interaction in the app.

Two exceptions, each because the alternative is a relay:

- **`WorkspaceFile` is handed the sidebar's file trees and drawer,** since each serializes and restores itself (see "Workspace"). The window only passes them on.
- **The window talks to the sidebar's Git page directly.** The page's requests, to show a diff or a file, are about tabs, which are the window's.

### Pages

A tab's content is a page, and a page is a plain `QWidget`. `TabPaneLeaf` and `TabPaneTree` never learn what kind of page they hold.

- A file view is an `AbstractFileView`, one view of one file. Each file type has its own subclass.
- A new tab holds a `NewTabPage`, not a file view: a tab with no file has no buffer. Choosing a file replaces the page in place.
- **What a tab needs from its page travels on the page widget.** The title is its window title. The pin, the tab's mark, its history, and the path its header shows are properties read through small helper headers. They follow the page through reorders, drags, and restore, with nothing else carrying them.
- Anything that asks "which file is in this tab?" casts the page to `AbstractFileView` and handles null.

### The text editor

`TextFileView` holds a `TextEditor`, a `QPlainTextEdit` subclass, rather than being one, since views share the `AbstractFileView` base.

- **The editor's parts get its events first.** `SelectionHandles` and `TypingHelpers` are plain classes the editor owns, not widgets or event filters. The editor offers them each mouse event or key press before handling it, and one they take goes no further.
- **The editor alone sets its pointer** (`TextEditor::updatePointer_`). Its parts only report what they want. The hand over a link is the application's override pointer, since Qt can lose track of which widget the mouse is in when a click replaces the view under it.
- **What marks the text is painted, not formatted:** Markdown's panels, search matches, spelling underlines, selection handles. Each is drawn for the visible lines at every paint, so nothing is added to the document, which would count as an edit.
- **A typing helper's change is one edit block,** as Replace All is. The document reports a block as one change, so it reaches the buffer as one edit and is undone in one step.

### Tab history

Each tab has its own back and forward history, as in Obsidian.

- **It's a value on the page widget** (`TabHistory`), so it follows the tab everywhere, and the tree and leaves never learn of it. It isn't saved in `workspace.json`.
- **An entry is data, not a widget:** a file's key and its view's state, or a diff's change. A page left behind is destroyed like any other. Kept alive but hidden, it would turn up in every search of a window's views.
- **Undo comes back because the store keeps the buffer** for a while after its last view closes (see "One buffer per file"), not because the history holds it.
- **`VaultWindow` records and steps,** since it's what builds pages. When a page takes over a tab, the replaced page's history passes to it, with the replaced page recorded. A step drops any entry that can't be built any more and tries the next.
- **Renames are followed** on the store's `entryRelocated`, as the recent files are.

### The pane's header

Each pane (`TabPaneLeaf`) has a header over its pages (`TabHeader`, Obsidian's tab title bar), showing the current page.

- **One per pane, not per page.** Everything it shows comes from the page widget or its tab, so the leaf stays ignorant of page types. Whoever knows a page's path sets it (`PagePath`): `VaultWindow` for a file view, a diff page for itself.
- **It's part of the page area, not the tab row,** so it hides when the pane is empty and counts as page, not tab bar, when a tab is dropped.
- **A change under the current page is drawn when asked** (`TabPaneTree::refreshPageHeader`), as a changed mark is: there's no signal for a property.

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

- **The tree is a widget that owns its root splitter; it is not the root itself.** Splitting the root against its orientation wraps it in a new splitter. Owning the root lets it be swapped while the window's pointer to the tree stays put.
- **Split.** A split in the splitter's own orientation adds a pane beside the target, halving only the target's space. A split across it wraps the target in a new splitter.
- **Collapse.** A leaf with no tabs is removed, unless it is the last one. A splitter left with one child is unwrapped, or invisible ones would build up and corrupt saved layouts.
- **The active leaf follows keyboard focus.** The tree watches application focus changes and ignores any outside itself, so leaves need no "I'm active" signal and each window's tree is independent.
- **The status bar follows the tree's active page, not focus** (`activePageChanged`), because closing a tab or restoring a layout doesn't reliably move focus.
- **A hidden widget can't take focus,** so focusing pages during a restore does nothing. `BaseWindow` focuses the active page once the window is first shown.
- **Restore builds a detached tree and swaps it in at the end.** Collapse handling is suspended meanwhile; otherwise the half-built tree reports itself empty, which closes a restoring pop-out before it is shown.

### Dragging tabs

A tab drag uses Qt's drag and drop for one thing: delivering drop events across top-level windows. Nothing is serialized.

- The drag's payload is a marker. The target reads the dragged page from the source tree, which Qt provides for a drag within one process.
- The page moves only when a drop is accepted. Until then the source tab stays where it is, so the source pane is never empty mid-drag.
- A drag is valid only within one vault's window family: the vault window and its pop-outs. A drop on another family's window is refused, and a drop no pane accepts pops the tab out into a new window.

A file dragged from a file tree uses a separate private format carrying absolute paths. The tree views accept it to move an entry; the split tree accepts it, files only, to open one. Because the format is private, nothing can be dragged out of the app.

## Documents

### One buffer per file

The `BufferStore` keeps one buffer for each open file, keyed by the file's `PathKey`. Every view of that file, in any tab, pane, or window, shares it, so live sync between windows needs no mechanism of its own.

- **Closing a tab destroys a view, not a buffer.** When a buffer's last view closes, in any window, the store saves it.
- **Recently closed text buffers are kept,** undo history and all (`KEPT_CLOSED_BUFFERS`), so a file reopened can undo what was typed before. Any other buffer is freed at once, since undo is the only reason to keep one. A kept buffer is still watched, and still follows renames and outside changes.
- **A closing vault gives its kept buffers up.** On Windows a buffer's watch holds its folder open, which would stop the vault's folder being renamed or deleted outside Fernanda after it closed.
- **A buffer with unsaved text is never freed.** If it can't be written when its last view closes, it stays, shown by no view, until a later save.

### File identity

A file is identified by its `PathKey`: its absolute path, normalized (see "Identity"). A model holds its key; nothing in a model or a view points at a `Vault`.

**Which vault a file belongs to is a question each window asks** (`VaultWindow::vaultOf_`), not something the file carries. In a window, a file inside the window's own vault is that vault's, even when the Common Vault contains it too; otherwise it is the Common Vault's when that contains it. So one buffer can be a project file in one window and a Common Vault file in another.

The answer can change under an open tab: another vault's window can move the file, and the Common Vault can change. Each window asks again a tick after a buffer reports a rename, by which time `App` has followed any moved vaults:

- **In neither of its vaults:** the view closes. If it was the last one, its final save writes any unsaved text to the file's new place.
- **In the other of its two vaults:** the guest mark is set or cleared.

### Buffers

`AbstractFileModel` is the base: its key, its bytes in and out, modified state, undo, and the view count. A buffer does no file IO. The store reads bytes and gives them to the buffer, and takes bytes from it to write.

| Class | Holds |
|---|---|
| `TextFileModel` | The prime document, the file's line ending style and byte order mark |
| `PdfFileModel` | The file's bytes and one parsed PDF document, shared by every view |
| `ImageFileModel` | The file's bytes and one decoded image, shared by every view |

**One table says what Fernanda opens** (`core/files/FileTypes.h`), by extension. It decides which class a file gets and what the file trees and Go to File list, so they can't disagree. `BufferStore::openModel` refuses anything not in it; that refusal is the authority, and the hiding upstream is a courtesy. What can be imported besides is in `ImportTypes.h`, which lists only the types converted on import.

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

So each text view owns a document of its own, and the buffer owns one more, the prime, which no view displays. An edit in any view's document is applied to the prime and to every other view's document. The prime is what gets saved.

- **The prime belongs to no view,** so closing any view, in any order, leaves the content intact.
- **Every edit the user makes enters through a view's document,** a replacement or a typing helper's change included, so there is one way in. Loading, reloading from disk, and undo go through the prime.
- **A view's document is formatted before it is shared.** Qt reports a change to a document's format, such as its margin, as a change to all of its text. In a registered document that would be routed as an edit: an undo step and a modified file. So `TextEditor::buildDocument` sets the format before the document is registered.
- **Styling is never an edit.** `TextHighlighter` styles each block's layout, not the document's formats, so nothing is routed. Detaching a highlighter does report a change to all the text, so each view's document has one highlighter for its whole life, owned by it, and its syntax is switched rather than the highlighter removed. It has only one, since a second would wipe the first's formats. The word counter hears a restyle as a change, and recounts once.
- **A Fountain line can be restyled by the line below it.** A scene heading and a transition need a blank line after them, and a cue needs text. Qt restyles downward from an edit, so the highlighter restyles the line above itself when the line below it turns blank or stops being so.
- **A view doesn't know its vault,** so what depends on the vault is asked of the window: opening the file a link leads to, changing the font size, which is the vault's, and adding a word to the dictionary.
- **Text is read from a document through a lossless path.** Qt's plain-text accessor rewrites no-break spaces and some separators, which would silently change a file on its first save. Copying follows the same rule.

### Undo and redo

Undo belongs to the buffer, not to a view: a buffer has one undo stack, shared by every view of the file. An undo made in any view reverses the buffer's last edit, wherever it was made, and every view follows.

**A view asks for an undo, and names itself as the requester.** The window's Undo and Redo dispatch to its active view, as zoom and find do; a view's own context menu calls that view's. The requester changes nothing about what is undone. It is only reported, so that whatever cares which view an undo came from (the writing history) can tell.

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

A text buffer's stack is the prime's. A view's document has undo disabled: with a stack each, a view would undo only the edits typed in it, and the views would drift apart.

- **The editor gives up the undo and redo keys,** so the window's actions handle them and the editor's own, empty stack never does.
- **The prime undoes itself, then replays the change out** to every view's document, as it does any change of its own. The views never see an undo, only an edit arriving, so the prime also tells the focused editor where to put the cursor.
- **The requester is a document, not a view** (`TextFileView::localDocument`). A typed edit can only name the document it was typed in, since models don't know views. Naming an undo the same way lets one comparison credit either kind, once (see "Writing history").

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
| A Git operation starts | `GitRepository`: every buffer in the repository, so Git sees the text on screen |

A window close saves only the files the window shows, so a file that fails to save in another window can't hold this one open. Each exit path also writes the vault's pending settings and writing history.

### A save never creates

A buffer's file is always on disk. If it is missing at save time, it was deleted or moved outside Fernanda and the watcher hasn't said so yet. The save writes nothing and hands the path to the watcher's reconcile, which closes the buffer. This is not a save failure.

The same rule holds one level up: nothing recreates a missing vault folder. File IO takes an explicit create-folders argument at every call, and only configuration and history writes, Go to File's create, and rescue copies pass yes.

### Save failure

Automatic saves log a failure and retry. A window close is the one moment a failure is both visible and still refusable: the window lists the files and asks whether to stay open, which is the default, or close with rescue copies of their unsaved text.

### Rescue copies

Unsaved text that can't reach its own file is copied to `Documents/Fernanda/.rescue-copies`, so it isn't lost with its buffer or with the process.

- **No buffer with unsaved text leaves the store without a copy.** Every way a buffer is dropped goes through one discard, which copies first. A window closing over a failed save, quit, and logout ask for copies outright, and unsaved text an outside change replaces is copied too.
- **A copy is laid out as its vault is,** in a new folder per rescue, so restoring is copying back.
- **A copy doesn't settle the buffer.** It stays modified and keeps retrying its own file. The same text isn't copied twice.
- **Whoever asked tells the user.** The store announces copies it made on its own account (`rescued`), and `App` gathers them into one message. Copies made while quitting are recorded in `fernanda.json` and told at the next launch.
- **The folder is beside the vaults, not in app data,** which uninstalling may remove, and which Windows redirects for the Microsoft Store version. Its name starts with a dot, so a vault opened on `Documents/Fernanda` doesn't list it. Snapshots, backups, and custom themes are kept there for the same reasons.

### Snapshots and backups

Zip files of a whole vault: snapshots on a schedule, pruned, and backups on request, kept. `VaultArchives` is stateless free functions that do the work. `VaultArchiver`, one per `Vault` and owned by it, decides when.

- **On a thread of their own.** A job takes only paths, so zipping a large vault doesn't hold up typing. Every stage can stop partway, so closing a window or quitting stops one promptly, and a stopped write leaves nothing.
- **Not while Git rewrites files.** A job never starts while a `BufferStore` hold touches the vault, and one running stops when such a hold begins. So an archive never holds a switch or pull half done, and the save before a job never writes over Git's.
- **Unchanged is checked against the last archive itself, by content:** the same files, sizes, and CRC-32s. Times aren't compared, since a zip doesn't keep them exactly. The check is also what keeps a relaunch or an idle vault from adding a snapshot.
- **Flat folders, named for the vault.** A snapshot's name carries a tag made from the vault's path, so two vaults with one name prune only their own. A moved vault gets a new tag, and its older snapshots stay.
- **The cost on Windows.** Qt opens a file for reading without letting it be replaced, so a save that lands while a job reads that file fails and is retried, and moving a folder holding it can be refused. Each file is open only while it's read.

### Byte-faithful text

A text file is written back as it was read, apart from the user's edits. The prime document holds only `\n` and no byte order mark; `TextFileModel` records both on load and restores them on the way out. The one exception is a file that wasn't valid UTF-8 and that the user chose to open anyway: it is rewritten as UTF-8 at once, so the question never needs asking again.

## Watching the filesystem

Two kinds of watcher track different things with different lifetimes.

- **The buffer watcher**, one in the `BufferStore`, watches each open file, for as long as it is open.
- **Each tree model's watcher** watches each folder a view of that vault's tree has listed.

### Open files

Change events are collected and handled together a moment later, so a Git checkout that rewrites many files is one pass. For each changed path:

- **Gone:** the buffer is discarded and its views close themselves, in every window.
- **Bytes equal to what Fernanda last wrote:** ignored. The store compares disk against a hash of its last write, not against the live buffer, which typing may have moved on.
- **Bytes equal to the buffer:** ignored.
- **Anything else:** reloaded into the buffer as one undoable edit.

In the first and last cases, unsaved text is copied first (see "Rescue copies"). While Git rewrites files, the store holds them, and what the watcher reports waits (see "Holding files").

### Vault folders

When Fernanda becomes the active application again, `App` checks that every open vault's folder still exists. A missing vault has its window closed, and a missing Common Vault is unset. The watchers aren't relied on for this: whether a folder's own removal is reported varies by platform.

A folder can also move from inside Fernanda. Vaults nest, so a rename, move, or trash in one vault can take another open vault's folder with it, and Manage Vaults renames a vault's own folder. Fernanda knows both ends of such a move, so a vault follows its folder and stays open:

1. **The store announces it** (`entryRelocated`, `entryRemoved`), once every tree and buffer has followed the entry. Manage Vaults' rename goes through the store too.
2. **`App` moves every `Vault` and known-vaults record at once,** in its slot for the announcement (`App::followVaults_`, `Vault::moveRoot`). Each window looks at its relocated tabs a tick later, and by then their files must be in the moved vaults, or the tabs would close.
3. **Every copy of a root follows `rootMoved`:** the vault switcher's, the drawer's title, `WorkspaceFile`'s, the dialogs'. What is held by pointer needs nothing, and a holder of paths, such as the recent files, rebases its own.

A trash waits a tick instead, so the window that started it has finished before any window closes. Then the windows close as in the outside case.

## The vault tree model

`VaultTreeModel` is one model per vault, owned by the `Vault`. Every tree view of that vault sits on it: the vault's own tree, and for the Common Vault the drawer in every window. Expansion and selection belong to each view.

**Why the vault owns it.** On Windows, a watched folder is an open handle, and a handle on a folder blocks renaming, moving, or deleting any folder above it. Qt's own file system model keeps a private watcher with no way to release a folder, so Fernanda's own folder operations failed whenever any tree had listed a subfolder.

- **The watched set is the listed set.** A folder is read, and watched, the first time a view asks for its children. Hidden entries are never listed, so nothing under `.git/` holds a handle.
- **Fernanda's own operations release first, then update.** Before a rename, move, or delete, the store releases the watches at or under the entry in every vault's tree, not only the acting vault's, since vaults nest. Afterward it moves or removes the node in every tree. A tree left to its own watcher would re-list the folder and see a new, collapsed entry.
- **Outside changes re-list the folder as a diff.** Unchanged entries keep their nodes, so views keep their expansion and selection. A re-list that finds nothing to do is harmless, so the model needs no suppression of its own writes.
- **A tree whose vault folder is the entry, or inside it, has no row for it.** The whole vault went with the entry, and `App` moves its `Vault` or closes its window (see "Vault folders").
- **Every path is built from the root,** which can move, so a view asks the model for one each time rather than keep a copy.

Outside programs are still blocked from renaming a folder that Fernanda has listed a subfolder of. See "Watching a whole vault through one handle" in [Future.md](Future.md).

## Identity

**A vault is its path.** Nothing identifying is stored in the vault folder. The known-vaults list, the open-vaults map in `App`, and saved workspaces all resolve by path, as Obsidian's do. The cost is that a vault moved outside Fernanda is a new vault. The benefit is that a copied vault folder is simply a second vault, with nothing to collide.

**A file is its `PathKey`** (`core/files/PathKey.h`), the normalized form every buffer and file operation goes by. `Coco::Path` compares paths as written, so two spellings of one file differ.

- **It's made from the path alone.** Nothing asks the disk, so a file that doesn't exist yet has the key it will have once it does.
- **Letter case is compared as the platform's file systems do:** ignored on Windows and macOS, exact elsewhere.
- **Symlinks are not followed.** A folder linked into a vault works as part of it, as in Obsidian. The cost is that a file reachable two ways through a link has two keys, and so two buffers.
- **Vault roots are resolved through symlinks, once,** by `App`, before it looks for an open `Vault`. So one folder reached two ways is one `Vault`, and every key made under it starts from the same spelling.

**A path is normalized, not refused.** Every public `Vault` function takes keys, and `Vault::contains` decides what is inside. Because a key is normalized, `<vault>/a/../..` is outside the vault and refused, and `<vault>/a/./b` is simply `<vault>/a/b`. A name typed or read from a file is checked before it's joined to a root: a new name must be a single name, and a path from `workspace.json` relative and plain.

**`BufferStore::openModel` doesn't ask which vault a key is in.** Which files a window may open is the window's to decide: one inside either of its vaults.

**A vault's name is only what it's called** (`vaultName`): its folder's name, or, for a drive's root, the drive's label or letter. Everything that names a vault uses it, on screen and in file names. Identity doesn't change with it.

**A path written as text is in its pretty form** (`Coco::Path::prettyQString`), in every file Fernanda keeps and on screen: single forward slashes, none at the end. Reading the text back names the same path.

## The Common Vault

The Common Vault is a role, not a place: one known vault whose files every window shows in a drawer beside its own, and whose dictionary applies in every vault. Any vault can have the role, or none.

- **`fernanda.json` records it in one key, `commonVaultPath`, with three states.** Absent: the first run hasn't set one up, so it makes `Documents/Fernanda/Common Vault` and sets it. `null`: the user unset it, or its folder went. A path: the Common Vault. Once one has been set up, the user's choice stands, including a choice of none.
- **It is always a known vault.** Setting a path that isn't listed adds a record for it, and `AppConfig` refuses to forget the Common Vault's record: it is unset first.
- **It changes in one place** (`App::setCommonVault_`), which then tells each window. The window replaces its drawer, moves each view's connection to the new vault's words, and looks at every tab again, as for a moved file.
- **It follows its folder when Fernanda moves it,** as every vault does. A trash unsets it. So does finding its folder gone, at launch or when Fernanda becomes active.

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
- **Config types are plain values, not `QObject`s.** `Vault` announces a settings change with one signal, and saves a moment later, so a dragged slider writes once.
- **A vault setting changes one way.** `Vault::setConfig` takes the `VaultConfig` setter to call and the value. It announces and saves only if that setter reports a change, so no setting has code of its own in `Vault` to get wrong.
- **Settings are applied from the window's vault.** A Common Vault file in a project window takes the project's settings. A tab can only move within one window family, so a view's settings source never changes.
- **The Microsoft Store version's app data is filed by Windows.** A new file under AppData is created in the package's own storage, and a file already there is used in place. So the Store version shares the downloaded version's `fernanda.json` if there was one first, and has its own otherwise. Fernanda names the same paths in both and does nothing about it.
- **`ui/UiConstants.h`, `views/ViewConstants.h`, and `core/CoreConstants.h` are not configuration.** They hold values tuned in code and constants shared between classes.

### The known-vaults list

`fernanda.json` holds one array of vaults, each with its path, when it was last used, and whether it is open.

- **The last-used time orders the list.** Activating a vault's window updates it in memory; it reaches disk at exit.
- **The open flag is the session.** At launch, every vault flagged open whose folder exists is reopened, oldest first, so the most recent ends up in front. If none qualifies, the vault picker is shown. The last vault to close keeps its flag, and so does every vault open at quit.
- **One folder has one record,** matched by `PathKey`. A record follows its folder when Fernanda moves it. After an outside move it is shown as missing.
- **`App` derives what a list shows on demand** (`VaultEntry`), and hands the picker and each vault switcher a function that returns the current list. "Open" there means a window holds the vault, not that a `Vault` object exists, which for the Common Vault is true even with no window.

### Workspace

`WorkspaceFile` knows where things go in `workspace.json` and when to save. It doesn't know what a page is.

- **Each piece is an opaque blob made by its producer.** Window geometry, the splitters, the split tree, each file tree's expansion, the drawer, and each view's cursor, scroll, and zoom serialize and restore themselves.
- **The window translates pages.** `VaultWindow` gives `WorkspaceFile` functions to describe a page as JSON, build a page from JSON, and make pop-outs. The split tree calls the first two as it walks, so it never learns what a page is either.
- **Files are stored as a vault label and a relative path:** "this" for a file inside the window's vault, "common" otherwise.
- **State is captured at save time.** Cursor, scroll, and the recent files are read when a save runs, not tracked as they change. Saves are debounced off layout, geometry, and expansion changes, and forced on window close and at exit.
- **Restore runs before the window is shown,** and observation starts after it, so rebuilding the layout doesn't schedule a save of what was just read. Scroll is applied after first show: a scroll bar has no range until the view is laid out.
- **Every key is declared in `core/WorkspaceKeys.h`.**

## Spelling

- **One checker per language, shared by every vault.** A dictionary takes a moment and several megabytes to load, so `SpellCheckers`, which `App` owns, loads one the first time its language is asked for and keeps it. A checker's answers never change, so it keeps those too, and the editor can ask about each word in view at every paint.
- **A vault's own words are held apart from the checker,** since a shared checker can't hold one vault's. `Vault` holds its dictionary and its ignored words as `WordList`s.
- **The window's vault decides, as for settings.** `VaultWindow::makeView_` hands each text view the checker for its vault's language and one combined list: its vault's words, and the Common Vault's dictionary. It hands them over again whenever any of those change.
- **One rule finds the words, one judges them, and one finds web addresses:** `SpellWords.h`, `Misspelling.h`, and `views/text/WebAddress.h`. The underlines and the context menu both go by them. The word count has a rule of its own: a count wants "e.g." as one word, a spelling check wants its parts.
- **What a line is, as Markdown or Fountain, is worked out once per edit.** The highlighter keeps each line's parse on its block, and the underlines, the Markdown panels, and link lookups read it there. So what's painted always agrees with the styling.
- **Adding a word reads the file first,** so a hand edit made while the vault is open isn't written over. A file that exists but can't be read is never written.
- **The default language comes from the system's locale,** installed or not (`VaultConfig::defaultSpellcheckLanguage`). It is the one default in `VaultConfig` not fixed at compile time, so an unset vault follows the computer it's opened on.

## The focus timer

- **The rules are a plain value, given the time.** `FocusCycle` holds no clock and no timer: every call that depends on the time takes it as an argument, so the tests run whole cycles without waiting. `FocusTimer` gives it the time and announces what happened.
- **One timer per vault window,** owned by it and set from the vault's settings. A `Vault` couldn't own it: the Common Vault's lives on with no window, where a timer would run unseen.
- **The button reads and drives the timer directly.** The `Sidebar` shows it while the vault's setting is on, so the window never reaches into it.

## Writing history

```mermaid
flowchart LR
    TV["TextFileView"] -->|"edits its document"| P["PrimeDocument"]
    P -->|"userEdited: source, word delta"| VW["VaultWindow"]
    VW -->|recordEdit| V["Vault"]
    V -->|owns| H["WritingHistory"]
    V -->|historyChanged| D["WritingHistoryDialog"]
```

- **An edit is measured where it enters the buffer,** on the lines it touches, so it costs the size of the edit, not of the document. An undo is measured on the whole document. Either is announced once, naming the view document it came from. Loading text and replacing it from disk announce nothing, which keeps outside changes, Git's included, out of the history.
- **The window credits each edit to its own vault.** Every view of the buffer, in every window, hears each edit, and compares its source with its own document. So the edit is credited once, by the window holding the view it was made in. Nothing depends on which window is active or which view has focus.
- **The rules are a plain value, given the time,** as `FocusCycle` is.
- **One file per machine,** in `.fernanda/history/`. Its own machine's file becomes the history's own days; the rest are added into every figure and never written. No two machines ever write the same file, so a sync tool or a Git merge has nothing to reconcile.
- **The file is named by a hash of Fernanda's own ID, keyed by the machine's.** The machine's ID can't be recovered from it, which matters in a vault that may be published. Fernanda's string (`HISTORY_APP_ID_`) must never change: every machine's file would be renamed, and its old one counted as another machine's.
- **A damaged file of this machine's is left alone.** If it's there but reads as nothing, history is off for the session, so whatever it held is still there to mend.

## Git

- **The installed `git`, not a library.** `GitRepository` runs `git` through `QProcess`, asynchronously, and reads its output. Git's own configuration and sign-in work as they do in a terminal. A machine without Git shows no Git page.
- **One `GitRepository` per vault window, owned by it.** Two windows over one repository have one each; the repository on disk is the shared state. The window decides when to ask. Nothing runs `git` on a timer, and nothing reaches the remote unless the sync button is clicked.
- **What makes the status read again:** the repository being found, the window coming forward, the Git page showing, and a file written from this window while a diff or the Git page shows. `BufferStore` announces each write of a buffer, and `Vault` each write of its own. The read waits for the next turn of the event loop, since a write can come from inside a flush, a status's own included.
- **One command at a time, in a queue.** Git locks the index for most commands, so two at once could fail each other. A command's answer is handled whole before the next command starts, since the next could be a step the answer is about to drop.
- **A commit, discard, switch, or sync is one operation of several steps.** A step that fails drops the rest, and the status is read again either way. One operation waits for another, and every control that would start one follows `busyChanged`.
- **A repository's config may not be the user's.** A vault can come from anyone, and the config can name programs for Git to run. So commands run with the file monitor, external diffs, and text conversions off, and with no terminal to ask on. Filters and hooks still run, as in any Git client. A repository Git itself refuses to trust is offered for trust, on a button, never trusted unasked.
- **Only the network is timed out.** Stopping a fetch or a push leaves no file half written. A step that rewrites files is never stopped for time, and a closing window waits longer for one.
- **Saved first.** Status, commit, discard, switch, and pull each have `BufferStore` save every modified buffer in the repository, so Git sees the text on screen. If one can't be saved, the operation doesn't run; a status still does.
- **The root is spelled the vault's way.** Git's own answer resolves symlinks above the folder, and keys made from it wouldn't match the store's, so the save would miss every buffer. `GitRepository` asks how far up the repository is, and walks up from the vault's folder.
- **What an operation decides, it decides from a status read of its own,** made as its first step. A question can stay up for any length of time while the files change from elsewhere.
- **Nothing uncommitted is lost.** Switching is refused while a tracked file has changes. A pull only fast-forwards, and Git refuses one that would touch a changed file. Discarding sends each file to the system trash, from where it is, before Git restores anything, so putting it back returns it to the vault.
- **Commits leave the index alone.** The checked files are committed as they are on disk, and what's staged for others stays staged and out of the commit.
- **Reading Git's output is plain functions, tested on their own:** `GitStatus`, `GitDiff`, `GitRemote`, `GitRefName`, and `GitSafeDirectory`. `GitRepository` runs `git` and asks them.
- **The Git page is a page of the sidebar** (`SidebarPages`). The `Sidebar` adds and removes it, as it shows the focus timer's button, and the rest of the window works as usual while it shows.
- **A diff is its own kind of tab, not a file view.** `BufferStore` keeps one model per file, and a diff is read from Git and never edited. `GitDiffPage` is a plain page, as `NewTabPage` is. It reads its diff only while it shows, and isn't saved with the workspace.

### Holding files

A switch, a pull, and a discard can rewrite open files. While such a step runs, `BufferStore` holds the repository's files (`holdAtOrUnder`):

- **Autosave doesn't write them.** An autosave landing between Git's write and the watcher's reconcile would write the old text back over Git's, and the watcher would take that write for Fernanda's own. A pulled change would be silently reverted.
- **What the watcher reports about them waits.** A discard trashes a file and Git then restores it. A watcher pass between the two would take the file for deleted and close its tabs.
- **Writes asked for outright still happen,** a window closing or a flush, since text must never be dropped. But none brings back a file Git removed.

Typing goes on in the buffer meanwhile. When the hold is released, each file that changed is taken in as the watcher would take it: one Git changed is adopted as an undoable change, so Ctrl+Z brings back what was typed, and one gone closes its tabs. The rest is written as usual.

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

**Every source of a vault path arrives at one slot in `App`,** which takes a folder that already exists. So a mistyped path from any future source can't silently create a vault.

**Validation in a dialog is advisory; the operation is the authority.** Names are checked as they are typed, to say what is wrong. The folder can still appear or vanish before the operation runs, so the operation's own result decides. Both checks are needed.

**Go to File picks; it doesn't create.** A pick for a file that isn't there yet says so, and `VaultWindow` creates it (`Vault::createFileAt`) before opening it.

`ManageVaults` is a modeless window, not a modal dialog: it has to coexist with open vault windows.

## Actions

Every user-facing command is a `QAction` in its window's registry, keyed by a stable id from `core/app/ActionIds.h`.

- **An id names the thing acted on, never the menu it sits in.** Menus move, and ids will be saved in hotkey settings and shown in a command palette. `document.undo` is named for the document because undo reverses in every view of it.
- **An action is created where it can be performed.** `App` creates Quit and Manage Vaults, connects each once, and hands every window the set. A window adopts them to show them and to bind their shortcuts. It never forwards a "triggered" signal.
- **Where a pop-out can't perform one, its `VaultWindow` connects it.** A pop-out has Back and Forward of its own, but only `VaultWindow` can build the pages they step to.
- **Every action is added to its window,** so its shortcut works with the menu bar hidden. A window shortcut fires only in the active window, so sharing one action between windows is safe.
- **An action that changes a setting changes it through the `Vault`,** and the window applies it on `configChanged`. So the setting is the only record of its state. A settings page sets its controls once, so a control whose setting an action also changes follows `configChanged` itself.
- **The editor's context menu has its own Undo and Redo,** which ask that editor's view. The window's actions mean "undo in the active pane", which would be the wrong view for an editor that isn't active.
- **Clipboard and selection commands follow keyboard focus,** the editor or a text field. Their keys are not bound to the window: every text widget handles them itself, and a window binding would take Del from the file tree. The menu shows each key as a hint that binds nothing.

## Checking for updates

Fernanda tells the user about a newer release and links to it. It doesn't download or install anything; see [Future.md](Future.md) for why.

- **The decision is apart from the request.** `UpdateCheck.h` holds free functions that find the newest release in GitHub's list. `Updater` fetches the list and asks.
- **A release's version is its tag,** which `release.yml` requires to match the build's version, so the tag alone says whether a release is a prerelease.
- **One `Updater`, owned by `App` and handed down** to every window that shows update state. Each follows its signals directly. `App` saves its settings to `fernanda.json`.
- **The installer sets the default for checking on its own.** It runs elevated, for every user, so it records the choice for the install, in `install.ini` beside the executable, rather than editing anyone's `fernanda.json`. `AppConfig` writes the setting only when it differs from that default.
- **The Microsoft Store version never checks,** since the Store updates it and allows no other way. `App` never starts the `Updater` when the process runs from a package (`Msix::runsFromPackage`).

## The Microsoft Store package

The Store sells an MSIX package, which Partner Center signs on submission. `.github/scripts/BuildMsix.ps1` builds it from the release's deployment, with the manifest and images in `.github/msix/`. The listing's text and images are in [`microsoft-store/`](../../microsoft-store).

- **The release doesn't wait for it.** It's built in a job of its own, so a failed package never holds a release up, and re-running that job alone packages the exe that was released.
- **It's submitted by hand,** from the release run's `windows-msix` artifact. See "Rejected approaches" for why.
- **Each version goes to the Store once,** and has no place for a prerelease label. So `release.yml` packages every stable release and, before 1.0, a prerelease whose label ends in `.0`.
- **The identity never changes.** The Store matches every submission to the product by the manifest's `Identity` and `PublisherDisplayName`, and Windows files the app's data under them.

## Translations

Every user-facing string is wrapped in `tr()` where it is used, in a class with `Q_OBJECT` (or in `QCoreApplication::translate` with a named context, where there is no such class). `lupdate` files each string under its class's name, and that is the context it is looked up in at run time.

- **The catalogs are embedded,** under `:/i18n`, beside Qt's own. `APP_LANGUAGES` in `CMakeLists.txt` lists the languages, and `Translations` finds them by looking there, so there is no second list. English has a catalog too, for plural forms alone.
- **Translators are installed before any text is made.** Text is set once, as each widget and action is built, so `App::init` installs them before its actions and windows. For the same reason a new language takes effect at the next launch.
- **Relaunch is Quit, then a new process.** It quits by the usual path, so every window closes and saves. `main` starts the next copy only after `App` and its single-instance guard are destroyed, or the copy would hand itself to this one and exit.
- **Only text follows the language.** Numbers and dates follow the system's regional format.
- **`lupdate` is a manual step,** since it rewrites the tracked `.ts` files; see "Translations" in [CodeStyle.md](CodeStyle.md). `lrelease` is part of the build.

## Dialogs and event loops

A dialog run with `exec()` spins a nested event loop on its caller's stack. If the caller is destroyed inside that loop, the return lands in freed memory.

- **Where nothing waits on the answer, `exec()` isn't used.** Settings, Licenses, and the Git page's messages are opened with `open()`, and the writing history with `show()`. Quit can be triggered from inside Settings, and deletes its window.
- **A dialog that is run with `exec()` is application-modal,** so no other window can close its host meanwhile: Quit can't reach `App` while one is up. It's for an operation that can't go on without the answer, such as opening a file that isn't UTF-8, or closing over a failed save.
- **The vault-folder check waits while a nested loop runs.** Modality blocks input, not activation, and `App::checkVaultFolders_` runs when Fernanda becomes active and may close a window. So while `QThread::loopLevel()` is above 1 it only marks itself pending, and runs when the focus next changes.
- **What the app says at launch belongs to no window.** The beta warning and the message about rescue copies made at the last exit have no parent, so they have the system's colors and Qt centers them on the screen. Over a vault's window, they were centered on the size it had before it was maximized, which Qt still reports at launch.
- **A message box meant to block every window is shown with `show()`, not `open()`,** which always makes it window-modal, and so blocks nothing when it has no parent.
- **No dialog is shown while a window is being constructed.** Workspace restore, which runs then, refuses a file that would need a prompt.
- **Every push button in a `QDialog` is auto-default unless told otherwise.** One would take the accent and be pressed by Enter anywhere, so a dialog with nothing to confirm turns it off, as `SettingsPage::addRow` does.

## Painting

### The style

`Ui::Style` draws every standard control. It is a `QProxyStyle` over Qt's Fusion, and `App` installs it for the whole application before any window exists. What it changes, and how, is in its header.

- **Fusion on every platform.** Fernanda looks the same everywhere, and Fusion draws every control from the palette alone, so everything it draws follows a vault's themes and the system's light or dark mode.
- **Shapes in the style, colors in the palette.** The style decides shape, spacing, and which palette color goes where. A shade the palette has no role for (a hover, a selected row, a divider) is the palette's text color at a low alpha, a wash, so it lands right over any background, light or dark.
- **Every number the style draws with is a knob** in `ui/UiConstants.h`, prefixed `STYLE_`. Layout values that belong to a widget sit with that widget's other constants.
- **A widget that paints itself uses the style's drawing, not a copy of it:** `ui/widgets/ButtonWash.h` for a flat button's panel, `Style::buttonWash` or `Style::divider` for a shade, `Colors::blend` to mix one.
- **Every one-pixel line is drawn by `Style::drawHairline`,** a whole number of device pixels thick. Drawn any other way, lines meant to match come out in two thicknesses at a fractional scale.
- **Every splitter the user can drag is a `Splitter`,** whose dividers light up. A lit one is painted thicker over the widgets beside it, never laid out thicker.
- **A widget that moves under a still pointer has its hover brought up to date** (`ui/widgets/HoverSync.h`). Qt works out which widget is under the mouse only when the mouse moves. For the same reason, every scrollable item view calls `HoverSync::followScrollBars` where it's set up.

### Following the palette

- **Colors come from palette roles,** each named by a constant in `ui/UiConstants.h` or `views/ViewConstants.h`, so a tint can be changed in one place. A fixed color is an exception, for something no role means (an error, a line added or removed) or something that must look the same whatever the theme.
- **Icons are Lucide SVGs, rendered and tinted through `ui/widgets/Glyph.h`.** Each consumer keeps a small cache keyed on everything that affects the render, so a new palette re-renders it.
- **Anything rendered once keeps the colors of the moment.** A widget that holds a rendered glyph (a tab's icon) renders it again when its palette, its style, or its window's activation changes. This is why a page carries which glyph marks its tab, not a rendered icon.
- **A palette change reaches a parent before its children.** A widget reacting to its own palette change reads its own palette: a child's still holds the old one.
- **The tree model carries no icons.** The tree's delegate and view paint them, which keeps the model free of GUI types.

### Themes

A vault's themes and accents (`VaultConfig`) become two palettes per window, made by the free functions in `ui/ThemePalettes.h` and set by `BaseWindow::applyPalettes_`: the window's on the window itself, and the editor's on each pane's pages, header, and current tab (`TabPaneLeaf::setEditorPalette`). Nothing else in the app knows about themes; a widget reads its palette.

- **One order for each part's accent** (`ThemePalettes::accent`): the vault's choice, the custom theme's, the system's. Neither part takes anything from the other.
- **A palette holds only what was chosen.** Qt fills in the rest from the widget's parent, then from the application's palette, and keeps it current. An editor's palette always sets its accent, since one left unset would come from the window.
- **Light and dark are Fernanda's own palettes,** in the colors Qt uses on Windows. Qt has one light or dark mode for the whole application, and two vaults, or one window's two parts, may differ.
- **A palette stops at a window unless told otherwise.** `Style::polish` sets `Qt::WA_WindowPropagation` on every window with a parent, so dialogs and menus take their vault's palette and follow a change while open. Fonts pass down the same way, so a menu opened on text with a font of its own is given the window as its parent. Tooltips keep the system's.
- **The accent is one color, and its shades are Fernanda's** (`ui/widgets/Accent.h`). The system's own shades aren't used, since a color chosen in Settings wouldn't have them.
- **A theme file sets a few colors, and the rest are worked out** by moving the background toward the text. A theme can't leave a control half colored, and a new control needs nothing from the theme files already made.
- **`Themes` holds the custom themes,** the shipped ones with the user's over them by name. It watches the user's folder and announces any change, and each window makes its palettes again.

### PDF pages

`PdfPageView` lays out, renders, and paints a PDF's pages itself, from Qt PDF's `QPdfDocument` and `QPdfPageRenderer`. `PdfFileView` holds it as `TextFileView` holds its editor, and keeps the zoom state, the saved state, and the load-failure message.

- **The layout is QPdfView's,** which it replaced, so saved zoom factors and scroll positions from before mean the same place.
- **One render request out per page.** A page whose render is the wrong size, or in old colors, is drawn as it is, scaled, until its new render lands. During a resize, the renderer works on what's on screen, never on a queue of sizes already gone.
- **Pages are recolored after they're rendered** (`PdfRecolor`), on a pool thread. Every pixel is, pictures included: Qt PDF says nothing of where a page's pictures are.
- **Which colors a page takes is worked out in two places.** The view's palette is the editor theme's, so it says whether a page is dark and what the theme's colors are. Whether a vault wants a custom theme's colors in its PDFs is a setting, which `PdfFileView` passes on.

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
- **Other ways to sharpen small icons.** Shifting the drawing half a pixel does nothing for diagonals, and blurs the glyphs whose lines fall on odd units. Drawing a glyph one pixel smaller sharpens a + and blurs a file. No one size is sharp at every scale. Glyphs are drawn four times larger and scaled down instead (`Glyph::render`).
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
- **Character backgrounds behind Markdown code.** Built, then replaced by painted panels (see "The text editor"). A character's background is a square block that stops at the last character, so it could neither round its corners nor fill a code block's width.
- **The link hand as the viewport's own pointer,** set on Enter and cleared on Leave. Built, then replaced by the override pointer (see "The text editor"). On Windows a hand stayed on screen after a link replaced the view, and Ctrl went unheard after the mouse's back button did: Qt had lost track of which widget the mouse was in.
- **Merriweather and Merriweather Sans as the defaults, bundled as variable fonts.** Built, then replaced by static Literata and Lato. A variable font's named instances came out as families of their own on Windows ("Merriweather Black 18pt"), which the font list had to be taught to hide, and which weight a variable font draws for regular and bold is left to each platform's font matching. Neither Merriweather is hinted, and both thin their strokes where a curve meets a stem, so at 12 pt on a 100% display their letters came out thin and blocky. Literata isn't hinted either, but it keeps its joins at full weight, and it held up at 12 pt as the default before. Lato is hinted. A bundled font should be static, and should hold up at 12 pt on a 100% display, which a font without hinting does only if it's drawn for it. PT Serif and PT Sans, hinted by hand, came between, and were dropped for how PT Serif looked, not how it rendered.
- **A Markdown highlighter owned by its editor.** Built, then moved to its document. The editor made it before the document, so as a view was torn down the highlighter went first, detached from the still-living document, and the change that reported reached the find bar's handler after the find bar was gone. A use-after-free, found as a crash.
- **Hiding Markdown's marks, as Obsidian's Live Preview does.** Considered first. `QPlainTextEdit` lays out every character and can't skip some, so hiding means shrinking marks to nothing through their format, which is fragile across fonts and display scaling, or an editor with a text layout of Fernanda's own. Marks dimmed in place, as ghostwriter does, give most of the calm with nothing moving. See [Future.md](Future.md) for hiding as a possibility.
- **A library (libgit2) in place of the installed `git`.** A dependency to build and ship on every platform, and sign-in, which Git's credential managers and SSH agents already handle, would become Fernanda's to do. Calling `git` costs only needing it installed.
- **GitHub Desktop's way of marking changed words:** one stretch from the first changed character to the last, skipped for a line of 1,024 characters or more. In prose a paragraph is one line, so two small edits far apart would mark nearly all of it, and most paragraphs would be skipped. Words are compared instead, with a limit on how large a comparison may grow.
- **`git diff --word-diff` for the changed words.** It prints words between markers rather than the lines the view is built on, needs a second run of `git` per file, and takes its idea of a word from the repository's config.
- **One file of named strings for translation** (Hearth's `Tr.h`: a function per string, all under one context). It would put all the text in one place and keep `lupdate` from filing a string under the wrong class. But every string would move away from the code that shows it, each would need a name kept in step with its text, and one context would merge strings that a language may need to translate differently (a tab's "Close" and the find bar's "Close"). Seeing all the text in one place is what Qt Linguist and the `.ts` files already give, and Linguist offers an existing translation when the same English comes up again. `tr()` where the text is used is how Qt expects it to be done. `lupdate`'s misreadings are rare and easy to spot; see "Translations" in [CodeStyle.md](CodeStyle.md).
