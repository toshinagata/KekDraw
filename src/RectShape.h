#pragma once

#include "CObject.h"

class RectShape final : public CObject {
public:
    RectShape() = default;

    ObjectType GetType() const override { return ObjectType::RectShape; }
    json ToDict(const std::vector<CObjSPtr>& objlist, IndexLists& indexLists) override;
    int FromDict(json& dict, const std::vector<CObjSPtr>& objlist,
        const IndexMaps& indexMaps) override;

    void UpdateBoundsForDoc(Document* doc) override;
    void DrawForDoc(Document* doc, MyGraphicsContext* gc, MyRect2D rect,
        bool printing = false, bool selected = false) override;
    void DrawSelectionMarkForDoc(Document* doc, MyGraphicsContext* gc,
        MyRect2D rect) override;
    void DrawMouseMarkForDoc(Document* doc, MyGraphicsContext* gc,
        MyRect2D rect) override;
    int HitTestInDoc(MyPoint2D pos, Document* doc) override;
    PosInfo TransformPositionInDoc(Document* doc,
        const wxAffineMatrix2D& tr) override;
    PosInfo RestorePositionInDoc(Document* doc, const PosInfo& pos) override;
    bool IsObjectContainedInPolygon(const std::vector<MyPoint2D>& points,
        wxPolygonFillMode rule = wxODDEVEN_RULE) override;
    std::vector<ObjectInfo> GetObjectInfoInDoc(Document* doc) const override;
    ObjectInfo ApplyObjectInfoInDoc(Document* doc,
        const ObjectInfo& info) override;
    std::string DumpForDoc(Document* doc) override;

    double GetWidthWithDoc(Document* doc) const;
    void ModifyRoundCornerForDoc(Document* doc, double roundX, double roundY);
    MyPoint2D RoundXHandle() const;
    MyPoint2D RoundYHandle() const;

    ParaBase m_para;
    bool m_isEllipse = false;
    // Tangent distances along the m_para.v1 and m_para.v2 directions.
    double m_roundX = 0.0;
    double m_roundY = 0.0;
    double m_width = 0.0; // Zero means the document's default bond width.
    uint32_t m_color = g_BlackColor;
    ColorDesc m_fillColor;

private:
    void RebuildPath();
    std::vector<MyPoint2D> m_hitPolygon;

    //  Internal information for gradient fill
    //  Linear Gradient: point1 and point2 are gradient start and end
    //  Radial Gradient: point1 is the gradient center
    //    and (point2-point1).length is the gradient radius
    //  (We keep point2 instead of the radius, because radius can change
    //   after affine transform)
    MyPoint2D m_gradientPoint1 = MyPoint2D::Invalid;
    MyPoint2D m_gradientPoint2 = MyPoint2D::Invalid;
    wxGraphicsGradientStops m_gradientStops;
};

inline std::shared_ptr<RectShape> lockAsRectShape(CObjPtr object)
{
    auto shared = object.lock();
    if (shared && shared->GetType() == ObjectType::RectShape)
        return std::static_pointer_cast<RectShape>(shared);
    return nullptr;
}