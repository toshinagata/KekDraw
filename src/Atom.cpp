#include "Atom.h"
#include "Document.h"
#include "Controller.h"
#include "Canvas.h"

Atom::Atom(MyPoint2D pos, std::wstring label)
    :m_pos(pos), m_label(label)
{
}

Atom::~Atom()
{
}

json Atom::ToDict(const std::vector<CObjSPtr> &objlist, IndexLists &indexLists)
{
    json dict;
    dict["class"] = "Atom";
    dict["pos"] = m_pos.ToString();
    dict["label"] = wxString(m_label).utf8_string();
    if (m_styledLabel.m_content.length() > 0) {
        try {
            auto jsonStr = m_styledLabel.ToJsonString();
            auto j = nlohmann::json::parse(jsonStr);
            dict["styledLabel"] = j;
        } catch (...) {
        }
    }
    std::vector<int> bondIndices;
    for (auto a: m_bonded) {
        auto it = std::find(objlist.begin(), objlist.end(), a.lock());
        if (it != objlist.end() && *it != nullptr) {
            bondIndices.push_back(it - objlist.begin());
        }
    }
    dict["bonded"] = bondIndices;
    dict["align"] = m_align;
    dict["comment"] = m_comment;
    return dict;
}

int Atom::FromDict(json &dict, const std::vector<CObjSPtr> &objlist,
    const IndexMaps &indexMaps)
{
    int status = 0;
    MyPoint2D npos;
    std::string nlabel;
    std::vector<std::weak_ptr<CObject>> nbonded;
    wxFont nfont;
    MyStyledText styledLabel;
    std::string comment;
    try {
        status = 1;
        std::optional<MyPoint2D> pos = MyPoint2D::FromString(dict["pos"]);
        if (pos.has_value()) {
            npos = *pos;
        }
        status = 2;
        nlabel = dict["label"];
        status = 3;
        if (dict.contains("styledLabel")) {
            auto j = dict["styledLabel"];
            if (!styledLabel.FromJsonString(j.dump())) {
                if (nlabel.size() > 0) {
                    MyTextAttr attr = MyTextAttr::GetDefaultTextAttr();
                    wxString wstr(nlabel);
                    styledLabel.ReplaceTextData(0, 0, wstr.ToStdWstring(), attr);
                }
            }
        }
        status = 4;
        std::vector<int> b = dict["bonded"];
        for (auto i: b) {
            if (i >= 0 && i < objlist.size()) {
                nbonded.push_back(objlist[i]);  // Implicitly converted to weak_ptr
            }
        }
        status = 5;
        AtomAlign align = AtomAlign::Left;
        if (dict.contains("align")) {
            align = dict["align"];
        }
        status = 6;
        if (dict.contains("comment")) {
            comment = dict["comment"];
        }
        m_label = wxString::FromUTF8(nlabel.c_str()).ToStdWstring();
        m_styledLabel = styledLabel;
        m_pos = npos;
        m_bonded = std::move(nbonded);
        m_align = align;
        m_comment = comment;
        return 0;
    } catch (const json::exception& e) {
        return status;
    }
}

void Atom::UpdateBoundsForDoc(Document *doc)
{
    size_t len = m_styledLabel.m_content.length();
    MyRect2D bound;
    if (doc && !m_styledLabel.m_defaultFontCallback)
        m_styledLabel.SetDefaultFontCallback(doc->m_defaultFontCallback);
    if (len > 0) {
        //  Update the label metrics
        UpdateLabelMetrics();
        std::vector<MyRect2D> lmrects;
        for (auto &lm: m_metrics) {
            lmrects.push_back(lm.rect);
        }
        bound = MyRect2D::RectEnclosingRects(lmrects);
    } else {
        bound.m_x = m_pos.m_x - 0.05;
        bound.m_y = m_pos.m_y - 0.05;
        bound.m_width = 0.1;
        bound.m_height = 0.1;
    }

    m_boundPara = { bound.GetLeftTop(), MyPoint2D(bound.m_width, 0.0), MyPoint2D(0.0, bound.m_height) };
    double d = 1.0;
    if (doc && doc->m_controller && doc->m_controller->m_canvas) {
        d = 5.0 / doc->m_controller->m_canvas->m_scale;
    }
    MyRect2D mbound = bound;
    mbound.m_x -= d;
    mbound.m_y -= d;
    mbound.m_width += 2 * d;
    mbound.m_height += 2 * d;
    m_mouseBounds.clear();
    m_mouseBounds.push_back(mbound.GetLeftTop());
    m_mouseBounds.push_back(mbound.GetRightTop());
    m_mouseBounds.push_back(mbound.GetRightBottom());
    m_mouseBounds.push_back(mbound.GetLeftBottom());
    m_mouseBoundRect = mbound;
}

//  Utility function for UpdateBoundsForDoc
//  m_bounds is also updated here
void Atom::UpdateLabelMetrics()
{
    int len = m_styledLabel.m_content.size();
    m_metrics.clear();
    MyTextAttr currentAttr;
    int sidx, eidx;
    bool superOrSub = false;
    int unitStart = 0;
    int main = -1;
    int idx;
    //  array of rects for each m_metrics entry
    std::vector<std::vector<MyRect2D>> rectLists;
    for (idx = 0; idx <= len; idx++) {
        //  look for the end of label unit
        bool endOfUnit = false;
        if (idx == len) {
            endOfUnit = true;  //  True unconditionally
        } else if (idx == 0 || idx >= eidx) {
            auto res = m_styledLabel.AttrForPos(idx);
            currentAttr = res.attr;
            sidx = res.start;
            eidx = res.end;
            long effects = currentAttr.GetTextEffects();
            if (effects & (wxTEXT_ATTR_EFFECT_SUPERSCRIPT | wxTEXT_ATTR_EFFECT_SUBSCRIPT))
                superOrSub = true;
            else {
                if (superOrSub)
                    endOfUnit = true;
                superOrSub = false;
            }
        }
        wchar_t wc = 0;
        if (!superOrSub && !endOfUnit) {
            // Is this a capital alphabet?
            wc = m_styledLabel.m_content[idx];
            if (wc >= 'A' && wc <= 'Z') {
                if (main < 0) {
                    //  If main char is not found yet, this is it.
                    main = idx;
                } else {
                    //  Otherwise, this is the end of unit
                    endOfUnit = true;
                }
            }
        }
        if (endOfUnit) {
            //  Create a new LabelMetrics struct
            LabelMetrics lm;
            lm.start = unitStart;
            lm.len = idx - unitStart;
            lm.main = (main < 0 ? unitStart : main);
            lm.mainRect = m_styledLabel.RectsForRange(
                lm.main, lm.main + 1, true)[0];
            auto rectList = m_styledLabel.RectsForRange(
                lm.start, lm.start + lm.len, true);
            lm.rect = MyRect2D::RectEnclosingRects(rectList);
            lm.marginRect = MyRect2D::RectEnclosingRects(
                m_styledLabel.RectsForRange(
                lm.start, lm.start + lm.len, false));
            m_metrics.push_back(std::move(lm));
            rectLists.push_back(std::move(rectList));
            main = -1;
            if (!superOrSub && idx < len) {
                wc = m_styledLabel.m_content[idx];
                if (wc >= 'A' && wc <= 'Z')
                    main = idx;
            }
            unitStart = idx;
            endOfUnit = false;
        }
    }
    if (m_metrics.size() == 0)
        return;  //  Safety check
    //  Convert coordinates of rects to logical canvas coordinates
    if (m_align == AtomAlign::Left) {
        auto &lm = m_metrics[0];
        std::vector<MyPoint2D> pts;
        pts.push_back(lm.mainRect.GetLeftTop());
        pts.push_back(lm.mainRect.GetRightTop());
        pts.push_back(lm.mainRect.GetRightBottom());
        pts.push_back(lm.mainRect.GetLeftBottom());
        pts.push_back(lm.rect.GetLeftTop());
        pts.push_back(lm.rect.GetLeftBottom());
        auto r = MyRect2D::RectEnclosingPoints(pts);
        auto dp = m_pos - r.GetCentre();
        for (auto &lm0: m_metrics) {
            lm0.moveRects(dp);
        }
    } else if (m_align == AtomAlign::Center) {
        std::vector<MyRect2D> rcs;
        for (auto &lm0: m_metrics) {
            rcs.push_back(lm0.rect);
        }
        auto r = MyRect2D::RectEnclosingRects(rcs);
        auto dp = m_pos - r.GetCentre();
        for (auto &lm0: m_metrics) {
            lm0.moveRects(dp);
        }
    } else if (m_align == AtomAlign::Right) {
        auto &lm = m_metrics[0];
        std::vector<MyPoint2D> pts;
        pts.push_back(lm.mainRect.GetLeftTop());
        pts.push_back(lm.mainRect.GetRightTop());
        pts.push_back(lm.mainRect.GetRightBottom());
        pts.push_back(lm.mainRect.GetLeftBottom());
        pts.push_back(lm.rect.GetRightTop());
        pts.push_back(lm.rect.GetRightBottom());
        auto r = MyRect2D::RectEnclosingPoints(pts);
        auto dp = m_pos - r.GetCentre();
        lm.moveRects(dp);
        for (int i = 1; i < m_metrics.size(); i++) {
            auto &lm0 = m_metrics[i];
            auto lp = m_metrics[i - 1].rect.GetMiddleLeft();
            auto rp = lm0.rect.GetMiddleRight();
            auto lpm = m_metrics[i - 1].marginRect.GetMiddleLeft();
            auto rpm = lm0.marginRect.GetMiddleRight();
            lm0.moveRects(MyPoint2D{lp.m_x - rp.m_x - 1,
                lpm.m_y - rpm.m_y});
        }
    } else {
        auto &lm = m_metrics[0];
        auto dp = m_pos - lm.mainRect.GetCentre();
        lm.moveRects(dp);
        for (int i = 1; i < m_metrics.size(); i++) {
            auto &lm0 = m_metrics[i];
            if (m_align == AtomAlign::Above) {
                auto tp = m_metrics[i - 1].mainRect.GetTopCentre();
                auto bp = lm0.mainRect.GetBottomCentre();
                lm0.moveRects(MyPoint2D{tp.m_x - bp.m_x,
                    tp.m_y - bp.m_y - 1});
            } else {
                auto bp = m_metrics[i - 1].mainRect.GetBottomCentre();
                auto tp = lm0.mainRect.GetTopCentre();
                lm0.moveRects(MyPoint2D{bp.m_x - tp.m_x,
                    bp.m_y - tp.m_y + 1});
            }
        }
    }
    //  We set each text fragment (with same attributes) in
    //  m_bounds separately, so that the clipping by Label 
    //  does not contain extra space
    m_bounds.clear();
    for (int i = 0; i < m_metrics.size(); i++) {
        auto &lm = m_metrics[i];
        auto &rectList = rectLists[i];
        auto &ofs = lm.ofs;
        for (auto &r: rectList) {
            //  Each clipping polygon is a corner-cut rectangle
            double x0 = r.m_x + ofs.m_x - 2;
            double x3 = x0 + r.m_width + 3;
            double xc = r.m_x + ofs.m_x + r.m_width / 2;
            double x1 = std::min(x0 + 3, xc - 0.5);
            double x2 = std::max(x3 - 0.5, xc + 0.5);
            double y0 = r.m_y + ofs.m_y - 2;
            double y3 = y0 + r.m_height + 3;
            double yc = r.m_y + ofs.m_y + r.m_height / 2;
            double y1 = std::min(y0 + 3, yc - 0.5);
            double y2 = std::max(y3 - 0.5, yc + 0.5);
            m_bounds.push_back(MyPoint2D(x1, y0));
            m_bounds.push_back(MyPoint2D(x2, y0));
            m_bounds.push_back(MyPoint2D(x3, y1));
            m_bounds.push_back(MyPoint2D(x3, y2));
            m_bounds.push_back(MyPoint2D(x2, y3));
            m_bounds.push_back(MyPoint2D(x1, y3));
            m_bounds.push_back(MyPoint2D(x0, y2));
            m_bounds.push_back(MyPoint2D(x0, y1));
            m_bounds.push_back(MyPoint2D::Invalid);
        }
    }
    //  Remove the last invalid point
    if (m_bounds.size() > 0)
        m_bounds.pop_back();
    if (0) { // For debug
        for (int i = 0; i < m_metrics.size(); i++) {
            auto &lm = m_metrics[i];
            dprintf("metrics[%d]={start=%d,len=%d,main=%d,rect=%s,marginRect=%s,mainRect=%s,ofs=%s}\n",
                i, lm.start, lm.len, lm.main,
                lm.rect.ToString().c_str(),
                lm.marginRect.ToString().c_str(),
                lm.mainRect.ToString().c_str(),
                lm.ofs.ToString().c_str());
        }
    } // End debug
}

void Atom::DrawForDoc(Document *doc, MyGraphicsContext *gc, MyRect2D rect, bool printing, bool selected)
{
    if (m_styledLabel.m_content.length() == 0)
        return;
    gc->PushState();
#if 0
    //  For debug;
    gc->SetPen(*wxGREEN_PEN);
    gc->SetBrush(*wxTRANSPARENT_BRUSH);
    gc->DrawRectangle(m_labelRect.m_x, m_labelRect.m_y, m_labelRect.m_width, m_labelRect.m_height);
    gc->DrawRectangle(m_labelFirstRect.m_x, m_labelFirstRect.m_y, m_labelFirstRect.m_width, m_labelFirstRect.m_height);
    gc->DrawRectangle(m_labelLastRect.m_x, m_labelLastRect.m_y, m_labelLastRect.m_width, m_labelLastRect.m_height);
    //  end debug
#endif
    //  Draw styled label
    for (auto &lm: m_metrics) {
        double x = lm.marginRect.m_x;
        double y = lm.marginRect.m_y;
        m_styledLabel.DrawInGC(gc, x, y, lm.start, lm.len);
    }
    gc->PopState();
}

void Atom::DrawSelectionMarkForDoc(Document *doc, MyGraphicsContext *gc, MyRect2D rect)
{
    if (!gc) return;
    gc->PushState();
    gc->SetPen(*wxTRANSPARENT_PEN);
    gc->SetBrush(*wxRED_BRUSH);
    auto &pa = m_boundPara;
    MyPoint2D p[4] = { pa.o, pa.o + pa.v1, pa.o + pa.v1 + pa.v2, pa.o + pa.v2 };
    gc->DrawLines(4, p);
    gc->PopState();
}

int Atom::HitTestInDoc(MyPoint2D pos, Document *doc)
{
    if (pos.IsContainedInPolygon(m_mouseBounds, wxWINDING_RULE))
        return 1;
    else return 0;
}

PosInfo Atom::TransformPositionInDoc(Document *doc, const wxAffineMatrix2D &tr)
{
    PosInfo opos = m_pos;
    m_pos = tr.TransformPoint(m_pos);
    UpdateBoundsForDoc(doc);
    return opos;
}

PosInfo Atom::RestorePositionInDoc(Document *doc, const PosInfo &pos)
{
    PosInfo opos = m_pos;
    if (auto p = std::get_if<MyPoint2D>(&pos)) {
        m_pos = *p;
        UpdateBoundsForDoc(doc);
    }
    return opos;
}

bool Atom::IsObjectContainedInPolygon(const std::vector<MyPoint2D>& points,
    wxPolygonFillMode rule)
{
    return m_pos.IsContainedInPolygon(points, rule);
}

std::vector<ObjectInfo> Atom::GetObjectInfoInDoc(Document *doc) const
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
        ObjectInfo::Type::Label, m_label, false});
    infoList.push_back(ObjectInfo{
        ObjectInfo::Type::Comment, m_comment});
    return std::move(infoList);
}

ObjectInfo Atom::ApplyObjectInfoInDoc(Document *doc, const ObjectInfo &info)
{
    ObjectInfo undoInfo;
    if (!doc && !doc->m_controller)
        return undoInfo;
    bool res = ApplyPositionInfo(info, undoInfo, &m_pos) ||
        ApplyCommentInfo(info, undoInfo);
    if ((res && undoInfo.type != ObjectInfo::Type::Comment) ||
        info.type == ObjectInfo::Type::DocFontName || info.type == ObjectInfo::Type::DocFontSize) {
        doc->m_controller->SetNeedsDisplay(m_mouseBoundRect);
        UpdateBoundsForDoc(doc);
        doc->m_controller->SetNeedsDisplay(m_mouseBoundRect);
    }
    return undoInfo;
}

std::string Atom::DumpForDoc(Document *doc)
{
    size_t idx = doc->IndexOfObject(this);
    std::string idx_str;
    if (idx == SIZE_MAX)
        idx_str = "*";
    else idx_str = string_format("%zu", idx);
    std::string b_str = "[";
    for (int i = 0; i < m_bonded.size(); i++) {
        auto bidx = findIndex(doc->m_objects, m_bonded[i].lock());
        int idx = (bidx == SIZE_MAX ? -1 : (int)bidx);
        b_str = b_str + string_format("%d", idx);
        if (i + 1 < m_bonded.size())
            b_str = b_str + ",";
    }
    b_str = b_str + "]";
    return string_format("Atom(%s) \"%ls\" pos={%g,%g} bonded=%s",
        idx_str.c_str(), m_label.data(), m_pos.m_x, m_pos.m_y, b_str.c_str());
}

void Atom::SetLabelAlignForDoc(Document *doc, AtomAlign align)
{
    if (m_styledLabel.m_content.size() == 0)
        return;  //  Do nothing
    if (m_align == align)
        return;
    if (!doc || !doc->m_controller) {
        m_align = align;
        return;
    }
    if (CObjSPtr o; doc && (o = doc->FindObject(this))) {
        //  Get a shared_ptr to ensure "this" to be alive at undo time
        doc->GetUndoManager().RegisterUndo([o, doc, oalign = m_align]()
            { if (o)
                static_cast<Atom *>(o.get())->SetLabelAlignForDoc(doc, oalign); });
    }
    doc->m_controller->SetNeedsDisplay(m_mouseBoundRect);
    m_align = align;
    UpdateBoundsForDoc(doc);
    doc->m_controller->SetNeedsDisplay(m_mouseBoundRect);
}
