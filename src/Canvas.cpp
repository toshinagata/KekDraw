#include "Canvas.h"
#include "Controller.h"
#include "Document.h"
#include "ToolSet.h"
#include "LassoToolSet.h"

#include <wx/brush.h>
#include <wx/dnd.h>
#include <wx/dcbuffer.h>

#include <cmath>

namespace {
class CanvasFileDropTarget final : public wxFileDropTarget {
public:
    CanvasFileDropTarget(Canvas* canvas, Controller* controller)
        : m_canvas(canvas), m_controller(controller) {}

    bool OnDropFiles(wxCoord x, wxCoord y, const wxArrayString& filenames) override
    {
        if (!m_canvas || !m_controller || filenames.empty()) return false;
        const MyPoint2D point = m_canvas->ConvertPointFromFrame(
            MyPoint2D(x + m_canvas->m_canvasRect.x, y + m_canvas->m_canvasRect.y));
        bool imported = false;
        for (const auto& filename : filenames)
            imported = m_controller->ImportImageFromFile(filename, point) || imported;
        return imported;
    }

private:
    Canvas* m_canvas;
    Controller* m_controller;
};
}

wxColour Canvas::s_lassoBorderColor;

Canvas::Canvas(wxWindow* parent, const wxSize& size, Controller* controller)
    : wxScrolledWindow(parent, wxID_ANY, wxDefaultPosition, size, 
                       wxBORDER_SUNKEN | wxHSCROLL | wxVSCROLL),
      m_controller(controller)
{
    if (!s_lassoBorderColor.IsOk()) {
        s_lassoBorderColor = wxColour(128, 128, 128);
    }
    m_scaleDIP = 2.0;
    m_scale = m_scaleDIP * FromDIP(96) / 96.0;
    m_pageRect = wxRect(0, 0, size.GetWidth(), size.GetHeight());
    m_canvasRect = wxRect(0, 0, size.GetWidth() * m_scale, size.GetHeight() * m_scale);
    SetBackgroundStyle(wxBG_STYLE_PAINT);
    SetBackgroundColour(*wxLIGHT_GREY);
    SetVirtualSize(m_canvasRect.width, m_canvasRect.height);
    SetScrollRate(20, 20);
    Bind(wxEVT_PAINT, &Canvas::OnPaint, this);
    Bind(wxEVT_SIZE, &Canvas::OnSize, this);
    Bind(wxEVT_LEFT_DOWN, &Canvas::OnMouseEvents, this);
    Bind(wxEVT_LEFT_UP, &Canvas::OnMouseEvents, this);
    Bind(wxEVT_LEFT_DCLICK, &Canvas::OnMouseEvents, this);
    Bind(wxEVT_RIGHT_DOWN, &Canvas::OnMouseEvents, this);
    Bind(wxEVT_LEAVE_WINDOW, &Canvas::OnMouseEvents, this);
    Bind(wxEVT_ENTER_WINDOW, &Canvas::OnMouseEvents, this);
    Bind(wxEVT_MOTION, &Canvas::OnMouseEvents, this);
    Bind(wxEVT_KEY_DOWN, &Canvas::OnKey, this);
    Bind(wxEVT_KEY_UP, &Canvas::OnKey, this);
#if defined(__WXMSW__)
    SetDoubleBuffered(true);  //  Reduce flickering on Windows
#endif
    AdjustSize();   //  Adjust the page position
    SetFocus();
    SetDropTarget(new CanvasFileDropTarget(this, controller));
}

void Canvas::AdjustSize()
{
    wxSize size = GetSize();
    int dx = 0;
    int dy = 0;
    if (size.GetWidth() > m_canvasRect.width) {
        dx = (size.GetWidth() - m_canvasRect.width) / 2;
    }
    if (size.GetHeight() > m_canvasRect.height) {
        dy = (size.GetHeight() - m_canvasRect.height) / 2;
    }
    if (dx != m_canvasRect.x || dy != m_canvasRect.y) {
        ScrollWindow(dx - m_canvasRect.x, dy - m_canvasRect.y);
        m_canvasRect.x = dx;
        m_canvasRect.y = dy;
    }
    AdjustScrollbars();
}

void Canvas::SetScale(double scale)
{
    const wxSize clientSize = GetClientSize();
    const wxPoint2DDouble viewportCenter(
        clientSize.GetWidth() / 2.0, clientSize.GetHeight() / 2.0);
    const wxPoint2DDouble documentCenter = ConvertPointFromFrame(viewportCenter);

    m_scaleDIP = scale;
    m_scale = m_scaleDIP * FromDIP(96) / 96.0;
    m_canvasRect.width = (int)(m_pageRect.width * scale);
    m_canvasRect.height = (int)(m_pageRect.height * scale);
    SetVirtualSize(m_canvasRect.width, m_canvasRect.height);
    AdjustSize();

    const wxPoint2DDouble scaledCenter = ConvertPointToFrame(documentCenter);
    int pixelsPerUnitX = 0;
    int pixelsPerUnitY = 0;
    GetScrollPixelsPerUnit(&pixelsPerUnitX, &pixelsPerUnitY);
    if (pixelsPerUnitX > 0 && pixelsPerUnitY > 0) {
        int viewStartX = 0;
        int viewStartY = 0;
        GetViewStart(&viewStartX, &viewStartY);
        Scroll(
            viewStartX + static_cast<int>(std::lround(
                (scaledCenter.m_x - viewportCenter.m_x) / pixelsPerUnitX)),
            viewStartY + static_cast<int>(std::lround(
                (scaledCenter.m_y - viewportCenter.m_y) / pixelsPerUnitY)));
    }

    Refresh();
}

void Canvas::OnSize(wxSizeEvent &event)
{
    AdjustSize();
}

void Canvas::OnMouseEvents(wxMouseEvent &event)
{
    wxPoint2DDouble pos = ConvertPointFromFrame(event.GetPosition());
    auto toolSet = m_controller->CurrentToolSet();
    if (!toolSet) {
        event.Skip();
        return;
    }
    if (event.LeftDown()) {
        SetFocus();
        if (!HasCapture())
            CaptureMouse();
        toolSet->DoMouseDown(event, pos);
    } else if (event.RightDown()) {
        toolSet->DoMouseRightDown(event, pos);
    } else if (event.Dragging()) {
        toolSet->DoMouseDragging(event, pos);
    } else if (event.LeftUp()) {
        if (HasCapture())
            ReleaseMouse();
        toolSet->DoMouseUp(event, pos);
    } else if (event.Moving()) {
        toolSet->DoMouseMoving(event, pos);
    } else if (event.LeftDClick()) {
        toolSet->DoMouseDClick(event, pos);
    } else {
        event.Skip();
    }
}

void Canvas::OnPaint(wxPaintEvent &event)
{
#if defined(__WXGTK__)
    wxPaintDC dc(this);
    const wxSize clientSize = GetClientSize();
    if (clientSize.GetWidth() <= 0 || clientSize.GetHeight() <= 0) {
        return;
    }

    //  Allocate a client-sized image buffer (HiDPI-aware)
    const double scale = GetContentScaleFactor();
    const wxSize pixelSize(
        wxRound(clientSize.GetWidth() * scale),
        wxRound(clientSize.GetHeight() * scale)
    );

    //  Reallocate only when the visible window size or DPI scale changes
    if (!m_bufferImage.IsOk() || m_bufferImage.GetSize() != pixelSize) {
        // Pass 'false' to skip zero-initializing memory since we fill the background below
        m_bufferImage.Create(pixelSize.GetWidth(), pixelSize.GetHeight(), false);
    }

    //  Render everything off-screen into the wxImage via Cairo
    {
        std::unique_ptr<MyGraphicsContext> tempGc(MyGraphicsContext::Create(m_bufferImage));
        if (tempGc) {
            if (scale != 1.0) {
                tempGc->Scale(scale, scale);
            }

            // Fill background cleanly inside the off-screen buffer
            tempGc->SetBrush(*wxWHITE_BRUSH);
            tempGc->SetPen(*wxTRANSPARENT_PEN);
            tempGc->DrawRectangle(0, 0, clientSize.GetWidth(), clientSize.GetHeight());

            // Apply scroll offset via Cairo transform instead of DoPrepareDC
            int scrollX = 0, scrollY = 0;
            CalcUnscrolledPosition(0, 0, &scrollX, &scrollY);
            tempGc->Translate(-scrollX, -scrollY);

            DoDrawing(tempGc.get(), false);
        }
    } // Destroy tempGc here so Cairo flushes all pixels into bufferImage

    //  Blit the completed frame to the X11 window in one atomic step
    wxBitmap bmp(m_bufferImage, -1, scale);
    dc.DrawBitmap(bmp, 0, 0, false);
#else
    wxAutoBufferedPaintDC dc(this);
    DoPrepareDC(dc);
    dc.SetBackground(*wxWHITE_BRUSH);
    dc.Clear();
    std::unique_ptr<MyGraphicsContext> tempGc(MyGraphicsContext::Create(dc));
    MyGraphicsContext *gc = tempGc.get();  //  Will be automatically deleted
    if (gc) {
        DoDrawing(gc, false);
    }
#endif
}

void Canvas::OnKey(wxKeyEvent &event)
{
    auto toolSet = m_controller->CurrentToolSet();
    if (!toolSet) {
        event.Skip();
        return;
    }
    toolSet->DoKey(event);
}


//  Coordinate conversions
//  Physical (frame) coordinate: (fx, fy)
//  Canvas coordinate: (fx - canvasRect.x, fy - canvasRect.y)
//  Unscrolled canvas coordinate: CalcUnscrolledPosition(canvas_coordinate)
//  Logical coordinate: unscrolled_coordinate / scale
//  All coordinates are in wxPoint2DDouble

//  Physical -> Logical (point)
wxPoint2DDouble Canvas::ConvertPointFromFrame(wxPoint2DDouble pos)
{
    wxPoint cpos = CalcUnscrolledPosition(
        wxPoint((int)(pos.m_x - m_canvasRect.x), (int)(pos.m_y - m_canvasRect.y)));
    return wxPoint2DDouble(cpos.x / m_scale, cpos.y / m_scale);
}

//  Logical -> Physical (point)
wxPoint2DDouble Canvas::ConvertPointToFrame(wxPoint2DDouble pos)
{
    wxPoint cpos = CalcScrolledPosition(
        wxPoint((int)(pos.m_x * m_scale), (int)(pos.m_y * m_scale)));
    return wxPoint2DDouble(cpos.x + m_canvasRect.x, cpos.y + m_canvasRect.y);
}

//  Physical -> Logical (rect)
wxRect2DDouble Canvas::ConvertRectFromFrame(wxRect2DDouble rect)
{
    wxPoint cpos = CalcUnscrolledPosition(
        wxPoint((int)(rect.m_x - m_canvasRect.x), (int)(rect.m_y - m_canvasRect.y)));
    return wxRect2DDouble(cpos.x / m_scale, cpos.y / m_scale,
        rect.m_width / m_scale, rect.m_height / m_scale);
}

//  Logical -> Physical (rect)
wxRect2DDouble Canvas::ConvertRectToFrame(wxRect2DDouble rect)
{
    wxPoint cpos = CalcScrolledPosition(
        wxPoint((int)(rect.m_x * m_scale), (int)(rect.m_y * m_scale)));
    return wxRect2DDouble(cpos.x + m_canvasRect.x, cpos.y + m_canvasRect.y,
        rect.m_width * m_scale, rect.m_height * m_scale);
}

HitHandle Canvas::HitSelectionPara(wxPoint2DDouble pos, const ParaBase &para)
{
    double hs2 = 6.0 / m_scale;
    double hs = hs2 / 2.0;
    MyPoint2D p0;
    double margin = hs * hs;
    double dx, dy;
    for (int i = 2; i < 11; i++) {
        if (i == HIT_TOP_LEFT) {
            p0 = para.o;
        } else if (i == HIT_TOP_CENTER) {
            p0 = para.o + para.v1 * 0.5;
        } else if (i == HIT_TOP_RIGHT) {
            p0 = para.o + para.v1;
        } else if (i == HIT_MIDDLE_RIGHT) {
            p0 = para.o + para.v1 + para.v2 * 0.5;
        } else if (i == HIT_BOTTOM_RIGHT) {
            p0 = para.o + para.v1 + para.v2;
        } else if (i == HIT_BOTTOM_CENTER) {
            p0 = para.o + para.v1 * 0.5 + para.v2;
        } else if (i == HIT_BOTTOM_LEFT) {
            p0 = para.o + para.v2;
        } else if (i == HIT_MIDDLE_LEFT) {
            p0 = para.o + para.v2 * 0.5;
        } else if (i == HIT_ROTATION_KNOB) {
            p0 = para.o + para.v1 * 0.5 -
                (10.0 / (m_scale * para.v2.GetVectorLength())) * para.v2;
        }
        dx = pos.m_x - p0.m_x;
        dy = pos.m_y - p0.m_y;
        if (dx * dx + dy * dy <= margin)
            return (HitHandle)i;
    }
    return HIT_NONE;
}

//  Draw selection rectangle and handles
//  rect has the logical coordinates
void Canvas::DrawSelectionPara(MyGraphicsContext *gc, const ParaBase &para)
{
    MyPoint2D p[4] = { para.o, para.o + para.v1,
        para.o + para.v1 + para.v2, para.o + para.v2 };
    MyPoint2D tc = para.o + para.v1 * 0.5;
    MyPoint2D knob = tc - (10.0 / (m_scale * para.v2.GetVectorLength())) * para.v2;
    double hs2 = 6.0 / m_scale;
    double hs = hs2 / 2.0;
    //  Draw parallelogram
    wxDash dashes[] = { 4, 4 };
    gc->SetPen(*wxCYAN, 1.0 / m_scale, 2, dashes); 
    gc->SetBrush(wxNullBrush);
    gc->DrawLines(4, p);
    gc->StrokeLine(tc.m_x, tc.m_y, knob.m_x, knob.m_y);
    //  Draw handles
    gc->SetPen(wxNullPen);
    gc->SetBrush(*wxCYAN_BRUSH);
    gc->DrawEllipse(p[0].m_x - hs, p[0].m_y - hs, hs2, hs2);
    gc->DrawEllipse(p[1].m_x - hs, p[1].m_y - hs, hs2, hs2);
    gc->DrawEllipse(p[2].m_x - hs, p[2].m_y - hs, hs2, hs2);
    gc->DrawEllipse(p[3].m_x - hs, p[3].m_y - hs, hs2, hs2);
    gc->DrawEllipse(tc.m_x - hs, tc.m_y - hs, hs2, hs2);
    gc->DrawEllipse(knob.m_x - hs, knob.m_y - hs, hs2, hs2);
    auto rc = (p[1] + p[2]) * 0.5;
    gc->DrawEllipse(rc.m_x - hs, rc.m_y - hs, hs2, hs2);
    auto bc = (p[2] + p[3]) * 0.5;
    gc->DrawEllipse(bc.m_x - hs, bc.m_y - hs, hs2, hs2);
    auto lc = (p[2] + p[3]) * 0.5;
    gc->DrawEllipse(lc.m_x - hs, lc.m_y - hs, hs2, hs2);
}

void Canvas::DoDrawing(MyGraphicsContext* gc, bool printing)
{
    if (!gc) return;

    gc->PushState();
    
    // Translate and Scale accept double values in wxWidgets
    gc->Translate(m_canvasRect.x, m_canvasRect.y);
    gc->Scale(m_scale, m_scale);
    
    // wxBrush can be constructed with a wxColour object or string via *wxWHITE_BRUSH or wxBrush
    gc->SetBrush(wxBrush(*wxWHITE)); 
    
    // DrawRectangle accepts double values
    gc->DrawRectangle(0.0, 0.0, static_cast<double>(m_pageRect.width), static_cast<double>(m_pageRect.height));
    
    // Call your content drawing method
    wxRect2DDouble pageRect(m_pageRect.x, m_pageRect.y, m_pageRect.width, m_pageRect.height);
    DrawContents(gc, pageRect, printing);
    
    gc->PopState();
}

void Canvas::DrawContents(MyGraphicsContext *gc, wxRect2DDouble rect, bool printing)
{
    if (!m_controller)
        return;
    Document *doc = m_controller->m_doc;
    if (!doc)
        return;
    auto &sel = doc->m_selection;
    /*
    if (!printing && sel.size() > 0) {
        for (int n = 0; n < doc->m_objects.size(); n++) {
            auto &obj = doc->m_objects[n];
            if (!containsWeakPtr(sel, (CObjPtr)(obj)))
                continue;
            auto r = ConvertRectToFrame(obj->m_mouseBoundRect);
            if (!IsExposed(wxRect(r.m_x, r.m_y, r.m_width, r.m_height)))
                continue;
            obj->DrawSelectionMarkForDoc(doc, gc, rect);
        }
    }
    */
    //  Draw objects
    for (int n = 0; n < doc->m_objects.size(); n++) {
        auto &obj = doc->m_objects[n];
        auto r = ConvertRectToFrame(obj->m_mouseBoundRect);
        if (!IsExposed(wxRect(r.m_x, r.m_y, r.m_width, r.m_height)))
            continue;
        bool selected = containsWeakPtr(sel, CObjPtr(obj));
        if (!printing && selected)
            obj->DrawSelectionMarkForDoc(doc, gc, rect);
        obj->DrawForDoc(doc, gc, rect, printing, (!printing && selected));
    }
    //  Draw selection rect
    if (!printing && sel.size() > 0) {
        if (doc->m_selectionPara.v1.GetVectorLength() != 0.0) {
            DrawSelectionPara(gc, doc->m_selectionPara);
        }
    }    
    double w = doc->m_settings.marginWidth;
    auto toolSet = m_controller->CurrentToolSet();
    if (!printing && toolSet) {
        if (toolSet->GetType() == ToolSetType::Lasso) {
            auto lassoToolSet = static_cast<LassoToolSet *>(toolSet);
            auto &lassoPoints = lassoToolSet->m_lassoPoints;
            if (lassoPoints.size() > 0) {
                auto path = gc->CreatePath();
                path.MoveToPoint(lassoPoints[0]);
                for (int i = 1; i < lassoPoints.size(); i++) {
                    path.AddLineToPoint(lassoPoints[i]);
                }
                wxDash dashes[] = {4, 4};
                gc->SetPen(s_lassoBorderColor, 1.0/m_scale, 2, dashes);
                gc->SetBrush(*wxTheBrushList->FindOrCreateBrush(wxColour(255, 255, 128, 128)));
                gc->DrawPath(path, wxWINDING_RULE);
            }
        }
        auto mo = toolSet->m_mouseObject.lock();
        if (mo) {
            mo->DrawMouseMarkForDoc(doc, gc, rect);
        }
    }
}
