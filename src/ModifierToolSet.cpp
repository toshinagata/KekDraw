#include "ModifierToolSet.h"
#include "Document.h"
#include "Controller.h"
#include "Canvas.h"

//  MouseDown: create a new modifier
void ModifierToolSet::DoMouseDown(wxMouseEvent &event, MyPoint2D pos)
{
    if (!m_doc || !m_doc->m_controller || !m_doc->m_controller->m_canvas)
        return;
    m_dragStartPos = pos;
    m_dragPos = MyPoint2D::Invalid;
    m_shiftDown = event.ShiftDown();
    if (auto m = m_mouseObject.lock()) {
        m_doc->m_controller->SetNeedsDisplay(m->m_mouseBoundRect);
        m_mouseObject.reset();
    }
    //  Clear selection (redraw is invoked inside ChangeSelection)
    m_doc->ChangeSelection({});
    //  Record the original number of objects (for canceling operation)
    m_originalObjectCount = m_doc->m_objects.size();

    //  Create a (temporary) new object
    m_doc->GetUndoManager().SetUndoEnabled(false);
    auto modifier = std::make_shared<Modifier>();
    modifier->m_pos = pos;
    modifier->SetModifierIndexForDoc(m_doc, m_index); // UpdateBoundsForDoc is called here
    m_doc->InsertAnObjectAtIndex(std::move(modifier), m_originalObjectCount, false);
    m_doc->GetUndoManager().SetUndoEnabled(true);
}

//  MouseDrag
void ModifierToolSet::DoMouseDragging(wxMouseEvent &event, MyPoint2D pos)
{
    if (!m_doc || !m_doc->m_controller)
        return;
    auto modifier = m_doc->m_objects[m_originalObjectCount];
    if (!modifier || modifier->GetType() != ObjectType::Modifier)
        return;  //  Safety check
    Modifier *mp = static_cast<Modifier *>(modifier.get());
    m_doc->GetUndoManager().SetUndoEnabled(false);
    //  Update display of the last status
    m_doc->m_controller->SetNeedsDisplay(mp->m_mouseBoundRect);
    //  New drag position
    m_dragPos = pos;
    //  Calculate the new position or direction
    PointPair newPair = { mp->m_pos, mp->m_xaxis };
    auto &apos = m_dragStartPos;
    auto v = pos - apos;
    auto d = v.GetVectorLength();
    if (m_shiftDown) {
        //  Rotate the object: (pos - apos) to be the xaxis
        auto an = std::atan2(v.m_y, v.m_x);
        if (m_doc->m_settings.fixedAngle) {
            //  Handle fixed angle settings
            an = (std::floor(an / (PI / 12) + 12.5) - 12) * (PI / 12);
        }
        newPair.second = MyPoint2D{std::cos(an), std::sin(an)};
        mp->RestorePositionInDoc(m_doc, newPair);
        mp->UpdateBoundsForDoc(m_doc);
        m_doc->m_controller->SetNeedsDisplay(mp->m_mouseBoundRect);
    } else {
        //  Drag the object
        newPair.first = pos;
        mp->RestorePositionInDoc(m_doc, newPair);
        mp->UpdateBoundsForDoc(m_doc);
        m_doc->m_controller->SetNeedsDisplay(mp->m_mouseBoundRect);
    }
    if (m_shiftDown != event.ShiftDown()) {
        //  shift key status changed: update the drag start position
        m_dragStartPos = pos;
        m_shiftDown = event.ShiftDown();
    }
    m_mouseObject = (CObjPtr)(modifier);
    m_doc->GetUndoManager().SetUndoEnabled(true);
}

//  MouseUp: end dragging, and create a new arrow
void ModifierToolSet::DoMouseUp(wxMouseEvent &event, MyPoint2D pos)
{
    if (!m_doc || !m_doc->m_controller || !m_doc->m_controller->m_canvas)
        return;
    auto modifier = m_doc->m_objects[m_originalObjectCount];
    if (!modifier || modifier->GetType() != ObjectType::Modifier)
        return;  //  Safety check
    Modifier *mp = static_cast<Modifier *>(modifier.get());
    //  Register undo operation
    m_doc->GetUndoManager().RegisterUndo([doc = m_doc, idx = m_originalObjectCount]()
        { doc->RemoveAnObjectAtIndex(idx); });
    //  Clear the internal info
    m_dragStartPos = MyPoint2D::Invalid;
    m_dragPos = MyPoint2D::Invalid;
    m_originalObjectCount = 0;
    m_mouseObject.reset();
    m_doc->m_controller->SetNeedsDisplay();
}

void ModifierToolSet::SetIndexValueFromPopup(int indexValue)
{
    if (indexValue >= 0 && indexValue < Document::NumberOfModifiers())
        m_index = indexValue;
}
