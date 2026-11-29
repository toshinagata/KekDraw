#include "ArcToolSet.h"
#include "Document.h"
#include "Controller.h"
#include "Canvas.h"

wxCursor ArcToolSet::GetCursor()
{
    if (auto ap = lockAsArc(m_mouseObject)) {
        switch (m_mouseObjectHit) {
            case 2:
            case 3:
            case 4:
                return wxCursor(wxCURSOR_HAND);
            default:
                break;
        }
    }
    return wxCursor(wxCURSOR_PENCIL);
}

//  MouseDown: prepare creating a line, or modify existing arc
void ArcToolSet::DoMouseDown(wxMouseEvent &event, MyPoint2D pos)
{
    if (!m_doc || !m_doc->m_controller || !m_doc->m_controller->m_canvas)
        return;
    //  Clear selection (redraw is invoked inside ChangeSelection)
    m_doc->ChangeSelection({});
    m_dragStartPos = pos;
    m_dragPos = MyPoint2D::Invalid;
    auto arc = lockAsArc(m_mouseObject);
    if (arc && m_mouseObjectHit >= 2) {
        //  Drag the modifying handle
        m_savePara = arc->m_para;
        m_saveAngle = arc->m_angle;
        m_saveExtend = arc->m_extend;
    } else {
        if (auto m = m_mouseObject.lock()) {
            m_doc->m_controller->SetNeedsDisplay(m->m_mouseBoundRect);
            m_mouseObject.reset();
            m_mouseObjectHit = 0;
        }
        if (m_doc->m_selection.size() > 0) {
            //  Clear selection (redraw is invoked inside ChangeSelection)
            m_doc->ChangeSelection({});
        }
        //  Record the original number of objects (for canceling operation)
        m_originalObjectCount = m_doc->m_objects.size();

        //  Create a (temporary) new object
        m_doc->GetUndoManager().SetUndoEnabled(false);
        auto narc = std::make_shared<CArc>();
        narc->m_para = { MyPoint2D(pos.m_x - 2.0, pos.m_y - 1.0),
            MyPoint2D(2.0, 0), MyPoint2D(0, 2.0) };
        narc->m_extend = m_newExtend;
        narc->m_endMarker.index = m_newMarker;
        m_doc->InsertAnObjectAtIndex(std::move(narc), m_originalObjectCount, false);
        m_doc->GetUndoManager().SetUndoEnabled(true);
    }
}

//  MouseDrag
void ArcToolSet::DoMouseDragging(wxMouseEvent &event, MyPoint2D pos)
{
    if (!m_doc || !m_doc->m_controller)
        return;
    if (m_mouseObjectHit >= 2) {
        auto ap = lockAsArc(m_mouseObject).get();
        if (!ap)
            return;  //  Safety check
        m_doc->m_controller->SetNeedsDisplay(ap->m_mouseBoundRect);
        //  Convert the mouse pos to the internal coordinates
        //  pc+{DotProduct(p-pc, r1), DotProduct(p-pc, r2)} is the converted point
        double d = m_savePara.CalcDet() / 2;
        if (std::abs(d) < 1e-14)
            return;  //  Safety check
        MyPoint2D pc = m_savePara.GetCenter();
        //  arc start:  {cos(angle), sin(angle)}
        //  arc end:    {cos(angle+extend), sin(angle+extend)}
        //  arc middle: {cos(angle+extend*0.5), sin(angle+extend*0.5)}
        MyPoint2D ppos = m_savePara.PointToInternal(pos);
        if (m_mouseObjectHit == 2 || m_mouseObjectHit == 4) {
            //  Drag the start or end point
            double newang = std::atan2(ppos.m_y, ppos.m_x) / (2 * PI);
            double extend, angle;
            //  Calculate the new angle and extend
            if (m_mouseObjectHit == 2) {
                angle = newang;
                extend = ap->m_angle + ap->m_extend - angle;
            } else {
                angle = ap->m_angle;
                extend = newang - angle;
            }
            //  Find the nearest equivalent to the previous value
            extend -= std::round(extend - ap->m_extend);
            //  Avoid too small value
            //  abs(2*d) is the area of the enclosing parallelogram
            //  The left-hand term is approximation of the arc length
            if (std::abs(extend) * PI * std::sqrt(std::abs(d * 2)) < 0.5)
                return;  //  Ignore this move
            //  Avoid angle exceeding one turn
            if (std::abs(extend) >= 1.0)
                return;  //  Ignore this move
            ap->m_angle = angle;
            ap->m_extend = extend;
        } else if (m_mouseObjectHit == 3) {
            //  Drag the middle point
            //  Calc the circumcenter of start, end, and the dragged point
            double rad = m_saveAngle * 2 * PI;
            MyPoint2D p0 = { std::cos(rad), std::sin(rad) };
            rad = (m_saveAngle + m_saveExtend) * 2 * PI;
            MyPoint2D p1 = { std::cos(rad), std::sin(rad) };
            MyPoint2D p01 = (p0 + p1) * 0.5;
            rad = (m_saveAngle + m_saveExtend * 0.5) * 2 * PI;
            MyPoint2D v01 = { std::cos(rad), std::sin(rad) }; // perpendicular to p0-p1
            MyPoint2D p02 = (p0 + ppos) * 0.5;
            MyPoint2D v02 = { -(ppos.m_y - p0.m_y), (ppos.m_x - p0.m_x) };
            //  Solve p01 + s*v01 = p02 + t*v02
            //  <=> s*v01 - t*v02 = p02 - p01
            //  <=> | v01.x  v02.x |x| s| = |p02.x-p01.x|
            //      | v01.y  v02.y | |-t|   |p02.y-p01.y|
            //  <=> | s| = (1/(v01.x*v02.y-v02.x*v01.y))| v02.y -v02.x|x|p02.x-p01.x|
            //      |-t|                                |-v01.y  v01.x| |p02.y-p01.y|
            double det = v01.m_x * v02.m_y - v02.m_x * v01.m_y;
            if (std::abs(det) < 1e-3)
                return;  //  Safety check
            double s = ((p02.m_x - p01.m_x) * v02.m_y - (p02.m_y - p01.m_y) * v02.m_x)/det;
            MyPoint2D cent = p01 + v01 * s;
            double newRadius = (p0 - cent).GetVectorLength();
            //  Convert cent and scale v1/v2 of the enclosing parallelogram
            ParaBase newPara;
            newPara.v1 = m_savePara.v1 * newRadius;
            newPara.v2 = m_savePara.v2 * newRadius;
            newPara.o = m_savePara.o + m_savePara.v1 * (cent.m_x * 0.5 + 0.5)
                + m_savePara.v2 * (cent.m_y * 0.5 + 0.5) - (newPara.v1 + newPara.v2) * 0.5;
            //  Recalc the terminal positions and middle position (v01)
            //  according to the new coordinate system
            MyPoint2D lp0 = m_savePara.PointFromInternal(p0);
            MyPoint2D lp1 = m_savePara.PointFromInternal(p1);
            MyPoint2D newP0 = newPara.PointToInternal(lp0);
            MyPoint2D newP1 = newPara.PointToInternal(lp1);
            MyPoint2D newV01 = newPara.PointToInternal(pos);
            //  Is handedness flipped?
            double crossProduct1 = CrossProduct(p1 - p0, v01 - p0);
            double crossProduct2 = CrossProduct(newP1 - newP0, newV01 - newP0);
            int signFactor = (crossProduct1 * crossProduct2 < 0 ? -1 : 1);
            double newAngle = std::atan2(newP0.m_y, newP0.m_x) / (2 * PI);
            double newExtend = std::atan2(newP1.m_y, newP1.m_x) / (2 * PI) - newAngle;
            //  extend should be the same sign, except when the handedness flipped
            signFactor *= (newExtend * m_saveExtend < 0 ? -1 : 1);
            if (signFactor < 0)
                newExtend += (newExtend < 0 ? 1.0 : -1.0);
            ap->m_para = newPara;
            ap->m_angle = newAngle;
            ap->m_extend = newExtend;
        } else return;
        ap->UpdateBoundsForDoc(m_doc);
        m_doc->m_controller->SetNeedsDisplay(ap->m_mouseBoundRect);
    } else {
        auto arc = m_doc->m_objects[m_originalObjectCount];
        if (!arc || arc->GetType() != ObjectType::CArc)
            return;  //  Safety check
        CArc *ap = static_cast<CArc *>(arc.get());
        m_doc->GetUndoManager().SetUndoEnabled(false);
        //  Update display of the last status
        m_doc->m_controller->SetNeedsDisplay(ap->m_mouseBoundRect);
        //  New drag position
        m_dragPos = pos;
        auto &apos = m_dragStartPos;
        auto v = pos - apos;
        auto d = v.GetVectorLength();
        if (d > 0.1) {
            if (m_doc->m_settings.fixedAngle) {
                //  Handle fixed angle settings
                auto an = (std::floor(std::atan2(v.m_y, v.m_x) / (PI / 12) + 12.5) - 12) * (PI / 12);
                pos.m_x = apos.m_x + std::cos(an) * d;
                pos.m_y = apos.m_y + std::sin(an) * d;
            }
            auto dp = (pos - apos) * 0.5;
            auto cp = apos + dp + MyPoint2D{-dp.m_y, dp.m_x} * std::tan((0.5 - ap->m_extend) * PI);
            double r = (pos - cp).GetVectorLength();
            double angle = std::atan2(apos.m_y - cp.m_y, apos.m_x - cp.m_x) / (2 * PI);
            ParaBase para{{cp.m_x - r, cp.m_y - r}, {r * 2, 0}, {0, r * 2}};
            CArcPosInfo posInfo{para, angle, ap->m_extend};
            ap->RestorePositionInDoc(m_doc, posInfo);
            //ap->ModifyAnglesForDoc(m_doc, angle, ap->m_extend);
            m_doc->m_controller->SetNeedsDisplay(ap->m_mouseBoundRect);
            m_mouseObject = (CObjPtr)(arc);
            m_doc->GetUndoManager().SetUndoEnabled(true);
        }
    }
}

//  MouseUp: end dragging, and create a new arrow
void ArcToolSet::DoMouseUp(wxMouseEvent &event, MyPoint2D pos)
{
    if (!m_doc || !m_doc->m_controller || !m_doc->m_controller->m_canvas)
        return;
    if (m_mouseObjectHit >= 2) {
        auto arc = lockAsArc(m_mouseObject);
        if (!arc)
            return;  //  Safety check
        //  Register undo operations
        m_doc->GetUndoManager().RegisterUndo(
            [arc, doc = m_doc, para = m_savePara,
            angle = m_saveAngle, extend = m_saveExtend]() {
                if (arc) {
                    arc->RestorePositionInDoc(doc, para);
                    arc->ModifyAnglesForDoc(doc, angle, extend);
                }
            });
        m_doc->m_controller->SetNeedsDisplay(arc->m_mouseBoundRect);
    } else {
        auto arc = m_doc->m_objects[m_originalObjectCount];
        if (!arc || arc->GetType() != ObjectType::CArc)
            return;  //  Safety check
        CArc *ap = static_cast<CArc *>(arc.get());
        m_doc->m_controller->SetNeedsDisplay(ap->m_mouseBoundRect);
        //  If the two points are too close, then cancel this drawing.
        auto d = (pos - m_dragStartPos).GetVectorLength();
        if (d < 4.0 / m_doc->m_controller->m_canvas->m_scale) {
            m_doc->GetUndoManager().SetUndoEnabled(false);
            m_doc->RemoveAnObjectAtIndex(m_originalObjectCount);
            m_doc->GetUndoManager().SetUndoEnabled(true);
        } else {
            //  Register undo operation
            m_doc->GetUndoManager().RegisterUndo([doc = m_doc, idx = m_originalObjectCount]()
                { doc->RemoveAnObjectAtIndex(idx); });
        }
    }
    //  Clear the internal info
    m_dragStartPos = MyPoint2D::Invalid;
    m_dragPos = MyPoint2D::Invalid;
    m_originalObjectCount = 0;
    m_mouseObjectHit = 0;
    m_mouseObject.reset();
}

void ArcToolSet::SetIndexValueFromPopup(int indexValue)
{
    double extend = 0.25;  //  For 90 degree arc
    int marker = 0;        //  For full arrow
    int degreeIndex = indexValue / 4;
    int directionIndex = indexValue % 2;
    int markerIndex = indexValue % 4;
    if (degreeIndex == 0) {
        extend = 1.0 / 6.0;
    } else if (degreeIndex == 2) {
        extend = 1.0 / 3.0;
    } else if (degreeIndex == 3) {
        extend = 0.5;
    }
    if (directionIndex == 1)
        extend = -extend;
    if (markerIndex == 2)
        marker = 1;  //  Left arrow
    else if (markerIndex == 3)
        marker = 2;  //  Right arrow
    m_newExtend = extend;
    m_newMarker = marker;
}
