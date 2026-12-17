#pragma once

#include "ToolSet.h"
#include "MyGeometry.h"
#include "Canvas.h"

#include <wx/timer.h>

enum class LassoMode {
    None,
    Selecting,
    Dragging
};

class LassoToolSet: public ToolSet
{
public:
    LassoToolSet(Document *doc);
    ~LassoToolSet() override;

    wxCursor GetCursor() override;

    void DoMouseDown(wxMouseEvent &event, MyPoint2D pos) override;
    void DoMouseDragging(wxMouseEvent &event, MyPoint2D pos) override;
    void DoMouseUp(wxMouseEvent &event, MyPoint2D pos) override;
    void MoveSelectionByArrowKeys(double dx, double dy);
    void DoKey(wxKeyEvent &event) override;
    void DoMouseMoving(wxMouseEvent &event, MyPoint2D pos) override;
    void CleanUp() override;
    ToolSetType GetType() override { return ToolSetType::Lasso; }

    static void InitLassoCursors();

    //  Current working mode
    LassoMode m_lassoMode = LassoMode::None;

    //  Objects to drag (Atoms can be added from the selected Bonds)
    std::vector<CObjPtr> m_draggingObjects;

    //  Array of original positions for selected objects
    //  Return value of obj.TransformPositionInDoc(doc, tr)
    //  obj.RestorePositionInDoc(doc, arg) restores the original position
    std::vector<PosInfo> m_cache;

    //  Offset for dragging selection
    MyPoint2D m_draggingDelta;

    //  Set of points representing the lasso
    std::vector<MyPoint2D> m_lassoPoints;

    //  Original selection (for option-dragging)
    std::vector<CObjPtr> m_originalSelection;

    //  Original selection parallelogram (valid when dragging a handle)
    ParaBase m_originalSelectionPara;

    //  Handle ID for selection parallelogram
    //  set in DoMouseDragging() and used in DoMouseDown()
    HitHandle m_selectionHandle = HIT_NONE;

    bool m_shiftDown = false;
    bool m_optionDown = false;

    //  When option-dragging, number of original objects (for implementing UNDO)
    //  Should be signed, since it may be compared with negative integers
    ssize_t m_originalNumObjects = 0;

    //  Check for double-clicking
    MyPoint2D m_mouseUpPos;
    unsigned long m_mouseUpTime;

private:
    void ScheduleUpdate(int mode, int delay);
    void FlushPendingUpdate();
    void OnUpdateTimer(wxTimerEvent &event);

    enum TimerMode {
        None, DragObject, ChangeSelection
    };
    wxTimer m_updateTimer;
    bool m_updatePending = false;
    int m_updateTimerMode = TimerMode::None;

public:
    static MyCursorSet s_lassoCursor;
    static MyCursorSet s_lassoCursorPlus;
    static MyCursorSet s_horizontalCursor;
    static MyCursorSet s_verticalCursor;
    static MyCursorSet s_northWestCursor;
    static MyCursorSet s_northEastCursor;
    static MyCursorSet s_handCursor;
    static MyCursorSet s_handCursorPlus;
    static MyCursorSet s_rotateCursor;
};
