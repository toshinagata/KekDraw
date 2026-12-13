#include "Controller.h"
#include "Document.h"
#include "DocumentManager.h"
#include "Canvas.h"
#include "ToolSet.h"
#include "BondToolSet.h"
#include "LabelToolSet.h"
#include "ModifierToolSet.h"
#include "LassoToolSet.h"
#include "RingToolSet.h"
#include "LineToolSet.h"
#include "ArcToolSet.h"
#include "RectShapeToolSet.h"
#include "CurveToolSet.h"
#include "CaptionToolSet.h"
#include "EraserToolSet.h"
#include "Image.h"
#include "ImageTrimToolSet.h"
#include "ImageExportSettings.h"
#include "InfoNotebook.h"
#include "MyColorDialog.h"
#include "DocumentPrintout.h"
#include "MyApp.h"

#include <wx/wx.h>
#include <wx/intl.h>
#include <wx/fontenum.h>
#include <wx/arrstr.h>
#include <wx/msgdlg.h>
#include <wx/filedlg.h>
#include <wx/choicdlg.h>
#include <wx/file.h>
#include <wx/mstream.h>
#include <wx/filename.h>
#include <wx/clipbrd.h>
#include <wx/dataobj.h>
#include <wx/accel.h>
#include <wx/valnum.h>
#include <wx/valgen.h>
#include <wx/printdlg.h>
#include <wx/clrpicker.h>
#include <wx/webview.h>
#include <wx/webview.h>

#include <algorithm>
#include <cmath>
#include <string>

wxString Controller::g_defaultFontDescriptiveName;
std::vector<wxString> Controller::g_installedFontNames;

std::unordered_map<int, wxBitmap> Controller::s_images;

//  Clipboard identifier
const wxString KekDraw_Application_ID = "application/x-kekdraw-appdata-json";

void Controller::InitImages()
{
    // Note: Be sure to call wxInitAllImageHandlers() in OnInit()
    wxString dir = MyApp::GetResourceDir() + "/images/";

    s_images[LASSO_ID]       = wxBitmap(dir + "lasso.png", wxBITMAP_TYPE_PNG);
    s_images[BOND_ID]        = wxBitmap(dir + "bond.png", wxBITMAP_TYPE_PNG);
    s_images[WEDGED_BOND_ID] = wxBitmap(dir + "wedged_bond.png", wxBITMAP_TYPE_PNG);
    s_images[HASHED_BOND_ID] = wxBitmap(dir + "hashed_bond.png", wxBITMAP_TYPE_PNG);
    s_images[BOLD_BOND_ID]   = wxBitmap(dir + "bold_bond.png", wxBITMAP_TYPE_PNG);
    s_images[BROKEN_BOND_ID] = wxBitmap(dir + "broken_bond.png", wxBITMAP_TYPE_PNG);
    s_images[LABEL_ID]       = wxBitmap(dir + "label.png", wxBITMAP_TYPE_PNG);
    s_images[CAPTION_ID]     = wxBitmap(dir + "caption.png", wxBITMAP_TYPE_PNG);
    s_images[ERASER_ID]      = wxBitmap(dir + "eraser.png", wxBITMAP_TYPE_PNG);
    s_images[CURVE_ID]       = wxBitmap(dir + "curve.png", wxBITMAP_TYPE_PNG);
    s_images[LOCK_LENGTH_ID] = wxBitmap(dir + "lock_length.png", wxBITMAP_TYPE_PNG);
    s_images[LOCK_ANGLE_ID]  = wxBitmap(dir + "lock_angle.png", wxBITMAP_TYPE_PNG);
    s_images[BOLD_ID]        = wxBitmap(dir + "bold.png", wxBITMAP_TYPE_PNG);
    s_images[ITALIC_ID]      = wxBitmap(dir + "italic.png", wxBITMAP_TYPE_PNG);
    s_images[SUPERSCRIPT_ID] = wxBitmap(dir + "superscript.png", wxBITMAP_TYPE_PNG);
    s_images[SUBSCRIPT_ID]   = wxBitmap(dir + "subscript.png", wxBITMAP_TYPE_PNG);
    s_images[ARROW_BOTH_ID]  = wxBitmap(dir + "arrow.png", wxBITMAP_TYPE_PNG);
    s_images[ARROW_LEFT_ID]  = wxBitmap(dir + "arrow_left.png", wxBITMAP_TYPE_PNG);
    s_images[ARROW_RIGHT_ID] = wxBitmap(dir + "arrow_right.png", wxBITMAP_TYPE_PNG);
    s_images[ARROW_2WAY_ID]  = wxBitmap(dir + "arrow_2way.png", wxBITMAP_TYPE_PNG);
    s_images[ARC60_ID]       = wxBitmap(dir + "arcarrow60.png", wxBITMAP_TYPE_PNG);
    s_images[ARC90_ID]       = wxBitmap(dir + "arcarrow90.png", wxBITMAP_TYPE_PNG);
    s_images[ARC120_ID]      = wxBitmap(dir + "arcarrow120.png", wxBITMAP_TYPE_PNG);
    s_images[ARC180_ID]      = wxBitmap(dir + "arcarrow180.png", wxBITMAP_TYPE_PNG);
    s_images[ARCD60_ID]      = wxBitmap(dir + "arcarrow60down.png", wxBITMAP_TYPE_PNG);
    s_images[ARCD90_ID]      = wxBitmap(dir + "arcarrow90down.png", wxBITMAP_TYPE_PNG);
    s_images[ARCD120_ID]     = wxBitmap(dir + "arcarrow120down.png", wxBITMAP_TYPE_PNG);
    s_images[ARCD180_ID]     = wxBitmap(dir + "arcarrow180down.png", wxBITMAP_TYPE_PNG);
    s_images[ARCH60_ID]      = wxBitmap(dir + "archalfarrow60.png", wxBITMAP_TYPE_PNG);
    s_images[ARCH90_ID]      = wxBitmap(dir + "archalfarrow90.png", wxBITMAP_TYPE_PNG);
    s_images[ARCH120_ID]     = wxBitmap(dir + "archalfarrow120.png", wxBITMAP_TYPE_PNG);
    s_images[ARCH180_ID]     = wxBitmap(dir + "archalfarrow180.png", wxBITMAP_TYPE_PNG);
    s_images[ARCHD60_ID]     = wxBitmap(dir + "archalfarrow60down.png", wxBITMAP_TYPE_PNG);
    s_images[ARCHD90_ID]     = wxBitmap(dir + "archalfarrow90down.png", wxBITMAP_TYPE_PNG);
    s_images[ARCHD120_ID]    = wxBitmap(dir + "archalfarrow120down.png", wxBITMAP_TYPE_PNG);
    s_images[ARCHD180_ID]    = wxBitmap(dir + "archalfarrow180down.png", wxBITMAP_TYPE_PNG);
    s_images[RING3_ID]       = wxBitmap(dir + "ring3.png", wxBITMAP_TYPE_PNG);
    s_images[RING4_ID]       = wxBitmap(dir + "ring4.png", wxBITMAP_TYPE_PNG);
    s_images[RING5_ID]       = wxBitmap(dir + "ring5.png", wxBITMAP_TYPE_PNG);
    s_images[RING6_ID]       = wxBitmap(dir + "ring6.png", wxBITMAP_TYPE_PNG);
    s_images[RING7_ID]       = wxBitmap(dir + "ring7.png", wxBITMAP_TYPE_PNG);
    s_images[RING8_ID]       = wxBitmap(dir + "ring8.png", wxBITMAP_TYPE_PNG);
    s_images[LONEPAIR_ID]    = wxBitmap(dir + "lonepair.png", wxBITMAP_TYPE_PNG);
    s_images[RADICAL_ID]     = wxBitmap(dir + "radical.png", wxBITMAP_TYPE_PNG);
    s_images[ANION_ID]       = wxBitmap(dir + "anion.png", wxBITMAP_TYPE_PNG);
    s_images[CATION_ID]      = wxBitmap(dir + "cation.png", wxBITMAP_TYPE_PNG);
    s_images[RANION_ID]      = wxBitmap(dir + "radical_anion.png", wxBITMAP_TYPE_PNG);
    s_images[RCATION_ID]     = wxBitmap(dir + "radical_cation.png", wxBITMAP_TYPE_PNG);

    auto makeShapeIcon = [](bool ellipse) {
        //  We need template wxImage and use of wxGraphicsContext
        //  to handle transparent color correctly
        wxImage transparentImage(24, 24);
        transparentImage.InitAlpha();
        memset(transparentImage.GetAlpha(), 0, 24 * 24);
        wxBitmap bitmap(transparentImage, 32);
        wxMemoryDC dc(bitmap);
        std::unique_ptr<wxGraphicsContext> gc(wxGraphicsContext::Create(dc));
        if (gc) {
            gc->SetPen(wxPen(*wxBLACK, 2));
            gc->SetBrush(*wxTRANSPARENT_BRUSH);
            if (ellipse)
                gc->DrawEllipse(4, 4, 16, 16);
            else
                gc->DrawRectangle(3, 5, 18, 14);
        }
        dc.SelectObject(wxNullBitmap);
        return bitmap;
    };
    s_images[RECTANGLE_IMAGE_ID] = makeShapeIcon(false);
    s_images[ELLIPSE_IMAGE_ID] = makeShapeIcon(true);
/*    wxBitmap curveIcon(24, 24, 32);
    {
        wxMemoryDC dc(curveIcon);
        dc.SetBackground(wxTransparentColour);
        dc.Clear();
        dc.SetPen(wxPen(*wxBLACK, 2));
        const wxPoint points[] = {{3, 19}, {6, 8}, {11, 5}, {15, 8}, {18, 19}, {21, 19}};
        dc.DrawLines(static_cast<int>(std::size(points)), points);
        dc.SelectObject(wxNullBitmap);
    }
    s_images[CURVE_ID] = curveIcon; */
}

void Controller::UpdateInstalledFontList()
{
    std::vector<wxString> list;
    wxArrayString allFonts = wxFontEnumerator::GetFacenames();
    for (const auto& f : allFonts) {
        if (wxFontEnumerator::IsValidFacename(f) && !f.StartsWith(".")) {
            list.push_back(f);
        }
    }
    g_installedFontNames = std::move(list);
}

Controller::Controller(wxString title, Document* doc)
    : m_doc(doc), m_frame(nullptr), m_canvas(nullptr), m_fontSizeCurrentChoice(-1)
{
    if (s_images.size() == 0) {
        InitImages();
    }
    if (g_defaultFontDescriptiveName == "") {
        g_defaultFontDescriptiveName = "Default ("
            + MyTextAttr::AmendFaceName(".") + ")";
    }
    UpdateInstalledFontList();

    DocumentSettings &settings = doc->GetSettings();

    // Create the main frame
    wxSize frameSize{700, 756};
    m_frame = new wxFrame(nullptr, wxID_ANY, title, wxDefaultPosition, frameSize, 
                          wxDEFAULT_FRAME_STYLE | wxFULL_REPAINT_ON_RESIZE);
    m_frame->SetSize(m_frame->FromDIP(frameSize));

    // Sizers
    auto* sizer0 = new wxBoxSizer(wxVERTICAL);   // top_toolbar + bottom_panel
    auto* sizer1 = new wxBoxSizer(wxHORIZONTAL); // left_column + canvas + info_panel
    auto* sizer2 = new wxBoxSizer(wxVERTICAL);   // left_column
    auto* sizer3 = new wxBoxSizer(wxHORIZONTAL); // top_toolbar

    // Initialize tool actions
    m_toolSetTable[LASSO_ID]   = std::make_unique<LassoToolSet>(m_doc);
    m_toolSetTable[BOND_ID]    = std::make_unique<BondToolSet>(m_doc);
    m_toolSetTable[WEDGED_BOND_ID] = std::make_unique<BondToolSet>(m_doc);
    if (auto tp = dynamic_cast<BondToolSet *>(m_toolSetTable[WEDGED_BOND_ID].get()))
        tp->m_style = BondStyle::Wedged;
    m_toolSetTable[HASHED_BOND_ID] = std::make_unique<BondToolSet>(m_doc);
    if (auto tp = dynamic_cast<BondToolSet *>(m_toolSetTable[HASHED_BOND_ID].get()))
        tp->m_style = BondStyle::Hashed;
    m_toolSetTable[BOLD_BOND_ID] = std::make_unique<BondToolSet>(m_doc);
    if (auto tp = dynamic_cast<BondToolSet *>(m_toolSetTable[BOLD_BOND_ID].get()))
        tp->m_style = BondStyle::Bold;
    m_toolSetTable[BROKEN_BOND_ID] = std::make_unique<BondToolSet>(m_doc);
    if (auto tp = dynamic_cast<BondToolSet *>(m_toolSetTable[BROKEN_BOND_ID].get()))
        tp->m_style = BondStyle::Broken;
    m_toolSetTable[LABEL_ID]   = std::make_unique<LabelToolSet>(m_doc);
    m_toolSetTable[MODIFIER_ID] = std::make_unique<ModifierToolSet>(m_doc);
    m_toolSetTable[RING_ID]    = std::make_unique<RingToolSet>(m_doc);
    m_toolSetTable[ARROW_ID]   = std::make_unique<LineToolSet>(m_doc);
    m_toolSetTable[ARC_ID]     = std::make_unique<ArcToolSet>(m_doc);
    m_toolSetTable[RECTSHAPE_ID] = std::make_unique<RectShapeToolSet>(m_doc);
    m_toolSetTable[CURVE_ID] = std::make_unique<CurveToolSet>(m_doc);
    m_toolSetTable[CAPTION_ID] = std::make_unique<CaptionToolSet>(m_doc);
    m_toolSetTable[ERASER_ID]  = std::make_unique<EraserToolSet>(m_doc);

    // Left-side tool box (leftPanel, sizer2)
    auto leftPanel = new wxPanel(m_frame, wxID_ANY);

    std::vector<int> leftButtonIds = {
        LASSO_ID, ERASER_ID, 
        BOND_ID, WEDGED_BOND_ID, HASHED_BOND_ID,
        BOLD_BOND_ID, BROKEN_BOND_ID,
        RING_ID, LABEL_ID, MODIFIER_ID, CAPTION_ID, 
        ARROW_ID, ARC_ID, RECTSHAPE_ID, CURVE_ID, 
        ID_NONE,
        LOCK_LENGTH_ID, LOCK_ANGLE_ID };
    
    for (int id : leftButtonIds) {
        if (id == ID_NONE) {
            sizer2->AddSpacer(m_frame->FromDIP(14));
        } else {
            //  Buttons with popup tools
            MyBitmapToggleButton *btn = nullptr;
            if (id == MODIFIER_ID) {
                std::vector<wxBitmap> images = {
                    s_images[LONEPAIR_ID], s_images[RADICAL_ID],
                    s_images[ANION_ID], s_images[CATION_ID],
                    s_images[RANION_ID], s_images[RCATION_ID] };
                btn = new MyBitmapPopupButton(leftPanel, id, images,
                    wxDefaultPosition, m_frame->FromDIP(wxSize(28, 28)),
                    MyBitmapPopupButton::PopupSide::Right,
                    TOGGLEBUTTON_STYLE);
                static_cast<MyBitmapPopupButton *>(btn)->SetRowsAndColumns(3, 2);
            } else if (id == RING_ID) {
                std::vector<wxBitmap> images = {
                    s_images[RING3_ID], s_images[RING4_ID],
                    s_images[RING5_ID], s_images[RING6_ID],
                    s_images[RING7_ID], s_images[RING8_ID] };
                btn = new MyBitmapPopupButton(leftPanel, id, images,
                    wxDefaultPosition, m_frame->FromDIP(wxSize(28, 28)),
                    MyBitmapPopupButton::PopupSide::Right,
                    TOGGLEBUTTON_STYLE);
                static_cast<MyBitmapPopupButton *>(btn)->SetRowsAndColumns(3, 2);
                static_cast<MyBitmapPopupButton *>(btn)->SetIndexValue(3);
                m_toolSetTable[RING_ID]->SetIndexValueFromPopup(3);
            } else if (id == ARROW_ID) {
                std::vector<wxBitmap> images = {
                    s_images[ARROW_BOTH_ID], s_images[ARROW_LEFT_ID],
                    s_images[ARROW_RIGHT_ID], s_images[ARROW_2WAY_ID]
                 };
                btn = new MyBitmapPopupButton(leftPanel, id, images,
                    wxDefaultPosition, m_frame->FromDIP(wxSize(28, 28)),
                    MyBitmapPopupButton::PopupSide::Right,
                    TOGGLEBUTTON_STYLE);
                static_cast<MyBitmapPopupButton *>(btn)->SetIndexValue(0);
                m_toolSetTable[ARROW_ID]->SetIndexValueFromPopup(0);
            } else if (id == ARC_ID) {
                std::vector<wxBitmap> images = {
                    s_images[ARC60_ID], s_images[ARCD60_ID],
                    s_images[ARCH60_ID], s_images[ARCHD60_ID],
                    s_images[ARC90_ID], s_images[ARCD90_ID],
                    s_images[ARCH90_ID], s_images[ARCHD90_ID],
                    s_images[ARC120_ID], s_images[ARCD120_ID],
                    s_images[ARCH120_ID], s_images[ARCHD120_ID],
                    s_images[ARC180_ID], s_images[ARCD180_ID],
                    s_images[ARCH180_ID], s_images[ARCHD180_ID]
                 };
                btn = new MyBitmapPopupButton(leftPanel, id, images,
                    wxDefaultPosition, m_frame->FromDIP(wxSize(28, 28)),
                    MyBitmapPopupButton::PopupSide::Right,
                    TOGGLEBUTTON_STYLE);
                static_cast<MyBitmapPopupButton *>(btn)->SetRowsAndColumns(4, 4);
                static_cast<MyBitmapPopupButton *>(btn)->SetIndexValue(4);
                m_toolSetTable[ARC_ID]->SetIndexValueFromPopup(4);
            } else if (id == RECTSHAPE_ID) {
                std::vector<wxBitmap> images = {
                    s_images[RECTANGLE_IMAGE_ID], s_images[ELLIPSE_IMAGE_ID]
                };
                btn = new MyBitmapPopupButton(leftPanel, id, images,
                    wxDefaultPosition, m_frame->FromDIP(wxSize(28, 28)),
                    MyBitmapPopupButton::PopupSide::Right,
                    TOGGLEBUTTON_STYLE);
                static_cast<MyBitmapPopupButton *>(btn)->SetRowsAndColumns(1, 2);
                m_toolSetTable[RECTSHAPE_ID]->SetIndexValueFromPopup(0);
            } else {
                btn = new MyBitmapToggleButton(leftPanel, id, s_images[id],
                    wxDefaultPosition, m_frame->FromDIP(wxSize(28, 28)), TOGGLEBUTTON_STYLE);
            }
            
            btn->Bind(wxEVT_TOGGLEBUTTON, &Controller::OnButtonPressed, this, id);
            
            sizer2->Add(btn, wxSizerFlags(0).Expand().Border(wxALL, 0));
            m_buttons[id] = btn;
        }
    }

    //  Set initial state of buttons
    m_buttons[LOCK_LENGTH_ID]->SetValue(settings.fixedLength);
    m_buttons[LOCK_ANGLE_ID]->SetValue(settings.fixedAngle);
    m_buttons[BOND_ID]->SetValue(true);
    static_cast<MyBitmapPopupButton *>(m_buttons[ARC_ID])->SetIndexValue(4);

    leftPanel->SetSizer(sizer2);
    sizer1->Add(leftPanel, wxSizerFlags(0).Expand().Border(wxALL, 0));

    //  Create the main canvas
    m_canvas = new Canvas(m_frame, settings.pageSize, this);
    sizer1->Add(m_canvas, wxSizerFlags(1).Expand());

    //  Create the information panel
    m_infoPanel = new wxPanel(m_frame, wxID_ANY, wxDefaultPosition, wxSize(m_frame->FromDIP(200), -1));
    m_infoNotebook = new InfoNotebook(this);
    m_infoPanel->Bind(wxEVT_PAINT, [this](wxPaintEvent&){
        wxPaintDC dc(this->m_infoPanel);
        auto s = this->m_infoPanel->GetSize();
        dc.SetPen(*wxLIGHT_GREY_PEN);
        dc.DrawLine(0, 0, s.GetWidth() - 1, 0);
    });

    sizer1->Add(m_infoPanel, wxSizerFlags(0).Expand());

    //  Top-side tool box (topPanel, sizer3)
    auto topPanel = new wxPanel(m_frame, wxID_ANY);
    std::vector<int> toolbarIds = {
        FONTNAME_ID, FONTSIZE_ID, TEXTCOLOR_ID, BOLD_ID, ITALIC_ID,
        SUPERSCRIPT_ID, SUBSCRIPT_ID,
        ID_NONE, SCALE_ID };
    
    for (int id : toolbarIds) {
        if (id == ID_NONE) {
            sizer3->AddSpacer(m_frame->FromDIP(24));
        } else if (id == FONTNAME_ID) {
            auto& flist = g_installedFontNames;
            auto* choice = new MyOwnerDrawnComboBox(topPanel, id, wxDefaultPosition, 
                m_frame->FromDIP(wxSize(160, 28)));
            choice->Bind(wxEVT_COMBOBOX, &Controller::OnChooseFontName, this);
            choice->Enable(false);
            sizer3->Add(choice, wxSizerFlags(0).Expand().Border(wxALL, 0));
            m_tools[id] = choice;

        } else if (id == FONTSIZE_ID) {
            m_fontSizeChoices = { "8", "9", "10", "11", "12", "14", "16", "18", "24", "32", "48", "--", "Others..." };
            const wxString currentSize = wxString::Format("%g", settings.labelFontSize);
            m_fontSizeChoices.push_back(currentSize);
            m_fontSizeCurrentChoice = std::distance(m_fontSizeChoices.begin(),
                std::find(m_fontSizeChoices.begin(), m_fontSizeChoices.end(), currentSize));
            // Convert to wxArrayString for use in wxOwnerDrawnComboBox
            wxArrayString wxChoices;
            for (const auto& s : m_fontSizeChoices) {
                //  Add items before separators
                if (s == "--")
                    break;
                wxChoices.Add(s);
            }
            auto* choice = new MyOwnerDrawnComboBox(topPanel, id, wxDefaultPosition,
                m_frame->FromDIP(wxSize(80, 28)), wxChoices);
            choice->AppendSeparator();
            choice->Append(*(m_fontSizeChoices.end() - 2));  //  Others
            choice->Append(*(m_fontSizeChoices.end() - 1));  //  Current size
            choice->SetSelection(m_fontSizeCurrentChoice);
            choice->Bind(wxEVT_COMBOBOX, &Controller::OnChooseFontSize, this);
            choice->Enable(false);
            sizer3->Add(choice, wxSizerFlags(0).Expand().Border(wxALL, 0));
            m_tools[id] = choice;

        } else if (id == TEXTCOLOR_ID) {
            auto btn = new MyColorButton(topPanel, id, *wxBLACK, wxDefaultPosition,
                m_frame->FromDIP(wxSize(28, 28)));
            btn->Bind(wxEVT_BUTTON, &Controller::OnTextColorButton, this, id);
            btn->Enable(false);
            sizer3->Add(btn, wxSizerFlags(0).Expand().Border(wxALL, 0));
            m_tools[id] = btn;

        } else if (id == SCALE_ID) {
            std::vector<int> scaleChoices = {
                10, 25, 50, 75, 100, 125, 150, 200, 500, 750, 1000, 1500, 2000
            };
            wxArrayString choices;
            for (const auto& s : scaleChoices) {
                //  Add items before separators
                choices.Add(wxString::Format("%d%%", s));
            }
            auto* choice = new MyOwnerDrawnComboBox(topPanel, id, wxDefaultPosition,
                m_frame->FromDIP(wxSize(80, 28)), choices);
            choice->AppendSeparator();
            choice->Append("Others...");
            wxString current = wxString::Format("%d%%", (int)(settings.scale * 100));
            choice->Append(current);
            choice->SetStringSelection(current);
            choice->Bind(wxEVT_COMBOBOX, &Controller::OnChooseScale, this);
            choice->Enable(true);
            sizer3->Add(choice, wxSizerFlags(0).Expand().Border(wxALL, 0));
            m_tools[id] = choice;

        } else {
            auto* btn = new MyBitmapToggleButton(topPanel, id, s_images[id], wxDefaultPosition,
                m_frame->FromDIP(wxSize(28, 28)), TOGGLEBUTTON_STYLE);
            btn->Bind(wxEVT_TOGGLEBUTTON, &Controller::OnButtonPressed, this, id);
            btn->Enable(false);
            sizer3->Add(btn, wxSizerFlags(0).Expand().Border(wxALL, 0));
            m_tools[id] = btn;
        }
    }

    //  Layout
    topPanel->SetSizer(sizer3);
    sizer0->Add(topPanel, wxSizerFlags(0).Expand().Border(wxALL, 0));
    sizer0->Add(sizer1, wxSizerFlags(1).Expand().Border(wxALL, 0));
    m_frame->SetSizer(sizer0);

    //  Bind frame-related events
    auto& manager = DocumentManager::Get();
    m_frame->Bind(wxEVT_MENU, &DocumentManager::OnNewDocument, &manager, wxID_NEW);
    m_frame->Bind(wxEVT_MENU, &DocumentManager::OnOpenDocument, &manager, wxID_OPEN);
    m_frame->Bind(wxEVT_MENU, &Controller::OnSave, this, wxID_SAVE);
    m_frame->Bind(wxEVT_MENU, &Controller::OnSaveAs, this, wxID_SAVEAS);
    m_frame->Bind(wxEVT_MENU, &Controller::OnExportAsBitmap, this, EXPORT_AS_PNG_JPEG_MENU_ID);
    m_frame->Bind(wxEVT_MENU, &Controller::OnExportAsPDF, this, EXPORT_AS_PDF_MENU_ID);
    m_frame->Bind(wxEVT_MENU, &Controller::OnExportAsSVG, this, EXPORT_AS_SVG_MENU_ID);
    m_frame->Bind(wxEVT_MENU, &Controller::OnPageSetup, this, wxID_PAGE_SETUP);
    m_frame->Bind(wxEVT_MENU, &Controller::OnPrint, this, wxID_PRINT);
    m_frame->Bind(wxEVT_MENU, &Controller::OnClose, this, wxID_CLOSE);
    m_frame->Bind(wxEVT_MENU, &Controller::OnUndo, this, wxID_UNDO);
    m_frame->Bind(wxEVT_MENU, &Controller::OnRedo, this, wxID_REDO);
    m_frame->Bind(wxEVT_MENU, &Controller::OnCut, this, wxID_CUT);
    m_frame->Bind(wxEVT_MENU, &Controller::OnCopy, this, wxID_COPY);
    m_frame->Bind(wxEVT_MENU, &Controller::OnCopyAsSVG, this, COPY_AS_SVG_MENU_ID);
    m_frame->Bind(wxEVT_MENU, &Controller::OnCopyAsPDF, this, COPY_AS_PDF_MENU_ID);
    m_frame->Bind(wxEVT_MENU, &Controller::OnCopyAsBitmap, this, COPY_AS_PNG_JPEG_MENU_ID);
    m_frame->Bind(wxEVT_MENU, &Controller::OnPaste, this, wxID_PASTE);
    m_frame->Bind(wxEVT_MENU, &Controller::OnClear, this, wxID_CLEAR);
    m_frame->Bind(wxEVT_MENU, &Controller::OnSelectAll, this, wxID_SELECTALL);
    m_frame->Bind(wxEVT_MENU, &Controller::OnAlignText, this, ALIGNLEFT_MENU_ID, STACKBELOW_MENU_ID);
    m_frame->Bind(wxEVT_MENU, &Controller::OnZoomIn, this, ZOOM_IN_MENU_ID);
    m_frame->Bind(wxEVT_MENU, &Controller::OnZoomOut, this, ZOOM_OUT_MENU_ID);
    m_frame->Bind(wxEVT_MENU, &Controller::OnFrontBack, this, BRING_TO_FRONT_MENU_ID, SEND_TO_BACK_MENU_ID);
    m_frame->Bind(wxEVT_MENU, &Controller::OnInsertImage, this, INSERT_IMAGE_MENU_ID);
    m_frame->Bind(wxEVT_MENU, &Controller::OnTrimImage, this, TRIM_IMAGE_MENU_ID);
    m_frame->Bind(wxEVT_MENU, &Controller::OnOpenOnlineDocument, this, OPEN_ONLINE_DOCUMENT_MENU_ID);

    m_frame->Bind(wxEVT_UPDATE_UI, &Controller::OnUpdateUI, this);
    m_frame->Bind(wxEVT_CHAR_HOOK, &Controller::OnCharHook, this);
    m_frame->Bind(wxEVT_IDLE, &Controller::OnIdle, this);
    m_frame->Bind(wxEVT_ACTIVATE, &Controller::OnActivate, this);
    m_frame->Bind(wxEVT_CLOSE_WINDOW, &Controller::OnWindowCloseButton, this);
    m_frame->Bind(wxEVT_DESTROY, &Controller::OnFrameDestroyed, this);

    m_toolSet = m_toolSetTable[BOND_ID].get();
    m_toolSet->Activate();

    // Set up canvas and tools according to the settings
    m_canvas->m_pageRect = wxRect(0, 0, 
        settings.pageSize.GetWidth(), settings.pageSize.GetHeight());
    m_canvas->SetScale(settings.scale);
    m_buttons[LOCK_LENGTH_ID]->SetValue(settings.fixedLength);
    m_buttons[LOCK_ANGLE_ID]->SetValue(settings.fixedAngle);

    m_frame->Layout();
    SetNeedsDisplay({});

    //  Create menu bar and attach it to the main frame
    this->CreateMenuBar();
    m_frame->Show(true);

    //  Scan the existing objects and update font menu
    m_fontRecords.push_back({g_defaultFontDescriptiveName, true, false});
    UpdateFontRecords();
    MyTextAttr attr = MyTextAttr::GetDefaultTextAttr();
    attr.SetFontFaceName(settings.labelFontName);
    attr.SetFractionalPointSize(settings.labelFontSize);
    UpdateFontToolsForAttribute(attr);
    SetFontToolsEnabled(false);

    //  Build the document settings tab
    std::vector<ObjectInfo> infoList;
    /*    DocBondLength, DocBondWidth, DocBondSpacing,
    DocMarginWidth, DocFontName, DocFontSize,
    DocWedgeWidth, DocHashSpacing, DocBoldWidth */
    infoList.push_back(ObjectInfo{ObjectInfo::Type::DocBondLength, settings.bondLength});
    infoList.push_back(ObjectInfo{ObjectInfo::Type::DocBondWidth, settings.bondWidth});
    infoList.push_back(ObjectInfo{ObjectInfo::Type::DocBondSpacing, settings.bondSpacing});
    infoList.push_back(ObjectInfo{ObjectInfo::Type::DocMarginWidth, settings.marginWidth});
    infoList.push_back(ObjectInfo{ObjectInfo::Type::DocFontName, settings.labelFontName});
    infoList.push_back(ObjectInfo{ObjectInfo::Type::DocFontSize, settings.labelFontSize});
    infoList.push_back(ObjectInfo{ObjectInfo::Type::DocWedgeWidth, settings.wedgeWidth});
    infoList.push_back(ObjectInfo{ObjectInfo::Type::DocHashSpacing, settings.hashSpacing});
    infoList.push_back(ObjectInfo{ObjectInfo::Type::DocBoldWidth, settings.boldWidth});
    m_infoNotebook->ReloadPage(infoList, true);
}

Controller::~Controller() = default;

wxMenuBar* Controller::CreateMenuBar()
{
    auto* fileMenu = new wxMenu();
    fileMenu->Append(wxID_NEW, _("&New\tCTRL+N"), _("Create a new document"));
    fileMenu->Append(wxID_OPEN, _("&Open...\tCTRL+O"), _("Open a document"));
    fileMenu->Append(wxID_SAVE, _("&Save\tCTRL+S"), _("Save this document"));
    fileMenu->Append(wxID_SAVEAS, _("Save &As..."), _("Save this document under a new name"));
    fileMenu->AppendSeparator();
    auto* exportMenu = new wxMenu();
    exportMenu->Append(EXPORT_AS_PNG_JPEG_MENU_ID, _("PNG/JPEG..."), _("Export the document as PNG or JPEG"));
    exportMenu->Append(EXPORT_AS_PDF_MENU_ID, _("PDF..."), _("Export the document as PDF"));
    exportMenu->Append(EXPORT_AS_SVG_MENU_ID, _("SVG..."), _("Export the document as SVG"));
    fileMenu->AppendSubMenu(exportMenu, _("E&xport"), _("Export the document"));
    fileMenu->AppendSeparator();
    fileMenu->Append(wxID_PAGE_SETUP, _("Page Set&up..."), _("Set paper size, orientation and margins"));
    fileMenu->Append(wxID_PRINT, _("&Print...\tCTRL+P"), _("Print this document"));
    fileMenu->AppendSeparator();
    fileMenu->Append(wxID_CLOSE, _("&Close\tCTRL+W"), _("Close this window"));
    fileMenu->Append(wxID_EXIT,  _("E&xit"),            _("Terminate this program"));

    auto* menubar = new wxMenuBar();
    menubar->Append(fileMenu, _("&File"));

    auto* editMenu = new wxMenu();
    editMenu->Append(wxID_UNDO, _("&Undo\tCTRL+Z"), _("Undo last action"));
    editMenu->Append(wxID_REDO, _("&Redo\tCTRL+Y"), _("Redo last undone action"));
    editMenu->AppendSeparator();
    editMenu->Append(wxID_CUT, _("Cut\tCTRL+X"), _("Cut selection and move to clipboard"));
    editMenu->Append(wxID_COPY, _("Copy\tCTRL+C"), _("Copy selection to clipboard"));
    auto* copyAsMenu = new wxMenu();
    copyAsMenu->Append(COPY_AS_PNG_JPEG_MENU_ID, _("PNG/JPEG..."), _("Copy selection as PNG or JPEG"));
    copyAsMenu->Append(COPY_AS_PDF_MENU_ID, _("PDF"), _("Copy selection as PDF"));
    copyAsMenu->Append(COPY_AS_SVG_MENU_ID, _("SVG"), _("Copy selection as SVG"));
    wxMenuItem *copyAsMenuItem = new wxMenuItem(editMenu, COPY_AS_MENU_ID,
        _("Copy &As"), _("Copy selection in another format"),
        wxITEM_NORMAL, copyAsMenu);
    editMenu->Append(copyAsMenuItem);
    editMenu->Append(wxID_PASTE, _("Paste\tCTRL+V"), _("Paste clipboard content"));
    editMenu->Append(wxID_CLEAR, _("Clear"), _("Clear selection"));
    editMenu->AppendSeparator();
    editMenu->Append(wxID_SELECTALL, _("Select All\tCtrl+A"), _("Select all"));

    menubar->Append(editMenu, _("&Edit"));

    auto* objectMenu = new wxMenu();
    objectMenu->Append(INSERT_IMAGE_MENU_ID, _("Insert image..."), _("Insert an image file"));
    objectMenu->Append(TRIM_IMAGE_MENU_ID, _("Trim image..."), _("Adjust the visible crop of the selected image"));
    objectMenu->AppendSeparator();
    objectMenu->Append(BRING_TO_FRONT_MENU_ID, _("Bring to Front\tShift+Ctrl+F"), _("Bring selected objects to front"));
    objectMenu->Append(SEND_TO_BACK_MENU_ID, _("Send to Back\tShift+Ctrl+B"), _("Send selected objects to back"));

    menubar->Append(objectMenu, _("&Object"));

    auto* textMenu = new wxMenu();
    textMenu->Append(ALIGNLEFT_MENU_ID, _("Align Left"), _("Align label/text to left"));
    textMenu->Append(ALIGNRIGHT_MENU_ID, _("Align Right"), _("Align label/text to right"));
    textMenu->Append(ALIGNCENTER_MENU_ID, _("Align Center"), _("Align label/text to center"));
    textMenu->Append(STACKABOVE_MENU_ID, _("Stack Above"), _("Stack label to above"));
    textMenu->Append(STACKBELOW_MENU_ID, _("Stack Below"), _("Stack label to below"));

    menubar->Append(textMenu, _("&Text"));

    auto* viewMenu = new wxMenu();
    auto* zoomInItem = viewMenu->Append(ZOOM_IN_MENU_ID, _("Zoom In"));
    zoomInItem->SetAccel(new wxAcceleratorEntry(wxACCEL_CMD, '+', ZOOM_IN_MENU_ID, zoomInItem));
    auto* zoomOutItem = viewMenu->Append(ZOOM_OUT_MENU_ID, _("Zoom Out"));
    zoomOutItem->SetAccel(new wxAcceleratorEntry(wxACCEL_CMD, '-', ZOOM_OUT_MENU_ID, zoomOutItem));
    menubar->Append(viewMenu, _("&View"));

    auto* helpMenu = new wxMenu();
    helpMenu->Append(OPEN_ONLINE_DOCUMENT_MENU_ID, _("Open &Online Document"), _("Open the KekDraw online document"));
    helpMenu->AppendSeparator();
    helpMenu->Append(wxID_ABOUT, _("&About This Program"), _("About this program"));
    menubar->Append(helpMenu, _("&Help"));

    m_frame->SetMenuBar(menubar);

    return menubar;
}

//  Enable/disable the font tools
void Controller::SetFontToolsEnabled(bool enabled)
{
    std::vector<int> fontToolIDs = {
        FONTNAME_ID, FONTSIZE_ID, TEXTCOLOR_ID, BOLD_ID, ITALIC_ID, SUPERSCRIPT_ID, SUBSCRIPT_ID };
    for (int id: fontToolIDs) {
        wxWindow* ctrl = wxWindow::FindWindowById(id, m_frame);
        if (ctrl) {
            ctrl->Enable(enabled);
        }
    }
}

void Controller::UpdateFontToolsForAttribute(const MyTextAttr &attr)
{
    auto fname = attr.GetFontFaceName();
    auto fsize = wxString::Format("%g", attr.GetFractionalPointSize());
    auto fweight = attr.GetFontWeight();
    auto fstyle = attr.GetFontStyle();
    auto feffect = attr.GetTextEffects();
    auto choice = dynamic_cast<MyOwnerDrawnComboBox *>(m_tools[FONTNAME_ID]);
    if (choice) {
        int idx;
        if (fname == ".") {
            idx = 0;
        } else {
            idx = choice->FindString(fname);
        }
        choice->SetSelection(idx);
    }
    choice = dynamic_cast<MyOwnerDrawnComboBox *>(m_tools[FONTSIZE_ID]);
    if (choice) {
        auto idx = choice->FindString(fsize);
        if (idx == wxNOT_FOUND) {
            auto separator = choice->GetCount();
            for (unsigned int item = 0; item < choice->GetCount(); ++item) {
                if (choice->IsSeparator(static_cast<int>(item))) {
                    separator = item;
                    break;
                }
            }
            idx = choice->Insert(fsize, static_cast<unsigned int>(separator));
            m_fontSizeChoices.insert(m_fontSizeChoices.begin() + separator, fsize);
        }
        m_fontSizeCurrentChoice = idx;
        choice->SetSelection(idx);
        choice->SetMarkedItems({idx});
    }
    bool sel = (fweight > wxFONTWEIGHT_NORMAL ? true : false);
    auto button = dynamic_cast<MyBitmapToggleButton *>(m_tools[BOLD_ID]);
    if (button)
        button->SetValue(sel);
    sel = (fstyle == wxFONTSTYLE_ITALIC ? true : false);
    button = dynamic_cast<MyBitmapToggleButton *>(m_tools[ITALIC_ID]);
    if (button)
        button->SetValue(sel);
    sel = ((feffect & wxTEXT_ATTR_EFFECT_SUPERSCRIPT) ? true : false);
    button = dynamic_cast<MyBitmapToggleButton *>(m_tools[SUPERSCRIPT_ID]);
    if (button)
        button->SetValue(sel);
    sel = ((feffect & wxTEXT_ATTR_EFFECT_SUBSCRIPT) ? true : false);
    button = dynamic_cast<MyBitmapToggleButton *>(m_tools[SUBSCRIPT_ID]);
    if (button)
        button->SetValue(sel);    
}

void Controller::UpdateFontRecords(std::optional<std::vector<CObjPtr>> objects)
{
    auto updateFontForObject = [this](CObjSPtr o) {
        MyStyledText *text = nullptr;
        auto type = o->GetType();
        if (type == ObjectType::Caption)
            text = &(static_cast<Caption *>(o.get())->m_styledText);
        else if (type == ObjectType::Atom)
            text = &(static_cast<Atom *>(o.get())->m_styledLabel);
        else return;
        int len = text->m_content.size();
        for (int idx = 0; idx < len; ) {
            auto atrange = text->AttrForPos(idx);
            auto faceName = atrange.attr.GetFontFaceName();
            if (faceName == "." && m_doc)
                faceName = m_doc->GetDefaultFontName();
            if (faceName == ".")
                faceName = g_defaultFontDescriptiveName;
            for (int j = 0; j <= m_fontRecords.size(); j++) {
                if (j == m_fontRecords.size()) {
                    //  Register the faceName
                    bool isAvailable = faceName == g_defaultFontDescriptiveName ||
                        wxFontEnumerator::IsValidFacename(faceName);
                    m_fontRecords.push_back({faceName, isAvailable, true});
                    break;
                }
                if (m_fontRecords[j].name == faceName) {
                    m_fontRecords[j].inUse = true;
                    break;
                }
            }
            idx = atrange.end;
        }
    };
    //  Clear all in-use flags
    for (auto& fr: m_fontRecords) {
        fr.inUse = false;
    }
    if (objects.has_value()) {
        for (auto &obj: objects.value()) {
            if (auto sobj = obj.lock()) {
                updateFontForObject(sobj);
            }
        }
    } else if (m_doc) {
        for (auto& sobj : m_doc->m_objects) {
            updateFontForObject(sobj);
        }
    }
    auto *choice = dynamic_cast<MyOwnerDrawnComboBox *>(m_tools[FONTNAME_ID]);
    if (choice) {
        const int selectedIndex = choice->GetSelection();
        const auto selectedItem = selectedIndex == wxNOT_FOUND
            ? wxString() : choice->GetString(static_cast<unsigned int>(selectedIndex));
        choice->Clear();
        for (auto fr: m_fontRecords) {
            const int item = choice->Append(fr.name);
            choice->SetItemItalic(item, !fr.isAvailable);
        }
        choice->AppendSeparator();
        for (auto name: g_installedFontNames) {
            choice->Append(name);
        }
        choice->SetSelection(choice->FindString(selectedItem));
    }
}

// 1. 基底の検索メソッド
// ignoreに指定されたオブジェクトをスキップし、特定のObjectTypeに絞り込んで検索します
FindResult Controller::FindObjectAtPos(const MyPoint2D& pos,
    ObjectType type, 
    const std::vector<std::shared_ptr<CObject>>& ignore)
{
    for (int i = m_doc->m_objects.size() - 1; i >= 0; i--) {
        auto &obj = m_doc->m_objects[i];
        
        // 1. タイプ指定がある場合、一致しなければスキップ
        if (type != ObjectType::Unknown && obj->GetType() != type) {
            continue;
        }

        // 2. ignore リストに含まれている場合はスキップ
        auto it = std::find(ignore.begin(), ignore.end(), obj);
        if (it != ignore.end()) {
            continue;
        }

        // 3. 当たり判定（HitTestInDoc は 0 でノーヒット、非ゼロでヒットを返す仕様）
        int hitResult = obj->HitTestInDoc(pos, m_doc);
        if (hitResult != 0) {
            return { obj, hitResult }; // C++17の構造化バインディングに対応するペアを返す
        }
    }

    // 見つからなかった場合は nullptr と 0 を返す
    return { nullptr, 0 };
}

// 2. Atom（原子）の検索メソッド
//  Calling convention:
// auto [atom, hitCode] = FindAtomAtPos(mousePos, ignoreList);
// if (atom != nullptr) {
//    auto concreteAtom = std::static_pointer_cast<Atom>(atom);
//    /* Do something with concreteAtom and hitCode */
// }
FindResult Controller::FindAtomAtPos(const MyPoint2D& pos, 
                                      const std::vector<std::shared_ptr<CObject>>& ignore)
{
    return FindObjectAtPos(pos, ObjectType::Atom, ignore);
}

// 3. Bond（結合）の検索メソッド
FindResult Controller::FindBondAtPos(const MyPoint2D& pos, 
                                      const std::vector<std::shared_ptr<CObject>>& ignore)
{
    return FindObjectAtPos(pos, ObjectType::Bond, ignore);
}

void Controller::OnButtonPressed(wxCommandEvent& event)
{
    if (m_canvas)
        m_canvas->SetFocus();
    int id = event.GetId();
    auto& settings = m_doc->GetSettings();

    // 1. 排他制御を行うツールIDのリスト (C++17 std::vector と std::find を利用)
    const std::vector<int> tools = {
        LASSO_ID, BOND_ID, WEDGED_BOND_ID, HASHED_BOND_ID, BOLD_BOND_ID, BROKEN_BOND_ID, 
        LABEL_ID, MODIFIER_ID, RING_ID, ARROW_ID, ARC_ID, RECTSHAPE_ID, CURVE_ID,
        CAPTION_ID, ERASER_ID };
    
    auto it = std::find(tools.begin(), tools.end(), id);
    if (it != tools.end()) {
        // 対象のトグルボタンを取得
        auto* currentBtn = m_buttons[id];
        //  If imageTrimToolSet is active, then force finishing it
        //  (the original toolset will be restored)
        if (m_imageTrimTool) {
            FinishImageTrim(true);
        }
        //  popupButton will be nullptr for non-selectable tools
        auto* popupButton = dynamic_cast<MyBitmapPopupButton*>(currentBtn);
        if (!currentBtn->GetValue()) {
            //  This tool is already ON
            if (popupButton && m_toolSet) {
                int indexValue = popupButton->GetIndexValue();
                m_toolSet->SetIndexValueFromPopup(indexValue);
            }
            currentBtn->SetValue(true);
            return;
        }
        if (m_toolSet) {
            m_toolSet->CleanUp();
        }
        for (int id2 : tools) {
            if (id != id2) {
                m_buttons[id2]->SetValue(false);
            }
        }
        if (m_toolSetTable.find(id) != m_toolSetTable.end()) {
            m_toolSet = m_toolSetTable[id].get();
        } else {
            m_toolSet = nullptr;
        }
        //  Setting for selectable tools
        if (popupButton && m_toolSet) {
            int indexValue = popupButton->GetIndexValue();
            m_toolSet->SetIndexValueFromPopup(indexValue);
        }
        if (m_toolSet) {
            m_toolSet->Activate();
        }
        // Keep the visual toggle state in sync with the active tool. This is
        // especially important for newly registered tools, whose event path
        // may not share the popup-tool selection handling above.
        currentBtn->SetValue(true);
        //  Redraw all canvas
        SetNeedsDisplay();
    }
    // 2. 長さ・角度ロックボタンの処理
    else if (id == LOCK_LENGTH_ID) {
        auto* btn = dynamic_cast<MyBitmapToggleButton*>(event.GetEventObject());
        if (!btn)
            return;
        settings.fixedLength = btn->GetValue();
    }
    else if (id == LOCK_ANGLE_ID) {
        auto* btn = dynamic_cast<MyBitmapToggleButton*>(event.GetEventObject());
        if (!btn)
            return;
        settings.fixedAngle = btn->GetValue();
    }
    // 3. フォント属性（太字・斜体など）ボタンの処理
    else if (id == BOLD_ID || id == ITALIC_ID || id == SUPERSCRIPT_ID || id == SUBSCRIPT_ID) {
        //  If we are editing text, then let the toolset handle this event
        auto* btn = dynamic_cast<MyBitmapToggleButton *>(event.GetEventObject());
        if (!btn)
            return;
        bool pressed = btn->GetValue();
        MyTextAttr attr;
        attr.SetFlags(0);
        if (id == BOLD_ID) {
            attr.SetFlags(wxTEXT_ATTR_FONT_WEIGHT);
            attr.SetFontWeight(pressed ? wxFONTWEIGHT_BOLD : wxFONTWEIGHT_NORMAL);
        } else if (id == ITALIC_ID) {
            attr.SetFlags(wxTEXT_ATTR_FONT_ITALIC);
            attr.SetFontStyle(pressed ? wxFONTSTYLE_ITALIC : wxFONTSTYLE_NORMAL);
        } else if (id == SUPERSCRIPT_ID) {
            attr.SetFlags(wxTEXT_ATTR_EFFECTS);
            attr.SetTextEffectFlags(wxTEXT_ATTR_EFFECT_SUPERSCRIPT);
            attr.SetTextEffects(pressed ? wxTEXT_ATTR_EFFECT_SUPERSCRIPT : wxTEXT_ATTR_EFFECT_NONE);
        } else if (id == SUBSCRIPT_ID) {
            attr.SetFlags(wxTEXT_ATTR_EFFECTS);
            attr.SetTextEffectFlags(wxTEXT_ATTR_EFFECT_SUBSCRIPT);
            attr.SetTextEffects(pressed ? wxTEXT_ATTR_EFFECT_SUBSCRIPT : wxTEXT_ATTR_EFFECT_NONE);
        } else return;
        if (m_toolSet && m_toolSet->EditingText()) {
            m_toolSet->SetTextAttribute(attr);
            return;
        } else {
            for (auto obj: m_doc->m_selection) {
                m_doc->ApplyTextAttrToObject(obj, attr);
            }
        }
    }
}

void Controller::OnChooseFontName(wxCommandEvent& event)
{
    auto menu = dynamic_cast<MyOwnerDrawnComboBox *>(m_tools[FONTNAME_ID]);
    if (!menu)
        return;
    RestoreFocusAfterToolbarSelection();
    if (menu->IsSeparator(event.GetInt())) {
        menu->RestoreLastValidSelection();
        return;
    }
    MyTextAttr attr;
    attr.SetFlags(wxTEXT_ATTR_FONT_FACE);
    const int selection = menu->GetSelection();
    if (menu->IsSeparator(selection)) {
        menu->RestoreLastValidSelection();
        return;
    }
    if (selection == wxNOT_FOUND)
        return;
    wxString facename;
    if (selection == 0)
        facename = ".";  //  Document default font
    else {
        facename = menu->GetString(static_cast<unsigned int>(selection));
        if (facename == "")
            return;
    }
    attr.SetFontFaceName(facename);
    if (m_toolSet && m_toolSet->EditingText()) {
        m_toolSet->SetTextAttribute(attr);
        return;
    } else {
        for (auto obj: m_doc->m_selection) {
            m_doc->ApplyTextAttrToObject(obj, attr);
        }
    }
}

void Controller::OnChooseFontSize(wxCommandEvent& event)
{
    auto menu = dynamic_cast<MyOwnerDrawnComboBox*>(m_tools[FONTSIZE_ID]);
    if (!menu) return;
    RestoreFocusAfterToolbarSelection();

    int c = menu->GetSelection();
    if (menu->IsSeparator(event.GetInt())) {
        menu->RestoreLastValidSelection();
        return;
    }
    
    double fsize = -1;
    if (menu->IsSeparator(c)) {
        menu->RestoreLastValidSelection();
        return;
    } else {
        wxString s = "";
        
        //  "Other..." was selected: prompt user input
        if (c != wxNOT_FOUND && c == menu->GetCount() - 2) {
            s = wxGetTextFromUser(
                _("Enter font size (1.0-128.0):"),
                _("Enter Font Size"),
                m_fontSizeCurrentChoice >= 0 &&
                    !menu->IsSeparator(m_fontSizeCurrentChoice) &&
                    static_cast<unsigned int>(m_fontSizeCurrentChoice) < menu->GetCount()
                    ? menu->GetString(static_cast<unsigned int>(m_fontSizeCurrentChoice))
                    : wxString("12"),
                m_frame
            );
        } else {
            if (c == wxNOT_FOUND)
                return;
            s = menu->GetString(static_cast<unsigned int>(c));
        }

        if (!s.IsEmpty()) {
            try {
                // 文字列を double に変換 (std::stod)
                double parsedSize = std::stod(s.ToStdString());
                // Replace the current fontsize (= the last item)
                if (parsedSize >= 1.0 && parsedSize <= 128.0) {
                    auto count = menu->GetCount();
                    s = wxString::Format("%g", parsedSize);
                    //  Replace the last menu item with the current size
                    menu->Delete(count - 1);
                    menu->Insert(s, count - 1);
                    *(m_fontSizeChoices.end() - 1) = s;
                    int idx = menu->FindString(s);
                    m_fontSizeCurrentChoice = idx;
                    fsize = parsedSize; // 有効な値を代入
                }
            } catch (const std::exception&) {
                // 数字以外の文字列が入力された場合のパースエラー対策
                fsize = -1;
            }
        }
        
        // 最終的な選択状態をUIに反映
        menu->SetSelection(m_fontSizeCurrentChoice);
        if (m_fontSizeCurrentChoice != wxNOT_FOUND)
            menu->SetMarkedItems({m_fontSizeCurrentChoice});
    }

    if (fsize < 0)
        return;
    
    //  Create MyTextAttr for applying the font size
    MyTextAttr attr;
    attr.SetFlags(wxTEXT_ATTR_FONT_POINT_SIZE);
    attr.SetFractionalPointSize(fsize);

    //  Apply the font size
    if (m_toolSet && m_toolSet->EditingText()) {
        m_toolSet->SetTextAttribute(attr);
        return;
    } else {
        for (auto obj: m_doc->m_selection) {
            m_doc->ApplyTextAttrToObject(obj, attr);
        }
    }
}

void Controller::OnTextColorButton(wxCommandEvent &event)
{
    auto btn = dynamic_cast<MyColorButton*>(m_tools[TEXTCOLOR_ID]);
    if (!btn) return;
    RestoreFocusAfterToolbarSelection();

    //  Open color dialog
    //  Note: we do not handle real-time change of the selected color
    auto colorDialog = new MyColorDialog(m_frame, g_BlackColor);
    auto ret = colorDialog->ShowModal();
    if (!ret) {
        //  Do I need to Destroy() colorDialog here?
        return;
    }
    wxColour newColor;
    newColor.SetRGBA(colorDialog->GetSingleColor());
    btn->SetColor(newColor);

    //  Create MyTextAttr for applying the font size
    MyTextAttr attr;
    attr.SetFlags(wxTEXT_ATTR_TEXT_COLOUR);
    attr.SetTextColour(newColor);

    //  Apply the text color
    if (m_toolSet && m_toolSet->EditingText()) {
        m_toolSet->SetTextAttribute(attr);
        return;
    } else {
        //  Not only text color, but also stroke color of other selected objects
        ObjectInfo info{ ObjectInfo::Type::StrokeColor, newColor.GetRGBA()};
        m_doc->ApplyObjectInfo(info);
        //for (auto obj: m_doc->m_selection) {
        //    m_doc->ApplyTextAttrToObject(obj, attr);
        //}
    }
}

void Controller::OnChooseScale(wxCommandEvent& event)
{
    auto menu = dynamic_cast<MyOwnerDrawnComboBox*>(m_tools[SCALE_ID]);
    if (!menu)
        return;
    RestoreFocusAfterToolbarSelection();
    int c = menu->GetSelection();
    if (c == wxNOT_FOUND)
        return;
    if (menu->IsSeparator(event.GetInt())) {
        menu->RestoreLastValidSelection();
        return;
    }
    if (!m_canvas)
        return;
    wxString s;
    double currentScaleDIP = m_canvas->m_scaleDIP;
    wxString currentScaleStr = wxString::Format("%d", (int)(currentScaleDIP * 100));
    double newScale;
    //  "Other..." was selected: prompt user input
    if (c != wxNOT_FOUND && c == menu->GetCount() - 2) {
        s = wxGetTextFromUser(
            _("Enter scale (10-5000):"),
            _("Enter Scale"),
            currentScaleStr,
            m_frame
        );
        if (s.IsEmpty())
            return;
        if (!s.ToDouble(&newScale))
            return;
        if (newScale < 10 || newScale > 5000)
            return;
    } else {
        if (c == wxNOT_FOUND)
            return;
        s = menu->GetString(static_cast<unsigned int>(c));
        s.RemoveLast();  //  Remove last "%"
        if (!s.ToDouble(&newScale))
            return; //  Should not happen
    }
    ApplyScale(newScale / 100.0);
}

void Controller::RestoreFocusAfterToolbarSelection()
{
    if (m_toolSet) {
        if (auto* textEdit = m_toolSet->EditingText()) {
            textEdit->SetFocus();
            return;
        }
    }
    if (m_canvas)
        m_canvas->SetFocus();
}

void Controller::OnCharHook(wxKeyEvent& event)
{
    wxWindow* focus = wxWindow::FindFocus();
    const bool standardTextCtrlFocused = dynamic_cast<wxTextCtrl*>(focus) != nullptr;
    const bool customTextEditFocused = m_toolSet &&
        m_toolSet->EditingText() && m_toolSet->EditingText() == focus;
    if (standardTextCtrlFocused || customTextEditFocused) {
        event.Skip();
        return;
    }

    if (m_toolSet)
        m_toolSet->DoKey(event);
    else
        event.Skip();
}

void Controller::OnZoomIn(wxCommandEvent& event)
{
    ZoomByStep(true);
}

void Controller::OnZoomOut(wxCommandEvent& event)
{
    ZoomByStep(false);
}

void Controller::ApplyScale(double scale)
{
    auto menu = dynamic_cast<MyOwnerDrawnComboBox*>(m_tools[SCALE_ID]);
    if (menu) {
        const wxString scaleString = wxString::Format("%g%%", scale * 100.0);
        const int count = menu->GetCount();
        if (count > 0) {
            menu->Delete(count - 1);
            menu->Insert(scaleString, count - 1);
            menu->SetSelection(count - 1);
        }
    }
    if (m_canvas)
        m_canvas->SetScale(scale);
    m_doc->UpdateObjects();
}

void Controller::ZoomByStep(bool zoomIn)
{
    if (!m_canvas)
        return;

    const double currentPercent = m_canvas->m_scaleDIP * 100.0;
    const double step = currentPercent < 50.0
        ? 5.0
        : currentPercent < 200.0
            ? 10.0
            : std::floor(currentPercent / 100.0) * 10.0;
    const double newPercent = std::clamp(
        currentPercent + (zoomIn ? step : -step), 10.0, 5000.0);
    if (newPercent != currentPercent)
        ApplyScale(newPercent / 100.0);
}

bool Controller::SaveDocument()
{
    if (!m_doc)
        return false;
    if (m_doc->m_filePath.IsEmpty()) {
        wxCommandEvent event;
        OnSaveAs(event);
        return !m_doc->m_filePath.IsEmpty() && !m_doc->m_isDirty;
    }
    return m_doc->SaveToPath(m_doc->m_filePath);
}

void Controller::OnSave(wxCommandEvent& event)
{
    SaveDocument();
}

void Controller::OnSaveAs(wxCommandEvent& event)
{
    if (!m_doc)
        return;

    wxString defaultName = m_doc->m_name;
    if (defaultName.IsEmpty())
        defaultName = _("Untitled") + ".kdrz";
    else if (!defaultName.EndsWith(".kdrz"))
        defaultName += ".kdrz";

    wxFileDialog dialog(m_frame, _("Save Document As"),
        wxGetApp().GetLastDirectory(),
        defaultName,
        _("KekDraw files (*.kdrz)|*.kdrz|JSON files (*.json)|*.json|All files (*.*)|*.*"),
        wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
    if (dialog.ShowModal() == wxID_OK) {
        auto path = dialog.GetPath();
        m_doc->SaveToPath(path);
        wxGetApp().SaveLastDirectory(path);
    }
}

void Controller::OnPageSetup(wxCommandEvent& event)
{
    if (!m_doc)
        return;
    const auto& settings = m_doc->GetSettings();
    wxPrintData printData;
    printData.SetPaperId(static_cast<wxPaperSize>(settings.paperId));
    printData.SetOrientation(decltype(printData.GetOrientation())(settings.orientation));

    wxPageSetupDialogData setupData;
    setupData.SetPrintData(printData);
    setupData.SetPaperId(static_cast<wxPaperSize>(settings.paperId));
    setupData.SetPaperSize(wxSize(
        static_cast<int>(std::lround(settings.paperSize.GetWidth() * 25.4 / 72.0)),
        static_cast<int>(std::lround(settings.paperSize.GetHeight() * 25.4 / 72.0))));
    setupData.EnablePaper(true);
    setupData.EnableOrientation(true);
    setupData.EnableMargins(true);
    const int marginMM = static_cast<int>(std::lround(settings.pageMargin * 25.4 / 72.0));
    setupData.SetMarginTopLeft(wxPoint(marginMM, marginMM));
    setupData.SetMarginBottomRight(wxPoint(marginMM, marginMM));

    wxPageSetupDialog dialog(m_frame, &setupData);
    if (dialog.ShowModal() != wxID_OK)
        return;
    setupData = dialog.GetPageSetupData();

    const wxPrintData& resultPrintData = setupData.GetPrintData();
    const int orientation = resultPrintData.GetOrientation();
    wxSize paperMM = setupData.GetPaperSize();
    wxSize paperPoints(
        static_cast<int>(std::lround(paperMM.GetWidth() * 72.0 / 25.4)),
        static_cast<int>(std::lround(paperMM.GetHeight() * 72.0 / 25.4)));
    if (paperPoints.GetWidth() <= 0 || paperPoints.GetHeight() <= 0)
        paperPoints = settings.paperSize;
    paperPoints = DocumentPrintout::PortraitPaperSize(
        paperPoints, orientation);

    const wxPoint topLeft = setupData.GetMarginTopLeft();
    const wxPoint bottomRight = setupData.GetMarginBottomRight();
    const double marginPoints = (topLeft.x + topLeft.y + bottomRight.x + bottomRight.y)
        * 0.25 * 72.0 / 25.4;
    DocumentPrintout::ApplyPageSettings(m_doc, 
        resultPrintData.GetPaperId(), orientation,
        paperPoints, marginPoints);
}

void Controller::OnPrint(wxCommandEvent& event)
{
    if (!m_doc)
        return;
    const auto& settings = m_doc->GetSettings();
    wxPrintData printData;
    printData.SetPaperId(static_cast<wxPaperSize>(settings.paperId));
    printData.SetOrientation(decltype(printData.GetOrientation())(settings.orientation));
    wxPrintDialogData dialogData(printData);
    wxPrinter printer(&dialogData);
    DocumentPrintout printout(m_doc);
    const bool printed = printer.Print(m_frame, &printout, true);

    if (wxPrinter::GetLastError() == wxPRINTER_ERROR) {
        wxMessageBox(_("There was a problem preparing the document for printing."),
            _("Print Error"), wxOK | wxICON_ERROR, m_frame);
        return;
    }
    if (!printed)
        return; // User cancelled the standard print dialog.

    const wxPrintData& result = printer.GetPrintDialogData().GetPrintData();
    const int orientation = result.GetOrientation();
    wxSize paperMM = result.GetPaperSize();
    wxSize paperPoints(
        static_cast<int>(std::lround(paperMM.GetWidth() * 72.0 / 25.4)),
        static_cast<int>(std::lround(paperMM.GetHeight() * 72.0 / 25.4)));
    if (paperPoints.GetWidth() > 0 && paperPoints.GetHeight() > 0) {
        paperPoints = DocumentPrintout::PortraitPaperSize(
            paperPoints, orientation);
        if (result.GetPaperId() != settings.paperId || orientation != settings.orientation)
            DocumentPrintout::ApplyPageSettings(m_doc,
                result.GetPaperId(), orientation,
                paperPoints, settings.pageMargin);
    }
}

//  Document closing sequence
//  1. "Exit" menu is selected, or the window close button is hit
//  2. OnClose() or OnWindowCloseButton() is invoked as an event handler
//  3. Ask Document whether it is okay to close
//  4. If not okay, then do nothing
//  5. If okay, then Destroy m_frame (Document and Controller are both alive)
//  6. When wxFrame is really destroyed, OnFrameDestroyed() is invoked
//  7. Ask Document to destroy itself (DestroyDocument()), where the Controller
//     will be also destroyed
//  This sequence will ensure that Document and Controller are alive until 
//  all GUI elements are destroyed, avoiding crash by accessing freed object.
void Controller::OnClose(wxCommandEvent& event)
{
    //  Invoke wxCloseEvent, allowing the handler to veto
    m_frame->Close(false);
}

void Controller::OnWindowCloseButton(wxCloseEvent& event)
{
    //  Avoid reentrance of this handler
    if (m_isClosing) {
        if (event.CanVeto())
            event.Veto();
        return;
    }
    //  Ask the parent Document whether it can close or not
    bool canVeto = event.CanVeto();
    if (m_doc && m_doc->CanClose(canVeto)) {
        // we assume that if m_doc->CanClose() returns true, then m_doc can
        // just wait for DestroyDocument() to be called, and delete itself there
        m_frame->Destroy(); 
    } else if (canVeto) {
        m_isClosing = false;
        event.Veto();
    } else {
        //  We cannot cancel, so force destroying the window
        m_frame->Destroy();
    }
}

void Controller::OnFrameDestroyed(wxWindowDestroyEvent& event)
{
    //  Check if this event corresponds to destruction of m_frame
    // (This is critical because child windows of m_frame can also call this handler,
    // causing premature destruction of the document and the controller)
    if (event.GetEventObject() == m_frame) {
        if (m_doc) {
            //  Ask the document manager to destroy the document, where the Controller will be 
            //  also destroyed
            DocumentManager::Get().DestroyDocument(m_doc);
            //  After this call, Controller is no longer accessible
        }
    }
    event.Skip();
}

void Controller::OnUndo(wxCommandEvent &event)
{
    if (m_toolSet && m_toolSet->HandlesInternalHistory()) {
        if (m_toolSet->CanUndoInternal())
            m_toolSet->UndoInternal();
        return;
    }
    MyStyledTextEdit *textEdit = (m_toolSet ? m_toolSet->EditingText() : nullptr);
    if (textEdit) {
        if (textEdit->CanUndo())
            textEdit->Undo();
        return;
    }

    if (m_doc) {
        bool hasSelection = (m_doc->m_selection.size() > 0);
        m_doc->GetUndoManager().Undo();
        if (hasSelection) {
            m_doc->RecalcSelectionRect();
            UpdateObjectInfo(true);
        }
        SetNeedsDisplay();
    }
}

void Controller::OnRedo(wxCommandEvent &event)
{
    if (m_toolSet && m_toolSet->HandlesInternalHistory()) {
        if (m_toolSet->CanRedoInternal())
            m_toolSet->RedoInternal();
        return;
    }
    MyStyledTextEdit *textEdit = (m_toolSet ? m_toolSet->EditingText() : nullptr);
    if (textEdit) {
        if (textEdit->CanRedo())
            textEdit->Redo();
        return;
    }

    if (m_doc) {
        bool hasSelection = (m_doc->m_selection.size() > 0);
        m_doc->GetUndoManager().Redo();
        if (hasSelection) {
            m_doc->RecalcSelectionRect();
            UpdateObjectInfo(true);
        }
        SetNeedsDisplay();
    }
}

void Controller::OnUpdateUI(wxUpdateUIEvent &event)
{
    auto id = event.GetId();
    MyStyledTextEdit *textEdit = (m_toolSet ? m_toolSet->EditingText() : nullptr);
    if (id == wxID_UNDO) {
        if (m_toolSet && m_toolSet->HandlesInternalHistory())
            event.Enable(m_toolSet->CanUndoInternal());
        else if (textEdit)
            event.Enable(textEdit->CanUndo());
        else
            event.Enable(m_doc && m_doc->GetUndoManager().CanUndo());
    } else if (id == wxID_REDO) {
        if (m_toolSet && m_toolSet->HandlesInternalHistory())
            event.Enable(m_toolSet->CanRedoInternal());
        else if (textEdit)
            event.Enable(textEdit->CanRedo());
        else
            event.Enable(m_doc && m_doc->GetUndoManager().CanRedo());
    } else if (id == wxID_CUT || id == wxID_COPY || id == wxID_CLEAR) {
        if (textEdit)
            event.Enable(textEdit->HasSelection());
        else
            event.Enable(m_doc && m_doc->m_selection.size() > 0);
    } else if (id == INSERT_IMAGE_MENU_ID) {
        event.Enable(m_doc && !m_imageTrimTool);
    } else if (id == TRIM_IMAGE_MENU_ID) {
        const auto image = m_doc && m_doc->m_selection.size() == 1
            ? lockAsImage(m_doc->m_selection.front()) : nullptr;
        event.Enable(image && !m_imageTrimTool);
    } else if (id == wxID_PASTE) {
        bool hasClipboardContent = false;
        if (textEdit) {
            if (textEdit->IsPastable())
                hasClipboardContent = true;
        } else {
            if (wxTheClipboard->Open()) {
                wxDataFormat customFormat(KekDraw_Application_ID);
                if (wxTheClipboard->IsSupported(customFormat))
                    hasClipboardContent = true;
                const std::vector<wxDataFormat> imageFormats = {
                    wxDataFormat(wxDF_BITMAP),
                    wxDataFormat("public.png"), wxDataFormat("public.tiff"),  // These are for macOS
                    wxDataFormat("image/png"),
                    wxDataFormat("image/jpeg"), wxDataFormat("image/gif"),
                    wxDataFormat("image/bmp"), wxDataFormat("image/tiff"),
                    wxDataFormat("image/svg+xml"), wxDataFormat("application/pdf"),
                    wxDataFormat("com.adobe.pdf"), wxDataFormat("Portable Document Format")
                };
                for (const auto& format : imageFormats)
                    hasClipboardContent = hasClipboardContent || wxTheClipboard->IsSupported(format);
                wxTheClipboard->Close();
            }
        }
        event.Enable(hasClipboardContent);
    } else if (id == COPY_AS_MENU_ID || id == COPY_AS_PDF_MENU_ID ||
        id == COPY_AS_SVG_MENU_ID || id == COPY_AS_PNG_JPEG_MENU_ID) {
        event.Enable(m_doc && m_doc->m_selection.size() > 0);
    } else event.Skip();
}

void Controller::OnIdle(wxIdleEvent &event)
{
    //  Collect undo operations during this GUI cycle
    if (m_doc) m_doc->GetUndoManager().EndUndoGrouping();

    //  Handle GUI update for changing selection
    if (m_selectionHasChanged) {
        OnSelectionChanged();
        m_selectionHasChanged = false;
    }
}

void Controller::OnActivate(wxActivateEvent &event)
{
    if (event.GetActive()) {
        if (m_doc) {
            m_doc->MakeTop();
        }
    }
    event.Skip();
}

void Controller::OnCut(wxCommandEvent &event)
{
    if (MyStyledTextEdit *edit; m_toolSet && (edit = m_toolSet->EditingText())) {
        auto [s, e] = edit->GetSelection();
        if (s < e) {
            edit->Copy();
            edit->Remove(s, e);
        }
        return;
    }
    HandleCopy(true, true);
}

void Controller::OnCopy(wxCommandEvent &event)
{
    if (MyStyledTextEdit *edit; m_toolSet && (edit = m_toolSet->EditingText())) {
        edit->Copy();
        return;
    }
    HandleCopy(true, false);
}

void Controller::OnPaste(wxCommandEvent &event)
{
    if (MyStyledTextEdit *edit; m_toolSet && (edit = m_toolSet->EditingText())) {
        edit->Paste();
        return;
    }
    if (!m_doc)
        return;
    bool tryImageClipboard = false;
    if (wxTheClipboard->Open()) {
        wxDataFormat customFormat(KekDraw_Application_ID);
        if (wxTheClipboard->IsSupported(customFormat)) {
            wxCustomDataObject dataObj(customFormat);
            if (wxTheClipboard->GetData(dataObj)) {
                // Retrieve the raw data
                std::string str((const char *)(dataObj.GetData()), dataObj.GetSize());
                std::vector<CObjSPtr> objs;
                if (Document::FromJSONString(str, objs) == 0) {
                    std::vector<size_t> indices;
                    for (int i = 0; i < objs.size(); i++) {
                        indices.push_back(m_doc->m_objects.size() + i);
                    }
                    m_doc->InsertObjectsAtIndices(objs, indices);
                    //  List of the newly created objects
                    std::vector<CObjPtr> sel;
                    for (size_t idx: indices) {
                        sel.push_back((CObjPtr)(m_doc->m_objects[idx]));
                    }
                    //  Update boundaries
                    std::vector<MyRect2D> rects;
                    for (auto obj: sel) {
                        auto op = obj.lock().get();
                        op->UpdateBoundsForDoc(m_doc);
                        SetNeedsDisplay(op->m_mouseBoundRect);
                        rects.push_back(op->m_mouseBoundRect);
                    }
                    //  Move objects to the center of the visible part of the canvas
                    auto allBoundRect = MyRect2D::RectEnclosingRects(rects);
                    MyPoint2D selCenter = allBoundRect.GetCentre();
                    wxSize clientSize = m_canvas->GetClientSize();
                    MyPoint2D canvasCenter = m_canvas->ConvertPointFromFrame(
                        MyPoint2D(clientSize.x / 2, clientSize.y / 2));
                    MyPoint2D delta = canvasCenter - selCenter;
                    wxAffineMatrix2D tr;
                    tr.Translate(delta.m_x, delta.m_y);
                    m_doc->TransformPositionsOfObjects(sel, tr);
                    m_doc->ChangeSelection(sel);
                }
            }
        } else {
            tryImageClipboard = true;
        }
        wxTheClipboard->Close();
    }
    if (tryImageClipboard)
        ImportImageFromClipboard();
}

void Controller::OnOpenOnlineDocument(wxCommandEvent& event)
{
    bool useWebView = true;
#if defined(__WXMSW__)
    if (!wxWebView::IsBackendAvailable(wxWebViewBackendEdge))
        useWebView = false;
#endif

    wxString localeName = wxLocale::GetLanguageCanonicalName(wxLocale::GetSystemLanguage()).Lower();
    wxString documentLocale = localeName.StartsWith("ja") ? "ja" : "en";
    wxString documentPath = MyApp::GetResourceDir() + "/doc/" + documentLocale + "/index.html";
    wxFileName documentFile(documentPath);
    if (useWebView) {
        wxFrame* documentFrame = new wxFrame(m_frame, wxID_ANY,
            _("KekDraw Document"), wxDefaultPosition, wxSize(900, 700),
            wxDEFAULT_FRAME_STYLE | wxRESIZE_BORDER);
        wxWebView* webView = wxWebView::New(documentFrame, wxID_ANY,
            wxFileName::FileNameToURL(documentFile));
        wxBoxSizer* sizer = new wxBoxSizer(wxVERTICAL);
        sizer->Add(webView, 1, wxEXPAND);
        documentFrame->SetSizer(sizer);
        documentFrame->Show(true);
    } else {
        wxLaunchDefaultBrowser(wxFileName::FileNameToURL(documentFile));
    }
}

void Controller::OnInsertImage(wxCommandEvent& event)
{
    wxFileDialog dialog(m_frame, "Insert image",
        wxGetApp().GetLastDirectory("Import"), wxEmptyString,
        "Image files|*.png;*.jpg;*.jpeg;*.gif;*.bmp;*.tif;*.tiff;*.pnm;*.pcx;*.tga;*.xpm;*.ico;*.cur;*.svg;*.pdf|All files (*.*)|*.*",
        wxFD_OPEN | wxFD_FILE_MUST_EXIST | wxFD_MULTIPLE);
    if (dialog.ShowModal() != wxID_OK)
        return;
    wxArrayString paths;
    dialog.GetPaths(paths);
    for (const auto& path : paths) {
        ImportImageFromFile(path);
        wxGetApp().SaveLastDirectory(path, "Import");
    }
}

bool Controller::ImportImageFromFile(const wxString& path, std::optional<MyPoint2D> center)
{
    if (!m_doc || !m_canvas || path.IsEmpty())
        return false;
    if (m_imageTrimTool)
        FinishImageTrim(true);
    wxFileName filename(path);
    if (filename.GetExt().Lower() == "pdf") {
        wxMessageBox("PDF import is not provided by wxImage. Integrate Poppler, MuPDF, or PDFium to rasterize PDF pages.",
            "Unsupported image format", wxOK | wxICON_INFORMATION, m_frame);
        return false;
    }
    auto image = std::make_shared<Image>();
    wxString error;
    if (!image->LoadFile(path, &error)) {
        wxMessageBox(error, "Image import failed", wxOK | wxICON_ERROR, m_frame);
        return false;
    }
    if (!center) {
        const wxSize client = m_canvas->GetClientSize();
        center = m_canvas->ConvertPointFromFrame(MyPoint2D(client.x / 2.0, client.y / 2.0));
    }
    image->SetPlacement(m_doc, *center);
    const size_t index = m_doc->m_objects.size();
    m_doc->InsertAnObjectAtIndex(image, index);
    m_doc->ChangeSelection({CObjPtr(image)});
    SetNeedsDisplay(image->m_mouseBoundRect);
    return true;
}

bool Controller::ImportImageFromClipboard()
{
    if (!m_doc || !m_canvas || !wxTheClipboard->Open())
        return false;
    struct ClipboardImageFormat {
        wxString label;
        wxDataFormat format;
        bool bitmap = false;
        bool pdf = false;
    };
    std::vector<ClipboardImageFormat> formats;
    const wxDataFormat bitmapFormat(wxDF_BITMAP);
    if (wxTheClipboard->IsSupported(bitmapFormat))
        formats.push_back({"Bitmap", bitmapFormat, true, false});
    const std::vector<std::pair<wxString, bool>> rawFormats = {
        {"image/png", false}, {"image/jpeg", false}, {"image/gif", false},
        {"public.png", false}, {"public.tiff", false},  //  for macOS
        {"image/bmp", false}, {"image/tiff", false}, {"image/svg+xml", false},
        {"application/pdf", true}, {"com.adobe.pdf", true}, {"Portable Document Format", true}
    };
    for (const auto& entry : rawFormats) {
        wxDataFormat format(entry.first);
        if (wxTheClipboard->IsSupported(format)) {
            // wxGTK maps the standard image/png atom to wxDF_BITMAP. A
            // wxCustomDataObject("image/png") is treated as wxDF_PRIVATE,
            // so GTK rejects its SetData() callback even though IsSupported()
            // found the target. Request the same raw PNG payload through the
            // native bitmap format instead; this both matches wxGTK's format
            // mapping and preserves the encoded bytes without re-encoding.
            #if defined(__WXGTK__)
            const bool isPng = entry.first == "image/png";
            #else
            const bool isPng = false;
            #endif
            if (isPng) {
                auto bitmapEntry = std::find_if(formats.begin(), formats.end(),
                    [](const ClipboardImageFormat& candidate) { return candidate.bitmap; });
                if (bitmapEntry != formats.end()) {
                    bitmapEntry->label = entry.first;
                    bitmapEntry->bitmap = false;
                } else {
                    formats.push_back({entry.first, wxDataFormat(wxDF_BITMAP), false, false});
                }
            } else {
                formats.push_back({entry.first, format, false, entry.second});
            }
        }
    }
    if (formats.empty()) {
        wxTheClipboard->Close();
        return false;
    }
    size_t chosen = 0;
    if (formats.size() > 1) {
        wxArrayString choices;
        for (const auto& format : formats)
            choices.Add(format.label);
        wxSingleChoiceDialog dialog(m_frame,
            "Choose the image representation to import:", "Paste image", choices);
        if (dialog.ShowModal() != wxID_OK) {
            wxTheClipboard->Close();
            return false;
        }
        chosen = static_cast<size_t>(dialog.GetSelection());
    }
    const auto selected = formats[chosen];
    if (selected.pdf) {
        wxTheClipboard->Close();
        wxMessageBox("PDF clipboard data cannot be decoded by wxImage. Integrate Poppler, MuPDF, or PDFium to rasterize it.",
            "Unsupported clipboard format", wxOK | wxICON_INFORMATION, m_frame);
        return false;
    }
    wxImage decoded;
    std::vector<unsigned char> rawData;
    if (selected.bitmap) {
        wxBitmapDataObject bitmapData;
        if (wxTheClipboard->GetData(bitmapData) && bitmapData.GetBitmap().IsOk())
            decoded = bitmapData.GetBitmap().ConvertToImage();
    } else {
        wxCustomDataObject data(selected.format);
        if (wxTheClipboard->GetData(data) && data.GetDataSize() > 0) {
            const auto* begin = static_cast<const unsigned char*>(data.GetData());
            rawData.assign(begin, begin + data.GetDataSize());
            wxMemoryInputStream stream(rawData.data(), rawData.size());
            #if defined(__WXGTK__)
            const wxBitmapType imageType = selected.label == "image/png"
                ? wxBITMAP_TYPE_PNG : wxBITMAP_TYPE_ANY;
            decoded.LoadFile(stream, imageType);
            #else
            decoded.LoadFile(stream, wxBITMAP_TYPE_ANY);
            #endif
        }
    }
    wxTheClipboard->Close();
    if (!decoded.IsOk()) {
        wxMessageBox("The selected clipboard image format could not be decoded by the available wxImage handlers.",
            "Image import failed", wxOK | wxICON_ERROR, m_frame);
        return false;
    }
    auto image = std::make_shared<Image>();
    int bitmapType = static_cast<int>(wxBITMAP_TYPE_ANY);
    #if defined(__WXGTK__)
    if (selected.label == "image/png")
        bitmapType = static_cast<int>(wxBITMAP_TYPE_PNG);
    #endif
    if (!image->LoadClipboardImage(decoded, std::move(rawData), bitmapType))
        return false;
    const wxSize client = m_canvas->GetClientSize();
    const auto center = m_canvas->ConvertPointFromFrame(
        MyPoint2D(client.x / 2.0, client.y / 2.0));
    image->SetPlacement(m_doc, center);
    const size_t index = m_doc->m_objects.size();
    m_doc->InsertAnObjectAtIndex(image, index);
    m_doc->ChangeSelection({CObjPtr(image)});
    SetNeedsDisplay(image->m_mouseBoundRect);
    return true;
}

void Controller::OnTrimImage(wxCommandEvent& event)
{
    if (m_imageTrimTool || !m_doc || m_doc->m_selection.size() != 1)
        return;
    auto image = lockAsImage(m_doc->m_selection.front());
    if (!image)
        return;
    m_savedToolSet = m_toolSet;
    if (m_toolSet)
        m_toolSet->CleanUp();
    image->SetTrimPreview(true);
    m_imageTrimTool = std::make_unique<ImageTrimToolSet>(m_doc, image);
    m_toolSet = m_imageTrimTool.get();
    m_toolSet->Activate();
    UpdateObjectInfo(false);
    SetNeedsDisplay();
}

void Controller::OnFinishImageTrim(wxCommandEvent& event)
{
    FinishImageTrim(true);
}

void Controller::OnCancelImageTrim(wxCommandEvent& event)
{
    FinishImageTrim(false);
}

void Controller::FinishImageTrim(bool accept)
{
    if (!m_imageTrimTool)
        return;
    auto image = m_imageTrimTool->GetImage();
    const bool changed = accept && m_imageTrimTool->HasChangedCrop();
    const double oldX = m_imageTrimTool->OriginalX();
    const double oldY = m_imageTrimTool->OriginalY();
    const double oldWidth = m_imageTrimTool->OriginalWidth();
    const double oldHeight = m_imageTrimTool->OriginalHeight();
    if (image) {
        if (!accept)
            m_imageTrimTool->RestoreOriginalCrop();
        image->SetTrimPreview(false);
        image->UpdateBoundsForDoc(m_doc);
    }
    if (m_doc)
        m_doc->RecalcSelectionRect();
    m_toolSet = m_savedToolSet;
    m_savedToolSet = nullptr;
    m_imageTrimTool.reset();
    if (m_toolSet)
        m_toolSet->Activate();
    if (changed && image && m_doc) {
        m_doc->GetUndoManager().RegisterUndo(
            [doc = m_doc, imageObj = std::move((CObjPtr)image),
                oldX, oldY, oldWidth, oldHeight]() {
            doc->SetImageTrimForUndo(imageObj, oldX, oldY, oldWidth, oldHeight);
        });
        m_doc->m_isDirty = true;
    }
    UpdateObjectInfo(false);
    SetNeedsDisplay();
}

void Controller::OnClear(wxCommandEvent &event)
{
    if (MyStyledTextEdit *edit; m_toolSet && (edit = m_toolSet->EditingText())) {
        auto [s, e] = edit->GetSelection();
        if (s < e) {
            edit->Remove(s, e);
        }
        return;
    }
    HandleCopy(false, true);
}

void Controller::HandleCopy(bool putToClipboard, bool doClear)
{
    if (!m_doc || m_doc->m_selection.size() == 0)
        return;
    if (putToClipboard) {
        //  Convert to vector of CObjSPtr
        std::vector<CObjSPtr> sel;
        for (auto obj: m_doc->m_selection) {
            if (auto sobj = obj.lock()) {
                sel.push_back(sobj);
            }
        }
        auto str = Document::ToJSONString(sel);
        if (str != "") {
            //  We prepare composite data (in case we want to put multiple format)
            wxDataObjectComposite* compositeData = new wxDataObjectComposite();
            //  Custom clipboard format
            wxDataFormat customFormat(KekDraw_Application_ID);
            //  Create the data object and set the JSON data
            wxCustomDataObject* dataObj = new wxCustomDataObject(customFormat);
            dataObj->SetData(str.length(), str.c_str());
            compositeData->Add(dataObj, true); // preferred = true
            //  TODO: Add other format data
            wxTextDataObject *textObj = new wxTextDataObject(wxString::FromUTF8(str.c_str()));
            compositeData->Add(textObj, false);
            //  Open the clipboard and set data
            if (wxTheClipboard->Open())
            {
                // The ownership of the data is passed to the clipboard
                wxTheClipboard->SetData(compositeData);
                wxTheClipboard->Close();
            }
        }
    }
    if (doClear) {
        std::vector<size_t> indices;
        for (auto &obj: m_doc->m_selection) {
            auto idx = findIndex(m_doc->m_objects, obj.lock());
            if (idx != SIZE_MAX)
                indices.push_back(idx);
        }
        m_doc->RemoveObjectsAtIndices(indices);
    }
}

bool Controller::AskExportSettings(int flags)
{
    if (!m_doc) return false;
    ImageExportSettingsDialog dialog(m_frame, m_doc, flags);
    int result = dialog.ShowModal();
    return (result == wxID_OK);
}

void Controller::OnCopyAsSVG(wxCommandEvent &event)
{
    if (!m_doc || m_doc->m_selection.size() == 0)
        return;
    if (!AskExportSettings(ASK_MARGIN | ASK_BACKGROUND | ASK_RESAMPLE_IMAGE | ASK_CONVERT_TEXT))
        return;
    auto exportData = m_doc->ExportDataForObjects(ExportType::SVG, m_doc->m_selection);
    if (auto strp = std::get_if<std::string>(&exportData)) {
        //  We prepare composite data (in case we want to put multiple format)
        wxDataObjectComposite* compositeData = new wxDataObjectComposite();
        //  Custom clipboard format
        wxDataFormat svgFormat("image/svg+xml");
        //  Create the data object and set the JSON data
        wxCustomDataObject* svgObj = new wxCustomDataObject(svgFormat);
        svgObj->SetData(strp->length(), strp->c_str());
        compositeData->Add(svgObj, true); // preferred = true
        wxTextDataObject *textObj = new wxTextDataObject(wxString::FromUTF8(strp->c_str()));
        compositeData->Add(textObj, false);
        //  Open the clipboard and set data
        if (wxTheClipboard->Open())
        {
            // The ownership of the data is passed to the clipboard
            wxTheClipboard->SetData(compositeData);
            wxTheClipboard->Close();
        }
    }
}

void Controller::OnCopyAsPDF(wxCommandEvent &event)
{
    if (!m_doc || m_doc->m_selection.size() == 0)
        return;
    if (!AskExportSettings(ASK_MARGIN | ASK_BACKGROUND | ASK_RESAMPLE_IMAGE))
        return;
    auto exportData = m_doc->ExportDataForObjects(ExportType::PDF, m_doc->m_selection);
    if (auto datap = std::get_if<std::vector<uint8_t>>(&exportData)) {
        //  We prepare composite data (in case we want to put multiple format)
        wxDataObjectComposite* compositeData = new wxDataObjectComposite();
        //  PDF clipboard format
    #if defined(__WXMSW__)
        // Windows Monker
        wxDataFormat pdfFormat(wxT("Portable Document Format"));
    #elif defined(__WXMAC__)
        // macOS Native Uniform Type Identifier (UTI)
        wxDataFormat pdfFormat(wxT("com.adobe.pdf"));
    #else
        // Linux / GNU standard MIME type
        wxDataFormat pdfFormat(wxT("application/pdf"));
    #endif
        //  Create the data object and set the PDF data
        wxCustomDataObject* pdfObj = new wxCustomDataObject(pdfFormat);
        pdfObj->SetData(datap->size(), datap->data());
        compositeData->Add(pdfObj, true); // preferred = true
        //  Open the clipboard and set data
        if (wxTheClipboard->Open())
        {
            // The ownership of the data is passed to the clipboard
            wxTheClipboard->SetData(compositeData);
            wxTheClipboard->Close();
        }
    }
}

void Controller::OnCopyAsBitmap(wxCommandEvent &event)
{
    if (!m_doc || m_doc->m_selection.empty())
        return;
    const int flags = ALWAYS_SELECTION_ONLY | ASK_MARGIN | ASK_BACKGROUND |
        ASK_PNG_JPEG | ASK_JPEG_QUALITY;
    if (!AskExportSettings(flags))
        return;

    const auto& settings = ImageExportSettings::g_imageExportSettings;
    const ExportType type = settings.resampleFormat == 0
        ? ExportType::PNG : ExportType::JPEG;
    const auto exportData = m_doc->ExportDataForObjects(type, m_doc->m_selection);
    const auto* bytes = std::get_if<std::vector<uint8_t>>(&exportData);
    if (!bytes || bytes->empty()) {
        wxMessageBox("The image could not be rendered.",
            "Copy Failed", wxOK | wxICON_ERROR, m_frame);
        return;
    }

    wxMemoryInputStream stream(bytes->data(), bytes->size());
    wxImage image;
    const wxBitmapType bitmapType = type == ExportType::PNG
        ? wxBITMAP_TYPE_PNG : wxBITMAP_TYPE_JPEG;
    if (!image.LoadFile(stream, bitmapType)) {
        wxMessageBox("The rendered image could not be decoded.",
            "Copy Failed", wxOK | wxICON_ERROR, m_frame);
        return;
    }

    wxBitmap clipboardBitmap(image);
    if (!clipboardBitmap.IsOk()) {
        wxMessageBox("The rendered image could not be prepared for the clipboard.",
            "Copy Failed", wxOK | wxICON_ERROR, m_frame);
        return;
    }

    auto* composite = new wxDataObjectComposite();
    composite->Add(new wxBitmapDataObject(clipboardBitmap), true);
#if defined(__WXMSW__)
    const wxDataFormat encodedFormat(type == ExportType::PNG ? "PNG" : "JFIF");
#elif defined(__WXMAC__)
    const wxDataFormat encodedFormat(type == ExportType::PNG
        ? "public.png" : "public.jpeg");
#else
    const wxDataFormat encodedFormat(type == ExportType::PNG
        ? "image/png" : "image/jpeg");
#endif
#if !defined(__WXGTK__)
    auto* encodedObject = new wxCustomDataObject(encodedFormat);
    if (!encodedObject->SetData(bytes->size(), bytes->data())) {
        delete encodedObject;
        delete composite;
        wxMessageBox("The encoded image could not be prepared for the clipboard.",
            "Copy Failed", wxOK | wxICON_ERROR, m_frame);
        return;
    }
    composite->Add(encodedObject, false);
#elif defined(__WXGTK__)
    if (type == ExportType::JPEG) {
        auto* encodedObject = new wxCustomDataObject(encodedFormat);
        if (!encodedObject->SetData(bytes->size(), bytes->data())) {
            delete encodedObject;
            delete composite;
            wxMessageBox("The encoded image could not be prepared for the clipboard.",
                "Copy Failed", wxOK | wxICON_ERROR, m_frame);
            return;
        }
        composite->Add(encodedObject, false);
    }
#endif

    if (!wxTheClipboard->Open()) {
        delete composite;
        wxMessageBox("The clipboard could not be opened.",
            "Copy Failed", wxOK | wxICON_ERROR, m_frame);
        return;
    }
    const bool copied = wxTheClipboard->SetData(composite);
    wxTheClipboard->Close();
    if (!copied) {
        wxMessageBox("The image could not be copied to the clipboard.",
            "Copy Failed", wxOK | wxICON_ERROR, m_frame);
    }
}

void Controller::OnSelectAll(wxCommandEvent &event)
{
    if (MyStyledTextEdit *edit; m_toolSet && (edit = m_toolSet->EditingText())) {
        edit->SelectAll();
        return;
    } else {
        if (m_doc) {
            std::vector<CObjPtr> all;
            for (auto o: m_doc->m_objects) {
                all.push_back((CObjPtr)o);
            }
            m_doc->ChangeSelection(all);
        }
    }
}

void Controller::OnExportAsPDF(wxCommandEvent &event)
{
    ExportToFile(event.GetId());
}

void Controller::OnExportAsSVG(wxCommandEvent &event)
{
    ExportToFile(event.GetId());
}

void Controller::OnExportAsBitmap(wxCommandEvent &event)
{
    ExportToFile(event.GetId());
}

void Controller::ExportToFile(int formatId)
{
    const bool exportPDF = formatId == EXPORT_AS_PDF_MENU_ID;
    if (!m_doc ||
        (formatId != EXPORT_AS_PDF_MENU_ID && formatId != EXPORT_AS_SVG_MENU_ID &&
        formatId != EXPORT_AS_PNG_JPEG_MENU_ID))
        return;

    int settingsFlags = ASK_MARGIN | ASK_BACKGROUND | ASK_SELECTION_ONLY;
    if (formatId == EXPORT_AS_SVG_MENU_ID)
        settingsFlags |= ASK_CONVERT_TEXT | ASK_RESAMPLE_IMAGE | ASK_SEPARATE_IMAGE;
    else if (formatId == EXPORT_AS_PDF_MENU_ID)
        settingsFlags |= ASK_RESAMPLE_IMAGE;
    else if (formatId == EXPORT_AS_PNG_JPEG_MENU_ID)
        settingsFlags |= ASK_PNG_JPEG | ASK_JPEG_QUALITY;

    if (!AskExportSettings(settingsFlags))
        return;

    wxString extension, description, dialogTitle;
    bool isPng = (ImageExportSettings::g_imageExportSettings.resampleFormat == 0);
    const ExportType type = exportPDF ? ExportType::PDF :
        formatId == EXPORT_AS_SVG_MENU_ID ? ExportType::SVG :
        isPng ? ExportType::PNG : ExportType::JPEG;
    if (formatId == EXPORT_AS_SVG_MENU_ID) {
        extension = wxT("svg");
        description = _("SVG files (*.svg)");
        dialogTitle = _("Export SVG");
    } else if (formatId == EXPORT_AS_PDF_MENU_ID) {
        extension = wxT("pdf");
        description = _("PDF files (*.pdf)");
        dialogTitle = _("Export PDF");
    } else if (formatId == EXPORT_AS_PNG_JPEG_MENU_ID) {
        if (isPng) {
            extension = wxT("png");
            description = _("PNG files (*.png)");
            dialogTitle = _("Export PNG");
        } else {
            extension = wxT("jpg");
            description = _("JPEG files (*.jpg)");
            dialogTitle = _("Export JPEG");
        }
    }
    wxString wildcard = description + wxT("|*.") + extension + _("|All files (*.*)|*.*");
    wxString baseName = m_doc->m_name;
    if (baseName.IsEmpty())
        baseName = _("Untitled");
    wxFileName defaultName(baseName);
    defaultName.SetExt(extension);
    
    wxFileDialog dialog(m_frame, dialogTitle,
        wxGetApp().GetLastDirectory("Export"),
        defaultName.GetFullName(), wildcard,
        wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
    if (dialog.ShowModal() != wxID_OK)
        return;
    auto givenPath = dialog.GetPath();
    wxGetApp().SaveLastDirectory(givenPath, "Export");

    std::optional<std::vector<CObjPtr>> objects;
    std::optional<MyRect2D> pageBounds;
    if (ImageExportSettings::g_imageExportSettings.selectionOnly) {
        if (m_doc->m_selection.empty()) {
            wxMessageBox(_("There are no selected objects to export."),
                _("Export"), wxOK | wxICON_INFORMATION, m_frame);
            return;
        }
        objects = m_doc->m_selection;
    } else {
        const auto& pageSize = m_doc->GetSettings().pageSize;
        pageBounds = MyRect2D(0.0, 0.0, pageSize.GetWidth(), pageSize.GetHeight());
    }
    const bool separateSVGImages = type == ExportType::SVG &&
        ImageExportSettings::g_imageExportSettings.separateImages;
    const ExportDataType exportData = m_doc->ExportDataForObjects(
        type, objects, pageBounds, separateSVGImages);

    if (const auto* bundle =
        std::get_if<std::pair<std::string, BinaryMap>>(&exportData)) {
        wxFileName svgName(givenPath);
        svgName.SetExt("svg");
        const wxString exportFolder = svgName.GetPathWithSep() + svgName.GetName();
        const wxString imagesFolder =
            wxFileName(exportFolder, "images").GetFullPath();
        const wxString svgPath =
            wxFileName(exportFolder, svgName.GetFullName()).GetFullPath();
        if (wxDirExists(exportFolder) || !wxFileName::Mkdir(exportFolder, 0777) ||
            !wxFileName::Mkdir(imagesFolder, 0777)) {
            wxMessageBox(_("The export folder could not be created."),
                _("Export Failed"), wxOK | wxICON_ERROR, m_frame);
            return;
        }

        const auto writeFile = [](const wxString& path, const void* data, size_t size) {
            wxFile file;
            if (!file.Create(path, false))
                return false;
            const bool written = file.Write(data, size) == size;
            file.Close();
            return written;
        };
        bool written = true;
        for (const auto& [filename, contents] : bundle->second) {
            const wxString imagePath =
                wxFileName(imagesFolder, wxString::FromUTF8(filename.c_str())).GetFullPath();
            if (!writeFile(imagePath, contents.data(), contents.size())) {
                written = false;
                break;
            }
        }
        if (written)
            written = writeFile(svgPath, bundle->first.data(), bundle->first.size());
        if (!written) {
            wxMessageBox(_("The document or its images could not be exported."),
                _("Export Failed"), wxOK | wxICON_ERROR, m_frame);
        }
        return;
    }

    wxFile output;
    if (!output.Create(givenPath, true)) {
        wxMessageBox(_("The destination file could not be opened for writing."),
            _("Export Failed"), wxOK | wxICON_ERROR, m_frame);
        return;
    }

    bool written = false;
    if (const auto* bytes = std::get_if<std::vector<uint8_t>>(&exportData)) {
        written = output.Write(bytes->data(), bytes->size()) == bytes->size();
    } else if (const auto* text = std::get_if<std::string>(&exportData)) {
        written = output.Write(text->data(), text->size()) == text->size();
    }
    output.Close();

    if (!written) {
        wxMessageBox(_("The document could not be exported."),
            _("Export Failed"), wxOK | wxICON_ERROR, m_frame);
    }
}

void Controller::OnAlignText(wxCommandEvent &event)
{
    if (!m_doc || m_doc->m_selection.size() == 0)
        return;
    int id = event.GetId();
    AtomAlign atomAlign;
    switch (id) {
        case ALIGNLEFT_MENU_ID: atomAlign = AtomAlign::Left; break;
        case ALIGNRIGHT_MENU_ID: atomAlign = AtomAlign::Right; break;
        case ALIGNCENTER_MENU_ID: atomAlign = AtomAlign::Center; break;
        case STACKABOVE_MENU_ID: atomAlign = AtomAlign::Above; break;
        case STACKBELOW_MENU_ID: atomAlign = AtomAlign::Below; break;
        default: atomAlign = AtomAlign::None; break;
    }
    for (auto o: m_doc->m_selection) {
        if (auto ao = lockAsAtom(o)) {
            if (atomAlign != AtomAlign::None)
                ao->SetLabelAlignForDoc(m_doc, atomAlign);
        }
    }
    //  Update selectionRect (no change in selection)
    m_doc->ChangeSelection(m_doc->m_selection);
}

void Controller::OnFrontBack(wxCommandEvent &event)
{
    if (!m_doc || m_doc->m_selection.size() == 0)
        return;
    int id = event.GetId();
    std::vector<size_t> selectionIndices;
    std::vector<size_t> nonSelectionIndices;
    auto n = m_doc->m_objects.size();
    selectionIndices.reserve(n);
    nonSelectionIndices.reserve(n);
    //  Collect indices of selected and non-selected objects
    //  while keeping the order
    for (size_t i = 0; i < n; i++) {
        if (containsWeakPtr(m_doc->m_selection, (CObjPtr)(m_doc->m_objects[i]))) {
            selectionIndices.push_back(i);
        } else {
            nonSelectionIndices.push_back(i);
        }
    }
    if (id == BRING_TO_FRONT_MENU_ID) {
        //  Move the selected objects to the end of array (= drawn first)
        nonSelectionIndices.insert(nonSelectionIndices.end(),
            selectionIndices.begin(), selectionIndices.end());
        m_doc->ReorderObjects(nonSelectionIndices);
    } else {
        //  Move the non-selected objects to the end of array
        selectionIndices.insert(selectionIndices.end(),
            nonSelectionIndices.begin(), nonSelectionIndices.end());
        m_doc->ReorderObjects(selectionIndices);
    }
}

void Controller::OnSelectionChanged()
{
    //  If we are editing text, then do nothing
    if (m_toolSet && m_toolSet->EditingText())
        return;

    //  Update text controls to reflect the current selection
    //  Scan the selection and set m_textLabelSelected/m_captionSelected
    m_textLabelSelected = false;
    m_captionSelected = false;
    std::vector<wxString> faceNames;
    std::vector<double> fontSizes;
    std::vector<uint32_t> uintColors;
    int boldFlag = 0;
    int italicFlag = 0;
    if (m_doc && m_doc->m_selection.size() > 0) {
        for (auto o: m_doc->m_selection) {
            MyStyledText *stptr;
            if (auto oa = lockAsAtom(o); oa && oa->m_label.size() > 0) {
                m_textLabelSelected = true;
                stptr = &oa->m_styledLabel;
            } else if (auto oc = lockAsCaption(o)) {
                m_captionSelected = true;
                stptr = &oc->m_styledText;
            } else continue;
            for (size_t idx = 0; idx < stptr->m_content.size(); ) {
                auto range = stptr->AttrForPos(idx);
                auto faceName = range.attr.GetFontFaceName();
                auto fontSize = range.attr.GetFractionalPointSize();
                auto textColor = range.attr.GetTextColour();
                uint32_t uintColor = (textColor.IsOk() ? textColor.GetRGBA() : 0);
                auto isBold = (range.attr.GetFontWeight() > wxFONTWEIGHT_NORMAL);
                auto isItalic = (range.attr.GetFontStyle() == wxFONTSTYLE_ITALIC);
                boldFlag = (idx == 0 ? isBold : (boldFlag == isBold ? isBold : 2));
                italicFlag = (idx == 0 ? isItalic : (italicFlag == isItalic ? isItalic : 2));
                if (std::find(faceNames.begin(), faceNames.end(), faceName) == faceNames.end())
                    faceNames.push_back(faceName);
                if (std::find(fontSizes.begin(), fontSizes.end(), fontSize) == fontSizes.end())
                    fontSizes.push_back(fontSize);
                if (std::find(uintColors.begin(), uintColors.end(), uintColor) == uintColors.end())
                    uintColors.push_back(uintColor);
                idx = range.end;
            }
        }
    }
    if (fontSizes.size() > 0) {
        m_tools[BOLD_ID]->Enable(true);
        m_tools[ITALIC_ID]->Enable(true);
        if (auto bp = dynamic_cast<MyBitmapToggleButton*>(m_tools[BOLD_ID])) {
            bp->SetValue(boldFlag == 1);
        }
        if (auto bp = dynamic_cast<MyBitmapToggleButton*>(m_tools[ITALIC_ID])) {
            bp->SetValue(italicFlag == 1);
        }
        auto fontMenu = dynamic_cast<MyOwnerDrawnComboBox*>(m_tools[FONTNAME_ID]);
        if (fontMenu) {
            std::vector<int> markedItems;
            for (auto faceName : faceNames) {
                int item;
                if (faceName == ".")
                    faceName = m_doc->GetDefaultFontName();
                if (faceName == ".")
                    item = 0;
                else
                    item = fontMenu->FindString(faceName);
                if (item != wxNOT_FOUND)
                    markedItems.push_back(item);
            }
            fontMenu->SetMarkedItems(markedItems);
            fontMenu->SetSelection(faceNames.size() == 1 && !markedItems.empty()
                ? markedItems.front() : wxNOT_FOUND);
        }

        auto sizeMenu = dynamic_cast<MyOwnerDrawnComboBox*>(m_tools[FONTSIZE_ID]);
        if (sizeMenu) {
            std::vector<int> markedItems;
            for (double fontSize : fontSizes) {
                const wxString size = wxString::Format("%g", fontSize);
                int item = sizeMenu->FindString(size);
                if (item == wxNOT_FOUND) {
                    int separator = sizeMenu->GetCount();
                    for (unsigned int candidate = 0; candidate < sizeMenu->GetCount(); ++candidate) {
                        if (sizeMenu->IsSeparator(static_cast<int>(candidate))) {
                            separator = candidate;
                            break;
                        }
                    }
                    item = sizeMenu->Insert(size, static_cast<unsigned int>(separator));
                    m_fontSizeChoices.insert(m_fontSizeChoices.begin() + separator, size);
                }
                markedItems.push_back(item);
            }
            sizeMenu->SetMarkedItems(markedItems);
            if (fontSizes.size() == 1 && !markedItems.empty()) {
                m_fontSizeCurrentChoice = markedItems.front();
                sizeMenu->SetSelection(m_fontSizeCurrentChoice);
            } else {
                m_fontSizeCurrentChoice = wxNOT_FOUND;
                sizeMenu->SetSelection(wxNOT_FOUND);
            }
        }
        auto colorBtn = dynamic_cast<MyColorButton*>(m_tools[TEXTCOLOR_ID]);
        if (colorBtn) {
            wxColour color;
            if (uintColors.size() == 1)
                color.SetRGBA(uintColors[0]);
            colorBtn->SetColor(color);
            colorBtn->Enable(true);
        } else {
            m_tools[TEXTCOLOR_ID]->Enable(false);
        }
        m_tools[FONTNAME_ID]->Enable(true);
        m_tools[FONTSIZE_ID]->Enable(true);
    } else {
        m_tools[BOLD_ID]->Enable(false);
        m_tools[ITALIC_ID]->Enable(false);
        m_tools[FONTNAME_ID]->Enable(false);
        m_tools[FONTSIZE_ID]->Enable(false);
        if (auto fontMenu = dynamic_cast<MyOwnerDrawnComboBox*>(m_tools[FONTNAME_ID])) {
            fontMenu->SetMarkedItems({});
            fontMenu->SetSelection(wxNOT_FOUND);
        }
        if (auto sizeMenu = dynamic_cast<MyOwnerDrawnComboBox*>(m_tools[FONTSIZE_ID])) {
            sizeMenu->SetMarkedItems({});
            sizeMenu->SetSelection(wxNOT_FOUND);
            m_fontSizeCurrentChoice = wxNOT_FOUND;
        }
    }

    //  Update infoNotebook
    UpdateObjectInfo(false);
}

void Controller::UpdateObjectInfo(bool valueOnly)
{
    //  Build the object info for selected objects
    if (!m_doc)
        return;
    std::vector<ObjectInfo> allInfoList;
    for (auto o: m_doc->m_selection) {
        auto os = o.lock();
        if (!os)
            continue;
        auto infoList = os->GetObjectInfoInDoc(m_doc);
        for (auto info: infoList) {
            for (int i = 0; i <= allInfoList.size(); i++) {
                if (i == allInfoList.size()) {
                    //  Append this info at the end
                    allInfoList.push_back(std::move(info));
                    break;
                }
                auto& ainfo = allInfoList[i];
                if (ainfo.type == info.type) {
                    if (!ainfo.multiple && ainfo.value != info.value)
                        ainfo.multiple = true;
                    ainfo.editable = ainfo.editable || info.editable;
                    break;
                }
            }
        }
    }
    if (valueOnly)
        m_infoNotebook->UpdateValues(std::move(allInfoList));
    else {
        std::sort(allInfoList.begin(), allInfoList.end(),
            [](const auto &a, const auto &b) { return (int)a.type < (int)b.type; });
        m_infoNotebook->ReloadPage(std::move(allInfoList), false);
    }
}

void Controller::SetNeedsDisplay(wxRect2DDouble rect)
{
    wxRect wrect;
    if (rect.m_width != 0.0) {
        rect = m_canvas->ConvertRectToFrame(rect);
        wrect = wxRect((int)rect.m_x, (int)rect.m_y, (int)rect.m_width, (int)rect.m_height);
        m_canvas->Refresh(true, &wrect);
    } else {
        m_canvas->Refresh();
    }
}
