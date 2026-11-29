#pragma once

#include "ToolSet.h"
#include "MyGeometry.h"
#include "Canvas.h"
#include "Modifier.h"

class ModifierToolSet: public ToolSet
{
public:
    using ToolSet::ToolSet;

    void DoMouseDown(wxMouseEvent &event, MyPoint2D pos) override;
    void DoMouseDragging(wxMouseEvent &event, MyPoint2D pos) override;
    void DoMouseUp(wxMouseEvent &event, MyPoint2D pos) override;
    void SetIndexValueFromPopup(int indexValue) override;

    ToolSetType GetType() override { return ToolSetType::Modifier; }

    int m_index = 0;   // Modifier type to insert
    bool m_shiftDown = false;  //  Shift-drag will rotate the modifier
    size_t m_originalObjectCount = 0;
};
