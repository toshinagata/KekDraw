#pragma once

#include <wx/scrolwin.h>
#include <wx/geometry.h>
#include <wx/graphics.h>

#include "MyGraphicsContext.h"
#include "CObject.h"

class Controller;

enum HitHandle {
    HIT_ALL = 1,
    HIT_TOP_LEFT,
    HIT_TOP_CENTER,
    HIT_TOP_RIGHT,
    HIT_MIDDLE_RIGHT,
    HIT_BOTTOM_RIGHT,
    HIT_BOTTOM_CENTER,
    HIT_BOTTOM_LEFT,
    HIT_MIDDLE_LEFT,
    HIT_ROTATION_KNOB,
    HIT_NONE = 0
};

class Canvas : public wxScrolledWindow
{
public:
    Canvas(wxWindow* parent, const wxSize& size, Controller* controller);
    // Destructor (virtual because it's a window subclass)
    virtual ~Canvas() = default;

    //  Event handlers
    void OnPaint(wxPaintEvent &event);
    void OnSize(wxSizeEvent &event);
    void OnMouseEvents(wxMouseEvent &event);
    void OnKey(wxKeyEvent &event);

    wxPoint2DDouble ConvertPointFromFrame(wxPoint2DDouble pos);
    wxPoint2DDouble ConvertPointToFrame(wxPoint2DDouble pos);
    wxRect2DDouble ConvertRectFromFrame(wxRect2DDouble rect);
    wxRect2DDouble ConvertRectToFrame(wxRect2DDouble rect);

    HitHandle HitSelectionPara(wxPoint2DDouble pos, const ParaBase &para);
    void DrawSelectionPara(MyGraphicsContext *gc, const ParaBase &para);
    void DoDrawing(MyGraphicsContext *gc, bool printing = false);
    void DrawContents(MyGraphicsContext *gc, wxRect2DDouble rect, bool printing = false);

    void AdjustSize();
    void SetScale(double scale);

    //  The scaling factor. This factor takes care of the DIP/logical pixel
    //  difference, so FromDIP() should not be used after applying this factor.
    double m_scale;
    //  m_scaleDIP is the scale factor that is visible from the user.
    //  (i.e. m_scale = m_scaleDIP * FromDIP(96)/96.0)
    //  Store this value for reference to avoid rounding errors.
    double m_scaleDIP;

    //  The page and canvas rectangles are represented by integer coordinates
    wxRect m_pageRect;
    wxRect m_canvasRect;

    static wxColour s_lassoBorderColor;
    
private:
    //  Raw pointer; Canvas is owned exclusively by Controller, so the parent controller
    //  will be alive during lifetime of Canvas
    Controller* m_controller;

#if defined(__WXGTK__)
    wxImage m_bufferImage;
#endif
};
