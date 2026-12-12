#pragma once

#include "CObject.h"
#include "MyColorDialog.h"

class Curve final : public CObject {
public:
    Curve();

    ObjectType GetType() const override { return ObjectType::Curve; }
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
    MyPathCommandList *GetCommandList() { return std::get_if<MyPathCommandList>(&m_path.content); }
    double GetWidthWithDoc(Document* doc) const;
    void RebuildPathFromCommands();

    //  m_path is defined in CObject.h
    std::vector<bool> m_smoothPoints;
    double m_width = 0.0;
    uint32_t m_color = g_BlackColor;
    ColorDesc m_fillColor;
    MarkerUse m_startMarker{-1, 1.0, 1.0 };
    MarkerUse m_endMarker{-1, 1.0, 1.0};

    // Preview segment data are supplied by CurveToolSet while creating a path.
    MyPoint2D m_tempP1 = MyPoint2D::Invalid;
    MyPoint2D m_tempC1 = MyPoint2D::Invalid;
    MyPoint2D m_tempC2 = MyPoint2D::Invalid;
    MyPoint2D m_tempP2 = MyPoint2D::Invalid;

    static constexpr int HIT_INSIDE = 1;
    static constexpr int HIT_SEGMENT = 10;
    static constexpr int HIT_POINT_BASE = 100000;
    static constexpr int HIT_CONTROL1_BASE = 200000;
    static constexpr int HIT_CONTROL2_BASE = 300000;

    //  Marker paths
    MyGraphicsPath m_startMarkerPath;
    MyGraphicsPath m_endMarkerPath;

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

inline std::shared_ptr<Curve> lockAsCurve(CObjPtr object)
{
    auto shared = object.lock();
    if (shared && shared->GetType() == ObjectType::Curve)
        return std::static_pointer_cast<Curve>(shared);
    return nullptr;
}
