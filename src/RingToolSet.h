#pragma once

#include "ToolSet.h"
#include "Bond.h"

//  Struct for describing templates
//  The first atom must be at (0,0), and the unit bond length must be 1.0
class TemplateAtom {
public:
    MyPoint2D pos;
    char label[4] = {0, 0, 0, 0};
};

class TemplateBond {
public:
    int atom1, atom2, multi;
};

class RingToolSet: public ToolSet
{
public:
    using ToolSet::ToolSet;

    void SetTemplate(int ring = 6, bool conjugated = false);

    virtual void DoMouseDown(wxMouseEvent &event, MyPoint2D pos) override;
    virtual void DoMouseDragging(wxMouseEvent &event, MyPoint2D pos) override;
    virtual void DoMouseUp(wxMouseEvent &event, MyPoint2D pos) override;
    virtual ToolSetType GetType() override { return ToolSetType::Ring; }
    void SetIndexValueFromPopup(int indexValue) override;

    std::vector<TemplateAtom> m_templateAtoms;
    std::vector<TemplateBond> m_templateBonds;

    //  Information of atoms/bonds that are being created (some of them
    //  may be existing)
    //  Indices of atoms; the vector size is the same as m_templateAtoms
    std::vector<int> m_temporaryAtoms;
    //  Indices of bonds; the vector size is the same as m_templateBonds
    std::vector<int> m_temporaryBonds;
    //  The bond attributes of existing bonds; the vector size is the 
    //  same as m_templateBonds. For newly created bonds, the content is undefined
    std::vector<BondAttr> m_saveBondAttrs;

    //  The number of objects before editing
    ssize_t m_originalNumObjects = 0;
    //  Will be 1 when a new atom was created at drag start position
    int m_atomCreated = 0;
};
