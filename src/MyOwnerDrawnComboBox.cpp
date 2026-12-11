#include "MyOwnerDrawnComboBox.h"

#include <wx/dc.h>
#include <wx/dcmemory.h>
#include <wx/dcgraph.h>
#include <wx/graphics.h>
#include <wx/dcclient.h>
#include <algorithm>
#include <memory>

namespace
{
const wxString& SeparatorItemValue()
{
    static const wxString value = wxT("\x1fseparator");
    return value;
}
}

MyOwnerDrawnComboBox::MyOwnerDrawnComboBox(wxWindow* parent, wxWindowID id,
    const wxPoint& pos, const wxSize& size,
    const wxArrayString& choices, long style)
    : wxOwnerDrawnComboBox(parent, id, wxEmptyString, pos, size, choices,
        style | wxCB_READONLY | wxBORDER_NONE)
{
    m_controlHeight = std::max(1, size.GetHeight());
    int h = size.GetHeight();
    int w = 16;  //  FromDIP(16) does not seem to work (I don't know why...)
    SetButtonPosition(w, h, wxRIGHT, FromDIP(2));
    wxImage transparentImage(w, h);
    transparentImage.InitAlpha();
    memset(transparentImage.GetAlpha(), 0, w * h);
    wxBitmap emptyBmp(transparentImage, 32);
    wxMemoryDC memDC(emptyBmp);
    wxGCDC gcDC(memDC);
    int z = 4;
    gcDC.SetPen(*wxBLACK_PEN);
    gcDC.DrawLine(w / 2 - z, h / 2, w / 2, h / 2 + z);
    gcDC.DrawLine(w / 2 + z, h / 2, w / 2, h / 2 + z);
    memDC.SelectObject(wxNullBitmap);
    SetButtonBitmaps(emptyBmp, true); // true = blank button background
}

int MyOwnerDrawnComboBox::AppendSeparator()
{
    return Append(SeparatorItemValue());
}

bool MyOwnerDrawnComboBox::IsSeparator(int item) const
{
    return item >= 0 && static_cast<unsigned int>(item) < GetCount() &&
        GetString(static_cast<unsigned int>(item)) == SeparatorItemValue();
}

void MyOwnerDrawnComboBox::RestoreLastValidSelection()
{
    Select(m_lastValidSelection);
}

void MyOwnerDrawnComboBox::SetItemItalic(int item, bool italic)
{
    if (item < 0 || static_cast<unsigned int>(item) >= GetCount())
        return;

    m_italicItems.resize(GetCount(), false);
    m_italicItems[item] = italic;
    Refresh();
}

void MyOwnerDrawnComboBox::SetMarkedItems(const std::vector<int>& items)
{
    m_itemMarks.assign(GetCount(), ItemMark::None);

    std::vector<int> validItems;
    for (int item : items) {
        if (item >= 0 && static_cast<unsigned int>(item) < GetCount() &&
            !IsSeparator(item) &&
            std::find(validItems.begin(), validItems.end(), item) == validItems.end()) {
            validItems.push_back(item);
        }
    }

    const auto mark = validItems.size() == 1 ? ItemMark::Checked : ItemMark::Multiple;
    for (int item : validItems)
        m_itemMarks[item] = mark;

    Refresh();
}

void MyOwnerDrawnComboBox::SetItemBitmap(int item, const wxBitmap& bitmap)
{
    if (item < 0)
        return;
    if (static_cast<size_t>(item) >= m_itemBitmaps.size())
        m_itemBitmaps.resize(GetCount());
    m_itemBitmaps[item] = bitmap;
    Refresh();
}

void MyOwnerDrawnComboBox::Clear()
{
    wxOwnerDrawnComboBox::Clear();
    m_italicItems.clear();
    m_itemMarks.clear();
    m_itemBitmaps.clear();
    m_lastValidSelection = wxNOT_FOUND;
}

void MyOwnerDrawnComboBox::Select(int item)
{
    if (IsSeparator(item))
        item = wxNOT_FOUND;
    wxOwnerDrawnComboBox::Select(item);
    m_lastValidSelection = item;
}

void MyOwnerDrawnComboBox::SetSelection(int item)
{
    Select(item);
}

void MyOwnerDrawnComboBox::OnDrawBackground(wxDC &dc, const wxRect &rect, int item, int flags) const
{
    if (flags & wxODCB_PAINTING_CONTROL) {
        wxRect r = rect;
        //r.width -= 2;
        bool dimmed = !IsEnabled() && !HasFocus() && !IsPopupShown();
        dc.SetPen(wxPen(dimmed ? wxColour(200, 200, 200) : wxColour(100, 100, 100)));
        dc.DrawRoundedRectangle(r, 2);
    } else {
        wxOwnerDrawnComboBox::OnDrawBackground(dc, rect, item, flags);
    }
}

void MyOwnerDrawnComboBox::OnDrawItem(wxDC &dc, const wxRect &rect,
                                      int item, int flags) const
{
    OnDrawBackground(dc, rect, item, flags);
    if (item < 0 || static_cast<unsigned int>(item) >= GetCount())
        return;

    if (IsSeparator(item)) {
        const wxPen originalPen = dc.GetPen();
        dc.SetPen(wxPen(wxColour(128, 128, 128), std::max(1, FromDIP(1))));
        const int inset = FromDIP(4);
        const int centerY = rect.GetY() + rect.GetHeight() / 2;
        dc.DrawLine(rect.GetX() + inset, centerY,
            rect.GetRight() - inset, centerY);
        dc.SetPen(originalPen);
        return;
    }

    const wxFont originalFont = dc.GetFont();
    if (static_cast<size_t>(item) < m_italicItems.size() && m_italicItems[item]) {
        wxFont font = originalFont;
        font.SetStyle(wxFONTSTYLE_ITALIC);
        dc.SetFont(font);
    }

    bool isControl = ((flags & wxODCB_PAINTING_CONTROL) != 0);
    const int markWidth = (isControl ? FromDIP(4) : FromDIP(22));
    const int centerY = rect.GetY() + rect.GetHeight() / 2;
    if (static_cast<size_t>(item) < m_itemMarks.size()) {
        const auto mark = m_itemMarks[item];
        if (mark != ItemMark::None && !isControl) {
            const wxPen originalPen = dc.GetPen();
            dc.SetPen(wxPen(dc.GetTextForeground(), FromDIP(1)));
            if (mark == ItemMark::Checked) {
                dc.DrawLine(rect.GetX() + FromDIP(5), centerY,
                    rect.GetX() + FromDIP(9), centerY + FromDIP(4));
                dc.DrawLine(rect.GetX() + FromDIP(9), centerY + FromDIP(4),
                    rect.GetX() + FromDIP(16), centerY - FromDIP(4));
            } else {
                dc.DrawLine(rect.GetX() + FromDIP(5), centerY,
                    rect.GetX() + FromDIP(16), centerY);
            }
            dc.SetPen(originalPen);
        }
    }

    int textWidth = 0;
    int textHeight = 0;
    const wxString text = GetString(static_cast<unsigned int>(item));
    dc.GetTextExtent(text, &textWidth, &textHeight);
    if (static_cast<size_t>(item) < m_itemBitmaps.size() &&
        m_itemBitmaps[item].IsOk()) {
        std::unique_ptr<wxGraphicsContext> gc;
        if (auto* windowDC = dynamic_cast<wxWindowDC*>(&dc)) {
            gc.reset(wxGraphicsContext::Create(*windowDC));
        } else if (auto* memoryDC = dynamic_cast<wxMemoryDC*>(&dc)) {
            // Needed because wxAutoBufferedPaintDC inherits from wxMemoryDC on non-double-buffered platforms (e.g., GTK)
            gc.reset(wxGraphicsContext::Create(*memoryDC));
        }
        if (gc) {
            gc->SetInterpolationQuality(wxINTERPOLATION_BEST);
            const wxBitmap& bitmap = m_itemBitmaps[item];
            const int bitmapY = rect.GetY() + std::max(0,
                (rect.GetHeight() - FromDIP(bitmap.GetHeight())) / 2);
            const wxSize scaledSize = FromDIP(bitmap.GetSize());
            gc->DrawBitmap(bitmap, rect.GetX() + markWidth, bitmapY,
                scaledSize.x, scaledSize.y);
        }
    } else {
        const int textY = rect.GetY() + std::max(0,
            (rect.GetHeight() - textHeight) / 2);
        dc.DrawText(text, rect.GetX() + markWidth, textY);
    }
    dc.SetFont(originalFont);
}

wxCoord MyOwnerDrawnComboBox::OnMeasureItem(size_t item) const
{
    if (IsSeparator(static_cast<int>(item)))
        return std::max<wxCoord>(1, m_controlHeight / 2);
    if (item < m_itemBitmaps.size() && m_itemBitmaps[item].IsOk())
        return std::max<wxCoord>(m_controlHeight,
            FromDIP(m_itemBitmaps[item].GetHeight() + 4));
    return std::max<wxCoord>(m_controlHeight,
        GetCharHeight() + FromDIP(4));
}

wxCoord MyOwnerDrawnComboBox::OnMeasureItemWidth(size_t item) const
{
    if (IsSeparator(static_cast<int>(item)))
        return FromDIP(22);
    if (item < m_itemBitmaps.size() && m_itemBitmaps[item].IsOk())
        return m_itemBitmaps[item].GetWidth() + FromDIP(22);
    const wxCoord textWidth = wxOwnerDrawnComboBox::OnMeasureItemWidth(item);
    return textWidth < 0 ? textWidth : textWidth + FromDIP(22);
}
