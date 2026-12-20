#pragma once

#include <wx/graphics.h>
#include <wx/bitmap.h>
#include <wx/dcprint.h>
#include <wx/dcbuffer.h>
#include <wx/dcmemory.h>
#include "MyGeometry.h"
#include "MyColorDialog.h"
#include <vector>
#include <string>
#include <variant>
#include "Common.h"

//  Wrapper class for wxGraphicsContext and SVG/PDF drawing methods

struct MyPathCommand
{
    enum class Type { MoveTo, LineTo, Close, CurveTo };
    Type type;
    wxPoint2DDouble point;
    wxPoint2DDouble cpoint1, cpoint2;  //  Control points for AddCurveToPoint
};

using MyPathCommandList = std::vector<MyPathCommand>;

class MyGraphicsPath
{
public:
    MyGraphicsPath() {}
    MyGraphicsPath(const MyPathCommandList &list)
        : content(list) {}
    MyGraphicsPath(const wxGraphicsPath &path)
        : content(path) {}

    void MoveToPoint(const wxPoint2DDouble &p);
    void AddLineToPoint(const wxPoint2DDouble &p);
    void AddCurveToPoint(const wxPoint2DDouble &c1, const wxPoint2DDouble &c2, const wxPoint2DDouble &p);
    void CloseSubpath();

    void Transform(const wxAffineMatrix2D &tr);
    
    wxRect2DDouble CalcBox(double rotation = 0.0) const;
    double CrossLineSegmentWithStartPoint(const wxPoint2DDouble &spoint,
        const wxPoint2DDouble &epoint, wxPoint2DDouble **crossPoints = nullptr,
        int *count = nullptr) const;
    bool PointInPath(const wxPoint2DDouble &pt) const;
    bool HitTest(MyPoint2D point, double w, int *outIndex, double *t) const;
    MyPoint2D CalcPointFromIndexAndT(int index, double t) const;
    double FindFarthestPoint(MyPoint2D point, int *outIndex, double *t) const;
    bool IsNull() const { return std::holds_alternative<std::monostate>(content); }
    bool operator==(const MyGraphicsPath &other) const;
    json ToDict() const;
    int FromDict(json &j);
    static double BezierDistance(MyPoint2D p, MyPoint2D p0, MyPoint2D p1,
        MyPoint2D p2, MyPoint2D p3, double *t = nullptr, bool maxDistance = false);

    std::variant<std::monostate, wxGraphicsPath, MyPathCommandList> content;
};

class MyGraphicsContext
{
public:
    MyGraphicsContext();
    virtual ~MyGraphicsContext();

    virtual void PushState();
    virtual void PopState();
    virtual void SetPen(const wxPen &pen);
    virtual void SetPen(const wxColour &color, double width = 1.0,
        int ndashes = 0, const wxDash *dashes = nullptr);
//    virtual void SetPen(const wxGraphicsPenInfo &info);
    virtual void SetBrush(const wxBrush &brush);
    virtual void SetBrush(const wxGraphicsBrush &brush);
    virtual void SetLinearGradientBrush(double x1, double y1,
        double x2, double y2, const GradientStopList &stops);
    virtual void SetRadialGradientBrush(double x1, double y1,
        double radius, const GradientStopList &stops);
    virtual void SetFont(const wxFont &font, const wxColour &color);
    virtual void GetDPI(wxDouble *dpiX, wxDouble *dpiY);
    virtual void DrawText(const wxString &text, wxDouble x, wxDouble y);
    virtual void StrokeLine(wxDouble x1, wxDouble y1, wxDouble x2, wxDouble y2);
    virtual void DrawLines(size_t n, const wxPoint2DDouble *points, wxPolygonFillMode
        fillStyle = wxODDEVEN_RULE);
    virtual void DrawRectangle(wxDouble x, wxDouble y, wxDouble w, wxDouble h);
    virtual void DrawEllipse(wxDouble x, wxDouble y, wxDouble w, wxDouble h);
    virtual void DrawBitmap(const wxBitmap& bitmap, wxDouble x, wxDouble y,
        wxDouble w, wxDouble h);
    virtual void DrawEncodedImage(const wxBitmap& fallback,
        const std::vector<unsigned char>& encoded, const std::string& mimeType,
        wxDouble x, wxDouble y, wxDouble w, wxDouble h);
    virtual void Scale(wxDouble xScale, wxDouble yScale);
    virtual void Translate(wxDouble dx, wxDouble dy);
    virtual void ConcatTransform(wxDouble a, wxDouble b, wxDouble c,
        wxDouble d, wxDouble tx, wxDouble ty);
    virtual MyGraphicsPath CreatePath() const;
    virtual void DrawPath(const MyGraphicsPath &path, wxPolygonFillMode fillStyle = wxODDEVEN_RULE);
    virtual void Clip(wxDouble x, wxDouble y, wxDouble w, wxDouble h);

    bool GetTightTextBoundingBox(const wxString &text, const wxFont &font,
        wxDouble *tightX, wxDouble *tightY, wxDouble *tightWidth, wxDouble *tightHeight);
    virtual void MyDrawText(const wxString &text, wxDouble x, wxDouble y, wxDouble fontsize);
    void MyGetTextExtent(const wxString &text, double fontsize, wxDouble *width, wxDouble *height, wxDouble *descent, wxDouble *externalLeading);
    void MyGetPartialTextExtents(const wxString &text, wxDouble fontsize, wxArrayDouble &widths);

    //  The y coordinate is the baseline (not the top of the text!)
    MyGraphicsPath ConvertTextToPath(const wxString &text, const wxFont &font,
        wxDouble x, wxDouble ybase, wxDouble fontsize, wxRect2DDouble *outBoundRect = nullptr);

    wxString GetNativeFontFilePath(const wxFont &font);

    static MyGraphicsContext *Create(const wxWindowDC &dc);
    static MyGraphicsContext *Create(const wxAutoBufferedPaintDC &dc);
    static MyGraphicsContext *Create(const wxMemoryDC &dc);
    static MyGraphicsContext *Create(wxImage &image);
    static MyGraphicsContext *Create(const wxPrinterDC &dc);
    static MyGraphicsContext *CreateMeasuringContext();

    wxGraphicsContext *gc = nullptr;
    wxFont m_cachedFont;
    wxColour m_cachedColor;
    bool m_drawTextByChar = false;  // Require each character in text is drawn separately
};
