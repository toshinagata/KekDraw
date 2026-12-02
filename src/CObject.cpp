#include "CObject.h"
#include "Document.h"
#include "MyColorDialog.h"

std::unordered_map<ObjectInfo::Type, wxString> ObjectInfo::s_nameForType{
    { Type::Id, wxTRANSLATE("ID") },
    { Type::PositionX, wxTRANSLATE("Position-x") },
    { Type::PositionY, wxTRANSLATE("Position-y") },
    { Type::Position2X, wxTRANSLATE("Position2-x") },
    { Type::Position2Y, wxTRANSLATE("Position2-y") },
    { Type::Label, wxTRANSLATE("Label") },
    { Type::Atom1, wxTRANSLATE("Atom1") },
    { Type::Atom2, wxTRANSLATE("Atom2") },
    { Type::Caption, wxTRANSLATE("Caption") },
    { Type::LineWidth, wxTRANSLATE("Line width") },
    { Type::BondStyle, wxTRANSLATE("Bond style") },
    { Type::BondOrder, wxTRANSLATE("Bond order") },
    { Type::BondAlign, wxTRANSLATE("Bond align") },
    { Type::WedgeWidth, wxTRANSLATE("Wedge width") },
    { Type::HashSpacing, wxTRANSLATE("Hash spacing") },
    { Type::BoldWidth, wxTRANSLATE("Bold width") },
    { Type::StrokeColor, wxTRANSLATE("Stroke color") },
    { Type::FillColor, wxTRANSLATE("Fill color") },
    { Type::Width, wxTRANSLATE("Width") },
    { Type::Height, wxTRANSLATE("Height") },
    { Type::Rotation, wxTRANSLATE("Rotation") },
    { Type::SkewAngle, wxTRANSLATE("Skew angle") },
    { Type::StartAngle, wxTRANSLATE("Start angle") },
    { Type::CenterAngle, wxTRANSLATE("Center angle") },
    { Type::StartMarker, wxTRANSLATE("Start marker") },
    { Type::StartMarkerSX, wxTRANSLATE("x-scale") },
    { Type::StartMarkerSY, wxTRANSLATE("y-scale") },
    { Type::EndMarker, wxTRANSLATE("End marker") },
    { Type::EndMarkerSX, wxTRANSLATE("x-scale") },
    { Type::EndMarkerSY, wxTRANSLATE("y-scale") },
    { Type::Scale, wxTRANSLATE("Scale") },
    { Type::ImageWidth, wxTRANSLATE("Image width") },
    { Type::ImageHeight, wxTRANSLATE("Image height") },
    { Type::TrimX, wxTRANSLATE("Trim x") },
    { Type::TrimY, wxTRANSLATE("Trim y") },
    { Type::TrimWidth, wxTRANSLATE("Trim width") },
    { Type::TrimHeight, wxTRANSLATE("Trim height") },
    { Type::Comment, wxTRANSLATE("Comment") },
    { Type::DocBondLength, wxTRANSLATE("Bond length")},
    { Type::DocBondWidth, wxTRANSLATE("Bond width")},
    { Type::DocBondSpacing, wxTRANSLATE("Bond spacing")},
    { Type::DocMarginWidth, wxTRANSLATE("Margin width")},
    { Type::DocFontName, wxTRANSLATE("Font name")},
    { Type::DocFontSize, wxTRANSLATE("Font size")},
    { Type::DocWedgeWidth, wxTRANSLATE("Wedge width")},
    { Type::DocHashSpacing, wxTRANSLATE("Hash spacing")},
    { Type::DocBoldWidth, wxTRANSLATE("Bold width")}
};

bool Marker::operator==(const Marker &other) const
{
    if (m_width != other.m_width)
        return false;
    if (m_color.IsOk() != other.m_color.IsOk() ||
        m_color.IsOk() && (m_color.GetRGBA() != other.m_color.GetRGBA()))
        return false;
    if (m_fillColor.IsOk() != other.m_fillColor.IsOk() ||
        m_fillColor.IsOk() && (m_fillColor.GetRGBA() != other.m_fillColor.GetRGBA()))
        return false;
    if (!(m_path == other.m_path))
        return false;
    return true;
}

json Marker::ToDict() const
{
    json dict;
    std::string s;
    dict["width"] = m_width;
    if (m_color.IsOk()) {
        s = wxString::Format("%08X", m_color.GetRGBA()).ToStdString();
        dict["color"] = s;
    }
    if (m_fillColor.IsOk()) {
        s = wxString::Format("%08X", m_fillColor.GetRGBA()).ToStdString();
        dict["fillColor"] = s;
    }
    json path = m_path.ToDict();
    if (path.size() > 0)
        dict["path"] = path;
    return dict;
}

int Marker::FromDict(json &dict)
{
    int status = 1;
    try {
        double width;
        wxColour col, fillCol;
        std::string s;
        if (dict.contains("width"))
            width = dict["width"];
        status = 2;
        if (dict.contains("color")) {
            s = dict["color"];
            size_t idx;
            unsigned long val = std::stoul(s, &idx, 16);
            if (idx == 8)
                col.SetRGBA(val);
        }
        status = 3;
        if (dict.contains("fillColor")) {
            s = dict["fillColor"];
            size_t idx;
            unsigned long val = std::stoul(s, &idx, 16);
            if (idx == 8)
                fillCol.SetRGBA(val);
        }
        status = 4;
        if (dict.contains("path")) {
            json path = dict["path"];
            if (m_path.FromDict(path) != 0)
                return status;
        }
        m_width = width;
        m_color = col;
        m_fillColor = fillCol;
        return 0;
    } catch (const json::exception& e) {
        return status;
    }
}

json MarkerUse::ToDict(std::vector<int> &markerList) const
{
    json dict;
    dict["index"] = index;
    if (index >= 0)
        pushUnique(markerList, index);
    dict["scaleX"] = scaleX;
    dict["scaleY"] = scaleY;
    return dict;
}

int MarkerUse::FromDict(json &dict, const std::unordered_map<int, int> &markerMap)
{
    int status = 1;
    try {
        index = dict["index"];
        if (index >= 0 && markerMap.count(index) > 0)
            index = markerMap.at(index);
        else index = -1;
        status = 2;
        if (dict.contains("scaleX"))
            scaleX = dict["scaleX"];
        status = 3;
        if (dict.contains("scaleY"))
            scaleY = dict["scaleY"];
        return 0;
    } catch (const json::exception& e) {
        return status;
    }
}

bool ModifierDef::operator==(const ModifierDef &other) const
{
    if (width != other.width || height != other.height)
        return false;
    if (parts.size() != other.parts.size())
        return false;
    for (int i = 0; i < parts.size(); i++) {
        auto &pr0 = parts[i];
        auto &pr1 = other.parts[i];
        if (pr0.pos != pr1.pos || pr0.width != pr1.width || pr0.fill != pr1.fill)
            return false;
        if (!(pr0.path == pr1.path))
            return false;
    }
    return true;
}

json ModifierDef::ToDict() const
{
    json dict;
    dict["width"] = width;
    dict["height"] = height;
    json partsDict = json::array();
    for (auto &pr: parts) {
        json pdict;
        pdict["pos"] = pr.pos.ToString();
        if (pr.width > 0.0)
            pdict["width"] = pr.width;
        pdict["fill"] = pr.fill;
        pdict["path"] = pr.path.ToDict();
        partsDict.push_back(pdict);
    }
    dict["parts"] = partsDict;
    return dict;
}

int ModifierDef::FromDict(json &dict)
{
    int status = 1;
    try {
        //  width, height, parts are not optional
        double w = dict["width"];
        double h = dict["height"];
        json prdicts = dict["parts"];
        std::vector<ModifierPart> prs;
        status = 2;
        for (int i = 0; i < prdicts.size(); i++) {
            auto &prdict = prdicts[i];
            ModifierPart pr;
            auto p = MyPoint2D::FromString(prdict["pos"]);
            if (!p.has_value())
                return status;
            pr.pos = p.value();
            if (prdict.contains("width"))
                pr.width = prdict["width"];
            if (prdict.contains("fill"))
                pr.fill = prdict["fill"];
            if (pr.path.FromDict(prdict["path"]) != 0)
                return status;
            prs.push_back(std::move(pr));
            status++;
        }
        width = w;
        height = h;
        parts = std::move(prs);
        return 0;
    } catch (const json::exception& e) {
        return status;
    }
}

void CObject::DrawMouseMarkForDoc(Document *doc, MyGraphicsContext *gc, MyRect2D rect)
{
    auto path = gc->CreatePath();
    auto &bounds = m_mouseBounds;
    path.MoveToPoint(bounds[0]);
    for (int i = 1; i < bounds.size(); i++) {
        path.AddLineToPoint(bounds[i]);
    }
    path.CloseSubpath();
    gc->SetPen(*wxTRANSPARENT_PEN);
    gc->SetBrush(*wxTheBrushList->FindOrCreateBrush(wxColour(0, 255, 255, 128)));
    gc->DrawPath(path);
}

void CObject::CalcMarkerPathForDoc(Document *doc, MyGraphicsPath &path,
    const MarkerUse &marker, double width, const MyPoint2D &pos, const MyPoint2D &vec)
{
    const Marker *mp = Document::MarkerForIndex(marker.index);
    if (!mp)
        return;
    auto mlp = std::get_if<MyPathCommandList>(&mp->m_path.content);
    if (!mlp)
        return;
    //  Calculate the transform matrix
    wxAffineMatrix2D tr;
    double d = vec.GetVectorLength();
    if (d < 1e-4)
        return;
    MyPoint2D v = vec / d;
    tr.Translate(pos.m_x, pos.m_y);
    tr.Rotate(std::atan2(v.m_y, v.m_x));
    tr.Scale(width * marker.scaleX, width * marker.scaleY);
    
    auto plp = std::get_if<MyPathCommandList>(&path.content);
    if (plp == nullptr) {
        path.content = MyPathCommandList{};
        plp = std::get_if<MyPathCommandList>(&path.content);
    }
    plp->clear();
    for (auto m: *mlp) {
        switch (m.type) {
            case MyPathCommand::Type::CurveTo:
                m.cpoint1 = tr.TransformPoint(m.cpoint1);
                m.cpoint2 = tr.TransformPoint(m.cpoint2);
                //  Fallback to next case
            case MyPathCommand::Type::MoveTo:
            case MyPathCommand::Type::LineTo:
                m.point = tr.TransformPoint(m.point);
                break;
            default:
                break;
        }
        plp->push_back(m);
    }
}

void CObject::CalcMarkerPathForDoc(Document *doc, MyGraphicsPath &path,
    const MarkerUse &marker, double width, const MyGraphicsPath &linePath, bool useStartPoint)
{
    //  Calculate the pos and vec from linePath
    auto llp = std::get_if<MyPathCommandList>(&linePath.content);
    if (!llp)
        return;
    MyPoint2D lastPt = MyPoint2D::Invalid;
    MyPoint2D secondLastPt = MyPoint2D::Invalid;
    MyPoint2D lastC1 = MyPoint2D::Invalid;
    MyPoint2D lastC2 = MyPoint2D::Invalid;
    if (useStartPoint) {
        for (int i = 0; i < llp->size(); i++) {
            auto &m = (*llp)[i];
            if (!lastPt.IsValid()) {
                if (m.type == MyPathCommand::Type::MoveTo
                || m.type == MyPathCommand::Type::LineTo
                || m.type == MyPathCommand::Type::CurveTo) {
                    lastPt = m.point;
                }
            } else {
                if (m.type == MyPathCommand::Type::LineTo
                || m.type == MyPathCommand::Type::CurveTo) {
                    secondLastPt = m.point;
                    if (m.type == MyPathCommand::Type::CurveTo) {
                        lastC1 = m.cpoint2;
                        lastC2 = m.cpoint1;
                    }
                    break;
                }
            }
        }
    } else {
        for (int i = llp->size() - 1; i >= 0; i--) {
            auto &m = (*llp)[i];
            if (lastPt.IsValid()) {
                if (m.type == MyPathCommand::Type::MoveTo
                || m.type == MyPathCommand::Type::LineTo
                || m.type == MyPathCommand::Type::CurveTo) {
                    secondLastPt = m.point;
                    break;
                }
            } else {
                if (m.type == MyPathCommand::Type::LineTo
                || m.type == MyPathCommand::Type::CurveTo) {
                    lastPt = m.point;
                    if (m.type == MyPathCommand::Type::CurveTo) {
                        lastC1 = m.cpoint1;
                        lastC2 = m.cpoint2;
                    }
                }
            }
        }
    }
    if (!lastPt.IsValid() || !secondLastPt.IsValid())
        return;  //  Cannot determine the position and/or direction
    MyPoint2D vec;
    double d;
    if (!lastC2.IsValid() || (vec = lastPt - lastC2, (d = vec.GetVectorLength()) < 1e-4)) {
        if (!lastC1.IsValid() || (vec = lastPt - lastC1, (d = vec.GetVectorLength()) < 1e-4)) {
            if (vec = lastPt - secondLastPt, (d = vec.GetVectorLength()) < 1e-4) {
                return;  //  Cannot determine the direction
            }
        }
    }
    CalcMarkerPathForDoc(doc, path, marker, width, lastPt, vec);
}

void CObject::UpdateGradientPointsFromColorDesc(const MyGraphicsPath &path,
    const ColorDesc &fillColor,
    MyPoint2D &point1, MyPoint2D &point2)
{
    if (fillColor.type == ColorDesc::Type::LinearGradient) {
        auto box = path.CalcBox(fillColor.direction);
        double cs = std::cos(fillColor.direction * 2 * PI);
        double sn = std::sin(fillColor.direction * 2 * PI);
        point1.m_x = box.m_x - sn * box.m_height / 2;
        point1.m_y = box.m_y + cs * box.m_height / 2;
        point2.m_x = point1.m_x + cs * box.m_width;
        point2.m_y = point1.m_y + sn * box.m_width;
    } else if (fillColor.type == ColorDesc::Type::RadialGradient) {
        auto box = m_path.CalcBox();
        auto cen = box.GetLeftTop() + wxPoint2DDouble{
            fillColor.centerX * box.m_width,
            fillColor.centerY * box.m_height};
        int index;
        double t;
        point1 = cen;
        //  The return value is the radius, but we discard it.
        //  Instead, we get the coordinate of the farthest point
        (void)path.FindFarthestPoint(cen, &index, &t);
        point2 = path.CalcPointFromIndexAndT(index, t);
    }
}

void CObject::UpdateColorDescFromGradientPoints(const MyGraphicsPath &path,
    ColorDesc &fillColor,
    const MyPoint2D &point1, const MyPoint2D &point2)
{
    if (fillColor.type == ColorDesc::Type::LinearGradient) {
        fillColor.direction = std::atan2(point2.m_y - point1.m_y,
            point2.m_x - point1.m_x) / (2 * PI);
    } else if (fillColor.type == ColorDesc::Type::RadialGradient) {
        auto box = path.CalcBox();
        fillColor.centerX = (point1.m_x - box.m_x) / box.m_width;
        fillColor.centerY = (point1.m_y - box.m_y) / box.m_height;
    }
}

