#include "Caption.h"
#include "Document.h"

Caption::Caption(MyPoint2D pos)
    : m_pos(pos)
{
}

//  Serialize
json Caption::ToDict(const std::vector<CObjSPtr> &objlist, IndexLists &indexLists)
{
    json dict;
    dict["class"] = "Caption";
    dict["pos"] = m_pos.ToString();
    try {
        auto jsonStr = m_styledText.ToJsonString();
        auto j = nlohmann::json::parse(jsonStr);
        dict["styledText"] = j;
    } catch (...) {
    }
    if (m_comment != "")
        dict["comment"] = m_comment;
    return dict;
}

//  Deserialize
int Caption::FromDict(json &dict, const std::vector<CObjSPtr> &objlist,
    const IndexMaps &indexMaps)
{
    MyPoint2D npos;
    MyStyledText styledText;
    std::string comment;
    int status = 0;
    try {
        status = 1;
        std::optional<MyPoint2D> pos = MyPoint2D::FromString(dict["pos"]);
        if (pos.has_value()) {
            npos = *pos;
        }
        status = 2;
        if (dict.contains("styledText")) {
            auto j = dict["styledText"];
            styledText.FromJsonString(j.dump());
        }
        status = 3;
        if (dict.contains("comment"))
            comment = dict["comment"];
        m_pos = npos;
        m_styledText = std::move(styledText);
        m_comment = comment;
        return 0;
    } catch (const json::exception& e) {
        return status;
    }
}

//  Bounding rectangle
void Caption::UpdateBoundsForDoc(Document *doc)
{
    if (doc && !m_styledText.m_defaultFontCallback)
        m_styledText.SetDefaultFontCallback(doc->m_defaultFontCallback);
    //  Overall size of the text
    auto r = m_styledText.EnclosingRect();
//    auto size = m_styledText.CalcOptimumSize(m_limitWidth);
    //  Calculate the position to draw text
    auto len = m_styledText.m_content.length();
    double baseline;
    if (len > 0) {
        //  rect1: rect without margin, rect2: rect with margin
        //  rect2 will always have a value, because we checked len>0
        MyRect2D rect1 = MyRect2D::RectEnclosingRects(m_styledText.RectsForRange(0, 1, true));
        MyRect2D rect2 = m_styledText.RectForPosition(0, false, true, &baseline).value();
        m_captionBase.m_x = m_pos.m_x - (rect1.m_x - rect2.m_x);
        m_captionBase.m_y = m_pos.m_y - baseline;
    } else {
        m_captionBase.m_x = m_pos.m_x - 0.5;
        m_captionBase.m_y = m_pos.m_y - 0.5;
        r.m_width = 1.0;
        r.m_height = 1.0;
    }
    r.m_x = m_captionBase.m_x;
    r.m_y = m_captionBase.m_y;
    m_bounds.clear();
    m_bounds.push_back(r.GetLeftTop());
    m_bounds.push_back(r.GetRightTop());
    m_bounds.push_back(r.GetRightBottom());
    m_bounds.push_back(r.GetLeftBottom());
    m_boundPara = { r.GetLeftTop(), MyPoint2D(r.m_width, 0.0), MyPoint2D(0.0, r.m_height) };
    m_mouseBounds = m_bounds;  //  Copy
    m_mouseBoundRect = r;
}

//  Draw self
void Caption::DrawForDoc(Document *doc, MyGraphicsContext *gc, 
    MyRect2D rect, bool printing, bool selected)
{
    gc->PushState();
    m_styledText.DrawInGC(gc, m_captionBase.m_x, m_captionBase.m_y);
    gc->PopState();
}

//  Draw selection mark
void Caption::DrawSelectionMarkForDoc(Document *doc, MyGraphicsContext *gc, MyRect2D rect)
{
    gc->PushState();
    gc->SetPen(*wxTRANSPARENT_PEN);
    gc->SetBrush(*wxTheBrushList->FindOrCreateBrush(*wxRED));
    auto &pa = m_boundPara;
    MyPoint2D p[4] = { pa.o, pa.o + pa.v1, pa.o + pa.v1 + pa.v2, pa.o + pa.v2 };
    gc->DrawLines(4, p);
    gc->PopState();
}

//  Hit test
int Caption::HitTestInDoc(MyPoint2D pos, Document *doc)
{
    if (pos.IsContainedInPolygon(m_mouseBounds, wxWINDING_RULE))
        return 1;
    return 0;
}

//  Transform position
//  TODO: implement magnification and rotation
PosInfo Caption::TransformPositionInDoc(Document *doc, const wxAffineMatrix2D &tr)
{
    PosInfo opos = m_pos;
    MyPoint2D npos = tr.TransformPoint(m_pos);
    m_pos = npos;
    UpdateBoundsForDoc(doc);
    return opos;
}

//  Restore position
//  TODO: implement magnification and rotation
PosInfo Caption::RestorePositionInDoc(Document *doc, const PosInfo &pos)
{
    PosInfo opos = m_pos;
    if (auto p = std::get_if<MyPoint2D>(&pos)) {
        m_pos = *p;
        UpdateBoundsForDoc(doc);
    }
    return opos;
}

//  Is object contained in polygon?
bool Caption::IsObjectContainedInPolygon(const std::vector<MyPoint2D>& points,
    wxPolygonFillMode rule)
{
    for (auto p: m_bounds) {
        if (p.IsContainedInPolygon(points, rule))
            return true;
    }
    return false;
}

void Caption::ReplaceContentForDoc(Document *doc, const MyStyledText &styledText)
{
    auto save_styledText = std::move(m_styledText);
    m_styledText = styledText;  //  Copy
    if (doc) {
        UpdateBoundsForDoc(doc);
        auto self = doc->FindObject(this);
        if (self) {
            doc->GetUndoManager().RegisterUndo(
                [doc, self, styledText = std::move(save_styledText)]() {
                    if (auto cp = self.get()) {
                        static_cast<Caption *>(cp)->ReplaceContentForDoc(doc, styledText);
                    }
                });
        }
    }
}

std::vector<ObjectInfo> Caption::GetObjectInfoInDoc(Document *doc) const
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
        ObjectInfo::Type::Caption, m_styledText.m_content, false});
    infoList.push_back(ObjectInfo{
        ObjectInfo::Type::Comment, m_comment});
    return std::move(infoList);
}

ObjectInfo Caption::ApplyObjectInfoInDoc(Document *doc, const ObjectInfo &info)
{
    ObjectInfo undoInfo;
    if (!doc && !doc->m_controller)
        return undoInfo;
    bool res = ApplyPositionInfo(info, undoInfo, &m_pos) ||
        ApplyCommentInfo(info, undoInfo);
    if (res && undoInfo.type != ObjectInfo::Type::Comment) {
        doc->m_controller->SetNeedsDisplay(m_mouseBoundRect);
        UpdateBoundsForDoc(doc);
        doc->m_controller->SetNeedsDisplay(m_mouseBoundRect);
    }
    return undoInfo;
}

std::string Caption::DumpForDoc(Document *doc)
{
    size_t idx = doc->IndexOfObject(this);
    std::string idx_str;
    if (idx == SIZE_MAX)
        idx_str = "*";
    else idx_str = string_format("%zu", idx);
    std::string content = wxString(m_styledText.m_content).utf8_string();
    return string_format("Caption(%s) pos={%g,%g} \"%s\"",
        idx_str.c_str(), m_pos.m_x, m_pos.m_y, content.c_str());
}
