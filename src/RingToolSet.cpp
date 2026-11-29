#include "RingToolSet.h"
#include "Document.h"
#include "Controller.h"
#include "Canvas.h"

//  Set template atoms and bonds
void RingToolSet::SetTemplate(int ring, bool conjugated)
{
    if (ring < 3 || ring > 8)
        return;
    //  N-membered ring
    m_templateAtoms.clear();
    m_templateBonds.clear();
    double x0 = 0.0;
    double y0 = 0.0;
    for (int i = 0; i < ring; i++) {
        m_templateAtoms.push_back({ {x0, y0}, "" });
        int multi = 1;
        if (conjugated && (i + ring / 2) % 2 == 1)
            multi = 2;
        m_templateBonds.push_back({ i, (i + 1) % ring, multi });
        x0 += std::cos(i * 2.0 * PI / ring);
        y0 += std::sin(i * 2.0 * PI / ring);
    }
}

//  MouseDown: prepare creating a ring
//  The atoms and bonds are actually created when DoMouseDragging() is first called
void RingToolSet::DoMouseDown(wxMouseEvent &event, MyPoint2D pos)
{
    if (m_templateAtoms.size() == 0)
        return;
    if (!m_doc || !m_doc->m_controller)
        return;
    m_dragStartPos = pos;
    m_dragPos = pos;
    if (auto mo = m_mouseObject.lock()) {
        m_doc->m_controller->SetNeedsDisplay(mo->m_mouseBoundRect);
        m_mouseObject.reset();
    }
    if (m_doc->m_selection.size() > 0) {
        //  Clear selection and redraw
        m_doc->m_controller->SetNeedsDisplay(m_doc->m_selectionBoundRect);
        for (auto so: m_doc->m_selection) {
            if (auto sso = so.lock()) {
                m_doc->m_controller->SetNeedsDisplay(sso->m_mouseBoundRect);
            }
        }
        m_doc->ChangeSelection({});
    }
    //  Record the original number of objects
    m_originalNumObjects = m_doc->m_objects.size();
    //  Clear internal info
    m_temporaryAtoms.clear();
    m_atomCreated = 0;
    //  Set the first atom (may be an existing atom)
    auto a1 = m_doc->m_controller->FindAtomAtPos(pos).first;
    auto idx = findIndex(m_doc->m_objects, a1);
    if (a1 && idx != SIZE_MAX) {
        //  Existing atom
        m_temporaryAtoms.push_back(idx);
        m_mouseObject = a1;  //  Implicitly converted to weak_ptr
        //  Fake as if we start dragging from the atom position
        m_dragStartPos = static_cast<Atom *>(a1.get())->m_pos;
    } else {
        //  Otherwise, we create a new atom and mark it as the starting atom
        m_doc->GetUndoManager().SetUndoEnabled(false);
        wxString label = wxString::FromUTF8(m_templateAtoms[0].label);
        m_doc->CreateAnAtom(pos, label.wc_str());
        a1 = m_doc->m_objects.back();
        m_doc->GetUndoManager().SetUndoEnabled(true);
        m_temporaryAtoms.push_back(m_doc->m_objects.size() - 1);
        a1->UpdateBoundsForDoc(m_doc);
        m_doc->m_controller->SetNeedsDisplay(a1->m_mouseBoundRect);
        m_mouseObject = a1;
        m_atomCreated = 1;
    }
}

//  MouseDrag
void RingToolSet::DoMouseDragging(wxMouseEvent &event, MyPoint2D pos)
{
    if (m_templateAtoms.size() == 0 || m_temporaryAtoms.size() == 0)
        return;
    if (!m_doc || !m_doc->m_controller || !m_doc->m_controller->m_canvas)
        return;
    auto &objects = m_doc->m_objects;
    //  Temporarily disable undo
    m_doc->GetUndoManager().SetUndoEnabled(false);
    //  Update display of the last status
    for (int i: m_temporaryAtoms) {
        m_doc->m_controller->SetNeedsDisplay(objects[i]->m_mouseBoundRect);
    }
    for (int i: m_temporaryBonds) {
        m_doc->m_controller->SetNeedsDisplay(objects[i]->m_mouseBoundRect);
    }
    //  Remove temporary atoms and bonds
    std::vector<size_t> indicesToRemove;
    for (int i = objects.size() - 1; i >= m_originalNumObjects + m_atomCreated; i--) {
        indicesToRemove.push_back(i);
    }
    m_doc->RemoveObjectsAtIndices(indicesToRemove);
    //  Restore the bond status that have been modified last time
    for (int i = 0; i < m_temporaryBonds.size(); i++) {
        if (auto idx = m_temporaryBonds[i] < m_originalNumObjects) {
            m_doc->ModifyBondAttributes(objects[idx], m_saveBondAttrs[i]);
        }
    }
    //  Remove the info for the temporary atoms (but keep the storage)
    m_temporaryAtoms.resize(1);  //  Only keep the first atom
    m_temporaryBonds.resize(0);
    m_saveBondAttrs.resize(0);
    //  New drag position
    m_dragPos = pos;
    auto pos0 = m_dragStartPos;
    auto v = pos - pos0;
    //  Has mouse moved from the original position (3 pixels on canvas)?
    double scale = m_doc->m_controller->m_canvas->m_scale;
    double d = v.GetVectorLength();
    if (d * scale >= 3.0) {
        //  Handle fixed angle and length;
        auto &settings = m_doc->m_settings;
        if (settings.fixedAngle) {
            double an = (std::floor(std::atan2(v.m_y, v.m_x) / (PI / 12) + 12.5) - 12)
                * (PI / 12);
            if (settings.fixedLength)
                d = settings.bondLength;
            v = MyPoint2D(std::cos(an) * d, std::sin(an) * d);
        } else if (settings.fixedLength) {
            v = v * (settings.bondLength / d);
        }
        //  Create ring atoms
        for (int i = 1; i < m_templateAtoms.size(); i++) {
            auto [p, label] = m_templateAtoms[i];
            double x0 = pos0.m_x + p.m_x * v.m_x - p.m_y * v.m_y;
            double y0 = pos0.m_y + p.m_x * v.m_y + p.m_y * v.m_x;
            auto pos_i = MyPoint2D(x0, y0);
            auto a_i = m_doc->m_controller->FindAtomAtPos(pos_i).first;
            if (a_i) {
                //  Coincide with an existing atom
                auto idx = findIndex(objects, a_i);
                m_temporaryAtoms.push_back(idx);
            } else {
                //  Create a new atom (label is converted to a wide string)
                m_doc->CreateAnAtom(pos_i, wxString::FromUTF8(label).wc_str());
                m_temporaryAtoms.push_back(objects.size() - 1);
            }
        }
        //  Create ring bonds
        for (int i = 0; i < m_templateBonds.size(); i++) {
            auto [a1, a2, multi] = m_templateBonds[i];
            auto idx1 = m_temporaryAtoms[a1];
            auto idx2 = m_temporaryAtoms[a2];
            auto o1 = objects[idx1];
            auto o2 = objects[idx2];
            auto b = m_doc->FindBondBetweenAtoms(o1, o2);
            if (b) {
                //  Already existing bond
                auto idx = findIndex(objects, b);
                m_temporaryBonds.push_back(idx);
                //  Save bond attr for restore
                //  (not used at present; in case bond attr is modified at this stage)
                auto attr = static_cast<Bond *>(b.get())->m_attr;
                attr.m_flags = (BondAttr::Flags)
                    (BondAttr::Flags::HasAlign | BondAttr::Flags::HasMulti);
                m_saveBondAttrs.push_back(attr);
            } else {
                //  Create a new bond
                m_doc->CreateABond(o1, o2);
                m_temporaryBonds.push_back(objects.size() - 1);
                m_saveBondAttrs.push_back({});
            }
        }
    }
    m_doc->GetUndoManager().SetUndoEnabled(true);
}

//  MouseUp
void RingToolSet::DoMouseUp(wxMouseEvent &event, MyPoint2D pos)
{
    if (!m_doc || !m_doc->m_controller)
        return;
    if (m_temporaryAtoms.size() == 1 && m_atomCreated == 1) {
        //  A new atom has been created on MouseDown but no new ring was created
        //  Remove the created atom (without undo) and restore the state before MouseDown
        m_doc->RemoveAnObjectAtIndex(m_doc->m_objects.size() - 1, false);
    } else if (m_doc->m_objects.size() > m_originalNumObjects) {
        //  The document has been already modified as expected.
        //  All we need to do is register undo properly
        //  Restore the bond status that have been modified
        for (int i = 0; i < m_temporaryBonds.size(); i++) {
            if (auto idx = m_temporaryBonds[i] < m_originalNumObjects) {
                m_doc->GetUndoManager().RegisterUndo(
                    [ doc = m_doc, idx, attr = std::move(m_saveBondAttrs[i]) ]()
                    { doc->ModifyBondAttributes(doc->m_objects[idx], attr); });
            }
        }
        //  Remove temporary atoms and bonds
        std::vector<size_t> indicesToRemove;
        for (int i = m_doc->m_objects.size() - 1; i >= m_originalNumObjects; i--) {
            indicesToRemove.push_back(i);
        }
        m_doc->GetUndoManager().RegisterUndo(
            [doc = m_doc, indices = std::move(indicesToRemove)]()
            { doc->RemoveObjectsAtIndices(indices); });
    }
    m_dragPos = MyPoint2D();
    m_dragStartPos = MyPoint2D();
    m_temporaryAtoms.clear();
    m_temporaryBonds.clear();
    m_saveBondAttrs.clear();
}

void RingToolSet::SetIndexValueFromPopup(int indexValue)
{
    if (indexValue >= 0 || indexValue < 6) {
        SetTemplate(indexValue + 3);
    }
}
