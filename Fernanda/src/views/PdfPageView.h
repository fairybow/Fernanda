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

#include <QAbstractScrollArea>
#include <QAction>
#include <QClipboard>
#include <QColor>
#include <QContextMenuEvent>
#include <QCursor>
#include <QDesktopServices>
#include <QEvent>
#include <QGuiApplication>
#include <QHash>
#include <QHelpEvent>
#include <QImage>
#include <QList>
#include <QMenu>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPalette>
#include <QPdfDocument>
#include <QPdfDocumentRenderOptions>
#include <QPdfLink>
#include <QPdfLinkModel>
#include <QPdfPageRenderer>
#include <QPoint>
#include <QPointF>
#include <QRect>
#include <QResizeEvent>
#include <QScreen>
#include <QScrollBar>
#include <QSize>
#include <QSizeF>
#include <QToolTip>
#include <QUrl>
#include <QWidget>
#include <QtMinMax>
#include <QtTypes>

#include <Coco/Debug.h>

#include "views/PdfRecolor.h"
#include "views/ViewConstants.h"
#include "views/WebLinks.h"

namespace Fernanda {

// The pages of a QPdfDocument in one continuous vertical scroll, for
// PdfFileView. It lays the pages out, has them rendered in the background, and
// paints them; it knows nothing of zoom state, workspaces, or failure messages,
// which are the file view's.
//
// Layout: pages stacked down the middle, PDF_DOCUMENT_MARGIN around them all
// and PDF_PAGE_SPACING between. 100% is the primary screen's logical DPI, a
// point being 1/72 inch. Fit to width sizes each page to the viewport's width
// less the side margins, judged against the viewport as it is with the
// vertical scroll bar shown only if the pages need it at full width, so the
// bar's arrival can't change the answer and set the two chasing each other.
//
// Rendering: a QPdfPageRenderer on its own thread, at most one request per page
// at a time, so a resize asks again only for what's on screen once a render
// lands. Finished pages are kept while within a viewport's height of what's
// shown. A page kept at the wrong size (after a resize or a zoom) is drawn
// scaled until its new render lands, and a page never rendered is filled with
// the page color, so nothing flashes. A reload gets a new renderer, so nothing
// rendered from the old file can land after it.
//
// Colors: in a dark palette (its Base under half lightness, as TextEditor
// judges), each render is recolored as it lands (PdfRecolor), and pages are
// filled with PDF_DARK_PAPER_ROLE rather than white. A palette change marks
// every kept render stale, like one of the wrong size: it's still drawn until
// its replacement lands.
//
// Links: a plain click (or any click with the left button) follows the link
// under it. A web link opens in the system's browser when WebLinks allows its
// scheme; a link to a place in the document scrolls there. The pointer is a
// hand over a link that goes somewhere, a web link's address shows as its
// tooltip, and right-clicking a link offers Open link and Copy link address
class PdfPageView : public QAbstractScrollArea
{
    Q_OBJECT

public:
    PdfPageView(QPdfDocument* document, QWidget* parentFileView)
        : QAbstractScrollArea(parentFileView)
        , document_(document)
    {
        setup_();
    }

    ~PdfPageView() override { TRACER; }

    // Each page as wide as the viewport, less the side margins. No
    // horizontal scroll bar
    void setFitToWidth()
    {
        fitToWidth_ = true;
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        relayout_();
    }

    // Each page at factor of 100%, scrolling both ways as needed
    void setZoomFactor(qreal factor)
    {
        fitToWidth_ = false;
        zoomFactor_ = factor;
        setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        relayout_();
    }

protected:
    // The viewport's paint (QAbstractScrollArea hands it here). Each page in
    // view is filled with the page color and drawn from its kept render,
    // scaled if the render is the wrong size, and asked for again unless its
    // render is the size on screen and in the colors now
    void paintEvent(QPaintEvent* event) override
    {
        QPainter painter(viewport());
        painter.fillRect(event->rect(), palette().brush(PDF_SURROUND_ROLE));
        painter.setRenderHint(QPainter::SmoothPixmapTransform, true);

        auto shown = shownRect_();
        auto page_color = pageColor_();
        painter.translate(-shown.topLeft());

        for (auto page = 0; page < pageRects_.size(); ++page) {
            auto rect = pageRects_[page];

            if (!rect.intersects(shown)) {
                continue;
            }

            // Under the render too: PDFium leaves what a page doesn't paint
            // transparent
            painter.fillRect(rect, page_color);

            auto wanted = (QSizeF(rect.size()) * devicePixelRatioF()).toSize();
            auto kept = renders_.constFind(page);

            if (kept == renders_.cend()) {
                requestRender_(page, wanted);
                continue;
            }

            painter.drawImage(rect, kept->image);

            if (kept->image.size() != wanted ||
                kept->colorsVersion != colorsVersion_) {
                requestRender_(page, wanted);
            }
        }

        dropDistantRenders_(shown);
    }

    // A new palette may be a switch between light and dark, or new colors for
    // a dark page: every kept render is now stale
    void changeEvent(QEvent* event) override
    {
        QAbstractScrollArea::changeEvent(event);

        if (event->type() == QEvent::PaletteChange) {
            ++colorsVersion_;
            viewport()->update();
        }
    }

    // The viewport's resize. In fit to width, the pages' size follows it; at a
    // fixed zoom, only their centering does
    void resizeEvent(QResizeEvent* event) override
    {
        QAbstractScrollArea::resizeEvent(event);
        relayout_();
    }

    // The content moves under a still pointer, which may now be over a link
    // or off one
    void scrollContentsBy(int dx, int dy) override
    {
        QAbstractScrollArea::scrollContentsBy(dx, dy);

        if (viewport()->underMouse()) {
            updatePointer_(viewport()->mapFromGlobal(QCursor::pos()));
        }
    }

    void mouseMoveEvent(QMouseEvent* event) override
    {
        updatePointer_(event->position().toPoint());
        QAbstractScrollArea::mouseMoveEvent(event);
    }

    // A left click on a link follows it, whatever keys are held, so a
    // Ctrl+click, as in Markdown, does too
    void mousePressEvent(QMouseEvent* event) override
    {
        if (event->button() == Qt::LeftButton) {
            auto link = linkAt_(event->position().toPoint());

            if (isFollowable_(link)) {
                event->accept();
                follow_(link);
                return;
            }
        }

        QAbstractScrollArea::mousePressEvent(event);
    }

    // Open link and Copy link address over a link; no menu anywhere else
    void contextMenuEvent(QContextMenuEvent* event) override
    {
        auto link = linkAt_(event->pos());
        auto followable = isFollowable_(link);
        auto has_address = !link.url().isEmpty();

        if (!followable && !has_address) {
            event->ignore();
            return;
        }

        QMenu menu(this);
        QAction* open_link = nullptr;
        QAction* copy_link = nullptr;

        if (followable) {
            open_link = menu.addAction(tr("Open link"));
        }

        if (has_address) {
            copy_link = menu.addAction(tr("Copy link address"));
        }

        auto* chosen = menu.exec(event->globalPos());

        if (!chosen) {
            return;
        }

        if (chosen == open_link) {
            follow_(link);
        } else if (chosen == copy_link) {
            QGuiApplication::clipboard()->setText(link.url().toString());
        }
    }

    // A web link's address as its tooltip, so where it goes can be seen
    // before it's clicked. Any other link, or none, shows nothing
    bool viewportEvent(QEvent* event) override
    {
        if (event->type() == QEvent::ToolTip) {
            auto* help = static_cast<QHelpEvent*>(event);
            auto url = linkAt_(help->pos()).url();

            if (url.isEmpty()) {
                QToolTip::hideText();
                event->ignore();
            } else {
                QToolTip::showText(
                    help->globalPos(),
                    url.toString(),
                    viewport());
            }

            return true;
        }

        return QAbstractScrollArea::viewportEvent(event);
    }

private:
    static constexpr auto LIGHT_PAGE_COLOR_ = QColor(255, 255, 255);

    struct Render_
    {
        QImage image{};
        quint64 colorsVersion = 0;
    };

    QPdfDocument* document_;
    QPdfPageRenderer* renderer_ = nullptr;
    QPdfLinkModel* linkModel_ = nullptr;

    bool fitToWidth_ = true;
    qreal zoomFactor_ = 1.0;

    // Logical pixels per point at 100%
    qreal screenResolution_ = 1.0;

    // Each page's place in the whole document, in logical pixels, by page
    // number; empty unless the document is ready
    QList<QRect> pageRects_{};
    QSize documentSize_{};

    // Finished renders, in device pixels, by page number, each with the
    // colorsVersion_ it was colored for
    QHash<int, Render_> renders_{};

    // Counts palette changes, so a render colored before the latest is known
    // as stale
    quint64 colorsVersion_ = 0;

    // The one request out for each page that has one, by page number: a
    // render that lands under any other id is dropped
    QHash<int, quint64> requests_{};

    void setup_()
    {
        screenResolution_ =
            QGuiApplication::primaryScreen()->logicalDotsPerInch() / 72.0;

        setFrameShape(QFrame::NoFrame);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        verticalScrollBar()->setSingleStep(PDF_SCROLL_STEP);
        horizontalScrollBar()->setSingleStep(PDF_SCROLL_STEP);
        viewport()->setMouseTracking(true);

        linkModel_ = new QPdfLinkModel(this);
        linkModel_->setDocument(document_);

        rebuildRenderer_();

        connect(
            document_,
            &QPdfDocument::statusChanged,
            this,
            &PdfPageView::onDocumentStatusChanged_);

        relayout_();
    }

    // A new renderer, replacing any old one. Deleting the old one stops its
    // thread and drops whatever it had yet to deliver
    void rebuildRenderer_()
    {
        delete renderer_;

        renderer_ = new QPdfPageRenderer(this);
        renderer_->setRenderMode(QPdfPageRenderer::RenderMode::MultiThreaded);
        renderer_->setDocument(document_);

        connect(
            renderer_,
            &QPdfPageRenderer::pageRendered,
            this,
            &PdfPageView::onPageRendered_);

        requests_.clear();
    }

    // Loading, reloading, or failing: every render is of a document that's
    // gone, and the layout of one too
    void onDocumentStatusChanged_(QPdfDocument::Status status)
    {
        if (status == QPdfDocument::Status::Ready) {
            rebuildRenderer_();
        }

        renders_.clear();
        requests_.clear();
        relayout_();
    }

    // Kept only if it answers the request still out for its page, and
    // recolored first in a dark palette. Colored with the palette now, so a
    // render asked for before a palette change still lands current
    void onPageRendered_(
        int page,
        [[maybe_unused]] QSize size,
        const QImage& image,
        [[maybe_unused]] QPdfDocumentRenderOptions options,
        quint64 requestId)
    {
        auto request = requests_.constFind(page);

        if (request == requests_.cend() || *request != requestId) {
            return;
        }

        requests_.erase(request);

        auto colored = isDark_() ? PdfRecolor::recolored(
                                       image,
                                       palette().color(PDF_DARK_INK_ROLE),
                                       palette().color(PDF_DARK_PAPER_ROLE))
                                 : image;

        renders_.insert(page, { colored, colorsVersion_ });
        viewport()->update();
    }

    // A render of page at size (device pixels), unless one is already out
    // for it. The next paint after it lands asks again if the size has moved
    // on
    void requestRender_(int page, const QSize& size)
    {
        if (requests_.contains(page) || size.isEmpty()) {
            return;
        }

        requests_.insert(page, renderer_->requestPage(page, size));
    }

    // Renders of pages more than a viewport's height above or below what's
    // shown, which would otherwise pile up over a long document
    void dropDistantRenders_(const QRect& shown)
    {
        auto nearby = shown.adjusted(0, -shown.height(), 0, shown.height());

        for (auto it = renders_.begin(); it != renders_.end();) {
            auto page = it.key();

            if (page >= pageRects_.size() ||
                !pageRects_[page].intersects(nearby)) {
                it = renders_.erase(it);
            } else {
                ++it;
            }
        }
    }

    // Lays the pages out for the zoom and viewport now, sets the scroll bars'
    // ranges, and repaints. Setting a range can show or hide a bar, which
    // resizes the viewport and lays out again inside this call, so the rects
    // are in place before the ranges are set
    void relayout_()
    {
        if (document_->status() != QPdfDocument::Status::Ready) {
            pageRects_.clear();
            documentSize_ = {};
        } else if (fitToWidth_) {
            auto available = maximumViewportSize();
            layOut_(available.width());

            if (documentSize_.height() > available.height()) {
                layOut_(
                    available.width() -
                    verticalScrollBar()->sizeHint().width());
            }
        } else {
            layOut_(viewport()->width());
        }

        updateScrollBars_();
        viewport()->update();
    }

    // The pages laid out for a viewport viewportWidth wide: their sizes at the
    // zoom, then their places, centered across whichever is wider, the
    // viewport or the widest page with its margins
    void layOut_(int viewportWidth)
    {
        auto count = document_->pageCount();
        QList<QRect> rects{};
        rects.reserve(count);
        auto widest = 0;

        for (auto page = 0; page < count; ++page) {
            auto size = pageSize_(page, viewportWidth);
            widest = qMax(widest, size.width());
            rects.append(QRect(QPoint(0, 0), size));
        }

        auto total_width = widest + 2 * PDF_DOCUMENT_MARGIN;
        auto y = PDF_DOCUMENT_MARGIN;

        for (auto& rect : rects) {
            rect.moveTopLeft(
                { (qMax(total_width, viewportWidth) - rect.width()) / 2, y });
            y += rect.height() + PDF_PAGE_SPACING;
        }

        pageRects_ = rects;
        documentSize_ = { total_width, y + PDF_DOCUMENT_MARGIN };
    }

    // A page's size in logical pixels: its size in points at 100%, rounded,
    // then scaled to the zoom factor or, in fit to width, to the viewport's
    // width less the side margins
    [[nodiscard]] QSize pageSize_(int page, int viewportWidth) const
    {
        auto points = document_->pagePointSize(page);

        if (!fitToWidth_) {
            return (points * screenResolution_ * zoomFactor_).toSize();
        }

        auto size = (points * screenResolution_).toSize();

        if (size.isEmpty()) {
            return size;
        }

        auto scale = qreal(viewportWidth - 2 * PDF_DOCUMENT_MARGIN) /
                     qreal(size.width());
        return size * scale;
    }

    void updateScrollBars_()
    {
        auto view = viewport()->size();

        horizontalScrollBar()->setRange(
            0,
            qMax(0, documentSize_.width() - view.width()));
        horizontalScrollBar()->setPageStep(view.width());

        verticalScrollBar()->setRange(
            0,
            qMax(0, documentSize_.height() - view.height()));
        verticalScrollBar()->setPageStep(view.height());
    }

    // The part of the document in view, in the document's logical pixels
    [[nodiscard]] QRect shownRect_() const
    {
        return { QPoint(
                     horizontalScrollBar()->value(),
                     verticalScrollBar()->value()),
                 viewport()->size() };
    }

    // The page under a point in the viewport, or -1
    [[nodiscard]] int pageAt_(const QPoint& viewportPosition) const
    {
        auto position = viewportPosition + shownRect_().topLeft();

        for (auto page = 0; page < pageRects_.size(); ++page) {
            if (pageRects_[page].contains(position)) {
                return page;
            }
        }

        return -1;
    }

    // The link under a point in the viewport, or a default one, with no address
    // and no page. The point is taken into the page's points, which is how the
    // link model measures
    [[nodiscard]] QPdfLink linkAt_(const QPoint& viewportPosition) const
    {
        auto page = pageAt_(viewportPosition);

        if (page < 0) {
            return {};
        }

        auto rect = pageRects_[page];
        auto points = document_->pagePointSize(page);

        if (points.isEmpty()) {
            return {};
        }

        auto on_page =
            viewportPosition + shownRect_().topLeft() - rect.topLeft();
        auto in_points = QPointF(
            on_page.x() * points.width() / rect.width(),
            on_page.y() * points.height() / rect.height());

        linkModel_->setPage(page);
        return linkModel_->linkAt(in_points);
    }

    // A web link whose scheme WebLinks allows, or a link to a page in this
    // document. Not QPdfLink::isValid, which only a link to a page passes
    [[nodiscard]] bool isFollowable_(const QPdfLink& link) const
    {
        if (!link.url().isEmpty()) {
            return WebLinks::opensInBrowser(link.url().scheme());
        }

        return link.page() >= 0 && link.page() < pageRects_.size();
    }

    // A web link to the browser; a link into the document scrolls its target
    // to the top of the view: the top of its page, or the place on the page it
    // names
    void follow_(const QPdfLink& link)
    {
        if (!link.url().isEmpty()) {
            QDesktopServices::openUrl(link.url());
            return;
        }

        auto page = link.page();
        auto rect = pageRects_[page];
        auto points = document_->pagePointSize(page);
        auto y = rect.top();

        if (!points.isEmpty()) {
            y += qRound(link.location().y() * rect.height() / points.height());
        }

        verticalScrollBar()->setValue(y);
    }

    // Whether pages are recolored for a dark palette
    [[nodiscard]] bool isDark_() const
    {
        return palette().color(QPalette::Base).lightness() < 128;
    }

    // What a page shows where nothing is drawn, and before its render lands
    [[nodiscard]] QColor pageColor_() const
    {
        return isDark_() ? palette().color(PDF_DARK_PAPER_ROLE)
                         : LIGHT_PAGE_COLOR_;
    }

    // A hand over a link that goes somewhere, the viewport's own arrow
    // elsewhere
    void updatePointer_(const QPoint& viewportPosition)
    {
        auto over_link = isFollowable_(linkAt_(viewportPosition));
        auto shape = over_link ? Qt::PointingHandCursor : Qt::ArrowCursor;

        if (viewport()->cursor().shape() != shape) {
            viewport()->setCursor(shape);
        }
    }
};

} // namespace Fernanda
