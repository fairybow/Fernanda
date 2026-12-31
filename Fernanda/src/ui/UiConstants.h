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

#include <utility>

#include <QColor>
#include <QPalette>

// Values tuned in code, and constants shared by more than one class, for the
// parts in ui/. Not settings: a setting's default is with the setting, a
// vault's in VaultConfig and the app's in AppConfig
namespace Fernanda::Ui {

// TODO: Layout spacing (e.g., V_LAYOUT_SPACING_1 = 12)

// Preferred (max) and floor (min) tab widths. No setters: nothing needs per-bar
// tuning. -1 uses Qt's default. TAB_HEIGHT is the height of a tab as it's
// drawn; the bar is STYLE_TAB_TOP_GAP taller, for the space the style leaves
// above every tab, so the two are set independently. -1 uses Qt's default
// height, with the gap still added
inline constexpr int MIN_TAB_WIDTH = 75;
inline constexpr int MAX_TAB_WIDTH = 225;
inline constexpr int TAB_HEIGHT = 36;

// The space between the pane's left edge and its first tab
inline constexpr int TAB_ROW_LEFT_MARGIN = 4;

// The close/unpin button on each tab (TabCloseButton). EXTENT is the button's
// square size within the tab; ICON_EXTENT is the square glyph centered inside
// it. The difference between the two is the button's padding — grow the button
// or shrink the glyph for more room around it. The glyph is clamped to the
// button, so ICON_EXTENT larger than EXTENT just fills the button rather than
// overflowing
inline constexpr int TAB_BUTTON_EXTENT = 24;
inline constexpr int TAB_BUTTON_ICON_EXTENT = 16;

// The new-tab + button (NewTabButton), laid beside the bar rather than inside a
// tab. Same EXTENT/ICON_EXTENT meaning as the close button's pair, but an
// independent knob: it sits on the TAB_HEIGHT row next to the tabs, not clamped
// inside a tab, so it can be sized on its own without disturbing the close
// button. Seeded equal to the close button's values; tune here
inline constexpr int NEW_TAB_BUTTON_EXTENT = 24;
inline constexpr int NEW_TAB_BUTTON_ICON_EXTENT = 16;

// The space between the last tab and the + button, and between the button and
// the pane's right edge. The right gap only shows once the tabs fill the row;
// until then the row's slack is already there
inline constexpr int NEW_TAB_BUTTON_LEFT_GAP = 4;
inline constexpr int NEW_TAB_BUTTON_RIGHT_GAP = 6;

// The header over each pane's pages (TabHeader), which holds the back and
// forward arrows and the page's path. HEIGHT is the header's; the arrows'
// EXTENT and ICON_EXTENT mean what the close button's pair does. LEFT_MARGIN is
// the space before the back arrow, ARROW_SPACING the space between the two
// arrows, TITLE_GAP the space between the forward arrow and the path, and
// RIGHT_MARGIN the space after the path. The path starts with the page's tab
// mark, if it has one, MARK_EXTENT square and MARK_GAP before the folders
inline constexpr int TAB_HEADER_HEIGHT = 34;
inline constexpr int TAB_HEADER_BUTTON_EXTENT = 24;
inline constexpr int TAB_HEADER_BUTTON_ICON_EXTENT = 16;
inline constexpr int TAB_HEADER_LEFT_MARGIN = 8;
inline constexpr int TAB_HEADER_ARROW_SPACING = 2;
inline constexpr int TAB_HEADER_TITLE_GAP = 12;
inline constexpr int TAB_HEADER_RIGHT_MARGIN = 12;
inline constexpr int TAB_HEADER_MARK_EXTENT = 12;
inline constexpr int TAB_HEADER_MARK_GAP = 6;

// Whether a new tab shows the header over its page. A new tab never has
// anywhere to step back or forward to, so its header would show only two
// greyed arrows. Off, the page area moves by the header's height when a tab
// switches between a new tab and a file
inline constexpr bool TAB_HEADER_ON_NEW_TAB_PAGE = false;

// The Common Vault glyph, shared by the Common Vault drawer's header and the
// tab mark on a Common Vault file's tab. One path so swapping the Lucide icon
// is a one-place edit
inline constexpr auto COMMON_VAULT_ICON_PATH = ":/lucide/Box.svg";

// The disclosure chevrons, shared by the vault trees' branch column
// (VaultTreeView) and the Common Vault drawer's header (Drawer): Right while
// collapsed, Down while open
inline constexpr auto CHEVRON_DOWN_ICON_PATH = ":/lucide/ChevronDown.svg";
inline constexpr auto CHEVRON_RIGHT_ICON_PATH = ":/lucide/ChevronRight.svg";

// A tab's mark (PageIcon), drawn by the style ahead of the title. Bar-wide:
// Qt has no per-tab icon size. Seeded to match the close button's glyph
inline constexpr int TAB_ICON_EXTENT = 16;

// The shades of the accent color (ui/widgets/Accent.h), each worked out from
// whatever the accent is. FADED_ALPHA is the strength of the band behind
// selected text and of the wash over a drop target, and LINE_HIGHLIGHT_ALPHA of
// the band behind the current line, unless a custom theme has its own. A filled
// button is HOVERED_LIGHTER percent as light under the pointer, and
// PRESSED_DARKER percent as dark held down
inline constexpr qreal ACCENT_FADED_ALPHA = 0.35;
inline constexpr qreal ACCENT_LINE_HIGHLIGHT_ALPHA = 0.18;
inline constexpr int ACCENT_HOVERED_LIGHTER = 108;
inline constexpr int ACCENT_PRESSED_DARKER = 115;

// The round swatches in the settings (Swatch), EXTENT across. The color is
// RING_MARGIN inside that, leaving room for a ring RING_WIDTH thick around it,
// in FOCUS_RING_ROLE while the swatch has the keyboard's focus
inline constexpr int SWATCH_EXTENT = 30;
inline constexpr qreal SWATCH_RING_MARGIN = 3.0;
inline constexpr qreal SWATCH_RING_WIDTH = 1.5;
inline constexpr auto SWATCH_FOCUS_RING_ROLE = QPalette::WindowText;

// The themes' control in the settings (ThemePicker): a swatch for each choice,
// with SPACING between two. LIGHT and DARK are the editor's own page colors in
// the two (ThemePalettes), fixed, since a swatch shows a choice rather than
// what's in use
inline constexpr int THEME_PICKER_SPACING = 6;
inline constexpr auto THEME_SWATCH_LIGHT = QColor(255, 255, 255);
inline constexpr auto THEME_SWATCH_DARK = QColor(45, 45, 45);
inline constexpr auto THEME_SWATCH_OUTLINE_ROLE = QPalette::PlaceholderText;

// The custom theme's circle, a gradient across it from corner to corner in the
// colors and spacing of Fernanda's icon (docs/Branding.md), and the drop-down
// list beside the circles, as wide as the font pickers under it
inline constexpr std::pair<qreal, QColor> THEME_SWATCH_CUSTOM[] = {
    { 0.0,  QColor(0x7c, 0xe1, 0xf9) },
    { 0.25, QColor(0x3b, 0xb0, 0xf3) },
    { 0.75, QColor(0x91, 0x94, 0xf2) },
    { 1.0,  QColor(0xf9, 0xb3, 0xf9) }
};
inline constexpr int THEME_BOX_MIN_CHARS = 24;

// What a custom theme's file leaves out (ThemePalettes), each worked out by
// moving its background this far toward its text: muted text, a disabled
// control's text, the rules between things, a button, and a box to type in.
// MUTED is well past half, since a theme's own two colors may be close together
inline constexpr qreal THEME_MUTED_STRENGTH = 0.7;
inline constexpr qreal THEME_DISABLED_STRENGTH = 0.45;
inline constexpr qreal THEME_RULE_STRENGTH = 0.2;
inline constexpr qreal THEME_BUTTON_STRENGTH = 0.1;
inline constexpr qreal THEME_FIELDS_STRENGTH = 0.06;

// The accent color's control in the settings (AccentColorPicker): a swatch,
// and SPACING before it the reset button, whose EXTENT/ICON_EXTENT mean what
// the tab buttons' pair means. ICON_ROLE is one whose Disabled color differs,
// so the button greys while there's nothing to reset
inline constexpr int ACCENT_PICKER_SPACING = 6;
inline constexpr int ACCENT_RESET_BUTTON_EXTENT = 28;
inline constexpr int ACCENT_RESET_BUTTON_ICON_EXTENT = 16;
inline constexpr auto ACCENT_RESET_BUTTON_ICON_ROLE = QPalette::ButtonText;

// Glyph tints: the palette role each Lucide glyph is recolored from, one knob
// per glyph so any two can be matched or set apart. Folder and FolderOpen
// share a role (one folder, two states), as do the tree's ChevronDown and
// ChevronRight.
//
// Every glyph follows its widget's current color group, like everything Qt
// paints itself. A palette holds three color sets — Active, Inactive, Disabled
// — and a role resolves against whichever one the widget is in now (Disabled
// if disabled, Inactive if its window lacks focus, else Active). So these
// roles never name a group, and a palette that defines Inactive or Disabled
// colors restyles the glyphs with no change here.
//
// The Common Vault drawer's header has three knobs — chevron, Common Vault
// glyph, and the title's own pen (not a glyph, but kept beside the two it
// sits with). All seeded to ButtonText, the pen a button draws its label
// with, so the row reads as one color under any palette; set any apart here.
// The vault switcher's glyph takes ButtonText too, the pen it draws the vault
// name with
inline constexpr auto TREE_FILE_ICON_ROLE = QPalette::PlaceholderText;
inline constexpr auto TREE_FOLDER_ICON_ROLE = QPalette::PlaceholderText;
inline constexpr auto TREE_CHEVRON_ICON_ROLE = QPalette::PlaceholderText;
inline constexpr auto TREE_ORDER_ICON_ROLE = QPalette::PlaceholderText;
inline constexpr auto DRAWER_CHEVRON_ICON_ROLE = QPalette::PlaceholderText;
inline constexpr auto DRAWER_COMMON_VAULT_ICON_ROLE = QPalette::PlaceholderText;
inline constexpr auto DRAWER_TITLE_ROLE = QPalette::PlaceholderText;
inline constexpr auto MENU_BUTTON_ICON_ROLE = QPalette::PlaceholderText;
inline constexpr auto SETTINGS_BUTTON_ICON_ROLE = QPalette::PlaceholderText;
inline constexpr auto FOCUS_TIMER_ICON_ROLE = QPalette::PlaceholderText;
inline constexpr auto VAULT_ORDER_BUTTON_ICON_ROLE = QPalette::PlaceholderText;
inline constexpr auto TAB_CLOSE_ICON_ROLE = QPalette::WindowText;
inline constexpr auto TAB_PIN_ICON_ROLE = QPalette::Accent;
inline constexpr auto NEW_TAB_ICON_ROLE = QPalette::WindowText;
inline constexpr auto TAB_MARK_ICON_ROLE = QPalette::PlaceholderText;
// The header's arrows are greyed while disabled, which only a role whose
// Disabled color differs shows. PlaceholderText is the same in every group, so
// a disabled arrow in it would look like an enabled one
inline constexpr auto TAB_HEADER_BACK_ICON_ROLE = QPalette::Text;
inline constexpr auto TAB_HEADER_FORWARD_ICON_ROLE = QPalette::Text;
inline constexpr auto TAB_HEADER_MARK_ICON_ROLE = QPalette::PlaceholderText;

// The path in a pane's header (TabHeader): its folders and separators, muted,
// and the page's name. The header sits on the page, in its color (Base), so
// the name takes the pen text is drawn with there
inline constexpr auto TAB_HEADER_FOLDER_ROLE = QPalette::PlaceholderText;
inline constexpr auto TAB_HEADER_TITLE_ROLE = QPalette::Text;

inline constexpr int DEFAULT_VAULT_WINDOW_WIDTH = 800;
inline constexpr int DEFAULT_VAULT_WINDOW_HEIGHT = 600;
inline constexpr int DEFAULT_POPOUT_WINDOW_WIDTH = 600;
inline constexpr int DEFAULT_POPOUT_WINDOW_HEIGHT = 600;

inline constexpr int MAX_DRAG_PIXMAP_WIDTH = 220;

// The wash painted over a drop target — an editor leaf for a tab or file drop,
// the destination folder for an entry move. Highlight is the faded accent
// (ui/widgets/Accent.h). One role, two widgets
inline constexpr auto DROP_OVERLAY_ROLE = QPalette::Highlight;

// What dropping a tab on the center of a page does, away from the tab bar and
// the edges that split. On, the tab joins that page's pane. Off, it pops out
// into a new window
inline constexpr bool TAB_DROP_CENTER_ADDS_TAB = false;

// A divider that can be dragged (Splitter), while it's lit: under the pointer,
// or being dragged. WIDTH is how thick it's drawn, over the widgets beside it,
// and must be odd, to stay centered, and no more than the five pixels Qt gives
// the handle. Unlit, it's the style's one-pixel divider
inline constexpr int SPLITTER_LIT_WIDTH = 3;
inline constexpr auto SPLITTER_LIT_ROLE = QPalette::Accent;

// How long a collapsed folder must be hovered before it opens under a drag.
// Fed to QTreeView::setAutoExpandDelay, whose own timer does the expanding
inline constexpr int TREE_AUTO_EXPAND_MS = 700;

// The line between two rows of a vault tree where a dragged entry would land
// (VaultTreeView). EDGE is how much of a folder's row, at its top and at its
// bottom, means beside the folder rather than into it, as a share of the row's
// height
inline constexpr int TREE_DROP_LINE_THICKNESS = 2;
inline constexpr auto TREE_DROP_LINE_ROLE = QPalette::Accent;
inline constexpr qreal TREE_DROP_EDGE = 0.25;

// The labels at the right end of an item-view row (ui/widgets/RowBadges.h): a
// vault tree's file extensions, and Go to File's RECENT and COMMON.
// FONT_SCALE shrinks the row's font for the letters; H_PADDING / V_PADDING
// are the room between the letters and a label's edge; RIGHT_MARGIN insets the
// last label from the view's right edge, SPACING separates two labels, and GAP
// is the least room kept between an elided name and the first. A label drawn
// with a border has one BORDER_WIDTH wide, rounded by RADIUS. RIGHT_MARGIN and
// GAP also place whatever else is at a row's right end: a folder's order mark
// (TREE_ORDER_ICON_*), and a Git change's mark
inline constexpr qreal ROW_BADGE_FONT_SCALE = 0.8;
inline constexpr int ROW_BADGE_H_PADDING = 4;
inline constexpr int ROW_BADGE_V_PADDING = 1;
inline constexpr int ROW_BADGE_RIGHT_MARGIN = 6;
inline constexpr int ROW_BADGE_SPACING = 4;
inline constexpr int ROW_BADGE_GAP = 8;
inline constexpr qreal ROW_BADGE_BORDER_WIDTH = 1.0;
inline constexpr int ROW_BADGE_RADIUS = 3;

// The file / folder glyph left of each row's name in the vault trees
// (VaultTreeItemDelegate). ENABLED false skips them outright: nothing is
// rendered and no decoration room is reserved, so rows lay out as before.
// EXTENT is the glyph's square size
inline constexpr auto TREE_ICONS_ENABLED = true;
inline constexpr int TREE_ICON_EXTENT = 14;

// The mark at the right end of a folder's row, where a file's extension goes,
// when the folder is in an order of the user's own (VaultTreeItemDelegate).
// ENABLED false leaves it out. EXTENT is its square size
inline constexpr auto TREE_ORDER_ICON_ENABLED = true;
inline constexpr int TREE_ORDER_ICON_EXTENT = 14;

// The expand / collapse chevron in the vault trees' branch column
// (VaultTreeView), centered in its row's own indentation cell. Clamped to the
// cell's width and the row's height, so an over-large value fills the cell
// rather than overflowing into the name
inline constexpr int TREE_CHEVRON_EXTENT = 12;

// What the Common Vault drawer's header shows after its chevron (Drawer): the
// title alone, the Common Vault glyph then the title, or the glyph alone. A
// mode without the glyph never renders it. Icon still sets the title on the
// header — it stays the button's accessible name — and shows it as a tooltip,
// but doesn't paint it
enum class DrawerLabel
{
    Title,
    IconAndTitle,
    Icon
};

inline constexpr auto COMMON_DRAWER_LABEL = DrawerLabel::Icon;

// How the Common Vault drawer's header shows hover and press (Drawer). Row is
// the rounded wash a tree row or flat button shows, inset STYLE_ROW_INSET from
// the header's sides and DRAWER_HEADER_ROW_PADDING from its top and bottom;
// the header grows by that padding above and below, so the wash keeps
// DRAWER_HEADER_HEIGHT. Band fills the whole header, square, and adds no
// padding
enum class DrawerHeaderWash
{
    Row,
    Band
};

inline constexpr auto DRAWER_HEADER_WASH = DrawerHeaderWash::Band;
inline constexpr int DRAWER_HEADER_ROW_PADDING = 3;

// The Common Vault drawer's header row (Drawer): chevron, then the Common
// Vault glyph and/or the title, per COMMON_DRAWER_LABEL. HEIGHT is the row's
// fixed height, and so also the collapsed drawer's height; LEFT_PADDING insets
// the chevron from the header's left edge. Each gap is named for the item on
// its left: CHEVRON_SPACING follows the chevron (to the glyph, or the title
// when there's no glyph); COMMON_VAULT_ICON_SPACING follows the glyph (to the
// title — unused in Icon). The two EXTENTs are the glyphs' square sizes, each
// clamped to HEIGHT; a clamp never shifts what follows. A fixed height doesn't
// track the font: a larger UI font clips the title rather than growing the row
inline constexpr int DRAWER_HEADER_HEIGHT = 26;
inline constexpr int DRAWER_HEADER_LEFT_PADDING = 8;
inline constexpr int DRAWER_CHEVRON_SPACING = 6;
inline constexpr int DRAWER_COMMON_VAULT_ICON_SPACING = 6;
inline constexpr int DRAWER_CHEVRON_EXTENT = 12;
inline constexpr int DRAWER_COMMON_VAULT_ICON_EXTENT = 12;

// A button that opens a menu (MenuButton): its glyph, then its text, as the
// vault switcher shows ChevronsUpDown and the vault name. The three knobs mean
// what the drawer header's do. LEFT_PADDING is measured from the button's own
// edge, frame included; 4 is where the style's own label would put the glyph.
// The vault switcher's is VAULT_SWITCHER_HEIGHT tall
inline constexpr int MENU_BUTTON_LEFT_PADDING = 8;
inline constexpr int MENU_BUTTON_ICON_SPACING = 6;
inline constexpr int MENU_BUTTON_ICON_EXTENT = 14;
inline constexpr int VAULT_SWITCHER_HEIGHT = 28;

// The settings gear right of the vault switcher (SettingsButton), Obsidian's
// vault profile row. EXTENT/ICON_EXTENT mean what the tab buttons' pair means;
// EXTENT is seeded to VAULT_SWITCHER_HEIGHT so the gear is a square the row's
// own height
inline constexpr int SETTINGS_BUTTON_EXTENT = VAULT_SWITCHER_HEIGHT;
inline constexpr int SETTINGS_BUTTON_ICON_EXTENT = 16;

// The focus timer's button left of the gear (FocusTimerButton), the gear's
// size. Its glyph is smaller, to sit inside a ring showing what is left of
// the period: RING_INSET is the ring's distance from the button's edge and
// RING_WIDTH its stroke. The ring is drawn in RING_ROLE while a period runs
// and once one has run out, PAUSED_RING_ROLE while paused, and its track in
// the style's divider. The glyph's tint is FOCUS_TIMER_ICON_ROLE, with the
// other glyphs' roles
inline constexpr int FOCUS_TIMER_BUTTON_EXTENT = SETTINGS_BUTTON_EXTENT;
inline constexpr int FOCUS_TIMER_BUTTON_ICON_EXTENT = 12;
inline constexpr qreal FOCUS_TIMER_RING_INSET = 3.0;
inline constexpr qreal FOCUS_TIMER_RING_WIDTH = 1.5;
inline constexpr auto FOCUS_TIMER_RING_ROLE = QPalette::Accent;
inline constexpr auto FOCUS_TIMER_PAUSED_RING_ROLE = QPalette::PlaceholderText;
inline constexpr auto FOCUS_TIMER_FOCUS_ICON_PATH = ":/lucide/Timer.svg";
inline constexpr auto FOCUS_TIMER_BREAK_ICON_PATH = ":/lucide/Coffee.svg";

// The space around the sidebar's footer, the row holding the vault switcher
// and the gear (Sidebar): from the sidebar's left edge, from the line above
// it, from the sidebar's right edge, and from the window's bottom edge
inline constexpr int SIDEBAR_FOOTER_LEFT_MARGIN = 4;
inline constexpr int SIDEBAR_FOOTER_TOP_MARGIN = 4;
inline constexpr int SIDEBAR_FOOTER_RIGHT_MARGIN = 4;
inline constexpr int SIDEBAR_FOOTER_BOTTOM_MARGIN = 0;

// The row of page buttons at the top of the sidebar (SidebarPages), shown
// while there's more than one page: Files, and Git. Each button is EXTENT
// square, the footer's buttons' size, with its glyph ICON_EXTENT square. A
// button's glyph is in ICON_ROLE, muted, and the active page's in
// ACTIVE_ICON_ROLE, the text's own color, marked as ACTIVE_MARK says. The
// buttons are SPACING apart. The margins keep the washes off the sidebar's
// edges and the page below, as the footer's do. Files is FILES_ICON_PATH and
// Git is GIT_ICON_PATH, a folder with Git's mark, set apart from the branch
// glyph the Git page's branch button shows
inline constexpr int SIDEBAR_PAGE_BUTTON_EXTENT = SETTINGS_BUTTON_EXTENT;

// How the active page's button is marked (SidebarPages), beyond its glyph's
// color. None adds nothing; Wash lays the selected-row shade under it
// (Style::selectedWash); Accent fills it with the accent, its glyph in the
// accent's text color, as a checked GlyphButton is drawn
enum class SidebarPageButtonMark
{
    None,
    Wash,
    Accent
};

inline constexpr auto SIDEBAR_PAGE_BUTTON_ACTIVE_MARK =
    SidebarPageButtonMark::None;
inline constexpr int SIDEBAR_PAGE_BUTTON_ICON_EXTENT = 16;
inline constexpr auto SIDEBAR_PAGE_BUTTON_ICON_ROLE = QPalette::PlaceholderText;
inline constexpr auto SIDEBAR_PAGE_BUTTON_ACTIVE_ICON_ROLE =
    QPalette::ButtonText;
inline constexpr int SIDEBAR_PAGE_BUTTON_SPACING = 2;
inline constexpr int SIDEBAR_PAGES_LEFT_MARGIN = 4;
inline constexpr int SIDEBAR_PAGES_TOP_MARGIN = 4;
inline constexpr int SIDEBAR_PAGES_RIGHT_MARGIN = 4;
inline constexpr int SIDEBAR_PAGES_BOTTOM_MARGIN = 4;
inline constexpr auto SIDEBAR_FILES_ICON_PATH = ":/lucide/ListTree.svg";
inline constexpr auto SIDEBAR_GIT_ICON_PATH = ":/lucide/FolderGit2.svg";

// The sidebar's Git page (GitPage): the list of changed files, and
// MUTED_TEXT_ROLE for the line shown in its place when there are none. Each
// row has its file's folder after its name, as a muted label (RowBadges), and
// its change's mark against its right edge, CHANGE_ICON_EXTENT square, in a
// fixed color for each kind of change: the palette has no role for added or
// removed, and these read on a light page and a dark one alike. A row's name
// has first claim on its width, and the folder's label takes what's left
inline constexpr auto GIT_PAGE_MUTED_TEXT_ROLE = QPalette::PlaceholderText;
inline constexpr int GIT_CHANGE_ICON_EXTENT = 14;
inline constexpr auto GIT_ADDED_COLOR = QColor(46, 160, 67);
inline constexpr auto GIT_MODIFIED_COLOR = QColor(210, 153, 34);
inline constexpr auto GIT_DELETED_COLOR = QColor(248, 81, 73);
inline constexpr auto GIT_RENAMED_COLOR = QColor(56, 139, 253);
inline constexpr auto GIT_CONFLICTED_COLOR = QColor(248, 81, 73);

// The Git page's check-all box, above the list, HEADER_V_MARGIN above and
// below; its left edge lines up with the rows' checkboxes on its own. The
// commit box below the list is COMMIT_MARGIN from the page's edges, with
// COMMIT_SPACING between the summary, the description, and the button. The
// description is DESCRIPTION_LINES lines of its font tall
inline constexpr int GIT_PAGE_HEADER_V_MARGIN = 6;
inline constexpr int GIT_PAGE_COMMIT_MARGIN = 4;
inline constexpr int GIT_PAGE_COMMIT_SPACING = 6;
inline constexpr int GIT_PAGE_DESCRIPTION_LINES = 3;

// The notice in the Git page's place when Git refuses to trust the repository:
// TRUST_MARGIN from the page's edges, with TRUST_SPACING between its title, its
// text, and its button
inline constexpr int GIT_PAGE_TRUST_MARGIN = 12;
inline constexpr int GIT_PAGE_TRUST_SPACING = 8;

// The row at the top of the Git page: the branch button (GitBranchButton),
// taking the width, and the sync button (GitSyncButton) at its right, both
// VAULT_SWITCHER_HEIGHT tall. The margins keep their washes off the sidebar's
// edges and the page buttons above, as the footer's do. The sync button keeps
// SYNC_BUTTON_PADDING at its sides, has its glyph SYNC_BUTTON_ICON_EXTENT
// square in SYNC_BUTTON_ICON_ROLE, and its counts SYNC_BUTTON_SPACING after
// the glyph. While a sync runs the glyph turns SYNC_SPIN_DEGREES every
// SYNC_SPIN_INTERVAL_MS
inline constexpr int GIT_PAGE_TOP_ROW_LEFT_MARGIN = 4;
inline constexpr int GIT_PAGE_TOP_ROW_TOP_MARGIN = 0;
inline constexpr int GIT_PAGE_TOP_ROW_RIGHT_MARGIN = 4;
inline constexpr int GIT_PAGE_TOP_ROW_BOTTOM_MARGIN = 0;
inline constexpr int GIT_SYNC_BUTTON_PADDING = 8;
inline constexpr int GIT_SYNC_BUTTON_ICON_EXTENT = 14;
inline constexpr int GIT_SYNC_BUTTON_SPACING = 4;
inline constexpr auto GIT_SYNC_BUTTON_ICON_ROLE = QPalette::PlaceholderText;
inline constexpr int GIT_SYNC_SPIN_INTERVAL_MS = 30;
inline constexpr qreal GIT_SYNC_SPIN_DEGREES = 12.0;

// The New Branch dialog (GitNewBranchDialog): at least MIN_WIDTH wide. The
// line saying what a fixed name becomes is in NOTE_ROLE
inline constexpr int GIT_NEW_BRANCH_DIALOG_MIN_WIDTH = 360;
inline constexpr auto GIT_NEW_BRANCH_NOTE_ROLE = QPalette::PlaceholderText;

// A diff's tab (GitDiffPage, GitDiffView). The tab is marked with
// DIFF_PAGE_ICON_PATH, so it isn't taken for its file's own tab. An added
// line is tinted ADDED_BACKGROUND and a removed one REMOVED_BACKGROUND, across
// the text and the gutter. Each has an alpha, so it tints the page rather than
// covering it, on a light page or a dark one. The words that changed within a
// line are tinted again, with ADDED_WORD_BACKGROUND or REMOVED_WORD_BACKGROUND
// over the line's tint. HEADER_ROLE is the pen of each hunk's @@ line and of
// the note that a file ends without a line break, and NUMBER_ROLE the
// gutter's. The gutter is GUTTER_PADDING on each side of its two columns of
// numbers, which are GUTTER_SPACING apart, and TEXT_PADDING more on its right,
// between the numbers and the text. MUTED_TEXT_ROLE is the pen of the line
// shown in the diff's place when there's none to show
inline constexpr auto GIT_DIFF_PAGE_ICON_PATH = ":/lucide/FileDiff.svg";
inline constexpr auto GIT_DIFF_ADDED_BACKGROUND = QColor(46, 160, 67, 56);
inline constexpr auto GIT_DIFF_REMOVED_BACKGROUND = QColor(248, 81, 73, 56);
inline constexpr auto GIT_DIFF_ADDED_WORD_BACKGROUND = QColor(46, 160, 67, 110);
inline constexpr auto GIT_DIFF_REMOVED_WORD_BACKGROUND =
    QColor(248, 81, 73, 110);
inline constexpr auto GIT_DIFF_HEADER_ROLE = QPalette::PlaceholderText;
inline constexpr auto GIT_DIFF_NUMBER_ROLE = QPalette::PlaceholderText;
inline constexpr auto GIT_DIFF_MUTED_TEXT_ROLE = QPalette::PlaceholderText;
inline constexpr int GIT_DIFF_GUTTER_PADDING = 8;
inline constexpr int GIT_DIFF_GUTTER_SPACING = 8;
inline constexpr int GIT_DIFF_TEXT_PADDING = 8;

// The settings dialog (SettingsDialog): its opening size; the navigation
// column's fixed width, and the margin around (and gap within) that column;
// the margin around a page's rows. GROUP_TITLE_ROLE tints the nav's group
// titles ("Options"). An item's foreground is a fixed color, not a role, so
// the dialog reads this when it adds a title and again on every PaletteChange
inline constexpr int SETTINGS_DIALOG_WIDTH = 860;
inline constexpr int SETTINGS_DIALOG_HEIGHT = 600;
inline constexpr int SETTINGS_NAV_WIDTH = 200;
inline constexpr int SETTINGS_NAV_MARGIN = 12;
inline constexpr int SETTINGS_PAGE_MARGIN = 24;
inline constexpr auto SETTINGS_NAV_GROUP_TITLE_ROLE = QPalette::PlaceholderText;

// The vault picker (ManageVaults): its size, which is fixed, unless its
// contents need more
inline constexpr int MANAGE_VAULTS_WIDTH = 560;
inline constexpr int MANAGE_VAULTS_HEIGHT = 380;

// The glyph beside a vault whose folder is missing, in the vault picker's
// list. EXTENT is its square size, the vault trees' icon size. Tinted with ROLE
// from the Disabled group, as the row's greyed name is drawn
inline constexpr int MANAGE_VAULTS_MISSING_ICON_EXTENT = TREE_ICON_EXTENT;
inline constexpr auto MANAGE_VAULTS_MISSING_ICON_ROLE = QPalette::Text;

// The order button over the vault picker's list (VaultOrderButton), level with
// the list's title. EXTENT/ICON_EXTENT mean what the tab buttons' pair means
inline constexpr int VAULT_ORDER_BUTTON_EXTENT = 24;
inline constexpr int VAULT_ORDER_BUTTON_ICON_EXTENT = 16;

// The licenses dialog (LicensesDialog): its opening size, and the width of the
// list of works down its left
inline constexpr int LICENSES_DIALOG_WIDTH = 860;
inline constexpr int LICENSES_DIALOG_HEIGHT = 600;
inline constexpr int LICENSES_LIST_WIDTH = 200;

// The writing history dialog (WritingHistoryDialog): its least width. Its
// height is what its rows need
inline constexpr int WRITING_HISTORY_DIALOG_MIN_WIDTH = 520;

// One row on a settings page (SettingRow): V_PADDING above and below its
// content; INFO_SPACING between the name and its description;
// CONTROL_SPACING the least gap between the text and the control. The
// description is set smaller (FONT_SCALE) in a muted role. The line above each
// row (SettingRule) is a hairline in RULE_ROLE, down the middle of a widget
// RULE_WIDTH thick, which also sets off the settings dialog's list. A section
// heading (SettingHeading) gets TOP_PADDING above it and BOTTOM_PADDING before
// its first row
inline constexpr int SETTING_ROW_V_PADDING = 12;
inline constexpr int SETTING_ROW_INFO_SPACING = 4;
inline constexpr int SETTING_ROW_CONTROL_SPACING = 24;
inline constexpr qreal SETTING_DESCRIPTION_FONT_SCALE = 0.9;
inline constexpr auto SETTING_DESCRIPTION_ROLE = QPalette::PlaceholderText;
inline constexpr auto SETTING_ROW_RULE_ROLE = QPalette::Mid;
inline constexpr int SETTING_ROW_RULE_WIDTH = 1;
inline constexpr int SETTING_HEADING_TOP_PADDING = 16;
inline constexpr int SETTING_HEADING_BOTTOM_PADDING = 8;

// The on/off switch (ToggleSwitch), drawn as Obsidian's. WIDTH x HEIGHT is the
// pill, and the thumb, THUMB_DIAMETER across in THUMB_COLOR, slides over it in
// ANIMATION_MS. On, the track is ON_TRACK_ROLE (the accent). Off, it's a grey
// that shows on a light page and a dark one: the window's color moved
// OFF_TRACK_STRENGTH of the way to its text's. In between, a blend of the two
inline constexpr int TOGGLE_WIDTH = 40;
inline constexpr int TOGGLE_HEIGHT = 22;
inline constexpr qreal TOGGLE_THUMB_DIAMETER = 16.0;
inline constexpr auto TOGGLE_THUMB_COLOR = QColor(255, 255, 255);
inline constexpr int TOGGLE_ANIMATION_MS = 150;
inline constexpr auto TOGGLE_ON_TRACK_ROLE = QPalette::Accent;
inline constexpr qreal TOGGLE_OFF_TRACK_STRENGTH = 0.15;

// How faded a disabled switch is drawn (1.0 is not at all)
inline constexpr qreal TOGGLE_DISABLED_OPACITY = 0.4;

// The switch's keyboard-focus ring: a pill outline FOCUS_MARGIN outside the
// track on every side (the widget is that much larger than the pill, so the
// ring isn't clipped), RING_WIDTH thick, in RING_ROLE
inline constexpr int TOGGLE_FOCUS_MARGIN = 3;
inline constexpr qreal TOGGLE_FOCUS_RING_WIDTH = 1.5;
inline constexpr auto TOGGLE_FOCUS_RING_ROLE = QPalette::WindowText;

// The slider with a value readout (DisplaySlider), as on the settings page's
// Font size row: MIN_WIDTH is the slider's least width, READOUT_SPACING the
// gap between it and the number, and READOUT_DIGITS the fewest digits the
// readout makes room for, so every slider in the settings is one length
inline constexpr int DISPLAY_SLIDER_MIN_WIDTH = 160;
inline constexpr int DISPLAY_SLIDER_READOUT_SPACING = 8;
inline constexpr int DISPLAY_SLIDER_READOUT_DIGITS = 3;

// The font family picker (FontFamilyBox) is as wide as this many characters,
// however long the longest installed family name is
inline constexpr int FONT_FAMILY_BOX_MIN_CHARS = 24;

// The Go to File switcher (FileSwitcher), placed top-center over its host
// window. WIDTH is clamped to the host's width; TOP_OFFSET is the gap between
// the host's top edge and the switcher's. MARGIN surrounds its contents and
// SPACING separates the field, the hint, and the list
inline constexpr int FILE_SWITCHER_WIDTH = 560;
inline constexpr int FILE_SWITCHER_HEIGHT = 360;
inline constexpr int FILE_SWITCHER_TOP_OFFSET = 80;
inline constexpr int FILE_SWITCHER_MARGIN = 12;
inline constexpr int FILE_SWITCHER_SPACING = 8;

// The window status bar's items (WordCounter, CursorPosition). TEXT_ROLE is the
// pen their text is drawn with, muted like the sidebar's chrome. ITEM_H_PADDING
// is the space kept left and right of each item's text, so two items side by
// side sit twice that apart
inline constexpr auto STATUS_BAR_TEXT_ROLE = QPalette::PlaceholderText;
inline constexpr int STATUS_BAR_ITEM_H_PADDING = 8;

// The status bar's update notice (UpdateNotice), left of the other items.
// EXTENT/ICON_EXTENT mean what the tab buttons' pair means. The glyph is in the
// accent color, to be noticed
inline constexpr auto UPDATE_NOTICE_ICON_PATH = ":/lucide/ArrowDownToLine.svg";
inline constexpr int UPDATE_NOTICE_EXTENT = 20;
inline constexpr int UPDATE_NOTICE_ICON_EXTENT = 14;
inline constexpr auto UPDATE_NOTICE_ICON_ROLE = QPalette::Accent;

// A checkable GlyphButton while it's checked: its panel filled with
// CHECKED_PANEL_ROLE, and its glyph in the color that reads on that
// (Accent::textOn) in place of its own tint
inline constexpr auto GLYPH_BUTTON_CHECKED_PANEL_ROLE = QPalette::Accent;

// Fernanda's style (Style). Shades the palette has no role for are its text
// color at an alpha, drawn over whatever is behind them: HOVER under the
// pointer, PRESSED held down (and a checked tool button), SELECTED for a
// selected row or menu item (SELECTED_HOVER for one that's both), DIVIDER for
// the one-pixel lines (splitter handles, between tabs, menu separators),
// CONTROL_BORDER around a button, combo box, field, framed list, or menu.
// MUTED_TEXT is the title of a tab that isn't current, and a combo box's arrow
inline constexpr qreal STYLE_HOVER_ALPHA = 0.06;
inline constexpr qreal STYLE_PRESSED_ALPHA = 0.12;
inline constexpr qreal STYLE_SELECTED_ALPHA = 0.10;
inline constexpr qreal STYLE_SELECTED_HOVER_ALPHA = 0.14;
inline constexpr qreal STYLE_DIVIDER_ALPHA = 0.12;
inline constexpr qreal STYLE_CONTROL_BORDER_ALPHA = 0.18;
inline constexpr qreal STYLE_MUTED_TEXT_ALPHA = 0.6;

// Rounded corners (Style): a tool button's wash (and a hovered tab's), a push
// button, combo box, field, or framed list, an item-view row's wash (and a
// menu item's), and the current tab's top
inline constexpr int STYLE_TOOL_BUTTON_RADIUS = 4;
inline constexpr int STYLE_CONTROL_RADIUS = 6;
inline constexpr int STYLE_ROW_RADIUS = 4;
inline constexpr int STYLE_TAB_RADIUS = 6;

// In a light palette, the window's color is moved this far toward the page's
// (Style): 0 keeps the platform's own, 1 is the page's. A dark palette is left
// as it is
inline constexpr qreal STYLE_WINDOW_TOWARD_BASE = 0.6;

// Tabs (Style). TAB_TOP_GAP is left above every tab, so the current one's
// rounded top shows against the bar (the bar is TAB_HEIGHT plus this). A
// hovered tab's wash is inset TAB_HOVER_INSET, and the divider between tabs
// stops TAB_DIVIDER_MARGIN short of the tab's top and bottom.
// TAB_HOVER_HIDES_DIVIDERS removes the dividers on both sides of a hovered
// tab; off, a hovered tab keeps both
inline constexpr int STYLE_TAB_TOP_GAP = 4;
inline constexpr int STYLE_TAB_HOVER_INSET = 3;
inline constexpr int STYLE_TAB_DIVIDER_MARGIN = 8;
inline constexpr bool STYLE_TAB_HOVER_HIDES_DIVIDERS = false;

// Item-view rows (Style). Every row's wash, in a tree or a list, is inset
// ROW_INSET from the view's sides (the drawer header's Row wash is too). A
// tree's rows are TREE_ROW_V_PADDING taller above and below their text, and
// keep it TREE_ROW_TEXT_MARGIN (plus one) from their sides
inline constexpr int STYLE_ROW_INSET = 4;
inline constexpr int STYLE_TREE_ROW_V_PADDING = 3;
inline constexpr int STYLE_TREE_ROW_TEXT_MARGIN = 6;

// Lists, any item view but a tree (Style): Go to File, the settings
// navigation. Their rows are LIST_ROW_V_PADDING taller above and below their
// text and keep it LIST_ROW_TEXT_MARGIN (plus one) from their sides; a framed
// list's rows are LIST_FRAME_PADDING inside its border. The selected row is
// marked by a rounded bar in the accent, LIST_INDICATOR_WIDTH by
// LIST_INDICATOR_HEIGHT, LIST_INDICATOR_INSET inside the row's wash
inline constexpr int STYLE_LIST_ROW_V_PADDING = 9;
inline constexpr int STYLE_LIST_ROW_TEXT_MARGIN = 12;
inline constexpr int STYLE_LIST_FRAME_PADDING = 4;
inline constexpr int STYLE_LIST_INDICATOR_WIDTH = 3;
inline constexpr int STYLE_LIST_INDICATOR_HEIGHT = 16;
inline constexpr int STYLE_LIST_INDICATOR_INSET = 1;

// Text fields and combo boxes (Style). A framed field keeps its text
// FIELD_H_PADDING from its sides and is FIELD_V_PADDING taller above and below.
// A combo box has FIELD_H_PADDING between its text and its arrow, and the arrow
// is inset COMBO_ARROW_INSET within its sub-rect. Its drop-down list, drawn as
// a menu, has its window COMBO_POPUP_OVERHANG wider than the box on each side:
// the menu's shadow margin, plus enough that the rows' text starts where the
// box's does. The rows are COMBO_ROW_V_PADDING taller above and below their
// text and keep it COMBO_ROW_TEXT_MARGIN (plus one) from their sides
inline constexpr int STYLE_FIELD_H_PADDING = 6;
inline constexpr int STYLE_FIELD_V_PADDING = 2;

// Multi-line text boxes with a frame (Style), such as the Git page's
// description: framed as a field is, with the text TEXT_BOX_FRAME_WIDTH inside
// the border, enough to clear its rounded corners
inline constexpr int STYLE_TEXT_BOX_FRAME_WIDTH = 3;

// Checkboxes (Style), a QCheckBox's and an item view's: a rounded square,
// CHECKBOX_RADIUS at its corners. Off, it's the page's color inside a field's
// border. On, or partly on, it's filled with CHECKBOX_ON_ROLE, and holds a
// check, or a dash, in the color that reads on that (Accent::textOn),
// CHECKBOX_MARK_WIDTH thick. A disabled one is drawn at
// CHECKBOX_DISABLED_OPACITY
inline constexpr int STYLE_CHECKBOX_RADIUS = 3;
inline constexpr auto STYLE_CHECKBOX_ON_ROLE = QPalette::Accent;
inline constexpr qreal STYLE_CHECKBOX_MARK_WIDTH = 1.5;
inline constexpr qreal STYLE_CHECKBOX_DISABLED_OPACITY = 0.4;
inline constexpr int STYLE_COMBO_ARROW_INSET = 2;
inline constexpr int STYLE_COMBO_POPUP_OVERHANG = 9;
inline constexpr int STYLE_COMBO_ROW_V_PADDING = 6;
inline constexpr int STYLE_COMBO_ROW_TEXT_MARGIN = 7;

// The most rows a drop-down list shows before it scrolls, for those that can
// be long (QComboBox::setMaxVisibleItems)
inline constexpr int COMBO_MAX_VISIBLE_ITEMS = 12;

// Menus (Style). The panel is rounded to MENU_RADIUS inside a margin of
// MENU_SHADOW pixels that holds its shadow, each step of which is up to
// MENU_SHADOW_ALPHA black. Items sit MENU_H_PADDING from the panel's sides
// and MENU_V_PADDING from its top and bottom; each is MENU_ITEM_V_PADDING
// taller above and below its text, and its wash is inset MENU_ITEM_INSET from
// its sides. Fusion leaves room left of an item's text for a check mark or
// icon; in a menu with neither, MENU_TEXT_TRIM pixels of that room are taken
// back, from the text's left and the menu's width
inline constexpr int STYLE_MENU_RADIUS = 8;
inline constexpr int STYLE_MENU_SHADOW = 6;
inline constexpr qreal STYLE_MENU_SHADOW_ALPHA = 0.05;
inline constexpr int STYLE_MENU_H_PADDING = 2;
inline constexpr int STYLE_MENU_V_PADDING = 4;
inline constexpr int STYLE_MENU_ITEM_V_PADDING = 2;
inline constexpr int STYLE_MENU_ITEM_INSET = 4;
inline constexpr int STYLE_MENU_TEXT_TRIM = 12;

// Sliders (Style): a track SLIDER_TRACK_HEIGHT tall, at SLIDER_TRACK_ALPHA
// where it isn't filled with the accent, and a round handle
// SLIDER_HANDLE_DIAMETER across
inline constexpr int STYLE_SLIDER_TRACK_HEIGHT = 4;
inline constexpr qreal STYLE_SLIDER_TRACK_ALPHA = 0.15;
inline constexpr int STYLE_SLIDER_HANDLE_DIAMETER = 14;

// Scroll bars (Style): SCROLL_BAR_EXTENT across, with a handle no shorter
// than SCROLL_BAR_HANDLE_MIN, inset SCROLL_BAR_HANDLE_INSET from the bar's
// edges. The handle is the text color at SCROLL_BAR_ALPHA, or HOVER_ and
// PRESSED_ while the pointer is on it or dragging it
inline constexpr int STYLE_SCROLL_BAR_EXTENT = 10;
inline constexpr int STYLE_SCROLL_BAR_HANDLE_MIN = 32;
inline constexpr qreal STYLE_SCROLL_BAR_HANDLE_INSET = 2.0;
inline constexpr qreal STYLE_SCROLL_BAR_ALPHA = 0.22;
inline constexpr qreal STYLE_SCROLL_BAR_HOVER_ALPHA = 0.35;
inline constexpr qreal STYLE_SCROLL_BAR_PRESSED_ALPHA = 0.45;

} // namespace Fernanda::Ui
