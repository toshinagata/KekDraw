#pragma once

#include "ToolSet.h"
#include "MyGeometry.h"
#include "Canvas.h"
#include "CArc.h"

class ArcToolSet: public ToolSet
{
public:
    using ToolSet::ToolSet;

    wxCursor GetCursor() override;
    void DoMouseDown(wxMouseEvent &event, MyPoint2D pos) override;
    void DoMouseDragging(wxMouseEvent &event, MyPoint2D pos) override;
    void DoMouseUp(wxMouseEvent &event, MyPoint2D pos) override;
    void SetIndexValueFromPopup(int indexValue) override;

    ToolSetType GetType() override { return ToolSetType::CArc; }
    //double GetNewExtend() const { return m_newExtend; }
    //void SetNewExtend(double newExtend) { m_newExtend = newExtend; }
    
    double m_width = 0.0;       //  If zero, then document default line width

    size_t m_originalObjectCount = 0;

    //  Initial parameters for the new CArc object
    double m_newExtend = 0.25;
    int m_newMarker = 0;

    //  Save initial data during draggin an anchor
    ParaBase m_savePara;
    double m_saveAngle;
    double m_saveExtend;
};
