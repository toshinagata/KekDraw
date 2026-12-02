#pragma once

#include <vector>
#include <variant>
#include <memory>
#include <optional>
#include <algorithm>

#include <wx/gdicmn.h>

#include "Common.h"
#include "MyGeometry.h"
#include "MyGraphicsContext.h"
#include "MyColorDialog.h"

const double PI = 3.141592675358979;

//  Forward declaration
class Document;

//  Enum for object type
enum class ObjectType {
    Unknown,
    Atom,
    Bond,
    Line,
    Caption,
    CArc,
    Modifier,
    Image,
    RectShape,
    Curve
};

//  Enum for built-in marker type
enum class MarkerType {
    None,
    BothArrow,
    LeftArrow,
    RightArrow
};

//  Support class for serialization
//  IndexLists: store the used indices during ToDict()
//  IndexMaps: convert the serialized index to Document index during FromDict()
struct IndexLists {
  std::vector<int> markers;
  std::vector<int> modifiers;
};

struct IndexMaps {
  std::unordered_map<int, int> markers;
  std::unordered_map<int, int> modifiers;
};

//  Class for marker definition
//  The markers are stored as a global object, Document::s_markerList
class Marker {
public:
    double m_width;   //  Can be zero, indicating the same width as the parent line
    wxColour m_color; //  Can be invalid, indicating the same color as the parent line
    wxColour m_fillColor;  //  Can be invalid, indicating no fill
    MyGraphicsPath m_path;
    bool operator==(const Marker &other) const;
    bool operator!=(const Marker &other) const { return !(*this == other); }
    json ToDict() const;
    int FromDict(json &dict);
};

//  Class for marker usage
class MarkerUse {
public:
    int index = -1;
    double scaleX = 1.0;
    double scaleY = 1.0;
    //  Comparison
    bool operator==(const MarkerUse& other) const {
        return index == other.index && scaleX == other.scaleX
            && scaleY == other.scaleY;
    }
    bool operator!=(const MarkerUse &other) const { return !(*this == other); }
    
    //  Utility functions to handle serialization/deserialization
    json ToDict(std::vector<int> &markerList) const;
    int FromDict(json &dict, const std::unordered_map<int, int> &markerMap);
};

//  Classes for modifier implementation
//  The definitions of modifiers (class ModifierDef) are managed by Document,
//  and referred as an index in the Modifier class
class ModifierPart {
public:
    MyPoint2D pos;
    double width = 0.0;
    bool fill = false;
    MyGraphicsPath path{MyPathCommandList{}};
};

class ModifierDef {
public:
    double width, height;
    std::vector<ModifierPart> parts;
    bool operator==(const ModifierDef &other) const;
    bool operator!=(const ModifierDef &other) const { return !(*this == other); }
    json ToDict() const;
    int FromDict(json &dict);
};

//  Types for showing/editing object properties
class ObjectInfo {
public:
    enum Type {
        None = 0,
        FirstInfoType = 2000,
        Id, PositionX, PositionY, Position2X, Position2Y, Label,
        Atom1, Atom2,
        Caption,
        LineWidth,
        BondStyle, BondOrder, BondAlign,
        WedgeWidth, HashSpacing, BoldWidth,
        StrokeColor, FillColor,
        Width, Height, Rotation, SkewAngle,
        StartAngle, CenterAngle,
        StartMarker, StartMarkerSX, StartMarkerSY,
        EndMarker, EndMarkerSX, EndMarkerSY,
        Scale,
        ImageWidth, ImageHeight,
        TrimX, TrimY, TrimWidth, TrimHeight,
        Comment,
        //  types for document settings
        DocInfoTypeFirst,
        DocBondLength, DocBondWidth, DocBondSpacing,
        DocMarginWidth, DocFontName, DocFontSize,
        DocWedgeWidth, DocHashSpacing, DocBoldWidth,
        DocInfoTypeEnd,
    };
    Type type = Type::None;
    std::variant<
        std::monostate,
        int,
        uint32_t,
        double,
        std::string,
        std::wstring,
        MyPoint2D,
        MarkerUse,
        ColorDesc
    > value;
    bool editable = true;
    bool multiple = false; // true when the target objects have multiple values

    static wxString NameForType(Type type)
        { return (s_nameForType.count(type) > 0 ? _(s_nameForType[type]) : wxString{}); }
private:
    static std::unordered_map<Type, wxString> s_nameForType;
};


//  Utility functions for support ApplyObjectInfo
template <typename T>
bool ApplyTypedInfo(const ObjectInfo &info,
    ObjectInfo &outInfo, T *ptr, ObjectInfo::Type type) {
    if (info.type == type) {
        if (auto p = std::get_if<T>(&info.value)) {
            if (!(*ptr == *p)) {
                outInfo.type = info.type;
                outInfo.value = *ptr;
                *ptr = *p;
            }
        }
        return true;
    } else return false;
}
inline bool ApplyDoubleInfo(const ObjectInfo &info,
    ObjectInfo &outInfo, double *ptr, ObjectInfo::Type type) {
    return ApplyTypedInfo<double>(info, outInfo, ptr, type);
}
inline bool ApplyIntInfo(const ObjectInfo &info,
    ObjectInfo &outInfo, int *ptr, ObjectInfo::Type type) {
    return ApplyTypedInfo<int>(info, outInfo, ptr, type);
}
inline bool ApplyUInt32Info(const ObjectInfo &info,
    ObjectInfo &outInfo, uint32_t *ptr, ObjectInfo::Type type) {
    return ApplyTypedInfo<uint32_t>(info, outInfo, ptr, type);
}
inline bool ApplyStringInfo(const ObjectInfo &info,
    ObjectInfo &outInfo, std::string *ptr, ObjectInfo::Type type) {
    return ApplyTypedInfo<std::string>(info, outInfo, ptr, type);
}
inline bool ApplyWstringInfo(const ObjectInfo &info,
    ObjectInfo &outInfo, std::wstring *ptr, ObjectInfo::Type type) {
    return ApplyTypedInfo<std::wstring>(info, outInfo, ptr, type);
}
inline bool ApplyPositionInfo(const ObjectInfo &info,
    ObjectInfo &outInfo, MyPoint2D *ptr,
    ObjectInfo::Type type = ObjectInfo::Type::PositionX) {
    return ApplyDoubleInfo(info, outInfo, &ptr->m_x, type) ||
        ApplyDoubleInfo(info, outInfo, &ptr->m_y,
        (ObjectInfo::Type)(type + 1));
}
inline bool ApplyColorDescInfo(const ObjectInfo &info,
    ObjectInfo &outInfo, ColorDesc *ptr, ObjectInfo::Type type) {
    return ApplyTypedInfo<ColorDesc>(info, outInfo, ptr, type);
}

//  Utility function for comparison of two weak_ptrs
template <typename T>
bool compareWeakPtr(const std::weak_ptr<T>& wp1, const std::weak_ptr<T>& wp2) {
    return !wp1.owner_before(wp2) && !wp2.owner_before(wp1);
}

//  Utility function to check presence of weak_ptr in a vector
template <typename T>
bool containsWeakPtr(const std::vector<std::weak_ptr<T>>& vec, const std::weak_ptr<T>& wp) {
    return std::any_of(vec.begin(), vec.end(), [&](const std::weak_ptr<T>& item) {
        return compareWeakPtr(item, wp);
    });
}

//  Utility function to find weak_ptr between two given iterators
template <typename InputIt, typename T>
InputIt findWeakPtr(InputIt first, InputIt last, const std::weak_ptr<T>& wp) {
    return std::find_if(first, last, [&](const std::weak_ptr<T>& item) {
        return compareWeakPtr(item, wp);
    });
}

template <typename T>
auto findWeakPtr(std::vector<std::weak_ptr<T>>& vec, const std::weak_ptr<T>& wp) {
    return findWeakPtr(vec.begin(), vec.end(), wp);
}

template <typename T>
size_t indexOfWeakPtr(std::vector<std::weak_ptr<T>>& vec, const std::weak_ptr<T>& wp) {
    auto it = findWeakPtr(vec, wp);
    return (it == vec.end() ? SIZE_MAX : it - vec.begin());
}

//  Utility function to find index in a vector
template <typename T>
size_t findIndex(const std::vector<T> &vec, const T &obj) {
    auto it = std::find(vec.begin(), vec.end(), obj);
    return (it == vec.end()) ? SIZE_MAX : (it - vec.begin());
}

//  Utility function to push item if not present
template <typename T>
void pushUnique(std::vector<T> &vec, const T &obj) {
    auto it = std::find(vec.begin(), vec.end(), obj);
    if (it == vec.end()) vec.push_back(obj);
}

//  Utility function to handle size_t index as int
inline int IndexAsInt(size_t idx) { return idx == SIZE_MAX ? -1 : (int)idx; }

//  Class to represent a parallelogram
class ParaBase {
public:
    MyPoint2D o, v1, v2;
    ParaBase() {}
    ParaBase(const MyPoint2D &_o, const MyPoint2D &_v1, const MyPoint2D &_v2)
        : o(_o), v1(_v1), v2(_v2) {}
    ParaBase(const MyRect2D &r) { SetRect(r); }
    void SetRect(const MyRect2D &r) {
        o = MyPoint2D(r.m_x, r.m_y);
        v1 = MyPoint2D(r.m_width, 0.0);
        v2 = MyPoint2D(0.0, r.m_height);
    }
    void Inset(double offset) {
        MyPoint2D d1 = (offset / v1.GetVectorLength()) * v1;
        MyPoint2D d2 = (offset / v2.GetVectorLength()) * v2;
        o += d1 + d2;
        v1 -= d1 * 2;
        v2 -= d2 * 2;
    }
    MyRect2D EnclosingRect() const {
        return MyRect2D::RectEnclosingPoints( { o, o + v1, o + v1 + v2, o + v2} );
    }
    MyPoint2D GetCenter() const {
        return o + (v1 + v2) * 0.5;
    }
    MyPoint2D PointFromInternal(const MyPoint2D &ip) const {
        return o + v1 * (ip.m_x * 0.5 + 0.5) + v2 * (ip.m_y * 0.5 + 0.5);
    }
    MyPoint2D PointToInternal(const MyPoint2D &pt) const {
        double det = CalcDet() / 2;
        if (std::abs(det) < 1e-14) return MyPoint2D::Invalid;
        MyPoint2D c = GetCenter();
        double dx = pt.m_x - c.m_x;
        double dy = pt.m_y - c.m_y;
        return MyPoint2D{
            (dx * v2.m_y - dy * v2.m_x) / det,
            (-dx * v1.m_y + dy * v1.m_x) / det
        };
    }
    double CalcDet() const {
        return (v1.m_x * v2.m_y - v2.m_x * v1.m_y);
    }
    //  Convert para to understandable parameters
    //  width: length of v1
    //  height: height of para when v1 is viewed as the base side (can be negative)
    //  rot: rotation angle (turn unit, clockwise)
    //  skew: skew angle (turn unit; 0.5 - {v1-v2 angle})
    void CalcMetrics(double *width, double *height, double *rot, double *skew) const {
        double w = v1.GetVectorLength();
        double r = std::atan2(v1.m_y, v1.m_x) / (2 * PI);
        double h = (w > 1e-14 ? v1.GetCrossProduct(v2)/w : v2.GetVectorLength());
        double s = std::atan(w > 1e-7 ? v1.GetDotProduct(v2)/(w*w) : 0.0) / (2 * PI);
        if (std::abs(s) < 1e-7) s = 0.0;
        if (width) *width = w;
        if (height) *height = h;
        if (rot) *rot = r;
        if (skew) *skew = s;
    }
    void FromMetrics(double width, double height, double rot, double skew) {
        double c = std::cos(rot * 2 * PI);
        double s = std::sin(rot * 2 * PI);
        double sk = std::tan(skew * 2 * PI);
        v1.m_x = width * c;
        v1.m_y = width * s;
        v2.m_x = sk * width * c - height * s;
        v2.m_y = sk * width * s + height * c;
    }
};

//  Classes for restoring objects after transform
using PointPair = std::pair<MyPoint2D, MyPoint2D>;
struct CArcPosInfo {
    ParaBase para;
    double angle, extend;
};
struct RectShapePosInfo {
    ParaBase para;
    double roundX, roundY;
    MyPoint2D gradientPoint1, gradientPoint2;
};
struct CurvePosInfo {
    MyGraphicsPath path;
    std::vector<bool> smooth;
    MyPoint2D gradientPoint1, gradientPoint2;
};
using PosInfo = std::variant<std::monostate, MyPoint2D, PointPair, ParaBase,
    CArcPosInfo, RectShapePosInfo, CurvePosInfo>;

//  Aliases for CObject pointers
class CObject;
using CObjPtr = std::weak_ptr<CObject>;
using CObjSPtr = std::shared_ptr<CObject>;

//  Constant colors: expressed in RGBA (low->high bytes)
inline const uint32_t g_BlackColor = 0xff000000;
inline const uint32_t g_NoColor = 0;

//  Enum to represent drawing mode: some object (like Image) may change
//  the way to draw depending on the context of drawing (screen, PDF export,
//  SVG export, etc.)
enum class DrawingMode {
    Normal = 0,
    Print,  //  Not used yet
    PDFExport,
    SVGExport,
    BitmapExport
};

//  描画対象オブジェクトの親クラス
class CObject {
    public:
    CObject() {}
    virtual ~CObject() = default;

    //  Object type
    virtual ObjectType GetType() const = 0;

    //  Serialize and deserialize
    //  This CObject must be included in objlist
    //  markerList is the list of marker indices used during the serialization
    //  markerMap is the map of marker indices;
    //  markerMap[index_in_json] = index_in_document
    virtual json ToDict(const std::vector<CObjSPtr> &objlist, IndexLists &indexLists) = 0;
    virtual int FromDict(json &dict, const std::vector<CObjSPtr> &objlist,
        const IndexMaps &indexMaps) = 0;

    //  Bounding rectangle
    virtual void UpdateBoundsForDoc(Document *doc) = 0;

    //  Draw self
    virtual void DrawForDoc(Document *doc, MyGraphicsContext *gc, MyRect2D rect, bool printing = false, bool selected = false) = 0;
    virtual void DrawSelectionMarkForDoc(Document *doc, MyGraphicsContext *gc, MyRect2D rect) = 0;
    virtual void DrawMouseMarkForDoc(Document *doc, MyGraphicsContext *gc, MyRect2D rect);

    //  Hit test
    virtual int HitTestInDoc(MyPoint2D pos, Document *doc) = 0;

    //  Transform position
    //  PosInfo is a std::variant that can hold necessary information for undoing
    virtual PosInfo TransformPositionInDoc(Document *doc, const wxAffineMatrix2D &tr) = 0;
    virtual PosInfo RestorePositionInDoc(Document *doc, const PosInfo &pos) = 0;

    //  Is object contained in polygon?
    virtual bool IsObjectContainedInPolygon(const std::vector<MyPoint2D>& points,
        wxPolygonFillMode rule = wxODDEVEN_RULE) = 0;

    //  Get and set object info
    virtual std::vector<ObjectInfo> GetObjectInfoInDoc(Document *doc) const = 0;
    virtual ObjectInfo ApplyObjectInfoInDoc(Document *doc, const ObjectInfo &info) = 0;

    //  Drawing mode setter/getter
    DrawingMode GetDrawingMode() const { return m_drawingMode; }
    void SetDrawingMode(DrawingMode mode) { m_drawingMode = mode; }

    //  Utility methods for support ApplyObjectInfoInDoc
/*    template <typename T>
    bool ApplyTypedInfoInDoc(Document *doc, const ObjectInfo &info,
        ObjectInfo &outInfo, T *ptr, ObjectInfo::Type type) {
        if (info.type == type) {
            if (auto p = std::get_if<T>(&info.value)) {
                outInfo.type = info.type;
                outInfo.value = *ptr;
                *ptr = *p;
            }
            return true;
        } else return false;
    }
    bool ApplyDoubleInfoInDoc(Document *doc, const ObjectInfo &info,
        ObjectInfo &outInfo, double *ptr, ObjectInfo::Type type) {
        return ApplyTypedInfoInDoc<double>(doc, info, outInfo, ptr, type);
    }
    bool ApplyIntInfoInDoc(Document *doc, const ObjectInfo &info,
        ObjectInfo &outInfo, int *ptr, ObjectInfo::Type type) {
        return ApplyTypedInfoInDoc<int>(doc, info, outInfo, ptr, type);
    }
    bool ApplyStringInfoInDoc(Document *doc, const ObjectInfo &info,
        ObjectInfo &outInfo, std::string *ptr, ObjectInfo::Type type) {
        return ApplyTypedInfoInDoc<std::string>(doc, info, outInfo, ptr, type);
    }
    bool ApplyWstringInfoInDoc(Document *doc, const ObjectInfo &info,
        ObjectInfo &outInfo, std::wstring *ptr, ObjectInfo::Type type) {
        return ApplyTypedInfoInDoc<std::wstring>(doc, info, outInfo, ptr, type);
    }
    bool ApplyPositionInfoInDoc(Document *doc, const ObjectInfo &info,
        ObjectInfo &outInfo, MyPoint2D *ptr,
        ObjectInfo::Type type = ObjectInfo::Type::PositionX) {
        return ApplyDoubleInfoInDoc(doc, info, outInfo, &ptr->m_x, type) ||
            ApplyDoubleInfoInDoc(doc, info, outInfo, &ptr->m_y,
            (ObjectInfo::Type)(type + 1));
    }
*/
    bool ApplyCommentInfo(const ObjectInfo &info,
        ObjectInfo &outInfo) {
        return ApplyStringInfo(info, outInfo, &m_comment,
            ObjectInfo::Type::Comment);
    }

    //  For debug
    virtual std::string DumpForDoc(Document *doc) = 0;

    //  Utility function: calculate marker path from the endpoint and vector
    void CalcMarkerPathForDoc(Document *doc, MyGraphicsPath &path,
        const MarkerUse &marker, double width, const MyPoint2D &pos, const MyPoint2D &vec);
    //  Overload: calc pos and vec from the given graphics path and call the above version
    void CalcMarkerPathForDoc(Document *doc, MyGraphicsPath &path,
        const MarkerUse &marker, double width, const MyGraphicsPath &linePath, bool useStartPoint);
    
    //  Utility function for gradient fill color
    //  Update gradient points: should be called after editing
    void UpdateGradientPointsFromColorDesc(const MyGraphicsPath &path,
        const ColorDesc &fillColor,
        MyPoint2D &point1, MyPoint2D &point2);
    //  Update fill color from the gradient points: should be called
    //  after coordinate transformation
    void UpdateColorDescFromGradientPoints(const MyGraphicsPath &path,
        ColorDesc &fillColor,
        const MyPoint2D &point1, const MyPoint2D &point2);

    //  Bounds
    //  m_bounds and m_mouseBounds may contain multiple polygons,
    //  separated by MyPoint2D::Invalid.
    std::vector<MyPoint2D> m_bounds;
    ParaBase m_boundPara;       //  Parallelogram enclosing the object
    std::vector<MyPoint2D> m_mouseBounds;
    MyRect2D m_mouseBoundRect;  //  Rectangle (with sides parallel to the xy axes)

    //  Cached graphic path. Used in Curve and RectShape
    MyGraphicsPath m_path;

    //  Comment string: not used in drawing, but stored in the file
    std::string m_comment;

    //  Drawing mode
    DrawingMode m_drawingMode = DrawingMode::Normal;
};
