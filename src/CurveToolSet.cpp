#include "CurveToolSet.h"

#include <algorithm>
#include <cmath>

#include "Canvas.h"
#include "Controller.h"
#include "Document.h"

namespace {
constexpr double markerPixels = 8.0;
constexpr int MENU_SMOOTH = wxID_HIGHEST + 420;
constexpr int MENU_CORNER = wxID_HIGHEST + 421;
constexpr int MENU_LINEARIZE_NEXT = wxID_HIGHEST + 422;
constexpr int MENU_LINEARIZE_LAST = wxID_HIGHEST + 423;
constexpr int MENU_REMOVE = wxID_HIGHEST + 424;
constexpr int MENU_FINISH = wxID_HIGHEST + 425;
constexpr int MENU_DISCONNECT = wxID_HIGHEST + 426;
constexpr int MENU_DISCONNECT_LAST = wxID_HIGHEST + 427;
constexpr int MENU_DISCONNECT_NEXT = wxID_HIGHEST + 428;
constexpr int MENU_CLOSE_CURVE = wxID_HIGHEST + 429;
constexpr int MENU_FIRST = MENU_SMOOTH;
constexpr int MENU_END = MENU_CLOSE_CURVE;

double Distance(const MyPoint2D& a, const MyPoint2D& b)
{
    return (a - b).GetVectorLength();
}

MyPoint2D Lerp(const MyPoint2D& a, const MyPoint2D& b, double t)
{
    return a + (b - a) * t;
}

MyPoint2D Cubic(const MyPoint2D& p0, const MyPoint2D& p1,
    const MyPoint2D& p2, const MyPoint2D& p3, double t)
{
    const double u = 1.0 - t;
    return p0 * (u * u * u) + p1 * (3.0 * u * u * t)
        + p2 * (3.0 * u * t * t) + p3 * (t * t * t);
}

MyPoint2D AlongOpposite(const MyPoint2D& pivot, const MyPoint2D& moved,
    double oppositeLength)
{
    MyPoint2D direction = pivot - moved;
    const double length = direction.GetVectorLength();
    if (length <= 1e-10)
        return pivot;
    return pivot + direction * (oppositeLength / length);
}

bool IsClosedPath(const MyPathCommandList& commands)
{
    if (commands.size() < 3 || commands.back().type != MyPathCommand::Type::Close)
        return false;
    const auto first = std::find_if(commands.begin(), commands.end(),
        [](const MyPathCommand& command) {
            return command.type == MyPathCommand::Type::MoveTo;
        });
    const auto last = std::find_if(commands.rbegin(), commands.rend(),
        [](const MyPathCommand& command) {
            return command.type == MyPathCommand::Type::MoveTo ||
                command.type == MyPathCommand::Type::LineTo ||
                command.type == MyPathCommand::Type::CurveTo;
        });
    return first != commands.end() && last != commands.rend() &&
        (last->type == MyPathCommand::Type::LineTo ||
            last->type == MyPathCommand::Type::CurveTo) &&
        first->point == last->point;
}

int FirstMoveCommand(const MyPathCommandList& commands)
{
    for (size_t i = 0; i < commands.size(); ++i)
        if (commands[i].type == MyPathCommand::Type::MoveTo)
            return static_cast<int>(i);
    return -1;
}

int FirstCurveSegment(const MyPathCommandList& commands)
{
    const int move = FirstMoveCommand(commands);
    for (int i = move + 1; i >= 1 && static_cast<size_t>(i) < commands.size(); ++i) {
        if (commands[i].type == MyPathCommand::Type::Close ||
            commands[i].type == MyPathCommand::Type::MoveTo)
            return -1;
        if (commands[i].type == MyPathCommand::Type::LineTo ||
            commands[i].type == MyPathCommand::Type::CurveTo)
            return i;
    }
    return -1;
}

int LastVertexCommand(const MyPathCommandList& commands)
{
    for (int i = static_cast<int>(commands.size()) - 1; i >= 0; --i)
        if (commands[i].type == MyPathCommand::Type::LineTo ||
            commands[i].type == MyPathCommand::Type::CurveTo)
            return i;
    return -1;
}

void AlignClosedJoinHandles(MyPathCommandList& commands,
    const std::vector<bool>& smooth, bool firstHandleIsAuthoritative = false)
{
    if (!IsClosedPath(commands))
        return;
    const int firstSegment = FirstCurveSegment(commands);
    const int lastVertex = LastVertexCommand(commands);
    if (firstSegment < 0 || lastVertex < 0 ||
        commands[firstSegment].type != MyPathCommand::Type::CurveTo ||
        commands[lastVertex].type != MyPathCommand::Type::CurveTo)
        return;
    const int pointIndex = static_cast<int>(std::count_if(commands.begin(),
        commands.begin() + lastVertex + 1, [](const MyPathCommand& command) {
            return command.type == MyPathCommand::Type::MoveTo ||
                command.type == MyPathCommand::Type::LineTo ||
                command.type == MyPathCommand::Type::CurveTo;
        })) - 1;
    if (pointIndex < 0 || pointIndex >= static_cast<int>(smooth.size()) || !smooth[pointIndex])
        return;
    const MyPoint2D pivot = commands[lastVertex].point;
    if (firstHandleIsAuthoritative) {
        const double oppositeLength = Distance(commands[lastVertex].cpoint2, pivot);
        commands[lastVertex].cpoint2 = AlongOpposite(pivot,
            commands[firstSegment].cpoint1, oppositeLength);
    } else {
        const double oppositeLength = Distance(commands[firstSegment].cpoint1, pivot);
        commands[firstSegment].cpoint1 = AlongOpposite(pivot,
            commands[lastVertex].cpoint2, oppositeLength);
    }
}
}

CurveToolSet::Snapshot CurveToolSet::TakeSnapshot() const
{
    if (!m_editingCurve)
        return {};
    return {m_editingCurve->m_path, m_editingCurve->m_smoothPoints, m_tempC1, m_creating};
}

void CurveToolSet::RestoreSnapshot(const Snapshot& snapshot)
{
    if (!m_editingCurve)
        return;
    if (m_doc && m_doc->m_controller)
        m_doc->m_controller->SetNeedsDisplay(m_editingCurve->m_mouseBoundRect);
    m_editingCurve->m_path = snapshot.path;
    m_editingCurve->m_smoothPoints = snapshot.smooth;
    m_tempC1 = snapshot.tempC1;
    m_creating = snapshot.creating;
    m_editingCurve->UpdateBoundsForDoc(m_doc);
    if (m_mode == Mode::Edit && m_creating) {
        if (const auto* commands = std::get_if<MyPathCommandList>(&snapshot.path.content)) {
            for (auto it = commands->rbegin(); it != commands->rend(); ++it) {
                if (it->type == MyPathCommand::Type::MoveTo ||
                    it->type == MyPathCommand::Type::LineTo ||
                    it->type == MyPathCommand::Type::CurveTo) {
                    m_tempP1 = m_tempP2 = it->point;
                    break;
                }
            }
        }
        m_tempC2 = MyPoint2D::Invalid;
    }
    UpdateCanvas();
}

bool CurveToolSet::SnapshotChanged(const Snapshot& snapshot) const
{
    if (!m_editingCurve)
        return false;
    return !(m_editingCurve->m_path == snapshot.path) ||
        m_editingCurve->m_smoothPoints != snapshot.smooth ||
        m_tempC1 != snapshot.tempC1 ||
        m_creating != snapshot.creating;
}

void CurveToolSet::PushUndo(const Snapshot& snapshot)
{
    if (SnapshotChanged(snapshot)) {
        m_undo.push_back(snapshot);
        m_redo.clear();
    }
}

void CurveToolSet::UndoInternal()
{
    if (!HandlesInternalHistory() || m_undo.empty() || !m_editingCurve)
        return;
    m_redo.push_back(TakeSnapshot());
    Snapshot previous = std::move(m_undo.back());
    m_undo.pop_back();
    RestoreSnapshot(previous);
}

void CurveToolSet::RedoInternal()
{
    if (!HandlesInternalHistory() || m_redo.empty() || !m_editingCurve)
        return;
    m_undo.push_back(TakeSnapshot());
    Snapshot next = std::move(m_redo.back());
    m_redo.pop_back();
    RestoreSnapshot(next);
}

//  Curve::HIT_POINT_BASE (= the first MoveTo position) is the special case;
//  it will cause dragging the point, but double-click on it will close the curve.
//  so we show preview as eye-guide for closing the curve.
bool CurveToolSet::ShouldDrawCreatingPreview(Curve *curve) const
{
    if (m_mode == Mode::Edit && m_creating && m_editingCurve.get() == curve
        && m_tempP1.IsValid() && m_tempP2.IsValid() &&
        (m_mouseObjectHit == 0 || m_mouseObjectHit == Curve::HIT_POINT_BASE))
        return true;
    return false;
}

//  Curve::HIT_POINT_BASE (= the first MoveTo position) is the special case,
//  as in ShouldDrawCreatingPreview
bool CurveToolSet::IsClosing(Curve *curve) const
{
    if (m_mode == Mode::Edit && m_editingCurve.get() == curve &&
        m_creating && m_mouseObjectHit == Curve::HIT_POINT_BASE)
        return true;
    return false;
}

void CurveToolSet::UpdateCanvas()
{
    if (!m_doc || !m_doc->m_controller)
        return;
    if (m_editingCurve)
        m_doc->m_controller->SetNeedsDisplay(m_editingCurve->m_mouseBoundRect);
    m_doc->m_controller->UpdateObjectInfo(true);
}

wxCursor CurveToolSet::GetCursor()
{
    if (m_mode == Mode::Create)
        return wxCursor(wxCURSOR_PENCIL);
    if (m_mode == Mode::Edit && m_dragKind != DragKind::None)
        return wxCursor(wxCURSOR_HAND);
    if (m_mouseObjectHit >= Curve::HIT_POINT_BASE)
        return wxCursor(wxCURSOR_HAND);
    if (m_mouseObjectHit == Curve::HIT_SEGMENT)
        return wxCursor(wxCURSOR_CROSS);
    return wxCursor(wxCURSOR_PENCIL);
}

void CurveToolSet::EnterEditMode(const std::shared_ptr<Curve>& curve)
{
    if (!curve)
        return;
    auto content = curve->GetCommandList();
    if (!content)
        return;
    m_editingCurve = curve;
    m_mode = Mode::Edit;
    m_initialEdit = TakeSnapshot();
    m_undo.clear();
    m_redo.clear();
    m_dragKind = DragKind::None;
    m_dragged = false;
    m_addAnchorPending = false;
    m_createDragging = false;
    m_modifiedEdit = false;
    m_mouseObject = curve;
    if (IsClosedPath(*content)) {
        m_creating = false;
    } else {
        int idx = -1;
        if (content->size() == 1 && (*content)[0].type == MyPathCommand::Type::MoveTo) {
            idx = 0;
        } else {
            idx = LastVertexCommand(*content);
        }
        if (idx >= 0) {
            m_tempP1 = m_tempP2 = (*content)[idx].point;
            m_tempC1 = m_tempC2 = MyPoint2D::Invalid;
            m_creating = true;
        } else {
            m_creating = false;
        }
    }
    if (m_doc && m_doc->m_controller && m_doc->m_controller->m_canvas)
        m_doc->m_controller->m_canvas->SetCursor(GetCursor());
    UpdateCanvas();
}

void CurveToolSet::CreateAndEnterEditMode(MyPoint2D pos)
{
    if (!m_doc || !m_doc->m_controller)
        return;
    m_doc->ChangeSelection({});
    m_editingCurve = std::make_shared<Curve>();
    m_editingCurve->m_path = MyGraphicsPath{MyPathCommandList{}};
    m_editingCurve->m_path.MoveToPoint(pos);
    m_editingCurve->m_smoothPoints = {true};
    m_editingCurve->UpdateBoundsForDoc(m_doc);
    m_createdDuringMode = true;
    m_doc->GetUndoManager().SetUndoEnabled(false);
    m_doc->InsertAnObjectAtIndex(m_editingCurve, m_doc->m_objects.size(), false);
    m_doc->GetUndoManager().SetUndoEnabled(true);
    m_mouseObject = m_editingCurve;
//    m_mouseObjectHit = Curve::HIT_POINT_BASE;  //  Simulate hit to the first MoveTo point
    m_mouseObjectHit = 0;  //  Since we are not dragging this point, we pretend these is no hit
    EnterEditMode(m_editingCurve);
}

void CurveToolSet::DoMouseDown(wxMouseEvent& event, MyPoint2D pos)
{
    if (!m_doc || !m_doc->m_controller)
        return;
    m_dragStartPos = pos;
    m_dragged = false;

    //  Idle mode
    if (m_mode == Mode::Idle) {
        auto curve = lockAsCurve(m_mouseObject);
        if (curve && (m_mouseObjectHit == Curve::HIT_SEGMENT ||
            m_mouseObjectHit >= Curve::HIT_POINT_BASE)) {
            //  Mouse down on an existing Curve
            EnterEditMode(curve);
        } else {
            //  Mouse down on empty space
            CreateAndEnterEditMode(pos);
        }
        return;
    }

    if (m_mode != Mode::Edit || !m_editingCurve)
        return;

    m_doc->m_controller->SetNeedsDisplay(m_editingCurve->m_mouseBoundRect);

    //  If we are in creating mode and mouse is pressed in an empty space, then
    //  finalize one segment.
    if (m_creating && m_mouseObjectHit == 0) {
        FinalizeCreateSegment(pos);
        UpdatePreview(pos);
        m_modifiedEdit = m_modifiedEdit || SnapshotChanged(m_initialEdit);
        return;
    }

    //  Edit an existing curve
    //  Hit on a segment: split it
    if (m_mouseObjectHit == Curve::HIT_SEGMENT) {
        const Snapshot before = TakeSnapshot();
        SplitSegment(pos);
        PushUndo(before);
        m_modifiedEdit = m_modifiedEdit || SnapshotChanged(m_initialEdit);
        return;
    }
    //  Hit on an anchor: drag it
    if (m_mouseObjectHit >= Curve::HIT_POINT_BASE) {
        BeginDrag(m_mouseObjectHit);
        return;
    }
}

void CurveToolSet::DoMouseRightDown(wxMouseEvent& event, MyPoint2D pos)
{
    auto curve = m_mode == Mode::Idle ? lockAsCurve(m_mouseObject) : m_editingCurve;
    if (!curve)
        return;
    const int hit = curve->HitTestInDoc(pos, m_doc);
    if (hit < Curve::HIT_POINT_BASE || hit >= Curve::HIT_CONTROL1_BASE)
        return;
    if (m_mode == Mode::Idle)
        EnterEditMode(curve);
    curve->UpdateBoundsForDoc(m_doc);
    if (m_doc->m_controller)
        m_doc->m_controller->SetNeedsDisplay(curve->m_mouseBoundRect);
    const int commandIndex = hit - Curve::HIT_POINT_BASE;
    ShowPointMenu(commandIndex, event.GetPosition());
}

void CurveToolSet::UpdatePreview(MyPoint2D pos)
{
    if (!m_editingCurve || (m_mode != Mode::Create && m_mode != Mode::Edit))
        return;
    m_tempP2 = pos;
    if (!m_tempC1.IsValid()) {
        m_tempC2 = MyPoint2D::Invalid;
    } else {
        // Reflect the first handle across the perpendicular bisector of P1-P2.
        // This reverses its component along the segment while preserving its
        // perpendicular component (e.g. (7,15) becomes (-7,15)).
        const MyPoint2D base = m_tempP2 - m_tempP1;
        const double baseLength = base.GetVectorLength();
        if (baseLength > 1e-10) {
            const MyPoint2D axis = base / baseLength;
            const MyPoint2D midpoint = (m_tempP1 + m_tempP2) * 0.5;
            const MyPoint2D offset = m_tempC1 - midpoint;
            m_tempC2 = m_tempC1 - axis * (2.0 * DotProduct(offset, axis));
        } else {
            m_tempC2 = m_tempP2 - (m_tempC1 - m_tempP1);
        }
        const auto* commands = m_editingCurve->GetCommandList();
        if (commands && commands->size() >= 2 &&
            Distance(m_tempP2, commands->front().point) <= 5.0 /
                (m_doc && m_doc->m_controller && m_doc->m_controller->m_canvas
                    ? m_doc->m_controller->m_canvas->m_scaleDIP : 1.0)) {
            const auto& firstSegment = (*commands)[1];
            if (firstSegment.type == MyPathCommand::Type::CurveTo)
                m_tempC2 = AlongOpposite(m_tempP2, firstSegment.cpoint1,
                    Distance(m_tempC2, m_tempP2));
        }
    }
    if (m_doc->m_controller->m_canvas)
        m_doc->m_controller->m_canvas->Refresh(false);
}

//  Finalize the creating segment: called from DoMouseDown()
void CurveToolSet::FinalizeCreateSegment(MyPoint2D endpoint)
{
    if (!m_editingCurve || m_mode != Mode::Edit || !m_creating)
        return;
    const double scaleDIP = m_doc && m_doc->m_controller && m_doc->m_controller->m_canvas
        ? m_doc->m_controller->m_canvas->m_scaleDIP : 1.0;
    const double threshold = 1.0 / std::max(scaleDIP, 1e-6);
    auto* commands = m_editingCurve->GetCommandList();
    if (!commands || commands->empty())
        return;

    //  Does the point coincide with the start point?
    //  TODO: remove logic of closing from this method
    const bool closing = false && Distance(endpoint, commands->front().point) <=
        5.0 / std::max(scaleDIP, 1e-6);
    //if (closing)
    //    endpoint = commands->front().point;
    
    UpdatePreview(endpoint);

    //  Ignore this action if the last created segment is too short
    if (Distance(m_tempP1, endpoint) <= threshold) {
        return;
    }

    //  Ignore this action is closing and only one segment is present
    //if (closing && commands->size() <= 2)
    //    return;

    //  Add a new line/curve segment
    const Snapshot before = TakeSnapshot();
    if (m_tempC1.IsValid() && m_tempC2.IsValid())
        m_editingCurve->m_path.AddCurveToPoint(m_tempC1, m_tempC2, endpoint);
    else
        m_editingCurve->m_path.AddLineToPoint(endpoint);
    m_editingCurve->m_smoothPoints.push_back(true);

    if (false && closing) {
        m_editingCurve->m_path.CloseSubpath();
        PushUndo(before);
        m_editingCurve->UpdateBoundsForDoc(m_doc);
        m_creating = false;
        m_modifiedEdit = true;
        m_tempP1 = m_tempP2 = m_tempC1 = m_tempC2 = MyPoint2D::Invalid;
    } else {
        PushUndo(before);
        m_tempP1 = endpoint;
        m_tempP2 = endpoint;
        m_tempC1 = MyPoint2D::Invalid;
        m_tempC2 = MyPoint2D::Invalid;
    }
    m_editingCurve->UpdateBoundsForDoc(m_doc);
    UpdateCanvas();
}

void CurveToolSet::CloseCurve()
{
    if (!m_editingCurve || m_mode != Mode::Edit || !m_creating)
        return;
    const double scaleDIP = m_doc && m_doc->m_controller && m_doc->m_controller->m_canvas
        ? m_doc->m_controller->m_canvas->m_scaleDIP : 1.0;
    const double threshold = 1.0 / std::max(scaleDIP, 1e-6);
    auto* commands = m_editingCurve->GetCommandList();

    //  Ignore this action if only one segment is present
    if (!commands || commands->size() <= 2)
        return;

    //  Recalculate m_tempP2/m_tempC2 for the closing point (= initial MoveTo point)
    auto closingPoint = (*commands)[0].point;
    UpdatePreview(closingPoint);

    //  Add a new line/curve segment and close path
    const Snapshot before = TakeSnapshot();
    if (m_tempC1.IsValid() && m_tempC2.IsValid())
        m_editingCurve->m_path.AddCurveToPoint(m_tempC1, m_tempC2, closingPoint);
    else
        m_editingCurve->m_path.AddLineToPoint(closingPoint);
    m_editingCurve->m_smoothPoints.push_back(true);
    m_editingCurve->m_path.CloseSubpath();

    //  Clean up
    PushUndo(before);
    m_editingCurve->UpdateBoundsForDoc(m_doc);
    m_creating = false;
    m_modifiedEdit = true;
    m_tempP1 = m_tempP2 = m_tempC1 = m_tempC2 = MyPoint2D::Invalid;
    m_editingCurve->UpdateBoundsForDoc(m_doc);
    UpdateCanvas();
}

void CurveToolSet::DoMouseDragging(wxMouseEvent& event, MyPoint2D pos)
{
    if (m_editingCurve && m_doc && m_doc->m_controller) {
        m_doc->m_controller->SetNeedsDisplay(m_editingCurve->m_mouseBoundRect);
    }
    if (m_mode == Mode::Edit && m_creating && m_mouseObjectHit == 0) {
        m_dragged = Distance(pos, m_dragStartPos) > 1e-8;
        if (m_dragged) {
            m_tempC1 = pos;
            // The point at m_tempP1 is smooth only if its preceding
            // segment is also curved. Keep that segment's second handle
            // collinear with the new outgoing handle.
            auto* commands = m_editingCurve
                ? m_editingCurve->GetCommandList() : nullptr;
            if (commands && !commands->empty() &&
                commands->back().type == MyPathCommand::Type::CurveTo) {
                const int smooth = FindSmoothIndex(static_cast<int>(commands->size()) - 1);
                if (smooth >= 0 && smooth < static_cast<int>(m_editingCurve->m_smoothPoints.size()) &&
                    m_editingCurve->m_smoothPoints[smooth]) {
                    auto& incomingSegment = commands->back();
                    const double incomingLength = Distance(incomingSegment.cpoint2, m_tempP1);
                    incomingSegment.cpoint2 = AlongOpposite(m_tempP1, m_tempC1, incomingLength);
                    m_editingCurve->UpdateBoundsForDoc(m_doc);
                }
            }
        }
        UpdatePreview(pos);
        return;
    }
    if (m_mode != Mode::Edit || !m_editingCurve || m_dragKind == DragKind::None)
        return;
    m_dragged = true;
    ApplyDrag(pos);
    if (m_creating)
        UpdatePreview(pos);
}

void CurveToolSet::DoMouseUp(wxMouseEvent& event, MyPoint2D pos)
{
    if (m_editingCurve && m_doc && m_doc->m_controller) {
        m_doc->m_controller->SetNeedsDisplay(m_editingCurve->m_mouseBoundRect);
    }
    if (m_mode == Mode::Edit && m_creating && m_mouseObjectHit == 0) {
        const double scaleDIP = m_doc && m_doc->m_controller && m_doc->m_controller->m_canvas
            ? m_doc->m_controller->m_canvas->m_scaleDIP : 1.0;
        if (Distance(pos, m_dragStartPos) > 2.0 / std::max(scaleDIP, 1e-6))
            m_tempC1 = pos;
        else
            m_tempC1 = MyPoint2D::Invalid;
        if (m_tempC1.IsValid() && m_editingCurve) {
            auto* commands = m_editingCurve->GetCommandList();
            if (commands && !commands->empty() &&
                commands->back().type == MyPathCommand::Type::CurveTo) {
                const int smooth = FindSmoothIndex(static_cast<int>(commands->size()) - 1);
                if (smooth >= 0 && smooth < static_cast<int>(m_editingCurve->m_smoothPoints.size()) &&
                    m_editingCurve->m_smoothPoints[smooth]) {
                    auto& incomingSegment = commands->back();
                    const double incomingLength = Distance(incomingSegment.cpoint2, m_tempP1);
                    incomingSegment.cpoint2 = AlongOpposite(m_tempP1, m_tempC1, incomingLength);
                    m_editingCurve->UpdateBoundsForDoc(m_doc);
                }
            }
        }
        UpdatePreview(pos);
        m_createDragging = false;
        return;
    }

    if (m_mode == Mode::Edit && m_dragKind != DragKind::None) {
        const Snapshot before = m_dragSnapshot;
        const double scaleDIP = m_doc && m_doc->m_controller && m_doc->m_controller->m_canvas
            ? std::max(m_doc->m_controller->m_canvas->m_scaleDIP, 1e-6) : 1.0;
        if (m_dragged) {
            if (m_dragKind == DragKind::Control1 && m_editingCurve) {
                auto* commands = m_editingCurve->GetCommandList();
                if (commands && m_dragControlSegmentIndex >= 0 &&
                    static_cast<size_t>(m_dragControlSegmentIndex) < commands->size()) {
                    auto& segment = (*commands)[m_dragControlSegmentIndex];
                    const int start = FindPreviousVertexCommand(m_dragControlSegmentIndex);
                    if (start >= 0 && Distance(segment.cpoint1, commands->at(start).point) <
                        1.0 / scaleDIP) {
                        SetSegmentLinear(m_dragControlSegmentIndex);
                        const int smooth = FindSmoothIndex(start);
                        if (smooth >= 0 && smooth < static_cast<int>(m_editingCurve->m_smoothPoints.size()))
                            m_editingCurve->m_smoothPoints[smooth] = false;
                    }
                }
            } else if (m_dragKind == DragKind::Control2 && m_editingCurve) {
                auto* commands = m_editingCurve->GetCommandList();
                if (commands && m_dragControlSegmentIndex >= 0 &&
                    static_cast<size_t>(m_dragControlSegmentIndex) < commands->size() &&
                    Distance(commands->at(m_dragControlSegmentIndex).cpoint2,
                        commands->at(m_dragControlSegmentIndex).point) <
                            1.0 / scaleDIP)
                    SetSegmentLinear(m_dragControlSegmentIndex);
            }
            PushUndo(before);
            m_modifiedEdit = m_modifiedEdit || SnapshotChanged(m_initialEdit);
        }
        m_dragKind = DragKind::None;
        m_dragged = false;
        UpdateCanvas();
        if (m_doc->m_controller->m_canvas)
            m_doc->m_controller->m_canvas->SetCursor(GetCursor());
    }
}

void CurveToolSet::DoMouseMoving(wxMouseEvent& event, MyPoint2D pos)
{
    if (m_mode != Mode::Edit || !m_editingCurve) {
        ToolSet::DoMouseMoving(event, pos);
        return;
    }
    const int oldHit = m_mouseObjectHit;
    m_mouseObjectHit = m_editingCurve->HitTestInDoc(pos, m_doc);
    m_mouseObject = m_editingCurve;
    if (m_creating && m_mouseObjectHit == 0) {
        UpdatePreview(pos);
        return;
    }
    if (oldHit != m_mouseObjectHit)
        UpdateCanvas();
    if (m_doc && m_doc->m_controller && m_doc->m_controller->m_canvas)
        m_doc->m_controller->m_canvas->SetCursor(GetCursor());
    return;
}

void CurveToolSet::DoMouseDClick(wxMouseEvent &event, MyPoint2D pos)
{
    if (!m_doc || !m_doc->m_controller)
        return;
    if (m_mode != Mode::Edit || !m_editingCurve)
        return;
    if (m_creating && m_mouseObjectHit == Curve::HIT_POINT_BASE) {
        //  Double-click on the starting point of an open curve -> close it
        CloseCurve();
        UpdatePreview(pos);
        m_modifiedEdit = m_modifiedEdit || SnapshotChanged(m_initialEdit);
        return;
    }
}

int CurveToolSet::FindSmoothIndex(int commandIndex) const
{
    if (!m_editingCurve)
        return -1;
    const auto* commands = m_editingCurve->GetCommandList();
    if (!commands || commandIndex < 0 || static_cast<size_t>(commandIndex) >= commands->size())
        return -1;
    int index = 0;
    for (int i = 0; i <= commandIndex; ++i) {
        const auto type = commands->at(i).type;
        if (type == MyPathCommand::Type::MoveTo || type == MyPathCommand::Type::LineTo ||
            type == MyPathCommand::Type::CurveTo) {
            if (i == commandIndex)
                return index;
            ++index;
        }
    }
    return -1;
}

int CurveToolSet::FindPreviousVertexCommand(int commandIndex) const
{
    if (!m_editingCurve)
        return -1;
    const auto* commands = m_editingCurve->GetCommandList();
    if (!commands)
        return -1;
    for (int i = commandIndex - 1; i >= 0; --i) {
        if (commands->at(i).type == MyPathCommand::Type::Close)
            return -1;
        if (commands->at(i).type == MyPathCommand::Type::MoveTo ||
            commands->at(i).type == MyPathCommand::Type::LineTo ||
            commands->at(i).type == MyPathCommand::Type::CurveTo)
            return i;
    }
    return -1;
}

void CurveToolSet::BeginDrag(int hitCode)
{
    if (!m_editingCurve || hitCode < Curve::HIT_POINT_BASE)
        return;
    m_dragSnapshot = TakeSnapshot();
    m_dragMouseStart = m_dragStartPos;
    m_dragged = false;
    if (hitCode >= Curve::HIT_CONTROL2_BASE) {
        m_dragKind = DragKind::Control2;
        m_dragControlSegmentIndex = hitCode - Curve::HIT_CONTROL2_BASE;
    } else if (hitCode >= Curve::HIT_CONTROL1_BASE) {
        m_dragKind = DragKind::Control1;
        m_dragControlSegmentIndex = hitCode - Curve::HIT_CONTROL1_BASE;
    } else {
        m_dragKind = DragKind::Point;
        m_dragCommandIndex = hitCode - Curve::HIT_POINT_BASE;
        m_dragPointIndex = FindSmoothIndex(m_dragCommandIndex);
    }
}

void CurveToolSet::ApplyDrag(MyPoint2D pos)
{
    if (!m_editingCurve)
        return;
    RestoreSnapshot(m_dragSnapshot);
    auto* commands = m_editingCurve->GetCommandList();
    if (!commands)
        return;
    const double scaleDIP = m_doc && m_doc->m_controller && m_doc->m_controller->m_canvas
        ? std::max(m_doc->m_controller->m_canvas->m_scaleDIP, 1e-6) : 1.0;
    const MyPoint2D delta = pos - m_dragMouseStart;
    const bool closed = IsClosedPath(*commands);
    const int firstMove = closed ? FirstMoveCommand(*commands) : -1;
    const int firstSegment = closed ? FirstCurveSegment(*commands) : -1;
    const int lastVertex = closed ? LastVertexCommand(*commands) : -1;
    bool firstClosedHandleMoved = false;
    if (m_dragKind == DragKind::Point && m_dragCommandIndex >= 0 &&
        static_cast<size_t>(m_dragCommandIndex) < commands->size()) {
        commands->at(m_dragCommandIndex).point += delta;
        if (commands->at(m_dragCommandIndex).type == MyPathCommand::Type::CurveTo)
            commands->at(m_dragCommandIndex).cpoint2 += delta;
        const int next = m_dragCommandIndex + 1;
        if (next < static_cast<int>(commands->size()) &&
            commands->at(next).type == MyPathCommand::Type::CurveTo) {
            commands->at(next).cpoint1 += delta;
        } else if (next == static_cast<int>(commands->size()) && m_creating) {
            if (m_tempP1.IsValid())
                m_tempP1 += delta;
            if (m_tempC1.IsValid())
                m_tempC1 += delta;
        }
        if (closed && m_dragCommandIndex == lastVertex) {
            commands->at(firstMove).point += delta;
            if (firstSegment >= 0 && commands->at(firstSegment).type == MyPathCommand::Type::CurveTo)
                commands->at(firstSegment).cpoint1 += delta;
        } else if (closed && m_dragCommandIndex == firstMove) {
            commands->at(lastVertex).point += delta;
            if (commands->at(lastVertex).type == MyPathCommand::Type::CurveTo)
                commands->at(lastVertex).cpoint2 += delta;
        }
    } else if ((m_dragKind == DragKind::Control1 || m_dragKind == DragKind::Control2) &&
        m_dragControlSegmentIndex >= 0 &&
        static_cast<size_t>(m_dragControlSegmentIndex) < commands->size()) {
        auto& segment = commands->at(m_dragControlSegmentIndex);
        const int startCommand = FindPreviousVertexCommand(m_dragControlSegmentIndex);
        if (startCommand < 0)
            return;
        if (m_dragKind == DragKind::Control1) {
            const MyPoint2D pivot = commands->at(startCommand).point;
            const double oppositeLength = commands->at(startCommand).type == MyPathCommand::Type::CurveTo
                ? Distance(commands->at(startCommand).cpoint2, pivot) : 0.0;
            segment.cpoint1 += delta;
            const int smooth = FindSmoothIndex(startCommand);
            if (oppositeLength > 0.0 && smooth >= 0 && smooth < static_cast<int>(m_editingCurve->m_smoothPoints.size()) &&
                m_editingCurve->m_smoothPoints[smooth])
                commands->at(startCommand).cpoint2 = AlongOpposite(pivot,
                    segment.cpoint1, oppositeLength);
            firstClosedHandleMoved = closed && m_dragControlSegmentIndex == firstSegment;
        } else {
            const MyPoint2D pivot = segment.point;
            wxPoint2DDouble &nextC1 = (m_dragControlSegmentIndex + 1 < static_cast<int>(commands->size()) ?
                commands->at(m_dragControlSegmentIndex + 1).cpoint1 :
                m_tempC1);
            bool isCurve = (m_dragControlSegmentIndex + 1 < static_cast<int>(commands->size()) ?
                commands->at(m_dragControlSegmentIndex + 1).type == MyPathCommand::Type::CurveTo :
                m_tempC1.IsValid());
            const double oppositeLength = (isCurve ? Distance(nextC1, pivot) : 0.0);
            segment.cpoint2 += delta;
            const int smooth = FindSmoothIndex(m_dragControlSegmentIndex);
            if (oppositeLength > 0.0 && smooth >= 0 && smooth < static_cast<int>(m_editingCurve->m_smoothPoints.size()) &&
                m_editingCurve->m_smoothPoints[smooth])
                nextC1 = AlongOpposite(pivot, segment.cpoint2, oppositeLength);
        }
    }
    if (closed)
        AlignClosedJoinHandles(*commands, m_editingCurve->m_smoothPoints,
            firstClosedHandleMoved);
    m_editingCurve->UpdateBoundsForDoc(m_doc);
    if (m_doc->m_controller)
        m_doc->m_controller->SetNeedsDisplay(m_editingCurve->m_mouseBoundRect);
    (void)scaleDIP;
}

void CurveToolSet::SetSegmentLinear(int segmentCommandIndex)
{
    if (!m_editingCurve)
        return;
    auto* commands = m_editingCurve->GetCommandList();
    if (!commands || segmentCommandIndex < 0 ||
        static_cast<size_t>(segmentCommandIndex) >= commands->size())
        return;
    auto& command = commands->at(segmentCommandIndex);
    if (command.type == MyPathCommand::Type::CurveTo)
        command.type = MyPathCommand::Type::LineTo;
    const int smooth = FindSmoothIndex(segmentCommandIndex);
    if (smooth >= 0 && smooth < static_cast<int>(m_editingCurve->m_smoothPoints.size()))
        m_editingCurve->m_smoothPoints[smooth] = false;
}

void CurveToolSet::SplitSegment(MyPoint2D pos)
{
    if (!m_editingCurve)
        return;
    auto* commands = m_editingCurve->GetCommandList();
    if (!commands)
        return;
    int index = -1;
    double t = 0.0;
    const double scaleDIP = m_doc && m_doc->m_controller && m_doc->m_controller->m_canvas
        ? std::max(m_doc->m_controller->m_canvas->m_scaleDIP, 1e-6) : 1.0;
    if (!m_editingCurve->m_path.HitTest(pos, markerPixels / scaleDIP, &index, &t) ||
        index < 0 || static_cast<size_t>(index) >= commands->size())
        return;
    const int startIndex = FindPreviousVertexCommand(index);
    if (startIndex < 0)
        return;
    const MyPoint2D p0 = commands->at(startIndex).point;
    const MyPoint2D p3 = commands->at(index).point;
    if (Distance(pos, p0) < 2.0 * markerPixels / scaleDIP ||
        Distance(pos, p3) < 2.0 * markerPixels / scaleDIP)
        return;
    auto& segment = commands->at(index);
    const int smoothIndex = FindSmoothIndex(index);
    if (segment.type == MyPathCommand::Type::LineTo) {
        const MyPoint2D oldEnd = segment.point;
        const MyPoint2D split = Lerp(p0, oldEnd, std::clamp(t, 0.0, 1.0));
        segment.point = split;
        MyPathCommand second{MyPathCommand::Type::LineTo, oldEnd};
        commands->insert(commands->begin() + index + 1, second);
        const size_t insertAt = smoothIndex >= 0 ? static_cast<size_t>(smoothIndex) : m_editingCurve->m_smoothPoints.size();
        m_editingCurve->m_smoothPoints.insert(m_editingCurve->m_smoothPoints.begin() + insertAt, false);
    } else if (segment.type == MyPathCommand::Type::CurveTo) {
        const MyPoint2D p1 = segment.cpoint1;
        const MyPoint2D p2 = segment.cpoint2;
        const double u = std::clamp(t, 0.0, 1.0);
        const MyPoint2D a = Lerp(p0, p1, u);
        const MyPoint2D b = Lerp(p1, p2, u);
        const MyPoint2D c = Lerp(p2, p3, u);
        const MyPoint2D d = Lerp(a, b, u);
        const MyPoint2D e = Lerp(b, c, u);
        const MyPoint2D split = Lerp(d, e, u);
        segment.cpoint1 = a;
        segment.cpoint2 = d;
        segment.point = split;
        MyPathCommand second{MyPathCommand::Type::CurveTo, p3, e, c};
        commands->insert(commands->begin() + index + 1, second);
        const size_t insertAt = smoothIndex >= 0 ? static_cast<size_t>(smoothIndex) : m_editingCurve->m_smoothPoints.size();
        m_editingCurve->m_smoothPoints.insert(m_editingCurve->m_smoothPoints.begin() + insertAt, true);
    } else {
        return;
    }
    m_editingCurve->UpdateBoundsForDoc(m_doc);
    UpdateCanvas();
}

void CurveToolSet::ApplyPointCommand(int commandIndex, int action)
{
    if (!m_editingCurve)
        return;
    auto* commands = m_editingCurve->GetCommandList();
    if (!commands || commandIndex < 0 || static_cast<size_t>(commandIndex) >= commands->size())
        return;
    const int smoothIndex = FindSmoothIndex(commandIndex);
    if (smoothIndex < 0 || smoothIndex >= static_cast<int>(m_editingCurve->m_smoothPoints.size()))
        return;
    auto ensureCurve = [&](int segmentIndex) {
        if (segmentIndex < 0 || static_cast<size_t>(segmentIndex) >= commands->size())
            return;
        auto& seg = commands->at(segmentIndex);
        if (seg.type != MyPathCommand::Type::LineTo)
            return;
        const int start = FindPreviousVertexCommand(segmentIndex);
        if (start < 0)
            return;
        const MyPoint2D p0 = commands->at(start).point;
        const MyPoint2D p3 = seg.point;
        seg.type = MyPathCommand::Type::CurveTo;
        seg.cpoint1 = Lerp(p0, p3, 1.0 / 3.0);
        seg.cpoint2 = Lerp(p0, p3, 2.0 / 3.0);
    };
    const Snapshot before = TakeSnapshot();
    if (action == 0 || action == 1) { // Smooth / Corner
        int previous = (commands->at(commandIndex).type == MyPathCommand::Type::MoveTo)
            ? -1 : commandIndex;
        int next = commandIndex + 1 < static_cast<int>(commands->size()) &&
            commands->at(commandIndex + 1).type != MyPathCommand::Type::Close
            ? commandIndex + 1 : -1;
        const bool closed = IsClosedPath(*commands);
        if (closed && commandIndex == LastVertexCommand(*commands))
            next = FirstCurveSegment(*commands);
        else if (closed && commandIndex == FirstMoveCommand(*commands))
            previous = LastVertexCommand(*commands);
        ensureCurve(previous);
        ensureCurve(next);
        m_editingCurve->m_smoothPoints[smoothIndex] = (action == 0);
        if (action == 0 && previous >= 0 && next >= 0 &&
            commands->at(previous).type == MyPathCommand::Type::CurveTo &&
            commands->at(next).type == MyPathCommand::Type::CurveTo) {
            const MyPoint2D pivot = commands->at(commandIndex).point;
            const MyPoint2D incoming = commands->at(previous).cpoint2;
            auto& outgoing = commands->at(next).cpoint1;
            outgoing = AlongOpposite(pivot, incoming, Distance(outgoing, pivot));
        }
        if (action == 0 && closed && commandIndex == LastVertexCommand(*commands))
            AlignClosedJoinHandles(*commands, m_editingCurve->m_smoothPoints);
    } else if (action == 2) { // Linearize next
        int next = commandIndex + 1 < static_cast<int>(commands->size()) &&
            commands->at(commandIndex + 1).type != MyPathCommand::Type::Close
            ? commandIndex + 1 : -1;
        if (IsClosedPath(*commands) && commandIndex == LastVertexCommand(*commands))
            next = FirstCurveSegment(*commands);
        if (next >= 0) {
            SetSegmentLinear(next);
            m_editingCurve->m_smoothPoints[smoothIndex] = false;
        }
    } else if (action == 3) { // Linearize last
        int previous = commands->at(commandIndex).type != MyPathCommand::Type::MoveTo
            ? commandIndex : -1;
        if (IsClosedPath(*commands) && commandIndex == FirstMoveCommand(*commands))
            previous = LastVertexCommand(*commands);
        if (previous >= 0)
            SetSegmentLinear(previous);
    } else if (action == 4) {
        RemovePoint(commandIndex);
    } else if (action == 5) {
        FinishMode(true);
        return;
    }
    PushUndo(before);
    m_modifiedEdit = m_modifiedEdit || SnapshotChanged(m_initialEdit);
    m_editingCurve->UpdateBoundsForDoc(m_doc);
    UpdateCanvas();
}

void CurveToolSet::RemovePoint(int commandIndex)
{
    auto* commands = m_editingCurve
        ? m_editingCurve->GetCommandList() : nullptr;
    if (!commands || commandIndex < 0 || static_cast<size_t>(commandIndex) >= commands->size())
        return;
    const int smooth = FindSmoothIndex(commandIndex);
    if (smooth >= 0 && smooth < static_cast<int>(m_editingCurve->m_smoothPoints.size()))
        m_editingCurve->m_smoothPoints.erase(m_editingCurve->m_smoothPoints.begin() + smooth);

    if (commands->at(commandIndex).type == MyPathCommand::Type::MoveTo) {
        if (commandIndex + 1 >= static_cast<int>(commands->size())) {
            commands->clear();
        } else {
            auto& next = commands->at(commandIndex + 1);
            next.type = MyPathCommand::Type::MoveTo;
            commands->erase(commands->begin() + commandIndex);
        }
    } else {
        const bool closedTail = commandIndex + 1 < static_cast<int>(commands->size()) &&
            commands->at(commandIndex + 1).type == MyPathCommand::Type::Close;
        if (closedTail) {
            commands->erase(commands->begin() + commandIndex, commands->begin() + commandIndex + 2);
        } else if (commandIndex + 1 >= static_cast<int>(commands->size())) {
            commands->erase(commands->begin() + commandIndex);
        } else {
            // Bridge an interior deletion with the outgoing segment.
            const auto& incoming = commands->at(commandIndex);
            auto& outgoing = commands->at(commandIndex + 1);
            if (incoming.type == MyPathCommand::Type::CurveTo &&
                outgoing.type == MyPathCommand::Type::CurveTo)
                outgoing.cpoint1 = incoming.cpoint1;
            commands->at(commandIndex) = commands->at(commandIndex + 1);
            commands->erase(commands->begin() + commandIndex + 1);
        }
    }
    const size_t vertexCount = std::count_if(commands->begin(), commands->end(),
        [](const MyPathCommand& command) {
            return command.type == MyPathCommand::Type::MoveTo ||
                command.type == MyPathCommand::Type::LineTo ||
                command.type == MyPathCommand::Type::CurveTo;
        });
    m_editingCurve->m_smoothPoints.resize(vertexCount, false);
}

void CurveToolSet::DisconnectClosedPoint(int commandIndex)
{
    if (!m_editingCurve)
        return;
    auto* commands = m_editingCurve->GetCommandList();
    if (!commands || !IsClosedPath(*commands))
        return;

    const Snapshot before = TakeSnapshot();
    const int firstMove = FirstMoveCommand(*commands);
    const int lastVertex = LastVertexCommand(*commands);
    if (firstMove < 0 || lastVertex < 0)
        return;

    //  Array of vertex information; index at MyPathCommandList and pos
    struct VertexInfo { int commandIndex; MyPoint2D point; };
    std::vector<VertexInfo> vertices;
    for (size_t i = 0; i < commands->size(); ++i) {
        const auto type = commands->at(i).type;
        //  We can safely ignore MoveTo here, because for closed curves
        //  CurveTo command always hits rather than MoveTo
        if (type == MyPathCommand::Type::LineTo ||
            type == MyPathCommand::Type::CurveTo)
            vertices.push_back({static_cast<int>(i), commands->at(i).point});
    }

    //  The index of vertex information for the selected point
    int selected = -1;
    for (int i = 0; i < static_cast<int>(vertices.size()); ++i) {
        if (vertices[i].commandIndex == commandIndex) {
            selected = i;
            break;
        }
    }
    if (selected < 0)
        return;

    //  Original and duplicated positions
    const MyPoint2D original = vertices[selected].point;
    const double scaleDIP = m_doc && m_doc->m_controller && m_doc->m_controller->m_canvas
        ? std::max(m_doc->m_controller->m_canvas->m_scaleDIP, 1e-6) : 1.0;
    const MyPoint2D duplicate = original + MyPoint2D{markerPixels / (2.0 * scaleDIP), 0.0};

    //  New path command list for the open path
    //  Start with the original point position
    MyPathCommandList opened;
    opened.push_back({MyPathCommand::Type::MoveTo, original});

    std::vector<bool> smooth;
    const int selectedSmooth = FindSmoothIndex(commandIndex);
    smooth.push_back(selectedSmooth >= 0 && selectedSmooth < static_cast<int>(m_editingCurve->m_smoothPoints.size())
        ? m_editingCurve->m_smoothPoints[selectedSmooth] : false);

    //  Append path commands for each vertices
    const int count = static_cast<int>(vertices.size());
    MyPoint2D tempC1 = MyPoint2D::Invalid;
    for (int step = 1; step <= count; ++step) {
        const int target = (selected + step) % count;
        const int sourceCommand = vertices[target].commandIndex;
        if (commands->at(sourceCommand).type == MyPathCommand::Type::MoveTo)
            continue;

        MyPathCommand segment = commands->at(sourceCommand);
        if (step == count) {
            //  Replace the destination point with duplicate
            segment.point = duplicate;
        } else if (step == 1) {
            //  Record the control point if available
            if (segment.type == MyPathCommand::Type::CurveTo) {
                tempC1 = segment.cpoint1 - original + duplicate;
            }
        }
        opened.push_back(segment);

        const int sourceSmooth = FindSmoothIndex(sourceCommand);
        smooth.push_back(sourceSmooth >= 0 && sourceSmooth < static_cast<int>(m_editingCurve->m_smoothPoints.size())
            ? m_editingCurve->m_smoothPoints[sourceSmooth] : false);
    }

    int newLastVertex = LastVertexCommand(opened);
    m_editingCurve->m_path = MyGraphicsPath{opened};
    m_editingCurve->m_smoothPoints = smooth;
    m_editingCurve->UpdateBoundsForDoc(m_doc);
    PushUndo(before);
    m_modifiedEdit = true; // SnapshotChanged(m_initialEdit) is always true in this case

    //  Switch to the Create mode
    m_mode = Mode::Edit;
    m_creating = true;
    m_mouseObject = m_editingCurve;
    m_mouseObjectHit = newLastVertex;
    m_tempP1 = duplicate;
    m_tempP2 = duplicate;
    m_tempC1 = tempC1;
    m_tempC2 = MyPoint2D::Invalid;
    m_dragStartPos = duplicate;
    m_dragged = false;
}

std::shared_ptr<Curve> CloneCurveForSplit(const std::shared_ptr<Curve>& source,
    const MyPathCommandList& commands, const std::vector<bool>& smooth)
{
    auto result = std::make_shared<Curve>();
    result->m_path = MyGraphicsPath{commands};
    result->m_smoothPoints = smooth;
    result->m_width = source->m_width;
    result->m_color = source->m_color;
    result->m_fillColor = source->m_fillColor;
    result->m_startMarker = source->m_startMarker;
    result->m_endMarker = source->m_endMarker;
    result->m_comment = source->m_comment;
    return result;
}

void CurveToolSet::DisconnectOpenPoint(int commandIndex, bool disconnectLast)
{
    if (!m_editingCurve || !m_doc)
        return;
    auto* commands = m_editingCurve->GetCommandList();
    if (!commands || IsClosedPath(*commands) || commandIndex < 0 ||
        static_cast<size_t>(commandIndex) >= commands->size())
        return;

    const int focusSmooth = FindSmoothIndex(commandIndex);
    if (focusSmooth < 0)
        return;

    if (commandIndex == 0 || commandIndex + 1 >= static_cast<int>(commands->size()))
        return;

    MyPathCommandList firstCommands(commands->begin(), commands->begin() + commandIndex + 1);
    MyPathCommandList secondCommands;
    const MyPoint2D duplicatePoint = commands->at(commandIndex).point;
    secondCommands.push_back({MyPathCommand::Type::MoveTo, duplicatePoint});
    secondCommands.insert(secondCommands.end(), commands->begin() + commandIndex + 1, commands->end());

    std::vector<bool> firstSmooth(m_editingCurve->m_smoothPoints.begin(),
        m_editingCurve->m_smoothPoints.begin() + focusSmooth + 1);
    std::vector<bool> secondSmooth;
    secondSmooth.push_back(m_editingCurve->m_smoothPoints[focusSmooth]);
    if (focusSmooth + 1 < static_cast<int>(m_editingCurve->m_smoothPoints.size()))
        secondSmooth.insert(secondSmooth.end(), m_editingCurve->m_smoothPoints.begin() + focusSmooth + 1,
            m_editingCurve->m_smoothPoints.end());

    const size_t presentIndex = m_doc->IndexOfObject(m_editingCurve.get());
    if (presentIndex == SIZE_MAX)
        return;
    
    m_modifiedEdit = true; // SnapshotChanged(m_initialEdit) is always true in this case

    if (m_createdDuringMode) {
        //  If the editing curve is a new object, register "deleting" it as a *separate*
        //  undo operation. When undo command is invoked, the deletion of the newly splitted
        //  curve and restoration of the original curve come first, and then deletion of the
        //  original curve (= newly created curve) comes.
        RegisterDocumentUndo();
        m_doc->GetUndoManager().EndUndoGrouping();
        //  Fake as if the curve start editing with the present state
        m_createdDuringMode = false;
        m_initialEdit = TakeSnapshot();
        m_modifiedEdit = true;
    }

    if (disconnectLast) {
        auto firstCurve = CloneCurveForSplit(m_editingCurve, firstCommands, firstSmooth);
        m_editingCurve->m_path = MyGraphicsPath{secondCommands};
        m_editingCurve->m_smoothPoints = secondSmooth;
        RegisterDocumentUndo();
        m_doc->InsertAnObjectAtIndex(firstCurve, presentIndex, true);
        m_editingCurve->UpdateBoundsForDoc(m_doc);
        firstCurve->UpdateBoundsForDoc(m_doc);
    } else {
        auto secondCurve = CloneCurveForSplit(m_editingCurve, secondCommands, secondSmooth);
        m_editingCurve->m_path = MyGraphicsPath{firstCommands};
        m_editingCurve->m_smoothPoints = firstSmooth;
        RegisterDocumentUndo();
        m_doc->InsertAnObjectAtIndex(secondCurve, presentIndex + 1, true);
        m_editingCurve->UpdateBoundsForDoc(m_doc);
        secondCurve->UpdateBoundsForDoc(m_doc);
    }

    //  New editing starts with the remaining Curve
    m_initialEdit = TakeSnapshot();
    m_undo.clear();
    m_redo.clear();
    m_modifiedEdit = false;
    UpdateCanvas();
}

void CurveToolSet::ConnectBothEnds(int commandIndex)
{
    CloseCurve();
    m_modifiedEdit = m_modifiedEdit || SnapshotChanged(m_initialEdit);
}

void CurveToolSet::ShowPointMenu(int commandIndex, const wxPoint& screenPosition)
{
    if (!m_doc || !m_doc->m_controller || !m_doc->m_controller->m_canvas)
        return;
    wxMenu menu;
    menu.Append(MENU_SMOOTH, _("Smooth"));
    menu.Append(MENU_CORNER, _("Corner"));
    menu.AppendSeparator();
    menu.Append(MENU_LINEARIZE_NEXT, _("Linearize Next"));
    menu.Append(MENU_LINEARIZE_LAST, _("Linearize Last"));
    menu.AppendSeparator();
    const auto* commands = m_editingCurve
        ? m_editingCurve->GetCommandList() : nullptr;
    if (commands && IsClosedPath(*commands))
        menu.Append(MENU_DISCONNECT, _("Disconnect"));
    else if (commands) {
        auto item = menu.Append(MENU_CLOSE_CURVE, _("Close Path"));
        item->Enable(commands->size() >= 3);
        menu.Append(MENU_DISCONNECT_NEXT, _("Disconnect Next"));
        menu.Append(MENU_DISCONNECT_LAST, _("Disconnect Last"));
    }
    menu.AppendSeparator();
    menu.Append(MENU_REMOVE, _("Remove Point"));
    menu.Append(MENU_FINISH, _("Finish"));
    auto* canvas = m_doc->m_controller->m_canvas;
    wxEvtHandler menuHandler;
    menuHandler.Bind(wxEVT_MENU, [this, commandIndex](wxCommandEvent& event) {
        if (event.GetId() == MENU_SMOOTH)
            ApplyPointCommand(commandIndex, 0);
        else if (event.GetId() == MENU_CORNER)
            ApplyPointCommand(commandIndex, 1);
        else if (event.GetId() == MENU_LINEARIZE_NEXT)
            ApplyPointCommand(commandIndex, 2);
        else if (event.GetId() == MENU_LINEARIZE_LAST)
            ApplyPointCommand(commandIndex, 3);
        else if (event.GetId() == MENU_DISCONNECT)
            DisconnectClosedPoint(commandIndex);
        else if (event.GetId() == MENU_CLOSE_CURVE)
            ConnectBothEnds(commandIndex);
        else if (event.GetId() == MENU_DISCONNECT_LAST)
            DisconnectOpenPoint(commandIndex, true);
        else if (event.GetId() == MENU_DISCONNECT_NEXT)
            DisconnectOpenPoint(commandIndex, false);
        else if (event.GetId() == MENU_REMOVE)
            ApplyPointCommand(commandIndex, 4);
        else if (event.GetId() == MENU_FINISH)
            ApplyPointCommand(commandIndex, 5);
    }, MENU_FIRST, MENU_END);
    canvas->PushEventHandler(&menuHandler);
    canvas->PopupMenu(&menu, screenPosition);
    canvas->PopEventHandler(false);
}

void CurveToolSet::RegisterDocumentUndo()
{
    if (m_createdDuringMode) {
        const auto* commands = m_editingCurve->GetCommandList();
        const bool hasSegment = commands && LastVertexCommand(*commands) >= 0;
        if (hasSegment) {
            m_doc->GetUndoManager().RegisterUndo([doc = m_doc, curve = m_editingCurve]() {
                const size_t index = doc->IndexOfObject(curve.get());
                if (index != SIZE_MAX)
                    doc->RemoveAnObjectAtIndex(index);
            });
        }
    } else if (m_mode == Mode::Edit && m_modifiedEdit &&
        SnapshotChanged(m_initialEdit)) {
        CurvePosInfo old{m_initialEdit.path, m_initialEdit.smooth};
        m_doc->GetUndoManager().RegisterUndo(
            [doc = m_doc, curve = m_editingCurve, old = std::move(old)]() {
            if (curve)
                curve->RestorePositionInDoc(doc, old);
        });
    }
}

void CurveToolSet::FinishMode(bool commit)
{
    if (!m_doc || !m_editingCurve)
        return;
    const Mode oldMode = m_mode;
    //  Handle the case where no segment is present
    const auto* commands = m_editingCurve->GetCommandList();
    const bool hasSegment = commands && LastVertexCommand(*commands) >= 0;
    if (!hasSegment) {
        //  Remove the curve object (whether it is newly created or not)
        //  Register undo when commit is true and the object is not newly created
        const bool commitRemoveUndoAction = commit && !m_createdDuringMode;
        const size_t index = m_doc->IndexOfObject(m_editingCurve.get());
        //  The curve object is removed
        if (index != SIZE_MAX) {
            m_doc->RemoveAnObjectAtIndex(index, commitRemoveUndoAction);
        }
    } else {
        if (commit)
            RegisterDocumentUndo();
    }

    m_mode = Mode::Idle;
    m_editingCurve.reset();
    m_undo.clear();
    m_redo.clear();
    m_dragKind = DragKind::None;
    m_dragCommandIndex = m_dragPointIndex = m_dragControlSegmentIndex = -1;
    m_dragged = m_createDragging = m_modifiedEdit = false;
    m_createdDuringMode = false;
    m_tempP1 = m_tempC1 = m_tempC2 = m_tempP2 = MyPoint2D::Invalid;
    m_initialEdit = {};
    m_dragSnapshot = {};
    m_mouseObject.reset();
    m_mouseObjectHit = 0;
    if (m_doc->m_controller) {
        m_doc->m_controller->SetNeedsDisplay();
        m_doc->m_controller->UpdateObjectInfo(true);
        if (m_doc->m_controller->m_canvas)
            m_doc->m_controller->m_canvas->SetCursor(GetCursor());
    }
}

void CurveToolSet::DoKey(wxKeyEvent& event)
{
    const int key = event.GetKeyCode();
    const bool keyDown = event.GetEventType() == wxEVT_KEY_DOWN ||
        event.GetEventType() == wxEVT_CHAR_HOOK;
    if (keyDown && HandlesInternalHistory() && (event.CmdDown() || event.ControlDown())) {
        if (key == 'Z' || key == 'z') {
            if (event.ShiftDown()) RedoInternal(); else UndoInternal();
            return;
        }
        if (key == 'Y' || key == 'y') {
            RedoInternal();
            return;
        }
    }
    if (keyDown && HandlesInternalHistory() &&
        (key == WXK_ESCAPE || key == WXK_RETURN || key == WXK_NUMPAD_ENTER)) {
        FinishMode(true);
        return;
    }
    ToolSet::DoKey(event);
}

void CurveToolSet::CleanUp()
{
    if (m_mode != Mode::Idle)
        FinishMode(true);
    ToolSet::CleanUp();
}

