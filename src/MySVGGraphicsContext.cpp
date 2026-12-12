#include "MySVGGraphicsContext.h"
#include "MyStyledTextEdit.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <wx/mstream.h>

namespace
{
std::string Utf8(const wxString& value)
{
    const wxScopedCharBuffer buffer = value.ToUTF8();
    return buffer.data() ? std::string(buffer.data(), buffer.length()) : std::string();
}

std::vector<double> DashPattern(wxPenStyle style, double width)
{
    const double unit = std::max(1.0, width);
    switch (style) {
    case wxPENSTYLE_DOT: return { unit, 2.0 * unit };
    case wxPENSTYLE_SHORT_DASH: return { 4.0 * unit, 2.0 * unit };
    case wxPENSTYLE_LONG_DASH: return { 8.0 * unit, 3.0 * unit };
    case wxPENSTYLE_DOT_DASH: return { unit, 2.0 * unit, 4.0 * unit, 2.0 * unit };
    default: return {};
    }
}

std::string EncodeBase64(const std::vector<unsigned char>& bytes)
{
    static constexpr char alphabet[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string result;
    result.reserve((bytes.size() + 2) / 3 * 4);
    for (size_t i = 0; i < bytes.size(); i += 3) {
        const uint32_t a = bytes[i];
        const uint32_t b = i + 1 < bytes.size() ? bytes[i + 1] : 0;
        const uint32_t c = i + 2 < bytes.size() ? bytes[i + 2] : 0;
        const uint32_t value = (a << 16) | (b << 8) | c;
        result.push_back(alphabet[(value >> 18) & 63]);
        result.push_back(alphabet[(value >> 12) & 63]);
        result.push_back(i + 1 < bytes.size() ? alphabet[(value >> 6) & 63] : '=');
        result.push_back(i + 2 < bytes.size() ? alphabet[value & 63] : '=');
    }
    return result;
}

bool IsSvgEmbeddedRasterMimeType(const std::string& mimeType)
{
    return mimeType == "image/png" || mimeType == "image/jpeg" ||
        mimeType == "image/gif";
}
}

MySVGGraphicsContext::MySVGGraphicsContext(const MyRect2D& boundingBox,
    bool convertTextToPath, bool separateImages)
    : m_boundingBox(boundingBox), m_convertTextToPath(convertTextToPath),
      m_separateImages(separateImages)
{
    m_state.pen = *wxBLACK_PEN;
    m_state.brush = *wxTRANSPARENT_BRUSH;
    m_state.font = *wxNORMAL_FONT;
    m_state.fontColor = *wxBLACK;
    m_state.penWidth = 1.0;
    m_mgc = MyGraphicsContext::CreateMeasuringContext();
}

MySVGGraphicsContext::~MySVGGraphicsContext()
{
    if (!m_mgc)
        delete m_mgc;
}

void MySVGGraphicsContext::PushState()
{
    m_stateStack.push_back(m_state);
}

void MySVGGraphicsContext::PopState()
{
    if (m_stateStack.empty()) return;
    m_state = std::move(m_stateStack.back());
    m_stateStack.pop_back();
}

void MySVGGraphicsContext::SetPen(const wxPen& pen)
{
    m_state.pen = pen;
    if (pen.IsOk()) {
        m_state.penWidth = std::max(0.0, static_cast<double>(pen.GetWidth()));
        m_state.dashArray = DashPattern(pen.GetStyle(), m_state.penWidth);
    } else {
        m_state.penWidth = 0.0;
        m_state.dashArray.clear();
    }
}

void MySVGGraphicsContext::SetPen(const wxColour& color, double width,
    int ndashes, const wxDash* dashes)
{
    m_state.pen = wxPen(color, static_cast<int>(std::max(0.0, std::round(width))));
    m_state.penWidth = std::max(0.0, width);
    m_state.dashArray.clear();
    if (ndashes > 0 && dashes) {
        m_state.dashArray.reserve(static_cast<size_t>(ndashes));
        for (int i = 0; i < ndashes; ++i)
            m_state.dashArray.push_back(static_cast<double>(dashes[i]));
    }
}

void MySVGGraphicsContext::SetBrush(const wxBrush& brush)
{
    m_state.brush = brush;
    m_state.gradientFill.clear();
}

void MySVGGraphicsContext::SetLinearGradientBrush(double x1, double y1,
    double x2, double y2, const GradientStopList& stops)
{
    if (stops.size() < 2) {
        SetBrush(*wxTRANSPARENT_BRUSH);
        return;
    }

    const std::string id = "gradient" + std::to_string(m_nextGradientId++);
    std::ostringstream definition;
    definition << "<linearGradient id=\"" << id
        << "\" gradientUnits=\"userSpaceOnUse\""
        << " x1=\"" << Number(x1) << "\" y1=\"" << Number(y1)
        << "\" x2=\"" << Number(x2) << "\" y2=\"" << Number(y2) << "\">";
    auto sortedStops = stops;
    std::stable_sort(sortedStops.begin(), sortedStops.end(),
        [](const GradientStop& lhs, const GradientStop& rhs) {
            return lhs.pos < rhs.pos;
        });
    for (const auto& stop : sortedStops) {
        wxColour color;
        color.SetRGBA(stop.rgba);
        definition << "<stop offset=\""
            << Number(std::clamp(stop.pos, 0.0, 1.0) * 100.0) << "%\""
            << " stop-color=\"" << ColorString(color) << "\""
            << " stop-opacity=\"" << OpacityString(color) << "\"/>";
    }
    definition << "</linearGradient>";
    m_definitions += definition.str();
    m_state.brush = *wxTRANSPARENT_BRUSH;
    m_state.gradientFill = "url(#" + id + ")";
}

void MySVGGraphicsContext::SetRadialGradientBrush(double x1, double y1,
    double radius, const GradientStopList& stops)
{
    if (stops.size() < 2) {
        SetBrush(*wxTRANSPARENT_BRUSH);
        return;
    }

    const std::string id = "gradient" + std::to_string(m_nextGradientId++);
    std::ostringstream definition;
    definition << "<radialGradient id=\"" << id
        << "\" gradientUnits=\"userSpaceOnUse\""
        << " cx=\"" << Number(x1) << "\" cy=\"" << Number(y1)
        << "\" r=\"" << Number(std::max(0.0, radius)) << "\">";
    auto sortedStops = stops;
    std::stable_sort(sortedStops.begin(), sortedStops.end(),
        [](const GradientStop& lhs, const GradientStop& rhs) {
            return lhs.pos < rhs.pos;
        });
    for (const auto& stop : sortedStops) {
        wxColour color;
        color.SetRGBA(stop.rgba);
        definition << "<stop offset=\""
            << Number(std::clamp(stop.pos, 0.0, 1.0) * 100.0) << "%\""
            << " stop-color=\"" << ColorString(color) << "\""
            << " stop-opacity=\"" << OpacityString(color) << "\"/>";
    }
    definition << "</radialGradient>";
    m_definitions += definition.str();
    m_state.brush = *wxTRANSPARENT_BRUSH;
    m_state.gradientFill = "url(#" + id + ")";
}

void MySVGGraphicsContext::SetFont(const wxFont& font, const wxColour& color)
{
    m_state.font = font;
    m_state.fontColor = color;
}

void MySVGGraphicsContext::GetDPI(wxDouble* dpiX, wxDouble* dpiY)
{
    if (dpiX) *dpiX = 72.0;
    if (dpiY) *dpiY = 72.0;
}

void MySVGGraphicsContext::DrawText(const wxString& text, wxDouble x, wxDouble y)
{
    if (text.empty()) return;
    const std::string family = m_state.font.IsOk() ? Utf8(m_state.font.GetFaceName()) : "sans-serif";
    const double size = m_state.font.IsOk() ? m_state.font.GetFractionalPointSize() : 12.0;
    const bool bold = m_state.font.IsOk() && m_state.font.GetWeight() >= wxFONTWEIGHT_BOLD;
    const bool italic = m_state.font.IsOk() && m_state.font.GetStyle() == wxFONTSTYLE_ITALIC;

    //  Calculate the ascent and tight bounding box for the measureing context
    double da;
    if (m_state.font.IsOk()) {
        double scaleFactor = 1.0;
        wxDouble w, h, d, e;
        if (MyStyledText::PixelIsPoint) {
            wxDouble dpiX, dpiY;
            m_mgc->GetDPI(&dpiX, &dpiY);
            scaleFactor *= 72.0 / dpiY;
        }
        //  Get ascent for the present platform
        //  h-d is the ascent; on macOS, h-e-d is the ascent
        double scaledFontSize = m_state.font.GetFractionalPointSize() * scaleFactor;
        wxFont scaledFont = m_state.font;
        scaledFont.SetFractionalPointSize(scaledFontSize);
        m_mgc->SetFont(scaledFont, *wxBLACK);
        m_mgc->MyGetTextExtent(text, scaledFontSize, &w, &h, &d, &e);
        //#if defined(__WXMAC__)
        //h -= e;
        //#endif
        //  Get tight bounding box
        wxDouble tx, ty, tw, th;
        m_mgc->GetTightTextBoundingBox(text, scaledFont, &tx, &ty, &tw, &th);
        //  y + (h - d): the baseline of the text
        //  ty + th / 2: the center line of the text (measured from the baseline)
        da = h - d + (ty + th / 2);
        //dprintf("DrawText y=%g h=%g d=%g e=%g ty=%g th=%g", y,h,d,e,ty,th);
    } else {
        da = size * 0.4;  //  Approximate guess
    }

    std::ostringstream element;
    element << "<text" << CommonAttributes()
        << " x=\"" << Number(x) << "\" y=\"" << Number(y + da) << "\""
        << " fill=\"" << ColorString(m_state.fontColor) << "\""
        << " fill-opacity=\"" << OpacityString(m_state.fontColor) << "\""
        << " font-family=\"" << EscapeXML(family.empty() ? "sans-serif" : family) << "\""
        << " font-size=\"" << Number(size) << "\""
        << " font-weight=\"" << (bold ? "bold" : "normal") << "\""
        << " font-style=\"" << (italic ? "italic" : "normal") << "\""
        << " dominant-baseline=\"middle\">"
        << EscapeXML(Utf8(text)) << "</text>";
    AppendElement(element.str());
}

void MySVGGraphicsContext::MyDrawText(const wxString& text, wxDouble x, wxDouble y, wxDouble fontsize)
{
    wxFont font = m_state.font;
    if (!font.IsOk()) font = *wxNORMAL_FONT;
    font.SetFractionalPointSize(fontsize);
    SetFont(font, m_state.fontColor);
    if (m_convertTextToPath) {
        double scaleFactor = 1.0;
        wxDouble w, h, d, e;
        m_mgc->SetFont(font, *wxBLACK);
        if (MyStyledText::PixelIsPoint) {
            wxDouble dpiX, dpiY;
            m_mgc->GetDPI(&dpiX, &dpiY);
            scaleFactor *= 72.0 / dpiY;
        }
        //  Get ascent for the present platform
        //  h-d is the ascent; on macOS, h-e-d is the ascent
        double scaledFontSize = font.GetFractionalPointSize() * scaleFactor;
        m_mgc->MyGetTextExtent(text, scaledFontSize, &w, &h, &d, &e);
        #if defined(__WXMAC__)
        h -= e;
        #endif
        const wxPen oldPen = m_state.pen;
        const wxBrush oldBrush = m_state.brush;
        wxColour color = m_state.fontColor;
        if (!color.IsOk()) color = *wxBLACK;
        //dprintf("MySVGGraphicsContext::MyDrawText: y=%g, h=%g, d=%g, y+h-d=%g\n", y, h, d, y + h - d);
        const MyGraphicsPath path = ConvertTextToPath(text, font, x, y + h - d, fontsize);
        if (!path.IsNull()) {
            SetPen(*wxTRANSPARENT_PEN);
            SetBrush(wxBrush(color, wxBRUSHSTYLE_SOLID));
            DrawPath(path);
        }
        SetPen(oldPen);
        SetBrush(oldBrush);
    } else {
        DrawText(text, x, y);
    }
}

void MySVGGraphicsContext::StrokeLine(wxDouble x1, wxDouble y1, wxDouble x2, wxDouble y2)
{
    std::ostringstream element;
    element << "<line" << CommonAttributes()
        << " x1=\"" << Number(x1) << "\" y1=\"" << Number(y1)
        << "\" x2=\"" << Number(x2) << "\" y2=\"" << Number(y2)
        << "\" fill=\"none\" " << StrokeAttributes() << "/>";
    AppendElement(element.str());
}

void MySVGGraphicsContext::DrawLines(size_t n, const wxPoint2DDouble* points,
    wxPolygonFillMode fillStyle)
{
    if (!points || n == 0) return;
    std::ostringstream d;
    d << "M " << Number(points[0].m_x) << ' ' << Number(points[0].m_y);
    for (size_t i = 1; i < n; ++i)
        d << " L " << Number(points[i].m_x) << ' ' << Number(points[i].m_y);
    if (n >= 3) d << " Z";

    std::ostringstream element;
    element << "<path" << CommonAttributes() << " d=\"" << d.str() << "\""
        << " fill-rule=\"" << (fillStyle == wxODDEVEN_RULE ? "evenodd" : "nonzero") << "\" "
        << FillAttributes() << ' ' << StrokeAttributes() << "/>";
    AppendElement(element.str());
}

void MySVGGraphicsContext::DrawRectangle(wxDouble x, wxDouble y, wxDouble w, wxDouble h)
{
    std::ostringstream element;
    element << "<rect" << CommonAttributes()
        << " x=\"" << Number(x) << "\" y=\"" << Number(y)
        << "\" width=\"" << Number(w) << "\" height=\"" << Number(h) << "\" "
        << FillAttributes() << ' ' << StrokeAttributes() << "/>";
    AppendElement(element.str());
}

void MySVGGraphicsContext::DrawEllipse(wxDouble x, wxDouble y, wxDouble w, wxDouble h)
{
    std::ostringstream element;
    element << "<ellipse" << CommonAttributes()
        << " cx=\"" << Number(x + w / 2.0) << "\" cy=\"" << Number(y + h / 2.0)
        << "\" rx=\"" << Number(std::abs(w) / 2.0) << "\" ry=\""
        << Number(std::abs(h) / 2.0) << "\" " << FillAttributes() << ' '
        << StrokeAttributes() << "/>";
    AppendElement(element.str());
}

void MySVGGraphicsContext::DrawBitmap(const wxBitmap& bitmap, wxDouble x, wxDouble y,
    wxDouble w, wxDouble h)
{
    if (!bitmap.IsOk()) return;
    wxImage image = bitmap.ConvertToImage();
    wxMemoryOutputStream stream;
    if (!image.SaveFile(stream, wxBITMAP_TYPE_PNG)) return;
    std::vector<unsigned char> bytes(static_cast<size_t>(stream.GetSize()));
    if (!bytes.empty()) stream.CopyTo(bytes.data(), bytes.size());
    DrawEncodedImage(bitmap, bytes, "image/png", x, y, w, h);
}

void MySVGGraphicsContext::DrawEncodedImage(const wxBitmap& fallback,
    const std::vector<unsigned char>& encoded, const std::string& mimeType,
    wxDouble x, wxDouble y, wxDouble w, wxDouble h)
{
    if (encoded.empty() || !IsSvgEmbeddedRasterMimeType(mimeType)) {
        if (fallback.IsOk())
            DrawBitmap(fallback, x, y, w, h);
        return;
    }
    if (m_separateImages &&
        (mimeType == "image/png" || mimeType == "image/jpeg")) {
        const std::string extension = mimeType == "image/png" ? ".png" : ".jpeg";
        const std::string filename =
            "image" + std::to_string(m_imageData.size() + 1) + extension;
        m_imageData.emplace(filename,
            std::vector<uint8_t>(encoded.begin(), encoded.end()));
        std::ostringstream element;
        element << "<image" << CommonAttributes()
            << " x=\"" << Number(x) << "\" y=\"" << Number(y)
            << "\" width=\"" << Number(w) << "\" height=\"" << Number(h)
            << "\" preserveAspectRatio=\"none\" href=\"images/" << filename << "\"/>";
        AppendElement(element.str());
        return;
    }
    std::ostringstream element;
    element << "<image" << CommonAttributes()
        << " x=\"" << Number(x) << "\" y=\"" << Number(y)
        << "\" width=\"" << Number(w) << "\" height=\"" << Number(h)
        << "\" preserveAspectRatio=\"none\" href=\"data:" << mimeType
        << ";base64," << EncodeBase64(encoded) << "\"/>";
    AppendElement(element.str());
}

void MySVGGraphicsContext::Scale(wxDouble xScale, wxDouble yScale)
{
    Matrix scale;
    scale.a = xScale;
    scale.d = yScale;
    m_state.transform = Multiply(m_state.transform, scale);
}

void MySVGGraphicsContext::Translate(wxDouble dx, wxDouble dy)
{
    Matrix translation;
    translation.e = dx;
    translation.f = dy;
    m_state.transform = Multiply(m_state.transform, translation);
}

void MySVGGraphicsContext::ConcatTransform(wxDouble a, wxDouble b, wxDouble c,
    wxDouble d, wxDouble tx, wxDouble ty)
{
    m_state.transform = Multiply(m_state.transform,
        Matrix{a, b, c, d, tx, ty});
}

MyGraphicsPath MySVGGraphicsContext::CreatePath() const
{
    MyGraphicsPath path;
    path.content = MyPathCommandList{};
    return path;
}

void MySVGGraphicsContext::DrawPath(const MyGraphicsPath& path, wxPolygonFillMode fillStyle)
{
    const MyPathCommandList *commands = std::get_if<MyPathCommandList>(&path.content);
    if (!commands || commands->empty())
        return;
    std::ostringstream d;
    for (const auto& command : *commands) {
        switch (command.type) {
        case MyPathCommand::Type::MoveTo:
            d << "M " << Number(command.point.m_x) << ' ' << Number(command.point.m_y) << ' ';
            break;
        case MyPathCommand::Type::LineTo:
            d << "L " << Number(command.point.m_x) << ' ' << Number(command.point.m_y) << ' ';
            break;
        case MyPathCommand::Type::CurveTo:
            d << "C " << Number(command.cpoint1.m_x) << ' ' << Number(command.cpoint1.m_y) << ' '
                << Number(command.cpoint2.m_x) << ' ' << Number(command.cpoint2.m_y) << ' '
                << Number(command.point.m_x) << ' ' << Number(command.point.m_y) << ' ';
            break;
        case MyPathCommand::Type::Close:
            d << "Z ";
            break;
        }
    }
    std::ostringstream element;
    element << "<path" << CommonAttributes() << " d=\"" << d.str() << "\""
        << " fill-rule=\"" << (fillStyle == wxODDEVEN_RULE ? "evenodd" : "nonzero") << "\" "
        << FillAttributes() << ' ' << StrokeAttributes() << "/>";
    AppendElement(element.str());
}

void MySVGGraphicsContext::Clip(wxDouble x, wxDouble y, wxDouble w, wxDouble h)
{
    m_state.clips.push_back({ x, y, w, h, m_state.transform });
}

std::string MySVGGraphicsContext::GetSVGData() const
{
    const double width = std::max(0.0, m_boundingBox.m_width);
    const double height = std::max(0.0, m_boundingBox.m_height);
    std::ostringstream svg;
    svg << "<svg xmlns=\"http://www.w3.org/2000/svg\" version=\"1.1\""
        << " width=\"" << Number(width) << "pt\" height=\"" << Number(height)
        << "pt\" viewBox=\""
        << Number(m_boundingBox.m_x) << ' ' << Number(m_boundingBox.m_y) << ' '
        << Number(width) << ' ' << Number(height)
        << "\" overflow=\"hidden\">\n";
    if (!m_definitions.empty()) svg << "<defs>" << m_definitions << "</defs>\n";
    svg << m_commands << "</svg>";
    return svg.str();
}

const std::unordered_map<std::string, std::vector<uint8_t>>&
MySVGGraphicsContext::GetImageData() const
{
    return m_imageData;
}

MySVGGraphicsContext::Matrix MySVGGraphicsContext::Multiply(const Matrix& lhs, const Matrix& rhs)
{
    Matrix result;
    result.a = lhs.a * rhs.a + lhs.c * rhs.b;
    result.b = lhs.b * rhs.a + lhs.d * rhs.b;
    result.c = lhs.a * rhs.c + lhs.c * rhs.d;
    result.d = lhs.b * rhs.c + lhs.d * rhs.d;
    result.e = lhs.a * rhs.e + lhs.c * rhs.f + lhs.e;
    result.f = lhs.b * rhs.e + lhs.d * rhs.f + lhs.f;
    return result;
}

bool MySVGGraphicsContext::Invert(const Matrix& matrix, Matrix* inverse)
{
    const double determinant = matrix.a * matrix.d - matrix.b * matrix.c;
    if (!inverse || std::abs(determinant) < 1e-15) return false;
    inverse->a = matrix.d / determinant;
    inverse->b = -matrix.b / determinant;
    inverse->c = -matrix.c / determinant;
    inverse->d = matrix.a / determinant;
    inverse->e = -(inverse->a * matrix.e + inverse->c * matrix.f);
    inverse->f = -(inverse->b * matrix.e + inverse->d * matrix.f);
    return true;
}

std::string MySVGGraphicsContext::MatrixString(const Matrix& matrix)
{
    std::ostringstream value;
    value << "matrix(" << Number(matrix.a) << ' ' << Number(matrix.b) << ' '
        << Number(matrix.c) << ' ' << Number(matrix.d) << ' '
        << Number(matrix.e) << ' ' << Number(matrix.f) << ')';
    return value.str();
}

std::string MySVGGraphicsContext::EscapeXML(const std::string& text)
{
    std::string escaped;
    escaped.reserve(text.size());
    for (char ch : text) {
        switch (ch) {
        case '&': escaped += "&amp;"; break;
        case '<': escaped += "&lt;"; break;
        case '>': escaped += "&gt;"; break;
        case '\"': escaped += "&quot;"; break;
        case '\'': escaped += "&apos;"; break;
        default: escaped += ch; break;
        }
    }
    return escaped;
}

std::string MySVGGraphicsContext::Number(double value, int precision)
{
    if (!std::isfinite(value)) value = 0.0;
    std::ostringstream formatted;
    //  print at most precision digits after the decimal point
    if (std::abs(value) > 1.0) {
        // Add number of digits of integer part
        precision += 1 + std::floor(std::log10(std::abs(value)));
        precision = std::min(precision, 12);
    }
    formatted << std::defaultfloat << std::setprecision(precision) << value;
    return formatted.str();
}

std::string MySVGGraphicsContext::ColorString(const wxColour& color)
{
    if (!color.IsOk()) return "none";
    std::ostringstream value;
    value << "rgb(" << static_cast<int>(color.Red()) << ','
        << static_cast<int>(color.Green()) << ',' << static_cast<int>(color.Blue()) << ')';
    return value.str();
}

std::string MySVGGraphicsContext::OpacityString(const wxColour& color)
{
    if (!color.IsOk()) return "0";
    return Number(static_cast<double>(color.Alpha()) / 255.0, -3);
}

std::string MySVGGraphicsContext::StrokeAttributes() const
{
    if (!m_state.pen.IsOk() || m_state.pen.GetStyle() == wxPENSTYLE_TRANSPARENT ||
        m_state.penWidth <= 0.0)
        return "stroke=\"none\"";
    std::ostringstream attributes;
    attributes << "stroke=\"" << ColorString(m_state.pen.GetColour()) << "\""
        << " stroke-opacity=\"" << OpacityString(m_state.pen.GetColour()) << "\""
        << " stroke-width=\"" << Number(m_state.penWidth) << "\""
        << " stroke-linecap=\"round\" stroke-linejoin=\"round\"";
    if (!m_state.dashArray.empty()) {
        attributes << " stroke-dasharray=\"";
        for (size_t i = 0; i < m_state.dashArray.size(); ++i) {
            if (i) attributes << ' ';
            attributes << Number(m_state.dashArray[i], -8);
        }
        attributes << "\"";
    }
    return attributes.str();
}

std::string MySVGGraphicsContext::FillAttributes() const
{
    if (!m_state.gradientFill.empty())
        return "fill=\"" + m_state.gradientFill + "\"";
    if (!m_state.brush.IsOk() || m_state.brush.GetStyle() == wxBRUSHSTYLE_TRANSPARENT)
        return "fill=\"none\"";
    const wxColour color = m_state.brush.GetColour();
    return "fill=\"" + ColorString(color) + "\" fill-opacity=\"" +
        OpacityString(color) + "\"";
}

std::string MySVGGraphicsContext::CommonAttributes()
{
    std::string attributes;
    if (m_state.transform.a != 1.0 || m_state.transform.b != 0.0
    || m_state.transform.c != 0.0 || m_state.transform.d != 1.0
    || m_state.transform.e != 0.0 || m_state.transform.f != 0.0)
        attributes = " transform=\"" + MatrixString(m_state.transform) + "\"";
    attributes += ClipAttribute();
    return attributes;
}

std::string MySVGGraphicsContext::ClipAttribute()
{
    if (m_state.clips.empty()) return {};
    Matrix inverse;
    if (!Invert(m_state.transform, &inverse)) return {};

    std::string previous;
    for (const auto& clip : m_state.clips) {
        const std::string id = "clip" + std::to_string(m_nextClipId++);
        const Matrix relative = Multiply(inverse, clip.transform);
        std::ostringstream definition;
        definition << "<clipPath id=\"" << id << "\" clipPathUnits=\"userSpaceOnUse\">";
        if (previous.empty()) {
            definition << "<rect transform=\"" << MatrixString(relative) << "\""
                << " x=\"" << Number(clip.x) << "\" y=\"" << Number(clip.y)
                << "\" width=\"" << Number(clip.width) << "\" height=\""
                << Number(clip.height) << "\"/>";
        } else {
            definition << "<g clip-path=\"url(#" << previous << ")\">"
                << "<rect transform=\"" << MatrixString(relative) << "\""
                << " x=\"" << Number(clip.x) << "\" y=\"" << Number(clip.y)
                << "\" width=\"" << Number(clip.width) << "\" height=\""
                << Number(clip.height) << "\"/></g>";
        }
        definition << "</clipPath>";
        m_definitions += definition.str();
        previous = id;
    }
    return " clip-path=\"url(#" + previous + ")\"";
}

void MySVGGraphicsContext::AppendElement(const std::string& element)
{
    m_commands += element;
    m_commands += "\n";
}
