#pragma once

#include "CObject.h"
#include "MyStyledTextEdit.h"

class Caption: public CObject {
    public:
    Caption(MyPoint2D pos = MyPoint2D::Invalid);
    ~Caption() override {}

    ObjectType GetType() const override { return ObjectType::Caption; }

    //  Serialize and deserialize
    json ToDict(const std::vector<CObjSPtr> &objlist, IndexLists &indexLists) override;
    int FromDict(json &dict, const std::vector<CObjSPtr> &objlist,
        const IndexMaps &indexMaps) override;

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

    //  Replace the content (for undo)
    void ReplaceContentForDoc(Document *doc, const MyStyledText &styledText);

    //  Get and set object info
    std::vector<ObjectInfo> GetObjectInfoInDoc(Document *doc) const override;
    ObjectInfo ApplyObjectInfoInDoc(Document *doc, const ObjectInfo &info) override;

    //  For debug
    std::string DumpForDoc(Document *doc) override;

    MyPoint2D m_pos;           //  The y coordinate is the **baseline** of the text
    MyStyledText m_styledText;
    double m_limitWidth = 0.0;
    MyPoint2D m_captionBase;   //  The (x,y) position to give to DrawText()
    bool m_autoResize = true;  //  TODO: sort out autoresize feature
};

//  Utility function for lock with downcasting
inline std::shared_ptr<Caption> lockAsCaption(CObjPtr wptr) {
    auto op = wptr.lock();
    if (op && op->GetType() == ObjectType::Caption)
        return std::static_pointer_cast<Caption>(op);
    else return nullptr;
}
