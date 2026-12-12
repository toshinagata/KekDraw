#pragma once

#include "ToolSet.h"

class EraserToolSet : public ToolSet
{
public:
    using ToolSet::ToolSet;

    void DoMouseDown(wxMouseEvent &event, MyPoint2D pos) override;
    void DoMouseDragging(wxMouseEvent &event, MyPoint2D pos) override;
    void DoMouseUp(wxMouseEvent &event, MyPoint2D pos) override;

    wxCursor GetCursor() override;
    ToolSetType GetType() override { return ToolSetType::Eraser; }

    static MyCursorSet s_eraserCursor;

private:
    void EraseTouchedObject(CObjSPtr obj);
    void EraseAtom(CObjPtr atom);
    void EraseBond(CObjPtr bond);
    void RemoveAtomIfBlankAndIsolated(CObjPtr atom);
};
