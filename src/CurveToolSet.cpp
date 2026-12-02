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
    return {m_editingCurve->m_path, m_editingCurve->m_smoothPoints};
}

void CurveToolSet::RestoreSnapshot(const Snapshot& snapshot)
{
    if (!m_editingCurve)
        return;
    if (m_doc && m_doc->m_controller)
        m_doc->m_controller->SetNeedsDisplay(m_editingCurve->m_mouseBoundRect);
    m_editingCurve->m_path = snapshot.path;
    m_editingCurve->m_smoothPoints = snapshot.smooth;
    m_editingCurve->UpdateBoundsForDoc(m_doc);
    if (m_mode == Mode::Create) {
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
        m_tempC1 = m_tempC2 = MyPoint2D::Invalid;
    }
    UpdateCanvas();
}

bool CurveToolSet::SnapshotChanged(const Snapshot& snapshot) const
{
    if (!m_editingCurve)
        return false;
    return !(m_editingCurve->m_path == snapshot.path) ||
        m_editingCurve->m_smoothPoints != snapshot.smooth;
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

void CurveToolSet::EnterCreateMode(MyPoint2D pos)
{
    if (!m_doc || !m_doc->m_controller)
        return;
    m_doc->ChangeSelection({});
    m_editingCurve = std::make_shared<Curve>();
    m_editingCurve->m_path = MyGraphicsPath{MyPathCommandList{}};
    m_editingCurve->m_path.MoveToPoint(pos);
    m_editingCurve->m_smoothPoints = {true};
    m_editingCurve->UpdateBoundsForDoc(m_doc);
    m_doc->GetUndoManager().SetUndoEnabled(false);
    m_doc->InsertAnObjectAtIndex(m_editingCurve, m_doc->m_objects.size(), false);
    m_doc->GetUndoManager().SetUndoEnabled(true);
    m_mode = Mode::Create;
    m_mouseObject = m_editingCurve;
    m_mouseObjectHit = Curve::HIT_POINT_BASE;
    m_tempP1 = pos;
    m_tempP2 = pos;
    m_tempC1 = MyPoint2D::Invalid;
    m_tempC2 = MyPoint2D::Invalid;
    m_dragStartPos = pos;
    m_dragged = false;
    m_createDragging = true;
    m_createdDuringMode = true;
    m_initialEdit = TakeSnapshot();
    m_undo.clear();
    m_redo.clear();
    if (m_doc->m_controller->m_canvas)
        m_doc->m_controller->m_canvas->SetCursor(GetCursor());
    UpdateCanvas();
}

void CurveToolSet::EnterEditMode(const std::shared_ptr<Curve>& curve)
{
    if (!curve)
        return;
    m_editingCurve = curve;
    m_mode = Mode::Edit;
    m_initialEdit = TakeSnapshot();
    m_undo.clear();
    m_redo.clear();
    m_dragKind = DragKind::None;
    m_modifiedEdit = false;
    m_mouseObject = curve;
    if (m_doc && m_doc->m_controller && m_doc->m_controller->m_canvas)
        m_doc->m_controller->m_canvas->SetCursor(GetCursor());
    UpdateCanvas();
}

void CurveToolSet::DoMouseDown(wxMouseEvent& event, MyPoint2D pos)
{
    if (!m_doc || !m_doc->m_controller)
        return;
    if (m_mode == Mode::Idle) {
        auto curve = lockAsCurve(m_mouseObject);
        if (curve && (m_mouseObjectHit == Curve::HIT_SEGMENT ||
            m_mouseObjectHit >= Curve::HIT_POINT_BASE)) {
            EnterEditMode(curve);
            return;
        }
        EnterCreateMode(pos);
        return;
    }

    if (m_mode == Mode::Create) {
        if (!m_editingCurve)
            return;
        FinalizeCreateSegment(pos);
        if (m_mode == Mode::Create) {
            m_dragStartPos = pos;
            m_dragged = false;
            m_createDragging = true;
        }
        return;
    }

    if (m_mode == Mode::Edit && m_editingCurve) {
        const int hit = m_editingCurve->HitTestInDoc(pos, m_doc);
        m_mouseObjectHit = hit;
        m_dragStartPos = pos;
        if (hit == Curve::HIT_SEGMENT) {
            const Snapshot before = TakeSnapshot();
            SplitSegment(pos);
            PushUndo(before);
            m_modifiedEdit = m_modifiedEdit || SnapshotChanged(m_initialEdit);
            return;
        }
        BeginDrag(hit);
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
    const int commandIndex = hit - Curve::HIT_POINT_BASE;
    ShowPointMenu(commandIndex, event.GetPosition());
}

void CurveToolSet::UpdatePreview(MyPoint2D pos)
{
    if (!m_editingCurve || m_mode != Mode::Create)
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
        const auto* commands = std::get_if<MyPathCommandList>(&m_editingCurve->m_path.content);
        if (commands && commands->size() >= 2 &&
            Distance(m_tempP2, commands->front().point) <= 5.0 /
                (m_doc && m_doc->m_controller && m_doc->m_controller->m_canvas
                    ? m_doc->m_controller->m_canvas->m_scale : 1.0)) {
            const auto& firstSegment = (*commands)[1];
            if (firstSegment.type == MyPathCommand::Type::CurveTo)
                m_tempC2 = AlongOpposite(m_tempP2, firstSegment.cpoint1,
                    Distance(m_tempC2, m_tempP2));
        }
    }
    if (m_doc->m_controller->m_canvas)
        m_doc->m_controller->m_canvas->Refresh(false);
}

void CurveToolSet::FinalizeCreateSegment(MyPoint2D endpoint)
{
    if (!m_editingCurve || m_mode != Mode::Create)
        return;
    const double scale = m_doc && m_doc->m_controller && m_doc->m_controller->m_canvas
        ? m_doc->m_controller->m_canvas->m_scale : 1.0;
    const double threshold = 1.0 / std::max(scale, 1e-6);
    auto* commands = std::get_if<MyPathCommandList>(&m_editingCurve->m_path.content);
    if (!commands || commands->empty())
        return;
    const bool closing = Distance(endpoint, commands->front().point) <=
        5.0 / std::max(scale, 1e-6);
    if (closing)
        endpoint = commands->front().point;
    UpdatePreview(endpoint);
    if (Distance(m_tempP1, endpoint) <= threshold) {
        const bool hasSegment = std::any_of(commands->begin(), commands->end(),
            [](const MyPathCommand& command) {
                return command.type == MyPathCommand::Type::LineTo ||
                    command.type == MyPathCommand::Type::CurveTo;
            });
        if (closing && !hasSegment)
            FinishMode(false);
        return;
    }

    const Snapshot before = TakeSnapshot();
    if (m_tempC1.IsValid() && m_tempC2.IsValid())
        m_editingCurve->m_path.AddCurveToPoint(m_tempC1, m_tempC2, endpoint);
    else
        m_editingCurve->m_path.AddLineToPoint(endpoint);
    m_editingCurve->m_smoothPoints.push_back(true);

    if (closing) {
        if (commands->size() <= 2) {
            m_editingCurve->m_path = before.path;
            m_editingCurve->m_smoothPoints = before.smooth;
            FinishMode(false);
            return;
        }
        m_editingCurve->m_path.CloseSubpath();
        PushUndo(before);
        m_editingCurve->UpdateBoundsForDoc(m_doc);
        m_mode = Mode::Edit;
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

void CurveToolSet::DoMouseDragging(wxMouseEvent& event, MyPoint2D pos)
{
    if (m_mode == Mode::Create) {
        if (m_createDragging) {
            m_dragged = Distance(pos, m_dragStartPos) > 1e-8;
            if (m_dragged) {
                m_tempC1 = pos;
                // The point at m_tempP1 is smooth only if its preceding
                // segment is also curved. Keep that segment's second handle
                // collinear with the new outgoing handle.
                auto* commands = m_editingCurve
                    ? std::get_if<MyPathCommandList>(&m_editingCurve->m_path.content) : nullptr;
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
        }
        UpdatePreview(pos);
        return;
    }
    if (m_mode != Mode::Edit || !m_editingCurve || m_dragKind == DragKind::None)
        return;
    m_dragged = true;
    ApplyDrag(pos);
}

void CurveToolSet::DoMouseUp(wxMouseEvent& event, MyPoint2D pos)
{
    if (m_mode == Mode::Create) {
        if (m_createDragging) {
            const double scale = m_doc && m_doc->m_controller && m_doc->m_controller->m_canvas
                ? m_doc->m_controller->m_canvas->m_scale : 1.0;
            if (Distance(pos, m_dragStartPos) > 2.0 / std::max(scale, 1e-6))
                m_tempC1 = pos;
            else
                m_tempC1 = MyPoint2D::Invalid;
            if (m_tempC1.IsValid() && m_editingCurve) {
                auto* commands = std::get_if<MyPathCommandList>(&m_editingCurve->m_path.content);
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
        }
        return;
    }
    if (m_mode == Mode::Edit && m_dragKind != DragKind::None) {
        const Snapshot before = m_dragSnapshot;
        const double scale = m_doc && m_doc->m_controller && m_doc->m_controller->m_canvas
            ? std::max(m_doc->m_controller->m_canvas->m_scale, 1e-6) : 1.0;
        if (m_dragged) {
            if (m_dragKind == DragKind::Control1 && m_editingCurve) {
                auto* commands = std::get_if<MyPathCommandList>(&m_editingCurve->m_path.content);
                if (commands && m_dragControlSegmentIndex >= 0 &&
                    static_cast<size_t>(m_dragControlSegmentIndex) < commands->size()) {
                    auto& segment = (*commands)[m_dragControlSegmentIndex];
                    const int start = FindPreviousVertexCommand(m_dragControlSegmentIndex);
                    if (start >= 0 && Distance(segment.cpoint1, commands->at(start).point) <
                        1.0 / scale) {
                        SetSegmentLinear(m_dragControlSegmentIndex);
                        const int smooth = FindSmoothIndex(start);
                        if (smooth >= 0 && smooth < static_cast<int>(m_editingCurve->m_smoothPoints.size()))
                            m_editingCurve->m_smoothPoints[smooth] = false;
                    }
                }
            } else if (m_dragKind == DragKind::Control2 && m_editingCurve) {
                auto* commands = std::get_if<MyPathCommandList>(&m_editingCurve->m_path.content);
                if (commands && m_dragControlSegmentIndex >= 0 &&
                    static_cast<size_t>(m_dragControlSegmentIndex) < commands->size() &&
                    Distance(commands->at(m_dragControlSegmentIndex).cpoint2,
                        commands->at(m_dragControlSegmentIndex).point) <
                            1.0 / scale)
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
    if (m_mode == Mode::Create) {
        UpdatePreview(pos);
        return;
    }
    if (m_mode == Mode::Edit && m_editingCurve) {
        const int oldHit = m_mouseObjectHit;
        const int hit = m_editingCurve->HitTestInDoc(pos, m_doc);
        if (oldHit != hit)
            UpdateCanvas();
        m_mouseObject = m_editingCurve;
        m_mouseObjectHit = hit;
        if (m_doc && m_doc->m_controller && m_doc->m_controller->m_canvas)
            m_doc->m_controller->m_canvas->SetCursor(GetCursor());
        return;
    }
    ToolSet::DoMouseMoving(event, pos);
}

int CurveToolSet::FindSmoothIndex(int commandIndex) const
{
    if (!m_editingCurve)
        return -1;
    const auto* commands = std::get_if<MyPathCommandList>(&m_editingCurve->m_path.content);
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
    const auto* commands = std::get_if<MyPathCommandList>(&m_editingCurve->m_path.content);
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
    auto* commands = std::get_if<MyPathCommandList>(&m_editingCurve->m_path.content);
    if (!commands)
        return;
    const double scale = m_doc && m_doc->m_controller && m_doc->m_controller->m_canvas
        ? std::max(m_doc->m_controller->m_canvas->m_scale, 1e-6) : 1.0;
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
            commands->at(next).type == MyPathCommand::Type::CurveTo)
            commands->at(next).cpoint1 += delta;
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
            const double oppositeLength = m_dragControlSegmentIndex + 1 < static_cast<int>(commands->size()) &&
                commands->at(m_dragControlSegmentIndex + 1).type == MyPathCommand::Type::CurveTo
                ? Distance(commands->at(m_dragControlSegmentIndex + 1).cpoint1, pivot) : 0.0;
            segment.cpoint2 += delta;
            const int smooth = FindSmoothIndex(m_dragControlSegmentIndex);
            if (oppositeLength > 0.0 && smooth >= 0 && smooth < static_cast<int>(m_editingCurve->m_smoothPoints.size()) &&
                m_editingCurve->m_smoothPoints[smooth])
                commands->at(m_dragControlSegmentIndex + 1).cpoint1 = AlongOpposite(pivot,
                    segment.cpoint2, oppositeLength);
        }
    }
    if (closed)
        AlignClosedJoinHandles(*commands, m_editingCurve->m_smoothPoints,
            firstClosedHandleMoved);
    m_editingCurve->UpdateBoundsForDoc(m_doc);
    if (m_doc->m_controller)
        m_doc->m_controller->SetNeedsDisplay(m_editingCurve->m_mouseBoundRect);
    (void)scale;
}

void CurveToolSet::SetSegmentLinear(int segmentCommandIndex)
{
    if (!m_editingCurve)
        return;
    auto* commands = std::get_if<MyPathCommandList>(&m_editingCurve->m_path.content);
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
    auto* commands = std::get_if<MyPathCommandList>(&m_editingCurve->m_path.content);
    if (!commands)
        return;
    int index = -1;
    double t = 0.0;
    const double scale = m_doc && m_doc->m_controller && m_doc->m_controller->m_canvas
        ? std::max(m_doc->m_controller->m_canvas->m_scale, 1e-6) : 1.0;
    if (!m_editingCurve->m_path.HitTest(pos, markerPixels / scale, &index, &t) ||
        index < 0 || static_cast<size_t>(index) >= commands->size())
        return;
    const int startIndex = FindPreviousVertexCommand(index);
    if (startIndex < 0)
        return;
    const MyPoint2D p0 = commands->at(startIndex).point;
    const MyPoint2D p3 = commands->at(index).point;
    if (Distance(pos, p0) < 2.0 * markerPixels / scale ||
        Distance(pos, p3) < 2.0 * markerPixels / scale)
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
    auto* commands = std::get_if<MyPathCommandList>(&m_editingCurve->m_path.content);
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
        ? std::get_if<MyPathCommandList>(&m_editingCurve->m_path.content) : nullptr;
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
    menu.Append(MENU_REMOVE, _("Remove"));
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
        else if (event.GetId() == MENU_REMOVE)
            ApplyPointCommand(commandIndex, 4);
        else if (event.GetId() == MENU_FINISH)
            ApplyPointCommand(commandIndex, 5);
    }, MENU_SMOOTH, MENU_FINISH);
    canvas->PushEventHandler(&menuHandler);
    canvas->PopupMenu(&menu, screenPosition);
    canvas->PopEventHandler(false);
}

void CurveToolSet::FinishMode(bool commit)
{
    if (!m_doc || !m_editingCurve)
        return;
    auto curve = m_editingCurve;
    const Mode oldMode = m_mode;
    if (m_createdDuringMode) {
        const auto* commands = std::get_if<MyPathCommandList>(&curve->m_path.content);
        const bool hasSegment = commands && std::count_if(commands->begin(), commands->end(),
            [](const MyPathCommand& command) {
                return command.type == MyPathCommand::Type::LineTo ||
                    command.type == MyPathCommand::Type::CurveTo;
            }) > 0;
        if (!commit || !hasSegment) {
            const size_t index = m_doc->IndexOfObject(curve.get());
            if (index != SIZE_MAX) {
                m_doc->GetUndoManager().SetUndoEnabled(false);
                m_doc->RemoveAnObjectAtIndex(index, false);
                m_doc->GetUndoManager().SetUndoEnabled(true);
            }
        } else {
            m_doc->GetUndoManager().RegisterUndo([doc = m_doc, curve]() {
                const size_t index = doc->IndexOfObject(curve.get());
                if (index != SIZE_MAX)
                    doc->RemoveAnObjectAtIndex(index);
            });
        }
    } else if (oldMode == Mode::Edit && commit && m_modifiedEdit &&
        SnapshotChanged(m_initialEdit)) {
        CurvePosInfo old{m_initialEdit.path, m_initialEdit.smooth};
        m_doc->GetUndoManager().RegisterUndo([doc = m_doc, curve, old = std::move(old)]() {
            if (curve)
                doc->RestorePositionsOfObjects({CObjPtr(curve)}, {PosInfo{old}});
        });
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

