#pragma once

#include <wx/dcprint.h>
#include <wx/print.h>

class Document;

class DocumentPrintout final : public wxPrintout
{
public:
    explicit DocumentPrintout(Document* doc)
        : wxPrintout("KekDraw"), m_doc(doc)
    {
    }

    bool HasPage(int page) override { return page == 1; }
    void GetPageInfo(int *minPage, int *maxPage, int *pageFrom, int *pageTo) override;
    bool OnPrintPage(int page) override;

    static wxSize DrawablePageSize(const wxSize &portraitPaperSize, double margin, 
        int orientation = wxPORTRAIT);
    static wxSize PortraitPaperSize(wxSize size, int orientation);
    static void ApplyPageSettings(Document *doc, int paperId, int orientation, const wxSize &paperSizePoints, double marginPoints);

private:
    Document* m_doc;
};
