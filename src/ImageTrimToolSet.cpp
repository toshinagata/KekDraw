#include "ImageTrimToolSet.h"

#include <algorithm>
#include <cmath>

#include "MyApp.h"
#include "Controller.h"
#include "Document.h"
#include "Canvas.h"

wxCursor ImageTrimToolSet::s_trimHorizontalCursor;
wxCursor ImageTrimToolSet::s_trimVerticalCursor;
wxCursor ImageTrimToolSet::s_trimNorthWestCursor;
wxCursor ImageTrimToolSet::s_trimNorthEastCursor;

ImageTrimToolSet::ImageTrimToolSet(Document* doc, std::shared_ptr<Image> image)
    : ToolSet(doc), m_image(std::move(image))
{
    if (m_image) {
        m_originalX = m_image->m_trimX;
        m_originalY = m_image->m_trimY;
        m_originalWidth = m_image->m_trimWidth;
        m_originalHeight = m_image->m_trimHeight;
    }
}

wxCursor ImageTrimToolSet::GetCursor()
{
    if (!s_trimHorizontalCursor.IsOk()) {
        wxImage image;
        wxString dir = MyApp::GetResourceDir() + "/images/";
        image = wxImage(dir + "trim_horizontal16.png", wxBITMAP_TYPE_PNG);
        image.SetOption(wxIMAGE_OPTION_CUR_HOTSPOT_X, 8);
        image.SetOption(wxIMAGE_OPTION_CUR_HOTSPOT_Y, 8);
        ImageTrimToolSet::s_trimHorizontalCursor = wxCursor(image);
        image = wxImage(dir + "trim_vertical16.png", wxBITMAP_TYPE_PNG);
        image.SetOption(wxIMAGE_OPTION_CUR_HOTSPOT_X, 8);
        image.SetOption(wxIMAGE_OPTION_CUR_HOTSPOT_Y, 8);
        ImageTrimToolSet::s_trimVerticalCursor = wxCursor(image);
        image = wxImage(dir + "trim_northwest16.png", wxBITMAP_TYPE_PNG);
        image.SetOption(wxIMAGE_OPTION_CUR_HOTSPOT_X, 8);
        image.SetOption(wxIMAGE_OPTION_CUR_HOTSPOT_Y, 8);
        ImageTrimToolSet::s_trimNorthWestCursor = wxCursor(image);
        image = wxImage(dir + "trim_northeast16.png", wxBITMAP_TYPE_PNG);
        image.SetOption(wxIMAGE_OPTION_CUR_HOTSPOT_X, 8);
        image.SetOption(wxIMAGE_OPTION_CUR_HOTSPOT_Y, 8);
        ImageTrimToolSet::s_trimNorthEastCursor = wxCursor(image);
    }
    if (m_mouseObjectHit > 0) {
        const auto &para = m_image->m_para;
        MyPoint2D v{0, 0};  //  Direction from the center to the hit handle
        switch (m_mouseObjectHit) {
            case HIT_TOP_LEFT:
            case HIT_BOTTOM_RIGHT:
                v = para.v1 - para.v2;
                break;
            case HIT_TOP_CENTER:
            case HIT_BOTTOM_CENTER:
                v = para.v1;
                break;
            case HIT_TOP_RIGHT:
            case HIT_BOTTOM_LEFT:
                v = para.v1 + para.v2;
                break;
            case HIT_MIDDLE_RIGHT:
            case HIT_MIDDLE_LEFT:
                v = para.v2;
                break;
            default:
                break;
        }
        if (v.m_x != 0.0 || v.m_y != 0.0) {
            double angle = std::atan2(v.m_y, v.m_x);
            int i = (int)(std::floor(angle * 4 / PI + 4.5)) % 4;
            if (i == 0)
                return s_trimVerticalCursor;
            else if (i == 1)
                return s_trimNorthEastCursor;
            else if (i == 2)
                return s_trimHorizontalCursor;
            else
                return s_trimNorthWestCursor;
        }
    }
    return wxCursor(wxCURSOR_CROSS);
}

bool ImageTrimToolSet::HasChangedCrop() const
{
    return m_image && (m_image->m_trimX != m_originalX ||
        m_image->m_trimY != m_originalY || m_image->m_trimWidth != m_originalWidth ||
        m_image->m_trimHeight != m_originalHeight);
}

void ImageTrimToolSet::RestoreOriginalCrop()
{
    if (!m_image) return;
    m_image->m_trimX = m_originalX;
    m_image->m_trimY = m_originalY;
    m_image->m_trimWidth = m_originalWidth;
    m_image->m_trimHeight = m_originalHeight;
    m_image->UpdateBoundsForDoc(m_doc);
}

bool ImageTrimToolSet::ImagePoint(MyPoint2D docPoint, MyPoint2D* imagePoint) const
{
    if (!m_image || !imagePoint)
        return false;
    const auto& para = m_image->m_para;
    const double determinant = para.v1.GetCrossProduct(para.v2);
    if (std::abs(determinant) < 1e-14)
        return false;
    const MyPoint2D delta = docPoint - para.o;
    imagePoint->m_x = delta.GetCrossProduct(para.v2) / determinant * m_image->GetImageWidth();
    imagePoint->m_y = para.v1.GetCrossProduct(delta) / determinant * m_image->GetImageHeight();
    return true;
}

void ImageTrimToolSet::DoMouseDown(wxMouseEvent& event, MyPoint2D pos)
{
    if (m_mouseObject.lock() != m_image || m_mouseObjectHit == HIT_NONE)
        return;
    ToolSet::DoMouseDown(event, pos);
    m_dragging = ImagePoint(pos, &m_startPixel);
    m_hasDragged = false;
}

void ImageTrimToolSet::UpdateCrop(MyPoint2D docPoint)
{
    MyPoint2D current;
    if (!m_dragging || !ImagePoint(docPoint, &current))
        return;
    const double width = m_image->GetImageWidth();
    const double height = m_image->GetImageHeight();
    int rX, rY;
    if (m_mouseObjectHit == HIT_TOP_LEFT) {
        rX = 0; rY = 0;
    } else if (m_mouseObjectHit == HIT_TOP_CENTER) {
        rX = 1; rY = 0;
    } else if (m_mouseObjectHit == HIT_TOP_RIGHT) {
        rX = 2; rY = 0;
    } else if (m_mouseObjectHit == HIT_MIDDLE_RIGHT) {
        rX = 2; rY = 1;
    } else if (m_mouseObjectHit == HIT_BOTTOM_RIGHT) {
        rX = 2; rY = 2;
    } else if (m_mouseObjectHit == HIT_BOTTOM_CENTER) {
        rX = 1; rY = 2;
    } else if (m_mouseObjectHit == HIT_BOTTOM_LEFT) {
        rX = 0; rY = 2;
    } else if (m_mouseObjectHit == HIT_MIDDLE_LEFT) {
        rX = 0; rY = 1;
    } else return;
    if (rX == 0) {
        double x1 = m_image->m_trimX + m_image->m_trimWidth;
        m_image->m_trimX = std::clamp(current.m_x,
            0.0, x1 - 1.0);
        m_image->m_trimWidth = x1 - m_image->m_trimX;
    } else if (rX == 2) {
        m_image->m_trimWidth = std::clamp(current.m_x - m_image->m_trimX,
            1.0, width - m_image->m_trimX);
    }
    if (rY == 0) {
        double y1 = m_image->m_trimY + m_image->m_trimHeight;
        m_image->m_trimY = std::clamp(current.m_y,
            0.0, y1 - 1.0);
        m_image->m_trimHeight = y1 - m_image->m_trimY;
    } else if (rY == 2) {
        m_image->m_trimHeight = std::clamp(current.m_y - m_image->m_trimY,
            1.0, height - m_image->m_trimY);
    }
    if (m_doc && m_doc->m_controller) {
        m_image->UpdateBoundsForDoc(m_doc);
        m_doc->RecalcSelectionRect();
        m_doc->m_controller->SetNeedsDisplay();
        m_doc->m_controller->UpdateObjectInfo(true);
    }
}

void ImageTrimToolSet::DoMouseDragging(wxMouseEvent& event, MyPoint2D pos)
{
    double scale = (m_doc && m_doc->m_controller && m_doc->m_controller->m_canvas ?
        m_doc->m_controller->m_canvas->m_scale : 1.0);
    ToolSet::DoMouseDragging(event, pos);
    if (m_dragging) {
        MyPoint2D current;
        if (std::abs(pos.m_x - m_dragStartPos.m_x) + 
            std::abs(pos.m_y - m_dragStartPos.m_y) > 1.0 / scale) {
            m_hasDragged = true;
            UpdateCrop(pos);
        }
    }
}

void ImageTrimToolSet::DoMouseUp(wxMouseEvent& event, MyPoint2D pos)
{
    if (m_hasDragged)
        UpdateCrop(pos);
    m_dragging = false;
    m_hasDragged = false;
}

void ImageTrimToolSet::DoKey(wxKeyEvent& event)
{
    if (!m_doc || !m_doc->m_controller) {
        event.Skip();
        return;
    }
    if (event.GetKeyCode() == WXK_ESCAPE) {
        m_doc->m_controller->FinishImageTrim(false);
    } else if (event.GetKeyCode() == WXK_RETURN || event.GetKeyCode() == WXK_NUMPAD_ENTER) {
        m_doc->m_controller->FinishImageTrim(true);
    } else {
        event.Skip();
    }
}

void ImageTrimToolSet::CleanUp()
{
    if (m_doc && m_doc->m_controller)
        m_doc->m_controller->FinishImageTrim(true);
}
