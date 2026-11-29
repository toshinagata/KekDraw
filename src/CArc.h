#pragma once

#include "CObject.h"

class CArc: public CObject {
    public:
    CArc();
    ~CArc() override;

    ObjectType GetType() const override { return ObjectType::CArc; }

    //  Serialize and deserialize
    json ToDict(const std::vector<CObjSPtr> &objlist, IndexLists &indexLists) override;
    int FromDict(json &dict, const std::vector<CObjSPtr> &objlist,
        const IndexMaps &indexMaps) override;

    //  Setter (with undo support)
//    void SetArrowForDoc(Document *doc,
//        ArrowType startArrow, ArrowType endArrow, double arrowSize);
//    void ModifyPointsForDoc(Document *doc, MyPoint2D pos1, MyPoint2D pos2);
    void ModifyAnglesForDoc(Document *doc, double angle, double extend);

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
    
    //  Convert internal coordinate to logical coordinate
    MyPoint2D ConvCoord(double x, double y) const {
        return m_para.o + m_para.v1 * (0.5 * x + 0.5) + m_para.v2 * (0.5 * y + 0.5);
    }

    //  Utility function
    static MyPoint2D CalcPoint(const ParaBase &para, double turnAngle) {
        return para.o + para.v1 * (std::cos(turnAngle * 2 * PI) * 0.5 + 0.5)
            + para.v2 * (std::sin(turnAngle * 2 * PI) * 0.5 + 0.5);
    }

    //  Bounding parallelogram to define this arc (different from m_boundPara)
    ParaBase m_para;
    //  Start angle and extending angle (turn unit)
    double m_angle = 0.0;
    double m_extend = 0.25;
    double m_width = 0.0;
    MarkerUse m_startMarker{-1, 1.0, 1.0 };
    MarkerUse m_endMarker{0, 1.0, 1.0};
    uint32_t m_color = g_BlackColor;

private:
    //  Path for drawing; recalculated in UpdateBoundsForDoc
    MyGraphicsPath m_arcPath;
    MyGraphicsPath m_startMarkerPath;
    MyGraphicsPath m_endMarkerPath;
};

//  Utility function for lock with downcasting
inline std::shared_ptr<CArc> lockAsArc(CObjPtr wptr) {
    auto op = wptr.lock();
    if (op && op->GetType() == ObjectType::CArc)
        return std::static_pointer_cast<CArc>(op);
    else return nullptr;
}
