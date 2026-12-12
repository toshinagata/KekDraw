#include "Bond.h"
#include "Atom.h"
#include "Document.h"
#include "Controller.h"
#include "Canvas.h"

#include <cfloat>

Bond::Bond()
{
}

Bond::Bond(CObjPtr atom1, CObjPtr atom2)
    :m_atom1(atom1), m_atom2(atom2)
{
}

json Bond::ToDict(const std::vector<CObjSPtr> &objlist, IndexLists &indexLists)
{
    json json;
    auto it1 = std::find(objlist.begin(), objlist.end(), m_atom1.lock());
    auto it2 = std::find(objlist.begin(), objlist.end(), m_atom2.lock());
    if (it1 != objlist.end() && it2 != objlist.end()) {
        json["class"] = "Bond";
        json["atom1"] = it1 - objlist.begin();
        json["atom2"] = it2 - objlist.begin();
        json["style"] = m_attr.m_style;
        if (m_color != g_BlackColor)
            json["color"] = m_color;
        json["multi"] = m_attr.m_multi;
        json["align"] = m_attr.m_align;
        if (m_attr.m_width != 0.0)
            json["width"] = m_attr.m_width;
        if (m_attr.m_spacing != 0.0)
            json["spacing"] = m_attr.m_spacing;
        if (m_attr.m_wedgeWidth != 0.0)
            json["wedgeWidth"] = m_attr.m_wedgeWidth;
        if (m_attr.m_hashSpacing != 0.0)
            json["hashSpacing"] = m_attr.m_hashSpacing;
        if (m_comment != "")
            json["comment"] = m_comment;
    }
    return json;
}

int Bond::FromDict(json &dict, const std::vector<CObjSPtr> &objlist,
    const IndexMaps &indexMaps)
{
    int status = 0;
    int natom1, natom2;
    BondAttr attr;
    std::string comment;
    uint32_t color = g_BlackColor;
    try {
        status = 1;
        natom1 = dict["atom1"];
        status = 2;
        natom2 = dict["atom2"];
        if (natom1 < 0 || natom1 >= objlist.size()
            || natom2 < 0 || natom2 >= objlist.size())
            return 3;
        status = 4;
        if (dict.contains("style")) {
            attr.m_style = (BondStyle)dict["style"];
        }
        status = 5;
        if (dict.contains("multi")) {
            attr.m_multi = dict["multi"];
            if (attr.m_multi <= 0 || attr.m_multi >= 5)
                return 5;
        }
        status = 6;
        if (dict.contains("align")) {
            attr.m_align = dict["align"];
            if (attr.m_align != BondAttr::Right && attr.m_align != BondAttr::Center
                && attr.m_align != BondAttr::Left) {
                return 6;
            }
        }
        status = 7;
        if (dict.contains("width")) {
            attr.m_width = dict["width"];
            if (attr.m_width < 0.0)
                return 7;
        }
        status = 8;
        if (dict.contains("spacing"))
            attr.m_spacing = dict["spacing"];
        status = 9;
        if (dict.contains("wedgeWidth"))
            attr.m_wedgeWidth = dict.at("wedgeWidth").get<double>();
        status = 10;
        if (dict.contains("hashSpacing"))
            attr.m_hashSpacing = dict.at("hashSpacing").get<double>();
        status = 11;
        if (dict.contains("comment"))
            comment = dict["comment"];
        status = 12;
        if (dict.contains("color"))
            color = dict["color"];
        m_atom1 = (CObjPtr)(objlist[natom1]);
        m_atom2 = (CObjPtr)(objlist[natom2]);
        m_attr = attr;
        m_comment = comment;
        m_color = color;
        return 0;
    } catch (const json::exception& e) {
        return status;
    }    
    return 0;
}

double Bond::GetWidth(Document *doc) const
{
    if (m_attr.m_width != 0.0)
        return m_attr.m_width;
    else if (doc)
        return doc->m_settings.bondWidth;
    else return 1.0;
}

double Bond::GetSpacing(Document *doc) const
{
    if (m_attr.m_spacing != 0.0)
        return m_attr.m_spacing;
    else if (doc)
        return doc->m_settings.bondSpacing;
    else return -0.18;
}

double Bond::GetMarginWidth(Document *doc) const
{
    double wid = GetWidth(doc) / 2 + 1.5;
    if (doc && wid < doc->m_settings.marginWidth)
        wid = doc->m_settings.marginWidth;
    return wid;
}

double Bond::GetWedgeWidth(Document *doc) const
{
    if (m_attr.m_wedgeWidth != 0.0)
        return m_attr.m_wedgeWidth;
    else if (doc)
        return doc->m_settings.wedgeWidth;
    else return 1.0;
}

double Bond::GetHashSpacing(Document *doc) const
{
    if (m_attr.m_hashSpacing != 0.0)
        return m_attr.m_hashSpacing;
    else if (doc)
        return doc->m_settings.hashSpacing;
    else return 1.0;
}

double Bond::GetBoldWidth(Document *doc) const
{
    if (m_attr.m_boldWidth != 0.0)
        return m_attr.m_boldWidth;
    else if (doc)
        return doc->m_settings.boldWidth;
    else return 2.0;
}

//  Calculate the terminal points of the line fragments representing this bond
void Bond::CalcTerminalPoints(Document *doc)
{
    double wid = GetWidth(doc);
    auto a1 = lockAsAtom(m_atom1);
    auto a2 = lockAsAtom(m_atom2);
    if (!a1 || !a2) {
        m_pointPairs.clear();
        return;
    }
    auto p1 = a1->m_pos;
    auto p2 = a2->m_pos;
    auto vec = p2 - p1;
    double len = vec.GetVectorLength();
    if (len < wid / 4.0) {
        //  Practically no bond
        m_v1 = MyPoint2D(1.0, 0.0);
        m_v2 = MyPoint2D(0.0, 1.0);
        m_pointPairs.clear();
        m_pointPairs.push_back({ p1, p2 });
        return;
    }
    auto b1 = vec / len;                   //  Unit vector
    auto b2 = MyPoint2D(-b1.m_y, b1.m_x);  //  Orthogonal vector (to the right)
    m_v1 = b1;
    m_v2 = b2;
    double sp = GetSpacing(doc);
    if (sp < 0.0) {
        sp = -sp * len;          //  Relative spacing
    }
    if (m_attr.m_style == BondStyle::Wedged || m_attr.m_style == BondStyle::Hashed) {
        //  Wedged or hashed bond
        double wedgeWidth = GetWedgeWidth(doc);
        double hashSpacing = GetHashSpacing(doc);
        auto p21 = p2 + b2 * wedgeWidth * 0.5;
        auto p22 = p2 - b2 * wedgeWidth * 0.5;
        m_pointPairs.clear();
        m_pointPairs.push_back({ p1, p21 });
        m_pointPairs.push_back({ p1, p22 });
        return;
    } else if (m_attr.m_multi == 1) {
        m_pointPairs.clear();
        m_pointPairs.push_back({ p1, p2 });
        return;
    } else if (m_attr.m_multi >= 3) {
        double w = sp * (m_attr.m_multi - 1) / 2;
        p1 = p1 - w * b2;
        p2 = p2 - w * b2;
        std::vector<PointPair> retval;
        double dw = 0.0;
        if (m_attr.m_style == BondStyle::Bold) {
            //  The 'second' line will be drawn in bold
            //  so that the first line will be shifted by -dw, and
            //  the third and fourth lines will be shift by +dw
            dw = GetBoldWidth(doc) / 2;
        }
        for (int i = 0; i < m_attr.m_multi; i++) {
            double dwi = (i == 0 ? -dw : (i >= 2 ? dw : 0.0));
            auto dp = (sp * i + dwi) * b2;
            retval.push_back({p1 + dp, p2 + dp});
        }
        m_pointPairs = std::move(retval);
        return;
    } else if (m_attr.m_align == BondAttr::Align::Right || m_attr.m_align == BondAttr::Align::Left) {
        //  Double bond, right align or left align
        //  pi bond is drawn to the right(0) or left(2)
        if (m_attr.m_align == BondAttr::Align::Left) {
            b2 = (-1) * b2;  //  Orthoganl vector to the left
        }
        double margin = sp;
        if (m_attr.m_style == BondStyle::Bold) {
            margin += GetBoldWidth(doc) / 2;
        }
        MyPoint2D p3;
        MyPoint2D p4;
        for (int i = 0; i < 2; i++) {
            //  Look for the bond that is closest to the pi bond
            CObjPtr a;
            MyPoint2D v(-DBL_MAX, 0.0);
            for (auto aa: a1->m_bonded) {
                auto aaa = lockAsAtom(aa);
                if (!aaa || aaa == a2)
                    continue;
                double dx = aaa->m_pos.m_x - p1.m_x;
                double dy = aaa->m_pos.m_y - p1.m_y;
                double len2 = std::hypot(dx, dy);
                if (len2 < 0.1)
                    continue;
                MyPoint2D v1 = MyPoint2D((dx * b1.m_x + dy * b1.m_y) / len2,
                    (dx * b2.m_x + dy * b2.m_y) / len2);
                if (v1.m_y <= 0.0)
                    continue;
                if (v.m_x < v1.m_x) {
                    v = v1;
                    a = aa;
                }
            }
            p4 = p1 + b2 * sp;
            if (v.m_x > -DBL_MAX && v.m_y > 0.0) {
                double x0 = (sp * v.m_x + margin) / v.m_y;
                if (x0 < len / 2) {
                    //  The bond should be truncated
                    p4 = MyPoint2D(p4.m_x + b1.m_x * x0, p4.m_y + b1.m_y * x0);
                }
            }
            //  Exchange a1/a2 and p1/p2
            b1 = b1 * (-1.0);
            std::swap(a1, a2);
            std::swap(p1, p2);
            if (i == 0)
                p3 = p4;
        }
        if (m_attr.m_align == BondAttr::Align::Right) {
            m_pointPairs.clear();
            m_pointPairs.push_back({ p1, p2 });
            m_pointPairs.push_back({ p3, p4 });
            return;
        } else {
            m_pointPairs.clear();
            m_pointPairs.push_back({ p3, p4 });
            m_pointPairs.push_back({ p1, p2 });
            return;
        }
    } else {
        //  Double bond, center align
        //  We do not draw Bold bond in this case
        std::vector<PointPair> t;
        MyPoint2D p3;
        MyPoint2D p4;
        for (int j = 0; j < 2; j++) {
            // 0: right, 1: left
            for (int i = 0; i < 2; i++) {
                //  Look for the closest bond
                CObjPtr a;
                MyPoint2D v(-DBL_MAX, 0.0);
                for (auto aa: a1->m_bonded) {
                    auto aaa = lockAsAtom(aa);
                    if (!aaa || aaa == a2)
                        continue;
                    double dx = aaa->m_pos.m_x - p1.m_x;
                    double dy = aaa->m_pos.m_y - p1.m_y;
                    MyPoint2D v1 = MyPoint2D(dx * b1.m_x + dy * b1.m_y, dx * b2.m_x + dy * b2.m_y);
                    if (v1.m_y <= 0.0)
                        continue;
                    if (v.m_x < v1.m_x) {
                        v = v1;
                        a = aa;
                    }
                }
                p4 = MyPoint2D(p1.m_x + b2.m_x * sp / 2, p1.m_y + b2.m_y * sp / 2);
                double x0;
                if (v.m_x > -DBL_MAX && v.m_y > 0.0) {
                    x0 = sp * v.m_x / (4 * v.m_y);
                    if (x0 > -2 * sp && x0 < len / 2.0) {
                        p4 = MyPoint2D(p4.m_x + b1.m_x * x0, p4.m_y + b1.m_y * x0);
                    }
                }
                //  Exchange a1 and a2
                b1 = b1 * (-1.0);
                std::swap(a1, a2);
                std::swap(p1, p2);
                if (i == 0)
                    p3 = p4;
            }
            if (j == 0) {
                t.push_back({p3, p4});
                b2 = b2 * (-1.0);   //  Change right to left
            } else {
                t.push_back({p3, p4});
                break;
            }
        }
        m_pointPairs = std::move(t);
        return;
    }
}

//  Calculate the enclosing polygon for the given width.
//  Assumes the terminal points are already cached in self.points.
std::vector<MyPoint2D> Bond::EnclosingPolygon(Document *doc, double width)
{
    auto a1 = lockAsAtom(m_atom1);
    auto a2 = lockAsAtom(m_atom2);
    if (!a1 || !a2)
        return {};
    auto p1 = a1->m_pos;
    auto p2 = a2->m_pos;
    auto vecs = m_v1 * width;
    auto vecr = m_v2 * width;
    std::vector<MyPoint2D> poly;
    poly.push_back(m_pointPairs[0].first - vecr);
    for (int i = 0; i < m_pointPairs.size(); i++) {
        poly.push_back(m_pointPairs[i].first - vecs);
    }
    poly.push_back(m_pointPairs.back().first + vecr);
    poly.push_back(m_pointPairs.back().second + vecr);
    for (int i = m_pointPairs.size() - 1; i >= 0; i--) {
        poly.push_back(m_pointPairs[i].second + vecs);
    }
    poly.push_back(m_pointPairs[0].second - vecr);
    return poly;
}

//  Calculate the boundary region, assuming this object is in the document
void Bond::UpdateBoundsForDoc(Document *doc)
{
    if (!doc || !doc->m_controller || !doc->m_controller->m_canvas)
        return;
    //  Cache the terminal points and v1/v2
    CalcTerminalPoints(doc);
    double wid = std::max(GetMarginWidth(doc), GetBoldWidth(doc) / 2 + 1);
    m_bounds = EnclosingPolygon(doc, wid);
    MyRect2D r = MyRect2D::RectEnclosingPoints(m_bounds);
    m_boundPara = { r.GetLeftTop(), MyPoint2D(r.m_width, 0.0), MyPoint2D(0.0, r.m_height) };
    double scaleDIP = doc->m_controller->m_canvas->m_scaleDIP;
    if (wid < 5.0 / scaleDIP)
        wid = 5.0 / scaleDIP;
    m_mouseBounds = EnclosingPolygon(doc, wid);
    m_mouseBoundRect = MyRect2D::RectEnclosingPoints(m_mouseBounds);
}

//  Draw self
void Bond::DrawForDoc(Document *doc, MyGraphicsContext *gc, MyRect2D rect, bool printing, bool selected)
{
    if (!doc)
        return;
    auto self = doc->FindObject(this);
    auto a1 = lockAsAtom(m_atom1);
    auto a2 = lockAsAtom(m_atom2);
    if (!self || !a1 || !a2)
        return;
    //  Atoms and Bonds that are in front of this bond
    std::vector<std::shared_ptr<Atom>> alist;
    std::vector<std::shared_ptr<Bond>> blist;
    //  Pi-Bonds that share one of the terminal atoms of this bond
    std::vector<std::shared_ptr<Bond>> plist1;
    std::vector<std::shared_ptr<Bond>> plist2;
    wxColour colour;
    colour.SetRGBA(m_color);
    //  Clip by terminal atoms, and align the terminals with the shortest line segment
    std::vector<MyPoint2D::Segment> segments = {{0, 1}};
    //  tbounds = []  // not used?
    //  Find the shortest line segment for each bond lines
    //  after clipping by the atom labels
    if (a1->m_label.length() > 0) {
        for (auto t: m_pointPairs) {
            segments = MyPoint2D::ClipLine(t.first, t.second, segments, { &a1->m_bounds });
        }
        if (segments.size() == 0)
            return;  //  No line segments are left to draw
        //  Use the last segment (i.e. including the end point)
        segments.erase(segments.begin(), segments.end() - 1);
    }
    if (a2->m_label.length() > 0) {
        for (auto t: m_pointPairs) {
            segments = MyPoint2D::ClipLine(t.first, t.second, segments, { &a2->m_bounds });
        }
        if (segments.size() == 0)
            return;
        //  Use the first segment (i.e. including the first point)
        segments.erase(segments.begin() + 1, segments.end());
    }
    auto segment0 = segments[0];
    const auto &objects = doc->m_objects;
    auto n = findIndex(objects, self);
    if (n != SIZE_MAX) {
        //  Find atoms and bonds that are in front of this bond
        for (size_t i = n + 1; i < objects.size(); i++) {
            auto ob = objects[i];
            auto type = ob->GetType();
            if (type == ObjectType::Atom
                && static_cast<Atom *>(ob.get())->m_label.length() > 0) {
                alist.push_back(std::static_pointer_cast<Atom>(ob));
            } else if (type == ObjectType::Bond) {
                Bond *bp = static_cast<Bond *>(ob.get());
                auto ba1 = lockAsAtom(bp->m_atom1);
                auto ba2 = lockAsAtom(bp->m_atom2);
                if (ba1 != a1 && ba1 != a2 && ba2 != a1 && ba2 != a2) {
                    blist.push_back(std::static_pointer_cast<Bond>(ob));
                }
                if (findIndex(alist, ba1) == SIZE_MAX && ba1->m_label.length() > 0) {
                    alist.push_back(ba1);
                }
                if (findIndex(alist, ba2) == SIZE_MAX && ba2->m_label.length() > 0) {
                    alist.push_back(ba2);
                }
            }
        }
    }
    //  Find pi-bonds that share one terminal atom
    for (auto ob: objects) {
        if (ob->GetType() == ObjectType::Bond) {
            Bond *bp = static_cast<Bond *>(ob.get());
            if (bp->m_attr.m_multi > 1) {
                if (compareWeakPtr(bp->m_atom1, m_atom1)
                    || compareWeakPtr(bp->m_atom2, m_atom1))
                    plist1.push_back(std::static_pointer_cast<Bond>(ob));
                else if (compareWeakPtr(bp->m_atom1, m_atom2)
                    || compareWeakPtr(bp->m_atom2, m_atom2))
                    plist2.push_back(std::static_pointer_cast<Bond>(ob));
            }
        }
    }
    //  Construct the bounds list
    std::vector<std::vector<MyPoint2D>*> a_boundsList;
    std::vector<std::vector<MyPoint2D>*> b_boundsList;
    if (blist.size() > 0) {
        b_boundsList.reserve(blist.size());
        for (auto bo: blist) {
            b_boundsList.push_back(&bo->m_bounds);
        }
    }
    if (alist.size() > 0) {
        a_boundsList.reserve(alist.size());
        for (auto ao: alist) {
            a_boundsList.push_back(&ao->m_bounds);
        }
    }

    //  Draw the bond lines, with clipping by alist, blist, plist1, plist2
    gc->PushState();
    if (m_attr.m_style == BondStyle::Wedged) {
        //  The wedged bond will not be clipped by other objects
        //  It is certainly possible to implement clipping, but it is quite
        //  complicated. After all, the wedged bond _should_ be drawn in front
        //  of other chemical objects!
        double s0 = segment0.first;
        double s1 = segment0.second;
        //  We should have two pairs in m_pointPairs
        auto &p01 = m_pointPairs[0].first;
        auto &p02 = m_pointPairs[0].second;
        auto &p11 = m_pointPairs[1].first;
        auto &p12 = m_pointPairs[1].second;
        wxPoint2DDouble points[4];
        points[0] = p01 + (p02 - p01) * s0;
        points[1] = p01 + (p02 - p01) * s1;
        points[2] = p11 + (p12 - p11) * s1;
        points[3] = p11 + (p12 - p11) * s0;
        gc->SetPen(*wxTRANSPARENT_PEN);
        gc->SetBrush(*wxTheBrushList->FindOrCreateBrush(colour, wxBRUSHSTYLE_SOLID));
        gc->DrawLines(4, points, wxWINDING_RULE);
        gc->PopState();
        return;
    } else if (m_attr.m_style == BondStyle::Hashed) {
        double s0 = segment0.first;
        double s1 = segment0.second;
        //  We should have two pairs in m_pointPairs
        auto &p01 = m_pointPairs[0].first;
        auto &p02 = m_pointPairs[0].second;
        auto &p11 = m_pointPairs[1].first;
        auto &p12 = m_pointPairs[1].second;
        double hashSpacing = GetHashSpacing(doc);
        double fullLength = (a2->m_pos - a1->m_pos).GetVectorLength();
        double spacing = hashSpacing / fullLength; // hash spacing in s0/s1 unit
        gc->SetPen(colour, GetWidth(doc));
        while (s0 < s1) {
            auto p1 = p01 + (p02 - p01) * s0;
            auto p2 = p11 + (p12 - p11) * s0;
            segments = {{ 0, 1 }};
            if (b_boundsList.size() > 0) {
                segments = MyPoint2D::ClipLine(p1, p2, segments, b_boundsList);
            }
            if (a_boundsList.size() > 0) {
                segments = MyPoint2D::ClipLine(p1, p2, segments, a_boundsList);
            }
            if (segments.size() > 0) {
                for (auto seg: segments) {
                    MyPoint2D pos1 = p1 + (p2 - p1) * seg.first;
                    MyPoint2D pos2 = p1 + (p2 - p1) * seg.second;
                    gc->StrokeLine(pos1.m_x, pos1.m_y, pos2.m_x, pos2.m_y);
                }
            }
            s0 += spacing;
        }
        gc->PopState();
        return;
    }
    double wid = GetWidth(doc);
    double boldWid = GetBoldWidth(doc);
    int boldIndex = -1;
    int brokenIndex = -1;
    if (m_attr.m_style == BondStyle::Bold) {
        if (m_attr.m_multi == 1) {
            boldIndex = 0;
        } else if (m_attr.m_multi == 2) {
            if (m_attr.m_align == BondAttr::Align::Right) {
                boldIndex = 0;
            } else if (m_attr.m_align == BondAttr::Align::Left) {
                boldIndex = 1;
            }
        } else {
            boldIndex = 1;
        }
    } else if (m_attr.m_style == BondStyle::Broken) {
        if (m_attr.m_multi == 2) {
            if (m_attr.m_align == BondAttr::Align::Right) {
                brokenIndex = 0;
            } else if (m_attr.m_align == BondAttr::Align::Left) {
                brokenIndex = 1;
            }
        } else {
            brokenIndex = 1;
        }
    }

    for (int idx = 0; idx < m_pointPairs.size(); idx++) {
        auto &p = m_pointPairs[idx];
        auto &p1 = p.first;
        auto &p2 = p.second;
        auto dp21 = p2 - p1;
        double dp21len = dp21.GetVectorLength();
        if (dp21len < wid / 4)
            continue;
        double s0 = segment0.first;
        double s1 = segment0.second;
        /*if (idx == boldIndex) {
            //  The bold bond is not clipped by other objects
            double s0 = segment0.first;
            double s1 = segment0.second;
            auto vec = a2->m_pos - a1->m_pos;
            double len = vec.GetVectorLength();
            if (len < wid / 4)
                continue;  //  Do not draw anything
            auto b1 = vec / len;                   //  Unit vector
            auto b2 = MyPoint2D(-b1.m_y, b1.m_x);  //  Orthogonal vector (to the right)
            //  The point pair denotes the center line of this bold bond
            auto &p01 = p.first;
            auto &p02 = p.second;
            wxPoint2DDouble points[4];
            double boldWidth = GetBoldWidth(doc);
            b2 = b2 * boldWidth;
            points[0] = p01 + (p02 - p01) * s0 - b2 * 0.5;
            points[1] = p01 + (p02 - p01) * s1 - b2 * 0.5;
            points[2] = points[1] + b2;
            points[3] = points[0] + b2;
            gc->SetPen(*wxTRANSPARENT_PEN);
            gc->SetBrush(*wxTheBrushList->FindOrCreateBrush(colour, wxBRUSHSTYLE_SOLID));
            gc->DrawLines(4, points, wxWINDING_RULE);
            gc->SetBrush(wxNullBrush);
            continue;
        }*/
        for (auto b: plist1) {
            for (auto pts1: b->m_pointPairs) {
                auto st = MyPoint2D::CalcCrossingPoint(p1, p2, pts1.first, pts1.second);
                if (st.has_value()) {
                    auto [s, t] = st.value();
                    if (s > s0 && s < s1 && t >= 0.0 && t <= 1.0)
                        s0 = s;
                }
            }
        }
        for (auto b: plist2) {
            for (auto pts2: b->m_pointPairs) {
                auto st = MyPoint2D::CalcCrossingPoint(p1, p2, pts2.first, pts2.second);
                if (st.has_value()) {
                    auto [s, t] = st.value();
                    if (s > s0 && s < s1 && t >= 0.0 && t <= 1.0)
                        s1 = s;
                }
            }
        }
        segments = {{ s0, s1 }};
        if (b_boundsList.size() > 0) {
            segments = MyPoint2D::ClipLine(p1, p2, segments, b_boundsList);
        }
        if (a_boundsList.size() > 0) {
            segments = MyPoint2D::ClipLine(p1, p2, segments, a_boundsList);
        }
        bool isBold = false;
        if (m_attr.m_style == BondStyle::Broken && idx != brokenIndex) {
            static const wxDash dashes[] = { 3, 2, 3, 2 };
            gc->SetPen(colour, wid, 4, dashes);
        } else if (m_attr.m_style == BondStyle::Bold && idx == boldIndex) {
            gc->SetPen(colour, boldWid);
            isBold = true;
        } else {
            gc->SetPen(colour, wid);
        }
        if (segments.size() > 0) {
            for (auto seg: segments) {
                auto seg1 = seg.first;
                auto seg2 = seg.second;
                if (isBold) {
                    //  If segment is truncated, then truncate further by
                    //  half of the bold width
                    if (seg1 > 0.0) {
                        seg1 += boldWid / (2 * dp21len);
                    }
                    if (seg2 < 1.0) {
                        seg2 -= boldWid / (2 * dp21len);
                    }
                }
                if ((seg2 - seg1) * dp21len < wid / 4)
                    continue;  // too short line
                MyPoint2D pos1 = p1 + dp21 * seg1;
                MyPoint2D pos2 = p1 + dp21 * seg2;
                gc->StrokeLine(pos1.m_x, pos1.m_y, pos2.m_x, pos2.m_y);
            }
        }
    }
    gc->PopState();
}

void Bond::DrawSelectionMarkForDoc(Document *doc, MyGraphicsContext *gc, MyRect2D rect)
{
    gc->PushState();
    gc->SetPen(*wxRED, GetWidth(doc) + 2.0);
    for (auto p: m_pointPairs) {
        gc->StrokeLine(p.first.m_x, p.first.m_y, p.second.m_x, p.second.m_y);
    }
    gc->PopState();
}

//  Hit test for this bond
int Bond::HitTestInDoc(MyPoint2D pos, Document *doc)
{
    if (pos.IsContainedInPolygon(m_mouseBounds, wxWINDING_RULE)) {
        //  If the terminal atom will hit, then ignore this hit
        auto a1 = m_atom1.lock();
        if (a1 && a1->HitTestInDoc(pos, doc))
            return 0;
        auto a2 = m_atom2.lock();
        if (a2 && a2->HitTestInDoc(pos, doc))
            return 0;
        return 1;
    } else return 0;
}

PosInfo Bond::TransformPositionInDoc(Document *doc, const wxAffineMatrix2D &tr)
{
    return {};
}

PosInfo Bond::RestorePositionInDoc(Document *doc, const PosInfo &pos)
{
    return {};
}

bool Bond::IsObjectContainedInPolygon(const std::vector<MyPoint2D>& points,
    wxPolygonFillMode rule)
{
    auto a1 = lockAsAtom(m_atom1);
    auto a2 = lockAsAtom(m_atom2);
    if (a1 && a2) {
        return a1->m_pos.IsContainedInPolygon(points, rule)
            && a2->m_pos.IsContainedInPolygon(points, rule);
    } else {
        return false;
    }
}

std::vector<ObjectInfo> Bond::GetObjectInfoInDoc(Document *doc) const
{
    std::vector<ObjectInfo> infoList;
    if (!doc)
        return infoList;
    infoList.push_back(ObjectInfo{
        ObjectInfo::Type::Id, IndexAsInt(doc->IndexOfObject(this)), false});
    infoList.push_back(ObjectInfo{
        ObjectInfo::Type::Atom1, IndexAsInt(findIndex(doc->m_objects, m_atom1.lock())), false});
    infoList.push_back(ObjectInfo{
        ObjectInfo::Type::Atom2, IndexAsInt(findIndex(doc->m_objects, m_atom2.lock())), false});
    infoList.push_back(ObjectInfo{
        ObjectInfo::Type::LineWidth, m_attr.m_width});
    infoList.push_back(ObjectInfo{
        ObjectInfo::Type::BondStyle, m_attr.m_style});
    infoList.push_back(ObjectInfo{
        ObjectInfo::Type::BondOrder, m_attr.m_multi});
    infoList.push_back(ObjectInfo{
        ObjectInfo::Type::BondAlign, m_attr.m_align});
    infoList.push_back(ObjectInfo{
        ObjectInfo::Type::WedgeWidth, m_attr.m_wedgeWidth});
    infoList.push_back(ObjectInfo{
        ObjectInfo::Type::HashSpacing, m_attr.m_hashSpacing});
    infoList.push_back(ObjectInfo{
        ObjectInfo::Type::BoldWidth, m_attr.m_boldWidth});
    infoList.push_back(ObjectInfo{
        ObjectInfo::Type::StrokeColor, m_color});
    infoList.push_back(ObjectInfo{
        ObjectInfo::Type::Comment, m_comment});
    return std::move(infoList);
}

ObjectInfo Bond::ApplyObjectInfoInDoc(Document *doc, const ObjectInfo &info)
{
    ObjectInfo undoInfo;
    if (!doc && !doc->m_controller)
        return undoInfo;
    int style = (int)m_attr.m_style;
    int align = (int)m_attr.m_align;
    bool res = ApplyUInt32Info(info, undoInfo, &m_color, ObjectInfo::Type::StrokeColor) ||
        ApplyDoubleInfo(info, undoInfo, &m_attr.m_width, ObjectInfo::Type::LineWidth) ||
        ApplyIntInfo(info, undoInfo, &style, ObjectInfo::Type::BondStyle) ||
        ApplyIntInfo(info, undoInfo, &m_attr.m_multi, ObjectInfo::Type::BondOrder) ||
        ApplyIntInfo(info, undoInfo, &align, ObjectInfo::Type::BondAlign) ||
        ApplyDoubleInfo(info, undoInfo, &m_attr.m_wedgeWidth, ObjectInfo::Type::WedgeWidth) ||
        ApplyDoubleInfo(info, undoInfo, &m_attr.m_hashSpacing, ObjectInfo::Type::HashSpacing) ||
        ApplyDoubleInfo(info, undoInfo, &m_attr.m_boldWidth, ObjectInfo::Type::BoldWidth) ||
        ApplyCommentInfo(info, undoInfo);
    m_attr.m_style = (BondStyle)style;
    m_attr.m_align = (BondAttr::Align)align;
    return undoInfo;
}

std::string Bond::DumpForDoc(Document *doc)
{
    size_t idx0 = doc->IndexOfObject(this);
    size_t idx1 = doc->IndexOfObject(m_atom1.lock().get());
    size_t idx2 = doc->IndexOfObject(m_atom2.lock().get());
    return string_format("Bond(%s) {%s-%s}",
        (idx0 == SIZE_MAX ? "*" : string_format("%zu", idx0).c_str()),
        (idx1 == SIZE_MAX ? "*" : string_format("%zu", idx1).c_str()),
        (idx2 == SIZE_MAX ? "*" : string_format("%zu", idx2).c_str()));
}
