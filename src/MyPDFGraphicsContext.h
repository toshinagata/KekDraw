#pragma once

#include "MyGraphicsContext.h"
#include <wx/pdfdocument.h>
#include <wx/pdfdoc.h>
#include <wx/pdfdc.h>

class MyPDFGraphicsContext : public MyGraphicsContext
{
public:
    MyPDFGraphicsContext();
    virtual ~MyPDFGraphicsContext();

//    virtual void PushState();
//    virtual void PopState();
//    virtual void SetPen(const wxPen &pen);
//    virtual void SetPen(const wxColour &color, double width = 1.0,
//        int ndashes = 0, const wxDash *dashes = nullptr);
//    virtual void SetPen(const wxGraphicsPenInfo &info);
//    virtual void SetBrush(const wxBrush &brush);
    virtual void SetFont(const wxFont &font, const wxColour &color) override;
//    virtual void GetDPI(wxDouble *dpiX, wxDouble *dpiY);
//    virtual void DrawText(const wxString &text, wxDouble x, wxDouble y);
//    virtual void StrokeLine(wxDouble x1, wxDouble y1, wxDouble x2, wxDouble y2);
//    virtual void DrawLines(size_t n, const wxPoint2DDouble *points, wxPolygonFillMode
//        fillStyle = wxODDEVEN_RULE);
//    virtual void DrawRectangle(wxDouble x, wxDouble y, wxDouble w, wxDouble h);
//    virtual void DrawEllipse(wxDouble x, wxDouble y, wxDouble w, wxDouble h);
//    virtual void Scale(wxDouble xScale, wxDouble yScale);
//    virtual void Translate(wxDouble dx, wxDouble dy);
//    virtual MyGraphicsPath CreatePath() const;
//    virtual void DrawPath(const MyGraphicsPath &path, wxPolygonFillMode fillStyle = wxODDEVEN_RULE);
//    virtual void Clip(wxDouble x, wxDouble y, wxDouble w, wxDouble h);

//    bool GetTightTextBoundingBox(const wxString &text, const wxFont &font,
//        wxDouble *tightX, wxDouble *tightY, wxDouble *tightWidth, wxDouble *tightHeight);
    virtual void MyDrawText(const wxString &text, wxDouble x, wxDouble y, wxDouble fontsize) override;
    void DrawEncodedImage(const wxBitmap& fallback,
        const std::vector<unsigned char>& encoded, const std::string& mimeType,
        wxDouble x, wxDouble y, wxDouble w, wxDouble h) override;
//    void MyGetTextExtent(const wxString &text, double fontsize, wxDouble *width, wxDouble *height, wxDouble *descent, wxDouble *externalLeading);
//    void MyGetPartialTextExtents(const wxString &text, wxDouble fontsize, wxArrayDouble &widths);

//    MyGraphicsPath ConvertTextToPath(const wxString &text, const wxFont &font,
//        wxDouble x, wxDouble y, wxDouble fontsize, wxRect2DDouble *outBoundRect = nullptr);

    static MyPDFGraphicsContext *Create(wxPdfDC &dc, bool convertTextToPath = false);
    
    wxPdfDC *m_dc = nullptr;  //  Keep the pointer to the given wxPdfDC
    MyGraphicsContext *m_mgc = nullptr;  //  Measuring context, used in MyDrawText
    bool m_scaleFontForMeasuringGC = false;  //  True if font should be scaled in mgc
    wxFont m_font;     //  Cache the font
    wxColour m_color;  //  Cache the color
    bool m_convertTextToPath = false;
    size_t m_encodedImageCount = 0;
};
