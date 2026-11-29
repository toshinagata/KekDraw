#pragma once

#include "ToolSet.h"
#include "Bond.h"

class BondToolSet: public ToolSet
{
public:
    using ToolSet::ToolSet;

    virtual void DoMouseDown(wxMouseEvent &event, MyPoint2D pos) override;
    virtual void DoMouseDragging(wxMouseEvent &event, MyPoint2D pos) override;
    virtual void DoMouseUp(wxMouseEvent &event, MyPoint2D pos) override;
    virtual ToolSetType GetType() override { return ToolSetType::Bond; }

    //  Bond style to draw.
    BondStyle m_style = BondStyle::Normal;

    //  True if clicked on bond. In that case, both m_startAtom and m_endAtom are reset
    //  and m_modifyBond will become non-null.
    bool m_clickOnBond = 0;

    CObjPtr m_startAtom;    //  Reference to the temporary new atom at the drag start
    CObjPtr m_endAtom;      //  Reference to the temporary new atom at the drag end
    CObjPtr m_modifyBond;   //  A bond that is being modified (may be null)
    ssize_t m_originalNumObjects;  //  The number of objects before editing
    BondAttr m_originalBondStatus; //  The attribute of modified bond before editing
};
