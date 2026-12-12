#include "CArc.h"
#include "Document.h"
#include "Controller.h"
#include "Canvas.h"

CArc::CArc()
{    
}

CArc::~CArc()
{
}

//  Serialize
json CArc::ToDict(const std::vector<CObjSPtr> &objlist, IndexLists &indexLists)
{
    json dict;
    dict["class"] = "CArc";
    dict["para"] = { m_para.o.ToString(), m_para.v1.ToString(), m_para.v2.ToString() };
    dict["angle"] = m_angle;
    dict["extend"] = m_extend;
    dict["width"] = m_width;
    dict["startMarker"] = m_startMarker.ToDict(indexLists.markers);
    dict["endMarker"] = m_endMarker.ToDict(indexLists.markers);
    if (m_comment != "")
        dict["comment"] = m_comment;
    if (m_color != g_BlackColor)
        dict["color"] = m_color;
    return dict;
}
    
//  Deserialize
int CArc::FromDict(json &dict, const std::vector<CObjSPtr> &objlist,
    const IndexMaps &indexMaps)
{
    int status = 0;
    try {
        status = 1;
        ParaBase para;
        std::string comment;
        uint32_t color = g_BlackColor;
        auto v0 = MyPoint2D::FromString(dict["para"][0]);
        auto v1 = MyPoint2D::FromString(dict["para"][1]);
        auto v2 = MyPoint2D::FromString(dict["para"][2]);
        if (!v0.has_value() || !v1.has_value() || !v2.has_value())
            return 1;
        para.o = v0.value();
        para.v1 = v1.value();
        para.v2 = v2.value();
        status = 2;
        double width = dict["width"];
        status = 3;
        double angle = dict["angle"];
        status = 4;
        double extend = dict["extend"];
        status = 5;
        MarkerUse startMarker = m_startMarker;
        if (dict.contains("startMarker") && startMarker.FromDict(dict["startMarker"],
            indexMaps.markers) != 0)
            return status;
        status = 6;
        MarkerUse endMarker = m_endMarker;
        if (dict.contains("endMarker") && endMarker.FromDict(dict["endMarker"],
            indexMaps.markers) != 0)
            return status;
        status = 7;
        if (dict.contains("comment"))
            comment = dict["comment"];
        status = 8;
        if (dict.contains("color"))
            color = dict["color"];
        m_para = std::move(para);
        m_width = width;
        m_angle = angle;
        m_extend= extend;
        m_startMarker = startMarker;
        m_endMarker = endMarker;
        m_comment = comment;
        m_color = color;
        return 0;
    } catch (const json::exception& e) {
        return status;
    }
}

void CArc::ModifyAnglesForDoc(Document *doc, double angle, double extend)
{
    if (CObjSPtr o; doc && (o = doc->FindObject(this))) {
        //  Get a shared_ptr to ensure "this" to be alive at undo time
        doc->GetUndoManager().RegisterUndo([o, doc, o_angle = m_angle, o_extend = m_extend]()
            { if (o)
                static_cast<CArc *>(o.get())->ModifyAnglesForDoc(doc, o_angle, o_extend); });
    }
    m_angle = angle;
    m_extend = extend;
    UpdateBoundsForDoc(doc);
}


double CArc::GetWidthWithDoc(Document *doc)
{
    if (m_width != 0.0)
        return m_width;
    else if (doc)
        return doc->m_settings.bondWidth;
    else
        return 1.0;
}

bool CArc::IsObjectContainedInPolygon(const std::vector<MyPoint2D>& points,
    wxPolygonFillMode rule)
{
    //  Select some points within the arc and check
    int count = 0;
    for (int i = 0; i <= 4; i++) {
        double t = (m_angle + m_extend * i / 4) * 2 * PI;
        MyPoint2D p = ConvCoord(std::cos(t), std::sin(t));
        if (p.IsContainedInPolygon(points, rule))
            count++;
    }
    return (count >= 2);
}

//  Bounding rectangle
void CArc::UpdateBoundsForDoc(Document *doc)
{
    wxRect2DDouble rect1, rect2;
    double width = GetWidthWithDoc(doc);

    //  Cache the path for this arc
    m_arcPath = MyGraphicsPath{(MyPathCommandList){}};
    int num = std::ceil(std::abs(m_extend * 4));  //  Divide to segments no wider than turn/4
    //int sign = (m_extend < 0 ? -1 : 1);
    //double d = sign * 4.0 * std::tan((m_extend / (4 * num)) * (2 * PI)) / 3.0;
    double d = 4.0 * std::tan((m_extend / (4 * num)) * (2 * PI)) / 3.0;
    double ang = m_angle * 2 * PI;
    MyPoint2D p1{std::cos(ang), std::sin(ang)};
    m_arcPath.MoveToPoint(ConvCoord(p1.m_x, p1.m_y));
    for (int i = 0; i < num; i++) {
        ang = (m_angle + m_extend * (i + 1) / num) * (2 * PI);
        MyPoint2D p2{std::cos(ang), std::sin(ang)};
        MyPoint2D c1{p1.m_x - p1.m_y * d, p1.m_y + p1.m_x * d};
        MyPoint2D c2{p2.m_x + p2.m_y * d, p2.m_y - p2.m_x * d};
        m_arcPath.AddCurveToPoint(ConvCoord(c1.m_x, c1.m_y),
            ConvCoord(c2.m_x, c2.m_y), ConvCoord(p2.m_x, p2.m_y));
        p1 = p2;
    }

    //  Cache the path for markers
    if (m_startMarker.index >= 0) {
        CalcMarkerPathForDoc(doc, m_startMarkerPath, m_startMarker, width,
            m_arcPath, true);
        rect1 = m_startMarkerPath.CalcBox();
    }
    if (m_endMarker.index >= 0) {
        CalcMarkerPathForDoc(doc, m_endMarkerPath, m_endMarker, width,
            m_arcPath, false);
        rect2 = m_endMarkerPath.CalcBox();
    }

    //  boundPara is the minimum sub-parallelogram of m_para that enclose the points
    std::vector<double> x, y;
    double astart = m_angle * 2 * PI;
    double aend = (m_angle + m_extend) * 2 * PI;
    x.push_back(std::cos(astart));
    x.push_back(std::cos(aend));
    y.push_back(std::sin(astart));
    y.push_back(std::sin(aend));
    for (int i = -4; i <= 4; i++) {
        if ((astart - i * 0.5 * PI) * (aend - i * 0.5 * PI) < 0) {
            //  i*0.5*PI is included in [astart, aend]
            switch ((i + 4) % 4) {
                case 0: x.push_back(1.0); break;
                case 1: y.push_back(1.0); break;
                case 2: x.push_back(-1.0); break;
                case 3: y.push_back(-1.0); break;
                default: break;
            }
        }
    }
    auto [xmin_it, xmax_it] = std::minmax_element(x.begin(), x.end());
    auto [ymin_it, ymax_it] = std::minmax_element(y.begin(), y.end());
    m_boundPara.o = ConvCoord(*xmin_it, *ymin_it);
    m_boundPara.v1 = m_para.v1 * (*xmax_it - *xmin_it) * 0.5;
    m_boundPara.v2 = m_para.v2 * (*ymax_it - *ymin_it) * 0.5;
    m_bounds = { m_boundPara.o, m_boundPara.o + m_boundPara.v1,
        m_boundPara.o + m_boundPara.v1 + m_boundPara.v2, m_boundPara.o + m_boundPara.v2 };

    MyRect2D rect = MyRect2D::RectEnclosingPoints(m_bounds);
    double scaleDIP = 1.0;
    if (doc && doc->m_controller && doc->m_controller->m_canvas) {
        scaleDIP = doc->m_controller->m_canvas->m_scaleDIP;
    }
    double w = std::max(width / 2 + 1.5 / scaleDIP, 4.0 / scaleDIP);
    rect.Inset(-w, -w);
    m_mouseBoundRect = rect;
    if (rect1.m_width > 0) {
        rect1.Inset(-w, -w);
        m_mouseBoundRect.Union(rect1);
    }
    if (rect2.m_width > 0) {
        rect2.Inset(-w, -w);
        m_mouseBoundRect.Union(rect2);
    }
    m_mouseBounds = { rect.GetLeftTop(), rect.GetRightTop(), rect.GetRightBottom(), rect.GetLeftBottom() };
}

//  Draw self
void CArc::DrawForDoc(Document *doc, MyGraphicsContext *gc,
    MyRect2D rect, bool printing, bool selected)
{
    wxColour colour;
    colour.SetRGBA(m_color);
    double width = GetWidthWithDoc(doc); 
    gc->PushState();
    gc->SetPen(colour, width);
    gc->SetBrush(*wxTRANSPARENT_BRUSH);
    gc->DrawPath(m_arcPath);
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
void CArc::DrawSelectionMarkForDoc(Document *doc, MyGraphicsContext *gc, MyRect2D rect)
{
    if (!doc || !doc->m_controller || !doc->m_controller->m_canvas)
        return;
    double scaleDIP = doc->m_controller->m_canvas->m_scaleDIP;
    gc->PushState();
    gc->SetPen(*wxRED, GetWidthWithDoc(doc) + 3.0 / scaleDIP);
    gc->SetBrush(*wxTRANSPARENT_BRUSH);
    gc->DrawPath(m_arcPath);
    if (m_startMarker.index >= 0)
        gc->DrawPath(m_startMarkerPath);
    if (m_endMarker.index >= 0)
        gc->DrawPath(m_endMarkerPath);
    gc->PopState();
}

void CArc::DrawMouseMarkForDoc(Document *doc, MyGraphicsContext *gc, MyRect2D rect)
{
    if (!doc || !doc->m_controller || !doc->m_controller->m_canvas)
        return;
    double scaleDIP = doc->m_controller->m_canvas->m_scaleDIP;
    gc->PushState();
    wxColour color = wxColour(0, 255, 255, 128);
    double wid = GetWidthWithDoc(doc) + 6.0 / scaleDIP;
    gc->SetPen(color, wid);
    gc->SetBrush(*wxTRANSPARENT_BRUSH);
    gc->DrawPath(m_arcPath);
    if (m_startMarker.index >= 0)
        gc->DrawPath(m_startMarkerPath);
    if (m_endMarker.index >= 0)
        gc->DrawPath(m_endMarkerPath);
    if (auto tool = doc->m_controller->CurrentToolSet();
        tool && tool->GetType() == ToolSetType::CArc) {
        gc->SetPen(*wxBLACK, 1.0 / scaleDIP);
        gc->SetBrush(*wxWHITE_BRUSH);
        double r = (wid - 1.0 / scaleDIP) / 2;
        for (int i = 0; i < 3; i++) {
            double ang = (m_angle + m_extend * i / 2) * 2 * PI;
            MyPoint2D p = m_para.PointFromInternal({std::cos(ang), std::sin(ang)});
            gc->DrawEllipse(p.m_x - r, p.m_y - r, r * 2, r * 2);
        }
    }
    gc->PopState();
}

//  Hit test
int CArc::HitTestInDoc(MyPoint2D pos, Document *doc)
{
    double scaleDIP = 1.0;
    if (doc && doc->m_controller && doc->m_controller->m_canvas)
        scaleDIP = doc->m_controller->m_canvas->m_scaleDIP;
    double w = GetWidthWithDoc(doc) + 4.0 / scaleDIP;
     //  Hit test at the terminal and center point
    for (int i = 0; i < 3; i++) {
        double angle = (m_angle + m_extend * i / 2) * 2 * PI;
        MyPoint2D pt = m_para.o + m_para.v1 * (std::cos(angle) * 0.5 + 0.5)
            + m_para.v2 * (std::sin(angle) * 0.5 + 0.5);
        if ((pt - pos).GetVectorLength() < w) {
            return i + 2;
        }
    }
    int index;
    double t;
    if (m_arcPath.HitTest(pos, w, &index, &t)) {
        return 1;
    } else return 0;
}

//  Calculate the principle axes of transformed ellipse
//  Output: *ap, *bp, *u1p, *u2p
//  *ap: semi-major axis length, *bp: semi-minor axis length
//  *u1p: major axis unit vector, *u2p: minor axis unit vector
//  If the two input vectors are degenerated, *bp (and possible *ap)
//  become zero. If both are zero, then the *u1p and *u2p contains
//  valid but meaningless unit vectors.
static void ComputeEllipseAxes(MyPoint2D v1, MyPoint2D v2,
    double *ap, double *bp, MyPoint2D *u1p, MyPoint2D *u2p)
{
    // Step 1: Compute elements of the symmetric matrix M = A * A^T
    const double m_val = v1.m_x * v1.m_x + v2.m_x * v2.m_x;
    const double n_val = v1.m_x * v1.m_y + v2.m_x * v2.m_y;
    const double p_val = v1.m_y * v1.m_y + v2.m_y * v2.m_y;

    // Step 2: Compute eigenvalues (lambda1 >= lambda2)
    // Using std::hypot(m_val - p_val, 2.0 * n_val) for numerical stability
    const double trace = m_val + p_val;
    const double diff  = std::hypot(m_val - p_val, 2.0 * n_val);
    
    const double lambda1 = (trace + diff) * 0.5;
    const double lambda2 = (trace - diff) * 0.5;

    // Step 3: Compute lengths of semi-axes (radii)
    const double a = std::sqrt(lambda1);
    const double b = std::sqrt(lambda2);

    // Step 4: Compute orientation angle theta for the major axis
    const double theta = 0.5 * std::atan2(2.0 * n_val, m_val - p_val);

    // Step 5: Compute unit vectors for both axes
    MyPoint2D u1, u2;
    u1.m_x = std::cos(theta);
    u1.m_y = std::sin(theta);
    
    // Minor axis is orthogonal to the major axis (+90 degrees rotation)
    u2.m_x = -u1.m_y; 
    u2.m_y = u1.m_x;

    if (ap) *ap = a;
    if (bp) *bp = b;
    if (u1p) *u1p = std::move(u1);
    if (u2p) *u2p = std::move(u2);
}

//  Transform position
PosInfo CArc::TransformPositionInDoc(Document *doc, const wxAffineMatrix2D &tr)
{
    ParaBase newPara;
    double a, b;
    MyPoint2D u1, u2;
    newPara.o = tr.TransformPoint(m_para.o);
    newPara.v1 = tr.TransformDistance(m_para.v1);
    newPara.v2 = tr.TransformDistance(m_para.v2);
    PosInfo opos = CArcPosInfo{m_para, m_angle, m_extend};
    if (std::abs(newPara.v1.GetDotProduct(newPara.v2)) < 1e-10) {
        //  The principle axes are orthogonal; we can use them
        //  and keep m_angle and m_extend untouched
        m_para = newPara;
    } else {
        //  Calculate the principle axes
        //  Note: ComputeEllipseAxes calculates the principle axes of
        //  an origin-centered ellipse, so that a and b give "radii",
        //  as commented in the source. However, we give the side vectors
        //  of enclosing parallelogram, so the returned a and b will
        //  be "diameters" along major and minor axes.
        MyPoint2D cen = newPara.GetCenter();
        ComputeEllipseAxes(newPara.v1, newPara.v2, &a, &b, &u1, &u2);
        //  Handle degenerated case
        b = std::max(b, 0.1);
        a = std::max(a, b);
        //  Calculate the corners of the enclosing rectangle,
        //  and find the closest point to newPara.o
        wxPoint2DDouble cnr[4] = {
            cen - u1 * (0.5 * a) - u2 * (0.5 * b),
            cen + u1 * (0.5 * a) - u2 * (0.5 * b),
            cen + u1 * (0.5 * a) + u2 * (0.5 * b),
            cen - u1 * (0.5 * a) + u2 * (0.5 * b) };
        double d = (cnr[0] - newPara.o).GetVectorLength();
        int idx = 0;
        int sx = 1, sy = 1;
        for (int i = 1; i < 4; i++) {
            double di = (cnr[i] - newPara.o).GetVectorLength();
            if (di < d) {
                idx = i;
                d = di;
            }
        }
        if (idx == 1)
            sx = -1;
        else if (idx == 2)
            sx = sy = -1;
        else
            sy = -1;
        u1 = u1 * sx;
        u2 = u2 * sy;
        //  Avoid flipping the coordinate
        if (newPara.v1.GetCrossProduct(newPara.v2) * u1.GetCrossProduct(u2) < 0) {
            std::swap(u1, u2);
            std::swap(a, b);
        }
        //  Calc angle and extend
        double ang[2] = { m_angle * (2 * PI), (m_angle + m_extend) * (2 * PI) };
        for (int i = 0; i < 2; i++) {
            //  The coordinate of the terminal point; it is scaled by 2 and
            //  in relative to center of newPara, but all we need is the
            //  angle, so we omit this transformation
            const double c = std::cos(ang[i]);
            const double s = std::sin(ang[i]);
            const double px = newPara.v1.m_x * c + newPara.v2.m_x * s;
            const double py = newPara.v1.m_y * c + newPara.v2.m_y * s;
            //  The point in principle axes coordinate system
            const double p_dot_u1 = px * u1.m_x + py * u1.m_y; // = a * cos(newAngle)
            const double p_dot_u2 = px * u2.m_x + py * u2.m_y; // = b * sin(newAngle)
            //  Get the angle from the coordinates
            const double cos_new = p_dot_u1 / a;
            const double sin_new = p_dot_u2 / b;
            ang[i] = std::atan2(sin_new, cos_new) / (2 * PI);
        }
        ang[1] -= ang[0];
        //  Keep the sign of the extend
        if (ang[1] > 0 && m_extend < 0)
            ang[1] -= 1.0;
        else if (ang[1] < 0 && m_extend > 0)
            ang[1] += 1.0;
        m_para.v1 = u1 * a;
        m_para.v2 = u2 * b;
        m_para.o = cen - (m_para.v1 + m_para.v2) * 0.5;
        m_angle = ang[0];
        m_extend = ang[1];
    }
    UpdateBoundsForDoc(doc);
    return opos;
}

//  Restore position
PosInfo CArc::RestorePositionInDoc(Document *doc, const PosInfo &pos)
{
    PosInfo opos = m_para;
    if (auto p = std::get_if<CArcPosInfo>(&pos)) {
        m_para = p->para;
        m_angle = p->angle;
        m_extend = p->extend;
        UpdateBoundsForDoc(doc);
    }
    return opos;
}

std::vector<ObjectInfo> CArc::GetObjectInfoInDoc(Document *doc) const
{
    std::vector<ObjectInfo> infoList;
    if (!doc)
        return infoList;
    infoList.push_back(ObjectInfo{
        ObjectInfo::Type::Id, IndexAsInt(doc->IndexOfObject(this)), false});
    //  Calculate the start point
    double ang = m_angle * 2 * PI;
    MyPoint2D pos = ConvCoord(std::cos(ang), std::sin(ang));
    infoList.push_back(ObjectInfo{
        ObjectInfo::Type::PositionX, pos.m_x});
    infoList.push_back(ObjectInfo{
        ObjectInfo::Type::PositionY, pos.m_y});
    double width, height, rot;
    m_para.CalcMetrics(&width, &height, &rot, nullptr);
    infoList.push_back(ObjectInfo{
        ObjectInfo::Type::LineWidth, m_width});
    infoList.push_back(ObjectInfo{
        ObjectInfo::Type::Width, width});
    infoList.push_back(ObjectInfo{
        ObjectInfo::Type::Height, height});
    infoList.push_back(ObjectInfo{
        ObjectInfo::Type::Rotation, rot});
    infoList.push_back(ObjectInfo{
        ObjectInfo::Type::StartAngle, m_angle});
    infoList.push_back(ObjectInfo{
        ObjectInfo::Type::CenterAngle, m_extend});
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

ObjectInfo CArc::ApplyObjectInfoInDoc(Document *doc, const ObjectInfo &info)
{
    ObjectInfo undoInfo;
    if (!doc && !doc->m_controller)
        return undoInfo;
    double ang = m_angle * 2 * PI;
    MyPoint2D pos = ConvCoord(std::cos(ang), std::sin(ang));
    MyPoint2D p = pos;
    if (ApplyPositionInfo(info, undoInfo, &p)) { 
        MyPoint2D dp = p - pos;
        m_para.o += dp;
    } else if (info.type == ObjectInfo::Type::LineWidth ||
        info.type == ObjectInfo::Type::Width || info.type == ObjectInfo::Type::Height ||
        info.type == ObjectInfo::Type::Rotation || info.type == ObjectInfo::Type::StartAngle || 
        info.type == ObjectInfo::Type::CenterAngle) {
        if (auto p = std::get_if<double>(&info.value)) {
            double width, height, rot;
            m_para.CalcMetrics(&width, &height, &rot, nullptr);
            doc->m_controller->SetNeedsDisplay(m_mouseBoundRect);
            if (info.type == ObjectInfo::Type::LineWidth) {
                if (*p < 0)
                    return undoInfo;
                undoInfo.type = info.type;
                undoInfo.value = m_width;
                m_width = *p;
            } else if (info.type == ObjectInfo::Type::Width) {
                if (*p < 1.0)
                    return undoInfo;
                m_para.FromMetrics(*p, height, rot, 0.0);
                undoInfo.type = info.type;
                undoInfo.value = width;
            } else if (info.type == ObjectInfo::Type::Height) {
                if (*p < 1.0)
                    return undoInfo;
                m_para.FromMetrics(width, *p, rot, 0.0);
                undoInfo.type = info.type;
                undoInfo.value = height;
            } else if (info.type == ObjectInfo::Type::Rotation) {
                double newRot = *p - std::floor(*p);
                if (newRot >= 0.5)
                    newRot -= 1.0;
                m_para.FromMetrics(width, height, newRot, 0.0);
                undoInfo.type = info.type;
                undoInfo.value = rot;
            } else if (info.type == ObjectInfo::Type::StartAngle) {
                auto a = *p - std::floor(*p);
                if (a >= 0.5)
                    a -= 1.0;
                undoInfo.type = info.type;
                undoInfo.value = m_angle;
                m_angle = a;
            } else if (info.type == ObjectInfo::Type::CenterAngle) {
                if (*p < -1.0 || *p > 1.0)
                    return undoInfo;
                undoInfo.type = info.type;
                undoInfo.value = m_extend;
                m_extend = *p;
            }
        }
    } else {
        bool res = ApplyDoubleInfo(info, undoInfo,
                &m_width, ObjectInfo::Type::LineWidth) ||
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
                &m_endMarker.scaleY, ObjectInfo::Type::EndMarkerSY) ||
            ApplyUInt32Info(info, undoInfo,
                &m_color, ObjectInfo::Type::StrokeColor) ||
            ApplyCommentInfo(info, undoInfo);
    }
    if (undoInfo.type != ObjectInfo::Type::None && undoInfo.type != ObjectInfo::Type::Comment) {
        doc->m_controller->SetNeedsDisplay(m_mouseBoundRect);
        UpdateBoundsForDoc(doc);
        doc->m_controller->SetNeedsDisplay(m_mouseBoundRect);
    }
    return undoInfo;
}

std::string CArc::DumpForDoc(Document *doc)
{
    size_t idx = doc->IndexOfObject(this);
    std::string idx_str;
    if (idx == SIZE_MAX)
        idx_str = "*";
    else idx_str = string_format("%zu", idx);
    return string_format("CArc(%s) {%g,%g},{%g,%g},{%g,%g} %g:%g",
        idx_str.c_str(), m_para.o.m_x, m_para.o.m_y, m_para.v1.m_x, m_para.v1.m_y,
        m_para.v2.m_x, m_para.v2.m_y, m_angle, m_extend);
}
