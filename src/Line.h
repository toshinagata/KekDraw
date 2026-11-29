#pragma once

#include "CObject.h"

enum ArrowType {
    None,
    Both,
    Left,
    Right
};

class Line: public CObject {
    public:
    Line(MyPoint2D pos1 = {0, 0}, MyPoint2D pos2 = {0, 0}, double width = 0.0);
    ~Line() override;

    ObjectType GetType() const override { return ObjectType::Line; }

    //  Serialize and deserialize
    //  The parent object list is given, because the references to
    //  other objects will be replaced with indices
    json ToDict(const std::vector<CObjSPtr> &objlist, IndexLists &indexLists) override;
    int FromDict(json &dict, const std::vector<CObjSPtr> &objlist,
        const IndexMaps &indexMaps) override;

    //  Setter (with undo support)
    //void SetArrowForDoc(Document *doc,
    //    ArrowType startArrow, ArrowType endArrow, double arrowSize);
    void ModifyPointsForDoc(Document *doc, MyPoint2D pos1, MyPoint2D pos2);

    //  Getter
    double GetWidthWithDoc(Document *doc);

    //  Bounding rectangle
    void UpdateBoundsForDoc(Document *doc) override;

    //  Draw self
    void DrawForDoc(Document *doc, MyGraphicsContext *gc, MyRect2D rect, bool printing = false, bool selected = false) override;
    void DrawSelectionMarkForDoc(Document *doc, MyGraphicsContext *gc, MyRect2D rect) override;
    void DrawMouseMarkForDoc(Document *doc, MyGraphicsContext *gc, MyRect2D rect) override;

    //  Hit test
    int HitTestInDoc(MyPoint2D pos, Document *doc) override;

    //  Transform position
    PosInfo TransformPositionInDoc(Document *doc, const wxAffineMatrix2D &tr) override;
    PosInfo RestorePositionInDoc(Document *doc, const PosInfo &pos) override;

    //  Is object contained in polygon?
    bool IsObjectContainedInPolygon(const std::vector<MyPoint2D>& points,
        wxPolygonFillMode rule = wxODDEVEN_RULE) override;

    //  Get and set object info
    std::vector<ObjectInfo> GetObjectInfoInDoc(Document *doc) const override;
    ObjectInfo ApplyObjectInfoInDoc(Document *doc, const ObjectInfo &info) override;

    //  For debug
    std::string DumpForDoc(Document *doc) override;

    MyPoint2D m_pos1, m_pos2;
    double m_width = 0.0;
    MarkerUse m_startMarker{-1, 1.0, 1.0 };
    MarkerUse m_endMarker{0, 1.0, 1.0};
    uint32_t m_color = g_BlackColor;

private:
    //  Path for drawing markers; recalculated in UpdateBoundsForDoc
    MyGraphicsPath m_startMarkerPath;
    MyGraphicsPath m_endMarkerPath;
    //ArrowType m_startArrow = ArrowType::None;
    //ArrowType m_endArrow = ArrowType::None;
    //double m_arrowSize = 2.0;
    //std::vector<MyPoint2D> m_arrowPoints = {
    //    MyPoint2D::Invalid, MyPoint2D::Invalid,
    //    MyPoint2D::Invalid, MyPoint2D::Invalid };
};

//  Utility function for lock with downcasting
inline std::shared_ptr<Line> lockAsLine(CObjPtr wptr) {
    auto op = wptr.lock();
    if (op && op->GetType() == ObjectType::Line)
        return std::static_pointer_cast<Line>(op);
    else return nullptr;
}
