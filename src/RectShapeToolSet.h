#pragma once

#include "ToolSet.h"
#include "RectShape.h"

class RectShapeToolSet final : public ToolSet {
public:
    using ToolSet::ToolSet;

    wxCursor GetCursor() override;
    void DoMouseDown(wxMouseEvent& event, MyPoint2D pos) override;
    void DoMouseDragging(wxMouseEvent& event, MyPoint2D pos) override;
    void DoMouseUp(wxMouseEvent& event, MyPoint2D pos) override;
    void SetIndexValueFromPopup(int indexValue) override;
    ToolSetType GetType() override { return ToolSetType::RectShape; }

    bool m_isEllipse = false;
    double m_width = 0.0;

private:
    size_t m_originalObjectCount = 0;
    int m_draggingHandle = 0;
    double m_originalRoundX = 0.0;
    double m_originalRoundY = 0.0;
};