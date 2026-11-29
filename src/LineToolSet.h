#pragma once

#include "ToolSet.h"
#include "MyGeometry.h"
#include "Canvas.h"
#include "Line.h"

class LineToolSet: public ToolSet
{
public:
    using ToolSet::ToolSet;

    wxCursor GetCursor() override;
    void DoMouseDown(wxMouseEvent &event, MyPoint2D pos) override;
    void DoMouseDragging(wxMouseEvent &event, MyPoint2D pos) override;
    void DoMouseUp(wxMouseEvent &event, MyPoint2D pos) override;
    void SetIndexValueFromPopup(int indexValue) override;

    ToolSetType GetType() override { return ToolSetType::Line; }

    //  Start and end marker indices for new objects (scale is (1,1))
    int m_startMarkerIndex = -1;
    int m_endMarkerIndex = 0;

    double m_width = 0.0;       //  If zero, then document default line width

    size_t m_originalObjectCount = 0;

    int m_draggingHandle = 0;
    MyPoint2D m_originalPos1, m_originalPos2;
};
