#include "Curve.h"

#include <algorithm>
#include <cmath>

#include "Canvas.h"
#include "Controller.h"
#include "CurveToolSet.h"
#include "Document.h"

namespace {
constexpr double kMarkerPixels = 8.0;
constexpr double kControlMarkerPixels = 6.0;

struct CurveVertex {
    int commandIndex;
    int smoothIndex;
    MyPoint2D point;
};

std::vector<CurveVertex> Vertices(const MyPathCommandList& commands)
{
    std::vector<CurveVertex> result;
    for (size_t i = 0; i < commands.size(); ++i) {
        const auto type = commands[i].type;
        if (type == MyPathCommand::Type::MoveTo ||
            type == MyPathCommand::Type::LineTo ||
            type == MyPathCommand::Type::CurveTo) {
            result.push_back({static_cast<int>(i), static_cast<int>(result.size()),
                commands[i].point});
        }
    }
    return result;
}

int PreviousVertexCommand(const MyPathCommandList& commands, int segmentIndex)
{
    for (int i = segmentIndex - 1; i >= 0; --i) {
        const auto type = commands[i].type;
        if (type == MyPathCommand::Type::MoveTo)
            return i;
        if (type == MyPathCommand::Type::Close)
            return -1;
        if (type == MyPathCommand::Type::LineTo || type == MyPathCommand::Type::CurveTo)
            return i;
    }
    return -1;
}

MyPoint2D Cubic(const MyPoint2D& p0, const MyPoint2D& p1,
    const MyPoint2D& p2, const MyPoint2D& p3, double t)
{
    const double u = 1.0 - t;
    return p0 * (u * u * u) + p1 * (3.0 * u * u * t)
        + p2 * (3.0 * u * t * t) + p3 * (t * t * t);
}

void AddVertexSamples(const MyPathCommandList& commands, std::vector<MyPoint2D>& points)
{
    MyPoint2D current = MyPoint2D::Invalid;
    for (const auto& command : commands) {
        if (command.type == MyPathCommand::Type::MoveTo) {
            current = command.point;
            points.push_back(current);
        } else if (command.type == MyPathCommand::Type::LineTo) {
            current = command.point;
            points.push_back(current);
        } else if (command.type == MyPathCommand::Type::CurveTo && current.IsValid()) {
            for (int i = 1; i <= 16; ++i)
                points.push_back(Cubic(current, command.cpoint1, command.cpoint2,
                    command.point, i / 16.0));
            current = command.point;
        } else if (command.type == MyPathCommand::Type::Close) {
            current = MyPoint2D::Invalid;
        }
    }
}

void NormalizeClosure(MyPathCommandList& commands)
{
    if (commands.empty())
        return;
    const auto first = std::find_if(commands.begin(), commands.end(),
        [](const MyPathCommand& command) {
            return command.type == MyPathCommand::Type::MoveTo;
        });
    auto last = std::find_if(commands.rbegin(), commands.rend(),
        [](const MyPathCommand& command) {
            return command.type == MyPathCommand::Type::MoveTo ||
                command.type == MyPathCommand::Type::LineTo ||
                command.type == MyPathCommand::Type::CurveTo;
        });
    if (first == commands.end() || last == commands.rend()) {
        if (!commands.empty() && commands.back().type == MyPathCommand::Type::Close)
            commands.pop_back();
        return;
    }
    const bool hasDestination = last->type == MyPathCommand::Type::LineTo ||
        last->type == MyPathCommand::Type::CurveTo;
    const bool endpointsCoincide = hasDestination &&
        first->type == MyPathCommand::Type::MoveTo &&
        first->point == last->point;
    const bool hasTrailingClose = commands.back().type == MyPathCommand::Type::Close;
    if (endpointsCoincide && !hasTrailingClose)
        commands.push_back({MyPathCommand::Type::Close, wxPoint2DDouble()});
    else if (!endpointsCoincide && hasTrailingClose)
        commands.pop_back();
}

void TranslatePath(MyGraphicsPath& path, const MyPoint2D& delta)
{
    auto commands = std::get_if<MyPathCommandList>(&path.content);
    if (!commands)
        return;
    for (auto& command : *commands) {
        if (command.type == MyPathCommand::Type::MoveTo ||
            command.type == MyPathCommand::Type::LineTo ||
            command.type == MyPathCommand::Type::CurveTo)
            command.point += delta;
        if (command.type == MyPathCommand::Type::CurveTo) {
            command.cpoint1 += delta;
            command.cpoint2 += delta;
        }
    }
}

void MapPath(MyGraphicsPath& path, const MyRect2D& from, const MyRect2D& to)
{
    const double sx = std::abs(from.m_width) > 1e-12 ? to.m_width / from.m_width : 1.0;
    const double sy = std::abs(from.m_height) > 1e-12 ? to.m_height / from.m_height : 1.0;
    auto map = [&](MyPoint2D p) {
        return MyPoint2D{to.m_x + (p.m_x - from.m_x) * sx,
            to.m_y + (p.m_y - from.m_y) * sy};
    };
    auto commands = std::get_if<MyPathCommandList>(&path.content);
    if (!commands)
        return;
    for (auto& command : *commands) {
        if (command.type == MyPathCommand::Type::MoveTo ||
            command.type == MyPathCommand::Type::LineTo ||
            command.type == MyPathCommand::Type::CurveTo)
            command.point = map(command.point);
        if (command.type == MyPathCommand::Type::CurveTo) {
            command.cpoint1 = map(command.cpoint1);
            command.cpoint2 = map(command.cpoint2);
        }
    }
}

void DrawTriangle(MyGraphicsContext* gc, const MyPoint2D& center,
    const MyPoint2D& direction, double radius)
{
    double length = direction.GetVectorLength();
    if (length < 1e-10)
        length = 1.0;
    const MyPoint2D u = direction / length;
    const MyPoint2D n{-u.m_y, u.m_x};
    MyPoint2D points[3] = {
        center + u * radius,
        center - u * (radius * 0.7) + n * (radius * 0.7),
        center - u * (radius * 0.7) - n * (radius * 0.7)
    };
    gc->DrawLines(3, points);
}
}

Curve::Curve()
{
}

json Curve::ToDict(const std::vector<CObjSPtr>& objlist, IndexLists& indexLists)
{
    json dict;
    dict["class"] = "Curve";
    dict["path"] = m_path.ToDict();
    dict["smooth"] = m_smoothPoints;
    dict["width"] = m_width;
    dict["color"] = m_color;
    try {
        auto jsonStr = m_fillColor.ToJsonString();
        auto j = nlohmann::json::parse(jsonStr);
        dict["fillColor"] = j;
    } catch (...) {
    }
    dict["startMarker"] = m_startMarker.ToDict(indexLists.markers);
    dict["endMarker"] = m_endMarker.ToDict(indexLists.markers);
    if (!m_comment.empty())
        dict["comment"] = m_comment;
    return dict;
}

int Curve::FromDict(json& dict, const std::vector<CObjSPtr>& objlist,
    const IndexMaps& indexMaps)
{
    int status = 1;
    try {
        MyGraphicsPath path{MyPathCommandList{}};
        json pathDict = dict["path"];
        if (path.FromDict(pathDict) != 0)
            return status;
        status = 2;
        std::vector<bool> smooth;
        if (dict.contains("smooth") && dict["smooth"].is_array()) {
            for (const auto& item : dict["smooth"])
                smooth.push_back(item.get<bool>());
        }
        const auto* commands = std::get_if<MyPathCommandList>(&path.content);
        const size_t pointCount = commands ? Vertices(*commands).size() : 0;
        smooth.resize(pointCount, false);
        status = 3;
        const double width = dict.value("width", 0.0);
        if (!std::isfinite(width) || width < 0.0)
            return status;
        status = 4;
        const uint32_t color = dict.value("color", g_BlackColor);
        status = 5;
        ColorDesc fillColor;
        if (dict.contains("fillColor")) {
            auto j = dict["fillColor"];
            fillColor.FromJsonString(j.dump());
        }
        status = 6;
        MarkerUse startMarker = m_startMarker;
        if (dict.contains("startMarker") && startMarker.FromDict(dict["startMarker"],
            indexMaps.markers) != 0)
            return status;
        status = 7;
        MarkerUse endMarker = m_endMarker;
        if (dict.contains("endMarker") && endMarker.FromDict(dict["endMarker"],
            indexMaps.markers) != 0)
            return status;
        status = 8;
        const std::string comment = dict.value("comment", std::string{});
        m_path = std::move(path);
        m_smoothPoints = std::move(smooth);
        m_width = width;
        m_color = color;
        m_fillColor = std::move(fillColor);
        m_startMarker = startMarker;
        m_endMarker = endMarker;
        m_comment = comment;
        return 0;
    } catch (const json::exception&) {
        return status;
    }
}

void Curve::RebuildPathFromCommands()
{
    if (!std::holds_alternative<MyPathCommandList>(m_path.content))
        m_path.content = MyPathCommandList{};
    UpdateBoundsForDoc(nullptr);
}

double Curve::GetWidthWithDoc(Document* doc) const
{
    return m_width > 0.0 ? m_width : (doc ? doc->m_settings.bondWidth : 1.0);
}

void Curve::UpdateBoundsForDoc(Document* doc)
{
    auto* commands = GetCommandList();
    if (!commands || commands->empty()) {
        m_boundPara = ParaBase{MyRect2D{0.0, 0.0, 0.0, 0.0}};
        m_bounds.clear();
        m_mouseBoundRect = {0.0, 0.0, 0.0, 0.0};
        m_mouseBounds.clear();
        return;
    }
    NormalizeClosure(*commands);
    if (commands->empty()) {
        m_boundPara = ParaBase{MyRect2D{0.0, 0.0, 0.0, 0.0}};
        m_bounds.clear();
        m_mouseBoundRect = {0.0, 0.0, 0.0, 0.0};
        m_mouseBounds.clear();
        return;
    }
    const auto box = m_path.CalcBox();
    MyRect2D pathBounds{box};
    m_boundPara = ParaBase{pathBounds};
    m_bounds = pathBounds.ToPolygon();

    double width = GetWidthWithDoc(doc);
    //  Cache the path for markers
    bool isClosed = (commands->back().type == MyPathCommand::Type::Close);
    if (m_startMarker.index >= 0 && !isClosed) {
        CalcMarkerPathForDoc(doc, m_startMarkerPath, m_startMarker, width,
            m_path, true);
        auto rect1 = m_startMarkerPath.CalcBox();
        pathBounds.Union(rect1);
    } else {
        m_startMarkerPath = {};
    }
    if (m_endMarker.index >= 0 && !isClosed) {
        CalcMarkerPathForDoc(doc, m_endMarkerPath, m_endMarker, width,
            m_path, false);
        auto rect2 = m_endMarkerPath.CalcBox();
        pathBounds.Union(rect2);
    } else {
        m_endMarkerPath = {};
    }

    double minX = pathBounds.m_x;
    double minY = pathBounds.m_y;
    double maxX = pathBounds.m_x + pathBounds.m_width;
    double maxY = pathBounds.m_y + pathBounds.m_height;
    for (const auto& command : *commands) {
        if (command.type != MyPathCommand::Type::CurveTo)
            continue;
        minX = std::min({minX, command.cpoint1.m_x, command.cpoint2.m_x});
        minY = std::min({minY, command.cpoint1.m_y, command.cpoint2.m_y});
        maxX = std::max({maxX, command.cpoint1.m_x, command.cpoint2.m_x});
        maxY = std::max({maxY, command.cpoint1.m_y, command.cpoint2.m_y});
    }

    auto* tool = dynamic_cast<CurveToolSet*>(doc->m_controller->CurrentToolSet());
    if (tool && tool->GetEditingCurve().get() == this &&
        tool->GetMode() == CurveToolSet::Mode::Edit && tool->m_creating) {
        //  Add preview points
        auto previewPoints = { tool->m_tempC1, tool->m_tempC2, tool->m_tempP2 };
        for (auto pt: previewPoints) {
            if (pt.IsValid()) {
                minX = std::min({minX, pt.m_x});
                minY = std::min({minY, pt.m_y});
                maxX = std::max({maxX, pt.m_x});
                maxY = std::max({maxY, pt.m_y});
            }
        }
    }

    const double scaleDIP = doc && doc->m_controller && doc->m_controller->m_canvas
        ? doc->m_controller->m_canvas->m_scaleDIP : 1.0;
    const double pad = std::max(kMarkerPixels / std::max(scaleDIP, 1e-6),
        GetWidthWithDoc(doc) * 0.5 + 2.0 / std::max(scaleDIP, 1e-6));
    m_mouseBoundRect = {minX - pad, minY - pad,
        maxX - minX + 2.0 * pad, maxY - minY + 2.0 * pad};
    m_mouseBounds = m_mouseBoundRect.ToPolygon();

    if (m_fillColor.IsGradient()) {
        if (!m_fillColor.CalcWxGradientStops(m_fillColor.gradientStops, m_gradientStops)) {
            //  Fallback
            m_gradientStops = wxGraphicsGradientStops{};
        }
        UpdateGradientPointsFromColorDesc(m_path, m_fillColor,
            m_gradientPoint1, m_gradientPoint2);
    }
}

void Curve::DrawForDoc(Document* doc, MyGraphicsContext* gc, MyRect2D rect,
    bool printing, bool selected)
{
    if (!gc)
        return;
    wxColour color;
    double width = GetWidthWithDoc(doc);
    color.SetRGBA(m_color);
    gc->PushState();
    gc->SetPen(color, width);
    if (m_fillColor.type == ColorDesc::Type::Single) {
        wxColour fillColour;
        fillColour.SetRGBA(m_fillColor.rgba);
        gc->SetBrush(wxBrush(fillColour, wxBRUSHSTYLE_SOLID));
    } else if (m_fillColor.IsGradient()) {
        if (m_fillColor.type == ColorDesc::Type::LinearGradient) {
            gc->SetLinearGradientBrush(
                m_gradientPoint1.m_x, m_gradientPoint1.m_y,
                m_gradientPoint2.m_x, m_gradientPoint2.m_y,
                m_fillColor.gradientStops);
        } else {
            gc->SetRadialGradientBrush(
                m_gradientPoint1.m_x, m_gradientPoint1.m_y,
                (m_gradientPoint2 - m_gradientPoint1).GetVectorLength(),
                m_fillColor.gradientStops);
        }
    } else {
        gc->SetBrush(*wxTRANSPARENT_BRUSH);
    }
    gc->DrawPath(m_path);
    if (0) { // For debug
        gc->SetPen(*wxBLACK_PEN);
        gc->SetBrush(*wxWHITE_BRUSH);
        if (m_fillColor.type == ColorDesc::Type::LinearGradient ||
            m_fillColor.type == ColorDesc::Type::RadialGradient) {
            gc->StrokeLine(m_gradientPoint1.m_x, m_gradientPoint1.m_y,
                m_gradientPoint2.m_x, m_gradientPoint2.m_y);
            gc->DrawEllipse(m_gradientPoint1.m_x - 3, m_gradientPoint1.m_y - 3, 6, 6);
            gc->DrawEllipse(m_gradientPoint2.m_x - 3, m_gradientPoint2.m_y - 3, 6, 6);
        }
    } // End debug
    double width2;
    wxColour colour2;
    const Marker *mp = Document::MarkerForIndex(m_startMarker.index);
    if (mp) {
        width2 = (mp->m_width != 0.0 ? mp->m_width : width);
        if (mp->m_color.IsOk())
            colour2 = mp->m_color;
        else colour2.SetRGBA(m_color);
        gc->SetPen(colour2, width2);
        gc->DrawPath(m_startMarkerPath);
    }
    mp = Document::MarkerForIndex(m_endMarker.index);
    if (mp) {
        width2 = (mp->m_width != 0.0 ? mp->m_width : width);
        if (mp->m_color.IsOk())
            colour2 = mp->m_color;
        else colour2.SetRGBA(m_color);
        gc->SetPen(colour2, width2);
        gc->DrawPath(m_endMarkerPath);
    }
    gc->PopState();
}

void Curve::DrawSelectionMarkForDoc(Document* doc, MyGraphicsContext* gc,
    MyRect2D rect)
{
    if (!gc)
        return;
    const double scaleDIP = doc && doc->m_controller && doc->m_controller->m_canvas
        ? doc->m_controller->m_canvas->m_scaleDIP : 1.0;
    gc->PushState();
    gc->SetPen(*wxRED, GetWidthWithDoc(doc) + 3.0 / std::max(scaleDIP, 1e-6));
    gc->SetBrush(*wxTRANSPARENT_BRUSH);
    gc->DrawPath(m_path);
    if (m_startMarker.index >= 0)
        gc->DrawPath(m_startMarkerPath);
    if (m_endMarker.index >= 0)
        gc->DrawPath(m_endMarkerPath);
    gc->PopState();
}

void Curve::DrawMouseMarkForDoc(Document* doc, MyGraphicsContext* gc, MyRect2D rect)
{
    if (!doc || !doc->m_controller || !doc->m_controller->m_canvas || !gc)
        return;
    auto* tool = dynamic_cast<CurveToolSet*>(doc->m_controller->CurrentToolSet());
    const bool activeTarget = tool && tool->GetEditingCurve().get() == this &&
        (tool->GetMode() == CurveToolSet::Mode::Create ||
         tool->GetMode() == CurveToolSet::Mode::Edit);
    const double scaleDIP = std::max(doc->m_controller->m_canvas->m_scaleDIP, 1e-6);
    const double markerSize = kMarkerPixels / scaleDIP;
    double hiliteWidth = GetWidthWithDoc(doc) + 6.0 / scaleDIP;
    if (activeTarget)
        hiliteWidth = std::max(markerSize * 0.5 + 1, hiliteWidth);

    const auto* commands = GetCommandList();
    if (!commands)
        return;
    const auto vertices = Vertices(*commands);
    const bool closed = commands->back().type == MyPathCommand::Type::Close &&
        vertices.size() > 1 && vertices.front().point == vertices.back().point;

    gc->PushState();
    gc->SetBrush(*wxTRANSPARENT_BRUSH);
    gc->SetPen(wxColour(0, 255, 255, 128), hiliteWidth);
    gc->DrawPath(m_path);
    if (activeTarget) {
        gc->SetPen(wxColour(80, 80, 80), markerSize * 0.5);
        if (closed || (tool && tool->IsClosing(this))) {
            gc->SetBrush(*wxTheBrushList->FindOrCreateBrush(wxColour(255, 255, 128, 128)));
        }
        gc->DrawPath(m_path);
    }

    if (activeTarget) {
        MyPoint2D current = MyPoint2D::Invalid;
        gc->SetPen(*wxBLACK, 1.0 / scaleDIP);
        for (const auto& command : *commands) {
            if (command.type == MyPathCommand::Type::MoveTo) {
                current = command.point;
            } else if (command.type == MyPathCommand::Type::LineTo) {
                current = command.point;
            } else if (command.type == MyPathCommand::Type::CurveTo && current.IsValid()) {
                const double cr = kControlMarkerPixels / (2.0 * scaleDIP);
                gc->StrokeLine(current.m_x, current.m_y,
                    command.cpoint1.m_x, command.cpoint1.m_y);
                gc->StrokeLine(command.point.m_x, command.point.m_y,
                    command.cpoint2.m_x, command.cpoint2.m_y);
                gc->SetBrush(*wxWHITE_BRUSH);
                DrawTriangle(gc, command.cpoint1, command.cpoint1 - current, cr);
                gc->DrawEllipse(command.cpoint2.m_x - cr, command.cpoint2.m_y - cr,
                    cr * 2.0, cr * 2.0);
                current = command.point;
            } else if (command.type == MyPathCommand::Type::Close) {
                current = MyPoint2D::Invalid;
            }
        }
    }

    // Draw point markers last, so they cover the point-to-control lines.
    gc->SetPen(*wxBLACK, 1.0 / scaleDIP);
    gc->SetBrush(*wxWHITE_BRUSH);
    for (const auto& vertex : vertices) {
        const bool smoothFlag = vertex.smoothIndex < static_cast<int>(m_smoothPoints.size()) &&
            m_smoothPoints[vertex.smoothIndex];
        const bool hasIncomingCurve = (*commands)[vertex.commandIndex].type ==
            MyPathCommand::Type::CurveTo;
        const int nextIndex = vertex.commandIndex + 1;
        const bool hasOutgoingCurve =
            (nextIndex < static_cast<int>(commands->size()) &&
                (*commands)[nextIndex].type == MyPathCommand::Type::CurveTo) ||
            (closed && vertex.commandIndex == vertices.back().commandIndex &&
                commands->size() > 2 && (*commands)[1].type == MyPathCommand::Type::CurveTo);
        const bool smoothJoin = smoothFlag && hasIncomingCurve && hasOutgoingCurve;
        const double r = markerSize * 0.5;
        if (smoothJoin)
            gc->DrawEllipse(vertex.point.m_x - r, vertex.point.m_y - r, markerSize, markerSize);
        else
            gc->DrawRectangle(vertex.point.m_x - r, vertex.point.m_y - r, markerSize, markerSize);
    }

    if (tool && tool->ShouldDrawCreatingPreview(this)) {
        MyGraphicsPath preview{MyPathCommandList{}};
        preview.MoveToPoint(tool->m_tempP1);
        if (tool->m_tempC1.IsValid() && tool->m_tempC2.IsValid())
            preview.AddCurveToPoint(tool->m_tempC1, tool->m_tempC2, tool->m_tempP2);
        else
            preview.AddLineToPoint(tool->m_tempP2);
        wxDash dashes[] = {2, 2};
        gc->SetBrush(*wxTRANSPARENT_BRUSH);
        gc->SetPen(*wxBLACK, 1.0 / scaleDIP, 2, dashes);
        gc->DrawPath(preview);
        const double r = kControlMarkerPixels / (2.0 * scaleDIP);
        if (tool->m_tempC1.IsValid()) {
            gc->StrokeLine(tool->m_tempP1.m_x, tool->m_tempP1.m_y,
                tool->m_tempC1.m_x, tool->m_tempC1.m_y);
            gc->StrokeLine(tool->m_tempP2.m_x, tool->m_tempP2.m_y,
                tool->m_tempC2.m_x, tool->m_tempC2.m_y);
            gc->SetPen(*wxBLACK, 1.0 / scaleDIP);
            DrawTriangle(gc, tool->m_tempC1, tool->m_tempC1 - tool->m_tempP1, r);
            gc->DrawEllipse(tool->m_tempC2.m_x - r, tool->m_tempC2.m_y - r,
                r * 2.0, r * 2.0);
        }
    }
    gc->PopState();
}

int Curve::HitTestInDoc(MyPoint2D pos, Document* doc)
{
    const double scaleDIP = doc && doc->m_controller && doc->m_controller->m_canvas
        ? std::max(doc->m_controller->m_canvas->m_scaleDIP, 1e-6) : 1.0;
    const double pointRadius = kMarkerPixels * 0.75 / scaleDIP;
    const auto* commands = GetCommandList();
    if (!commands)
        return 0;

    auto* tool = doc && doc->m_controller
        ? dynamic_cast<CurveToolSet*>(doc->m_controller->CurrentToolSet()) : nullptr;
    const bool activeTarget = tool && tool->GetEditingCurve().get() == this &&
        (tool->GetMode() == CurveToolSet::Mode::Create ||
         tool->GetMode() == CurveToolSet::Mode::Edit);
    if (activeTarget) {
        for (int i = commands->size() - 1; i >= 0; i--) {
            const auto& c = (*commands)[i];
            if (c.type != MyPathCommand::Type::CurveTo)
                continue;
            if ((pos - MyPoint2D(c.cpoint1)).GetVectorLength() <= pointRadius)
                return HIT_CONTROL1_BASE + static_cast<int>(i);
            if ((pos - MyPoint2D(c.cpoint2)).GetVectorLength() <= pointRadius)
                return HIT_CONTROL2_BASE + static_cast<int>(i);
        }
    }
    const auto vertices = Vertices(*commands);
    const bool closed = commands->back().type == MyPathCommand::Type::Close &&
        vertices.size() > 1 && vertices.front().point == vertices.back().point;
 //   if (closed) {
    //  The hit test is done with reverse order; newer point hits first
    for (auto vertexIt = vertices.rbegin(); vertexIt != vertices.rend(); ++vertexIt) {
        if ((pos - vertexIt->point).GetVectorLength() <= pointRadius)
            return HIT_POINT_BASE + vertexIt->commandIndex;
    }
/*    } else {
        for (const auto& vertex : vertices) {
            if ((pos - vertex.point).GetVectorLength() <= pointRadius)
                return HIT_POINT_BASE + vertex.commandIndex;
        }
    } */

    // Test line segments directly. This also covers paths containing a mix of
    // line and curve commands and the implicit edge introduced by Close.
#if 0
    MyPoint2D current = MyPoint2D::Invalid;
    MyPoint2D subpathStart = MyPoint2D::Invalid;
    for (const auto& command : *commands) {
        if (command.type == MyPathCommand::Type::MoveTo) {
            current = subpathStart = command.point;
        } else if (command.type == MyPathCommand::Type::LineTo) {
            if (current.IsValid() &&
                pos.DistanceFromPointToLineSegment(current, command.point) <= pointRadius)
                return HIT_SEGMENT;
            current = command.point;
        } else if (command.type == MyPathCommand::Type::CurveTo) {
            current = command.point;
        } else if (command.type == MyPathCommand::Type::Close) {
            if (current.IsValid() && subpathStart.IsValid() &&
                (current - subpathStart).GetVectorLength() > 1e-4 &&
                pos.DistanceFromPointToLineSegment(current, subpathStart) <= pointRadius)
                return HIT_SEGMENT;
            current = subpathStart = MyPoint2D::Invalid;
        }
    }
#endif

    int segmentIndex = -1;
    double t = 0.0;
    if (m_path.HitTest(pos, pointRadius, &segmentIndex, &t))
        return HIT_SEGMENT;

    if (m_fillColor.type != ColorDesc::Type::None) {
        if (m_path.PointInPath(pos))
            return HIT_INSIDE;
    }
    return 0;
}

PosInfo Curve::TransformPositionInDoc(Document* doc, const wxAffineMatrix2D& tr)
{
    CurvePosInfo old{m_path, m_smoothPoints, m_gradientPoint1, m_gradientPoint2};
    m_path.Transform(tr);
    UpdateBoundsForDoc(doc);
    //  The gradient color points should be updated after the bounding box are
    //  calculated
    m_gradientPoint1 = tr.TransformPoint(old.gradientPoint1);
    m_gradientPoint2 = tr.TransformPoint(old.gradientPoint2);
    UpdateColorDescFromGradientPoints(m_path, m_fillColor,
        m_gradientPoint1, m_gradientPoint2);
    return old;
}

PosInfo Curve::RestorePositionInDoc(Document* doc, const PosInfo& pos)
{
    CurvePosInfo old{m_path, m_smoothPoints};
    if (const auto* curve = std::get_if<CurvePosInfo>(&pos)) {
        m_path = curve->path;
        m_smoothPoints = curve->smooth;
        UpdateBoundsForDoc(doc);
        //  The gradient color points should be updated after the bounding box are
        //  calculated
        m_gradientPoint1 = curve->gradientPoint1;
        m_gradientPoint2 = curve->gradientPoint2;
        UpdateColorDescFromGradientPoints(m_path, m_fillColor,
            curve->gradientPoint1, curve->gradientPoint2);
    }
    return old;
}

bool Curve::IsObjectContainedInPolygon(const std::vector<MyPoint2D>& points,
    wxPolygonFillMode rule)
{
    const auto* commands = GetCommandList();
    if (!commands || commands->empty())
        return false;
    std::vector<MyPoint2D> samples;
    AddVertexSamples(*commands, samples);
    if (samples.empty())
        return false;
    return std::all_of(samples.begin(), samples.end(), [&](const MyPoint2D& p) {
        return p.IsContainedInPolygon(points, rule);
    });
}

std::vector<ObjectInfo> Curve::GetObjectInfoInDoc(Document* doc) const
{
    std::vector<ObjectInfo> info;
    if (!doc)
        return info;
    info.push_back(ObjectInfo{ObjectInfo::Type::Id, IndexAsInt(doc->IndexOfObject(this)), false});
    info.push_back(ObjectInfo{ObjectInfo::Type::PositionX, m_boundPara.o.m_x});
    info.push_back(ObjectInfo{ObjectInfo::Type::PositionY, m_boundPara.o.m_y});
    info.push_back(ObjectInfo{ObjectInfo::Type::Width, m_boundPara.v1.m_x});
    info.push_back(ObjectInfo{ObjectInfo::Type::Height, m_boundPara.v2.m_y});
    info.push_back(ObjectInfo{ObjectInfo::Type::LineWidth, m_width});
    info.push_back(ObjectInfo{ObjectInfo::Type::StrokeColor, m_color});
    info.push_back(ObjectInfo{ObjectInfo::Type::FillColor, m_fillColor});
    info.push_back(ObjectInfo{ObjectInfo::Type::StartMarker, m_startMarker.index});
    info.push_back(ObjectInfo{ObjectInfo::Type::StartMarkerSX, m_startMarker.scaleX});
    info.push_back(ObjectInfo{ObjectInfo::Type::StartMarkerSY, m_startMarker.scaleY});
    info.push_back(ObjectInfo{ObjectInfo::Type::EndMarker, m_endMarker.index});
    info.push_back(ObjectInfo{ObjectInfo::Type::EndMarkerSX, m_endMarker.scaleX});
    info.push_back(ObjectInfo{ObjectInfo::Type::EndMarkerSY, m_endMarker.scaleY});
    info.push_back(ObjectInfo{ObjectInfo::Type::Comment, m_comment});
    return info;
}

ObjectInfo Curve::ApplyObjectInfoInDoc(Document* doc, const ObjectInfo& info)
{
    ObjectInfo undoInfo;
    if (!doc || !doc->m_controller)
        return undoInfo;
    bool geometryChanged = false;
    bool drawingChanged = false;
    const ParaBase oldPara = m_boundPara;
    const MyRect2D oldBounds{m_boundPara.o.m_x, m_boundPara.o.m_y,
        m_boundPara.v1.m_x, m_boundPara.v2.m_y};
    CurvePosInfo original{m_path, m_smoothPoints,
        m_gradientPoint1, m_gradientPoint2};
    if (info.type == ObjectInfo::Type::PositionX || info.type == ObjectInfo::Type::PositionY) {
        if (const auto* value = std::get_if<double>(&info.value)) {
            MyPoint2D newOrigin = m_boundPara.o;
            if (info.type == ObjectInfo::Type::PositionX) {
                undoInfo = ObjectInfo{info.type, newOrigin.m_x};
                newOrigin.m_x = *value;
            } else {
                undoInfo = ObjectInfo{info.type, newOrigin.m_y};
                newOrigin.m_y = *value;
            }
            TranslatePath(m_path, newOrigin - m_boundPara.o);
            geometryChanged = true;
        }
    } else if (info.type == ObjectInfo::Type::Width || info.type == ObjectInfo::Type::Height) {
        if (const auto* value = std::get_if<double>(&info.value)) {
            MyRect2D oldBounds = {m_boundPara.o.m_x, m_boundPara.o.m_y,
                m_boundPara.v1.m_x, m_boundPara.v2.m_y};
            MyRect2D newBounds = oldBounds;
            if (info.type == ObjectInfo::Type::Width) {
                if (*value <= 1e-10) return undoInfo;
                undoInfo = ObjectInfo{info.type, oldBounds.m_width};
                newBounds.m_width = *value;
            } else {
                if (*value <= 1e-10) return undoInfo;
                undoInfo = ObjectInfo{info.type, oldBounds.m_height};
                newBounds.m_height = *value;
            }
            MapPath(m_path, oldBounds, newBounds);
            geometryChanged = true;
        }
    } else if (ApplyDoubleInfo(info, undoInfo, &m_width, ObjectInfo::Type::LineWidth)) {
        if (m_width < 0.0) {
            m_width = std::get<double>(undoInfo.value);
            undoInfo = {};
        } else drawingChanged = true;
    } else if (ApplyUInt32Info(info, undoInfo, &m_color, ObjectInfo::Type::StrokeColor)) {
        drawingChanged = undoInfo.type != ObjectInfo::Type::None;
    } else if (ApplyColorDescInfo(info, undoInfo, &m_fillColor, ObjectInfo::Type::FillColor)) {
        drawingChanged = undoInfo.type != ObjectInfo::Type::None;
    } else if (ApplyIntInfo(info, undoInfo,
                &m_startMarker.index, ObjectInfo::Type::StartMarker) ||
            ApplyDoubleInfo(info, undoInfo,
                &m_startMarker.scaleX, ObjectInfo::Type::StartMarkerSX) ||
            ApplyDoubleInfo(info, undoInfo,
                &m_startMarker.scaleY, ObjectInfo::Type::StartMarkerSY) ||
            ApplyIntInfo(info, undoInfo,
                &m_endMarker.index, ObjectInfo::Type::EndMarker) ||
            ApplyDoubleInfo(info, undoInfo,
                &m_endMarker.scaleX, ObjectInfo::Type::EndMarkerSX) ||
            ApplyDoubleInfo(info, undoInfo,
                &m_endMarker.scaleY, ObjectInfo::Type::EndMarkerSY)) {
        drawingChanged = undoInfo.type != ObjectInfo::Type::None;
    } else {
        ApplyCommentInfo(info, undoInfo);
    }
    if (geometryChanged || drawingChanged) {
        doc->m_controller->SetNeedsDisplay(m_mouseBoundRect);
        UpdateBoundsForDoc(doc);
        doc->m_controller->SetNeedsDisplay(m_mouseBoundRect);
    }
    if (geometryChanged) {
        //  We need to update gradient parameters
        if (m_fillColor.type == ColorDesc::Type::LinearGradient ||
            m_fillColor.type == ColorDesc::Type::RadialGradient) {
            auto p1 = oldPara.PointToInternal(original.gradientPoint1);
            auto p2 = oldPara.PointToInternal(original.gradientPoint2);
            m_gradientPoint1 = m_boundPara.PointFromInternal(p1);
            m_gradientPoint2 = m_boundPara.PointFromInternal(p2);
            UpdateColorDescFromGradientPoints(m_path, m_fillColor,
                m_gradientPoint1, m_gradientPoint2);
        }
        //  Register undo with geometry info (more precise than restoring parameters)
        auto op = doc->FindObject(this);
        doc->GetUndoManager().RegisterUndo([doc, op, original = std::move(original)]() {
            if (op) op->RestorePositionInDoc(doc, original);
        });
        //  Suppress registering undo by caller
        undoInfo.type = ObjectInfo::Type::None;
    }
    return undoInfo;
}

std::string Curve::DumpForDoc(Document* doc)
{
    const size_t index = doc ? doc->IndexOfObject(this) : SIZE_MAX;
    const std::string id = index == SIZE_MAX ? "*" : std::to_string(index);
    const auto* commands = GetCommandList();
    return string_format("Curve(%s) points=%zu", id.c_str(),
        commands ? Vertices(*commands).size() : 0);
}
