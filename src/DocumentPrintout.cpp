#include "DocumentPrintout.h"
#include "Document.h"
#include "Controller.h"
#include "Canvas.h"

wxSize DocumentPrintout::DrawablePageSize(
    const wxSize& portraitPaperSize, double margin, int orientation)
{
    int width = portraitPaperSize.GetWidth();
    int height = portraitPaperSize.GetHeight();
    if (orientation == wxLANDSCAPE)
        std::swap(width, height);
    const int inset = static_cast<int>(std::lround(2.0 * std::max(0.0, margin)));
    return wxSize(std::max(1, width - inset), std::max(1, height - inset));
}

wxSize DocumentPrintout::PortraitPaperSize(wxSize size, int orientation)
{
    // wx paper dimensions are normally portrait-oriented; normalize custom sizes too.
    if ((orientation == wxLANDSCAPE && size.GetWidth() < size.GetHeight()) ||
        (orientation != wxLANDSCAPE && size.GetWidth() > size.GetHeight())) {
        const int width = size.GetWidth();
        size.SetWidth(size.GetHeight());
        size.SetHeight(width);
    }
    return size;
}

void DocumentPrintout::ApplyPageSettings(
    Document* doc, int paperId, int orientation,
    const wxSize& paperSizePoints, double marginPoints)
{
    if (!doc)
        return;
    auto& settings = doc->GetSettings();
    settings.paperId = paperId;
    settings.orientation = orientation;
    settings.paperSize = PortraitPaperSize(paperSizePoints, orientation);
    settings.pageMargin = std::max(0.0, marginPoints);
    settings.pageSize = DrawablePageSize(settings.paperSize, settings.pageMargin);
    doc->m_isDirty = true;

    if (doc->m_controller && doc->m_controller->m_canvas) {
        //  The scale factor is preserved after page setup
        auto* canvas = doc->m_controller->m_canvas;
        canvas->m_pageRect = wxRect(0, 0,
            settings.pageSize.GetWidth(), settings.pageSize.GetHeight());
        doc->m_controller->m_frame->Layout();
        doc->m_controller->SetNeedsDisplay({});
    }
}

void DocumentPrintout::GetPageInfo(
    int* minPage, int* maxPage, int* pageFrom, int* pageTo)
{
    if (minPage) *minPage = 1;
    if (maxPage) *maxPage = 1;
    if (pageFrom) *pageFrom = 1;
    if (pageTo) *pageTo = 1;
}

bool DocumentPrintout::OnPrintPage(int page)
{
    if (page != 1 || !m_doc || !GetDC())
        return false;
    auto* printerDC = dynamic_cast<wxPrinterDC*>(GetDC());
    if (!printerDC)
        return false;
    std::unique_ptr<MyGraphicsContext> context(MyGraphicsContext::Create(*printerDC));
    if (!context || !context->gc)
        return false;

    int pageWidth = 0, pageHeight = 0;
    int ppiX = 0, ppiY = 0;
    GetPageSizePixels(&pageWidth, &pageHeight);
    GetPPIPrinter(&ppiX, &ppiY);
    if (pageWidth <= 0 || pageHeight <= 0 || ppiX <= 0 || ppiY <= 0)
        return false;

    const auto& settings = m_doc->GetSettings();
    const double pageW = settings.pageSize.GetWidth();
    const double pageH = settings.pageSize.GetHeight();
    if (pageW <= 0.0 || pageH <= 0.0)
        return false;

    const double marginX = settings.pageMargin * ppiX / 72.0;
    const double marginY = settings.pageMargin * ppiY / 72.0;
    const double availableW = std::max(1.0, pageWidth - 2.0 * marginX);
    const double availableH = std::max(1.0, pageHeight - 2.0 * marginY);
    const double scale = std::min(availableW / pageW, availableH / pageH);
    const double offsetX = marginX + (availableW - pageW * scale) / 2.0;
    const double offsetY = marginY + (availableH - pageH * scale) / 2.0;

    context->PushState();
    context->Translate(offsetX, offsetY);
    context->Scale(scale, scale);
    context->Clip(0.0, 0.0, pageW, pageH);
    context->SetPen(*wxTRANSPARENT_PEN);
    context->SetBrush(*wxWHITE_BRUSH);
    context->DrawRectangle(0.0, 0.0, pageW, pageH);
    const MyRect2D pageRect(0.0, 0.0, pageW, pageH);
    for (auto it = m_doc->m_objects.rbegin(); it != m_doc->m_objects.rend(); ++it) {
        if (*it)
            (*it)->DrawForDoc(m_doc, context.get(), pageRect, true, false);
    }
    context->PopState();
    return true;
}
