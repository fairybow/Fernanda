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

# Qt Test, one executable per test class. Each is a single .cpp named for its
# class, and includes the app's headers straight from src/.

find_package(Qt6 REQUIRED COMPONENTS Test)

# What any target here needs to compile the app's headers: the same include
# root, the same APP_DEBUG definition, Coco, Hunspell, miniz, the same Qt
# modules, and the same compiler options.
function(app_configure_test_target name)
    target_include_directories(${name} PRIVATE
        ${PROJECT_SOURCE_DIR}/src
    )

    if(WIN32)
        target_compile_definitions(${name} PRIVATE
            NOMINMAX
            WIN32_LEAN_AND_MEAN
        )
    endif()

    target_compile_definitions(${name} PRIVATE
        APP_DEBUG=$<IF:$<CONFIG:Debug>,1,0>
    )

    target_link_libraries(${name} PRIVATE
        Coco::Coco
        hunspell
        miniz
        Qt6::Concurrent
        Qt6::Core
        Qt6::Gui
        Qt6::Pdf
        Qt6::Svg
        Qt6::Widgets
        Qt6::Test
    )

    if(MSVC)
        # NB: /Zc:preprocessor is required by Coco's ASSERT (__VA_OPT__)
        target_compile_options(${name} PRIVATE
            /W3 /MP /sdl /permissive- /bigobj /EHsc /Zc:preprocessor
        )
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(${name} PRIVATE
            -Wall -Wextra -Wpedantic
        )
    endif()
endfunction()

# --- Meta-object code for the app's QObject classes ---

# The app is header-only, but a class with Q_OBJECT also needs the code moc
# generates for it, and including the header doesn't provide that. AUTOMOC
# generates it for each header listed here, once, and every test links the
# result. A test of a QObject class not listed fails to LINK, naming the
# class's staticMetaObject: add its header, and the header of each QObject
# base class.
add_library(AppTestMocs OBJECT
    ${PROJECT_SOURCE_DIR}/src/core/app/Themes.h
    ${PROJECT_SOURCE_DIR}/src/core/git/GitRepository.h
    ${PROJECT_SOURCE_DIR}/src/core/vault/BufferStore.h
    ${PROJECT_SOURCE_DIR}/src/core/vault/Vault.h
    ${PROJECT_SOURCE_DIR}/src/core/vault/VaultArchiver.h
    ${PROJECT_SOURCE_DIR}/src/core/vault/VaultTreeModel.h
    ${PROJECT_SOURCE_DIR}/src/models/text/PrimeDocument.h
    ${PROJECT_SOURCE_DIR}/src/models/text/TextFileModel.h
    ${PROJECT_SOURCE_DIR}/src/models/AbstractFileModel.h
    ${PROJECT_SOURCE_DIR}/src/models/ImageFileModel.h
    ${PROJECT_SOURCE_DIR}/src/models/PdfFileModel.h
    ${PROJECT_SOURCE_DIR}/src/ui/settings/AccentColorPicker.h
    ${PROJECT_SOURCE_DIR}/src/ui/settings/FontFamilyBox.h
    ${PROJECT_SOURCE_DIR}/src/ui/settings/SettingRow.h
    ${PROJECT_SOURCE_DIR}/src/ui/settings/SettingsAppearancePage.h
    ${PROJECT_SOURCE_DIR}/src/ui/settings/SettingsPage.h
    ${PROJECT_SOURCE_DIR}/src/ui/settings/Swatch.h
    ${PROJECT_SOURCE_DIR}/src/ui/settings/ThemePicker.h
    ${PROJECT_SOURCE_DIR}/src/ui/sidebar/VaultTreeItemDelegate.h
    ${PROJECT_SOURCE_DIR}/src/ui/sidebar/VaultTreeView.h
    ${PROJECT_SOURCE_DIR}/src/ui/tabs/NewTabButton.h
    ${PROJECT_SOURCE_DIR}/src/ui/tabs/TabBar.h
    ${PROJECT_SOURCE_DIR}/src/ui/tabs/TabCloseButton.h
    ${PROJECT_SOURCE_DIR}/src/ui/tabs/TabHeader.h
    ${PROJECT_SOURCE_DIR}/src/ui/tabs/TabPaneLeaf.h
    ${PROJECT_SOURCE_DIR}/src/ui/widgets/DisplaySlider.h
    ${PROJECT_SOURCE_DIR}/src/ui/widgets/GlyphButton.h
    ${PROJECT_SOURCE_DIR}/src/ui/widgets/Splitter.h
    ${PROJECT_SOURCE_DIR}/src/ui/widgets/ToggleSwitch.h
    ${PROJECT_SOURCE_DIR}/src/views/AbstractFileView.h
    ${PROJECT_SOURCE_DIR}/src/views/ImageFileView.h
    ${PROJECT_SOURCE_DIR}/src/views/PdfFileView.h
    ${PROJECT_SOURCE_DIR}/src/views/PdfPageView.h
    ${PROJECT_SOURCE_DIR}/src/views/ZoomControl.h
    ${PROJECT_SOURCE_DIR}/src/views/text/FindBar.h
    ${PROJECT_SOURCE_DIR}/src/views/text/TextEditor.h
    ${PROJECT_SOURCE_DIR}/src/views/text/TextFileView.h
)

app_configure_test_target(AppTestMocs)

# --- Tests ---

# Builds <name>.cpp as a test executable and registers it with CTest.
function(app_add_test name)
    qt_add_executable(${name} ${name}.cpp)

    app_configure_test_target(${name})
    target_link_libraries(${name} PRIVATE AppTestMocs)

    add_test(NAME ${name} COMMAND ${name})

    # No display is needed (or present, on a build server)
    set_tests_properties(${name} PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    )
endfunction()

app_add_test(AccentTest)
app_add_test(AppConfigTest)
app_add_test(BreadcrumbFitTest)
app_add_test(BufferStoreTest)
app_add_test(BufferStoreTimedTest)
app_add_test(DocxTest)
app_add_test(FileTypesTest)
app_add_test(FocusCycleTest)
app_add_test(FolderOrdersTest)
app_add_test(FountainSyntaxTest)
app_add_test(GitDiffTest)
app_add_test(GitRefNameTest)
app_add_test(GitRemoteTest)
app_add_test(GitRepositoryTest)
app_add_test(GitSafeDirectoryTest)
app_add_test(GitStatusTest)
app_add_test(ImportTypesTest)
app_add_test(IoTest)
app_add_test(JsonIoTest)
app_add_test(MarkdownLinksTest)
app_add_test(MarkdownSyntaxTest)
app_add_test(MisspellingTest)
app_add_test(PrimeDocumentTest)
app_add_test(RecoveryTest)
app_add_test(PathKeyTest)
app_add_test(PdfFileViewTest)
app_add_test(PdfRecolorTest)
app_add_test(RecentFilesTest)
app_add_test(ScrollStateTest)
app_add_test(SettingsAppearancePageTest)
app_add_test(SettingsPageTest)
app_add_test(SpellCheckerTest)
app_add_test(SpellCheckersTest)
app_add_test(SpellWordsTest)
app_add_test(SplitterTest)
app_add_test(TabHistoryTest)
app_add_test(TabPaneLeafTest)
app_add_test(TextCountsTest)
app_add_test(TextEditorTest)
app_add_test(TextFileModelTest)
app_add_test(TextFileViewTest)
app_add_test(TextHighlighterTest)
app_add_test(TextSearchTest)
app_add_test(ThemePalettesTest)
app_add_test(ThemesTest)
app_add_test(TranslationsTest)
app_add_test(TypingHelpersTest)
app_add_test(UpdateCheckTest)
app_add_test(UserTextEntryTest)
app_add_test(VaultArchiverTest)
app_add_test(VaultArchiverTimedTest)
app_add_test(VaultArchivesTest)
app_add_test(VaultConfigTest)
app_add_test(VaultNameTest)
app_add_test(VaultTest)
app_add_test(VaultTreeModelTest)
app_add_test(VaultTreeViewTest)
app_add_test(ViewTeardownTest)
app_add_test(WebAddressTest)
app_add_test(WordListTest)
app_add_test(WritingHistoryTest)
app_add_test(ZipTest)

# The dictionary that ships with the app, compiled into the one test that
# installs it
target_sources(SpellCheckersTest PRIVATE
    ${PROJECT_SOURCE_DIR}/resources/Dictionaries.qrc
)

# The themes that ship with the app, for the test that reads them
target_sources(ThemesTest PRIVATE
    ${PROJECT_SOURCE_DIR}/resources/Themes.qrc
)

# The icons the views paint, so the one test that shows every kind of view
# draws them as the app does
target_sources(ViewTeardownTest PRIVATE
    ${PROJECT_SOURCE_DIR}/resources/Lucide.qrc
)
