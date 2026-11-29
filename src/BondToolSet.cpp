#include "BondToolSet.h"
#include "Document.h"
#include "Controller.h"
#include "Atom.h"

//  MouseDown: prepare creating a bond
//  The bond is actually created when DoMouseDragging() is first called
void BondToolSet::DoMouseDown(wxMouseEvent &event, MyPoint2D pos)
{
    if (!m_doc || !m_doc->m_controller)
        return;
    m_dragStartPos = pos;
    m_clickOnBond = false;
    if (auto m = m_mouseObject.lock()) {
        m_doc->m_controller->SetNeedsDisplay(m->m_mouseBoundRect);
        m_mouseObject.reset();
    }
    if (m_doc->m_selection.size() > 0) {
        //  Clear selection and redraw
        m_doc->m_controller->SetNeedsDisplay(m_doc->m_selectionBoundRect);
        for (auto ap: m_doc->m_selection) {
            if (auto a = ap.lock()) {
                m_doc->m_controller->SetNeedsDisplay(a->m_mouseBoundRect);
            }
        }
        m_doc->ChangeSelection({});
    }
    //  Record the original number of objects (for canceling operation)
    m_originalNumObjects = m_doc->m_objects.size();
    //  Are we on an existing atom?
    auto a1 = m_doc->m_controller->FindAtomAtPos(pos).first;
    if (a1) {
        //  If yes, then we mark it as the starting atom
        m_mouseObject = a1;  //  Implicitly converted to weak_ptr
        //  Fake as if we start dragging from the atom position
        m_dragStartPos = static_cast<Atom *>(a1.get())->m_pos;
    } else {
        //  Are we on an existing bond?
        auto b1 = m_doc->m_controller->FindBondAtPos(pos).first;
        if (b1) {
            m_modifyBond = b1;  //  Implicitly converted to weak_ptr
            m_clickOnBond = true;
            //  Save the original bond status
            Bond *bp = static_cast<Bond *>(b1.get());
            m_originalBondStatus = bp->m_attr;
            m_originalBondStatus.m_flags = BondAttr::Flags::HasAll;
        } else {
            //  Otherwise, we create a new atom and mark it as the starting atom
            m_doc->GetUndoManager().SetUndoEnabled(false);
            m_doc->CreateAnAtom(pos);
            a1 = m_doc->m_objects.back();
            m_doc->GetUndoManager().SetUndoEnabled(true);
        }
    }
    if (a1) {
        //  Show the starting atom
        m_startAtom = a1; //  Implicitly converted to weak_ptr
        m_doc->m_controller->SetNeedsDisplay(a1->m_mouseBoundRect);
        m_endAtom.reset();
        m_modifyBond.reset();
    } else {
        m_startAtom.reset();
        m_endAtom.reset();
    }
}

//  MouseDrag
//  Four operation modes are possible.
//  (1) No new bond is created (i.e. the dragging position is too close to the existing atom).
//  (2) A new bond is created between the starting atom and the mouse position.
//  (3) A new bond is created between the starting atom and an existing atom.
//  (4) The bond order of the bond between the starting atom and an existing atom is changed.
//  In the case of (1) to (3), the starting atom may be a newly created one of an existing one.
//  In the case of (4), the starting atom must be an existing one.
void BondToolSet::DoMouseDragging(wxMouseEvent &event, MyPoint2D pos)
{
    if (!m_doc || !m_doc->m_controller)
        return;
    //  If clicked on bond, then do nothing until mouse release
    if (m_clickOnBond)
        return;  
    size_t startAtomIdx = SIZE_MAX;
    size_t endAtomIdx = SIZE_MAX;
    size_t modifyBondIdx = SIZE_MAX;
    //  Temporarily disable undo
    m_doc->GetUndoManager().SetUndoEnabled(false);
    //  Update display of the last status
    auto startAtom = m_startAtom.lock();
    if (startAtom) {
        m_doc->m_controller->SetNeedsDisplay(startAtom->m_mouseBoundRect);
        startAtomIdx = findIndex(m_doc->m_objects, startAtom);
    }
    if (auto a = m_endAtom.lock()) {
        m_doc->m_controller->SetNeedsDisplay(a->m_mouseBoundRect);
        endAtomIdx = findIndex(m_doc->m_objects, a);
    }
    if (auto b = m_modifyBond.lock()) {
        m_doc->m_controller->SetNeedsDisplay(b->m_mouseBoundRect);
        modifyBondIdx = findIndex(m_doc->m_objects, b);
    }
    //  Cancel the last operation
    if (modifyBondIdx != SIZE_MAX) {
        if (modifyBondIdx >= m_originalNumObjects) {
            m_doc->RemoveAnObjectAtIndex(modifyBondIdx);
        } else {
            auto b = lockAsBond(m_modifyBond);
            b->m_attr.m_style = m_originalBondStatus.m_style;
            b->m_attr.m_multi = m_originalBondStatus.m_multi;
            b->m_attr.m_align = m_originalBondStatus.m_align;
        }
    }
    if (endAtomIdx != SIZE_MAX && startAtomIdx != endAtomIdx
        && endAtomIdx >= m_originalNumObjects) {
        m_doc->RemoveAnObjectAtIndex(endAtomIdx);
    }
    m_modifyBond.reset();
    m_endAtom.reset();
    //  New drag position
    m_dragPos = pos;

    //  Handle 'fixed length' and 'fixed angle' options
    auto fpos = pos;
    auto apos = static_cast<Atom *>(startAtom.get())->m_pos;
    auto v = pos - apos;
    auto d = v.GetVectorLength();
    if (d > 0.1) {
        if (m_doc->m_settings.fixedAngle) {
            auto an = (std::floor(std::atan2(v.m_y, v.m_x) / (PI / 12) + 12.5) - 12) * (PI / 12);
            if (m_doc->m_settings.fixedLength) {
                d = m_doc->m_settings.bondLength;
            }
            fpos = MyPoint2D(apos.m_x + std::cos(an) * d, apos.m_y + std::sin(an) * d);
        } else if (m_doc->m_settings.fixedLength) {
            fpos = apos + v * (m_doc->m_settings.bondLength / d);
        }
    }

    //  Are we on an existing atom (including newly created one)?
    //  If pos has no atom, then check for fpos
    auto a1 = m_doc->m_controller->FindAtomAtPos(pos).first;
    CObjSPtr b1;
    int mode = 0;
    if (!a1)
        a1 = m_doc->m_controller->FindAtomAtPos(fpos).first;
    if (!a1)
        mode = 2;
    else if (a1 == startAtom)
        mode = 1;
    else {
        b1 = m_doc->FindBondBetweenAtoms(m_startAtom, a1);
        if (!b1)
            mode = 3;
        else
            mode = 4;
    }
    CObjSPtr endAtom;
    if (mode == 1) {
        //  Do nothing
        m_endAtom = m_startAtom;
        endAtom = a1;
    } else if (mode == 2) {
        //  Create a new atom and a new bond
        m_doc->CreateAnAtom(fpos);
        endAtom = m_doc->m_objects.back();
        m_endAtom = endAtom;       //  Implicitly converted to weak_ptr
        endAtomIdx = m_doc->m_objects.size() - 1;
        m_doc->CreateABond(m_startAtom, m_endAtom);
        auto modifyBond = m_doc->m_objects.back();
        m_modifyBond = modifyBond; //  Implicitly converted to weak_ptr
        modifyBondIdx = m_doc->m_objects.size() - 1;
        //  Set bond style
        (static_cast<Bond *>(modifyBond.get()))->m_attr.m_style = m_style;
    } else if (mode == 3) {
        //  Create a new bond between the start atom and the target atom
        endAtom = a1;
        m_endAtom = endAtom;  //  Implicitly converted to weak_ptr
        endAtomIdx = findIndex(m_doc->m_objects, endAtom);
        m_doc->CreateABond(m_startAtom, m_endAtom);
        b1 = m_doc->m_objects.back();
        m_modifyBond = b1;    //  Implicitly converted to weak_ptr
        modifyBondIdx = m_doc->m_objects.size() - 1;
        //  Set bond style
        (static_cast<Bond *>(b1.get()))->m_attr.m_style = m_style;
    } else if (mode == 4) {
        //  Save the original bond status
        Bond *bp = static_cast<Bond *>(b1.get());
        m_originalBondStatus = bp->m_attr;
        m_originalBondStatus.m_flags = (BondAttr::Flags)(
            BondAttr::Flags::HasStyle |
            BondAttr::Flags::HasAlign | BondAttr::Flags::HasMulti);
        //  Set the multiplicity (unless the bond is wedge or hashed)
        if (m_style != BondStyle::Wedged && m_style != BondStyle::Hashed) {
            bp->m_attr.m_multi += 1;
            if (bp->m_attr.m_multi == 5)
                bp->m_attr.m_multi = 1;
            //  For double bond, set the alignment
            if (bp->m_attr.m_multi == 2) {
                bp->m_attr.m_align = m_doc->GuessDoubleBondAlignment(
                    bp->m_atom1, bp->m_atom2);
            }
        } else {
            bp->m_attr.m_multi = 1;
            bp->m_attr.m_style = m_style;
        }
        endAtom = a1;
        m_endAtom = a1;  //  Implicitly converted to weak_ptr
        endAtomIdx = findIndex(m_doc->m_objects, a1);
        m_modifyBond = b1;  //  Implicitly converted to weak_ptr
        modifyBondIdx = findIndex(m_doc->m_objects, b1);
    }
    if (endAtom) {
        endAtom->UpdateBoundsForDoc(m_doc);
        m_doc->m_controller->SetNeedsDisplay(endAtom->m_mouseBoundRect);
    }
    if (auto bp = m_modifyBond.lock()) {
        bp->UpdateBoundsForDoc(m_doc);
        m_doc->m_controller->SetNeedsDisplay(bp->m_mouseBoundRect);
    }
    if (auto mp = m_mouseObject.lock(); mp && mp != endAtom) {
        m_doc->m_controller->SetNeedsDisplay(mp->m_mouseBoundRect);
    }
    m_mouseObject = m_endAtom;
    m_doc->GetUndoManager().SetUndoEnabled(true);
}

//  MouseUp: end dragging, and create a new bond
//  TODO: click, double-click
void BondToolSet::DoMouseUp(wxMouseEvent &event, MyPoint2D pos)
{
    if (!m_doc && !m_doc->m_controller) {
        return;
    }
    if (m_clickOnBond) {
        //  Is the mouse pointer still on the same bond?
        auto b1 = m_doc->m_controller->FindBondAtPos(pos).first;
        bool modified = false;
        if (b1 && compareWeakPtr(m_modifyBond, (CObjPtr)(b1))) {
            //  TODO: double-click
            modified = true;
            m_doc->m_controller->SetNeedsDisplay(b1->m_mouseBoundRect);
            Bond *bp = static_cast<Bond *>(b1.get());
            auto &attr = bp->m_attr;
            if (attr.m_style != m_style) {
                //  If the bond style is different from the target bond, then
                //  change it
                attr.m_style = m_style;
                if (m_style == BondStyle::Wedged || m_style == BondStyle::Hashed)
                    attr.m_multi = 1;
            } else if (m_style == BondStyle::Wedged || m_style == BondStyle::Hashed) {
                //  If the bond style is wedged or hashed, then change the direction
                //  of the wedge (i.e. exchange the terminal two atoms)
                m_doc->SwapBondTerminalAtoms(m_modifyBond);
            } else if (attr.m_multi == 1 || attr.m_multi == 2) {
                //  On clicking the bond, the multiplicity and alignment
                //  will change 1 > 2(right) > 2(middle) > 2(left) > 1.
                //  If the existing bond is triple or quaduple, then do nothing.
                if (attr.m_multi == 1) {
                    attr.m_multi = 2;
                    attr.m_align = BondAttr::Align::Right;
                } else {
                    switch(attr.m_align) {
                        case BondAttr::Align::Right:
                            attr.m_align = BondAttr::Align::Center;
                            break;
                        case BondAttr::Align::Center:
                            attr.m_align = BondAttr::Align::Left;
                            break;
                        case BondAttr::Align::Left:
                            attr.m_multi = 1;
                            break;
                        default:
                            break;
                    }
                }
            } else {
                modified = false;
            }
            if (modified) {
                b1->UpdateBoundsForDoc(m_doc);
                m_doc->m_controller->SetNeedsDisplay(b1->m_mouseBoundRect);
                m_doc->GetUndoManager().RegisterUndo([doc = m_doc, bond = m_modifyBond,
                    attr = m_originalBondStatus]()
                    { doc->ModifyBondAttributes(bond, attr); });
            }
            m_mouseObject = b1; //  Implicitly converted to CObjPtr
            m_doc->m_controller->SetNeedsDisplay(b1->m_mouseBoundRect);
        } else {
            m_mouseObject.reset();
        }
        m_startAtom.reset();
        m_endAtom.reset();
        m_modifyBond.reset();
        m_dragStartPos = MyPoint2D();
        m_dragPos = MyPoint2D();
        m_clickOnBond = false;
        return;
    }
    auto startAtom = m_startAtom.lock();
    auto endAtom = m_endAtom.lock();
    auto modifyBond = m_modifyBond.lock();
    auto mouseObject = m_mouseObject.lock();
    if (startAtom)
        m_doc->m_controller->SetNeedsDisplay(startAtom->m_mouseBoundRect);
    if (endAtom)
        m_doc->m_controller->SetNeedsDisplay(endAtom->m_mouseBoundRect);
    if (modifyBond)
        m_doc->m_controller->SetNeedsDisplay(modifyBond->m_mouseBoundRect);
    if (mouseObject)
        m_doc->m_controller->SetNeedsDisplay(mouseObject->m_mouseBoundRect);
    size_t startAtomIdx = findIndex(m_doc->m_objects, startAtom);
    size_t endAtomIdx = findIndex(m_doc->m_objects, endAtom);
    size_t modifyBondIdx = findIndex(m_doc->m_objects, modifyBond);
    //  If the two points are too close, then cancel this drawing.
    //  The new bond should have been removed in the last DoMouseDragging() call.
    //  Only we need to remove the newly created atom(s)
    if (endAtomIdx == SIZE_MAX || startAtomIdx == endAtomIdx) {
        if (m_doc->m_objects.size() > m_originalNumObjects) {
            //  Remove the newly created atom
            m_doc->GetUndoManager().SetUndoEnabled(false);
            for (int j = m_doc->m_objects.size() - 1; j >= m_originalNumObjects; j--) {
                if (m_doc->m_objects[j]->GetType() == ObjectType::Atom) {
                    m_doc->RemoveAnObjectAtIndex(j);
                }
            }
            m_doc->GetUndoManager().SetUndoEnabled(true);
        }
    } else {
        //  The document should be already modified as expected.
        //  All we need to do is register undo properly
        //  Are new atoms created?
        for (int i = m_originalNumObjects; i < m_doc->m_objects.size(); i++) {
            if (m_doc->m_objects[i]->GetType() == ObjectType::Atom) {
                m_doc->GetUndoManager().RegisterUndo([doc = m_doc, i]()
                    { doc->RemoveAnObjectAtIndex(i); });
            }
        }
        if (modifyBondIdx != SIZE_MAX) {
            if (modifyBondIdx < m_originalNumObjects) {
                //  The bond order and align have been modified
                m_doc->GetUndoManager().RegisterUndo([doc = m_doc, bond = m_modifyBond,
                    attr = m_originalBondStatus]()
                    { doc->ModifyBondAttributes(bond, attr); });
            } else {
                m_doc->GetUndoManager().RegisterUndo([doc = m_doc, idx = modifyBondIdx]()
                    { doc->RemoveAnObjectAtIndex(idx); });
            }
        }
    }
    //  Mark if the mouse pointer is near an atom (it usually is)
    auto atomAtPos = m_doc->m_controller->FindAtomAtPos(pos).first;
    if (atomAtPos) {
        m_mouseObject = atomAtPos;  //  Implicitly converted to weak_ptrt
        m_doc->m_controller->SetNeedsDisplay(atomAtPos->m_mouseBoundRect);
    }
    m_dragStartPos = MyPoint2D();
    m_dragPos = MyPoint2D();
}

