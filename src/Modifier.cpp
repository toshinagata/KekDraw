#include "Modifier.h"
#include "Document.h"
#include "Controller.h"
#include "Canvas.h"

Modifier::Modifier()
{
}

Modifier::~Modifier()
{
}

//  Serialize
json Modifier::ToDict(const std::vector<CObjSPtr> &objlist, IndexLists &indexLists)
{
    json dict;
    dict["class"] = "Modifier";
    dict["pos"] = m_pos.ToString();
    dict["xaxis"] = m_xaxis.ToString();
    dict["scale"] = m_scale;
    dict["index"] = m_index;
    if (m_index >= 0)
        pushUnique(indexLists.modifiers, m_index);
    if (m_color != g_BlackColor)
        dict["color"] = m_color;
    if (m_comment != "")
        dict["comment"] = m_comment;
    return dict;
}
    
//  Deserialize
int Modifier::FromDict(json &dict, const std::vector<CObjSPtr> &objlist,
    const IndexMaps &indexMaps)
{
    int status = 0;
    try {
        status = 1;
        auto pos = MyPoint2D::FromString(dict["pos"]);
        if (!pos.has_value())
            return status;
        status = 2;
        auto xaxis = MyPoint2D::FromString(dict["xaxis"]);
        if (!xaxis.has_value())
            return status;
        status = 3;
        double scale = dict["scale"];
        status = 4;
        int index = dict["index"];
        if (index >= 0 && indexMaps.modifiers.count(index) > 0)
            index = indexMaps.modifiers.at(index);
        else return status;  //  index must be valid
        status = 5;
        std::string comment;
        if (dict.contains("comment"))
            comment = dict["comment"];
        status = 6;
        uint32_t color = g_BlackColor;
        if (dict.contains("color"))
            color = dict["color"];
        m_index = index;
        m_scale = scale;
        m_pos = pos.value();
        m_xaxis = xaxis.value();
        m_comment = comment;
        m_color = color;
        return 0;
    } catch (const json::exception& e) {
        return status;
    }
}

void Modifier::SetModifierIndexForDoc(Document *doc, int index)
{
    const ModifierDef *md = Document::ModifierForIndex(index);
    if (md == nullptr)
        return;  //  Do nothing
    m_index = index;
    m_cachedParts = md->parts;  //  Copy
    UpdateBoundsForDoc(doc);
}

bool Modifier::IsObjectContainedInPolygon(const std::vector<MyPoint2D>& points,
    wxPolygonFillMode rule)
{
    //  m_bounds consist of 4 points representing the rotated rectangle,
    if (m_bounds.size() < 4)
        return false;
    if (m_bounds[0].IsContainedInPolygon(points, rule)
        || m_bounds[1].IsContainedInPolygon(points, rule)
        || m_bounds[2].IsContainedInPolygon(points, rule)
        || m_bounds[3].IsContainedInPolygon(points, rule)) {
        return true;
    } else return false;
}

//  Bounding rectangle
void Modifier::UpdateBoundsForDoc(Document *doc)
{
    //  Cache the path
    //  The center position in ModifierPart (mp) will be transformed as follows:
    //  translate(mp.pos) -> scale(m_scale) -> rotate(atan2(m_xaxis.m_y,m_xaxis.m_x))
    //  -> translate(m_pos)
    //  The path in mp will be transformed
    auto *md = Document::ModifierForIndex(m_index);
    if (md) {
        if (md->parts.size() != m_cachedParts.size())
            m_cachedParts = md->parts;  //  Copy
        wxAffineMatrix2D tr;
        double sx = m_xaxis.m_x;
        double sy = m_xaxis.m_y;
        tr.Scale(m_scale, m_scale);
        for (int i = 0; i < m_cachedParts.size(); i++) {
            //  Calculate the center position of this part
            auto &mp = m_cachedParts[i];
            auto &mpOrig = md->parts[i];
            mp.pos.m_x = m_pos.m_x + (mpOrig.pos.m_x * sx - mpOrig.pos.m_y * sy) * m_scale;
            mp.pos.m_y = m_pos.m_y + (mpOrig.pos.m_x * sy + mpOrig.pos.m_y * sx) * m_scale;
            wxAffineMatrix2D tr2 = tr;
            tr2.Translate(mp.pos.m_x, mp.pos.m_y);
            mp.path = mpOrig.path;
            mp.path.Transform(tr2);
        }
    }
    MyPoint2D yaxis = { -m_xaxis.m_y, m_xaxis.m_x };
    m_boundPara.o = m_pos;
    m_boundPara.v1 = m_xaxis * md->width * m_scale;
    m_boundPara.v2 = yaxis * md->height * m_scale;
    m_bounds = { m_boundPara.o, m_boundPara.o + m_boundPara.v1,
        m_boundPara.o + m_boundPara.v1 + m_boundPara.v2, m_boundPara.o + m_boundPara.v2 };
    auto scaleDIP = 1.0;
    if (doc && doc->m_controller && doc->m_controller->m_canvas) {
        scaleDIP = doc->m_controller->m_canvas->m_scaleDIP;
    }
    double w = 3.0 / scaleDIP;
    ParaBase mpara;
    mpara.o = m_pos - (m_xaxis + yaxis) * w; 
    mpara.v1 = m_boundPara.v1 + m_xaxis * (2 * w);
    mpara.v2 = m_boundPara.v2 + yaxis * (2 * w);
    m_mouseBounds.clear();
    m_mouseBounds.push_back(mpara.o);
    m_mouseBounds.push_back(mpara.o + mpara.v1);
    m_mouseBounds.push_back(mpara.o + mpara.v1 + mpara.v2);
    m_mouseBounds.push_back(mpara.o + mpara.v2);
    m_mouseBoundRect = MyRect2D::RectEnclosingPoints(m_mouseBounds);
}

//  Draw self
void Modifier::DrawForDoc(Document *doc, MyGraphicsContext *gc,
    MyRect2D rect, bool printing, bool selected)
{
    wxColour colour;
    colour.SetRGBA(m_color);
    gc->PushState();
    for (auto mp: m_cachedParts) {
        if (mp.width > 0.0)
            gc->SetPen(colour, mp.width);
        else
            gc->SetPen(wxNullPen);
        if (mp.fill)
            gc->SetBrush(colour);
        else
            gc->SetBrush(*wxTRANSPARENT_BRUSH);
        gc->DrawPath(mp.path);
    }
    gc->PopState();
}

//  Draw selection mark
void Modifier::DrawSelectionMarkForDoc(Document *doc, MyGraphicsContext *gc, MyRect2D rect)
{
    if (!doc || !doc->m_controller || !doc->m_controller->m_canvas)
        return;
    double scaleDIP = doc->m_controller->m_canvas->m_scaleDIP;
    gc->PushState();
    for (auto mp: m_cachedParts) {
        gc->SetPen(*wxRED, mp.width + 3.0 / scaleDIP);
        gc->SetBrush(*wxTRANSPARENT_BRUSH);
        gc->DrawPath(mp.path);
    }
    gc->PopState();
}

//  Hit test
int Modifier::HitTestInDoc(MyPoint2D pos, Document *doc)
{
    if (pos.IsContainedInPolygon(m_mouseBounds, wxWINDING_RULE))
        return 1;
    else return 0;
}

//  Transform position
PosInfo Modifier::TransformPositionInDoc(Document *doc, const wxAffineMatrix2D &tr)
{
    PosInfo opos = PointPair(m_pos, m_xaxis);
    m_pos = tr.TransformPoint(m_pos);
    auto xaxis = tr.TransformDistance(m_xaxis);
    double d = xaxis.GetVectorLength();
    if (d > 1e-8)
        m_xaxis = xaxis / d;  //  Normalize
    UpdateBoundsForDoc(doc);
    return opos;
}

//  Restore position
PosInfo Modifier::RestorePositionInDoc(Document *doc, const PosInfo &pos)
{
    PosInfo opos = PointPair(m_pos, m_xaxis);
    if (auto p = std::get_if<PointPair>(&pos)) {
        m_pos = p->first;
        m_xaxis = p->second;
        UpdateBoundsForDoc(doc);
    }
    return opos;
}

std::vector<ObjectInfo> Modifier::GetObjectInfoInDoc(Document *doc) const
{
    std::vector<ObjectInfo> infoList;
    if (!doc)
        return infoList;
    infoList.push_back(ObjectInfo{
        ObjectInfo::Type::Id, IndexAsInt(doc->IndexOfObject(this)), false});
    infoList.push_back(ObjectInfo{
        ObjectInfo::Type::PositionX, m_pos.m_x});
    infoList.push_back(ObjectInfo{
        ObjectInfo::Type::PositionY, m_pos.m_y});
    infoList.push_back(ObjectInfo{
        ObjectInfo::Type::Scale, m_scale});
    infoList.push_back(ObjectInfo{
        ObjectInfo::Type::StrokeColor, m_color});
    double ang = std::atan2(m_xaxis.m_y, m_xaxis.m_x) / (2 * PI);
    infoList.push_back(ObjectInfo{
        ObjectInfo::Type::Rotation, ang});
    infoList.push_back(ObjectInfo{
        ObjectInfo::Type::Comment, m_comment});
    return std::move(infoList);
}

ObjectInfo Modifier::ApplyObjectInfoInDoc(Document *doc, const ObjectInfo &info)
{
    ObjectInfo undoInfo;
    if (!doc && !doc->m_controller)
        return undoInfo;
    double angle = std::atan2(m_xaxis.m_y, m_xaxis.m_x) / (2 * PI);
    bool res = ApplyPositionInfo(info, undoInfo, &m_pos) ||
        ApplyDoubleInfo(info, undoInfo,
            &m_scale, ObjectInfo::Type::Scale) ||
        ApplyUInt32Info(info, undoInfo,
            &m_color, ObjectInfo::Type::StrokeColor) ||
        ApplyDoubleInfo(info, undoInfo,
            &angle, ObjectInfo::Type::Rotation) ||
        ApplyCommentInfo(info, undoInfo);
    if (undoInfo.type == ObjectInfo::Type::Rotation) {
        m_xaxis.m_x = std::cos(angle * 2 * PI);
        m_xaxis.m_y = std::sin(angle * 2 * PI);
    }
    if (undoInfo.type != ObjectInfo::Type::None && undoInfo.type != ObjectInfo::Type::Comment) {
        doc->m_controller->SetNeedsDisplay(m_mouseBoundRect);
        UpdateBoundsForDoc(doc);
        doc->m_controller->SetNeedsDisplay(m_mouseBoundRect);
    }
    return undoInfo;
}

std::string Modifier::DumpForDoc(Document *doc)
{
    size_t idx = doc->IndexOfObject(this);
    std::string idx_str;
    if (idx == SIZE_MAX)
        idx_str = "*";
    else idx_str = string_format("%zu", idx);
    return string_format("Modifier(%s) [%d] {%g,%g},{%g,%g}",
        idx_str.c_str(), m_index, m_pos.m_x, m_pos.m_y, m_xaxis.m_x, m_xaxis.m_y);
}
