#pragma once

#include <wx/control.h>
#include <wx/bitmap.h>
#include <wx/event.h>
#include <wx/button.h>
#include <wx/tglbtn.h> // for wxEVT_TOGGLEBUTTON
#include <wx/timer.h>
#include <wx/dc.h>
#include <wx/graphics.h>

#include <vector>
#include <variant>

class MyBitmapButton : public wxControl {
public:
    MyBitmapButton() = default;
    MyBitmapButton(wxWindow* parent, 
                       wxWindowID id, 
                       const wxBitmap& bitmap,
                       const wxPoint& pos = wxDefaultPosition, 
                       const wxSize& size = wxDefaultSize,
                       long style = 0,
                       const wxValidator& validator = wxDefaultValidator,
                       const wxString& name = wxASCII_STR(wxButtonNameStr));

    // Sizer layout override
    wxSize DoGetBestSize() const override;

    bool Enable(bool enable = true) override;

    // Utility function: set background brush and drawing pen
    virtual void GetStateStyle(wxBrush& brush, wxPen& pen) const;
    virtual void DrawDecoration(wxDC& dc) const;

protected:
    // Event handlers
    virtual void OnPaint(wxPaintEvent& event);
    virtual void OnLeftUp(wxMouseEvent& event);
    virtual void OnLeftDown(wxMouseEvent& event);
    virtual void OnMouseEnter(wxMouseEvent& event);
    virtual void OnMouseLeave(wxMouseEvent& event);

    // State assets and flags
    wxBitmap m_bitmap;
    wxBitmap m_disabledBitmap;
    bool m_isHovered;
    bool m_isPressed;

    wxDECLARE_NO_COPY_CLASS(MyBitmapButton);
    wxDECLARE_DYNAMIC_CLASS(MyBitmapButton);
};

class MyColorButton : public MyBitmapButton {
public:
    MyColorButton() = default;
    MyColorButton(wxWindow* parent, 
                       wxWindowID id,
                       const wxColour& color,
                       const wxPoint& pos = wxDefaultPosition, 
                       const wxSize& size = wxDefaultSize,
                       long style = 0,
                       const wxValidator& validator = wxDefaultValidator,
                       const wxString& name = wxASCII_STR(wxButtonNameStr));

    void SetColor(const wxColour &color);
    void SetGradientStops(const wxGraphicsGradientStops &stops);
    bool GetColor(wxColour &colour) const {
        if (auto p = std::get_if<wxColour>(&m_colorSpec)) {
            colour = *p;
            return true;
        } else return false;
    }
    bool GetGradientStops(wxGraphicsGradientStops &stops) const {
        if (auto p = std::get_if<wxGraphicsGradientStops>(&m_colorSpec)) {
            stops = *p;
            return true;
        } else return false;
    }

protected:
    // Event handlers
    virtual void OnPaint(wxPaintEvent& event);

    // Internal state
    std::variant<wxColour, wxGraphicsGradientStops> m_colorSpec;
    
    wxDECLARE_NO_COPY_CLASS(MyColorButton);
    wxDECLARE_DYNAMIC_CLASS(MyColorButton);
};

class MyBitmapToggleButton : public MyBitmapButton {
public:
    MyBitmapToggleButton() = default;
    MyBitmapToggleButton(wxWindow* parent, 
                         wxWindowID id, 
                         const wxBitmap& bitmap,
                         const wxPoint& pos = wxDefaultPosition, 
                         const wxSize& size = wxDefaultSize,
                         long style = 0,
                         const wxValidator& validator = wxDefaultValidator,
                         const wxString& name = wxASCII_STR(wxButtonNameStr));

    // トグル状態の制御
    void SetValue(bool value);
    bool GetValue() const { return m_isToggled; }

protected:
    virtual void GetStateStyle(wxBrush& brush, wxPen& pen) const override;
    virtual void OnLeftUp(wxMouseEvent& event) override;

private:
    bool m_isToggled = false; // トグル（ON/OFF）状態を保持

    wxDECLARE_NO_COPY_CLASS(MyBitmapToggleButton);
    wxDECLARE_DYNAMIC_CLASS(MyBitmapToggleButton);
};

class MyBitmapPopupButton : public MyBitmapToggleButton {
public:
    enum class PopupSide {
        Top,
        Right,
        Bottom,
        Left
    };

    MyBitmapPopupButton() = default;
    MyBitmapPopupButton(wxWindow* parent,
                        wxWindowID id,
                        const std::vector<wxBitmap>& bitmaps,
                        const wxPoint& pos = wxDefaultPosition,
                        const wxSize& size = wxDefaultSize,
                        PopupSide popupSide = PopupSide::Bottom,
                        long style = 0,
                        const wxValidator& validator = wxDefaultValidator,
                        const wxString& name = wxASCII_STR(wxButtonNameStr));

    void SetIndexValue(int indexValue);
    int GetIndexValue() const { return m_indexValue; }
    void SetRowsAndColumns(int rows, int cols);

protected:
    wxSize DoGetBestSize() const override;
    void DrawDecoration(wxDC& dc) const override;
    void OnLeftDown(wxMouseEvent& event) override;
    void OnLeftUp(wxMouseEvent& event) override;
    void OnMouseLeave(wxMouseEvent& event) override;
    void OnHoldTimer(wxTimerEvent& event);

private:
    void ShowPopup();
    void OnPopupDismissed();
    void EmitToggleEvent();

    std::vector<wxBitmap> m_bitmaps;
    int m_indexValue = 0;
    int m_rows = 1;
    int m_cols = 1;
    PopupSide m_popupSide = PopupSide::Bottom;
    wxTimer m_holdTimer;
    wxWindow* m_popupWindow = nullptr;
    bool m_popupDismissedOnButtonClick = false;
    bool m_clickAfterPopupDismiss = false;

    wxDECLARE_NO_COPY_CLASS(MyBitmapPopupButton);
    wxDECLARE_DYNAMIC_CLASS(MyBitmapPopupButton);
};
