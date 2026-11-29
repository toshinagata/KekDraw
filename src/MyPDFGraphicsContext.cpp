#include "MyPDFGraphicsContext.h"

#include <algorithm>
#include <wx/mstream.h>

namespace
{
// wxPdfDocument embeds only non-interlaced 8-bit grayscale, RGB, or indexed PNGs.
bool IsSupportedPngForPdf(const std::vector<unsigned char>& encoded)
{
    static constexpr unsigned char signature[] = {
        0x89, 'P', 'N', 'G', 0x0d, 0x0a, 0x1a, 0x0a
    };
    if (encoded.size() < 29 ||
        !std::equal(std::begin(signature), std::end(signature), encoded.begin()) ||
        encoded[12] != 0 || encoded[13] != 0 || encoded[14] != 0 || encoded[15] != 13 ||
        encoded[16] != 'I' || encoded[17] != 'H' ||
        encoded[18] != 'D' || encoded[19] != 'R' ||
        encoded[24] > 8 || encoded[26] != 0 || encoded[27] != 0 || encoded[28] != 0)
        return false;

    return encoded[25] == 0 || encoded[25] == 2 || encoded[25] == 3;
}
}

MyPDFGraphicsContext::MyPDFGraphicsContext()
{
    m_mgc = MyGraphicsContext::CreateMeasuringContext();
    m_drawTextByChar = true;
}

MyPDFGraphicsContext::~MyPDFGraphicsContext()
{
    //  wxPdfGraphicContext is owned by wxPdfDC and should not be deleted
    gc = nullptr;
    //  The cached measuring context should be deleted
    if (!m_mgc)
        delete m_mgc;
}

MyPDFGraphicsContext *MyPDFGraphicsContext::Create(wxPdfDC &dc, bool convertTextToPath)
{
    MyPDFGraphicsContext *mygc = new MyPDFGraphicsContext();
    if (!mygc)
        return nullptr;
    mygc->m_convertTextToPath = convertTextToPath;
    mygc->m_dc = &dc;
    mygc->gc = dc.GetGraphicsContext(); // Different way to get graphics context
    if (!mygc->gc) {
        delete mygc;
        return nullptr;
    }
    return mygc;
}

void MyPDFGraphicsContext::SetFont(const wxFont &font, const wxColour &color)
{
    m_font = font;    //  Cache the font (for calculating text extent)
    m_color = color;  //  Cache the text color (for textToPath)
    if (gc) gc->SetFont(font, color);
}

void MyPDFGraphicsContext::DrawEncodedImage(const wxBitmap& fallback,
    const std::vector<unsigned char>& encoded, const std::string& mimeType,
    wxDouble x, wxDouble y, wxDouble w, wxDouble h)
{
    const bool supported = mimeType == "image/jpeg" || mimeType == "image/png" ||
        mimeType == "image/gif";
    wxPdfDocument* pdf = m_dc ? m_dc->GetPdfDocument() : nullptr;
    if (!supported || encoded.empty() || !pdf ||
        (mimeType == "image/png" && !IsSupportedPngForPdf(encoded))) {
        DrawBitmap(fallback, x, y, w, h);
        return;
    }

    wxMemoryInputStream stream(encoded.data(), encoded.size());
    const wxString name = wxString::Format(wxS("kekdraw_encoded_image_%llu"),
        static_cast<unsigned long long>(++m_encodedImageCount));
    if (!pdf->Image(name, stream, wxString::FromUTF8(mimeType.c_str()), x, y, w, h))
        DrawBitmap(fallback, x, y, w, h);
}

void MyPDFGraphicsContext::MyDrawText(const wxString& text, wxDouble x, wxDouble y, wxDouble fontsize)
{
    wxFont font = m_font;
    if (!font.IsOk()) font = *wxNORMAL_FONT;
    font.SetFractionalPointSize(fontsize);
    //  Get text extent for this gc and measuring gc and compare
    double scaleFactor = 1.0;
    wxDouble w, h, d, e;
    wxFont scaledFont = m_font;
    if (m_scaleFontForMeasuringGC) {
        wxDouble dpiX, dpiY;
        m_mgc->GetDPI(&dpiX, &dpiY);
        scaleFactor *= 72.0 / dpiY;
        scaledFont.SetFractionalPointSize(fontsize * scaleFactor);
    }
    m_mgc->SetFont(scaledFont, *wxBLACK);
    m_mgc->MyGetTextExtent(text, fontsize * scaleFactor, &w, &h, &d, &e);
    //#if defined(__WXMAC__)
    //h -= e;
    //#endif
    wxDouble w1, h1, d1, e1;
    MyGetTextExtent(text, fontsize, &w1, &h1, &d1, &e1);
    if (m_convertTextToPath) {
        PushState();
        //  y + h - d is the baseline
        const MyGraphicsPath path = ConvertTextToPath(text, font, x, y + h - d, fontsize);
        if (!path.IsNull()) {
            SetPen(*wxTRANSPARENT_PEN);
            SetBrush(wxBrush(m_color, wxBRUSHSTYLE_SOLID));
            DrawPath(path);
        }
        PopState();
    } else {
        double da = (h - d) - (h1 - d1);
        if (0) { //  For debug
            dprintf("MyDrawText %s, %g, %g, %g, %g\n", (const char *)(text.c_str()),
                x, y, fontsize, scaleFactor);
            dprintf("Measuring Context: %5g %5g %5g %5g ascent=%5g\n", w, h, d, e, h - d);
            dprintf("PDF Context: %5g %5g %5g %5g ascent=%5g\n", w1, h1, d1, e1, h1 - d1);
        }
        //  End Debug
        MyGraphicsContext::MyDrawText(text, x, y + da, fontsize);
    }
}
