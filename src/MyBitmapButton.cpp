#include "MyBitmapButton.h"
#include <wx/dcbuffer.h>
#include <wx/settings.h>
#include <wx/image.h>
#include <wx/log.h>
#include <wx/popupwin.h>
#include <wx/toplevel.h>

#include <algorithm>
#include <functional>
#include <memory>

wxIMPLEMENT_DYNAMIC_CLASS(MyBitmapButton, wxControl);
wxIMPLEMENT_DYNAMIC_CLASS(MyColorButton, MyBitmapButton);
wxIMPLEMENT_DYNAMIC_CLASS(MyBitmapToggleButton, MyBitmapButton);
wxIMPLEMENT_DYNAMIC_CLASS(MyBitmapPopupButton, MyBitmapToggleButton);

namespace {

wxBitmap GetFirstBitmap(const std::vector<wxBitmap>& bitmaps)
{
    return bitmaps.empty() ? wxBitmap() : bitmaps.front();
}

class BitmapPopupWindow final : public wxPopupTransientWindow
{
public:
    BitmapPopupWindow(wxWindow* parent,
                      const std::vector<wxBitmap>& bitmaps,
                      int rows,
                      int cols,
                      std::function<void(int)> onSelection,
                      std::function<void()> onDismiss)
        : wxPopupTransientWindow(parent, wxBORDER_SIMPLE),
          m_bitmaps(bitmaps),
          m_rows(rows),
          m_cols(cols),
          m_onSelection(std::move(onSelection)),
          m_onDismiss(std::move(onDismiss))
    {
        for (const auto& bitmap : m_bitmaps) {
            if (bitmap.IsOk()) {
                m_cellWidth = std::max(m_cellWidth, bitmap.GetWidth());
                m_cellHeight = std::max(m_cellHeight, bitmap.GetHeight());
            }
        }
        m_cellWidth = FromDIP(m_cellWidth + 8);
        m_cellHeight = FromDIP(m_cellHeight + 8);
        SetBackgroundStyle(wxBG_STYLE_PAINT);
        SetSize(m_cols * m_cellWidth + FromDIP(2),
            m_rows * m_cellHeight + FromDIP(2));

        Bind(wxEVT_PAINT, &BitmapPopupWindow::OnPaint, this);
        Bind(wxEVT_MOTION, &BitmapPopupWindow::OnMouseMove, this);
        Bind(wxEVT_LEFT_DOWN, &BitmapPopupWindow::OnLeftDown, this);
        Bind(wxEVT_LEFT_UP, &BitmapPopupWindow::OnLeftUp, this);
    }

protected:
    void OnDismiss() override
    {
        wxPopupTransientWindow::OnDismiss();
        if (m_onDismiss) {
            m_onDismiss();
        }
        Destroy();
    }

private:
    int GetBitmapIndexAt(const wxPoint& position) const
    {
        if (position.x < 1 || position.y < 1) {
            return -1;
        }
        const int col = (position.x - 1) / m_cellWidth;
        const int row = (position.y - 1) / m_cellHeight;
        if (col >= m_cols || row >= m_rows) {
            return -1;
        }
        const int index = row * m_cols + col;
        return index < static_cast<int>(m_bitmaps.size()) ? index : -1;
    }

    void OnPaint(wxPaintEvent&)
    {
        wxAutoBufferedPaintDC dc(this);
        dc.SetBackground(wxBrush(wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOW)));
        dc.Clear();

        std::unique_ptr<wxGraphicsContext> gc(wxGraphicsContext::Create(dc));
        if (!gc) return;

        const wxSize clientSize = GetClientSize();
        dc.SetPen(*wxLIGHT_GREY_PEN);
        dc.SetBrush(*wxTRANSPARENT_BRUSH);
        for (int index = 0; index < static_cast<int>(m_bitmaps.size()); ++index) {
            const int row = index / m_cols;
            const int col = index % m_cols;
            const wxRect cell(1 + col * m_cellWidth,
                              1 + row * m_cellHeight,
                              m_cellWidth,
                              m_cellHeight);
            if (index == m_hoveredIndex) {
                dc.SetBrush(wxBrush(wxSystemSettings::GetColour(wxSYS_COLOUR_HIGHLIGHT)));
                dc.DrawRectangle(cell);
                dc.SetBrush(*wxTRANSPARENT_BRUSH);
            } else {
                dc.DrawRectangle(cell);
            }

            const wxBitmap& bitmap = m_bitmaps[index];
            if (bitmap.IsOk()) {
                // Calculate the DPI-scaled target size
                const wxSize targetSize = FromDIP(bitmap.GetSize());
                const double x = cell.x + (cell.width - targetSize.x) / 2.0;
                const double y = cell.y + (cell.height - targetSize.y) / 2.0;
                // Optional: Set interpolation quality (e.g., wxINTERPOLATION_BEST or wxINTERPOLATION_NONE for crisp pixel art)
                gc->SetInterpolationQuality(wxINTERPOLATION_BEST);
                // DrawBitmap scales the image directly to targetSize
                gc->DrawBitmap(bitmap, x, y, targetSize.x, targetSize.y);
            }
        }
        dc.SetPen(*wxLIGHT_GREY_PEN);
        dc.SetBrush(*wxTRANSPARENT_BRUSH);
        dc.DrawRectangle(0, 0, clientSize.x, clientSize.y);
    }

    void OnMouseMove(wxMouseEvent& event)
    {
        const int index = GetBitmapIndexAt(event.GetPosition());
        if (m_hoveredIndex != index) {
            m_hoveredIndex = index;
            Refresh();
        }
        event.Skip();
    }

    void OnLeftDown(wxMouseEvent&)
    {
        m_mouseDown = true;
    }

    void OnLeftUp(wxMouseEvent& event)
    {
        const bool selectOnRelease = m_initialGesture || m_mouseDown;
        m_initialGesture = false;
        m_mouseDown = false;

        const int index = GetBitmapIndexAt(event.GetPosition());
        if (selectOnRelease && index >= 0) {
            auto onSelection = m_onSelection;
            auto onDismiss = m_onDismiss;
            Dismiss();
            if (onDismiss) {
                onDismiss();
            }
            if (onSelection) {
                onSelection(index);
            }
            return;
        }
    }

    std::vector<wxBitmap> m_bitmaps;
    int m_rows;
    int m_cols;
    int m_cellWidth = 1;
    int m_cellHeight = 1;
    int m_hoveredIndex = -1;
    bool m_initialGesture = true;
    bool m_mouseDown = false;
    std::function<void(int)> m_onSelection;
    std::function<void()> m_onDismiss;
};

} // namespace

MyBitmapButton::MyBitmapButton(wxWindow* parent, 
                                       wxWindowID id, 
                                       const wxBitmap& bitmap,
                                       const wxPoint& pos, 
                                       const wxSize& size,
                                       long style,
                                       const wxValidator& validator,
                                       const wxString& name)
    // Pass the style argument down to wxControl, forcing wxBORDER_NONE to fix the wxGTK padding issue
    : wxControl(parent, id, pos, size, (style | wxBORDER_NONE), validator, name), 
      m_bitmap(bitmap), 
      m_isHovered(false), 
      m_isPressed(false) 
{
    // Prevent background flickering across platforms
    SetBackgroundStyle(wxBG_STYLE_PAINT);

    // Bind event handlers
    Bind(wxEVT_PAINT, &MyBitmapButton::OnPaint, this);
    Bind(wxEVT_LEFT_DOWN, &MyBitmapButton::OnLeftDown, this);
    Bind(wxEVT_LEFT_UP, &MyBitmapButton::OnLeftUp, this);
    Bind(wxEVT_ENTER_WINDOW, &MyBitmapButton::OnMouseEnter, this);
    Bind(wxEVT_LEAVE_WINDOW, &MyBitmapButton::OnMouseLeave, this);
}

void MyBitmapButton::GetStateStyle(wxBrush& brush, wxPen& pen) const 
{
    bool enabled = IsEnabled();
    if (!enabled) {
        brush = wxBrush(wxSystemSettings::GetColour(wxSYS_COLOUR_BTNFACE));
        pen = *wxLIGHT_GREY_PEN;
    } else if (m_isPressed) {
        brush = wxBrush(wxColour(200, 200, 200)); 
        pen = *wxGREY_PEN;
    } else if (m_isHovered) {
        brush = wxBrush(wxColour(230, 230, 230)); 
        pen = *wxGREY_PEN;
    } else {
        brush = *wxTRANSPARENT_BRUSH;
        pen = *wxGREY_PEN;
    }
}

void MyBitmapButton::OnPaint(wxPaintEvent& event) {
    wxAutoBufferedPaintDC dc(this);
    dc.Clear();

    wxSize clientSize = GetClientSize();
    int bmpWidth = m_bitmap.GetWidth();
    int bmpHeight = m_bitmap.GetHeight();

    std::unique_ptr<wxGraphicsContext> gc(wxGraphicsContext::Create(dc));
    if (!gc) return;
    gc->SetInterpolationQuality(wxINTERPOLATION_BEST);

    // Center the bitmap perfectly inside the client area
    double scaledWidth = FromDIP(bmpWidth);
    double scaledHeight = FromDIP(bmpHeight);
    double x = (clientSize.GetWidth() - scaledWidth) / 2.0;
    double y = (clientSize.GetHeight() - scaledHeight) / 2.0;

    bool enabled = IsEnabled();

    // 1. Draw state backgrounds
    wxBrush brush;
    wxPen pen;
    GetStateStyle(brush, pen);    
    dc.SetBrush(brush);
    dc.SetPen(pen);
    dc.DrawRectangle(clientSize);

    // 2. Draw the bitmap
    if (m_bitmap.IsOk()) {
        if (enabled) {
            gc->DrawBitmap(m_bitmap, x, y, scaledWidth, scaledHeight);
        } else {
            // Lazily generate and cache the disabled image
            if (!m_disabledBitmap.IsOk() || 
                m_disabledBitmap.GetWidth() != bmpWidth || 
                m_disabledBitmap.GetHeight() != bmpHeight) 
            {
                wxImage img = m_bitmap.ConvertToImage();
                const_cast<MyBitmapButton*>(this)->m_disabledBitmap = wxBitmap(img.ConvertToDisabled());
            }
            gc->DrawBitmap(m_disabledBitmap, x, y, scaledWidth, scaledHeight);
        }
    }
    DrawDecoration(dc);
}

void MyBitmapButton::DrawDecoration(wxDC&) const
{
}

void MyBitmapButton::OnLeftDown(wxMouseEvent& event) {
    if (!IsEnabled()) return;

    m_isPressed = true;
    if (!HasCapture())
        CaptureMouse();
    Refresh();
}

void MyBitmapButton::OnLeftUp(wxMouseEvent& event) {
    if (!IsEnabled()) return;

    if (m_isPressed) {
        m_isPressed = false;
        if (HasCapture()) {
            ReleaseMouse();
        }
        Refresh();

        // Fire standard EVT_BUTTON click if released inside bounds
        if (GetClientRect().Contains(event.GetPosition())) {
            wxCommandEvent clickEvent(wxEVT_BUTTON, GetId());
            clickEvent.SetEventObject(this);
            ProcessWindowEvent(clickEvent);
        }
    }
}

void MyBitmapButton::OnMouseEnter(wxMouseEvent& event) {
    if (!IsEnabled()) return;

    m_isHovered = true;
    Refresh();
}

void MyBitmapButton::OnMouseLeave(wxMouseEvent& event) {
    m_isHovered = false;
    if (m_isPressed) {
        m_isPressed = false;
        if (HasCapture()) {
            ReleaseMouse();
        }
    }
    Refresh();
}

//  Redraw the content when enable/disable state was changed
bool MyBitmapButton::Enable(bool enable)
{
    bool changed = wxControl::Enable(enable);
    if (changed) {
        Refresh();
    }
    return changed;
}

wxSize MyBitmapButton::DoGetBestSize() const {
    if (m_bitmap.IsOk()) {
        return wxSize(m_bitmap.GetWidth(), m_bitmap.GetHeight());
    }
    return wxSize(32, 32);
}

MyColorButton::MyColorButton(wxWindow *parent,
    wxWindowID id, const wxColour &color,
    const wxPoint &pos, const wxSize &size, long style,
    const wxValidator &validator, const wxString &name)
    : MyBitmapButton(parent, id, wxNullBitmap, pos, size, style, validator, name),
    m_colorSpec(color)
{
}

void MyColorButton::SetColor(const wxColour &color)
{
    m_colorSpec = color;
    Refresh();
}

void MyColorButton::SetGradientStops(const wxGraphicsGradientStops &stops)
{
    m_colorSpec = stops;
    Refresh();
}

void MyColorButton::OnPaint(wxPaintEvent &event)
{
    wxAutoBufferedPaintDC dc(this);
    dc.Clear();

    wxRect clientRect = GetClientRect();
    wxRect contentRect = clientRect;
    int d = std::min(contentRect.width, contentRect.height);
    d = std::min(d / 2 - 2, 4);
    contentRect.x += d;
    contentRect.y += d;
    contentRect.width -= 2 * d;
    contentRect.height -= 2 * d;

    bool enabled = IsEnabled();

    std::unique_ptr<wxGraphicsContext> gc(wxGraphicsContext::Create(dc));
    if (!gc)
        return;

    //  Draw the background
    wxBrush brush;
    wxPen pen;
    GetStateStyle(brush, pen);    
    gc->SetBrush(brush);
    gc->SetPen(pen);
    gc->DrawRectangle(clientRect.x, clientRect.y,
        clientRect.width, clientRect.height);

    //  Draw the color well
    wxColour color;
    wxGraphicsGradientStops stops;
    if (GetColor(color)) {
        if (color.IsOk()) {
            if (!enabled)
                color.MakeDisabled();
            brush = wxBrush(color, wxBRUSHSTYLE_SOLID);
            gc->SetBrush(brush);
            gc->DrawRectangle(contentRect.x, contentRect.y,
                contentRect.width, contentRect.height);
        } else {
            brush = *wxTRANSPARENT_BRUSH;
            gc->SetBrush(brush);
            gc->DrawRectangle(contentRect.x, contentRect.y,
                contentRect.width, contentRect.height);
            gc->StrokeLine(contentRect.x, contentRect.y,
                contentRect.x + contentRect.width,
                contentRect.y + contentRect.height);
        }
    } else if (GetGradientStops(stops)) {
        auto linear = gc->CreateLinearGradientBrush(
            contentRect.x, contentRect.y,
            contentRect.x + contentRect.width, contentRect.y,
            stops);
        gc->SetBrush(linear);
        gc->DrawRectangle(contentRect.x, contentRect.y,
            contentRect.width, contentRect.height);
    }
    DrawDecoration(dc);
}

MyBitmapToggleButton::MyBitmapToggleButton(wxWindow* parent, 
                                           wxWindowID id, 
                                           const wxBitmap& bitmap,
                                           const wxPoint& pos, 
                                           const wxSize& size,
                                           long style,
                                           const wxValidator& validator,
                                           const wxString& name)
    : MyBitmapButton(parent, id, bitmap, pos, size, style, validator, name)
{
    // 独自にイベントをバインドし、親クラスの挙動を上書き・拡張する
    Bind(wxEVT_LEFT_UP, &MyBitmapToggleButton::OnLeftUp, this);
    Bind(wxEVT_PAINT, &MyBitmapToggleButton::OnPaint, this);
}

void MyBitmapToggleButton::SetValue(bool value)
{
    if (m_isToggled != value) {
        m_isToggled = value;
        Refresh(); // 再描画を要求
    }
}

void MyBitmapToggleButton::OnLeftUp(wxMouseEvent& event)
{
    if (!IsEnabled())
        return;

    if (m_isPressed) {
        m_isPressed = false;
        if (HasCapture()) {
            ReleaseMouse();
        }
        Refresh();
        // ボタンの領域内でマウスが離された場合のみトグル状態を反転
        if (GetClientRect().Contains(event.GetPosition())) {
            m_isToggled = !m_isToggled;
            // 2. 標準の wxEVT_TOGGLEBUTTON イベントを発行
            wxCommandEvent evt(wxEVT_TOGGLEBUTTON, GetId());
            evt.SetEventObject(this);
            evt.SetInt(m_isToggled ? 1 : 0); // 状態を同梱
            ProcessWindowEvent(evt);
        }
    }
}

void MyBitmapToggleButton::GetStateStyle(wxBrush& brush, wxPen& pen) const
{
    // 1. 有効かつトグルON（選択状態）の時の背景を最優先で処理
    if (IsEnabled() && m_isToggled) {
        // 例: 通常の Pressed (200, 200, 200) よりさらに一段暗い、または別色にする
        // ホバー時は少し明るくするなど、お好みで調整してください
        if (m_isHovered) {
            brush = wxBrush(wxColour(170, 170, 170));
        } else {
            brush = wxBrush(wxColour(180, 180, 180)); 
        }
        pen = *wxGREY_PEN;
    } 
    // 2. トグルOFFの時は、親クラス（通常のボタン）の判断にすべて丸投げする
    else {
        MyBitmapButton::GetStateStyle(brush, pen);
    }
}

MyBitmapPopupButton::MyBitmapPopupButton(wxWindow* parent,
                                         wxWindowID id,
                                         const std::vector<wxBitmap>& bitmaps,
                                         const wxPoint& pos,
                                         const wxSize& size,
                                         PopupSide popupSide,
                                         long style,
                                         const wxValidator& validator,
                                         const wxString& name)
    : MyBitmapToggleButton(parent,
                           id,
                           GetFirstBitmap(bitmaps),
                           pos,
                           size,
                           style,
                           validator,
                           name),
      m_bitmaps(bitmaps),
      m_rows(std::max(1, static_cast<int>(bitmaps.size()))),
      m_popupSide(popupSide),
      m_holdTimer(this)
{
    if (m_bitmaps.empty()) {
        wxLogError("MyBitmapPopupButton requires at least one bitmap.");
    }

    Bind(wxEVT_LEFT_DOWN, &MyBitmapPopupButton::OnLeftDown, this);
    Bind(wxEVT_LEFT_UP, &MyBitmapPopupButton::OnLeftUp, this);
    Bind(wxEVT_LEAVE_WINDOW, &MyBitmapPopupButton::OnMouseLeave, this);
    Bind(wxEVT_TIMER, &MyBitmapPopupButton::OnHoldTimer, this, m_holdTimer.GetId());
}

void MyBitmapPopupButton::SetIndexValue(int indexValue)
{
    if (indexValue < 0 || indexValue >= static_cast<int>(m_bitmaps.size())) {
        wxLogError("MyBitmapPopupButton index %d is out of range.", indexValue);
        return;
    }
    if (m_indexValue == indexValue) {
        return;
    }
    m_indexValue = indexValue;
    m_bitmap = m_bitmaps[m_indexValue];
    m_disabledBitmap = wxNullBitmap;
    Refresh();
}

void MyBitmapPopupButton::SetRowsAndColumns(int rows, int cols)
{
    if (rows <= 0 || cols <= 0 ||
        static_cast<long long>(rows) * cols < static_cast<long long>(m_bitmaps.size())) {
        wxLogError("MyBitmapPopupButton grid must have positive dimensions and enough cells for all bitmaps.");
        return;
    }
    m_rows = rows;
    m_cols = cols;
}

wxSize MyBitmapPopupButton::DoGetBestSize() const
{
    int width = 0;
    int height = 0;
    for (const auto& bitmap : m_bitmaps) {
        if (bitmap.IsOk()) {
            width = std::max(width, bitmap.GetWidth());
            height = std::max(height, bitmap.GetHeight());
        }
    }
    return width > 0 && height > 0 ? wxSize(width, height) : wxSize(32, 32);
}

void MyBitmapPopupButton::DrawDecoration(wxDC& dc) const
{
    const wxSize size = GetClientSize();
    const int right = size.x - 2;
    const int bottom = size.y - 2;
    wxPoint triangle[3] = {
        wxPoint(right, bottom - 6),
        wxPoint(right - 6, bottom),
        wxPoint(right, bottom)
    };
    dc.SetPen(*wxTRANSPARENT_PEN);
    dc.SetBrush(*wxBLACK_BRUSH);
    dc.DrawPolygon(3, triangle);
}

void MyBitmapPopupButton::OnLeftDown(wxMouseEvent& event)
{
    if (!IsEnabled()) {
        m_popupDismissedOnButtonClick = false;
        return;
    }
    m_clickAfterPopupDismiss = m_popupDismissedOnButtonClick;
    m_popupDismissedOnButtonClick = false;
    MyBitmapButton::OnLeftDown(event);
    const int doubleClickTime = wxSystemSettings::GetMetric(wxSYS_DCLICK_MSEC);
    m_holdTimer.StartOnce(std::max(1, doubleClickTime));
}

void MyBitmapPopupButton::OnLeftUp(wxMouseEvent& event)
{
    if (!IsEnabled()) {
        return;
    }
    if (m_clickAfterPopupDismiss) {
        m_clickAfterPopupDismiss = false;
        m_holdTimer.Stop();
        m_isPressed = false;
        if (HasCapture()) {
            ReleaseMouse();
        }
        Refresh();
        if (GetClientRect().Contains(event.GetPosition())) {
            EmitToggleEvent();
        }
        return;
    }

    if (m_popupWindow) {
        m_holdTimer.Stop();
        m_isPressed = false;
        if (HasCapture()) {
            ReleaseMouse();
        }
        Refresh();
        return;
    }

    m_holdTimer.Stop();
    MyBitmapToggleButton::OnLeftUp(event);
}

void MyBitmapPopupButton::OnMouseLeave(wxMouseEvent& event)
{
    if (m_holdTimer.IsRunning()) {
        m_isHovered = false;
        Refresh();
        return;
    }
    MyBitmapButton::OnMouseLeave(event);
}

void MyBitmapPopupButton::OnHoldTimer(wxTimerEvent&)
{
    if (!IsEnabled() || !m_isPressed || m_bitmaps.empty()) {
        return;
    }

    m_clickAfterPopupDismiss = false;
    m_isPressed = false;
    if (HasCapture()) {
        ReleaseMouse();
    }
    Refresh();
    ShowPopup();
}

void MyBitmapPopupButton::ShowPopup()
{
    auto* popup = new BitmapPopupWindow(
        this,
        m_bitmaps,
        m_rows,
        m_cols,
        [this](int index) {
            SetIndexValue(index);
            EmitToggleEvent();
        },
        [this]() { OnPopupDismissed(); });

    const wxRect buttonRect = GetScreenRect();
    const wxSize popupSize = popup->GetSize();
    int x = buttonRect.x;
    int y = buttonRect.y;
    switch (m_popupSide) {
    case PopupSide::Top:
        y -= popupSize.y;
        break;
    case PopupSide::Right:
        x += buttonRect.width;
        break;
    case PopupSide::Bottom:
        y += buttonRect.height;
        break;
    case PopupSide::Left:
        x -= popupSize.x;
        break;
    }

    if (auto* frame = wxDynamicCast(wxGetTopLevelParent(this), wxTopLevelWindow)) {
        const wxPoint frameOrigin = frame->ClientToScreen(wxPoint(0, 0));
        const wxSize frameSize = frame->GetClientSize();
        x = std::clamp(x, frameOrigin.x, std::max(frameOrigin.x, frameOrigin.x + frameSize.x - popupSize.x));
        y = std::clamp(y, frameOrigin.y, std::max(frameOrigin.y, frameOrigin.y + frameSize.y - popupSize.y));
    }

    popup->SetPosition(wxPoint(x, y));
    m_popupWindow = popup;
    // Popup() manages the transient window's native input grab. Capturing the
    // already-mapped popup again triggers GTK's mapped-window grab warning.
    popup->Popup();
}

void MyBitmapPopupButton::OnPopupDismissed()
{
    m_popupWindow = nullptr;
    m_popupDismissedOnButtonClick = GetScreenRect().Contains(wxGetMousePosition());
}

void MyBitmapPopupButton::EmitToggleEvent()
{
    SetValue(!GetValue());
    wxCommandEvent event(wxEVT_TOGGLEBUTTON, GetId());
    event.SetEventObject(this);
    event.SetInt(GetValue() ? 1 : 0);
    ProcessWindowEvent(event);
}

