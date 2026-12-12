#include "Line.h"
#include "Document.h"
#include "Controller.h"
#include "Canvas.h"

Line::Line(MyPoint2D pos1, MyPoint2D pos2, double width)
    : m_pos1(pos1), m_pos2(pos2), m_width(width)
{
}

Line::~Line()
{
}

//  Serialize
json Line::ToDict(const std::vector<CObjSPtr> &objlist, IndexLists &indexLists)
{
    json dict;
    dict["class"] = "Line";
    dict["points"] = { m_pos1.ToString(), m_pos2.ToString() };
    dict["width"] = m_width;
    dict["startMarker"] = m_startMarker.ToDict(indexLists.markers);
    dict["endMarker"] = m_endMarker.ToDict(indexLists.markers);
    if (m_color != g_BlackColor)
        dict["color"] = m_color;
    if (m_comment != "")
        dict["comment"] = m_comment;
    return dict;
}
    
//  Deserialize
int Line::FromDict(json &dict, const std::vector<CObjSPtr> &objlist,
    const IndexMaps &indexMaps)
{
    int status = 0;
    try {
        status = 1;
        auto pos1 = MyPoint2D::FromString(dict["points"][0]);
        auto pos2 = MyPoint2D::FromString(dict["points"][1]);
        status = 2;
        double width = dict["width"];
        status = 3;
        MarkerUse startMarker = m_startMarker;
        if (dict.contains("startMarker") && startMarker.FromDict(dict["startMarker"],
            indexMaps.markers) != 0)
            return status;
        status = 4;
        MarkerUse endMarker = m_endMarker;
        if (dict.contains("endMarker") && endMarker.FromDict(dict["endMarker"],
            indexMaps.markers) != 0)
            return status;
        status = 5;
        if (!pos1.has_value() || !pos2.has_value())
            return 1;
        status = 6;
        std::string comment;
        if (dict.contains("comment"))
            comment = dict["comment"];
        status = 7;
        uint32_t color = g_BlackColor;
        if (dict.contains("color"))
            color = dict["color"];
        m_pos1 = pos1.value();
        m_pos2 = pos2.value();
        m_width = width;
        m_startMarker = startMarker;
        m_endMarker = endMarker;
        m_comment = comment;
        m_color = color;
        return 0;
    } catch (const json::exception& e) {
        return status;
    }
}

//  Setter (with undo support)
#if 0
void Line::SetArrowForDoc(Document *doc,
    ArrowType startArrow, ArrowType endArrow, double arrowSize)
{
    if (CObjSPtr o; doc && (o = doc->FindObject(this))) {
        //  Get a shared_ptr to ensure "this" to be alive at undo time
        doc->GetUndoManager().RegisterUndo([o, doc,
            startArrow = m_startArrow, endArrow = m_endArrow, arrowSize = m_arrowSize]()
            { if (o)
                static_cast<Line *>(o.get())->SetArrowForDoc(doc,
                    startArrow, endArrow, arrowSize ); });
    }
    m_startArrow = startArrow;
    m_endArrow = endArrow;
    m_arrowSize = arrowSize;
    UpdateBoundsForDoc(doc);
}
#endif

//  Setter (with undo support)
//  Either pos1 or pos2 can be MyPoint2D::Invalid
void Line::ModifyPointsForDoc(Document *doc, MyPoint2D pos1, MyPoint2D pos2)
{
    if (CObjSPtr o; doc && (o = doc->FindObject(this))) {
        //  Get a shared_ptr to ensure "this" to be alive at undo time
        doc->GetUndoManager().RegisterUndo([o, doc, pos1 = m_pos1, pos2 = m_pos2]()
            { if (o)
                static_cast<Line *>(o.get())->ModifyPointsForDoc(doc, pos1, pos2); });
    }
    if (pos1 != MyPoint2D::Invalid)
        m_pos1 = pos1;
    if (pos2 != MyPoint2D::Invalid)
        m_pos2 = pos2;
}

double Line::GetWidthWithDoc(Document *doc)
{
    if (m_width != 0.0)
        return m_width;
    else if (doc)
        return doc->m_settings.bondWidth;
    else
        return 1.0;
}

bool Line::IsObjectContainedInPolygon(const std::vector<MyPoint2D>& points,
    wxPolygonFillMode rule)
{
    if (m_pos1.IsContainedInPolygon(points, rule)
        || m_pos2.IsContainedInPolygon(points, rule)) {
        return true;
    } else return false;
}

//  Bounding rectangle
void Line::UpdateBoundsForDoc(Document *doc)
{
    double width = GetWidthWithDoc(doc);
    wxRect2DDouble rect1, rect2;
    //  Cache the path for markers
    if (m_startMarker.index >= 0) {
        CalcMarkerPathForDoc(doc, m_startMarkerPath, m_startMarker, width,
            m_pos1, m_pos1 - m_pos2);
        rect1 = m_startMarkerPath.CalcBox();
    }
    if (m_endMarker.index >= 0) {
        CalcMarkerPathForDoc(doc, m_endMarkerPath, m_endMarker, width,
            m_pos2, m_pos2 - m_pos1);
        rect2 = m_endMarkerPath.CalcBox();
    }
    auto vx = m_pos2 - m_pos1;
    double d = vx.GetVectorLength();
    if (d > 1e-4)
        vx = vx / d;
    else
        vx = wxPoint2DDouble{1.0, 0.0};
    auto vy = wxPoint2DDouble(-vx.m_y, vx.m_x);
    auto w = width / 2;
    //  Calculate bounds (i==0) and mouseBounds (i==1)
    for (int i = 0; i < 2; i++) {
        std::vector<MyPoint2D> b;
        b.push_back(MyPoint2D(m_pos1.m_x + w * (-vx.m_x + vy.m_x),
            m_pos1.m_y + w * (-vx.m_y + vy.m_y)));
        b.push_back(MyPoint2D(m_pos1.m_x + w * (-vx.m_x - vy.m_x),
            m_pos1.m_y + w * (-vx.m_y - vy.m_y)));
        b.push_back(MyPoint2D(m_pos2.m_x + w * (vx.m_x - vy.m_x),
            m_pos2.m_y + w * (vx.m_y - vy.m_y)));
        b.push_back(MyPoint2D(m_pos2.m_x + w * (vx.m_x + vy.m_x),
            m_pos2.m_y + w * (vx.m_y + vy.m_y)));
        if (i == 0) {
            MyRect2D r = MyRect2D::RectEnclosingPoints(b);
            m_boundPara = { r.GetLeftTop(), MyPoint2D(r.m_width, 0.0),
                MyPoint2D(0.0, r.m_height) };
            m_bounds = std::move(b);
            double scaleDIP = 1.0;
            if (doc && doc->m_controller && doc->m_controller->m_canvas) {
                scaleDIP = doc->m_controller->m_canvas->m_scaleDIP;
            }
            w = std::max(w + 1.5 / scaleDIP, 3.0 / scaleDIP);
        } else {
            m_mouseBoundRect = MyRect2D::RectEnclosingPoints(b);
            if (rect1.m_width > 0) {
                rect1.Inset(-w, -w);
                m_mouseBoundRect.Union(rect1);
            }
            if (rect2.m_width > 0) {
                rect2.Inset(-w, -w);
                m_mouseBoundRect.Union(rect2);
            }
            m_mouseBounds = std::move(b);
        }
    }

/*
    auto &ap = m_arrowPoints;
    for (int i = 0; i < 4; i++) {
        ap[i] = MyPoint2D::Invalid;
    }
    auto v = m_pos2 - m_pos1;
    auto d = v.GetVectorLength();
    auto dx = width * m_arrowSize * 2.414;
    auto dy = width * m_arrowSize;
    MyPoint2D vx, vy;
    if (d > width) {
        //  Create arrows if necessary
        vx = v / d;
        vy = MyPoint2D(-vx.m_y, vx.m_x);
        if (m_startArrow != ArrowType::None) {
            if (m_startArrow == ArrowType::Both || m_startArrow == ArrowType::Left) {
                ap[0].m_x = m_pos1.m_x + vx.m_x * (dx) + vy.m_x * (-dy);
                ap[0].m_y = m_pos1.m_y + vx.m_y * (dx) + vy.m_y * (-dy);
            }
            if (m_startArrow == ArrowType::Both || m_startArrow == ArrowType::Right) {
                ap[1].m_x = m_pos1.m_x + vx.m_x * (dx) + vy.m_x * (dy);
                ap[1].m_y = m_pos1.m_y + vx.m_y * (dx) + vy.m_y * (dy);
            }
        }
        if (m_endArrow != ArrowType::None) {
            if (m_endArrow == ArrowType::Both || m_endArrow == ArrowType::Left) {
                ap[2].m_x = m_pos2.m_x + vx.m_x * (-dx) + vy.m_x * (-dy);
                ap[2].m_y = m_pos2.m_y + vx.m_y * (-dx) + vy.m_y * (-dy);
            }
            if (m_endArrow == ArrowType::Both || m_endArrow == ArrowType::Right) {
                ap[3].m_x = m_pos2.m_x + vx.m_x * (-dx) + vy.m_x * (dy);
                ap[3].m_y = m_pos2.m_y + vx.m_y * (-dx) + vy.m_y * (dy);
            }
        }
    } else {
        v = MyPoint2D(1.0, 0.0);
        d = 1.0;
        vx = v;
        vy = MyPoint2D(0.0, 1.0);
    }
    double w = width / 2.0;
    dx += w;
    dy += w;
*/
}

//  Draw self
void Line::DrawForDoc(Document *doc, MyGraphicsContext *gc,
    MyRect2D rect, bool printing, bool selected)
{
    wxColour colour;
    colour.SetRGBA(m_color);
    double width = GetWidthWithDoc(doc); 
    gc->PushState();
    gc->SetPen(colour, width);
    gc->SetBrush(*wxTRANSPARENT_BRUSH);
    gc->StrokeLine(m_pos1.m_x, m_pos1.m_y, m_pos2.m_x, m_pos2.m_y);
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

//  Draw selection mark
void Line::DrawSelectionMarkForDoc(Document *doc, MyGraphicsContext *gc, MyRect2D rect)
{
    if (!doc || !doc->m_controller || !doc->m_controller->m_canvas)
        return;
    double scaleDIP = doc->m_controller->m_canvas->m_scaleDIP;
    gc->PushState();
    gc->SetPen(*wxRED, GetWidthWithDoc(doc) + 3.0 / scaleDIP);
    gc->SetBrush(*wxTRANSPARENT_BRUSH);
    gc->StrokeLine(m_pos1.m_x, m_pos1.m_y, m_pos2.m_x, m_pos2.m_y);
    if (m_startMarker.index >= 0)
        gc->DrawPath(m_startMarkerPath);
    if (m_endMarker.index >= 0)
        gc->DrawPath(m_endMarkerPath);
    gc->PopState();
}

void Line::DrawMouseMarkForDoc(Document *doc, MyGraphicsContext *gc, MyRect2D rect)
{
    if (!doc || !doc->m_controller || !doc->m_controller->m_canvas)
        return;
    double scaleDIP = doc->m_controller->m_canvas->m_scaleDIP;
    CObject::DrawMouseMarkForDoc(doc, gc, rect);
    gc->PushState();
    wxColour color = wxColour(0, 255, 255, 128);
    double wid = GetWidthWithDoc(doc) + 6.0 / scaleDIP;
    if (auto tool = doc->m_controller->CurrentToolSet();
        tool && tool->GetType() == ToolSetType::Line) {
        gc->SetPen(*wxBLACK, 1.0 / scaleDIP);
        gc->SetBrush(*wxWHITE_BRUSH);
        double r = (wid - 1.0 / scaleDIP) / 2;
        gc->DrawEllipse(m_pos1.m_x - r, m_pos1.m_y - r, r * 2, r * 2);
        gc->DrawEllipse(m_pos2.m_x - r, m_pos2.m_y - r, r * 2, r * 2);
    }
    gc->PopState();
}

//  Hit test
int Line::HitTestInDoc(MyPoint2D pos, Document *doc)
{
    double scaleDIP = 1.0;
    if (doc && doc->m_controller && doc->m_controller->m_canvas)
        scaleDIP = doc->m_controller->m_canvas->m_scaleDIP;
    double w = GetWidthWithDoc(doc) + 4.0 / scaleDIP;
     //  Hit test at the terminal points
    if ((m_pos1 - pos).GetVectorLength() < w) {
        return 2;
    } else if ((m_pos2 - pos).GetVectorLength() < w) {
        return 3;
    } else if (pos.IsContainedInPolygon(m_mouseBounds, wxWINDING_RULE)) {
        return 1;
    } else return 0;
}

//  Transform position
PosInfo Line::TransformPositionInDoc(Document *doc, const wxAffineMatrix2D &tr)
{
    PosInfo opos = PointPair(m_pos1, m_pos2);
    m_pos1 = tr.TransformPoint(m_pos1);
    m_pos2 = tr.TransformPoint(m_pos2);
    UpdateBoundsForDoc(doc);
    return opos;
}

//  Restore position
PosInfo Line::RestorePositionInDoc(Document *doc, const PosInfo &pos)
{
    PosInfo opos = PointPair(m_pos1, m_pos2);
    if (auto p = std::get_if<PointPair>(&pos)) {
        m_pos1 = p->first;
        m_pos2 = p->second;
        UpdateBoundsForDoc(doc);
    }
    return opos;
}

std::vector<ObjectInfo> Line::GetObjectInfoInDoc(Document *doc) const
{
    std::vector<ObjectInfo> infoList;
    if (!doc)
        return infoList;
    infoList.push_back(ObjectInfo{
        ObjectInfo::Type::Id, IndexAsInt(doc->IndexOfObject(this)), false});
    infoList.push_back(ObjectInfo{
        ObjectInfo::Type::PositionX, m_pos1.m_x});
    infoList.push_back(ObjectInfo{
        ObjectInfo::Type::PositionY, m_pos1.m_y});
    infoList.push_back(ObjectInfo{
        ObjectInfo::Type::Position2X, m_pos2.m_x});
    infoList.push_back(ObjectInfo{
        ObjectInfo::Type::Position2Y, m_pos2.m_y});
    infoList.push_back(ObjectInfo{
        ObjectInfo::Type::LineWidth, m_width});
    infoList.push_back(ObjectInfo{
        ObjectInfo::Type::StrokeColor, m_color});
    infoList.push_back(ObjectInfo{
        ObjectInfo::Type::StartMarker, m_startMarker.index});
    infoList.push_back(ObjectInfo{
        ObjectInfo::Type::StartMarkerSX, m_startMarker.scaleX});
    infoList.push_back(ObjectInfo{
        ObjectInfo::Type::StartMarkerSY, m_startMarker.scaleY});
    infoList.push_back(ObjectInfo{
        ObjectInfo::Type::EndMarker, m_endMarker.index});
    infoList.push_back(ObjectInfo{
        ObjectInfo::Type::EndMarkerSX, m_endMarker.scaleX});
    infoList.push_back(ObjectInfo{
        ObjectInfo::Type::EndMarkerSY, m_endMarker.scaleY});
    infoList.push_back(ObjectInfo{
        ObjectInfo::Type::Comment, m_comment});
    return std::move(infoList);
}

ObjectInfo Line::ApplyObjectInfoInDoc(Document *doc, const ObjectInfo &info)
{
    ObjectInfo undoInfo;
    if (!doc && !doc->m_controller)
        return undoInfo;
    bool res = ApplyPositionInfo(info, undoInfo, &m_pos1) ||
        ApplyPositionInfo(info, undoInfo, &m_pos2,
            ObjectInfo::Type::Position2X) ||
        ApplyCommentInfo(info, undoInfo) ||
        ApplyDoubleInfo(info, undoInfo,
            &m_width, ObjectInfo::Type::LineWidth) ||
        ApplyUInt32Info(info, undoInfo,
            &m_color, ObjectInfo::Type::StrokeColor) ||
        ApplyIntInfo(info, undoInfo,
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
            &m_endMarker.scaleY, ObjectInfo::Type::EndMarkerSY);
    if (undoInfo.type != ObjectInfo::Type::None && undoInfo.type != ObjectInfo::Type::Comment) {
        doc->m_controller->SetNeedsDisplay(m_mouseBoundRect);
        UpdateBoundsForDoc(doc);
        doc->m_controller->SetNeedsDisplay(m_mouseBoundRect);
    }
    return undoInfo;
}

std::string Line::DumpForDoc(Document *doc)
{
    size_t idx = doc->IndexOfObject(this);
    std::string idx_str;
    if (idx == SIZE_MAX)
        idx_str = "*";
    else idx_str = string_format("%zu", idx);
    return string_format("Line(%s) {%g,%g}-{%g,%g}",
        idx_str.c_str(), m_pos1.m_x, m_pos1.m_y, m_pos1.m_x, m_pos1.m_y);
}
