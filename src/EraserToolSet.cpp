#include "EraserToolSet.h"

#include "Atom.h"
#include "Bond.h"
#include "Controller.h"
#include "Document.h"
#include "MyApp.h"

wxCursor EraserToolSet::s_eraserCursor;

wxCursor EraserToolSet::GetCursor()
{
    if (!s_eraserCursor.IsOk()) {
        wxImage image;
        wxString dir = MyApp::GetResourceDir() + "/images/";
        image = wxImage(dir + "eraser16.png", wxBITMAP_TYPE_PNG);
        image.SetOption(wxIMAGE_OPTION_CUR_HOTSPOT_X, 6);
        image.SetOption(wxIMAGE_OPTION_CUR_HOTSPOT_Y, 8);
        s_eraserCursor = wxCursor(image);
    }
    return s_eraserCursor;
}

void EraserToolSet::DoMouseDown(wxMouseEvent &event, MyPoint2D pos)
{
    if (m_doc && m_doc->m_selection.size() > 0)
        m_doc->ChangeSelection({});
    m_dragStartPos = pos;
    m_dragPos = pos;
    DoMouseDragging(event, pos);
}

void EraserToolSet::DoMouseDragging(wxMouseEvent &event, MyPoint2D pos)
{
    if (!m_doc || !m_doc->m_controller)
        return;

    auto [obj, hit] = m_doc->m_controller->FindObjectAtPos(pos);
    if (obj) {
        EraseTouchedObject(obj);
        m_mouseObject = obj;
    }
    m_dragPos = pos;
}

void EraserToolSet::DoMouseUp(wxMouseEvent &event, MyPoint2D pos)
{
    m_mouseObject.reset();
    m_dragStartPos = MyPoint2D();
    m_dragPos = MyPoint2D();
}

void EraserToolSet::EraseTouchedObject(CObjSPtr obj)
{
    if (!obj)
        return;

    switch (obj->GetType()) {
        case ObjectType::Atom:
            EraseAtom(CObjPtr(obj));
            break;
        case ObjectType::Bond:
            EraseBond(CObjPtr(obj));
            break;
        default:
            if (auto idx = m_doc->IndexOfObject(obj.get()); idx != SIZE_MAX) {
                m_doc->RemoveAnObjectAtIndex(idx);
            }
            break;
    }
}

void EraserToolSet::EraseAtom(CObjPtr atom)
{
    auto ap = lockAsAtom(atom);
    if (!ap)
        return;

    if (!ap->m_styledLabel.m_content.empty()) {
        m_doc->ChangeLabelOfAtom(atom, {});
        return;
    }

    std::vector<size_t> bondIndices;
    for (const auto &neighbor : ap->m_bonded) {
        if (auto bond = m_doc->FindBondBetweenAtoms(atom, neighbor)) {
            if (auto idx = m_doc->IndexOfObject(bond.get()); idx != SIZE_MAX) {
                bondIndices.push_back(idx);
            }
        }
    }
    auto save_bonded = ap->m_bonded;
    std::sort(bondIndices.begin(), bondIndices.end(), std::greater<size_t>());
    for (auto idx : bondIndices) {
        m_doc->RemoveAnObjectAtIndex(idx);
    }

    for (const auto &neighbor : save_bonded) {
        RemoveAtomIfBlankAndIsolated(neighbor);
    }

    if (auto idx = m_doc->IndexOfObject(ap.get()); idx != SIZE_MAX) {
        m_doc->RemoveAnObjectAtIndex(idx);
    }
}

void EraserToolSet::EraseBond(CObjPtr bond)
{
    auto bp = lockAsBond(bond);
    if (!bp)
        return;

    if (bp->m_attr.m_multi > 1) {
        BondAttr attr;
        attr.m_flags = BondAttr::Flags::HasMulti;
        attr.m_multi = bp->m_attr.m_multi - 1;
        m_doc->ModifyBondAttributes(bond, attr);
        return;
    }

    auto idx = m_doc->IndexOfObject(bp.get());
    if (idx == SIZE_MAX)
        return;

    m_doc->RemoveAnObjectAtIndex(idx);
    RemoveAtomIfBlankAndIsolated(bp->m_atom1);
    RemoveAtomIfBlankAndIsolated(bp->m_atom2);
}

void EraserToolSet::RemoveAtomIfBlankAndIsolated(CObjPtr atom)
{
    auto ap = lockAsAtom(atom);
    if (!ap)
        return;
    if (!ap->m_styledLabel.m_content.empty())
        return;
    if (!ap->m_bonded.empty())
        return;

    if (auto idx = m_doc->IndexOfObject(ap.get()); idx != SIZE_MAX) {
        m_doc->RemoveAnObjectAtIndex(idx);
    }
}
