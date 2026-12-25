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

#include <QByteArray>
#include <QColor>
#include <QCoreApplication>
#include <QFile>
#include <QIODevice>
#include <QObject>
#include <QPalette>
#include <QTemporaryDir>
#include <QTest>
#include <QWidget>

#include <Coco/Path.h>

#include "core/app/Themes.h"
#include "core/files/PathKey.h"
#include "core/vault/ThemeChoice.h"
#include "core/vault/VaultConfig.h"
#include "models/PdfFileModel.h"
#include "views/PdfFileView.h"
#include "views/PdfPageView.h"
#include "views/ViewConstants.h"

using namespace Qt::StringLiterals;
using Fernanda::PathKey;
using Fernanda::PdfFileModel;
using Fernanda::PdfFileView;
using Fernanda::ThemeChoice;
using Fernanda::Themes;
using Fernanda::VaultConfig;

// Which colors a PDF's pages take (views/PdfFileView.h), from the editor's
// palette, the vault's settings, and the custom themes there are. The palette
// is set here as the window sets the editor's: dark, in a color nothing else
// has.
//
// Qt Test runs every private slot as a test
class PdfFileViewTest : public QObject
{
    Q_OBJECT

private:
    static constexpr auto EDITOR_PAGE_ = QColor(20, 60, 20);

    // A one-page blank PDF. It has no table of where its objects are, which
    // PDFium then finds for itself
    [[nodiscard]] static QByteArray blankPdf_()
    {
        return "%PDF-1.4\n"
               "1 0 obj <</Type/Catalog/Pages 2 0 R>> endobj\n"
               "2 0 obj <</Type/Pages/Kids[3 0 R]/Count 1>> endobj\n"
               "3 0 obj <</Type/Page/Parent 2 0 R/MediaBox[0 0 400 400]>> "
               "endobj\n"
               "trailer <</Root 1 0 R>>\n"
               "%%EOF\n";
    }

    [[nodiscard]] static VaultConfig customConfig_(bool usesThemeColors)
    {
        VaultConfig config{};
        (void)config.setEditorTheme(ThemeChoice::Custom);
        (void)config.setCustomEditorTheme(u"Night"_s);
        (void)config.setPdfUsesThemeColors(usesThemeColors);
        return config;
    }

    // The color in the middle of the page
    [[nodiscard]] static QColor pageColor_(PdfFileView& view)
    {
        auto* viewport = view.findChild<Fernanda::PdfPageView*>()->viewport();
        return viewport->grab().toImage().pixelColor(viewport->rect().center());
    }

private slots:
    void pagesFollowTheSystemWhileTheCustomThemeCantBeUsed()
    {
        QTemporaryDir users{};
        Themes themes({}, Coco::Path(users.path()));
        themes.load();

        PdfFileModel model(PathKey::of(Coco::Path::Temp("a.pdf")), nullptr);
        model.setData(blankPdf_());

        PdfFileView view(&model, &themes);
        QPalette palette{};
        palette.setColor(QPalette::Base, EDITOR_PAGE_);
        palette.setColor(QPalette::Text, Qt::white);
        view.setPalette(palette);
        view.applyConfig(customConfig_(false));
        view.resize(600, 400);
        view.show();
        QCoreApplication::processEvents();

        // No theme of that name, so the page is the editor's own
        QCOMPARE(pageColor_(view), EDITOR_PAGE_);

        QFile file(users.filePath(u"Night.json"_s));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(
            "{ \"editor\": { \"background\": \"#143c14\", "
            "\"text\": \"white\" } }");
        file.close();
        themes.load();

        // Now there is, and the vault doesn't use its colors in PDFs
        view.applyConfig(customConfig_(false));
        QTRY_COMPARE(pageColor_(view), Fernanda::PDF_PLAIN_DARK_PAPER);

        view.applyConfig(customConfig_(true));
        QTRY_COMPARE(pageColor_(view), EDITOR_PAGE_);
    }
};

QTEST_MAIN(PdfFileViewTest)

#include "PdfFileViewTest.moc"
