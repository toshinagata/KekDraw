#include "MyStyledTextEdit.h"
#include "Common.h"
#include <sstream>
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <limits>
#include <utility>
#include <wx/event.h>
#include <wx/font.h>
#include <wx/dcclient.h>
#include <wx/graphics.h>
#include <wx/clipbrd.h>
#include <wx/log.h>
#include <wx/fontenum.h>

#if defined(__WXGTK__)
#include <gtk/gtk.h>
#endif

#if defined(__WXMSW__)
#include <wx/msw/wrapwin.h>
#include <imm.h>
#endif

#if defined(__WXOSX__)
void MyStyledTextEditCocoaAttach(MyStyledTextEdit* textEdit);
void MyStyledTextEditCocoaDetach(MyStyledTextEdit* textEdit);
#endif

// Definition of static variable
MyTextAttr MyTextAttr::s_defaultAttr;
std::unordered_map<wxString, wxString, wxStringHash, wxStringEqual>
         MyTextAttr::s_faceNameMap;
wxString MyTextAttr::s_defaultFaceName;  
wxString MyTextAttr::s_systemFaceName;  
const wxString MyStyledTextEdit::ClipboardID = "MyStyledTextFormat";

// Default constructor
MyTextAttr::MyTextAttr()
    : wxTextAttr(), m_fractPointSize(0.0)
{
    m_fractPointSize = static_cast<double>(GetFontSize());
}

// Copy constructor
MyTextAttr::MyTextAttr(const wxTextAttr& attr)
    : wxTextAttr(attr), m_fractPointSize(0.0)
{
    // C++17の確実な型判定: 渡されたオブジェクトの実体が完全に MyTextAttr 型であるかチェック
    if (typeid(attr) == typeid(MyTextAttr)) {
        // 完全に型が一致しているので、安全に static_cast でダウンキャスト可能
        const MyTextAttr& myAttr = static_cast<const MyTextAttr&>(attr);
        m_fractPointSize = myAttr.GetFractionalPointSize();
    } else {
        // 外部から普通の wxTextAttr が渡された場合は、標準の整数サイズから実数を復元
        m_fractPointSize = static_cast<double>(attr.GetFontSize());
    }
}

double MyTextAttr::GetFractionalPointSize() const
{
    // Return fractional size, fallback to standard integer font size if it's 0
    return (m_fractPointSize != 0.0) ? m_fractPointSize : static_cast<double>(GetFontSize());
}

void MyTextAttr::SetFractionalPointSize(double pointSize)
{
    m_fractPointSize = pointSize;
    SetFontSize(static_cast<int>(pointSize));
}

std::string MyTextAttr::ToString() const
{
    std::string result = "f{";
    const std::string faceName = GetFontFaceName().ToStdString(wxConvUTF8);
    for (unsigned char ch : faceName) {
        if (ch == '%' || ch == '}') {
            static constexpr char hex[] = "0123456789ABCDEF";
            result.push_back('%');
            result.push_back(hex[ch >> 4]);
            result.push_back(hex[ch & 0x0F]);
        } else {
            result.push_back(static_cast<char>(ch));
        }
    }
    result.push_back('}');

    std::ostringstream size;
    size << std::setprecision(std::numeric_limits<double>::max_digits10)
         << GetFractionalPointSize();
    result += "s" + size.str();

    const wxColour colour = GetTextColour();
    if (colour.IsOk()) {
        auto rgba = colour.GetRGBA();
        if (rgba != 0xff000000) {
            std::ostringstream colorString;
            colorString << "c" << std::uppercase << std::hex << std::setw(8)
                        << std::setfill('0') << colour.GetRGBA();
            result += colorString.str();
        } else {
            //  ff000000 (opaque black color) is handled as default
        }
    } else {
        result += "cn"; //  Null colour
    }
    if (GetFontWeight() == wxFONTWEIGHT_BOLD)
        result += "B";
    if (GetFontStyle() == wxFONTSTYLE_ITALIC)
        result += "i";

    const long effects = GetTextEffects();
    if (effects & wxTEXT_ATTR_EFFECT_SUPERSCRIPT)
        result += "^";
    else if (effects & wxTEXT_ATTR_EFFECT_SUBSCRIPT)
        result += "_";

    return result;
}

bool MyTextAttr::FromString(std::string str)
{
    auto isMarker = [](char ch) {
        return ch == 'f' || ch == 's' || ch == 'c' || ch == 'B' ||
               ch == 'i' || ch == '^' || ch == '_';
    };
    auto hexValue = [](char ch) -> int {
        if (ch >= '0' && ch <= '9') return ch - '0';
        if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
        if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
        return -1;
    };

    bool hasFaceName = false;
    bool hasSize = false;
    bool hasColour = false;
    bool isBold = false;
    bool isItalic = false;
    long effects = wxTEXT_ATTR_EFFECT_NONE;
    wxString faceName;
    double pointSize = 0.0;
    wxColour colour = *wxBLACK;

    for (size_t pos = 0; pos < str.size();) {
        const char marker = str[pos++];
        if (marker == 'f') {
            if (hasFaceName || pos >= str.size() || str[pos++] != '{')
                return false;

            std::string decoded;
            bool closed = false;
            while (pos < str.size()) {
                const char ch = str[pos++];
                if (ch == '}') {
                    closed = true;
                    break;
                }
                if (ch == '%') {
                    if (pos + 1 >= str.size())
                        return false;
                    const int high = hexValue(str[pos]);
                    const int low = hexValue(str[pos + 1]);
                    if (high < 0 || low < 0)
                        return false;
                    const char escaped = static_cast<char>((high << 4) | low);
                    if (escaped != '%' && escaped != '}')
                        return false;
                    decoded.push_back(escaped);
                    pos += 2;
                } else {
                    decoded.push_back(ch);
                }
            }
            if (!closed)
                return false;
            faceName = wxString::FromUTF8(decoded.c_str());
            hasFaceName = true;
        } else if (marker == 's') {
            if (hasSize)
                return false;
            const size_t start = pos;
            while (pos < str.size() && !isMarker(str[pos]))
                ++pos;
            if (start == pos)
                return false;
            try {
                size_t parsed = 0;
                pointSize = std::stod(str.substr(start, pos - start), &parsed);
                if (parsed != pos - start || !std::isfinite(pointSize) ||
                    pointSize <= 0.0)
                    return false;
            } catch (const std::exception&) {
                return false;
            }
            hasSize = true;
        } else if (marker == 'c') {
            if (hasColour)
                return false;
            if (pos + 1 > str.size())
                return false;
            if (str[pos + 1] == 'n') {
                colour = wxNullColour;
                pos++;
            } else {
                if (pos + 8 > str.size())
                    return false;
                unsigned long rgba = 0;
                for (size_t i = 0; i < 8; ++i) {
                    const int digit = hexValue(str[pos + i]);
                    if (digit < 0)
                        return false;
                    rgba = (rgba << 4) | static_cast<unsigned long>(digit);
                }
                colour.SetRGBA(rgba);
                pos += 8;
            }
            hasColour = true;
        } else if (marker == 'B') {
            if (isBold)
                return false;
            isBold = true;
        } else if (marker == 'i') {
            if (isItalic)
                return false;
            isItalic = true;
        } else if (marker == '^') {
            if (effects != wxTEXT_ATTR_EFFECT_NONE)
                return false;
            effects = wxTEXT_ATTR_EFFECT_SUPERSCRIPT;
        } else if (marker == '_') {
            if (effects != wxTEXT_ATTR_EFFECT_NONE)
                return false;
            effects = wxTEXT_ATTR_EFFECT_SUBSCRIPT;
        } else {
            return false;
        }
    }

    if (!hasFaceName || !hasSize)
        return false;

    MyTextAttr parsedAttr;
    parsedAttr.SetFontFaceName(faceName);
    parsedAttr.SetFractionalPointSize(pointSize);
    parsedAttr.SetFontWeight(isBold ? wxFONTWEIGHT_BOLD : wxFONTWEIGHT_NORMAL);
    parsedAttr.SetFontStyle(isItalic ? wxFONTSTYLE_ITALIC : wxFONTSTYLE_NORMAL);
    parsedAttr.SetTextEffects(effects);
    parsedAttr.SetTextEffectFlags(
        wxTEXT_ATTR_EFFECT_SUPERSCRIPT | wxTEXT_ATTR_EFFECT_SUBSCRIPT);
    parsedAttr.SetFlags(wxTEXT_ATTR_FONT | wxTEXT_ATTR_EFFECTS | wxTEXT_ATTR_TEXT_COLOUR);
    parsedAttr.SetTextColour(colour);

    *this = parsedAttr;
    return true;
}

void MyTextAttr::CalcFontSizeAndOffset(double *fontsize, double *offset, MyGraphicsContext *gc) const
{
    wxDouble fs, ofs;
    fs = GetFractionalPointSize();
    long effects = GetTextEffects();
    double scaleFactor = 1.0;
    if (effects & wxTEXT_ATTR_EFFECT_SUPERSCRIPT) {
        ofs = fs * 0.5;
        scaleFactor = 0.75;
    } else if (effects & wxTEXT_ATTR_EFFECT_SUBSCRIPT) {
        ofs = -fs * 0.25;
        scaleFactor = 0.75;
    } else ofs = 0.0;

    //  Scale fontsize to pixel unit, so that raw pixels looks like 72-dpi
    if (gc && MyStyledText::PixelIsPoint) {
        wxDouble dpiX, dpiY;
        gc->GetDPI(&dpiX, &dpiY);
        scaleFactor *= 72.0 / dpiY;
    }
    if (fontsize)
        *fontsize = fs * scaleFactor;
    if (offset)
        *offset = ofs;
}

wxFont MyTextAttr::GetFontForGC(MyGraphicsContext *gc,
    const wxString &defaultFaceName) const
{
    int flags = wxFONTFLAG_DEFAULT; // 0 でも可ですが wxWidgets では DEFAULT が標準定義

    // フォントスタイルの判定
    wxFontStyle style = GetFontStyle();
    if (style == wxFONTSTYLE_ITALIC) {
        flags |= wxFONTFLAG_ITALIC;
    }
    else if (style == wxFONTSTYLE_SLANT) {
        flags |= wxFONTFLAG_SLANT;
    }

    // フォントウェイト（太さ）の判定
    wxFontWeight weight = GetFontWeight();
    if (weight == wxFONTWEIGHT_BOLD) {
        flags |= wxFONTFLAG_BOLD;
    }

    // 下線の判定
    if (GetFontUnderlined()) {
        flags |= wxFONTFLAG_UNDERLINED;
    }

    double fontsize;
    CalcFontSizeAndOffset(&fontsize, nullptr, gc);

    wxString facename = MyTextAttr::AmendFaceName(GetFontFaceName(), defaultFaceName);
    wxFont font(wxFontInfo((int)fontsize).FaceName(facename).AllFlags(flags));
    font.SetFractionalPointSize(fontsize);
    return font;
}

void MyTextAttr::SetTextAttribute(MyGraphicsContext* gc,
    const wxString &defaultFaceName) const
{
    if (!gc) return;
    wxFont font = GetFontForGC(gc, defaultFaceName);
    wxColour color = GetTextColour();
    if (!color.IsOk())
        color = *wxBLACK;
    gc->SetFont(font, color);
}

bool MyTextAttr::Apply(const MyTextAttr& style, const MyTextAttr* compareWith)
{
    bool changed = wxTextAttr::Apply(style, compareWith);
    if (style.GetFlags() & wxTEXT_ATTR_FONT_SIZE) {
        double fsize = style.GetFractionalPointSize();
        if (!compareWith || fsize != compareWith->GetFractionalPointSize()) {
            if (GetFractionalPointSize() != fsize) {
                SetFractionalPointSize(fsize);
                changed = true;
            }
        }
    }
    return changed;
}

const wxString &MyTextAttr::GetSystemFaceName()
{
    if (s_systemFaceName == "") {
        //  Initialize the fallback face name
        std::vector<wxString> ss = {
            "Noto Sans JP", "Noto Sans CJK JP", "Hiragino Sans"
        };
        for (auto s: ss) {
            if (wxFontEnumerator::IsValidFacename(s)) {
                s_systemFaceName = s;
                break;
            }
        }
        if (s_systemFaceName == "") {
            //  font name of the system font
            wxFont font = *wxNORMAL_FONT;
            s_systemFaceName = font.GetFaceName();
        }
    }
    return s_systemFaceName;
}

const MyTextAttr &MyTextAttr::GetDefaultTextAttr()
{
    if (!s_defaultAttr.HasFont()) {
        //  Needs initialization
        wxFont font = *wxNORMAL_FONT;
        s_defaultAttr = MyTextAttr(*wxBLACK, wxNullColour, font);
        s_defaultAttr.SetFontFaceName(".");  //  Default font
        s_defaultAttr.SetFlags(wxTEXT_ATTR_FONT | wxTEXT_ATTR_EFFECTS | wxTEXT_ATTR_TEXT_COLOUR);
        s_defaultAttr.SetTextEffectFlags(wxTEXT_ATTR_EFFECT_SUPERSCRIPT | wxTEXT_ATTR_EFFECT_SUBSCRIPT);
    }
    return s_defaultAttr;
}

//  Equality check
//  Compare the following attributes
//  FaceName, FractionalPointSize, FontWeight, FontStyle,
//  TextColour, TextEffects
bool MyTextAttr::IsEqual(const MyTextAttr& attr)
{
    if (GetFontFaceName() != attr.GetFontFaceName() ||
        GetFractionalPointSize() != attr.GetFractionalPointSize() ||
        GetFontWeight() != attr.GetFontWeight() ||
        GetFontStyle() != attr.GetFontStyle())
        return false;
    auto col1 = GetTextColour();
    auto col2 = attr.GetTextColour();
    if (col1.IsOk() != col2.IsOk())
        return false;
    if (col1.IsOk() && col1.GetRGBA() != col2.GetRGBA())
        return false;
    if (GetTextEffects() != attr.GetTextEffects())
        return false;
    return true;
}

wxString MyTextAttr::AmendFaceName(const wxString &faceName,
    const wxString &defaultFaceName)
{
    if (wxFontEnumerator::IsValidFacename(faceName))
        return faceName;
    if (faceName == ".") {
        if (defaultFaceName == "" || defaultFaceName == ".")
            return GetSystemFaceName();
        else return defaultFaceName;
    }
    static bool mapNeedsInitialize = true;
    if (mapNeedsInitialize) {
        bool b1 = wxFontEnumerator::IsValidFacename("Noto Sans JP");
        bool b2 = wxFontEnumerator::IsValidFacename("Noto Sans CJK JP");
        if (b1 && !b2) {
            s_faceNameMap["Noto Sans CJK JP"] = "Noto Sans JP";
        } else if (!b1 && b2) {
            s_faceNameMap["Noto Sans JP"] = "Noto Sans CJK JP";
        }
        mapNeedsInitialize = false;
    }
    if (s_faceNameMap.count(faceName) > 0) {
        return s_faceNameMap[faceName];
    } else return s_systemFaceName;
}

void MyTextAttr::SetReplacementFaceName(const wxString &srcFaceName,
        const wxString &replacementFaceName)
{
    if (wxFontEnumerator::IsValidFacename(replacementFaceName))
        s_faceNameMap[srcFaceName] = replacementFaceName;
}

bool MyStyledText::PixelIsPoint = false;

MyStyledText::MyStyledText() {
}

size_t MyStyledText::AttrIndexForPos(size_t pos) const {
    for (size_t i = 0; i < m_attrlist.size(); ++i) {
        if (m_attrlist[i].start > pos) {
            return static_cast<int>(i) - 1;
        }
    }
    return static_cast<int>(m_attrlist.size()) - 1;
}

AttrRange MyStyledText::AttrForPos(size_t pos, const MyTextAttr *defaultAttr) const
{
    if (!defaultAttr)
        defaultAttr = &(MyTextAttr::GetDefaultTextAttr());

    int n = AttrIndexForPos(pos);
    size_t epos = 0;

    if (n == static_cast<int>(m_attrlist.size()) - 1) {
        epos = m_content.length();
    } else {
        epos = m_attrlist[n + 1].start;
    }

    if (n < 0) {
        return { *defaultAttr, 0, epos };
    } else {
        return { m_attrlist[n].attr, m_attrlist[n].start, epos };
    }
}

std::string MyStyledText::AttrToString(const MyTextAttr& attr) const
{
    std::vector<std::string> parts;

    // Handle Font Style
    wxFontStyle style = attr.GetFontStyle();
    if (style == wxFONTSTYLE_ITALIC) {
        parts.push_back("italic");
    } else if (style == wxFONTSTYLE_SLANT) {
        parts.push_back("slant");
    }

    // Handle Font Weight
    wxFontWeight weight = attr.GetFontWeight();
    if (weight > wxFONTWEIGHT_NORMAL) {
        parts.push_back("bold");
    } else if (weight < wxFONTWEIGHT_NORMAL) {
        parts.push_back("light");
    }

    // Handle Font Size
    int size = attr.GetFontSize();
    parts.push_back(std::to_string(size));

    // Join with comma (mimicking ",".join(s))
    std::ostringstream oss;
    for (size_t i = 0; i < parts.size(); ++i) {
        if (i > 0) oss << ",";
        oss << parts[i];
    }
    return oss.str();
}

void MyStyledText::ApplyAttrForRange(size_t s, size_t e,
    const MyTextAttr& attr, const MyTextAttr *compare)
{
    int si = AttrIndexForPos(s);
    int ei = AttrIndexForPos(e);

    // Iterating backwards from ei down to si (inclusive)
    for (int i = ei; i >= si; --i) {
        // Safe bounds checking since we are decrementing signed integers
        if (i < 0 || i >= static_cast<int>(m_attrlist.size())) continue;
        auto a = m_attrlist[i];
        if (i == ei && e == a.start) {
            continue;
        }
        MyTextAttr at(a.attr);
        at.Apply(attr, compare); // Native wxTextAttr method
        if (!at.IsEqual(a.attr)) {
            if (i == ei && e < m_content.length() && e > a.start) {
                // The last attr is divided
                m_attrlist.insert(m_attrlist.begin() + (i + 1), AttrEntry{ a.attr, e });
            }
            if (i == si && s > a.start) {
                // The first attr is divided
                m_attrlist.insert(m_attrlist.begin() + i, AttrEntry{ a.attr, a.start });
                // Note: Because we inserted an element before index i, 
                // the original element "a" is now shifted to index i + 1.
                m_attrlist[i + 1].start = s;
                m_attrlist[i + 1].attr = at;
            } else {
                m_attrlist[i].attr = at;
            }
        }
    }
    ClearLineCache(); //  Needs recalculation
}

size_t MyStyledText::ReplaceTextData(size_t s, size_t e, const std::wstring& text, const MyTextAttr& currentAttr)
{
    size_t content_len = m_content.length();
    
    if (s <= content_len) {
        size_t count = (e > s) ? (e - s) : 0;
        if (s + count > content_len)
            count = content_len - s;
        m_content.replace(s, count, text);
    }
    
    size_t ln = text.length();
    int idx = AttrIndexForPos(s);

    //  Insert attribute and shift forward
    if (ln > 0) {
        if (idx < 0) {
            m_attrlist.push_back(AttrEntry{ currentAttr, s });
            idx = 0;
        } else {
            MyTextAttr attr = m_attrlist[idx].attr;
            if (!attr.IsEqual(currentAttr)) {
                if (s > m_attrlist[idx].start && s < content_len) {
                    idx++;
                    m_attrlist.insert(m_attrlist.begin() + idx, AttrEntry{ attr, s });
                } else if (s == content_len) {
                    idx++;
                }
                m_attrlist.insert(m_attrlist.begin() + idx, AttrEntry{ currentAttr, s });
            }
        }

        // +ln shift the boundary points after idx
        for (size_t i = static_cast<size_t>(idx) + 1; i < m_attrlist.size(); ++i) {
            m_attrlist[i].start += ln;
        }
    }

    //  backward shift and clean up
    size_t d = (e > s) ? (e - s) : 0;
    if (d > 0 && idx >= 0) {
        size_t lim = s + ln;
        for (int i = static_cast<int>(m_attrlist.size()) - 1; i >= idx; --i) {
            if (m_attrlist[i].start > lim) {
                m_attrlist[i].start = std::max(m_attrlist[i].start, lim + d) - d;
            }
        }
        //  Delete empty attribute section
        size_t current_lim = m_content.length();
        for (int i = static_cast<int>(m_attrlist.size()) - 1; i >= idx; --i) {
            if (i > 0 && m_attrlist[i].start == current_lim) {
                m_attrlist.erase(m_attrlist.begin() + i);
            } else {
                current_lim = m_attrlist[i].start;
            }
        }

        //  Merge equal attribute sections
        for (int i = static_cast<int>(m_attrlist.size()) - 1; i >= idx; --i) {
            if (i > 0) {
                if (m_attrlist[i - 1].attr.IsEqual(m_attrlist[i].attr)) {
                    m_attrlist.erase(m_attrlist.begin() + i);
                }
            }
        }
    }
    
    ClearLineCache();
    return s + ln;
}

size_t MyStyledText::InsertStyledTextData(size_t s, const MyStyledText& srcData)
{
    size_t content_len = m_content.length();
    if (s > content_len)
        s = content_len;

    size_t insert_len = srcData.m_content.length();
    if (insert_len == 0)
        return 0;

    m_content.insert(s, srcData.m_content);

    //  Shift existing attributes after s
    int idx = AttrIndexForPos(s);
    size_t loop_start_idx = (idx < 0) ? 0 : static_cast<size_t>(idx);
    
    for (size_t i = loop_start_idx; i < m_attrlist.size(); ++i) {
        if (m_attrlist[i].start >= s) {
            m_attrlist[i].start += insert_len;
        }
    }

    //  Insert new attributes with shifting the positions by s
    size_t target_insert_idx = 0;
    for (size_t i = 0; i < m_attrlist.size(); ++i) {
        if (m_attrlist[i].start >= s) {
            target_insert_idx = i;
            break;
        }
        if (i == m_attrlist.size() - 1) {
            target_insert_idx = m_attrlist.size();
        }
    }

    for (size_t i = 0; i < srcData.m_attrlist.size(); ++i) {
        const auto& srcEntry = srcData.m_attrlist[i];
        
        AttrEntry newEntry;
        newEntry.attr = srcEntry.attr;
        newEntry.start = srcEntry.start + s;

        //  Safety check: in case the first attribute does not begin at 0
        if (i == 0 && srcEntry.start > 0) {
            newEntry.start = s;
        }

        m_attrlist.insert(m_attrlist.begin() + target_insert_idx + i, newEntry);
    }

    //  Clean up
    for (int i = static_cast<int>(m_attrlist.size()) - 1; i > 0; --i) {
        if (m_attrlist[i - 1].attr.IsEqual(m_attrlist[i].attr)) {
            m_attrlist.erase(m_attrlist.begin() + i);
        }
    }

    ClearLineCache();
    return insert_len;
}

std::string MyStyledText::ToJsonString(size_t s, size_t e) const
{
    size_t content_len = m_content.length();
    
    //  Clipping the range
    if (s > content_len)
        s = content_len;
    if (e > content_len)
        e = content_len;
    if (e < s)
        e = s;

    // 1. 部分テキストの切り出し
    std::wstring subContent = m_content.substr(s, e - s);

    nlohmann::json j;
    j["content"] = wxString(subContent).ToStdString(wxConvUTF8);
    j["attrlist"] = nlohmann::json::array();

    // 2. 指定範囲にかかる属性リストの抽出と座標補正
    for (size_t i = 0; i < m_attrlist.size(); ++i) {
        const auto& a = m_attrlist[i];
        
        // 次の属性の開始位置（現在の属性の有効期間の終わり）
        size_t next_start = (i + 1 < m_attrlist.size()) ? m_attrlist[i + 1].start : content_len;

        // この属性の範囲が、指定された選択範囲 (s から e) と重なっているか判定
        if (next_start > s && a.start < e) {
            nlohmann::json item;
            
            // 重要：コピーされた部分テキスト内での「相対的な開始座標」に変換する
            // 選択範囲の途中から始まる場合は 0 にクリップ
            if (a.start <= s) {
                item["start"] = 0;
            } else {
                item["start"] = a.start - s;
            }

            item["attr"] = a.attr.ToString();

            j["attrlist"].push_back(item);
        }
    }

    // 隣り合う同一属性セクションが（クリップの結果）重複した場合の簡易マージ処理
    // (必要に応じて。通常はデシリアライズ側や挿入側で綺麗にマージされるため省略しても実用上問題ありません)

    return j.dump();
}

bool MyStyledText::FromJsonString(const std::string& jsonStr)
{
    try {
        auto j = nlohmann::json::parse(jsonStr);
        if (!j.contains("content") || !j.contains("attrlist")) return false;
        
        // テキストの復元
        std::string rawContent = j["content"];
        std::wstring content = wxString::FromUTF8(rawContent).ToStdWstring();
        
        std::vector<AttrEntry> attrlist;
        for (const auto& item : j["attrlist"]) {
            AttrEntry entry;
            entry.start = item["start"];
            if (!item.contains("attr") ||
                !entry.attr.FromString(item["attr"].get<std::string>()))
                return false;
            attrlist.push_back(entry);
        }
        m_content = std::move(content);
        m_attrlist = std::move(attrlist);
        ClearLineCache();
        return true;
    } catch (...) {
        return false; // パース失敗
    }
}

void MyStyledText::DumpLineCache() {
    for (int i = 0; i < m_lineCache.size(); i++) {
        const auto &c = m_lineCache[i];
        const auto &ws = c.listOfWidths;
        std::ostringstream st;
        for (int j = 0; j < ws.size(); j++) {
            char buf[20];
            snprintf(buf, sizeof buf, "%s%g", (j == 0 ? "" : ","), ws[j]);
            st << buf;
        }
        printf("lineCache[%d] = ['%s', s=%d, e=%d, x=%g, y=%g, a=%g, d=%g, b=%g, ws=[%s], eol=%d]\n",
            i, AttrToString(c.attr).c_str(),
            (int)c.startPos, (int)c.endPos, (double)c.x, (double)c.y,
            (double)c.ascent, (double)c.descent, (double)c.baseOffset,
            st.str().c_str(), (int)c.endOfLine);
    }
}

void MyStyledText::SetTargetWidth(double width)
{
    if (m_targetWidth != width) {
        m_targetWidth = width;
        ClearLineCache();
    }
}

void MyStyledText::RecalcLineCache()
{
    // 一時的なグラフィックスコンテキストを作成
    std::unique_ptr<MyGraphicsContext> tempGc(MyGraphicsContext::CreateMeasuringContext());
    MyGraphicsContext *gc = tempGc.get();
    if (!gc) return; // コンテキストが作成できなければ処理を中断

    size_t content_len = m_content.length();
    m_lineCache.clear();

    size_t alidx = 0;
    size_t a2_next = (m_attrlist.size() <= 1) ? content_len : m_attrlist[1].start;
    
    size_t lcctop = 0;      // 直前の行頭のインデックス
    size_t a1 = 0;
    double x = 0.0;         // 現在の文字列のX座標
    int lnum = 0;           // 物理行番号
//    std::vector<double> lh; // 行の高さリスト

    wxString defaultFont = (m_defaultFontCallback ? m_defaultFontCallback() : "");

    while (a1 < content_len)
    {
        int linebreak = 0; // 0: 改行なし, 1: \nによる改行, 2: 折り返し改行
        if (a1 >= a2_next) {
            alidx++;
            a2_next = (alidx + 1 >= m_attrlist.size()) ? content_len : m_attrlist[alidx + 1].start;
        }
        size_t a2 = a2_next;
        if (a1 == a2) {
            a1++; // 無限ループ防止
            continue;
        }

        // 部分文字列の切り出し
        std::wstring s = m_content.substr(a1, a2 - a1);
        size_t newline_pos = s.find(L'\n');
        if (newline_pos != std::wstring::npos) {
            size_t n = newline_pos + 1;
            // 改行がある場合、\n を半角スペースに置き換えてTextExtentを計測
            s = s.substr(0, n - 1) + L" ";
            a2 = a1 + n;
            linebreak = 1; // 物理改行
        }

        // 新しいキャッシュエントリの作成
        LineCacheEntry cc;
        cc.attr = m_attrlist[alidx].attr;
        cc.startPos = a1;
        cc.endPos = a2;
        cc.x = x;
        cc.y = 0.0;  // あとで計算する
        cc.lnum = lnum;

        cc.attr.SetTextAttribute(gc, defaultFont);
        double fontsize, base_offset;
        cc.attr.CalcFontSizeAndOffset(&fontsize, &base_offset, gc);

        // テキスト幅・高さの計測
        // w: 幅、h: 高さ、d: ディセント（ベースラインからのはみ出し高さ）、l: 行間
        wxDouble w = 0, h = 0, d = 0, l = 0;
        gc->MyGetTextExtent(wxString(s), fontsize, &w, &h, &d, &l);
        // printf("%ls %g %g %g %g\n", s.c_str(), w, h, d, l);

        // 部分文字列の幅
        wxArrayDouble ds_wx;
        gc->MyGetPartialTextExtents(wxString(s), fontsize, ds_wx);
        
        // wxArrayDouble から std::vector<double> へ変換
        std::vector<double> ds(ds_wx.begin(), ds_wx.end());
        // 折り返しが必要かどうかを判断
        for (size_t i = 0; i < ds.size(); ++i) {
            if (m_targetWidth > 0.0 && x + ds[i] > m_targetWidth) {
                //  この行はもういっぱい
                if (x == 0.0 && i == 0) continue; // 論理行先頭には必ず１文字入れる
                if (i == 0) {
                    //  前のエントリで行がいっぱいになった
                    //  x > 0.0 なので前のエントリは必ず存在し、かつ endOfLine == 0 のはず
                    auto &ccback = m_lineCache.back();
                    ccback.endOfLine = 2;  // 物理行の終端とする
                    lnum++;   // 次の物理行として扱う
                    x = 0.0;
                    cc.lnum = lnum;
                    cc.x = x;
                    continue; // 最低１文字は入れる（上のif文と同じ）
                }
                a2 = a1 + i;
                cc.endPos = a2;
                s = s.substr(0, i);
                ds.resize(i);
                linebreak = 2;
                break;
            }
        }
        cc.endOfLine = linebreak;

        // 末尾に1つ追加 (ハンドリングを容易にするためのダミー)
        if (!ds.empty()) {
            ds.push_back(ds.back() + 1.0);
        } else {
            ds.push_back(1.0);
        }
        cc.listOfWidths = ds;

        // アセント（「行の」ベースラインより上の高さ）とディセント
        // 上付き・下付きの場合はフォントのアセント／ディセントとは異なる（base_offset分ずれる）
        //#if defined(__WXMAC__)
        //h -= l;
        //#endif
        cc.ascent = (h - d) + base_offset;
        cc.descent = d - base_offset;
        cc.baseOffset = base_offset;

        // いったんリストにプッシュ（行の高さの処理はあとでまとめて行う）
        m_lineCache.push_back(cc);
        // 改行するかどうか
        if (linebreak > 0) {
            lnum++;
            x = 1.0;
        } else {
            // 改行がない場合は、次の文字のX座標を進める
            if (a2 - a1 - 1 < ds.size()) {
                x += ds[a2 - a1 - 1];
            }
        }
        a1 = a2;
    }

    // 3. 空テキスト、または末尾が改行コードの場合の「空行」の追加処理
    if (content_len == 0 || m_content[content_len - 1] == L'\n') {
        LineCacheEntry cc;
        cc.startPos = content_len;
        cc.endPos = content_len;
        cc.x = 0.0;
        cc.y = 0.0;  // あとで計算する
        cc.lnum = lnum;
        cc.endOfLine = 2; 
        cc.listOfWidths = { 1.0 };

        if (content_len == 0) {
            //  空行の高さを決定（デフォルトの文字属性を使う）
            cc.attr = MyTextAttr::GetDefaultTextAttr();
            cc.attr.SetTextAttribute(gc, defaultFont);
            double fontsize;
            cc.attr.CalcFontSizeAndOffset(&fontsize, nullptr, gc);
            wxDouble w = 0, h = 0, d = 0, l = 0;
            gc->MyGetTextExtent(wxString("M"), fontsize, &w, &h, &d, &l);
            cc.ascent = h - d;
            cc.descent = d;
            cc.baseOffset = 0.0;
        } else {
            auto &ccb = m_lineCache.back();
            cc.attr = ccb.attr;
            cc.ascent = ccb.ascent;
            cc.descent = ccb.descent;
            cc.baseOffset = ccb.baseOffset;
        }
        m_lineCache.push_back(cc);
    } else {
        if (!m_lineCache.empty()) {
            m_lineCache.back().endOfLine = 2;
        }
    }

    // 4. Y座標の確定処理
    double ascent_max = 0.0;
    double descent_max = 0.0;
    double currentY = 0.0;
    int j = 0;
    for (int i = 0; i < m_lineCache.size(); i++) {
        auto &cci = m_lineCache[i];
        ascent_max = std::max(ascent_max, cci.ascent);
        descent_max = std::max(descent_max, cci.descent);
        if (cci.endOfLine != 0) {
            //  j..i の間のy座標を確定
            while (j <= i) {
                auto &ccj = m_lineCache[j];
                ccj.y = currentY + ascent_max;
                ccj.ascent_l = ascent_max;
                ccj.descent_l = descent_max;
                j++;
            }
            currentY += ascent_max + descent_max + 1.0;
            ascent_max = descent_max = 0.0;
            j = i + 1;
        }
    }
}

void MyStyledText::RecalcLineCacheIfNeeded()
{
    if (m_lineCache.size() > 0) return;
    RecalcLineCache();
}

// ClearLineCache
void MyStyledText::ClearLineCache()
{
    // 行キャッシュの std::vector を完全にクリア
    m_lineCache.clear();
}

std::vector<MyRect2D> MyStyledText::RectsForRange(size_t start, size_t end, bool tightBound)
{
    // キャッシュが空なら再計算
    RecalcLineCacheIfNeeded();

    MyGraphicsContext *gc = nullptr;
    if (tightBound)
        gc = MyGraphicsContext::CreateMeasuringContext();

    size_t content_len = m_content.length();

    //  Clip the arguments by the content length
    start = std::min(start, content_len);
    end = std::min(end, content_len);

    std::vector<MyRect2D> rects;

    wxString defaultFont = (m_defaultFontCallback ? m_defaultFontCallback() : "");

    for (size_t n = 0; n < m_lineCache.size(); ++n)
    {
        const auto& cc = m_lineCache[n];

        // このキャッシュの範囲内にある対象文字の範囲
        size_t pos1 = std::max(start, cc.startPos);
        size_t pos2 = std::min(end, cc.endPos);
        // 対象文字がある場合
        if (pos1 < pos2) {
            size_t i1 = pos1 - cc.startPos;
            size_t i2 = pos2 - cc.startPos;
            double x = 0.0;
            if (i1 == 0) {
                x = cc.x;
            } else {
                // listOfWidths の範囲外アクセスを防ぐ安全弁
                if (i1 - 1 < cc.listOfWidths.size()) {
                    x = cc.x + cc.listOfWidths[i1 - 1];
                } else {
                    x = cc.x;
                }
            }

            double w = 0.0;
            if (i2 > 0 && i2 - 1 < cc.listOfWidths.size()) {
                w = (cc.x + cc.listOfWidths[i2 - 1]) - x;
            }

            //  Get full line height
            double y = cc.y - cc.ascent_l;
            double h = cc.ascent_l + cc.descent_l;

            if (gc) {
                //  Calc tight binding rect if possible
                wxDouble xt, yt, wt, ht;
                cc.attr.SetTextAttribute(gc, defaultFont);
                wxString wtext = wxString(m_content.data() + pos1, pos2 - pos1);
                wxFont font = cc.attr.GetFontForGC(gc, defaultFont);
                if (gc->GetTightTextBoundingBox(wtext, font, &xt, &yt, &wt, &ht)) {
                    x = x + xt;     // x origin by cc info plus xt
                    y = cc.y - cc.baseOffset + yt;  // baseline - ascent
                    w = wt;
                    h = ht;
                }
            }
            rects.push_back(MyRect2D(x, y, w, h));
        }
    }
    if (gc)
        delete gc;
    return rects;
}

std::optional<MyRect2D> MyStyledText::RectForPosition(size_t pos, bool rectAtEOL,
    bool fullLineHeight, double *outBaseline)
{
    // キャッシュが空なら再計算
    RecalcLineCacheIfNeeded();

    size_t content_len = m_content.length();

    for (size_t n = 0; n < m_lineCache.size(); ++n)
    {
        const auto& cc = m_lineCache[n];

        // 通常の文字範囲内、またはキャッシュの最後の要素である場合
        if ((pos >= cc.startPos && pos < cc.endPos) || n == m_lineCache.size() - 1)
        {
            // インデックスのアンダーフローを防ぐため、安全に位置の差分を計算
            size_t i = (pos >= cc.startPos) ? (pos - cc.startPos) : 0;
            
            double x = 0.0;
            if (i == 0) {
                x = cc.x;
            } else {
                // listOfWidths の範囲外アクセスを防ぐ安全弁
                if (i - 1 < cc.listOfWidths.size()) {
                    x = cc.x + cc.listOfWidths[i - 1];
                } else {
                    x = cc.x;
                }
            }

            double w = 0.0;
            if (i < cc.listOfWidths.size()) {
                w = (cc.x + cc.listOfWidths[i]) - x;
            }

            double y = cc.y - cc.ascent;
            double h = cc.ascent + cc.descent;
            if (fullLineHeight) {
                y = cc.y - cc.ascent_l;
                h = cc.ascent_l + cc.descent_l;
            }
            if (outBaseline)
                *outBaseline = cc.y;
            return MyRect2D(x, y, w, h);
        }
        // 行末（改行位置）の特殊ハンドリング
        else if (cc.endOfLine > 0 && pos == cc.endPos)
        {
            double x = 0.0;
            double y = 0.0;
            double h = 0.0;

            if (cc.endOfLine == 1 && !rectAtEOL && n < m_lineCache.size() - 1)
            {
                // 末尾が '\n' かつ rectAtEOL が False の場合 -> 次の行の先頭
                auto &ccn = m_lineCache[n + 1];
                x = ccn.x;
                if (fullLineHeight) {
                    y = ccn.y - ccn.ascent_l;
                    h = ccn.ascent_l + ccn.descent_l;
                } else {
                    y = ccn.y - ccn.ascent;
                    h = ccn.ascent + ccn.descent;
                }
                if (outBaseline)
                    *outBaseline = ccn.y;
            }
            else
            {
                // それ以外（折り返しによる行末など）
                size_t idx = (pos >= cc.startPos) ? (pos - cc.startPos) : 0;
                if (idx > 0 && idx - 1 < cc.listOfWidths.size()) {
                    x = cc.x + cc.listOfWidths[idx - 1];
                } else {
                    x = cc.x;
                }
                if (fullLineHeight) {
                    y = cc.y - cc.ascent_l;
                    h = cc.ascent_l + cc.descent_l;
                } else {
                    y = cc.y - cc.ascent;
                    h = cc.ascent + cc.descent;
                }
                if (outBaseline)
                    *outBaseline = cc.y;
            }

            return MyRect2D(x, y, 1.0, h);
        }
    }

    // 位置が範囲外の場合は Python の None に相当する std::nullopt を返す
    return std::nullopt;
}

std::pair<std::optional<size_t>, bool> MyStyledText::PositionForCoord(double x, double y)
{
    // キャッシュが空なら再計算
    RecalcLineCacheIfNeeded();

    size_t content_len = m_content.length();

    for (const auto& cc : m_lineCache)
    {
        // 行のY座標範囲の判定 (y < 行の下端)
        if (y < cc.y + cc.descent)
        {
            // 文字が1つもない最終行の場合
            if (cc.startPos == content_len)
            {
                return { cc.startPos, false };
            }

            // 行内の各文字のX座標を走査
            for (size_t i = cc.startPos; i < cc.endPos; ++i)
            {
                size_t idx = i - cc.startPos;
                if (idx < cc.listOfWidths.size())
                {
                    double x1 = cc.x + cc.listOfWidths[idx];
                    if (x < x1)
                    {
                        return { i, false };
                    }
                }
            }

            // 行末に到達した場合の特殊処理
            if (cc.endOfLine == 1) // 論理（および物理）行の末尾: '\n' がある場合
            {
                if (cc.endPos > 0) {
                    return { cc.endPos - 1, false }; // '\n' の位置を返す
                }
            }
            else if (cc.endPos == content_len) // ドキュメント全体の末尾（'\n'なし）
            {
                return { cc.endPos, false }; // 文字列の長さ（末尾インデックス）を返す
            }
            else if (cc.endOfLine == 2) // 物理行の末尾（折り返し地点で、次の行へ続く場合）
            {
                if (cc.endPos > 0) {
                    return { cc.endPos - 1, true }; // 行末の最後の文字位置と True フラグを返す
                }
            }
        }
    }

    // どの行の範囲にも収まらなかった場合は、位置なし(std::nullopt)を返す
    return { std::nullopt, false };
}

MyRect2D MyStyledText::EnclosingRect(double *outBaseline)
{
    RecalcLineCacheIfNeeded();
    if (m_lineCache.size() == 0)
        return MyRect2D{0, 0, 0, 0};

    double minX = DBL_MAX;
    double minY = DBL_MAX;
    double maxX = -DBL_MAX;
    double maxY = -DBL_MAX;
    double baseline = DBL_MAX;
    for (const auto& cc : m_lineCache)
    {
        double lastWidth = 0.0;
        if (!cc.listOfWidths.empty()) {
            lastWidth = cc.listOfWidths.back();
        }
        minX = std::min(cc.x, minX);
        maxX = std::max(cc.x + lastWidth + 1.0, maxX);
        minY = std::min(cc.y - cc.ascent_l, minY);
        maxY = std::max(cc.y + cc.descent_l, maxY);
        if (baseline == DBL_MAX)
            baseline = cc.y;
    }
    if (outBaseline)
        *outBaseline = baseline;
    return MyRect2D{ minX, minY, maxX - minX, maxY - minY };
}

std::pair<double, double> MyStyledText::CalcOptimumSize(double limitWidth)
{
    std::vector<LineCacheEntry> save_lineCache;
    double save_targetWidth = m_targetWidth;

    if (save_targetWidth != limitWidth) {
        save_lineCache = std::move(m_lineCache);
        SetTargetWidth(limitWidth);
        RecalcLineCache();
    }
    MyRect2D r = EnclosingRect();
    if (save_targetWidth != limitWidth) {
        m_targetWidth = save_targetWidth;
        m_lineCache = std::move(save_lineCache);
    }
    return { r.m_width, r.m_height };
}

void MyStyledText::DrawInGC(MyGraphicsContext *gc, double x, double y,
    int start, int len)
{
    size_t content_len = m_content.length();
    bool drawTextByChar = gc->m_drawTextByChar;

    if (start >= content_len)
        return;  //  Draw nothing
    if (len > start + content_len)
        len = content_len - start;
    int end = start + len;

    RecalcLineCacheIfNeeded();

    //  Search the lineCache index including start
    int idx;
    for (idx = 0; idx < m_lineCache.size(); idx++) {
        auto& cc = m_lineCache[idx];
        if (cc.startPos <= start && start < cc.endPos)
            break;
    }   
    if (idx >= m_lineCache.size())
        return;  //  Safty check

    // dccx, dccy are offset values to cc.x, cc.y
    double dccx, dccy;
    auto& ccs = m_lineCache[idx];
    if (start == ccs.startPos)
        dccx = -ccs.x;
    else
        dccx = -ccs.x - ccs.listOfWidths[start - ccs.startPos - 1];
    dccy = ccs.y - ccs.ascent_l;
    
    wxString defaultFont = (m_defaultFontCallback ? m_defaultFontCallback() : "");

    //  Draw each cache unit
    for (int i = idx; i < m_lineCache.size(); i++) {
        auto& cc = m_lineCache[i];
        if (cc.startPos >= end)
            break;
        //  Set font attributes
        cc.attr.SetTextAttribute(gc, defaultFont);
        double fontsize;
        cc.attr.CalcFontSizeAndOffset(&fontsize, nullptr, gc);
        //  When drawing substring, the second and following lines
        //  will not have horizontal offset
        if (cc.y > ccs.y)
            dccx = 0.0;
        //  Get the substring
        auto start0 = std::max((size_t)start, cc.startPos);
        auto len0 = std::min((size_t)end, cc.endPos) - start0;
        std::wstring s = m_content.substr(start0, len0);
        int dj = (start0 < cc.startPos ? 0 : start0 - cc.startPos);
        auto &widths = cc.listOfWidths;
        double dx = (dj == 0 ? 0.0 : widths[dj - 1]);
        //  Draw substring
        if (0) { // For debug
            dprintf("DrawInGC: DrawText(\"%ls\",%g,%g)\n",
                (const wchar_t*)s.c_str(), x+cc.x+dccx,y+cc.y+dccy-cc.ascent);
            dprintf("  x=%g,cc.x=%g,dccx=%g,y=%g,cc.y=%g,dccy=%g,cc.ascent=%g\n",
                x,cc.x,dccx,y,cc.y,dccy,cc.ascent);
        } // End debug
        if (drawTextByChar) {
            dj = (start < cc.startPos ? 0 : start - cc.startPos);
            wchar_t oneCharString[2] = {0, 0};
            for (int j = 0; j < s.size(); j++) {
                dx = (j + dj == 0 ? 0.0 : widths[j + dj - 1]);
                oneCharString[0] = s[j];
                gc->MyDrawText(wxString(oneCharString),
                    x + cc.x + dccx + dx,
                    y + cc.y + dccy - cc.ascent, fontsize);
            }
        } else {
            gc->MyDrawText(wxString(s),
                x + cc.x + dccx + dx, y + cc.y + dccy - cc.ascent, fontsize);
        }
    }
}

// Define the custom event token
wxDEFINE_EVENT(wxEVT_SELECTIONCHANGED, wxCommandEvent);

// Traditional wxWidgets event table binding
wxBEGIN_EVENT_TABLE(MyStyledTextEdit, wxWindow)
    EVT_PAINT(MyStyledTextEdit::OnPaint)
    EVT_SIZE(MyStyledTextEdit::OnResize)
    EVT_TIMER(wxID_ANY, MyStyledTextEdit::OnTimer)
    EVT_CHAR(MyStyledTextEdit::OnChar)
#if defined(__WXMSW__)
    EVT_KEY_DOWN(MyStyledTextEdit::OnKeyDown)
#endif
    EVT_MOUSE_EVENTS(MyStyledTextEdit::OnMouseEvents)
wxEND_EVENT_TABLE()

#if defined(__WXGTK__)
namespace {

void OnGtkImePreeditStart(GtkIMContext*, gpointer userData)
{
    auto* textEdit = static_cast<MyStyledTextEdit*>(userData);
    textEdit->SetCompositionText(L"", 0);
}

void UpdateGtkImePreeditFromContext(GtkIMContext* context, MyStyledTextEdit* textEdit)
{
    gchar* utf8Text = nullptr;
    PangoAttrList* attributes = nullptr;
    gint cursorPosition = 0;
    gtk_im_context_get_preedit_string(context, &utf8Text, &attributes, &cursorPosition);

    wxString preeditText = utf8Text ? wxString(utf8Text, wxConvUTF8) : wxString();
    std::wstring composition = preeditText.ToStdWstring();
    if (utf8Text)
        g_free(utf8Text);
    if (attributes)
        pango_attr_list_unref(attributes);

    const size_t cursor = cursorPosition > 0
        ? std::min(static_cast<size_t>(cursorPosition), composition.length()) : 0;
    textEdit->SetCompositionText(composition, cursor);
}

void OnGtkImePreeditChanged(GtkIMContext* context, gpointer userData)
{
    UpdateGtkImePreeditFromContext(context, static_cast<MyStyledTextEdit*>(userData));
}

void OnGtkImePreeditEnd(GtkIMContext*, gpointer userData)
{
    auto* textEdit = static_cast<MyStyledTextEdit*>(userData);
    textEdit->SetCompositionText(L"", 0);
}

void OnGtkImeCommit(GtkIMContext*, const gchar*, gpointer userData)
{
    // wxGTK's existing commit handler is connected first and inserts the text.
    // Clear only the visual preedit after that handler has processed it.
    auto* textEdit = static_cast<MyStyledTextEdit*>(userData);
    textEdit->SetCompositionText(L"", 0);
}

} // namespace
#endif

#if defined(__WXMSW__)
bool MyStyledTextEdit::MSWHandleMessage(WXLRESULT* result, WXUINT message,
                                        WXWPARAM wParam, WXLPARAM lParam)
{
    switch (message) {
    case WM_IME_STARTCOMPOSITION:
        m_compositionText.clear();
        m_compositionCursorPos = 0;
        UpdateImePosition();
        Refresh();
        break;

    case WM_IME_COMPOSITION:
        if ((lParam & (GCS_RESULTSTR | GCS_COMPSTR | GCS_CURSORPOS)) == 0)
            break;
        {
            HWND hwnd = static_cast<HWND>(GetHandle());
            HIMC imc = ImmGetContext(hwnd);
            if (!imc) {
                wxLogWarning("Failed to acquire the IME context.");
                break;
            }

            auto readString = [imc](DWORD index, std::wstring& text) {
                LONG byteLength = ImmGetCompositionStringW(imc, index, nullptr, 0);
                if (byteLength < 0 || byteLength % sizeof(wchar_t) != 0)
                    return false;
                text.assign(static_cast<size_t>(byteLength) / sizeof(wchar_t), L'\0');
                if (byteLength == 0)
                    return true;
                LONG bytesRead = ImmGetCompositionStringW(
                    imc, index, text.data(), static_cast<DWORD>(byteLength));
                if (bytesRead < 0 || bytesRead % sizeof(wchar_t) != 0)
                    return false;
                text.resize(static_cast<size_t>(bytesRead) / sizeof(wchar_t));
                return true;
            };

            std::wstring resultText;
            std::wstring compositionText;
            bool readSucceeded = true;
            const bool hasResult = (lParam & GCS_RESULTSTR) != 0;
            const bool hasComposition = (lParam & GCS_COMPSTR) != 0;
            if (hasResult)
                readSucceeded = readString(GCS_RESULTSTR, resultText);
            if (readSucceeded && hasComposition)
                readSucceeded = readString(GCS_COMPSTR, compositionText);

            std::optional<size_t> compositionCursorPos;
            if (hasComposition)
                compositionCursorPos = compositionText.length();
            if (readSucceeded && (lParam & GCS_CURSORPOS) != 0) {
                LONG cursorPos = ImmGetCompositionStringW(imc, GCS_CURSORPOS, nullptr, 0);
                if (cursorPos >= 0)
                    compositionCursorPos = static_cast<size_t>(cursorPos);
            }
            ImmReleaseContext(hwnd, imc);

            if (!readSucceeded) {
                wxLogWarning("Failed to read the IME composition string.");
                break;
            }

            if (hasResult) {
                m_compositionText.clear();
                m_compositionCursorPos = 0;
                if (!resultText.empty())
                    WriteText(resultText);
            }
            if (hasComposition) {
                m_compositionText = std::move(compositionText);
            }
            if (compositionCursorPos) {
                m_compositionCursorPos = *compositionCursorPos;
            }
            Refresh();
            *result = 0;
            return true;
        }

    case WM_IME_ENDCOMPOSITION:
        m_compositionText.clear();
        m_compositionCursorPos = 0;
        Refresh();
        break;
    }

    return wxWindow::MSWHandleMessage(result, message, wParam, lParam);
}

void MyStyledTextEdit::UpdateImePosition()
{
    HWND hwnd = static_cast<HWND>(GetHandle());
    HIMC imc = ImmGetContext(hwnd);
    if (!imc)
        return;

    const size_t caretPos = m_selection.first;
    const auto caretRect = m_textData.RectForPosition(caretPos, m_drawCursorAtEOL);
    if (caretRect) {
        const int x = static_cast<int>(std::lround((1.0 + caretRect->m_x) * m_scale));
        const int y = static_cast<int>(std::lround((1.0 + caretRect->m_y) * m_scale));

        COMPOSITIONFORM compositionForm{};
        compositionForm.dwStyle = CFS_POINT;
        compositionForm.ptCurrentPos = POINT{x, y};
        ImmSetCompositionWindow(imc, &compositionForm);

        CANDIDATEFORM candidateForm{};
        candidateForm.dwIndex = 0;
        candidateForm.dwStyle = CFS_CANDIDATEPOS;
        candidateForm.ptCurrentPos = POINT{
            x, y + static_cast<int>(std::lround(caretRect->m_height * m_scale))};
        ImmSetCandidateWindow(imc, &candidateForm);
    }

    ImmReleaseContext(hwnd, imc);
}
#endif

MyStyledTextEdit::MyStyledTextEdit(wxWindow* parent, wxWindowID id, 
                                   const wxPoint& pos, const wxSize& size, long style)
    : wxWindow(parent, id, pos, size, style | wxWANTS_CHARS)
{
    // Initialize the timer (binding it to this window instance)
    m_timer.SetOwner(this);

    // Thread-safe / runtime initialization of the static shared cursor
    if (!s_ibeamCursor.IsOk()) {
        s_ibeamCursor = wxCursor(wxCURSOR_IBEAM);
    }
    SetCursor(s_ibeamCursor);

    // Setup default text attributes
    m_defaultAttr = MyTextAttr::GetDefaultTextAttr();
    
    m_currentAttr = m_defaultAttr;

    wxSize sz = GetClientSize();
    m_textData.SetTargetWidth(sz.GetWidth());
#if defined(__WXOSX__)
    MyStyledTextEditCocoaAttach(this);
#endif
}

MyStyledTextEdit::~MyStyledTextEdit() {
#if defined(__WXGTK__)
    if (m_imContext) {
        if (m_gtkPreeditStartHandler)
            g_signal_handler_disconnect(m_imContext, m_gtkPreeditStartHandler);
        if (m_gtkPreeditChangedHandler)
            g_signal_handler_disconnect(m_imContext, m_gtkPreeditChangedHandler);
        if (m_gtkPreeditEndHandler)
            g_signal_handler_disconnect(m_imContext, m_gtkPreeditEndHandler);
        if (m_gtkCommitHandler)
            g_signal_handler_disconnect(m_imContext, m_gtkCommitHandler);
    }
#endif
#if defined(__WXOSX__)
    MyStyledTextEditCocoaDetach(this);
#endif
    if (m_timer.IsRunning()) {
        m_timer.Stop();
    }
    // C++ memory is cleaned up automatically here, replacing the custom Python Destructor
}

void MyStyledTextEdit::MakePositionVisible(size_t cpos, bool needsRefresh)
{
    // 指定位置の四角形（座標・サイズ）を取得
    auto rectOpt = m_textData.RectForPosition(cpos, m_drawCursorAtEOL);
    if (!rectOpt.has_value()) return; // 取得できなければ何もしない

    wxRect2DDouble crect = rectOpt.value();
    wxSize clientSize = this->GetClientRect().GetSize();

    // 画面左端のチェック
    if (crect.m_x + m_offset_x < 1.0) {
        m_offset_x = 1.0 - crect.m_x;
    }
    // 画面右端のチェック
    if (crect.m_x + m_offset_x > clientSize.GetWidth() / m_scale - 1.0) {
        m_offset_x = clientSize.GetWidth() / m_scale - 1.0 - crect.m_x;
    }
    // 画面上端のチェック
    if (crect.m_y + m_offset_y < 1.0) {
        m_offset_y = 1.0 - crect.m_y;
    }
    // 画面下端のチェック
    if (crect.m_y + crect.m_height + m_offset_y > clientSize.GetHeight() / m_scale - 1.0) {
        m_offset_y = clientSize.GetHeight() / m_scale - 1.0 - (crect.m_y + crect.m_height);
    }

    // 必要に応じて画面を再描画
    if (needsRefresh) {
        this->Refresh();
    }
}

// 1. OnPaint イベントハンドラ
void MyStyledTextEdit::OnPaint(wxPaintEvent& event)
{
    // C++では、描画イベント内で必ず wxPaintDC をローカル変数として生成します
    wxPaintDC dc(this);

    // GraphicsContext の生成
    std::unique_ptr<MyGraphicsContext> gc(MyGraphicsContext::Create(dc));
    if (gc != nullptr)
    {
        // クライアント領域を取得 (GetWidth() / GetHeight() を使用)
        wxRect clientRect = this->GetClientRect();

        double s = m_scale;
        gc->Scale(s, s);

        // スケールを考慮した MyRect2D を作成
        MyRect2D rect(
            static_cast<double>(clientRect.GetX()) / s,
            static_cast<double>(clientRect.GetY()) / s,
            static_cast<double>(clientRect.GetWidth()) / s,
            static_cast<double>(clientRect.GetHeight()) / s
        );

        // コンテキストに描画を実行
        this->DrawContentsOnGC(gc.get(), rect);
    }
    // スコープを抜ける際、gc と dc は自動的に安全に破棄されます（del は不要）
}

// 2. DrawContentsOnGC
void MyStyledTextEdit::DrawContentsOnGC(MyGraphicsContext* gc, const MyRect2D& rect)
{
    if (!gc) return;

    gc->PushState();

    // 描画矩形の原点 (MyRect2D のメンバ m_x, m_y にアクセス)
    double rx = rect.m_x + 1;
    double ry = rect.m_y + 1;

    size_t i1 = m_selection.first;
    size_t i2 = m_selection.second;
    std::optional<MyStyledText> compositionDisplay;
    MyStyledText* displayText = &m_textData;
    if (!m_compositionText.empty()) {
        compositionDisplay.emplace(m_textData);
        compositionDisplay->ReplaceTextData(i1, i2, m_compositionText, m_currentAttr);
        displayText = &*compositionDisplay;
    }

    // 編集中の場合は背景を白で塗りつぶし、黒い枠線を引く
    if (m_isEditing) {
        gc->SetPen(*wxBLACK_PEN);
        gc->SetBrush(*wxWHITE_BRUSH);
        gc->DrawRectangle(rx - 1, ry - 1, rect.m_width - 1, rect.m_height - 1);

        if (i1 < i2 && m_compositionText.empty()) {
            //  選択領域をシアン色のブラシで塗りつぶす
            gc->SetPen(*wxTRANSPARENT_PEN);
            gc->SetBrush(*wxCYAN_BRUSH);
            std::vector<MyRect2D> rects = m_textData.RectsForRange(i1, i2);
            for (auto rect : rects) {
                gc->DrawRectangle(rx + rect.m_x, ry + rect.m_y, rect.m_width, rect.m_height);
            }
        }
    }

    displayText->DrawInGC(gc, rx, ry);

    if (!m_compositionText.empty()) {
        const size_t compositionStart = i1;
        const size_t compositionEnd = compositionStart + m_compositionText.length();
        gc->SetPen(*wxBLACK_PEN);
        for (const auto& compositionRect : displayText->RectsForRange(compositionStart, compositionEnd)) {
            double underlineY = ry + compositionRect.m_y + compositionRect.m_height - 1.0;
            gc->StrokeLine(rx + compositionRect.m_x, underlineY,
                           rx + compositionRect.m_x + compositionRect.m_width, underlineY);
        }
    }

    // 縦棒カーソル（インサーションポイント）の描画
    // フォーカスを持っていない場合、またはタイマーカウントが偶数の時に点滅描画
    if (m_isEditing && ((!this->HasFocus()) || m_timerCount % 2 == 0))
    {
        // カーソル位置の矩形を取得
        size_t cpos = m_extendingPosition.has_value() ? m_extendingPosition.value() : i2;
        if (!m_compositionText.empty()) {
            cpos = i1 + std::min(m_compositionCursorPos, m_compositionText.length());
        }
        auto crectOpt = displayText->RectForPosition(cpos, m_drawCursorAtEOL);
        MyRect2D crect = crectOpt.has_value() ? crectOpt.value() : MyRect2D(0, 0, 0, 0);
        gc->SetPen(*wxBLACK_PEN);
        // StrokeLine は始点(x1, y1) から 終点(x2, y2) への一本の線を引く
        gc->StrokeLine(rx + crect.m_x, ry + crect.m_y + 1.0, rx + crect.m_x, ry + crect.m_y + crect.m_height - 2.0);
    }

    gc->PopState();
}

void MyStyledTextEdit::ProcessAfterEdit(size_t spos)
{
    // 2. 選択範囲の更新 (新しい位置へ移動)
    this->SetSelection(spos, spos, false, std::nullopt, false);
    
    // 3. 自動リサイズ処理
    if (m_autoResize) {
        wxSize maxSize = this->GetMaxClientSize();
        wxSize minSize = this->GetMinClientSize();
        
        auto [optWidth, optHeight] = m_textData.CalcOptimumSize(maxSize.GetWidth());
        double width = optWidth * m_scale;
        double height = optHeight * m_scale;
        
        if (maxSize.x > 0) width = std::min(width, static_cast<double>(maxSize.x));
        width = std::max(width, static_cast<double>(minSize.x));
        
        if (maxSize.y > 0) height = std::min(height, static_cast<double>(maxSize.y));
        height = std::max(height, static_cast<double>(minSize.y));
        
        this->SetClientSize(wxSize(
            static_cast<int>(std::ceil(width)), 
            static_cast<int>(std::ceil(height))
        ));
    }
    
    MakePositionVisible(spos, true);

    // 5. 標準のテキスト変更イベント (wxEVT_TEXT) を発火
    wxCommandEvent textEvent(wxEVT_TEXT, this->GetId());
    textEvent.SetEventObject(this);
    this->HandleWindowEvent(textEvent);
    
    // 6. カスタムの選択範囲変更イベント (最初期に定義したもの) を発火
    wxCommandEvent selEvent(wxEVT_SELECTIONCHANGED, this->GetId());
    selEvent.SetEventObject(this);
    this->HandleWindowEvent(selEvent);
}

MyStyledTextEdit::EditState MyStyledTextEdit::CaptureEditState() const
{
    return {m_textData.m_content, m_textData.m_attrlist, m_selection};
}

bool MyStyledTextEdit::HasSameData(const EditState& state) const
{
    if (m_textData.m_content != state.content ||
        m_textData.m_attrlist.size() != state.attrlist.size())
        return false;

    for (size_t i = 0; i < state.attrlist.size(); ++i) {
        const auto& current = m_textData.m_attrlist[i];
        const auto& previous = state.attrlist[i];
        if (current.start != previous.start ||
            current.attr.ToString() != previous.attr.ToString())
            return false;
    }
    return true;
}

void MyStyledTextEdit::CommitEdit(const EditState& before)
{
    if (m_suppressUndoRecording || HasSameData(before))
        return;
    m_undoHistory.push_back(before);
    m_redoHistory.clear();
}

void MyStyledTextEdit::RestoreEditState(const EditState& state)
{
    m_textData.m_content = state.content;
    m_textData.m_attrlist = state.attrlist;
    m_textData.ClearLineCache();
    ProcessAfterEdit(state.selection.first);
    SetSelection(state.selection.first, state.selection.second);
}

void MyStyledTextEdit::Replace(size_t s, size_t e, const std::wstring& text)
{
    const EditState before = CaptureEditState();
    // データモデル側にテキスト置換処理を委譲
    size_t spos = m_textData.ReplaceTextData(s, e, text, m_currentAttr);
    CommitEdit(before);
    // GUI側の後処理
    ProcessAfterEdit(spos);
}

void MyStyledTextEdit::InsertStyledText(size_t s, const MyStyledText &srcText)
{
    const EditState before = CaptureEditState();
    // データモデル側にテキスト置換処理を委譲
    m_textData.InsertStyledTextData(s, srcText);
    CommitEdit(before);
    // GUI側の後処理
    ProcessAfterEdit(s);
}


void MyStyledTextEdit::SetSelection(size_t s, size_t e, 
                                   bool drawCursorAtEOL, 
                                   std::optional<size_t> extendingPosition, 
                                   bool sendSelectionChangedEvent)
{
    // 1. 選択範囲の保持 (m_selection は std::pair<size_t, size_t>)
    m_selection = { s, e };

    size_t content_len = m_textData.m_content.length();

    // 2. 行末にカーソルを描画するかどうかの判定
    if (s == e && s == content_len && (s == 0 || m_textData.m_content[s - 1] != L'\n')) {
        m_drawCursorAtEOL = true;
    } else {
        m_drawCursorAtEOL = drawCursorAtEOL;
    }

    // 3. 各種状態変数のリセットと更新
    m_lastHorizontalCoord = std::nullopt; // Pythonの None 相当
    m_extendingPosition = extendingPosition;

    // 4. 【View/Modelのリファクタリングの核心】
    // ターゲットとなるテキスト位置を決定 (extendingPosition があればそれを、なければ e を採用)
    size_t targetPos = extendingPosition.value_or(e);

    // データモデル (m_textData) から、該当位置の属性インデックスを問い合わせる
    int idx = m_textData.AttrIndexForPos(targetPos);

    if (idx >= 0 && idx < static_cast<int>(m_textData.m_attrlist.size())) {
        // 該当位置に属性が存在すれば、それを現在の入力属性（m_currentAttr）に設定
        m_currentAttr = m_textData.m_attrlist[idx].attr;
    } else {
        // 存在しなければ、GUI側が持つデフォルト属性（m_defaultAttr）にフォールバック
        m_currentAttr = m_defaultAttr;
    }

    // 5. 画面の再描画を要求
    this->Refresh();
#if defined(__WXMSW__)
    UpdateImePosition();
#elif defined(__WXGTK__)
    UpdateGtkImePosition();
#endif

    // 6. 選択変更イベントの通知
    if (sendSelectionChangedEvent) {
        wxCommandEvent selEvent(wxEVT_SELECTIONCHANGED, this->GetId());
        selEvent.SetEventObject(this);
        this->HandleWindowEvent(selEvent);
    }
}

void MyStyledTextEdit::OnChar(wxKeyEvent& event)
{
    int c = event.GetKeyCode();
    auto [s, e] = this->GetSelection();
    size_t content_len = m_textData.m_content.length();

    // 1. Enterキーの処理
    if (c == WXK_RETURN) {
        if (event.ShiftDown()) {
            // Shift + Enter で改行を挿入
            this->WriteText(L"\n");
        } else {
            // Enter のみで編集を終了し、wxEVT_TEXT_ENTER イベントを発火
            this->EndEditing();
            wxCommandEvent enterEvent(wxEVT_TEXT_ENTER, this->GetId());
            enterEvent.SetEventObject(this);
            this->HandleWindowEvent(enterEvent);
            return;
        }
    }
    // 2. Backspace / Delete キーの処理
    else if (c == WXK_BACK || c == WXK_DELETE) {
        if (s == e) {
            if (c == WXK_BACK && s > 0) {
                s--;
            } else if (c == WXK_DELETE && e < content_len) {
                e++;
            }
        }
        if (s < e) {
            this->Remove(s, e);
        }
    }
    // 3. 左右矢印キーの処理（カーソル移動・Shift選択）
    else if (c == WXK_RIGHT || c == WXK_LEFT ||
        c == WXK_NUMPAD_RIGHT || c == WXK_NUMPAD_LEFT) {
        if (event.ShiftDown()) {
            size_t pos = 0, pos2 = 0;
            if (c == WXK_RIGHT || c == WXK_NUMPAD_RIGHT) {
                pos = e; pos2 = s;
            } else {
                pos = s; pos2 = e;
            }

            if (m_extendingPosition.has_value() && m_extendingPosition.value() != pos) {
                std::swap(pos, pos2);
            }

            if (c == WXK_RIGHT || c == WXK_NUMPAD_RIGHT) {
                pos++;
                if (pos > content_len) pos = content_len;
            } else {
                if (pos > 0) pos--;
            }
            this->SetSelection(std::min(pos, pos2), std::max(pos, pos2), false, pos);
        } else {
            std::optional<size_t> pos = std::nullopt;
            if (c == WXK_RIGHT) {
                if (s < e) {
                    pos = e;
                } else if (e < content_len) {
                    pos = e + 1;
                }
            } else {
                if (s < e) {
                    pos = s;
                } else if (s > 0) {
                    pos = s - 1;
                }
            }
            if (pos.has_value()) {
                SetInsertionPoint(pos.value());
                MakePositionVisible(pos.value(), true);
            }
        }
    }
    // 4. 上下矢印キーの処理（論理/物理行を跨ぐ移動）
    else if (c == WXK_UP || c == WXK_DOWN
        || c == WXK_NUMPAD_UP || c == WXK_NUMPAD_DOWN) {
        std::optional<double> lastHorizontalCoord = m_lastHorizontalCoord;
        auto [selStart, selEnd] = this->GetSelection();
        
        size_t pos = 0;
        std::optional<size_t> pos2 = std::nullopt;

        if (c == WXK_UP || c == WXK_NUMPAD_UP) {
            pos = selStart; pos2 = selEnd;
        } else {
            pos = selEnd; pos2 = selStart;
        }

        if (m_extendingPosition.has_value() && m_extendingPosition.value() != pos) {
            if (pos2.has_value()) {
                std::swap(pos, pos2.value());
            }
        }

        if (!event.ShiftDown()) {
            pos2 = std::nullopt;
        }

        auto rectOpt = m_textData.RectForPosition(pos, m_drawCursorAtEOL);
        if (rectOpt.has_value()) {
            MyRect2D rect = rectOpt.value();
            double x = 0.0;
            if (lastHorizontalCoord.has_value()) {
                x = lastHorizontalCoord.value();
            } else {
                x = rect.m_x;
                lastHorizontalCoord = x;
            }

            double y = (c == WXK_UP || c == WXK_NUMPAD_UP) ? (rect.m_y - 2.0) : (rect.m_y + rect.m_height + 2.0);

            // 座標から対応する文字位置を割り出す
            auto [pos1Opt, flag] = m_textData.PositionForCoord(x, y);

            if (!pos1Opt.has_value() && event.ShiftDown()) {
                pos1Opt = (c == WXK_UP || c == WXK_NUMPAD_UP) ? 0 : content_len;
            }

            if (pos1Opt.has_value()) {
                size_t pos1 = pos1Opt.value();
                if (pos2.has_value()) {
                    this->SetSelection(std::min(pos1, pos2.value()), std::max(pos1, pos2.value()), flag, pos1);
                    MakePositionVisible(pos1, true);
                } else {
                    this->SetSelection(pos1, pos1, flag);
                    MakePositionVisible(pos1, true);
                }
                m_lastHorizontalCoord = lastHorizontalCoord;
            }
        }
    }
    // 5. 通常の文字入力の処理
    else {
        // Unicode入力を正しく受け取る
        wxString chStr = event.GetUnicodeKey();
        if (chStr != static_cast<wxChar>(WXK_NONE)) {
            // 制御文字（32未満）を除外し、通常の文字のみ書き込み
            if (chStr[0] >= 32) {
                this->WriteText(chStr.ToStdWstring());
                //  Automatic size adjust (only line height is handled for now)
                auto [optWidth, optHeight] = m_textData.CalcOptimumSize();
                wxSize sz = GetClientSize();
                if (sz.GetHeight() / m_scale < optHeight) {
                    SetClientSize(wxSize(sz.GetWidth(), std::ceil(optHeight * m_scale)));
                }
            }
        }
    }

    // 6. 共通の後処理（タイマー再起動とリフレッシュ）
    this->RestartTimer();
    this->Refresh();
}

#if defined(__WXMSW__)
void MyStyledTextEdit::OnKeyDown(wxKeyEvent& event)
{
    const int keyCode = event.GetKeyCode();
    if (keyCode == WXK_UP || keyCode == WXK_DOWN ||
        keyCode == WXK_LEFT || keyCode == WXK_RIGHT ||
        keyCode == WXK_NUMPAD_LEFT || keyCode == WXK_NUMPAD_RIGHT ||
        keyCode == WXK_NUMPAD_UP || keyCode == WXK_NUMPAD_DOWN) {
        OnChar(event);
        return;
    }

    event.Skip();
}
#endif

void MyStyledTextEdit::Undo()
{
    if (m_undoHistory.empty())
        return;

    m_redoHistory.push_back(CaptureEditState());
    EditState state = std::move(m_undoHistory.back());
    m_undoHistory.pop_back();
    RestoreEditState(state);
}

void MyStyledTextEdit::Redo()
{
    if (m_redoHistory.empty())
        return;

    m_undoHistory.push_back(CaptureEditState());
    EditState state = std::move(m_redoHistory.back());
    m_redoHistory.pop_back();
    RestoreEditState(state);
}

// 1. メインのマウスイベントハンドラ
void MyStyledTextEdit::OnMouseEvents(wxMouseEvent& event)
{
    if (event.LeftDown())
    {
        // 2重キャプチャによるクラッシュを防ぐ安全弁
        if (!this->HasCapture()) {
            this->CaptureMouse();
        }
        this->DoMouseDown(event);
    }
    else if (event.Dragging())
    {
        this->DoMouseDragging(event);
    }
    else if (event.LeftUp())
    {
        if (this->HasCapture()) {
            this->ReleaseMouse();
        }
        this->DoMouseUp(event);
    }
    else
    {
        // 処理しない他のマウスイベント（マウス移動や右クリックなど）は親クラスに委譲
        event.Skip();
    }
}

// 2. マウスボタンが押された時の処理
void MyStyledTextEdit::DoMouseDown(wxMouseEvent& event)
{
    wxPoint pt = event.GetPosition();
    
    // スケールとオフセットを考慮した座標に変換
    double x = pt.x / m_scale - m_offset_x;
    double y = pt.y / m_scale - m_offset_y;

    // 座標から文字位置を取得
    auto [posOpt, flag] = m_textData.PositionForCoord(x, y);
    
    if (posOpt.has_value())
    {
        size_t pos = posOpt.value();

        if (event.ShiftDown())
        {
            auto [s, e] = this->GetSelection();
            size_t pos1 = 0;

            // m_extendingPosition が有効かつ s と一致するかどうか
            if (m_extendingPosition.has_value() && s == m_extendingPosition.value()) {
                pos1 = e;
            } else {
                pos1 = s;
            }

            this->SetSelection(std::min(pos, pos1), std::max(pos, pos1), flag);
            m_mouseDownPos = pos1;
            m_extendingPosition = pos;
        }
        else
        {
            m_mouseDownPos = pos;
            this->SetSelection(pos, pos, flag);
        }
        this->Refresh();
    }
}

// 3. マウスドラッグ中の処理（範囲選択の拡張）
void MyStyledTextEdit::DoMouseDragging(wxMouseEvent& event)
{
    // マウスが押された状態（m_mouseDownPos が有効）である場合のみ処理
    if (m_mouseDownPos.has_value())
    {
        wxPoint pt = event.GetPosition();
        double x = pt.x / m_scale - m_offset_x;
        double y = pt.y / m_scale - m_offset_y;

        auto [posOpt, flagVal] = m_textData.PositionForCoord(x, y);
        size_t pos = 0;
        bool flag = flagVal;

        if (!posOpt.has_value())
        {
            // 座標から文字が見つからない（画面外にはみ出している）場合のクリップ処理
            if (y <= 1.0) {
                pos = 0;
                flag = false;
            } else {
                pos = m_textData.m_content.length();
                flag = true;
            }
        }
        else
        {
            pos = posOpt.value();
        }

        size_t pos1 = m_mouseDownPos.value();
        this->SetSelection(std::min(pos, pos1), std::max(pos, pos1), flag);
        m_extendingPosition = pos;
        this->Refresh();
    }
}

// 4. マウスボタンが離された時の処理
void MyStyledTextEdit::DoMouseUp(wxMouseEvent& event)
{
    // 必要に応じて将来ロジックを追加（現状は空の実装）
}

void MyStyledTextEdit::SetInsertionPoint(size_t pos)
{
    size_t content_len = m_textData.m_content.length();

    // pos が 0 から文字列全体の長さ（末尾）に収まっているかチェック
    // ※ pos は size_t（符号なし）なので、自動的に 0 以上になります
    if (pos <= content_len)
    {
        // 選択範囲の開始と終了を同じ位置（pos, pos）にすることで、選択のないカーソル状態にする
        this->SetSelection(pos, pos);
    }
    
    this->Refresh();
}

size_t MyStyledTextEdit::GetInsertionPoint() const
{
    // 選択範囲を拡張中（ドラッグ中やShift+矢印キー移動中）であれば、その移動中の位置を返す
    if (m_extendingPosition.has_value())
    {
        return m_extendingPosition.value();
    }

    return m_selection.second;
}

void MyStyledTextEdit::SetCompositionText(const std::wstring& text, size_t cursorPos)
{
    m_compositionText = text;
    m_compositionCursorPos = std::min(cursorPos, m_compositionText.length());
#if defined(__WXGTK__)
    UpdateGtkImePosition();
#endif
    Refresh();
}

wxRect MyStyledTextEdit::GetCompositionCaretRect()
{
    const size_t compositionStart = m_selection.first;
    const bool composing = !m_compositionText.empty();
    MyStyledText composedText;
    MyStyledText* displayText = &m_textData;
    if (composing) {
        composedText = m_textData;
        composedText.ReplaceTextData(m_selection.first, m_selection.second,
                                     m_compositionText, m_currentAttr);
        displayText = &composedText;
    }
    const size_t caretPos = composing
        ? compositionStart + std::min(m_compositionCursorPos, m_compositionText.length())
        : m_selection.second;

    auto rect = displayText->RectForPosition(caretPos, m_drawCursorAtEOL);
    if (!rect)
        return wxRect();

    return wxRect(
        static_cast<int>(std::lround((1.0 + rect->m_x) * m_scale)),
        static_cast<int>(std::lround((1.0 + rect->m_y) * m_scale)),
        1,
        static_cast<int>(std::lround(rect->m_height * m_scale)));
}

#if defined(__WXGTK__)
void MyStyledTextEdit::GTKHandleRealized()
{
    wxWindow::GTKHandleRealized();
    EnsureGtkImePreedit();
}

void MyStyledTextEdit::EnsureGtkImePreedit()
{
    if (!m_imContext)
        return;

    // wxGTK initializes generic windows with use-preedit disabled. Install
    // client-side callbacks before enabling it, so they are ready even when
    // the IM context starts a preedit immediately after key filtering begins.
    if (!m_gtkPreeditStartHandler) {
        m_gtkPreeditStartHandler = g_signal_connect(
            m_imContext, "preedit-start", G_CALLBACK(OnGtkImePreeditStart), this);
        m_gtkPreeditChangedHandler = g_signal_connect(
            m_imContext, "preedit-changed", G_CALLBACK(OnGtkImePreeditChanged), this);
        m_gtkPreeditEndHandler = g_signal_connect(
            m_imContext, "preedit-end", G_CALLBACK(OnGtkImePreeditEnd), this);
        m_gtkCommitHandler = g_signal_connect(
            m_imContext, "commit", G_CALLBACK(OnGtkImeCommit), this);
    }
    if (!m_gtkUsePreeditEnabled) {
        gtk_im_context_set_use_preedit(m_imContext, true);
        m_gtkUsePreeditEnabled = true;
    }
}

int MyStyledTextEdit::GTKIMFilterKeypress(GdkEventKey* event) const
{
    auto* self = const_cast<MyStyledTextEdit*>(this);
    self->EnsureGtkImePreedit();
    self->UpdateGtkImePosition();
    const int filtered = wxWindow::GTKIMFilterKeypress(event);
    // Some GTK input-method backends update the preedit string without
    // emitting preedit-changed synchronously. Read it after filtering too, so
    // the in-progress text is painted before the next key event.
    self->UpdateGtkImePreedit();
    return filtered;
}

void MyStyledTextEdit::UpdateGtkImePreedit()
{
    if (m_imContext)
        UpdateGtkImePreeditFromContext(m_imContext, this);
}

void MyStyledTextEdit::UpdateGtkImePosition()
{
    if (!m_imContext)
        return;

    const wxRect caret = GetCompositionCaretRect();
    if (caret.IsEmpty())
        return;

    // GTK expects client-window pixel coordinates. Place the IM anchor at the
    // composition caret and extend its rectangle below the underlined text.
    const int x = caret.x;
    const int y = caret.y + caret.height;
    GdkRectangle cursorLocation{x, y, std::max(caret.width, 1), 1};
    gtk_im_context_set_cursor_location(m_imContext, &cursorLocation);
}
#endif

// 1. タイマーをリセットして500ミリ秒間隔で再始動
void MyStyledTextEdit::RestartTimer()
{
    // タイマーが作動中であれば一旦停止
    if (m_timer.IsRunning()) {
        m_timer.Stop();
    }
    
    // カウントをリセット
    m_timerCount = 0;
    
    // 500ミリ秒（0.5秒）間隔で定期的に OnTimer イベントを発火させる
    m_timer.Start(500);
}

// 2. タイマーイベントハンドラ
void MyStyledTextEdit::OnTimer(wxTimerEvent& event)
{
    // カウントを進める
    m_timerCount++;
    
    // 画面を再描画（これにより OnPaint が呼ばれ、カーソルが点滅します）
    this->Refresh();
}

void MyStyledTextEdit::WriteText(const std::wstring& text)
{
    size_t content_len = m_textData.m_content.length();
    size_t s = m_selection.first;
    size_t e = m_selection.second;

    // 先ほど実装した GUI 側の Replace メソッドを呼び出す
    // （内部でデータモデルの置換、キャッシュクリア、イベント発火がすべて行われます）
    this->Replace(s, e, text);

    // 挿入したテキストの末尾にカーソルを移動させる
    size_t pos = s + text.length();
    this->SetSelection(pos, pos);

    this->Refresh();
}

void MyStyledTextEdit::StartEditing()
{
    m_isEditing = true;
    
    // wxWindow のメンバ関数。キーボードフォーカスをこのエディタウィンドウに合わせる
    this->SetFocus();
    
    m_timerCount = 0;
    
    // 500ミリ秒間隔で OnTimer を作動させる
    m_timer.Start(500);
    
    this->Refresh();
}

void MyStyledTextEdit::EndEditing()
{
    m_isEditing = false;
    
    // タイマーを安全に停止
    if (m_timer.IsRunning()) {
        m_timer.Stop();
    }
    
    this->Refresh();
}

// OnResize イベントハンドラ
void MyStyledTextEdit::OnResize(wxSizeEvent& event)
{
    wxSize sz = GetClientSize();
    m_textData.SetTargetWidth(sz.GetWidth());

    // wxWidgetsの作法：サイズ変更イベントが他のレイアウトシステム（Sizerなど）にも
    // 正しく伝播するように、event.Skip() を呼び出すのが安全です
    event.Skip();
}

// SetCurrentStyle
void MyStyledTextEdit::SetCurrentStyle(std::optional<MyTextAttr> style)
{
    if (!style.has_value())
    {
        // 引数が None（std::nullopt）の場合はデフォルトスタイルに戻す
        m_currentAttr = m_defaultAttr;
    }
    else
    {
        // 指定されたスタイルを設定（MyTextAttr のコピーコンストラクタが働きます）
        m_currentAttr = style.value();
    }
}

// GetCurrentStyle
MyTextAttr MyStyledTextEdit::GetCurrentStyle() const
{
    // 現在のスタイルのコピーを返す
    return m_currentAttr;
}

// SetDefaultStyle
void MyStyledTextEdit::SetDefaultStyle(const MyTextAttr& style)
{
    // 現在の入力属性が、まだデフォルト属性と同じままであれば、
    // 新しいデフォルトスタイルに合わせて現在の入力属性も自動追従させる
    if (m_currentAttr.IsEqual(m_defaultAttr))
    {
        m_currentAttr = style;
    }
    
    m_defaultAttr = style;
}

// GetDefaultStyle
MyTextAttr MyStyledTextEdit::GetDefaultStyle() const
{
    // デフォルトスタイルのコピーを返す
    return m_defaultAttr;
}

void MyStyledTextEdit::ApplyAttrForRange(size_t s, size_t e,
    const MyTextAttr& attr, const MyTextAttr *compare)
{
    const EditState before = CaptureEditState();
    // 1. 内部のデータモデル（m_textData）にスタイルの適用処理を委譲
    m_textData.ApplyAttrForRange(s, e, attr, compare);
    CommitEdit(before);

    // 3. 画面の再描画を要求 (OnPaint が走り、新しいスタイルで文字が描画されます)
    this->Refresh();
}

// SetScale
void MyStyledTextEdit::SetScale(double scale)
{
    m_scale = scale;
    this->Refresh();
}

// SelectAll
void MyStyledTextEdit::SelectAll()
{
    // 0 からテキスト全体の長さまでを選択
    this->SetSelection(0, m_textData.m_content.length());
    this->Refresh();
}

// SelectNone
void MyStyledTextEdit::SelectNone()
{
    size_t content_len = m_textData.m_content.length();
    // 選択範囲の開始と終了を同じ末尾位置に設定して選択を解除
    this->SetSelection(content_len, content_len);
    this->Refresh();
}

// GetValue
std::wstring MyStyledTextEdit::GetValue() const
{
    // データモデルが持つ wstring をそのまま返す (Pythonの "".join(self.content) 相当)
    return m_textData.m_content;
}

// SetValue
void MyStyledTextEdit::SetValue(const std::wstring& str)
{
    // 0 から現在の全範囲を新しい文字列で置換
    this->Replace(0, m_textData.m_content.length(), str);
    // カーソルを新しいテキストの末尾に移動
    this->SetInsertionPoint(str.length());
    this->Refresh();
}

// GetRange
std::wstring MyStyledTextEdit::GetRange(size_t s, size_t e) const
{
    size_t content_len = m_textData.m_content.length();
    if (s >= content_len) return L"";

    // 終了位置が全体の長さを超えないようにクリップ
    size_t actual_e = std::min(e, content_len);
    if (actual_e <= s) return L"";

    // std::wstring::substr(開始位置, 切り出す文字数)
    return m_textData.m_content.substr(s, actual_e - s);
}

// InsertText
void MyStyledTextEdit::InsertText(size_t pos, const std::wstring& text)
{
    // 開始と終了を同じ pos にして置換することで「挿入」にする
    this->Replace(pos, pos, text);
}

// Remove
void MyStyledTextEdit::Remove(size_t s, size_t e)
{
    // 指定範囲を空文字で置換することで「削除」にする
    this->Replace(s, e, L"");
}

// Clear
void MyStyledTextEdit::Clear()
{
    // 全範囲を空文字にして、カーソルを先頭（0）に戻す
    this->Replace(0, m_textData.m_content.length(), L"");
    this->SetInsertionPoint(0);
    this->Refresh();
}

void MyStyledTextEdit::Copy()
{
    auto [s, e] = this->GetSelection();
    if (s == e) return; // 選択範囲がなければ何もしない

    if (wxTheClipboard->Open()) {
        wxDataFormat customFormat(MyStyledTextEdit::ClipboardID);
        
        // 【リクエストの反映】選択範囲 (s から e) だけを指定してJSONを生成
        std::string jsonData = m_textData.ToJsonString(s, e);
        wxCustomDataObject* customObject = new wxCustomDataObject(customFormat);
        customObject->SetData(jsonData.length(), jsonData.c_str());
        
        // プレーンテキスト側も選択範囲のテキストのみを抽出
        std::wstring plainSubText = m_textData.m_content.substr(s, e - s);
        wxTextDataObject* textObject = new wxTextDataObject(wxString(plainSubText));
        
        wxDataObjectComposite* composite = new wxDataObjectComposite();
        composite->Add(customObject, true);
        composite->Add(textObject, false);
        
        wxTheClipboard->SetData(composite);
        wxTheClipboard->Close();
    }
}

bool MyStyledTextEdit::IsPastable()
{
    bool isPastable = false;
    if (wxTheClipboard->Open()) {
        wxDataFormat customFormat(MyStyledTextEdit::ClipboardID);
        if (wxTheClipboard->IsSupported(customFormat))
            isPastable = true;
        else if (wxTheClipboard->IsSupported(wxDF_UNICODETEXT))
            isPastable = true;
        wxTheClipboard->Close();
    }
    return isPastable;
}

void MyStyledTextEdit::Paste()
{
    const EditState before = CaptureEditState();

    // 1. 現在の選択範囲 (s から e) を取得
    auto [s, e] = this->GetSelection();
    
    // 選択範囲がある場合は、貼り付け前にその部分をあらかじめ削除しておく
    if (s < e) {
        m_suppressUndoRecording = true;
        this->Remove(s, e);
        m_suppressUndoRecording = false;
        // 削除されたため、カーソル位置（挿入位置）は s に収束する
        e = s;
    }

    bool pasted = false;
    size_t inserted_len = 0;

    // 2. クリップボードを開いてデータをチェック
    if (wxTheClipboard->Open()) {
        wxDataFormat customFormat(MyStyledTextEdit::ClipboardID);

        // アプローチA: 自作のスタイル付きフォーマットがクリップボードにあるか確認
        if (wxTheClipboard->IsSupported(customFormat)) {
            wxCustomDataObject customObject(customFormat);
            if (wxTheClipboard->GetData(customObject)) {
                // クリップボードから生データを文字列（JSON）として取り出す
                std::string jsonStr(
                    static_cast<const char*>(customObject.GetData()), 
                    customObject.GetSize()
                );

                // 一時的なデータモデルに JSON からデシリアライズ（復元）
                MyStyledText tempModel;
                if (tempModel.FromJsonString(jsonStr)) {
                    // 本物のデータモデルの挿入関数を呼び出す
                    inserted_len = m_textData.InsertStyledTextData(s, tempModel);
                    pasted = true;
                }
            }
        }
        
        // アプローチB: スタイル付きフォーマットがない場合、通常のプレーンテキストとして受け取る
        if (!pasted && wxTheClipboard->IsSupported(wxDF_UNICODETEXT)) {
            wxTextDataObject textObject;
            if (wxTheClipboard->GetData(textObject)) {
                std::wstring plainText = textObject.GetText().ToStdWstring();
                
                // スタイル情報のないプレーンなデータモデルを作って挿入
                MyStyledText tempModel;
                tempModel.m_content = plainText;
                // 現在の入力スタイル（m_currentAttr）をその範囲に適用
                tempModel.m_attrlist.push_back(AttrEntry{ m_currentAttr, 0 });

                inserted_len = m_textData.InsertStyledTextData(s, tempModel);
                pasted = true;
            }
        }

        wxTheClipboard->Close();
    }

    CommitEdit(before);

    // 3. 貼り付けが成功した場合の後処理
    if (pasted) {
        // カーソルを、貼り付けたテキストの直後に移動させる
        size_t newCursorPos = s + inserted_len;
        this->SetSelection(newCursorPos, newCursorPos);

        // 再描画要求
        this->Refresh();

        // 外部にテキスト変更と選択変更を通知
        wxCommandEvent textEvent(wxEVT_TEXT, this->GetId());
        textEvent.SetEventObject(this);
        this->HandleWindowEvent(textEvent);

        wxCommandEvent selEvent(wxEVT_SELECTIONCHANGED, this->GetId());
        selEvent.SetEventObject(this);
        this->HandleWindowEvent(selEvent);
    }
}
