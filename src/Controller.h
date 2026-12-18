#pragma once

#include <wx/graphics.h>
#include <unordered_map>
#include <vector>
#include <memory>
#include <string>
#include <utility>
#include <algorithm>

#include "MyBitmapButton.h"
#include "MyOwnerDrawnComboBox.h"
#include "CObject.h"
#include "MyStyledTextEdit.h"
#include "MyApp.h"

class Document;
class Canvas;
class ToolSet;
class InfoNotebook;

enum {
    LASSO_ID, BOND_ID, WEDGED_BOND_ID, HASHED_BOND_ID, 
    BOLD_BOND_ID, BROKEN_BOND_ID,
    LABEL_ID, MODIFIER_ID, RING_ID, ARROW_ID, ARC_ID, RECTSHAPE_ID, CURVE_ID,
    CAPTION_ID, ERASER_ID,
    LOCK_LENGTH_ID, LOCK_ANGLE_ID,
    FONTNAME_ID, FONTSIZE_ID, TEXTCOLOR_ID, BOLD_ID, ITALIC_ID,
    SUPERSCRIPT_ID, SUBSCRIPT_ID,
    SCALE_ID,
    ARROW_BOTH_ID, ARROW_LEFT_ID, ARROW_RIGHT_ID, ARROW_2WAY_ID,
    ARC60_ID, ARC90_ID, ARC120_ID, ARC180_ID,
    ARCD60_ID, ARCD90_ID, ARCD120_ID, ARCD180_ID,
    ARCH60_ID, ARCH90_ID, ARCH120_ID, ARCH180_ID,
    ARCHD60_ID, ARCHD90_ID, ARCHD120_ID, ARCHD180_ID,
    RING3_ID, RING4_ID, RING5_ID, RING6_ID, RING7_ID, RING8_ID,
    LONEPAIR_ID, RADICAL_ID, ANION_ID, CATION_ID, RANION_ID, RCATION_ID,
    RECTANGLE_IMAGE_ID, ELLIPSE_IMAGE_ID,
    ID_NONE = -1
};

enum {
    COPY_AS_SVG_MENU_ID = APPID_HIGHEST + 1,
    COPY_AS_PDF_MENU_ID,
    COPY_AS_PNG_JPEG_MENU_ID,
    COPY_AS_MENU_ID,
    EXPORT_AS_PDF_MENU_ID,
    EXPORT_AS_SVG_MENU_ID,
    EXPORT_AS_PNG_JPEG_MENU_ID,
    EXPORT_AS_MENU_ID,
    ALIGNLEFT_MENU_ID,
    ALIGNRIGHT_MENU_ID,
    ALIGNCENTER_MENU_ID,
    STACKABOVE_MENU_ID,
    STACKBELOW_MENU_ID,
    BRING_TO_FRONT_MENU_ID,
    SEND_TO_BACK_MENU_ID,
    ZOOM_IN_MENU_ID,
    ZOOM_OUT_MENU_ID,
    INSERT_IMAGE_MENU_ID,
    TRIM_IMAGE_MENU_ID
};

class ImageTrimToolSet;

//  Return type for FindObjectAtPos: { shared_ptr to object, HitTest value }
using FindResult = std::pair<CObjSPtr, int>;

class Controller : public wxEvtHandler
{
public:
    Controller(wxString title, Document* doc);
    virtual ~Controller();
    wxMenuBar* CreateMenuBar();

    FindResult FindObjectAtPos(const MyPoint2D &pos, ObjectType type = ObjectType::Unknown, const std::vector<CObjSPtr> &ignore = {});
    FindResult FindAtomAtPos(const MyPoint2D &pos, const std::vector<CObjSPtr> &ignore = {});
    FindResult FindBondAtPos(const MyPoint2D &pos, const std::vector<CObjSPtr> &ignore = {});

    ToolSet *CurrentToolSet() { return m_toolSet; }

    //  List of fonts currently in use
    struct FontRecord {
        wxString name;      //  Face name
        bool isAvailable = false;  //  Is it available in current system?
        bool inUse = false; //  Is this facename used in specified objects?
    };

    //  Text attribute tools
    void UpdateInstalledFontList();
    void SetFontToolsEnabled(bool enabled = true);
    void UpdateFontToolsForAttribute(const MyTextAttr &attr);
    void UpdateFontRecords(
        std::optional<std::vector<CObjPtr>> objects = std::nullopt);

    
    //  Event Handlers
    void OnButtonPressed(wxCommandEvent& event);
    void OnChooseFontName(wxCommandEvent& event);
    void OnChooseFontSize(wxCommandEvent& event);
    void OnTextColorButton(wxCommandEvent& event);
    void OnChooseScale(wxCommandEvent& event);
    void OnCharHook(wxKeyEvent& event);
    void OnZoomIn(wxCommandEvent& event);
    void OnZoomOut(wxCommandEvent& event);
    void OnSave(wxCommandEvent& event);
    void OnSaveAs(wxCommandEvent& event);
    void OnPageSetup(wxCommandEvent& event);
    void OnPrint(wxCommandEvent& event);
    bool SaveDocument();
    void OnClose(wxCommandEvent& event);
    void OnWindowCloseButton(wxCloseEvent &event);
    void OnFrameDestroyed(wxWindowDestroyEvent &event);
    void OnUndo(wxCommandEvent &event);
    void OnRedo(wxCommandEvent& event);
    void OnUpdateUI(wxUpdateUIEvent& event);
    void OnIdle(wxIdleEvent& event);
    void OnActivate(wxActivateEvent& event);

    void OnCut(wxCommandEvent &event);
    void OnCopy(wxCommandEvent &event);
    void OnPaste(wxCommandEvent &event);
    void OnClear(wxCommandEvent &event);
    void HandleCopy(bool putToClipboard, bool doClear);
    bool AskExportSettings(int flags = 0);
    void OnCopyAsSVG(wxCommandEvent &event);
    void OnCopyAsPDF(wxCommandEvent &event);
    void OnCopyAsBitmap(wxCommandEvent &event);
    void OnExportAsPDF(wxCommandEvent &event);
    void OnExportAsSVG(wxCommandEvent &event);
    void OnExportAsBitmap(wxCommandEvent &event);
    void OnSelectAll(wxCommandEvent &event);
    void OnInsertImage(wxCommandEvent& event);
    void OnTrimImage(wxCommandEvent& event);
    void OnFinishImageTrim(wxCommandEvent& event);
    void OnCancelImageTrim(wxCommandEvent& event);
    bool ImportImageFromFile(const wxString& path,
        std::optional<MyPoint2D> center = std::nullopt);
    bool ImportImageFromClipboard();
    void FinishImageTrim(bool accept);

    void OnAlignText(wxCommandEvent &event);

    void OnFrontBack(wxCommandEvent &event);

    void SetNeedsDisplay(wxRect2DDouble rect = {0, 0, 0, 0});

    //  Notify from Document that the selection has changed,
    //  and Controller::OnIdle() will update GUI controls
    void SetSelectionHasChanged(bool hasChanged)
        { m_selectionHasChanged = hasChanged; }
    void SetDeferUpdateObjectInfo(bool defer)
        { m_deferUpdateObjectInfo = defer; }
    void OnSelectionChanged();


    //  Update the InfoNotebook
    void UpdateObjectInfo(bool valueOnly);

    //  Member variables

    //  A raw pointer; since Controller is created exclusively from Document and
    //  is deleted by the destructor of Document, Controller will see its parent
    //  document alive during its lifetime.
    Document* m_doc;

    wxFrame* m_frame;
    Canvas* m_canvas;

    std::unordered_map<int, MyBitmapToggleButton*> m_buttons;
    std::unordered_map<int, wxControl*> m_tools; // Common base for bitmap buttons and combo boxes

    wxPanel *m_infoPanel;
    InfoNotebook *m_infoNotebook;

    std::vector<FontRecord> m_fontRecords;

    static wxString g_defaultFontDescriptiveName;
    static std::vector<wxString> g_installedFontNames;

private:

    std::vector<wxString> m_fontSizeChoices;
    int m_fontSizeCurrentChoice;

    wxPoint m_dragStartPos;
    bool m_hasDragStartPos = false;

    bool m_selectionHasChanged = false;
    bool m_textLabelSelected = false;
    bool m_captionSelected = false;
    bool m_deferUpdateObjectInfo = false;

    std::unique_ptr<ImageTrimToolSet> m_imageTrimTool;
    ToolSet* m_savedToolSet = nullptr;
    
    std::unordered_map<int, std::unique_ptr<ToolSet>> m_toolSetTable;
    ToolSet* m_toolSet = nullptr;

    bool m_isClosing = false;  //  Flag to avoid reentrance of the close handler

    bool SaveDocumentToPath(const wxString& path);
    bool LoadDocumentFromPath(const wxString& path);
    void RestoreFocusAfterToolbarSelection();
    void ExportToFile(int formatId);
    void ApplyScale(double scale);
    void ZoomByStep(bool zoomIn);

    //  Static methods
    static void InitImages();

    //  Static members
    static std::unordered_map<int, wxBitmap> s_images;
    static constexpr long TOGGLEBUTTON_STYLE = 0; // 適切なスタイル値
    static wxIconBundle s_icons;
};
