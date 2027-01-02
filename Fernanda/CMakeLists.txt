# Fernanda — A plain-text writing app for fiction, poetry, and long projects
# Copyright (C) 2026 fairybow
#
# <https://fernanda.fairybow.com>
# <https://github.com/fairybow/Fernanda>
#
# This program is free software, redistributable and/or modifiable under the
# terms of the GNU GPL v3. It's distributed in the hope that it will be useful
# but without any warranty (even the implied warranty of merchantability or
# fitness for a particular purpose)
#
# See the LICENSE file or visit <https://www.gnu.org/licenses/>

cmake_minimum_required(VERSION 3.21)
project(Fernanda LANGUAGES CXX C)

set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT Fernanda)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# C, for miniz
set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)

# --- Qt auto-processing ---

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# --- Qt modules ---

find_package(Qt6 6.7 REQUIRED COMPONENTS
    Concurrent Core Gui Network Pdf Svg Widgets LinguistTools
)

# NB: Also includes GNUInstallDirs (CMAKE_INSTALL_BINDIR, CMAKE_INSTALL_DATADIR)
# and sets an $ORIGIN-relative install RPATH on Linux
qt_standard_project_setup()

# --- Coco (submodule) ---

set(COCO_WITH_NETWORK ON)
set(COCO_WITH_XML OFF)
set(COCO_WITH_ASSERTIONS "AUTO")
set(COCO_WITH_DIAGNOSTICS "AUTO")

add_subdirectory(submodules/Coco/Coco)

# --- Hunspell (submodule) ---

# Hunspell has no CMake build of its own, so its library is compiled here from
# its sources. HUNSPELL_STATIC stops its headers marking symbols for a DLL. Its
# sources use the standard library, which can throw, so MSVC builds it with
# exception unwinding (/EHsc), as Fernanda's own target is built
set(_hunspell_dir submodules/hunspell/src/hunspell)

add_library(hunspell STATIC
    ${_hunspell_dir}/affentry.cxx
    ${_hunspell_dir}/affixmgr.cxx
    ${_hunspell_dir}/csutil.cxx
    ${_hunspell_dir}/filemgr.cxx
    ${_hunspell_dir}/hashmgr.cxx
    ${_hunspell_dir}/hunspell.cxx
    ${_hunspell_dir}/hunspelltrace.cxx
    ${_hunspell_dir}/hunzip.cxx
    ${_hunspell_dir}/phonet.cxx
    ${_hunspell_dir}/replist.cxx
    ${_hunspell_dir}/suggestmgr.cxx
)

set_target_properties(hunspell PROPERTIES
    AUTOMOC OFF
    AUTOUIC OFF
    AUTORCC OFF
)

target_include_directories(hunspell SYSTEM PUBLIC ${_hunspell_dir})
target_compile_definitions(hunspell PUBLIC HUNSPELL_STATIC)

if(MSVC)
    target_compile_options(hunspell PRIVATE /w /EHsc)
else()
    target_compile_options(hunspell PRIVATE -w)
endif()

# --- miniz (submodule) ---

# miniz is compiled here from its sources, as Hunspell is, rather than through
# its own CMake, which writes Release into the cache's CMAKE_BUILD_TYPE when
# it's empty. Its headers include miniz_export.h, which its CMake would
# generate; for a static library the macro is empty, so a stand-in is written
# to the build tree (file(CONFIGURE) rewrites it only when its content changes,
# so miniz isn't rebuilt on every configure).
#
# MINIZ_NO_STDIO leaves out miniz's own file functions, so archives are read
# and written only through callbacks. MINIZ_NO_ZLIB_COMPATIBLE_NAMES keeps
# zlib's names (compress, crc32, Byte, Z_NULL...) out of the global namespace.
# Both are PUBLIC so Fernanda sees the header as miniz was compiled
set(_miniz_dir submodules/miniz)
set(_miniz_generated_dir ${CMAKE_CURRENT_BINARY_DIR}/miniz)

file(CONFIGURE
    OUTPUT ${_miniz_generated_dir}/miniz_export.h
    CONTENT "#pragma once\n#define MINIZ_EXPORT\n"
)

add_library(miniz STATIC
    ${_miniz_dir}/miniz.c
    ${_miniz_dir}/miniz_tdef.c
    ${_miniz_dir}/miniz_tinfl.c
    ${_miniz_dir}/miniz_zip.c
)

set_target_properties(miniz PROPERTIES
    AUTOMOC OFF
    AUTOUIC OFF
    AUTORCC OFF
)

target_include_directories(miniz SYSTEM PUBLIC
    ${_miniz_dir}
    ${_miniz_generated_dir}
)

target_compile_definitions(miniz PUBLIC
    MINIZ_NO_STDIO
    MINIZ_NO_ZLIB_COMPATIBLE_NAMES
)

if(MSVC)
    target_compile_options(miniz PRIVATE /w)
else()
    target_compile_options(miniz PRIVATE -w)
endif()

# =============================================================================
# Parsing
# =============================================================================

set(_ver_header src/core/dist/Version.h)
set(_pub_header src/core/dist/Publication.h)

# file(STRINGS) creates no dependency; without this, editing these headers
# leaves the parsed values (and the bundle and .desktop metadata built from
# them) stale until the next manual reconfigure
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    ${_ver_header}
    ${_pub_header}
)

# NB: Checks use `NOT DEFINED`, never `NOT ${var}`: if() treats values like 0,
# OFF, and N as false, so a correctly parsed "0" would fail a truthiness check.
# The regexes use `+`, so a match can't produce an empty value

# --- Version.h ---

file(STRINGS ${_ver_header} _ver_lines)

foreach(_line ${_ver_lines})
    if(_line MATCHES "^#define VERSION_MAJOR +([0-9]+)")
        set(_ver_major "${CMAKE_MATCH_1}")
    elseif(_line MATCHES "^#define VERSION_MINOR +([0-9]+)")
        set(_ver_minor "${CMAKE_MATCH_1}")
    elseif(_line MATCHES "^#define VERSION_PATCH +([0-9]+)")
        set(_ver_patch "${CMAKE_MATCH_1}")
    elseif(_line MATCHES "^#define VERSION_IS_PRERELEASE +([01])")
        set(_ver_is_pre "${CMAKE_MATCH_1}")
    elseif(_line MATCHES "^#define VERSION_PRERELEASE_STRING +\"([^\"]+)\"")
        set(_ver_pre "${CMAKE_MATCH_1}")
    endif()
endforeach()

foreach(_var _ver_major _ver_minor _ver_patch _ver_is_pre)
    if(NOT DEFINED ${_var})
        message(FATAL_ERROR "Failed to parse ${_var} from ${_ver_header}")
    endif()
endforeach()

# NB: Apple requires dot-separated integers for both bundle version keys, so
# the bundle gets this and never the prerelease label
set(APP_VERSION_NUMERIC "${_ver_major}.${_ver_minor}.${_ver_patch}")
set(APP_VERSION "${APP_VERSION_NUMERIC}")

if(_ver_is_pre STREQUAL "1")
    if(NOT DEFINED _ver_pre)
        message(FATAL_ERROR
            "VERSION_IS_PRERELEASE is 1 but VERSION_PRERELEASE_STRING failed "
            "to parse from ${_ver_header}"
        )
    endif()

    string(APPEND APP_VERSION "-${_ver_pre}")
endif()

message(STATUS "Version ${APP_VERSION}")

# --- Publication.h ---

file(STRINGS ${_pub_header} _pub_lines)

foreach(_line ${_pub_lines})
    if(_line MATCHES "^#define PUB_AUTHOR_STRING +\"([^\"]+)\"")
        set(_pub_author "${CMAKE_MATCH_1}")
    elseif(_line MATCHES "^#define PUB_APP_NAME_STRING +\"([^\"]+)\"")
        set(_pub_app_name "${CMAKE_MATCH_1}")
    elseif(_line MATCHES "^#define PUB_APP_ID_STRING +\"([^\"]+)\"")
        set(_pub_app_id "${CMAKE_MATCH_1}")
    elseif(_line MATCHES "^#define PUB_COPYRIGHT_STRING +\"([^\"]+)\"")
        set(_pub_copyright "${CMAKE_MATCH_1}")
    endif()
endforeach()

foreach(_var _pub_author _pub_app_name _pub_app_id _pub_copyright)
    if(NOT DEFINED ${_var})
        message(FATAL_ERROR "Failed to parse ${_var} from ${_pub_header}")
    endif()
endforeach()

message(STATUS "${_pub_copyright}")
message(STATUS "App ID ${_pub_app_id}")

# =============================================================================
# File lists
# =============================================================================

# --- Sources ---

set(APP_SOURCES
    src/Main.cpp
)

# --- Headers ---

set(APP_HEADERS
    src/core/app/ActionIds.h
    src/core/app/AppActions.h
    src/core/app/AppConfig.h
    src/core/app/AppDirs.h
    src/core/app/BundledFonts.h
    src/core/app/Clargs.h
    src/core/app/CMakeMacroGuard.h
    src/core/app/ThemeColors.h
    src/core/app/Themes.h
    src/core/app/Translations.h
    src/core/app/VaultEntry.h
    src/core/app/VaultOrder.h

    src/core/dist/Msix.h
    src/core/dist/Publication.h
    src/core/dist/UpdateCheck.h
    src/core/dist/Updater.h
    src/core/dist/Version.h

    src/core/files/FileTypes.h
    src/core/files/ImportTypes.h
    src/core/files/Io.h
    src/core/files/JsonIo.h
    src/core/files/PathKey.h
    src/core/files/UniqueChildPath.h
    src/core/files/Zip.h

    src/core/git/GitDiff.h
    src/core/git/GitRefName.h
    src/core/git/GitRemote.h
    src/core/git/GitRepository.h
    src/core/git/GitSafeDirectory.h
    src/core/git/GitStatus.h

    src/core/spell/Misspelling.h
    src/core/spell/SpellChecker.h
    src/core/spell/SpellCheckers.h
    src/core/spell/SpellWords.h
    src/core/spell/WordList.h

    src/core/vault/BufferStore.h
    src/core/vault/FolderOrders.h
    src/core/vault/Recovery.h
    src/core/vault/Rescue.h
    src/core/vault/ThemeChoice.h
    src/core/vault/Vault.h
    src/core/vault/VaultArchiver.h
    src/core/vault/VaultArchives.h
    src/core/vault/VaultConfig.h
    src/core/vault/VaultDotDir.h
    src/core/vault/VaultName.h
    src/core/vault/VaultTreeModel.h
    src/core/vault/VaultTreeNode.h

    src/core/writing/FocusCycle.h
    src/core/writing/FocusTimer.h
    src/core/writing/TextCounts.h
    src/core/writing/WritingHistory.h

    src/core/CoreConstants.h
    src/core/RecentFiles.h
    src/core/WorkspaceKeys.h

    src/models/text/PrimeDocument.h
    src/models/text/TextFileModel.h

    src/models/AbstractFileModel.h
    src/models/ImageFileModel.h
    src/models/PdfFileModel.h

    src/ui/dialogs/AboutPanel.h
    src/ui/dialogs/BetaAlert.h
    src/ui/dialogs/LicensesDialog.h
    src/ui/dialogs/LossyOpenPrompt.h
    src/ui/dialogs/NewVaultDialog.h
    src/ui/dialogs/RenameDialog.h
    src/ui/dialogs/RescueNotice.h
    src/ui/dialogs/SettingsNotice.h
    src/ui/dialogs/UpdateNotice.h
    src/ui/dialogs/WritingHistoryDialog.h

    src/ui/git/GitBranchButton.h
    src/ui/git/GitChangeDelegate.h
    src/ui/git/GitDiffPage.h
    src/ui/git/GitDiffView.h
    src/ui/git/GitNewBranchDialog.h
    src/ui/git/GitPage.h
    src/ui/git/GitSyncButton.h

    src/ui/settings/AccentColorPicker.h
    src/ui/settings/ArchiveText.h
    src/ui/settings/FontFamilyBox.h
    src/ui/settings/SettingRow.h
    src/ui/settings/SettingsAppearancePage.h
    src/ui/settings/SettingsBackupsPage.h
    src/ui/settings/SettingsDialog.h
    src/ui/settings/SettingsEditorPage.h
    src/ui/settings/SettingsFocusTimerPage.h
    src/ui/settings/SettingsGeneralPage.h
    src/ui/settings/SettingsGitPage.h
    src/ui/settings/SettingsPage.h
    src/ui/settings/SettingsSnapshotsPage.h
    src/ui/settings/SettingsStatusBarPage.h
    src/ui/settings/Swatch.h
    src/ui/settings/ThemePicker.h

    src/ui/sidebar/Drawer.h
    src/ui/sidebar/FocusTimerButton.h
    src/ui/sidebar/SettingsButton.h
    src/ui/sidebar/Sidebar.h
    src/ui/sidebar/SidebarPages.h
    src/ui/sidebar/VaultEntryDragMime.h
    src/ui/sidebar/VaultFileTree.h
    src/ui/sidebar/VaultSwitcher.h
    src/ui/sidebar/VaultTreeItemDelegate.h
    src/ui/sidebar/VaultTreeView.h

    src/ui/statusbar/CursorPosition.h
    src/ui/statusbar/WordCounter.h

    src/ui/tabs/BreadcrumbFit.h
    src/ui/tabs/NewTabButton.h
    src/ui/tabs/NewTabPage.h
    src/ui/tabs/PageHeader.h
    src/ui/tabs/PageIcon.h
    src/ui/tabs/PagePath.h
    src/ui/tabs/PagePin.h
    src/ui/tabs/TabBar.h
    src/ui/tabs/TabCloseButton.h
    src/ui/tabs/TabHeader.h
    src/ui/tabs/TabHistory.h
    src/ui/tabs/TabPaneLeaf.h
    src/ui/tabs/TabPaneTree.h

    src/ui/widgets/Accent.h
    src/ui/widgets/ButtonWash.h
    src/ui/widgets/Colors.h
    src/ui/widgets/DisplaySlider.h
    src/ui/widgets/DropMark.h
    src/ui/widgets/Glyph.h
    src/ui/widgets/GlyphButton.h
    src/ui/widgets/Hairline.h
    src/ui/widgets/HoverSync.h
    src/ui/widgets/ItemRow.h
    src/ui/widgets/MenuButton.h
    src/ui/widgets/MenuText.h
    src/ui/widgets/ReadOnlyTextMenu.h
    src/ui/widgets/RowBadges.h
    src/ui/widgets/Splitter.h
    src/ui/widgets/ToggleSwitch.h
    src/ui/widgets/UserTextEntry.h

    src/ui/windows/BaseWindow.h
    src/ui/windows/FileSwitcher.h
    src/ui/windows/ManageVaults.h
    src/ui/windows/PopoutWindow.h
    src/ui/windows/TitleBars.h
    src/ui/windows/VaultOrderButton.h
    src/ui/windows/VaultWindow.h

    src/ui/FileImport.h
    src/ui/OpenMode.h
    src/ui/Style.h
    src/ui/ThemePalettes.h
    src/ui/UiConstants.h
    src/ui/UiUtility.h
    src/ui/WorkspaceFile.h

    src/views/text/FindBar.h
    src/views/text/FountainSyntax.h
    src/views/text/MarkdownLinks.h
    src/views/text/MarkdownSyntax.h
    src/views/text/SelectionHandles.h
    src/views/text/TextEditor.h
    src/views/text/TextFileView.h
    src/views/text/TextHighlighter.h
    src/views/text/TextSearch.h
    src/views/text/TypingHelpers.h
    src/views/text/WebAddress.h

    src/views/AbstractFileView.h
    src/views/ImageFileView.h
    src/views/PdfFileView.h
    src/views/PdfPageView.h
    src/views/PdfRecolor.h
    src/views/ScrollState.h
    src/views/ViewConstants.h
    src/views/WebLinks.h
    src/views/ZoomControl.h
    src/views/ZoomState.h

    src/App.h
    src/LogView.h
)

# --- Resources ---

set(APP_RESOURCES
    resources/Dictionaries.qrc
    resources/Fonts.qrc
    resources/Icons.qrc
    resources/Licenses.qrc
    resources/Lucide.qrc
    resources/Themes.qrc
)

if(WIN32)
    list(APPEND APP_RESOURCES
        resources/Fernanda.rc
    )
elseif(APPLE)
    list(APPEND APP_RESOURCES
        resources/icons/Fernanda.icns
    )

    # Copied into Fernanda.app/Contents/Resources (see MACOSX_BUNDLE_ICON_FILE)
    set_source_files_properties(resources/icons/Fernanda.icns PROPERTIES
        MACOSX_PACKAGE_LOCATION Resources
    )
endif()

# =============================================================================
# Target
# =============================================================================

# NB: Each flag is ignored on the platforms it doesn't apply to
qt_add_executable(Fernanda WIN32 MACOSX_BUNDLE
    ${APP_SOURCES}
    ${APP_HEADERS}
    ${APP_RESOURCES}
)

# --- macOS bundle ---

# NB: Unset, Qt fills in com.yourcompany.Fernanda and version 1.0.0. Qt's
# Info.plist template has no document types, so no file associations
if(APPLE)
    set_target_properties(Fernanda PROPERTIES
        MACOSX_BUNDLE_BUNDLE_NAME "${_pub_app_name}"
        MACOSX_BUNDLE_GUI_IDENTIFIER "${_pub_app_id}"
        MACOSX_BUNDLE_BUNDLE_VERSION "${APP_VERSION_NUMERIC}"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${APP_VERSION_NUMERIC}"
        MACOSX_BUNDLE_COPYRIGHT "${_pub_copyright}"
        MACOSX_BUNDLE_ICON_FILE Fernanda.icns
    )
endif()

# =============================================================================
# Build configuration
# =============================================================================

# NB: Even though some modules pull in others, I'd prefer to be explicit and
# always include what's used

target_include_directories(Fernanda PRIVATE
    src
)

if(WIN32)
    target_compile_definitions(Fernanda PRIVATE
        NOMINMAX
        WIN32_LEAN_AND_MEAN
    )
endif()

target_compile_definitions(Fernanda PRIVATE
    APP_DEBUG=$<IF:$<CONFIG:Debug>,1,0>
)

# --- Linking ---

target_link_libraries(Fernanda PRIVATE
    Coco::Coco
    hunspell
    miniz
    Qt6::Concurrent
    Qt6::Core
    Qt6::Gui
    Qt6::Network
    Qt6::Pdf
    Qt6::Svg
    Qt6::Widgets
)

# For the title bars' light or dark (ui/windows/TitleBars.h)
if(WIN32)
    target_link_libraries(Fernanda PRIVATE dwmapi)
endif()

# --- Compiler options ---

if(MSVC)
    target_compile_options(Fernanda PRIVATE
        /W3 /MP /sdl /permissive- /bigobj /EHsc /Zc:preprocessor
    )
    target_compile_options(Fernanda PRIVATE
        $<$<CONFIG:Release>:/GL /Gy /Oi>
    )
    target_link_options(Fernanda PRIVATE
        $<$<CONFIG:Release>:/OPT:REF /OPT:ICF /LTCG>
    )
elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    # NB: Qt's include directories arrive as system includes, so these don't
    # report warnings from Qt's headers
    target_compile_options(Fernanda PRIVATE
        -Wall -Wextra -Wpedantic
    )
endif()

# =============================================================================
# Translations
# =============================================================================

# The languages Fernanda is translated into besides English, each with a
# translations/Translation_<lang>.ts. Translation_en.ts holds only English
# plural forms ("%n word(s)" as "1 word", "2 words"), so English is never listed
# here. Adding a language is adding it to this list.
#
# lupdate is not part of the build: it rewrites the .ts files, which are
# tracked. Build the update_translations target after changing any translatable
# text, translate in Qt Linguist, and commit the .ts files. lrelease is part of
# the build, and the .qm files it makes are embedded under :/i18n, so every
# platform loads them from the same place and nothing needs installing. Strings
# are recorded without their source locations, so moving code doesn't change the
# .ts files
set(APP_LANGUAGES es)

set(_app_ts_files "")
foreach(_language IN LISTS APP_LANGUAGES)
    list(APPEND _app_ts_files translations/Translation_${_language}.ts)
endforeach()

qt_add_translations(
    TARGETS Fernanda
    SOURCE_TARGETS Fernanda
    TS_FILES ${_app_ts_files}
    PLURALS_TS_FILE translations/Translation_en.ts
    RESOURCE_PREFIX /i18n
    LUPDATE_OPTIONS -locations none
)

# Qt's own text in each language (standard dialog buttons, a text field's
# right-click menu), from the Qt install, embedded beside Fernanda's as
# :/i18n/qtbase_<lang>.qm. A Qt install without its translations still builds;
# that text then stays in English
set(_qt_translations_dir "${QT6_INSTALL_PREFIX}/${QT6_INSTALL_TRANSLATIONS}")
set(_qt_qm_files "")

foreach(_language IN LISTS APP_LANGUAGES)
    set(_qm "${_qt_translations_dir}/qtbase_${_language}.qm")

    if(EXISTS "${_qm}")
        list(APPEND _qt_qm_files "${_qm}")
    else()
        message(WARNING "Qt's ${_language} translation not found: ${_qm}")
    endif()
endforeach()

if(_qt_qm_files)
    qt_add_resources(Fernanda "qt_translations"
        PREFIX "/i18n"
        BASE "${_qt_translations_dir}"
        FILES ${_qt_qm_files}
    )
endif()

# =============================================================================
# Install
# =============================================================================

install(TARGETS Fernanda
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    BUNDLE DESTINATION .
)

if(UNIX AND NOT APPLE)
    # --- Desktop entry ---

    # Named for the app ID so it matches setDesktopFileName (Wayland app_id)
    set(_desktop_file ${CMAKE_CURRENT_BINARY_DIR}/${_pub_app_id}.desktop)

    configure_file(resources/linux/Fernanda.desktop.in ${_desktop_file} @ONLY)

    install(FILES ${_desktop_file}
        DESTINATION ${CMAKE_INSTALL_DATADIR}/applications
    )

    # --- Icons (hicolor theme tops out at 512; 1024/2048 are qrc-only) ---

    foreach(_size 16 22 24 32 48 64 128 256 512)
        install(FILES resources/icons/Fernanda-${_size}.png
            DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/${_size}x${_size}/apps
            RENAME ${_pub_app_id}.png
        )
    endforeach()
endif()

# =============================================================================
# Tests
# =============================================================================

option(APP_BUILD_TESTS "Build the tests in tests/" ON)

if(APP_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
