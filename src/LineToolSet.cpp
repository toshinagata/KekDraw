#include "LineToolSet.h"
#include "Document.h"
#include "Controller.h"
#include "Canvas.h"

wxCursor LineToolSet::GetCursor()
{
    if (auto ap = lockAsLine(m_mouseObject)) {
        switch (m_mouseObjectHit) {
            case 2:
            case 3:
                return wxCursor(wxCURSOR_HAND);
            default:
                break;
        }
    }
    return wxCursor(wxCURSOR_PENCIL);
}

//  MouseDown: prepare creating a line or modify an existing line
void LineToolSet::DoMouseDown(wxMouseEvent &event, MyPoint2D pos)
{
    if (!m_doc || !m_doc->m_controller || !m_doc->m_controller->m_canvas)
        return;
    //  Clear selection (redraw is invoked inside ChangeSelection)
    m_doc->ChangeSelection({});
    m_dragStartPos = pos;
    m_dragPos = MyPoint2D::Invalid;
    auto line = lockAsLine(m_mouseObject);
    if (line && m_mouseObjectHit >= 2) {
        //  Drag the modifying handle
        m_draggingHandle = m_mouseObjectHit;
        m_originalPos1 = line->m_pos1;
        m_originalPos2 = line->m_pos2;
    } else {
        m_draggingHandle = 0;
        if (auto m = m_mouseObject.lock()) {
            m_doc->m_controller->SetNeedsDisplay(m->m_mouseBoundRect);
            m_mouseObject.reset();
        }
        //  Record the original number of objects (for canceling operation)
        m_originalObjectCount = m_doc->m_objects.size();

        //  Create a (temporary) new object
        m_doc->GetUndoManager().SetUndoEnabled(false);
        auto line = std::make_shared<Line>(pos, pos, m_width);
        line->m_startMarker.index = m_startMarkerIndex;
        line->m_endMarker.index = m_endMarkerIndex;
        m_doc->InsertAnObjectAtIndex(std::move(line), m_originalObjectCount, false);
        m_doc->GetUndoManager().SetUndoEnabled(true);
    }
}

//  MouseDrag
void LineToolSet::DoMouseDragging(wxMouseEvent &event, MyPoint2D pos)
{
    if (!m_doc || !m_doc->m_controller)
        return;
    if (m_draggingHandle >= 2) {
        auto line = lockAsLine(m_mouseObject);
        if (line) {
            m_doc->m_controller->SetNeedsDisplay(line->m_mouseBoundRect);
            if (m_draggingHandle == 2)
                line->m_pos1 = pos;
            else
                line->m_pos2 = pos;
            line->UpdateBoundsForDoc(m_doc);
            m_doc->m_controller->SetNeedsDisplay(line->m_mouseBoundRect);
        }
    } else {
        auto line = m_doc->m_objects[m_originalObjectCount];
        if (!line || line->GetType() != ObjectType::Line)
            return;  //  Safety check
        Line *lp = static_cast<Line *>(line.get());
        m_doc->GetUndoManager().SetUndoEnabled(false);
        //  Update display of the last status
        m_doc->m_controller->SetNeedsDisplay(lp->m_mouseBoundRect);
        //  New drag position
        m_dragPos = pos;
        //  Handle fixed angle settings
        auto &apos = m_dragStartPos;
        auto v = pos - apos;
        auto d = v.GetVectorLength();
        if (d > 0.1) {
            if (m_doc->m_settings.fixedAngle) {
                auto an = (std::floor(std::atan2(v.m_y, v.m_x) / (PI / 12) + 12.5) - 12) * (PI / 12);
                pos.m_x = apos.m_x + std::cos(an) * d;
                pos.m_y = apos.m_y + std::sin(an) * d;
            }
            lp->ModifyPointsForDoc(m_doc, MyPoint2D::Invalid, pos);
            lp->UpdateBoundsForDoc(m_doc);
            m_doc->m_controller->SetNeedsDisplay(lp->m_mouseBoundRect);
            m_mouseObject = (CObjPtr)(line);
            m_doc->GetUndoManager().SetUndoEnabled(true);
        }
    }
}

//  MouseUp: end dragging, and create a new arrow
void LineToolSet::DoMouseUp(wxMouseEvent &event, MyPoint2D pos)
{
    if (!m_doc || !m_doc->m_controller || !m_doc->m_controller->m_canvas)
        return;
    if (m_draggingHandle >= 2) {
        if (auto line = lockAsLine(m_mouseObject)) {
            //  Register undo operation
            PosInfo opos = PointPair(m_originalPos1, m_originalPos2);
            m_doc->GetUndoManager().RegisterUndo(
                [doc = m_doc, line, opos = std::move(opos)]
                { line->RestorePositionInDoc(doc, opos); });
        }
        m_draggingHandle = 0;
    } else {
        auto line = m_doc->m_objects[m_originalObjectCount];
        if (!line || line->GetType() != ObjectType::Line)
            return;  //  Safety check
        Line *lp = static_cast<Line *>(line.get());
        m_doc->m_controller->SetNeedsDisplay(lp->m_mouseBoundRect);
        //  If the two points are too close, then cancel this drawing.
        auto d = (pos - m_dragStartPos).GetVectorLength();
        if (d < 4.0 / m_doc->m_controller->m_canvas->m_scaleDIP) {
            m_doc->GetUndoManager().SetUndoEnabled(false);
            m_doc->RemoveAnObjectAtIndex(m_originalObjectCount);
            m_doc->GetUndoManager().SetUndoEnabled(true);
        } else {
            //  Register undo operation
            m_doc->GetUndoManager().RegisterUndo([doc = m_doc, idx = m_originalObjectCount]()
                { doc->RemoveAnObjectAtIndex(idx); });
        }
    }
    //  Clear the internal info
    m_dragStartPos = MyPoint2D::Invalid;
    m_dragPos = MyPoint2D::Invalid;
    m_originalObjectCount = 0;
    m_mouseObject.reset();
}

void LineToolSet::SetIndexValueFromPopup(int indexValue)
{
    static const std::vector<std::pair<int, int>> s_markerIndices = {
        {-1, 0}, {-1, 1}, {-1, 2}, {0, 0}
    };
    if (indexValue >= 0 && indexValue < s_markerIndices.size()) {
        m_startMarkerIndex = s_markerIndices[indexValue].first;
        m_endMarkerIndex = s_markerIndices[indexValue].second;
    }
}
