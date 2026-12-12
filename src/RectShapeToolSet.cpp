#include "RectShapeToolSet.h"

#include <algorithm>
#include <cmath>

#include "Canvas.h"
#include "Controller.h"
#include "Document.h"

wxCursor RectShapeToolSet::GetCursor()
{
    if (m_mouseObjectHit == 2 || m_mouseObjectHit == 3)
        return wxCursor(wxCURSOR_HAND);
    return wxCursor(wxCURSOR_PENCIL);
}

void RectShapeToolSet::SetIndexValueFromPopup(int indexValue)
{
    m_isEllipse = (indexValue == 1);
}

void RectShapeToolSet::DoMouseDown(wxMouseEvent& event, MyPoint2D pos)
{
    if (!m_doc || !m_doc->m_controller || !m_doc->m_controller->m_canvas)
        return;
    m_doc->ChangeSelection({});
    m_dragStartPos = pos;
    m_dragPos = pos;
    m_draggingHandle = 0;

    auto shape = lockAsRectShape(m_mouseObject);
    if (shape && (m_mouseObjectHit == 2 || m_mouseObjectHit == 3) && !shape->m_isEllipse) {
        m_draggingHandle = m_mouseObjectHit;
        m_originalRoundX = shape->m_roundX;
        m_originalRoundY = shape->m_roundY;
        return;
    }

    if (auto old = m_mouseObject.lock())
        m_doc->m_controller->SetNeedsDisplay(old->m_mouseBoundRect);
    m_mouseObject.reset();
    m_mouseObjectHit = 0;
    m_originalObjectCount = m_doc->m_objects.size();

    m_doc->GetUndoManager().SetUndoEnabled(false);
    auto newShape = std::make_shared<RectShape>();
    newShape->m_para = {pos, {0.0, 0.0}, {0.0, 0.0}};
    newShape->m_isEllipse = m_isEllipse;
    newShape->m_width = m_width;
    m_doc->InsertAnObjectAtIndex(newShape, m_originalObjectCount, false);
    m_doc->GetUndoManager().SetUndoEnabled(true);
    m_mouseObject = newShape;
}

void RectShapeToolSet::DoMouseDragging(wxMouseEvent& event, MyPoint2D pos)
{
    if (!m_doc || !m_doc->m_controller)
        return;
    auto shape = lockAsRectShape(m_mouseObject);
    bool shiftDown = event.ShiftDown();
    if (m_draggingHandle == 2 || m_draggingHandle == 3) {
        if (!shape)
            return;
        m_doc->m_controller->SetNeedsDisplay(shape->m_mouseBoundRect);
        const MyPoint2D axis = m_draggingHandle == 2 ? shape->m_para.v1 : shape->m_para.v2;
        double axisLength = shape->m_para.v1.GetVectorLength();
        double axisLength2 = shape->m_para.v2.GetVectorLength();
        if (m_draggingHandle == 3)
            std::swap(axisLength, axisLength2);
        if (axisLength > 1e-10) {
            const MyPoint2D unit = axis / axisLength;
            const double distance = std::max(0.0, (pos - shape->m_para.o).GetDotProduct(unit));
            if (m_draggingHandle == 2) {
                shape->m_roundX = std::clamp(distance, 0.0, axisLength * 0.5);
                if (!shiftDown)
                    shape->m_roundY = std::clamp(distance, 0.0, axisLength2 * 0.5);
            } else {
                shape->m_roundY = std::clamp(distance, 0.0, axisLength * 0.5);
                if (!shiftDown)
                    shape->m_roundX = std::clamp(distance, 0.0, axisLength2 * 0.5);
            }
            shape->UpdateBoundsForDoc(m_doc);
        }
        m_doc->m_controller->SetNeedsDisplay(shape->m_mouseBoundRect);
        return;
    }

    if (!shape || m_originalObjectCount >= m_doc->m_objects.size())
        return;
    const MyPoint2D oldOrigin = shape->m_para.o;
    const MyPoint2D oldV1 = shape->m_para.v1;
    const MyPoint2D oldV2 = shape->m_para.v2;
    m_doc->m_controller->SetNeedsDisplay(shape->m_mouseBoundRect);
    const double left = std::min(m_dragStartPos.m_x, pos.m_x);
    const double top = std::min(m_dragStartPos.m_y, pos.m_y);
    shape->m_para = {MyPoint2D{left, top},
        MyPoint2D{std::abs(pos.m_x - m_dragStartPos.m_x), 0.0},
        MyPoint2D{0.0, std::abs(pos.m_y - m_dragStartPos.m_y)}};
    shape->UpdateBoundsForDoc(m_doc);
    if (shape->m_para.o != oldOrigin || shape->m_para.v1 != oldV1 || shape->m_para.v2 != oldV2)
        m_doc->m_controller->SetNeedsDisplay(shape->m_mouseBoundRect);
    m_dragPos = pos;
}

void RectShapeToolSet::DoMouseUp(wxMouseEvent& event, MyPoint2D pos)
{
    if (!m_doc || !m_doc->m_controller || !m_doc->m_controller->m_canvas)
        return;
    auto shape = lockAsRectShape(m_mouseObject);
    if (m_draggingHandle == 2 || m_draggingHandle == 3) {
        if (shape && (shape->m_roundX != m_originalRoundX || shape->m_roundY != m_originalRoundY)) {
            m_doc->GetUndoManager().RegisterUndo([shape, doc = m_doc,
                roundX = m_originalRoundX, roundY = m_originalRoundY]() {
                    shape->ModifyRoundCornerForDoc(doc, roundX, roundY);
                });
        }
        m_draggingHandle = 0;
        return;
    }

    if (!shape || m_originalObjectCount >= m_doc->m_objects.size())
        return;
    const double threshold = 4.0 / m_doc->m_controller->m_canvas->m_scaleDIP;
    const bool valid = std::abs(pos.m_x - m_dragStartPos.m_x) >= threshold &&
        std::abs(pos.m_y - m_dragStartPos.m_y) >= threshold;
    m_doc->m_controller->SetNeedsDisplay(shape->m_mouseBoundRect);
    if (!valid) {
        m_doc->GetUndoManager().SetUndoEnabled(false);
        m_doc->RemoveAnObjectAtIndex(m_originalObjectCount, false);
        m_doc->GetUndoManager().SetUndoEnabled(true);
    } else {
        m_doc->GetUndoManager().RegisterUndo([doc = m_doc, index = m_originalObjectCount]() {
            doc->RemoveAnObjectAtIndex(index);
        });
    }
    m_originalObjectCount = 0;
    m_mouseObject.reset();
    m_mouseObjectHit = 0;
}