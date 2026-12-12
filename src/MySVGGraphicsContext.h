#pragma once

#include "MyGraphicsContext.h"
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

class MySVGGraphicsContext : public MyGraphicsContext
{
public:
    explicit MySVGGraphicsContext(const MyRect2D& boundingBox,
        bool convertTextToPath = false, bool separateImages = false);
    virtual ~MySVGGraphicsContext();
    
    void PushState() override;
    void PopState() override;
    void SetPen(const wxPen& pen) override;
    void SetPen(const wxColour& color, double width = 1.0,
        int ndashes = 0, const wxDash* dashes = nullptr) override;
    void SetBrush(const wxBrush& brush) override;
    void SetLinearGradientBrush(double x1, double y1, double x2, double y2,
        const GradientStopList& stops) override;
    void SetRadialGradientBrush(double x1, double y1, double radius,
        const GradientStopList& stops) override;
    void SetFont(const wxFont& font, const wxColour& color) override;
    void GetDPI(wxDouble* dpiX, wxDouble* dpiY) override;
    void DrawText(const wxString& text, wxDouble x, wxDouble y) override;
    void MyDrawText(const wxString& text, wxDouble x, wxDouble y, wxDouble fontsize) override;
    void StrokeLine(wxDouble x1, wxDouble y1, wxDouble x2, wxDouble y2) override;
    void DrawLines(size_t n, const wxPoint2DDouble* points,
        wxPolygonFillMode fillStyle = wxODDEVEN_RULE) override;
    void DrawRectangle(wxDouble x, wxDouble y, wxDouble w, wxDouble h) override;
    void DrawEllipse(wxDouble x, wxDouble y, wxDouble w, wxDouble h) override;
    void DrawBitmap(const wxBitmap& bitmap, wxDouble x, wxDouble y,
        wxDouble w, wxDouble h) override;
    void DrawEncodedImage(const wxBitmap& fallback,
        const std::vector<unsigned char>& encoded, const std::string& mimeType,
        wxDouble x, wxDouble y, wxDouble w, wxDouble h) override;
    void Scale(wxDouble xScale, wxDouble yScale) override;
    void Translate(wxDouble dx, wxDouble dy) override;
    void ConcatTransform(wxDouble a, wxDouble b, wxDouble c,
        wxDouble d, wxDouble tx, wxDouble ty) override;
    MyGraphicsPath CreatePath() const override;
    void DrawPath(const MyGraphicsPath& path,
        wxPolygonFillMode fillStyle = wxODDEVEN_RULE) override;
    void Clip(wxDouble x, wxDouble y, wxDouble w, wxDouble h) override;

    std::string GetSVGData() const;
    const std::unordered_map<std::string, std::vector<uint8_t>>& GetImageData() const;

private:
    struct Matrix
    {
        double a = 1.0, b = 0.0, c = 0.0, d = 1.0, e = 0.0, f = 0.0;
    };
    struct ClipRect
    {
        double x, y, width, height;
        Matrix transform;
    };
    struct State
    {
        wxPen pen;
        wxBrush brush;
        wxFont font;
        wxColour fontColor;
        std::string gradientFill;
        double penWidth = 1.0;
        Matrix transform;
        std::vector<ClipRect> clips;
        std::vector<double> dashArray;
    };

    static Matrix Multiply(const Matrix& lhs, const Matrix& rhs);
    static bool Invert(const Matrix& matrix, Matrix* inverse);
    static std::string MatrixString(const Matrix& matrix);
    static std::string EscapeXML(const std::string& text);
    static std::string Number(double value, int precision = 3);
    static std::string ColorString(const wxColour& color);
    static std::string OpacityString(const wxColour& color);

    std::string StrokeAttributes() const;
    std::string FillAttributes() const;
    std::string CommonAttributes();
    std::string ClipAttribute();
    void AppendElement(const std::string& element);

    MyRect2D m_boundingBox;
    bool m_convertTextToPath;
    bool m_separateImages;
    State m_state;
    std::vector<State> m_stateStack;
    std::string m_definitions;
    std::string m_commands;
    std::unordered_map<std::string, std::vector<uint8_t>> m_imageData;
    size_t m_nextClipId = 1;
    size_t m_nextGradientId = 1;
    MyGraphicsContext *m_mgc = nullptr;  //  Measuring context, used in MyDrawText
};
