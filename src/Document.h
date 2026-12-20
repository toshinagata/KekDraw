#pragma once

#include <vector>
#include <memory>

#include <wx/geometry.h>
#include <wx/font.h>
#include <wx/print.h>

#include "UndoManager.h"
#include "CObject.h"
#include "Bond.h"
#include "Atom.h"
#include "MyStyledTextEdit.h"
#include "Controller.h"
#include "ToolSet.h"

class DocumentSettings {
public:
    double bondLength = 15.0;
    double bondWidth = 0.6;
    double bondSpacing = -0.18;
    double marginWidth = 2.0;
    std::string labelFontName = ".";  //  "." is the default font
    double labelFontSize = 10.0;
    double wedgeWidth = 3.0;
    double hashSpacing = 2.5;
    double boldWidth = 3.0;
    
    bool fixedLength = true;
    bool fixedAngle = true;
    // The drawable page is the paper area inside the uniform print margins.
    int paperId = wxPAPER_A4;
    int orientation = wxPORTRAIT;
    double pageMargin = 42.5; // points
    wxSize paperSize = { 595, 842 }; // points, stored in portrait orientation
    wxSize pageSize = { 510, 756 };
    double scale = 2.0;

    json ToDict() const;
    int FromDict(const json& dict);
};

enum ExportType {
    NoExportType,
    PDF,
    SVG,
    PNG,
    JPEG
};

//  Used for exporting image files: map of {string: binary_data}
using BinaryMap = std::unordered_map<
    std::string,
    std::vector<uint8_t>>;

using ExportDataType = std::variant<
    std::monostate,
    std::string,
    std::vector<uint8_t>,
    std::pair<std::string, BinaryMap>>;

class Document {
public:
    Document(wxString name = "");

    void MakeTop(bool showAndRaise = false);
    UndoManager &GetUndoManager() { return m_undoManager; }
    DocumentSettings &GetSettings() { return m_settings; }

    void InitializeMarkerList();
    void InitializeModifierList();

    bool SaveToPath(const wxString &path);
    bool LoadFromPath(const wxString &path);

    void ShowModifiedState();

    //  If this document is modify, ask the user to save it, and if the user canceled
    // then return false. If this document is not modified, or the user agreed to save
    // and successfully saved, then return true.
    //  If canVeto is false, then the user cannot cancel, only can save or discard changes.
    bool CanClose(bool canVeto);

    //  Editing methods
    void CreateAnAtom(MyPoint2D pos, std::wstring label = L"");
    void CreateABond(CObjPtr atom1, CObjPtr atom2);
    void InsertAnObjectAtIndex(const CObjSPtr obj, size_t index, bool withUndo = true);
    void RemoveAnObjectAtIndex(size_t index, bool withUndo = true);
    void InsertObjectsAtIndices(const std::vector<CObjSPtr> &objs,
        const std::vector<size_t> &indices);
    void RemoveObjectsAtIndices(const std::vector<size_t> &indices);
    void ModifyAtomPositions(const std::vector<CObjPtr> &atoms,
        const std::vector<MyPoint2D> &poslist);
    void TransformPositionsOfObjects(const std::vector<CObjPtr> &objs,
        const wxAffineMatrix2D &tr, std::vector<PosInfo> *oposlist = nullptr);
    void RestorePositionsOfObjects(const std::vector<CObjPtr> &objs,
        const std::vector<PosInfo> &poslist, std::vector<PosInfo> *oposlist = nullptr);

    std::vector<CObjSPtr> FindBondsIncludingAtoms(std::vector<CObjPtr> atoms,
        std::optional<std::vector<CObjPtr>> ignore = std::nullopt);
    CObjSPtr FindBondBetweenAtoms(CObjPtr atom1, CObjPtr atom2,
        std::optional<std::vector<CObjPtr>> ignore = std::nullopt);

    void ChangeLabelOfAtom(CObjPtr atom, const MyStyledText &styledLabel);
    void ChangeCaption(CObjPtr caption, const MyStyledText &styledText);
    void ApplyTextAttrToObject(CObjPtr obj, const MyTextAttr &attr);

    void ModifyBondAttributes(CObjPtr bond, const BondAttr &attr);
    BondAttr::Align GuessDoubleBondAlignment(CObjPtr a1, CObjPtr a2);
    void SwapBondTerminalAtoms(CObjPtr bond);
    void SetImageTrimForUndo(CObjPtr imageObj, double x, double y, double width, double height);

    void ApplyObjectInfo(const ObjectInfo &info);

    void RecalcSelectionRect();
    void ChangeSelection(std::vector<CObjPtr> sel);
    void UpdateObjects(std::optional<std::vector<CObjPtr>> objects = std::nullopt);

    void ReorderObjects(std::vector<size_t> newOrder);

    wxString GetDefaultFontName()
        { return wxString::FromUTF8(m_settings.labelFontName); }

    //  Export method
    ExportDataType ExportDataForObjects(ExportType type,
        std::optional<std::vector<CObjPtr>> objects = std::nullopt,
        std::optional<MyRect2D> boundingBoxOverride = std::nullopt,
        bool separateImages = false);
    //std::string SVGForObjects(std::optional<std::vector<CObjPtr>> objects = std::nullopt);

    //  Utility method
    size_t IndexOfObject(const CObject* cptr) const {
        if (!cptr) return SIZE_MAX;
        auto it = std::find_if(m_objects.begin(), m_objects.end(),
            [&cptr](const CObjSPtr& p) { return p.get() == cptr; });
        return (it == m_objects.end()) ? SIZE_MAX : (it - m_objects.begin());
    }
    CObjSPtr FindObject(const CObject* cptr) const {
        size_t idx = IndexOfObject(cptr);
        return (idx == SIZE_MAX ? CObjSPtr{} : m_objects[idx]);
    }
    
    static std::shared_ptr<Document> GetNth(size_t n);
    static std::shared_ptr<Document> Top();

    //  Serialize
    static json ToDict(const std::vector<CObjSPtr>& objlist);
    static std::string ToJSONString(const std::vector<CObjSPtr>& objlist);
    //  Deserialize
    static int FromDict(json &dict, std::vector<CObjSPtr>& outObjects);
    static int FromJSONString(const std::string& jsonStr, std::vector<CObjSPtr>& outObjects);

    //  Marker management
    static int IndexOfMarker(const Marker &marker);
    static const Marker *MarkerForIndex(int index);
    static int NumberOfMarkers() { return s_markerList.size(); }

    //  Modifier management
    static int IndexOfModifier(const ModifierDef &modifierDef);
    static const ModifierDef *ModifierForIndex(int index);
    static int NumberOfModifiers() { return s_modifierList.size(); }

    wxString m_name;
    wxString m_filePath;
    bool m_isDirty = false;
    UndoManager m_undoManager;
    DocumentSettings m_settings;
    std::vector<CObjSPtr> m_objects;
    std::vector<CObjPtr> m_selection;
    ParaBase m_selectionPara;        //  Parallelogram enclosing the selection
    MyRect2D m_selectionBoundRect;   //  Rectangle to redraw selection
    std::unique_ptr<Controller> m_controller;  //  Document owns Controller

    //  Callback to get the document default font
    DefaultFontCallback m_defaultFontCallback = nullptr;

    static inline int s_untitledCount = 0;
    static inline std::vector<std::shared_ptr<Document>> s_doclist;
    static inline std::vector<Marker> s_markerList;
    static inline std::vector<ModifierDef> s_modifierList;
};

