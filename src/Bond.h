#pragma once

#include "CObject.h"
#include "MyGraphicsContext.h"

class Atom;

//  Bond style
enum BondStyle {
    Normal = 0,
    Wedged,
    Hashed,
    Bold,
    Broken
};

//  Bond attributes
class BondAttr {
public:
    enum Flags {
        HasStyle = 1,
        HasMulti = 2,
        HasAlign = 4,
        HasWidth = 8,
        HasSpacing = 16,
        HasWedgeWidth = 32,
        HasHashSpacing = 64,
        HasBoldWidth = 128,
        HasAll = (HasStyle | HasMulti | HasAlign |  
            HasWidth | HasSpacing | HasWedgeWidth | HasHashSpacing |
            HasBoldWidth),
        HasNone = 0
    };
    enum Align {
        Right = 0,
        Center,
        Left,
        Default = Right
    };
    // zero for Bond class; non-zero when this class is used for modifying bonds
    // (only attributes with ON flag are modified)
    Flags m_flags = HasNone;
    //  Bond style
    BondStyle m_style = BondStyle::Normal;
    //  multiplicity of the bond
    int m_multi = 1;
    //  alignment. 1: center, 0: additional bonds are drawn in the right side, 2: left side
    Align m_align = Right;
    //  bond width. If 0, use Document.m_settings.m_bondWidth
    double m_width = 0.0;
    //  multi bond spacing; positive, in pixels; negative, in multiple of the bond length
    double m_spacing = -0.18;
    //  Wedge width. If 0, use Document.m_settings.m_wedgeWidth
    double m_wedgeWidth = 0.0;
    //  Hash spacing. If 0, use Document.m_settings.m_hashSpacing
    double m_hashSpacing = 0.0;
    //  Bold bond width. If 0, use Document.m_settings.m_boldWidth
    double m_boldWidth = 0.0;
};

class Bond: public CObject {
    public:
    Bond();  //  Used only for a temporary object
    Bond(CObjPtr atom1, CObjPtr atom2);
    ~Bond() override {}

    ObjectType GetType() const override { return ObjectType::Bond; }

    //  Serialize and deserialize
    json ToDict(const std::vector<CObjSPtr> &objlist, IndexLists &indexLists) override;
    int FromDict(json &dict, const std::vector<CObjSPtr> &objlist,
        const IndexMaps &indexMaps) override;

    double GetWidth(Document *doc) const;
    double GetSpacing(Document *doc) const;
    double GetMarginWidth(Document *doc) const;
    double GetWedgeWidth(Document *doc) const;
    double GetHashSpacing(Document *doc) const;
    double GetBoldWidth(Document *doc) const;

    void CalcTerminalPoints(Document *doc);
    std::vector<MyPoint2D> EnclosingPolygon(Document *doc, double width);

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

    //  Bond attributes
    BondAttr m_attr;

    //  Terminal atom objects
    CObjPtr m_atom1;
    CObjPtr m_atom2;
    //  internal cache of the terminal points
    std::vector<PointPair> m_pointPairs;
    //  unit vector from atom1 to atom2
    MyPoint2D m_v1;
    //  unit vector orthogonal to m_v1 (rotate clockwise by 90 deg)
    MyPoint2D m_v2;

    uint32_t m_color = g_BlackColor;
};

//  Utility function for lock with downcasting
inline std::shared_ptr<Bond> lockAsBond(CObjPtr wptr) {
    auto op = wptr.lock();
    if (op && op->GetType() == ObjectType::Bond)
        return std::static_pointer_cast<Bond>(op);
    else return nullptr;
}
