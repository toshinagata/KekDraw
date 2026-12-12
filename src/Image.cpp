#include "Image.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iomanip>
#include <sstream>

#include <wx/file.h>
#include <wx/mstream.h>

#include "Canvas.h"
#include "Controller.h"
#include "Document.h"
#include "ImageExportSettings.h"

namespace {
constexpr char s_base64[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

std::vector<unsigned char> PngDataForImage(const wxImage& image)
{
    wxMemoryOutputStream stream;
    if (!image.SaveFile(stream, wxBITMAP_TYPE_PNG))
        return {};
    std::vector<unsigned char> bytes(static_cast<size_t>(stream.GetSize()));
    if (!bytes.empty())
        stream.CopyTo(bytes.data(), bytes.size());
    return bytes;
}

std::string MimeTypeForEncodedImage(const std::vector<unsigned char>& bytes)
{
    static constexpr unsigned char pngSignature[] = {
        0x89, 'P', 'N', 'G', 0x0d, 0x0a, 0x1a, 0x0a
    };
    if (bytes.size() >= sizeof(pngSignature) &&
        std::equal(std::begin(pngSignature), std::end(pngSignature), bytes.begin()))
        return "image/png";
    if (bytes.size() >= 3 && bytes[0] == 0xff && bytes[1] == 0xd8 && bytes[2] == 0xff)
        return "image/jpeg";
    if (bytes.size() >= 6 &&
        (std::equal(bytes.begin(), bytes.begin() + 6, "GIF87a") ||
         std::equal(bytes.begin(), bytes.begin() + 6, "GIF89a")))
        return "image/gif";
    return {};
}

wxImage FlattenToWhite(const wxImage& img) {
    // Return as-is if there is no transparency
    if (!img.HasAlpha() && !img.HasMask()) {
        return img;
    }
    int w = img.GetWidth();
    int h = img.GetHeight();
    // Create a 24-bit white background bitmap
    wxBitmap bgBmp(w, h, 24);
    wxMemoryDC dc(bgBmp);
    dc.SetBackground(*wxWHITE_BRUSH);
    dc.Clear();
    // Draw the transparent image on top (handles full alpha blending)
    wxBitmap fgBmp(img);
    dc.DrawBitmap(fgBmp, 0, 0, true);
    dc.SelectObject(wxNullBitmap); // Release bitmap from DC
    return bgBmp.ConvertToImage();
}
}

std::string Image::EncodeBase64(const std::vector<unsigned char>& input)
{
    std::string output;
    output.reserve((input.size() + 2) / 3 * 4);
    for (size_t i = 0; i < input.size(); i += 3) {
        const uint32_t a = input[i];
        const uint32_t b = i + 1 < input.size() ? input[i + 1] : 0;
        const uint32_t c = i + 2 < input.size() ? input[i + 2] : 0;
        const uint32_t value = (a << 16) | (b << 8) | c;
        output.push_back(s_base64[(value >> 18) & 63]);
        output.push_back(s_base64[(value >> 12) & 63]);
        output.push_back(i + 1 < input.size() ? s_base64[(value >> 6) & 63] : '=');
        output.push_back(i + 2 < input.size() ? s_base64[value & 63] : '=');
    }
    return output;
}

bool Image::DecodeBase64(const std::string& input, std::vector<unsigned char>* output)
{
    if (!output || input.size() % 4 != 0)
        return false;
    std::array<int, 256> values;
    values.fill(-1);
    for (int i = 0; i < 64; ++i)
        values[static_cast<unsigned char>(s_base64[i])] = i;
    std::vector<unsigned char> result;
    result.reserve(input.size() / 4 * 3);
    for (size_t i = 0; i < input.size(); i += 4) {
        uint32_t block = 0;
        int padding = 0;
        for (int j = 0; j < 4; ++j) {
            const unsigned char ch = static_cast<unsigned char>(input[i + j]);
            if (ch == '=') {
                ++padding;
                block <<= 6;
            } else {
                if (padding || values[ch] < 0)
                    return false;
                block = (block << 6) | static_cast<uint32_t>(values[ch]);
            }
        }
        if (padding > 2 || (padding && i + 4 != input.size()))
            return false;
        result.push_back(static_cast<unsigned char>((block >> 16) & 0xff));
        if (padding < 2)
            result.push_back(static_cast<unsigned char>((block >> 8) & 0xff));
        if (padding == 0)
            result.push_back(static_cast<unsigned char>(block & 0xff));
    }
    *output = std::move(result);
    return true;
}

bool Image::SetImageData(const wxImage& image, std::vector<unsigned char> encoded,
    int imageType)
{
    if (!image.IsOk() || image.GetWidth() <= 0 || image.GetHeight() <= 0)
        return false;
    m_image = image;
    m_bitmap = wxBitmap(m_image);
    m_encodedData = std::move(encoded);
    m_imageType = imageType;
    m_trimX = 0.0;
    m_trimY = 0.0;
    m_trimWidth = m_image.GetWidth();
    m_trimHeight = m_image.GetHeight();
    //m_scaleX = m_scaleY = 1.0;
    //m_angle = 0.0;
    m_para.o = {0.0, 0.0};
    m_para.v1 = {static_cast<double>(m_image.GetWidth()), 0.0};
    m_para.v2 = {0.0, static_cast<double>(m_image.GetHeight())};
    return true;
}

bool Image::LoadFile(const wxString& path, wxString* error)
{
    wxImage image;
    if (!image.LoadFile(path)) {
        if (error)
            *error = "This file format is not supported by the installed wxImage handlers.";
        return false;
    }

    wxFile file;
    if (!file.Open(path, wxFile::read)) {
        if (error)
            *error = "The image file could not be opened.";
        return false;
    }
    const wxFileOffset length = file.Length();
    if (length <= 0 || static_cast<unsigned long long>(length) > 256ULL * 1024 * 1024) {
        if (error)
            *error = "The image file is empty or exceeds the 256 MiB import limit.";
        return false;
    }
    std::vector<unsigned char> encoded(static_cast<size_t>(length));
    if (file.Read(encoded.data(), encoded.size()) != encoded.size()) {
        if (error)
            *error = "The image file could not be read completely.";
        return false;
    }
    return SetImageData(image, std::move(encoded), static_cast<int>(image.GetType()));
}

bool Image::LoadClipboardImage(const wxImage& image,
    std::vector<unsigned char> encoded, int imageType)
{
    if (encoded.empty()) {
        encoded = PngDataForImage(image);
        imageType = static_cast<int>(wxBITMAP_TYPE_PNG);
    }
    return !encoded.empty() && SetImageData(image, std::move(encoded), imageType);
}

void Image::SetPlacement(Document* doc, MyPoint2D center)
{
    if (!m_image.IsOk())
        return;
    double availableWidth = 400.0;
    double availableHeight = 300.0;
    if (doc && doc->m_controller && doc->m_controller->m_canvas) {
        auto* canvas = doc->m_controller->m_canvas;
        const wxSize client = canvas->GetClientSize();
        const double scaleDIP = std::max(0.01, canvas->m_scaleDIP);
        availableWidth = client.GetWidth() / scaleDIP;
        availableHeight = client.GetHeight() / scaleDIP;
    }
    const double factor = std::min({1.0,
        availableWidth * 0.85 / m_image.GetWidth(),
        availableHeight * 0.85 / m_image.GetHeight()});
//    m_scaleX = m_scaleY = factor;
//    m_angle = 0.0;
    m_para.v1 = {m_image.GetWidth() * factor, 0.0};
    m_para.v2 = {0.0, m_image.GetHeight() * factor};
    m_para.o = center - (m_para.v1 + m_para.v2) * 0.5;
    UpdateBoundsForDoc(doc);
}

json Image::ToDict(const std::vector<CObjSPtr>& objlist, IndexLists& indexLists)
{
    json dict;
    dict["class"] = "Image";
    dict["data"] = EncodeBase64(m_encodedData);
    dict["imageType"] = m_imageType;
    dict["para"] = {m_para.o.ToString(), m_para.v1.ToString(), m_para.v2.ToString()};
    //dict["scaleX"] = m_scaleX;
    //dict["scaleY"] = m_scaleY;
    //dict["angle"] = m_angle;
    dict["trim"] = {m_trimX, m_trimY, m_trimWidth, m_trimHeight};
    if (!m_comment.empty())
        dict["comment"] = m_comment;
    return dict;
}

int Image::FromDict(json& dict, const std::vector<CObjSPtr>& objlist,
    const IndexMaps& indexMaps)
{
    try {
        const std::string data = dict.at("data").get<std::string>();
        std::vector<unsigned char> encoded;
        if (!DecodeBase64(data, &encoded) || encoded.empty())
            return 1;
        const int imageType = dict.value("imageType", static_cast<int>(wxBITMAP_TYPE_ANY));
        wxImage image;
        {
            wxMemoryInputStream stream(encoded.data(), encoded.size());
            if (!image.LoadFile(stream, static_cast<wxBitmapType>(imageType))) {
                wxMemoryInputStream retry(encoded.data(), encoded.size());
                if (!image.LoadFile(retry, wxBITMAP_TYPE_ANY))
                    return 2;
            }
        }

        auto origin = MyPoint2D::FromString(dict.at("para").at(0));
        auto v1 = MyPoint2D::FromString(dict.at("para").at(1));
        auto v2 = MyPoint2D::FromString(dict.at("para").at(2));
        if (!origin || !v1 || !v2)
            return 3;
        const ParaBase para{*origin, *v1, *v2};
        if (!SetImageData(image, std::move(encoded), imageType))
            return 4;
        m_para = para;
        //m_scaleX = dict.value("scaleX", m_para.v1.GetVectorLength() / m_image.GetWidth());
        //m_scaleY = dict.value("scaleY", m_para.v2.GetVectorLength() / m_image.GetHeight());
        //m_angle = dict.value("angle", std::atan2(m_para.v1.m_y, m_para.v1.m_x) / (2 * PI));
        if (dict.contains("trim") && dict["trim"].is_array() && dict["trim"].size() == 4) {
            m_trimX = dict["trim"][0];
            m_trimY = dict["trim"][1];
            m_trimWidth = dict["trim"][2];
            m_trimHeight = dict["trim"][3];
        }
        m_comment = dict.value("comment", std::string{});
        NormalizeTrim();
        return 0;
    } catch (...) {
        return 5;
    }
}

MyPoint2D Image::ImagePointToDoc(double x, double y) const
{
    const double width = std::max(1, GetImageWidth());
    const double height = std::max(1, GetImageHeight());
    return m_para.o + m_para.v1 * (x / width) + m_para.v2 * (y / height);
}

bool Image::DocPointToImage(MyPoint2D point, MyPoint2D* imagePoint) const
{
    const double determinant = m_para.v1.GetCrossProduct(m_para.v2);
    if (std::abs(determinant) < 1e-14 || !imagePoint)
        return false;
    const MyPoint2D delta = point - m_para.o;
    const double u = delta.GetCrossProduct(m_para.v2) / determinant;
    const double v = m_para.v1.GetCrossProduct(delta) / determinant;
    *imagePoint = {u * GetImageWidth(), v * GetImageHeight()};
    return true;
}

void Image::NormalizeTrim()
{
    const double width = std::max(1, GetImageWidth());
    const double height = std::max(1, GetImageHeight());
    m_trimX = std::clamp(m_trimX, 0.0, width - 1.0);
    m_trimY = std::clamp(m_trimY, 0.0, height - 1.0);
    m_trimWidth = std::clamp(m_trimWidth, 1.0, width - m_trimX);
    m_trimHeight = std::clamp(m_trimHeight, 1.0, height - m_trimY);
}

/*
void Image::RebuildBasisAroundCenter()
{
    if (!m_image.IsOk())
        return;
    const MyPoint2D center = m_para.o + (m_para.v1 + m_para.v2) * 0.5;
    const double c = std::cos(m_angle * 2 * PI);
    const double s = std::sin(m_angle * 2 * PI);
    m_para.v1 = {GetImageWidth() * m_scaleX * c, GetImageWidth() * m_scaleX * s};
    m_para.v2 = {-GetImageHeight() * m_scaleY * s, GetImageHeight() * m_scaleY * c};
    m_para.o = center - (m_para.v1 + m_para.v2) * 0.5;
}
*/

void Image::UpdateBoundsForDoc(Document* doc)
{
    if (!m_image.IsOk()) {
        m_bounds.clear();
        m_mouseBounds.clear();
        m_boundPara = {};
        m_mouseBoundRect = {};
        return;
    }
    NormalizeTrim();
    const MyPoint2D p0 = ImagePointToDoc(m_trimX, m_trimY);
    const MyPoint2D p1 = ImagePointToDoc(m_trimX + m_trimWidth, m_trimY);
    const MyPoint2D p2 = ImagePointToDoc(m_trimX + m_trimWidth, m_trimY + m_trimHeight);
    const MyPoint2D p3 = ImagePointToDoc(m_trimX, m_trimY + m_trimHeight);
    m_bounds = {p0, p1, p2, p3};
    m_boundPara = {p0, p1 - p0, p3 - p0};
    m_mouseBounds = m_bounds;
    const double scaleDIP = doc && doc->m_controller && doc->m_controller->m_canvas
        ? std::max(0.01, doc->m_controller->m_canvas->m_scaleDIP) : 1.0;
    m_mouseBoundRect = MyRect2D::RectEnclosingPoints(m_mouseBounds);
    m_mouseBoundRect.Inset(-3.0 / scaleDIP, -3.0 / scaleDIP);
}

void Image::DrawForDoc(Document* doc, MyGraphicsContext* gc, MyRect2D rect,
    bool printing, bool selected)
{
    if (!gc || !m_image.IsOk() || !m_bitmap.IsOk())
        return;
    if (!doc || !doc->m_controller || !doc->m_controller->m_canvas)
        return;
    const double scaleDIP = doc->m_controller->m_canvas->m_scaleDIP;
    const bool exporting = GetDrawingMode() == DrawingMode::PDFExport ||
        GetDrawingMode() == DrawingMode::SVGExport ||
        GetDrawingMode() == DrawingMode::BitmapExport;
    const auto &settings = ImageExportSettings::g_imageExportSettings;
    double width = GetImageWidth();
    double height = GetImageHeight();
    MyPoint2D va = m_para.v1 / width;
    MyPoint2D vb = m_para.v2 / height;
    MyPoint2D vo = m_para.o;
    std::vector<uint8_t> resampledBytes;
    wxBitmap resampledBitmap;
    double resampledWidth = width;
    double resampledHeight = height;
    bool resampled = false;
    if (exporting && settings.resampleImages) {
        //  Resample the image
        int iwidth = (int)width;
        int iheight = (int)height;
        int tX = std::clamp((int)m_trimX, 0, iwidth - 1);
        int tY = std::clamp((int)m_trimY, 0, iheight - 1);
        int tW = std::clamp((int)m_trimWidth, 1, iwidth - tX);
        int tH = std::clamp((int)m_trimHeight, 1, iheight - tY);
        wxRect cropRect{tX, tY, tW, tH};
        wxImage croppedImg = m_image.GetSubImage(cropRect);
        int dpi = settings.resampleResolution;
        int newW = std::clamp((int)(m_para.v1.GetVectorLength() * dpi * tW / (72 * iwidth)), 1, iwidth);
        int newH = std::clamp((int)(m_para.v2.GetVectorLength() * dpi * tH / (72 * iheight)), 1, iheight);
        croppedImg.Rescale(newW, newH, wxIMAGE_QUALITY_HIGH);
        if (settings.resampleFormat == 0) { // PNG
            wxMemoryOutputStream pngStream;
            if (croppedImg.SaveFile(pngStream, wxBITMAP_TYPE_PNG)) {
                wxStreamBuffer* buffer = pngStream.GetOutputStreamBuffer();
                const uint8_t* rawData = static_cast<const uint8_t*>(buffer->GetBufferStart());
                size_t dataSize = buffer->GetBufferSize();
                std::vector<uint8_t> pngBytes(rawData, rawData + dataSize);
                resampledBytes = std::move(pngBytes);
                resampledBitmap = wxBitmap(croppedImg);
            }
        } else { // JPG
            wxImage jpegReadyImg = FlattenToWhite(croppedImg);
            jpegReadyImg.SetOption(wxIMAGE_OPTION_QUALITY, settings.jpegQuality);
            wxMemoryOutputStream jpgStream;
            if (jpegReadyImg.SaveFile(jpgStream, wxBITMAP_TYPE_JPEG)) {
                wxStreamBuffer* buffer = jpgStream.GetOutputStreamBuffer();
                const uint8_t* rawData = static_cast<const uint8_t*>(buffer->GetBufferStart());
                size_t dataSize = buffer->GetBufferSize();
                std::vector<uint8_t> jpgBytes(rawData, rawData + dataSize);
                resampledBytes = std::move(jpgBytes);
                resampledBitmap = wxBitmap(jpegReadyImg);
            }
        }
        if (resampledBytes.size() > 0) {
            //  Use resampled image
            resampled = true;
            resampledWidth = newW;
            resampledHeight = newH;
            //  Let drawing area to be the trimmed part
            vo = vo + va * m_trimX + vb * m_trimY;
            va = m_para.v1 * (m_trimWidth / width) / newW;
            vb = m_para.v2 * (m_trimHeight / height) / newH;
        }
    }
    auto &bytes = (resampled ? resampledBytes : m_encodedData);
    auto &bitmap = (resampled ? resampledBitmap : m_bitmap);
    gc->PushState();
    gc->ConcatTransform(va.m_x, va.m_y, vb.m_x, vb.m_y, vo.m_x, vo.m_y);
    const std::string mimeType = MimeTypeForEncodedImage(bytes);
    const auto drawImage = [&](double x, double y, double w, double h) {
        if (exporting)
            gc->DrawEncodedImage(bitmap, bytes, mimeType, x, y, w, h);
        else
            gc->DrawBitmap(bitmap, x, y, w, h);
    };
    if (m_trimPreview && !resampled) {
        const double cp = std::abs(m_para.v1.GetCrossProduct(m_para.v2));
        const double unitX = m_para.v1.GetVectorLength() * height / cp / scaleDIP;
        const double unitY = m_para.v2.GetVectorLength() * width / cp / scaleDIP;
        drawImage(0.0, 0.0, width, height);
        wxColour shade(0, 0, 0, 128);
        gc->SetPen(*wxTRANSPARENT_PEN);
        gc->SetBrush(wxBrush(shade));
        gc->DrawRectangle(0.0, 0.0, width, m_trimY);
        gc->DrawRectangle(0.0, m_trimY + m_trimHeight, width,
            height - m_trimY - m_trimHeight);
        gc->DrawRectangle(0.0, m_trimY, m_trimX, m_trimHeight);
        gc->DrawRectangle(m_trimX + m_trimWidth, m_trimY,
            width - m_trimX - m_trimWidth, m_trimHeight);
        for (int pass = 0; pass < 2; pass++) {
            const wxColour &col = (pass == 0 ? *wxWHITE : *wxBLACK);
            const double wid = (pass == 0 ? 4.0 : 3.0);
            for (int n = 0; n <= 4; n += 2) {
                gc->SetPen(col, wid * unitX);
                gc->StrokeLine(m_trimX + m_trimWidth * n / 5,
                    m_trimY,
                    m_trimX + m_trimWidth * (n + 1) / 5,
                    m_trimY);
                gc->StrokeLine(m_trimX + m_trimWidth * n / 5,
                    m_trimY + m_trimHeight,
                    m_trimX + m_trimWidth * (n + 1) / 5,
                    m_trimY + m_trimHeight);
                gc->SetPen(col, wid * unitY);
                gc->StrokeLine(m_trimX,
                    m_trimY + m_trimHeight * n / 5,
                    m_trimX,
                    m_trimY + m_trimHeight * (n + 1) / 5);
                gc->StrokeLine(m_trimX + m_trimWidth,
                    m_trimY + m_trimHeight * n / 5,
                    m_trimX + m_trimWidth,
                    m_trimY + m_trimHeight * (n + 1) / 5);
            }
        }
    } else {
        if (resampled) {
            width = resampledWidth;
            height = resampledHeight;
        } else {
            gc->Clip(m_trimX, m_trimY, m_trimWidth, m_trimHeight);
        }
        drawImage(0.0, 0.0, width, height);
    }
    gc->PopState();
}

void Image::DrawSelectionMarkForDoc(Document* doc, MyGraphicsContext* gc, MyRect2D rect)
{
    if (!gc || m_bounds.size() != 4)
        return;
    gc->PushState();
    gc->SetPen(*wxRED, 1.0);
    gc->SetBrush(*wxTRANSPARENT_BRUSH);
    gc->DrawLines(m_bounds.size(), m_bounds.data());
    gc->PopState();
}

int Image::HitTestInDoc(MyPoint2D pos, Document* doc)
{
    MyPoint2D pixel;
    if (!DocPointToImage(pos, &pixel))
        return 0;
    if (m_trimPreview) {
        double scaleDIP = 1.0;
        if (doc && doc->m_controller && doc->m_controller->m_canvas)
            scaleDIP = doc->m_controller->m_canvas->m_scaleDIP;
        const double width = GetImageWidth();
        const double height = GetImageHeight();
        const double cp = std::abs(m_para.v1.GetCrossProduct(m_para.v2));
        const double unitX = m_para.v1.GetVectorLength() * height / cp / scaleDIP;
        const double unitY = m_para.v2.GetVectorLength() * width / cp / scaleDIP;
        int ix = std::floor((pixel.m_x - m_trimX + unitX * 3.0) * 5
            / (m_trimWidth + unitX * 6.0));
        int iy = std::floor((pixel.m_y - m_trimY + unitY * 3.0) * 5
            / (m_trimHeight + unitY * 6.0));
        if (std::abs(m_trimX - pixel.m_x) < unitX * 3.0) {
            //  Left side
            if (iy == 0) return HIT_TOP_LEFT;
            if (iy == 2) return HIT_MIDDLE_LEFT;
            if (iy == 4) return HIT_BOTTOM_LEFT;
            return 0;
        } else if (std::abs(m_trimX + m_trimWidth - pixel.m_x) < unitX * 3.0) {
            //  Right side
            if (iy == 0) return HIT_TOP_RIGHT;
            if (iy == 2) return HIT_MIDDLE_RIGHT;
            if (iy == 4) return HIT_BOTTOM_RIGHT;
            return 0;
        } else if (std::abs(m_trimY - pixel.m_y) < unitY * 3.0) {
            //  Top side
            if (ix == 0) return HIT_TOP_LEFT;
            if (ix == 2) return HIT_TOP_CENTER;
            if (ix == 4) return HIT_TOP_RIGHT;
            return 0;
        } else if (std::abs(m_trimY + m_trimHeight - pixel.m_y) < unitY * 3.0) {
            //  Bottom side
            if (ix == 0) return HIT_BOTTOM_LEFT;
            if (ix == 2) return HIT_BOTTOM_CENTER;
            if (ix == 4) return HIT_BOTTOM_RIGHT;
            return 0;
        } else return 0;
    } else {
        return pixel.m_x >= m_trimX &&
            pixel.m_x <= m_trimX + m_trimWidth && pixel.m_y >= m_trimY &&
            pixel.m_y <= m_trimY + m_trimHeight ? HIT_ALL : 0;
    }
}

PosInfo Image::TransformPositionInDoc(Document* doc, const wxAffineMatrix2D& tr)
{
    ParaBase old = m_para;
    m_para.o = tr.TransformPoint(m_para.o);
    m_para.v1 = tr.TransformDistance(m_para.v1);
    m_para.v2 = tr.TransformDistance(m_para.v2);
    //m_scaleX = m_para.v1.GetVectorLength() / std::max(1, GetImageWidth());
    //m_scaleY = m_para.v2.GetVectorLength() / std::max(1, GetImageHeight());
    //m_angle = std::atan2(m_para.v1.m_y, m_para.v1.m_x) / (2 * PI);
    UpdateBoundsForDoc(doc);
    return old;
}

PosInfo Image::RestorePositionInDoc(Document* doc, const PosInfo& pos)
{
    ParaBase old = m_para;
    if (auto para = std::get_if<ParaBase>(&pos)) {
        m_para = *para;
        //m_scaleX = m_para.v1.GetVectorLength() / std::max(1, GetImageWidth());
        //m_scaleY = m_para.v2.GetVectorLength() / std::max(1, GetImageHeight());
        //m_angle = std::atan2(m_para.v1.m_y, m_para.v1.m_x) / (2 * PI);
        UpdateBoundsForDoc(doc);
    }
    return old;
}

bool Image::IsObjectContainedInPolygon(const std::vector<MyPoint2D>& points,
    wxPolygonFillMode rule)
{
    return m_bounds.size() == 4 && std::all_of(m_bounds.begin(), m_bounds.end(),
        [&](const MyPoint2D& point) { return point.IsContainedInPolygon(points, rule); });
}

std::vector<ObjectInfo> Image::GetObjectInfoInDoc(Document* doc) const
{
    double width, height, rot, skew;
    m_para.CalcMetrics(&width, &height, &rot, &skew);
    return {
        ObjectInfo{ObjectInfo::Type::Id, doc ? IndexAsInt(doc->IndexOfObject(this)) : -1, false},
        ObjectInfo{ObjectInfo::Type::Width, width},
        ObjectInfo{ObjectInfo::Type::Height, height},
        ObjectInfo{ObjectInfo::Type::Rotation, rot},
        ObjectInfo{ObjectInfo::Type::SkewAngle, skew},
        ObjectInfo{ObjectInfo::Type::ImageWidth, GetImageWidth(), false},
        ObjectInfo{ObjectInfo::Type::ImageHeight, GetImageHeight(), false},
        ObjectInfo{ObjectInfo::Type::TrimX, m_trimX},
        ObjectInfo{ObjectInfo::Type::TrimY, m_trimY},
        ObjectInfo{ObjectInfo::Type::TrimWidth, m_trimWidth},
        ObjectInfo{ObjectInfo::Type::TrimHeight, m_trimHeight},
        ObjectInfo{ObjectInfo::Type::Comment, m_comment}
    };
}

ObjectInfo Image::ApplyObjectInfoInDoc(Document* doc, const ObjectInfo& info)
{
    ObjectInfo undo;
    bool changed = false;
    double width, height, rot, skew, dval;
    m_para.CalcMetrics(&width, &height, &rot, &skew);
    switch (info.type) {
    case ObjectInfo::Type::Width:
        dval = width;
        changed = ApplyDoubleInfo(info, undo, &dval, info.type);
        if (changed) m_para.FromMetrics(dval, height, rot, skew);
        break;
    case ObjectInfo::Type::Height:
        dval = height;
        changed = ApplyDoubleInfo(info, undo, &dval, info.type);
        if (changed) m_para.FromMetrics(width, dval, rot, skew);
        break;
    case ObjectInfo::Type::Rotation:
        dval = rot;
        changed = ApplyDoubleInfo(info, undo, &dval, info.type);
        if (changed) m_para.FromMetrics(width, height, dval, skew);
        break;
    case ObjectInfo::Type::SkewAngle:
        dval = skew;
        changed = ApplyDoubleInfo(info, undo, &dval, info.type);
        if (changed) m_para.FromMetrics(width, height, rot, dval);
        break;
    case ObjectInfo::Type::TrimX:
    case ObjectInfo::Type::TrimY:
    case ObjectInfo::Type::TrimWidth:
    case ObjectInfo::Type::TrimHeight: {
        double* value = info.type == ObjectInfo::Type::TrimX ? &m_trimX :
            info.type == ObjectInfo::Type::TrimY ? &m_trimY :
            info.type == ObjectInfo::Type::TrimWidth ? &m_trimWidth : &m_trimHeight;
        changed = ApplyDoubleInfo(info, undo, value, info.type);
        if (changed)
            NormalizeTrim();
        break;
    }
    case ObjectInfo::Type::Comment:
        changed = ApplyStringInfo(info, undo, &m_comment, info.type);
        break;
    default:
        break;
    }
    if (changed)
        UpdateBoundsForDoc(doc);
    return undo;
}

std::string Image::DumpForDoc(Document* doc)
{
    std::ostringstream result;
    result << "Image " << GetImageWidth() << 'x' << GetImageHeight()
        << " crop=" << m_trimX << ',' << m_trimY << ',' << m_trimWidth << ',' << m_trimHeight;
    return result.str();
}