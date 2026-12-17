#include "LassoToolSet.h"
#include "MyApp.h"
#include "Document.h"
#include "Controller.h"

MyCursorSet LassoToolSet::s_lassoCursor;
MyCursorSet LassoToolSet::s_lassoCursorPlus;
MyCursorSet LassoToolSet::s_horizontalCursor;
MyCursorSet LassoToolSet::s_verticalCursor;
MyCursorSet LassoToolSet::s_northWestCursor;
MyCursorSet LassoToolSet::s_northEastCursor;
MyCursorSet LassoToolSet::s_handCursor;
MyCursorSet LassoToolSet::s_handCursorPlus;
MyCursorSet LassoToolSet::s_rotateCursor;

void LassoToolSet::InitLassoCursors()
{
    wxImage image;
    wxString dir = MyApp::GetResourceDir() + "/images/";
    s_lassoCursor = MyCursorSet(dir + "lasso16.png", 6, 8);
    s_lassoCursorPlus = MyCursorSet(dir + "lasso16plus.png", 6, 8);
    s_horizontalCursor = MyCursorSet(dir + "horizontal_expand16.png", 8, 8);
    s_verticalCursor = MyCursorSet(dir + "vertical_expand16.png", 8, 8);
    s_northWestCursor = MyCursorSet(dir + "northwest_expand16.png", 8, 8);
    s_northEastCursor = MyCursorSet(dir + "northeast_expand16.png", 8, 8);
    s_handCursor = MyCursorSet(dir + "hand16.png", 8, 8);
    s_handCursorPlus = MyCursorSet(dir + "hand16plus.png", 8, 8);
    s_rotateCursor = MyCursorSet(dir + "rotate16.png", 8, 8);
}

LassoToolSet::LassoToolSet(Document *doc)
    :ToolSet(doc), m_updateTimer(this)
{
    if (!s_lassoCursor.IsOk()) {
        InitLassoCursors();
    }
    m_mouseUpPos = MyPoint2D::Invalid;
    Bind(wxEVT_TIMER, &LassoToolSet::OnUpdateTimer, this, m_updateTimer.GetId());
}

LassoToolSet::~LassoToolSet()
{
    m_updateTimer.Stop();
}

void LassoToolSet::ScheduleUpdate(int mode, int delay)
{
    m_updatePending = true;
    m_updateTimerMode = mode;
    if (!m_updateTimer.IsRunning())
        m_updateTimer.StartOnce(delay);
}

void LassoToolSet::FlushPendingUpdate()
{
    if (!m_updatePending)
        return;

    m_updateTimer.Stop();
    m_updatePending = false;
    if (!m_doc)
        return;

    if (m_updateTimerMode == TimerMode::ChangeSelection) {
        if (m_doc->m_controller) {
            m_doc->m_controller->SetDeferUpdateObjectInfo(false);
            m_doc->m_controller->UpdateObjectInfo(false);
        }
    } else if (m_updateTimerMode == TimerMode::DragObject) {
        m_doc->UpdateObjects();
        if (m_doc->m_controller)
            m_doc->m_controller->UpdateObjectInfo(true);
    }
    m_updateTimerMode = TimerMode::None;
}

void LassoToolSet::OnUpdateTimer(wxTimerEvent&)
{
    FlushPendingUpdate();
}

wxCursor LassoToolSet::GetCursor()
{
    const auto &para = m_doc->m_selectionPara;
    MyPoint2D v{0, 0};  //  Direction from the center to the hit handle
    switch (m_selectionHandle) {
        case HIT_NONE:
            if (m_optionDown)
                return CursorForCanvas(s_handCursorPlus);
            else
                return CursorForCanvas(s_handCursor);
        case HIT_TOP_LEFT:
        case HIT_BOTTOM_RIGHT:
            v = para.v1 - para.v2;
            break;
        case HIT_TOP_CENTER:
        case HIT_BOTTOM_CENTER:
            v = para.v1;
            break;
        case HIT_TOP_RIGHT:
        case HIT_BOTTOM_LEFT:
            v = para.v1 + para.v2;
            break;
        case HIT_MIDDLE_RIGHT:
        case HIT_MIDDLE_LEFT:
            v = para.v2;
            break;
        case HIT_ROTATION_KNOB:
            return CursorForCanvas(s_rotateCursor);
        default:
            break;
    }
    if (v.m_x != 0.0 || v.m_y != 0.0) {
        double angle = std::atan2(v.m_y, v.m_x);
        int i = (int)(std::floor(angle * 4 / PI + 4.5)) % 4;
        if (i == 0)
            return CursorForCanvas(s_verticalCursor);
        else if (i == 1)
            return CursorForCanvas(s_northEastCursor);
        else if (i == 2)
            return CursorForCanvas(s_horizontalCursor);
        else
            return CursorForCanvas(s_northWestCursor);
    }
    if (!m_mouseObject.expired()) {
        if (m_shiftDown)
            return CursorForCanvas(s_handCursorPlus);
        else
            return CursorForCanvas(s_handCursor);
    }
    if (m_shiftDown)
        return CursorForCanvas(s_lassoCursorPlus);
    else
        return CursorForCanvas(s_lassoCursor);
}

//  MouseDown
//  Start dragging the selection (when something is under the mouse)
//  Start resizing or rotating the selection (when selection anchor is under the mouse)
//  Start creating lasso (when nothing is under the mouse)
//  Shift+Drag: add/remove to the selection
void LassoToolSet::DoMouseDown(wxMouseEvent &event, MyPoint2D pos)
{
    if (!m_doc || !m_doc->m_controller)
        return;
    m_dragStartPos = pos;
    m_lassoPoints.clear();
    m_draggingObjects.clear();
    m_cache.clear();
    m_shiftDown = event.ShiftDown();
    m_optionDown = event.AltDown();
    m_originalNumObjects = m_doc->m_objects.size();
    if (m_selectionHandle != HIT_NONE) {
        //  Start resizing or rotating
        //  Keep the original selectionRect
        m_originalSelectionPara = m_doc->m_selectionPara;
        //double offset = 4.0 / m_doc->m_controller->m_canvas->m_scale;
        //m_originalSelectionRect.Inset(offset, offset, offset, offset);
        m_lassoMode = LassoMode::Dragging;
    } else if (!m_shiftDown && !m_mouseObject.expired()) {
        //  Start dragging the selection
        if (m_doc->m_selection.size() == 0 || !containsWeakPtr(m_doc->m_selection, m_mouseObject)) {
            //  Select m_mouseObject
            std::vector<CObjPtr> sel;
            if (m_shiftDown)
                sel = m_doc->m_selection;  //  Copy
            sel.push_back(m_mouseObject);
            m_doc->ChangeSelection(std::move(sel));
        }
        m_originalSelection = m_doc->m_selection;  //  Copy
        m_lassoMode = LassoMode::Dragging;
    } else {
        //  Start selecting (or changing the selection)
        if (!m_shiftDown && m_doc->m_selection.size() > 0) {
            //  Clear current selection
            m_doc->ChangeSelection({});
        }
        if (m_shiftDown && !m_mouseObject.expired()) {
            //  shift+mouseDown on an object: Add/remove the selection
            std::vector<CObjPtr> sel = m_doc->m_selection; //  Copy
            auto p = findWeakPtr(sel, m_mouseObject);
            if (p == sel.end()) {
                sel.push_back(m_mouseObject);
            } else {
                sel.erase(p);
            }
            m_doc->ChangeSelection(std::move(sel));
        }
        m_lassoPoints.push_back(pos);
        m_originalSelection = m_doc->m_selection;  //  Copy
        m_lassoMode = LassoMode::Selecting;
    }
    if (m_lassoMode == LassoMode::Dragging) {
        //  Prepare dragging or scaling objects
        auto &sel = m_doc->m_selection;
        for (auto obj: sel) {
            if (auto b = lockAsBond(obj)) {
                if (!containsWeakPtr(sel, b->m_atom1)
                    && !containsWeakPtr(m_draggingObjects, b->m_atom1)) {
                    m_draggingObjects.push_back(b->m_atom1);
                }
                if (!containsWeakPtr(sel, b->m_atom2)
                    && !containsWeakPtr(m_draggingObjects, b->m_atom2)) {
                    m_draggingObjects.push_back(b->m_atom2);
                }
            }
            if (!obj.expired())
                m_draggingObjects.push_back(obj);
        }
        if (!m_optionDown) {
            //  Drag move: append bonds that are not in selection but either terminal
            //  atom is in selection
            //  (these bonds must be redrawn, so we include them in self.draggingObjects)
            for (auto o: m_doc->m_objects) {
                if (o->GetType() == ObjectType::Bond) {
                    Bond *bp = static_cast<Bond *>(o.get());
                    if ((containsWeakPtr(m_draggingObjects, bp->m_atom1)
                        || containsWeakPtr(m_draggingObjects, bp->m_atom2))
                        && !containsWeakPtr(m_draggingObjects, (CObjPtr)(o))) {
                        m_draggingObjects.push_back((CObjPtr)o);
                    }
                }
            }
        }
        // m_cache is intentionally left empty here.
        // It will be filled on first mouse dragging event.
        // The object copy on "option-dragging" will be also done there.
    }
    m_doc->m_controller->m_canvas->SetCursor(GetCursor());
}

void LassoToolSet::DoMouseDragging(wxMouseEvent &event, MyPoint2D pos)
{
    if (!m_doc || !m_doc->m_controller || !m_doc->m_controller->m_canvas)
        return;
    double scale = m_doc->m_controller->m_canvas->m_scale;
    if (m_lassoMode == LassoMode::Selecting) {
        //  Select by lasso
        //  Make sure the mouse position is not too close with the last one
        if ((pos - m_lassoPoints.back()).GetVectorLength() >= 4.0 / scale) {
            m_lassoPoints.push_back(pos);
            auto rect = MyRect2D::RectEnclosingPoints(m_lassoPoints);
            rect.Inset(-1, -1, -1, -1);
            m_doc->m_controller->SetNeedsDisplay(rect);
            //  Select all atoms enclosed in the lasso points
            std::vector<CObjPtr> selected;
            if (m_shiftDown) {
                //  Add all selected objects (except for bonds) to the temporary selection
                for (auto a: m_originalSelection) {
                    if (!a.expired() && a.lock()->GetType() != ObjectType::Bond) {
                        selected.push_back(a);
                    }
                }
            }
            for (auto obj: m_doc->m_objects) {
                bool contained = false;
                if (obj->GetType() == ObjectType::Atom) {
                    Atom *ap = static_cast<Atom *>(obj.get());
                    contained = ap->m_pos.IsContainedInPolygon(m_lassoPoints, wxWINDING_RULE);
                } else if (obj->GetType() != ObjectType::Bond) {
                    contained = obj->IsObjectContainedInPolygon(m_lassoPoints, wxWINDING_RULE);
                }
                if (contained) {
                    auto wobj = (CObjPtr)(obj);
                    auto it = findWeakPtr(selected, wobj);
                    if (it == selected.end()) {
                        selected.push_back(wobj);
                    } else if (m_shiftDown && it != selected.end()) {
                        selected.erase(it);
                    }
                }
            }
            //  Add all bonds between the selected atoms
            for (auto b: m_doc->m_objects) {
                if (b->GetType() != ObjectType::Bond)
                    continue;
                auto bp = static_cast<Bond *>(b.get());
                if (containsWeakPtr(selected, bp->m_atom1)
                    && containsWeakPtr(selected, bp->m_atom2)) {
                    selected.push_back((CObjPtr)(b));
                }
            }
            m_doc->m_controller->SetDeferUpdateObjectInfo(true);
            m_doc->ChangeSelection(selected);
            ScheduleUpdate(TimerMode::ChangeSelection, 100);
        }
    } else if (m_lassoMode == LassoMode::Dragging) {
        //  Move/scale the selection
        m_doc->GetUndoManager().SetUndoEnabled(false);
        //  Restore the original positions before moving/scaling
        if (m_cache.size() == 0) {
            //  This is the first dragging event after mouseDown
            if (m_optionDown && m_selectionHandle == HIT_NONE) {
                //  Option-Dragging: create copies of dragging objects here
                //  Convert m_draggingObjects into a list of shared pointers
                std::vector<CObjSPtr> objlist;
                objlist.reserve(m_draggingObjects.size());
                //  Count visible objects (that are not atoms without labels)
                int count_visible_objects = 0;
                for (auto o: m_draggingObjects) {
                    auto so = o.lock();
                    if (so) {
                        if (so->GetType() == ObjectType::Bond) {
                            // Bond can be duplicated only if the atoms on the both sides are
                            // also duplicated
                            Bond *bp = static_cast<Bond *>(so.get());
                            if (!containsWeakPtr(m_draggingObjects, bp->m_atom1)
                                || !containsWeakPtr(m_draggingObjects, bp->m_atom2))
                                continue;
                        }
                        if (so->GetType() != ObjectType::Atom
                            || static_cast<Atom *>(so.get())->m_label.length() != 0) {
                            count_visible_objects++;
                        }
                        objlist.push_back(so);
                    }
                }
                //  If there are no visible objects, then do not duplicate
                if (count_visible_objects > 0) {
                    auto dict = Document::ToDict(objlist);
                    //  replace draggingObjects with newly created objects
                    objlist.clear();
                    if (Document::FromDict(dict, objlist) == 0) {
                        m_draggingObjects.clear();
                        for (auto obj: objlist) {
                            m_doc->InsertAnObjectAtIndex(obj, m_doc->m_objects.size(), false);
                            m_draggingObjects.push_back(obj); // Implicitly converted to weak_ptr
                        }
                    }
                    m_doc->ChangeSelection(m_draggingObjects);
                }
            }
            //  Push empty PosInfo into cache
            for (int i = 0; i < m_draggingObjects.size(); i++) {
                m_cache.push_back({});
            }
        } else {
            //  This is not the first dragging event; temporarily restore the original positions
            m_doc->RestorePositionsOfObjects(m_draggingObjects, m_cache);
        }
        MyPoint2D dp = pos - m_dragStartPos;
        const auto &para = m_originalSelectionPara;
        auto tr = wxAffineMatrix2D();
        if (dp.GetVectorLength() * scale >= 0.2) {
            //  rx, ry should satisfy dp = rx*para.v1 + ry*para.v2
            double det = para.v1.m_x * para.v2.m_y - para.v1.m_y * para.v2.m_x;
            if (det >= 0.0 && det < 1e-4 / scale)
                det = 1e-4 / scale;
            else if (det <= 0.0 && det > -1e-4 / scale)
                det = -1e-4 / scale;
            double rx = (para.v2.m_y * dp.m_x - para.v2.m_x * dp.m_y) / det;
            double ry = (-para.v1.m_y * dp.m_x + para.v1.m_x * dp.m_y) / det;
            MyPoint2D base;
            double f[6] = {1.0, 0.0, 0.0, 1.0, 0.0, 0.0};
            //  Shift+drag (to keep proportion): we use event.ShiftDown() instead of
            //  m_shiftDown, because we want realtime responce for shift down/up
            bool isShiftDown = event.ShiftDown();
            bool expand = true;
            if (m_selectionHandle == HIT_TOP_LEFT) {
                f[0] = 1.0 - rx;
                f[3] = 1.0 - ry;
                base = para.o + para.v1 + para.v2;
            } else if (m_selectionHandle == HIT_TOP_CENTER) {
                f[3] = 1.0 - ry;
                base = para.o + para.v2;
            } else if (m_selectionHandle == HIT_TOP_RIGHT) {
                f[0] = 1.0 + rx;
                f[3] = 1.0 - ry;
                base = para.o + para.v2;
            } else if (m_selectionHandle == HIT_MIDDLE_RIGHT) {
                f[0] = 1.0 + rx;
                base = para.o;
            } else if (m_selectionHandle == HIT_BOTTOM_RIGHT) {
                f[0] = 1.0 + rx;
                f[3] = 1.0 + ry;
                base = para.o;
            } else if (m_selectionHandle == HIT_BOTTOM_CENTER) {
                f[3] = 1.0 + ry;
                base = para.o;
            } else if (m_selectionHandle == HIT_BOTTOM_LEFT) {
                f[0] = 1.0 - rx;
                f[3] = 1.0 + ry;
                base = para.o + para.v1;
            } else if (m_selectionHandle == HIT_MIDDLE_LEFT) {
                f[0] = 1.0 - rx;
                base = para.o + para.v1;
            } else if (m_selectionHandle == HIT_ROTATION_KNOB) {
                //  Rotate around the center of m_originalSelectionPara
                base = para.o + (para.v1 + para.v2) * 0.5;
                auto r1 = m_dragStartPos - base;  //  This should never be near-zero vector
                auto r2 = pos - base;
                double d1 = r1.GetVectorLength();
                double d2 = r2.GetVectorLength();
                if (d2 * scale < 0.1) {
                    r2 = m_dragPos - base;
                    d2 = r2.GetVectorLength();
                    if (d2 * scale < 0.1) {
                        pos = m_dragPos;  //  Don't update the drag position
                        d2 = 0.0;
                    }
                }
                if (d2 != 0.0) {
                    double cs = (r1.m_x * r2.m_x + r1.m_y * r2.m_y) / (d1 * d2);
                    double sn = (r1.m_x * r2.m_y - r1.m_y * r2.m_x) / (d1 * d2);
                    f[0] = cs;
                    f[1] = sn;
                    f[2] = -sn;
                    f[3] = cs;
                }
                expand = false;
            } else {
                f[4] = dp.m_x;
                f[5] = dp.m_y;
                expand = false;
            }
            if (expand) {
                //  Expand along the direction of v1 and v2
                //  Handle shift down (keep aspect ratio)
                if (isShiftDown && f[0] != 0.0 && f[3] != 0.0) {
                    if (std::abs(f[0]) < std::abs(f[3])) {
                        f[3] = (f[3] > 0.0 ? 1 : -1) * std::abs(f[0]);
                    } else {
                        f[0] = (f[0] > 0.0 ? 1 : -1) * std::abs(f[3]);
                    }
                }
                //  If the new vector v1 or v2 becomes shorter than one pixel, then
                //  limit the multiply factor
                if (std::abs(f[0] * para.v1.GetVectorLength()) <= 1.0) {
                    f[0] = 1.0 / (para.v1.GetVectorLength()) * (f[0] < 0 ? -1 : 1);
                }
                if (std::abs(f[3] * para.v2.GetVectorLength()) <= 1.0) {
                    f[3] = 1.0 / (para.v2.GetVectorLength()) * (f[3] < 0 ? -1 : 1);
                }
                double f0 = f[0] / det;
                double f3 = f[3] / det;
                f[0] = f0 * para.v1.m_x * para.v2.m_y - f3 * para.v1.m_y * para.v2.m_x;
                f[1] = f0 * para.v1.m_y * para.v2.m_y - f3 * para.v1.m_y * para.v2.m_y;
                f[2] = -f0 * para.v1.m_x * para.v2.m_x + f3 * para.v1.m_x * para.v2.m_x;
                f[3] = -f0 * para.v1.m_y * para.v2.m_x + f3 * para.v1.m_x * para.v2.m_y;
            }
            f[4] = -base.m_x * f[0] - base.m_y * f[2] + f[4] + base.m_x;
            f[5] = -base.m_x * f[1] - base.m_y * f[3] + f[5] + base.m_y;
            tr.Set(wxMatrix2D(f[0], f[1], f[2], f[3]), wxPoint2DDouble(f[4], f[5]));
        }
        //  Transform the dragging objects
        m_doc->TransformPositionsOfObjects(m_draggingObjects, tr, &m_cache);
        m_draggingDelta = dp;
        m_doc->m_controller->SetNeedsDisplay(m_doc->m_selectionBoundRect);
        m_doc->RecalcSelectionRect();
        m_doc->m_controller->SetNeedsDisplay(m_doc->m_selectionBoundRect);
        m_doc->GetUndoManager().SetUndoEnabled(true);
        m_dragPos = pos;
        ScheduleUpdate(TimerMode::DragObject, 100);
    } else {
        ToolSet::DoMouseDragging(event, pos);
    }
}

void LassoToolSet::DoMouseUp(wxMouseEvent &event, MyPoint2D pos)
{
    if (!m_doc || !m_doc->m_controller || !m_doc->m_controller->m_canvas)
        return;
    double scale = m_doc->m_controller->m_canvas->m_scale;
    //  Get system double-click settings
    int dclickMsec = wxSystemSettings::GetMetric(wxSYS_DCLICK_MSEC);
    //  On some platforms (like macOS), wxSYS_DCLICK_{X,Y} cannot be
    //  obtained and return -1. In this case we use hardcoded values.
    double dclickX = wxSystemSettings::GetMetric(wxSYS_DCLICK_X) / scale;
    if (dclickX < 0)
        dclickX = 4.0 / scale;
    double dclickY = wxSystemSettings::GetMetric(wxSYS_DCLICK_Y) / scale;
    if (dclickY < 0)
        dclickY = 4.0 / scale;
    if (m_lassoMode == LassoMode::None && m_mouseUpPos.IsValid() &&
        (event.GetTimestamp() - (unsigned long)m_mouseUpTime) <= dclickMsec &&
        std::abs(m_mouseUpPos.m_x - pos.m_x) <= dclickX &&
        std::abs(m_mouseUpPos.m_y - pos.m_y) <= dclickY) {
        //  Handle double-click
        auto mobj = m_mouseObject.lock();
        if (mobj &&
            (mobj->GetType() == ObjectType::Atom || mobj->GetType() == ObjectType::Bond)) {
            //  Select all connected atoms and bonds
            std::vector<CObjPtr> connected;
            if (mobj->GetType() == ObjectType::Atom) {
                connected.push_back((CObjPtr)mobj);
            } else {
                Bond *bp = static_cast<Bond *>(mobj.get());
                connected.push_back(bp->m_atom1);
                connected.push_back(bp->m_atom2);
            }
            //  Find the connected atoms
            //  Note that connected will grow during loop
            for (int i = 0; i < connected.size(); i++) {
                auto obj = lockAsAtom(connected[i]);
                if (!obj)
                    continue;  //  Cannot happen, but just in case
                for (auto a: obj->m_bonded) {
                    if (!containsWeakPtr(connected, a)) {
                        connected.push_back(a);
                    }
                }
            }
            auto bonds = m_doc->FindBondsIncludingAtoms(connected);
            for (auto b: bonds) {
                connected.push_back((CObjPtr)b);
            }
            if (m_shiftDown) {
                for (auto m: m_doc->m_selection) {
                    if (!containsWeakPtr(connected, m)) {
                        connected.push_back(m);
                    }
                }
            }
            m_doc->ChangeSelection(connected);
        }
        m_mouseUpPos = MyPoint2D::Invalid;
    } else {
        m_mouseUpPos = pos;
        m_mouseUpTime = (unsigned long)event.GetTimestamp();
    }
    if (m_lassoMode == LassoMode::Selecting) {
        MyRect2D rect = MyRect2D::RectEnclosingPoints(m_lassoPoints);
        rect.Inset(-1, -1, -1, -1);
        m_doc->m_controller->SetNeedsDisplay(rect);
        m_lassoPoints.clear();
    } else if (m_lassoMode == LassoMode::Dragging) {
        if (m_cache.size() > 0) {
            if (m_draggingDelta.m_x != 0.0 || m_draggingDelta.m_y != 0.0) {
                //  Register undo action
                if (m_originalNumObjects < m_doc->m_objects.size()) {
                    //  option-dragging: undo should remove the newly added objects
                    std::vector<size_t> indices;
                    for (ssize_t i = m_originalNumObjects; i < m_doc->m_objects.size(); i++) {
                        indices.push_back(i);
                    }
                    m_doc->GetUndoManager().RegisterUndo(
                        [doc = m_doc, indices = std::move(indices)]()
                        { doc->RemoveObjectsAtIndices(indices); });
                } else {
                    //  usual dragging: undo should restore the original positions
                    m_doc->GetUndoManager().RegisterUndo(
                        [doc = m_doc, objs = m_draggingObjects, poslist = m_cache]()
                        { doc->RestorePositionsOfObjects(objs, poslist); });
                }
            } else {
                if (m_originalNumObjects < m_doc->m_objects.size()) {
                    //  Cancel option-dragging
                    m_doc->GetUndoManager().SetUndoEnabled(false);
                    std::vector<size_t> indices;
                    for (ssize_t i = m_originalNumObjects; i < m_doc->m_objects.size(); i++) {
                        indices.push_back(i);
                    }
                    m_doc->RemoveObjectsAtIndices(indices);
                    m_doc->ChangeSelection(m_originalSelection);
                    m_doc->GetUndoManager().SetUndoEnabled(true);
                }
            }
        } else {
            ToolSet::DoMouseUp(event, pos);
        }
        m_draggingDelta = MyPoint2D(0.0, 0.0);
        m_draggingObjects.clear();
        m_cache.clear();
    } else {
        ToolSet::DoMouseUp(event, pos);
    }

    m_updateTimer.Stop();
    m_updatePending = true;
    FlushPendingUpdate();

    m_lassoMode = LassoMode::None;
    m_dragStartPos = MyPoint2D();
    //  m_shiftDown and m_optionDown are not cleared here, because on double-click
    //  another mouseUp event will fire without mouseDown event.
    m_selectionHandle = HIT_NONE;
    m_originalSelectionPara = {};
    m_originalSelection.clear();
    m_originalNumObjects = 0;
    m_doc->m_controller->m_canvas->SetCursor(GetCursor());
}

void LassoToolSet::CleanUp()
{
    m_updateTimer.Stop();
    m_updatePending = true;
    FlushPendingUpdate();
}

//  Move selection by arrow keys
//  This is implemented as a separate method to make UNDO simpler
void LassoToolSet::MoveSelectionByArrowKeys(double dx, double dy)
{
    if (!m_doc || !m_doc->m_controller)
        return;
    m_doc->GetUndoManager().SetUndoEnabled(false);
    wxAffineMatrix2D tr;
    tr.Set(wxMatrix2D(), wxPoint2DDouble(dx, dy));
    m_doc->TransformPositionsOfObjects(m_doc->m_selection, tr);
    m_doc->m_controller->SetNeedsDisplay(m_doc->m_selectionBoundRect);
    m_doc->RecalcSelectionRect();
    m_doc->m_controller->SetNeedsDisplay(m_doc->m_selectionBoundRect);
    m_doc->GetUndoManager().SetUndoEnabled(true);
    m_doc->GetUndoManager().RegisterUndo([this, dx, dy]()
        { MoveSelectionByArrowKeys(-dx, -dy); });
    m_doc->m_controller->UpdateObjectInfo(true);
}

void LassoToolSet::DoKey(wxKeyEvent &event)
{
    if (!m_doc || !m_doc->m_controller || !m_doc->m_controller->m_canvas) {
        ToolSet::DoKey(event);
        return;
    }
    if (m_lassoPoints.size() == 0 && m_draggingObjects.size() == 0) {
        //  Change shiftDown state (unless we are already dragging)
        m_shiftDown = event.ShiftDown();
        m_optionDown = event.AltDown();
        m_doc->m_controller->m_canvas->SetCursor(GetCursor());
    }
    if ((event.GetEventType() == wxEVT_KEY_DOWN ||
         event.GetEventType() == wxEVT_CHAR_HOOK) &&
        event.IsKeyInCategory(WXK_CATEGORY_ARROW)) {
        int code = event.GetKeyCode();
        double dx = 0;
        double dy = 0;
        if (code == WXK_LEFT || code == WXK_NUMPAD_LEFT) {
            dx = -1;
        } else if (code == WXK_RIGHT || code == WXK_NUMPAD_RIGHT) {
            dx = 1;
        } else if (code == WXK_UP || code == WXK_NUMPAD_UP) {
            dy = -1;
        } else if (code == WXK_DOWN || code == WXK_NUMPAD_DOWN) {
            dy = 1;
        }
        if (dx != 0 || dy != 0) {
            if (event.ShiftDown()) {
                dx *= 10;
                dy *= 10;
            }
            double scale = m_doc->m_controller->m_canvas->m_scale;
            MoveSelectionByArrowKeys(dx / scale, dy / scale);
        }
    } else {
        ToolSet::DoKey(event);
    }
}

void LassoToolSet::DoMouseMoving(wxMouseEvent &event, MyPoint2D pos)
{
    if (!m_doc || !m_doc->m_controller || !m_doc->m_controller->m_canvas) {
        ToolSet::DoMouseMoving(event, pos);
        return;
    }
    auto canvas = m_doc->m_controller->m_canvas;
    m_selectionHandle = HIT_NONE;
    if (m_doc->m_selection.size() > 0) {
        m_selectionHandle = canvas->HitSelectionPara(pos, m_doc->m_selectionPara);
    } else {
        m_selectionHandle = HIT_NONE;
    }
    //  Call the inherited version: check the object under mouse
    ToolSet::DoMouseMoving(event, pos);
    canvas->SetCursor(GetCursor());
}
