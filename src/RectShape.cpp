#include "RectShape.h"

#include <algorithm>
#include <cmath>

#include "Canvas.h"
#include "Controller.h"
#include "Document.h"
#include "ToolSet.h"

namespace {
constexpr double kappa = 0.5522847498307936;
constexpr double geometryEpsilon = 1e-8;

MyPoint2D UnitVector(const MyPoint2D& v)
{
    const double length = v.GetVectorLength();
    return length > geometryEpsilon ? v / length : MyPoint2D{0.0, 0.0};
}

void AppendSample(std::vector<MyPoint2D>& points, const MyPoint2D& point)
{
    if (points.empty() || (points.back() - point).GetVectorLength() > 1e-10)
        points.push_back(point);
}

MyPoint2D CubicPoint(const MyPoint2D& p0, const MyPoint2D& p1,
    const MyPoint2D& p2, const MyPoint2D& p3, double t)
{
    const double u = 1.0 - t;
    return p0 * (u * u * u) + p1 * (3.0 * u * u * t)
        + p2 * (3.0 * u * t * t) + p3 * (t * t * t);
}

void AddCurve(MyGraphicsPath& path, std::vector<MyPoint2D>& polygon,
    const MyPoint2D& start, const MyPoint2D& c1, const MyPoint2D& c2,
    const MyPoint2D& end)
{
    path.AddCurveToPoint(c1, c2, end);
    for (int i = 1; i <= 12; ++i)
        AppendSample(polygon, CubicPoint(start, c1, c2, end, i / 12.0));
}

double NormalizeTurn(double turn)
{
    turn -= std::floor(turn);
    return turn >= 0.5 ? turn - 1.0 : turn;
}
}

json RectShape::ToDict(const std::vector<CObjSPtr>& objlist, IndexLists& indexLists)
{
    json dict;
    dict["class"] = "RectShape";
    dict["para"] = { m_para.o.ToString(), m_para.v1.ToString(), m_para.v2.ToString() };
    dict["ellipse"] = m_isEllipse;
    dict["roundX"] = m_roundX;
    dict["roundY"] = m_roundY;
    dict["width"] = m_width;
    dict["color"] = m_color;
    try {
        auto jsonStr = m_fillColor.ToJsonString();
        auto j = nlohmann::json::parse(jsonStr);
        dict["fillColor"] = j;
    } catch (...) {
    }
    if (!m_comment.empty())
        dict["comment"] = m_comment;
    return dict;
}

int RectShape::FromDict(json& dict, const std::vector<CObjSPtr>& objlist,
    const IndexMaps& indexMaps)
{
    int status = 1;
    try {
        auto origin = MyPoint2D::FromString(dict["para"][0]);
        auto v1 = MyPoint2D::FromString(dict["para"][1]);
        auto v2 = MyPoint2D::FromString(dict["para"][2]);
        if (!origin || !v1 || !v2)
            return status;
        ParaBase para{*origin, *v1, *v2};
        status = 2;
        const bool ellipse = dict.value("ellipse", false);
        status = 3;
        const double roundX = std::max(0.0, dict.value("roundX", 0.0));
        status = 4;
        const double roundY = std::max(0.0, dict.value("roundY", 0.0));
        status = 5;
        const double width = dict.value("width", 0.0);
        status = 6;
        const uint32_t color = dict.value("color", g_BlackColor);
        status = 7;
        ColorDesc fillColor;
        if (dict.contains("fillColor")) {
            auto j = dict["fillColor"];
            fillColor.FromJsonString(j.dump());
        }
        status = 8;
        const std::string comment = dict.value("comment", std::string{});
        if (!std::isfinite(width) || !std::isfinite(roundX) || !std::isfinite(roundY))
            return status;
        m_para = para;
        m_isEllipse = ellipse;
        m_roundX = roundX;
        m_roundY = roundY;
        m_width = std::max(0.0, width);
        m_color = color;
        m_fillColor = std::move(fillColor);
        m_comment = comment;
        return 0;
    } catch (const json::exception&) {
        return status;
    }
}

double RectShape::GetWidthWithDoc(Document* doc) const
{
    return m_width > 0.0 ? m_width : (doc ? doc->m_settings.bondWidth : 1.0);
}

MyPoint2D RectShape::RoundXHandle() const
{
    return m_para.o + UnitVector(m_para.v1) * m_roundX;
}

MyPoint2D RectShape::RoundYHandle() const
{
    return m_para.o + UnitVector(m_para.v2) * m_roundY;
}

void RectShape::ModifyRoundCornerForDoc(Document* doc, double roundX, double roundY)
{
    if (CObjSPtr object; doc && (object = doc->FindObject(this))) {
        doc->GetUndoManager().RegisterUndo([object, doc,
            oldX = m_roundX, oldY = m_roundY]() {
                if (object)
                    std::static_pointer_cast<RectShape>(object)->ModifyRoundCornerForDoc(
                        doc, oldX, oldY);
            });
    }
    const double lenX = m_para.v1.GetVectorLength();
    const double lenY = m_para.v2.GetVectorLength();
    m_roundX = std::clamp(roundX, 0.0, lenX * 0.5);
    m_roundY = std::clamp(roundY, 0.0, lenY * 0.5);
    UpdateBoundsForDoc(doc);
}

void RectShape::RebuildPath()
{
    m_path = MyGraphicsPath{MyPathCommandList{}};
    m_hitPolygon.clear();
    const MyPoint2D center = m_para.GetCenter();

    if (m_isEllipse) {
        const double rx = 0.5;
        MyPoint2D first = center + m_para.v1 * rx;
        m_path.MoveToPoint(first);
        AppendSample(m_hitPolygon, first);
        MyPoint2D previous = first;
        for (int i = 0; i < 4; ++i) {
            const double a0 = i * (PI / 2.0);
            const double a1 = (i + 1) * (PI / 2.0);
            const MyPoint2D q0{std::cos(a0), std::sin(a0)};
            const MyPoint2D q1{std::cos(a1), std::sin(a1)};
            const MyPoint2D t0{-std::sin(a0), std::cos(a0)};
            const MyPoint2D t1{-std::sin(a1), std::cos(a1)};
            const MyPoint2D end = center + (m_para.v1 * q1.m_x + m_para.v2 * q1.m_y) * 0.5;
            const MyPoint2D c1 = previous
                + (m_para.v1 * t0.m_x + m_para.v2 * t0.m_y) * (kappa * 0.5);
            const MyPoint2D c2 = end
                - (m_para.v1 * t1.m_x + m_para.v2 * t1.m_y) * (kappa * 0.5);
            AddCurve(m_path, m_hitPolygon, previous, c1, c2, end);
            previous = end;
        }
        m_path.CloseSubpath();
        return;
    }

    const MyPoint2D p[4] = {m_para.o, m_para.o + m_para.v1,
        m_para.o + m_para.v1 + m_para.v2, m_para.o + m_para.v2};
    const double lenX = m_para.v1.GetVectorLength();
    const double lenY = m_para.v2.GetVectorLength();
    const double roundX = std::clamp(m_roundX, 0.0, lenX * 0.5);
    const double roundY = std::clamp(m_roundY, 0.0, lenY * 0.5);
    if (roundX <= geometryEpsilon || roundY <= geometryEpsilon) {
        m_path.MoveToPoint(p[0]);
        AppendSample(m_hitPolygon, p[0]);
        for (int i = 1; i < 4; ++i) {
            m_path.AddLineToPoint(p[i]);
            AppendSample(m_hitPolygon, p[i]);
        }
        m_path.CloseSubpath();
        return;
    }

    MyPoint2D incoming[4], outgoing[4], inDirection[4], outDirection[4];
    for (int i = 0; i < 4; ++i) {
        const MyPoint2D prev = p[(i + 3) % 4];
        const MyPoint2D next = p[(i + 1) % 4];
        inDirection[i] = UnitVector(p[i] - prev);
        outDirection[i] = UnitVector(next - p[i]);
        const bool inAlongX = (i % 2 == 1);
        const bool outAlongX = !inAlongX;
        const double inRadius = inAlongX ? roundX : roundY;
        const double outRadius = outAlongX ? roundX : roundY;
        incoming[i] = p[i] - inDirection[i] * inRadius;
        outgoing[i] = p[i] + outDirection[i] * outRadius;
    }

    m_path.MoveToPoint(outgoing[0]);
    AppendSample(m_hitPolygon, outgoing[0]);
    for (int step = 1; step <= 4; ++step) {
        const int i = step % 4;
        m_path.AddLineToPoint(incoming[i]);
        AppendSample(m_hitPolygon, incoming[i]);
        const double inRadius = (i % 2 == 1) ? roundX : roundY;
        const double outRadius = (i % 2 == 1) ? roundY : roundX;
        const MyPoint2D c1 = incoming[i] + inDirection[i] * (kappa * inRadius);
        const MyPoint2D c2 = outgoing[i] - outDirection[i] * (kappa * outRadius);
        AddCurve(m_path, m_hitPolygon, incoming[i], c1, c2, outgoing[i]);
    }
    m_path.CloseSubpath();
}

void RectShape::UpdateBoundsForDoc(Document* doc)
{
    const double lenX = m_para.v1.GetVectorLength();
    const double lenY = m_para.v2.GetVectorLength();
    m_roundX = std::clamp(std::isfinite(m_roundX) ? m_roundX : 0.0, 0.0, lenX * 0.5);
    m_roundY = std::clamp(std::isfinite(m_roundY) ? m_roundY : 0.0, 0.0, lenY * 0.5);
    RebuildPath();
    m_boundPara = m_para;
    m_bounds = {m_para.o, m_para.o + m_para.v1,
        m_para.o + m_para.v1 + m_para.v2, m_para.o + m_para.v2};

    const double scaleDIP = (doc && doc->m_controller && doc->m_controller->m_canvas)
        ? doc->m_controller->m_canvas->m_scaleDIP : 1.0;
    const double pad = GetWidthWithDoc(doc) * 0.5 + 4.0 / std::max(scaleDIP, 1e-6);
    const wxRect2DDouble box = m_path.CalcBox();
    m_mouseBoundRect = MyRect2D(box);
    m_mouseBoundRect.Inset(-pad, -pad);
    m_mouseBounds = {m_mouseBoundRect.GetLeftTop(), m_mouseBoundRect.GetRightTop(),
        m_mouseBoundRect.GetRightBottom(), m_mouseBoundRect.GetLeftBottom()};
    
    if (m_fillColor.IsGradient()) {
        if (!m_fillColor.CalcWxGradientStops(m_fillColor.gradientStops, m_gradientStops)) {
            //  Fallback
            m_gradientStops = wxGraphicsGradientStops{};
        }
        UpdateGradientPointsFromColorDesc(m_path, m_fillColor,
            m_gradientPoint1, m_gradientPoint2);
    }
}

void RectShape::DrawForDoc(Document* doc, MyGraphicsContext* gc, MyRect2D rect,
    bool printing, bool selected)
{
    if (!gc)
        return;
    wxColour color;
    color.SetRGBA(m_color);
    gc->PushState();
    gc->SetPen(color, GetWidthWithDoc(doc));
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
    gc->PopState();
}

void RectShape::DrawSelectionMarkForDoc(Document* doc, MyGraphicsContext* gc,
    MyRect2D rect)
{
    if (!gc)
        return;
    gc->PushState();
    gc->SetPen(*wxRED, GetWidthWithDoc(doc) + 3.0 /
        ((doc && doc->m_controller && doc->m_controller->m_canvas)
            ? doc->m_controller->m_canvas->m_scaleDIP : 1.0));
    gc->SetBrush(*wxTRANSPARENT_BRUSH);
    gc->DrawPath(m_path);
    gc->PopState();
}

void RectShape::DrawMouseMarkForDoc(Document* doc, MyGraphicsContext* gc,
    MyRect2D rect)
{
    if (!gc || !doc || !doc->m_controller || !doc->m_controller->m_canvas)
        return;
    const double scaleDIP = doc->m_controller->m_canvas->m_scaleDIP;
    gc->PushState();
    gc->SetPen(wxColour(0, 255, 255, 128), GetWidthWithDoc(doc) + 6.0 / scaleDIP);
    gc->SetBrush(*wxTRANSPARENT_BRUSH);
    gc->DrawPath(m_path);
    auto tool = doc->m_controller->CurrentToolSet();
    if (tool && tool->GetType() == ToolSetType::RectShape && !m_isEllipse) {
        const double r = 3.0 / scaleDIP;
        gc->SetPen(*wxBLACK, 1.0 / scaleDIP);
        gc->SetBrush(*wxWHITE_BRUSH);
        const MyPoint2D hx = RoundXHandle();
        const MyPoint2D hy = RoundYHandle();
        gc->DrawRectangle(hy.m_x - r, hy.m_y - r, 2 * r, 2 * r);
        gc->DrawEllipse(hx.m_x - r, hx.m_y - r, 2 * r, 2 * r);
    }
    gc->PopState();
}

int RectShape::HitTestInDoc(MyPoint2D pos, Document* doc)
{
    double scaleDIP = (doc && doc->m_controller && doc->m_controller->m_canvas)
        ? doc->m_controller->m_canvas->m_scaleDIP : 1.0;
    const double tolerance = GetWidthWithDoc(doc) * 0.5 + 4.0 / std::max(scaleDIP, 1e-6);
    if (!m_isEllipse && doc && doc->m_controller && doc->m_controller->CurrentToolSet() &&
        doc->m_controller->CurrentToolSet()->GetType() == ToolSetType::RectShape) {
        const double handleRadius = 4.0 / std::max(scaleDIP, 1e-6);
        if ((pos - RoundXHandle()).GetVectorLength() <= handleRadius)
            return 2;
        if ((pos - RoundYHandle()).GetVectorLength() <= handleRadius)
            return 3;
    }
    int index = 0;
    double t = 0.0;
    if (m_path.HitTest(pos, tolerance, &index, &t))
        return 1;
    if (m_fillColor.type != ColorDesc::Type::None &&
        m_hitPolygon.size() >= 3 &&
        pos.IsContainedInPolygon(m_hitPolygon, wxWINDING_RULE))
        return 1;
    return 0;
}

PosInfo RectShape::TransformPositionInDoc(Document* doc, const wxAffineMatrix2D& tr)
{
    const RectShapePosInfo original{m_para, m_roundX, m_roundY,
        m_gradientPoint1, m_gradientPoint2};
    const double oldXLength = m_para.v1.GetVectorLength();
    const double oldYLength = m_para.v2.GetVectorLength();
    m_para.o = tr.TransformPoint(m_para.o);
    m_para.v1 = tr.TransformDistance(m_para.v1);
    m_para.v2 = tr.TransformDistance(m_para.v2);
    if (oldXLength > geometryEpsilon)
        m_roundX *= m_para.v1.GetVectorLength() / oldXLength;
    if (oldYLength > geometryEpsilon)
        m_roundY *= m_para.v2.GetVectorLength() / oldYLength;
    UpdateBoundsForDoc(doc);
    //  The gradient color points should be updated after the bounding box are
    //  calculated
    m_gradientPoint1 = tr.TransformPoint(original.gradientPoint1);
    m_gradientPoint2 = tr.TransformPoint(original.gradientPoint2);
    UpdateColorDescFromGradientPoints(m_path, m_fillColor,
        m_gradientPoint1, m_gradientPoint2);
    return original;
}

PosInfo RectShape::RestorePositionInDoc(Document* doc, const PosInfo& pos)
{
    const RectShapePosInfo original{m_para, m_roundX, m_roundY,
        m_gradientPoint1, m_gradientPoint2};
    if (const auto* shapePos = std::get_if<RectShapePosInfo>(&pos)) {
        m_para = shapePos->para;
        m_roundX = shapePos->roundX;
        m_roundY = shapePos->roundY;
        UpdateBoundsForDoc(doc);
        //  The gradient color points should be updated after the bounding box are
        //  calculated
        m_gradientPoint1 = shapePos->gradientPoint1;
        m_gradientPoint2 = shapePos->gradientPoint2;
        UpdateColorDescFromGradientPoints(m_path, m_fillColor,
            shapePos->gradientPoint1, shapePos->gradientPoint2);
    }
    return original;
}

bool RectShape::IsObjectContainedInPolygon(const std::vector<MyPoint2D>& points,
    wxPolygonFillMode rule)
{
    if (m_hitPolygon.empty())
        return false;
    size_t inside = 0;
    for (const auto& point : m_hitPolygon)
        if (point.IsContainedInPolygon(points, rule))
            ++inside;
    return inside * 2 >= m_hitPolygon.size();
}

std::vector<ObjectInfo> RectShape::GetObjectInfoInDoc(Document* doc) const
{
    std::vector<ObjectInfo> info;
    if (!doc)
        return info;
    info.push_back(ObjectInfo{ObjectInfo::Type::Id, IndexAsInt(doc->IndexOfObject(this)), false});
    info.push_back(ObjectInfo{ObjectInfo::Type::PositionX, m_para.o.m_x});
    info.push_back(ObjectInfo{ObjectInfo::Type::PositionY, m_para.o.m_y});
    double width, height, rotation, skew;
    m_para.CalcMetrics(&width, &height, &rotation, &skew);
    info.push_back(ObjectInfo{ObjectInfo::Type::Width, width});
    info.push_back(ObjectInfo{ObjectInfo::Type::Height, height});
    info.push_back(ObjectInfo{ObjectInfo::Type::Rotation, rotation});
    info.push_back(ObjectInfo{ObjectInfo::Type::SkewAngle, skew});
    info.push_back(ObjectInfo{ObjectInfo::Type::LineWidth, m_width});
    info.push_back(ObjectInfo{ObjectInfo::Type::StrokeColor, m_color});
    info.push_back(ObjectInfo{ObjectInfo::Type::FillColor, m_fillColor});
    info.push_back(ObjectInfo{ObjectInfo::Type::Comment, m_comment});
    return info;
}

ObjectInfo RectShape::ApplyObjectInfoInDoc(Document* doc, const ObjectInfo& info)
{
    ObjectInfo undoInfo;
    if (!doc || !doc->m_controller)
        return undoInfo;

    bool geometryChanged = false;
    bool drawingChanged = false;
    RectShapePosInfo original{m_para, m_roundX, m_roundY,
        m_gradientPoint1, m_gradientPoint2};
    if (ApplyPositionInfo(info, undoInfo, &m_para.o)) {
        geometryChanged = true;
    } else if (info.type == ObjectInfo::Type::Width ||
        info.type == ObjectInfo::Type::Height ||
        info.type == ObjectInfo::Type::Rotation ||
        info.type == ObjectInfo::Type::SkewAngle) {
        if (const auto* value = std::get_if<double>(&info.value)) {
            double width, height, rotation, skew;
            m_para.CalcMetrics(&width, &height, &rotation, &skew);
            const double oldXLength = m_para.v1.GetVectorLength();
            const double oldYLength = m_para.v2.GetVectorLength();
            if (info.type == ObjectInfo::Type::Width) {
                if (*value <= geometryEpsilon) return undoInfo;
                undoInfo = ObjectInfo{info.type, width};
                width = *value;
            } else if (info.type == ObjectInfo::Type::Height) {
                if (std::abs(*value) <= geometryEpsilon) return undoInfo;
                undoInfo = ObjectInfo{info.type, height};
                height = *value;
            } else if (info.type == ObjectInfo::Type::Rotation) {
                undoInfo = ObjectInfo{info.type, rotation};
                rotation = NormalizeTurn(*value);
            } else {
                if (*value <= -0.24 || *value >= 0.24) return undoInfo;
                undoInfo = ObjectInfo{info.type, skew};
                skew = *value;
            }
            m_para.FromMetrics(width, height, rotation, skew);
            const double newXLength = m_para.v1.GetVectorLength();
            const double newYLength = m_para.v2.GetVectorLength();
            if (oldXLength > geometryEpsilon)
                m_roundX *= newXLength / oldXLength;
            if (oldYLength > geometryEpsilon)
                m_roundY *= newYLength / oldYLength;
            geometryChanged = true;
        }
    } else if (ApplyDoubleInfo(info, undoInfo, &m_width,
        ObjectInfo::Type::LineWidth)) {
        if (m_width < 0.0) {
            m_width = std::get<double>(undoInfo.value);
            undoInfo = {};
        }
        drawingChanged = undoInfo.type != ObjectInfo::Type::None;
    } else if (ApplyUInt32Info(info, undoInfo, &m_color,
        ObjectInfo::Type::StrokeColor)) {
        drawingChanged = undoInfo.type != ObjectInfo::Type::None;
    } else if (ApplyColorDescInfo(info, undoInfo, &m_fillColor,
        ObjectInfo::Type::FillColor)) {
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
            auto p1 = original.para.PointToInternal(original.gradientPoint1);
            auto p2 = original.para.PointToInternal(original.gradientPoint2);
            m_gradientPoint1 = m_para.PointFromInternal(p1);
            m_gradientPoint2 = m_para.PointFromInternal(p2);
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

std::string RectShape::DumpForDoc(Document* doc)
{
    const size_t index = doc ? doc->IndexOfObject(this) : SIZE_MAX;
    const std::string id = index == SIZE_MAX ? "*" : std::to_string(index);
    return string_format("RectShape(%s) {%g,%g},{%g,%g},{%g,%g} %s",
        id.c_str(), m_para.o.m_x, m_para.o.m_y, m_para.v1.m_x, m_para.v1.m_y,
        m_para.v2.m_x, m_para.v2.m_y, m_isEllipse ? "ellipse" : "parallelogram");
}