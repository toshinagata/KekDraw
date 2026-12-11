#pragma once

#include <wx/wx.h>
#include <wx/notebook.h>
#include <wx/spinctrl.h>
#include <wx/graphics.h>

#include <array>
#include <functional>
#include <cstdint>

struct GradientStop {
    uint32_t rgba;
    double pos;
};

using GradientStopList = std::vector<GradientStop>;

class ColorDesc {
public:
    enum Type {
        None,
        Single,
        LinearGradient,
        RadialGradient
    };
    Type type = Type::None;
    uint32_t rgba = 0xffffffff;
    GradientStopList gradientStops = {
        { 0xffffffff, 0.0 }, { 0xff000000, 1.0 }
    };
    double direction = 0.0;  // direction of linear gradient (clockwise in turn unit) 
    double centerX = 0.5, centerY = 0.5;  //  Center point (ratio to the enclosing rectangle)
    bool operator==(const ColorDesc &other) const;
    bool operator!=(const ColorDesc &other) const { return !(*this == other); }
    std::string ToJsonString() const;
    bool FromJsonString(const std::string &str);
    bool IsGradient() const { return (type == ColorDesc::Type::LinearGradient ||
        type == ColorDesc::Type::RadialGradient); }
    static bool CalcWxGradientStops(const GradientStopList &stops,
        wxGraphicsGradientStops &outStops) {
        if (stops.size() >= 2) {
            wxColour col1, col2;
            col1.SetRGBA(stops[0].rgba);
            col2.SetRGBA(stops.back().rgba);
            wxGraphicsGradientStops wxstops(col1, col2);
            for (int i = 1; i < stops.size() - 1; i++) {
                col1.SetRGBA(stops[i].rgba);
                wxstops.Add(wxGraphicsGradientStop{col1, (float)stops[i].pos});
            }
            outStops = std::move(wxstops);
            return true;
        } else return false;
    }
};

class GradientPanel : public wxPanel {
public:
    GradientPanel(wxWindow *parent, ColorDesc *colorDescPtr);
    void OnPaint(wxPaintEvent &event);
    void OnMouseDown(wxMouseEvent &event);
    void OnMouseUp(wxMouseEvent &event);
    void OnMouseDragging(wxMouseEvent &event);
    void OnMouseMoving(wxMouseEvent &event);

    wxRect PreviewRect() const {
        wxRect r = GetClientRect();
        return { r.x + 7, r.y, r.width - r.height - FromDIP(24), r.height - FromDIP(20) };
    }
    wxRect MarkerRect() const {
        wxRect r = GetClientRect();
        return { r.x + FromDIP(7), r.y + r.height - FromDIP(19), r.width - r.height - FromDIP(24), FromDIP(17) };
    }
    wxRect DirectionRect() const {
        wxRect r = GetClientRect();
        return { r.x + r.width - r.height, r.y, r.height - FromDIP(1), r.height - FromDIP(1) };
    }
    void SetTargetColorFromDialog(uint32_t rgba);
    void SetTargetColorToDialog() const;
    ColorDesc *m_colorDescPtr;
    int m_selectedMarkerIndex = -1;
    int m_hitMarkerIndex = -1;
    bool m_isRemovingMarker = false;
    double m_movingMarkerPos = -1.0;

private:
    bool m_draggingMarker = false;
    bool m_draggingDirection = false;
    int m_dragDirectionAnchor = -1;
    wxPoint m_mouseDownPos;
    double m_dragMarkerIdentityPos = -1.0;
    uint32_t m_dragMarkerIdentityRgba = 0;

    int HitTestMarker(const wxPoint &pos) const;
    wxPoint LinearDirectionAnchor() const;
    wxPoint RadialCenterAnchor() const;
    uint32_t InterpolateGradient(double pos) const;
    void NotifyGradientChanged();
    void UpdateCursor(const wxPoint &pos);
};

class MyColorDialog : public wxDialog {
public:
    using ColorDescChangedCallback = std::function<void(const ColorDesc&)>;

    MyColorDialog(wxWindow* parent,
        const ColorDesc& initialColorDesc = { ColorDesc::Type::Single, 0xffff0000 },
        ColorDescChangedCallback onColorChanged = nullptr,
        bool singleColorOnly = false);

    MyColorDialog(wxWindow* parent,
        uint32_t singleColor,
        ColorDescChangedCallback onColorChanged = nullptr)
        : MyColorDialog(parent,
            { ColorDesc::Type::Single, singleColor },
            onColorChanged, true)
        {}

    uint32_t GetSingleColor() const { return m_currentColour.GetRGBA(); }
    void SetColorDesc(const ColorDesc colorDesc);
    void NotifyColorChanged();
    const ColorDesc &GetColorDesc() const { return m_currentColorDesc; };
    wxNotebook* GetNotebook() const { return m_notebook; }
    void SetColorFromGradientPanel(uint32_t rgba);

private:
    wxColour m_currentColour;
    ColorDesc m_currentColorDesc;
    ColorDescChangedCallback m_callback;
    bool m_isUpdating = false;
    bool m_singleColorOnly = false;

    // HSL state [0.0, 1.0] (Windows-style picker model)
    double m_hue = 0.0;        // X-axis of 2D square
    double m_saturation = 1.0; // Y-axis of 2D square (top = 1.0, bottom = 0.0)
    double m_lightness = 0.5;  // Y-axis of vertical bar (top = 1.0, bottom = 0.0)

    // Shared UI controls
    wxNotebook* m_notebook = nullptr;
    wxChoice* m_typeChoice = nullptr;
    wxPanel* m_previewPanel = nullptr;
    GradientPanel *m_gradientPanel = nullptr;
    wxStaticText* m_alphaLabel = nullptr;
    wxSlider* m_alphaSlider = nullptr;
    wxSpinCtrl* m_alphaSpin = nullptr;

    // RGB Tab controls
    std::array<wxSlider*, 3> m_rgbSliders{};
    std::array<wxSpinCtrl*, 3> m_rgbSpins{};
    wxTextCtrl* m_hexInput = nullptr;

    // Windows-style HSL 2D Picker Tab controls & bitmaps
    wxPanel* m_hsSquare = nullptr;
    wxPanel* m_lightnessBar = nullptr;
    wxBitmap m_hsBitmap;
    wxBitmap m_lightnessBitmap;
    double m_cachedHue = -1.0;
    double m_cachedSat = -1.0;
    bool m_draggingHS = false;
    bool m_draggingLightness = false;

    void BuildUI();
    wxPanel* CreateRgbTab(wxWindow* parent);
    wxPanel* Create2DPickerTab(wxWindow* parent);

    void ColorUpdated(bool notify = false);
    void UpdateFromColour(const wxColour &colour, bool notify);
    void UpdateFromRgb(unsigned char r, unsigned char g, unsigned char b, bool notify);
    void UpdateFromHsl(double h, double s, double l, bool notify);
    void UpdateAlpha(unsigned char alpha, bool notify);
    void SyncControls();
    void ToggleControls(bool enable);

    // 2D Picker rendering & mouse helpers
    void RebuildHSBitmap(int width, int height);
    void RebuildLightnessBitmap(int width, int height);
    void HandleHSMouse(const wxPoint& pos);
    void HandleLightnessMouse(const wxPoint& pos);

    // HSL <-> RGB conversion utilities
    static void RgbToHsl(unsigned char r, unsigned char g, unsigned char b,
                         double& h, double& s, double& l);
    static void HslToRgb(double h, double s, double l,
                         unsigned char& r, unsigned char& g, unsigned char& b);
};
