#pragma once

#include <wx/odcombo.h>
#include <wx/bitmap.h>

#include <vector>

class MyOwnerDrawnComboBox : public wxOwnerDrawnComboBox
{
public:
    MyOwnerDrawnComboBox(wxWindow* parent, wxWindowID id,
        const wxPoint& pos, const wxSize& size,
        const wxArrayString& choices = wxArrayString(), long style = wxCB_READONLY);

    int AppendSeparator();
    bool IsSeparator(int item) const;
    void RestoreLastValidSelection();
    void SetItemItalic(int item, bool italic = true);
    void SetMarkedItems(const std::vector<int>& items);
    void SetItemBitmap(int item, const wxBitmap& bitmap);
    void Clear() override;
    void Select(int item) override;
    void SetSelection(int item) override;

    bool AcceptsFocus() const override { return false; }
    bool AcceptsFocusFromKeyboard() const override { return false; }

    using wxOwnerDrawnComboBox::SetSelection;

protected:
    void OnDrawBackground(wxDC& dc, const wxRect& rect, int item, int flags) const override;
    void OnDrawItem(wxDC& dc, const wxRect& rect, int item, int flags) const override;
    wxCoord OnMeasureItem(size_t item) const override;
    wxCoord OnMeasureItemWidth(size_t item) const override;

private:
    enum class ItemMark {
        None,
        Checked,
        Multiple
    };

    std::vector<bool> m_italicItems;
    std::vector<ItemMark> m_itemMarks;
    std::vector<wxBitmap> m_itemBitmaps;
    int m_controlHeight = 22;
    int m_lastValidSelection = wxNOT_FOUND;
};
