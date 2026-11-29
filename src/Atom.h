#pragma once

#include "CObject.h"
#include "MyStyledTextEdit.h"
#include "MyGraphicsContext.h"

#include <wx/font.h>

enum class AtomAlign {
    Left,
    Center,
    Right,
    Above,
    Below,
    None = -1
};

struct LabelMetrics {
    int start;          // start character position of unit
    int len;            // character length of unit
    int main;           // character position of main capital
    MyRect2D rect;      // rectangle enclosing this unit (without margin)
    MyRect2D marginRect;  // rectangle enclosing this unit (with margin)
    MyRect2D mainRect;    // rectangle enclosing the main capital (without margin)
    MyPoint2D ofs{0, 0};  // offset to convert styled text coordinate to drawing logical coordinate
    void moveRects(const MyPoint2D &dp) {
        rect.m_x += dp.m_x;
        rect.m_y += dp.m_y;
        mainRect.m_x += dp.m_x;
        mainRect.m_y += dp.m_y;
        marginRect.m_x += dp.m_x;
        marginRect.m_y += dp.m_y;
        ofs += dp;
    }
};

class Atom: public CObject {
    public:
    Atom(MyPoint2D pos = {0, 0}, std::wstring label = L"");
    ~Atom() override;

    ObjectType GetType() const override { return ObjectType::Atom; }

    //  Serialize and deserialize
    //  The parent object list is given, because the references to
    //  other objects will be replaced with indices
    json ToDict(const std::vector<CObjSPtr> &objlist, IndexLists &indexLists) override;
    int FromDict(json &dict, const std::vector<CObjSPtr> &objlist,
        const IndexMaps &indexMaps) override;

    //  Bounding rectangle
    void UpdateBoundsForDoc(Document *doc) override;
    void UpdateLabelMetrics();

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
    
    //  Change label alignment
    void SetLabelAlignForDoc(Document *doc, AtomAlign align);

    //  Has this atom a label?
    bool HasLabel() const { return m_styledLabel.m_content.size() > 0; }

    MyPoint2D m_pos;
    std::wstring m_label;
    MyStyledText m_styledLabel;
    std::vector<CObjPtr> m_bonded;

    //  Alignment of the label
    MyRect2D m_labelRect;       //  Rectangle enclosing the label string (without margin)
    AtomAlign m_align = AtomAlign::Left;

    std::vector<LabelMetrics> m_metrics;
};

//  Utility function for lock with downcasting
inline std::shared_ptr<Atom> lockAsAtom(CObjPtr wptr) {
    auto op = wptr.lock();
    if (op && op->GetType() == ObjectType::Atom)
        return std::static_pointer_cast<Atom>(op);
    else return nullptr;
}
