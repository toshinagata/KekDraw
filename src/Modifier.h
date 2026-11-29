#pragma once

#include "CObject.h"

class Modifier: public CObject {
    public:
    Modifier();
    ~Modifier() override;

    ObjectType GetType() const override { return ObjectType::Modifier; }

    //  Serialize and deserialize
    //  The parent object list is given, because the references to
    //  other objects will be replaced with indices
    json ToDict(const std::vector<CObjSPtr> &objlist, IndexLists &indexLists) override;
    int FromDict(json &dict, const std::vector<CObjSPtr> &objlist,
        const IndexMaps &indexMaps) override;

    //  Set the modifier index. This method is used only when a new Modifier
    //  object is created and registered in a Document, so we do not support undo.
    void SetModifierIndexForDoc(Document *doc, int index);

    //void SetArrowForDoc(Document *doc,
    //    ArrowType startArrow, ArrowType endArrow, double arrowSize);
    //void ModifyPointsForDoc(Document *doc, MyPoint2D pos1, MyPoint2D pos2);

    //  Getter
    double GetWidthWithDoc(Document *doc);

    //  Bounding rectangle
    void UpdateBoundsForDoc(Document *doc) override;

    //  Draw self
    void DrawForDoc(Document *doc, MyGraphicsContext *gc, MyRect2D rect, bool printing = false, bool selected = false) override;
    void DrawSelectionMarkForDoc(Document *doc, MyGraphicsContext *gc, MyRect2D rect) override;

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

    int m_index = -1;
    MyPoint2D m_pos;
    MyPoint2D m_xaxis = { 1, 0 };
    double m_scale = 1.0;
    uint32_t m_color = g_BlackColor;
    
private:
    //  Path for drawing contents; recalculated in UpdateBoundsForDoc
    std::vector<ModifierPart> m_cachedParts;
};

//  Utility function for lock with downcasting
inline std::shared_ptr<Modifier> lockAsModifier(CObjPtr wptr) {
    auto op = wptr.lock();
    if (op && op->GetType() == ObjectType::Modifier)
        return std::static_pointer_cast<Modifier>(op);
    else return nullptr;
}
