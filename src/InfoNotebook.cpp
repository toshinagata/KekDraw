#include "InfoNotebook.h"
#include "Controller.h"
#include "Document.h"
#include "CObject.h"
#include "MyColorDialog.h"
#include <wx/wupdlock.h>
#include <wx/dcmemory.h>
#include <wx/graphics.h>

const int s_lineHeight = 22;
#if defined(__WXMAC__)
const int s_fontSize = 11;
#else
const int s_fontSize = 10;
#endif

static wxBitmap CreateMarkerBitmap(const Marker &marker, bool invert = false)
{
    constexpr int imageWidth = 60;
    constexpr int imageHeight = 16;

    wxImage transparentImage(imageWidth, imageHeight);
    transparentImage.InitAlpha();
    memset(transparentImage.GetAlpha(), 0, imageWidth * imageHeight);
    wxBitmap bitmap(transparentImage, 32);
    wxMemoryDC dc(bitmap);
    dc.SetBackground(*wxTRANSPARENT_BRUSH);
    dc.Clear();

    std::unique_ptr<wxGraphicsContext> gc(wxGraphicsContext::Create(dc));
    if (!gc)
        return bitmap;

    wxColour color = marker.m_color.IsOk() ? marker.m_color : *wxBLACK;
    double width = marker.m_width != 0.0 ? marker.m_width : 1.0;
    gc->SetPen(wxPen(color, width));
    gc->StrokeLine(8.0, 8.0, 36.0, 8.0);

    auto *commands = std::get_if<MyPathCommandList>(&marker.m_path.content);
    if (commands) {
        wxGraphicsPath path = gc->CreatePath();
        double scale = 1.2 * (invert ? -1 : 1);
        double anchorX = (invert ? 8 : 36.0);
        double anchorY = 8.0;
        auto transform = [anchorX, anchorY, scale]
            (wxPoint2DDouble point) {
            return wxPoint2DDouble(anchorX + point.m_x * scale,
                anchorY + point.m_y * scale);
        };
        for (const auto &command : *commands) {
            switch (command.type) {
                case MyPathCommand::Type::MoveTo:
                    path.MoveToPoint(transform(command.point));
                    break;
                case MyPathCommand::Type::LineTo:
                    path.AddLineToPoint(transform(command.point));
                    break;
                case MyPathCommand::Type::CurveTo:
                    path.AddCurveToPoint(
                        transform(command.cpoint1),
                        transform(command.cpoint2),
                        transform(command.point));
                    break;
                case MyPathCommand::Type::Close:
                    path.CloseSubpath();
                    break;
            }
        }
        if (marker.m_fillColor.IsOk()) {
            gc->SetBrush(wxBrush(marker.m_fillColor));
            gc->DrawPath(path);
        } else {
            gc->StrokePath(path);
        }
    }
    dc.SelectObject(wxNullBitmap);
    return bitmap;
}

InfoNotebook::InfoNotebook(Controller *controller)
    : wxNotebook(controller->m_infoPanel, wxID_ANY)
{
    m_controller = controller;

    //  Document info page
    m_documentPage = new wxScrolled<wxPanel>(this, wxID_ANY);
    AddPage(m_documentPage, _("Document"));
    m_documentPage->SetScrollRate(FromDIP(5), FromDIP(5));
    m_documentPage->SetBackgroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOW));

    //  Object info page
    m_objectPage = new wxScrolled<wxPanel>(this, wxID_ANY);
    AddPage(m_objectPage, _("Object"));
    m_objectPage->SetScrollRate(FromDIP(5), FromDIP(5));
    m_objectPage->SetBackgroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOW));

    Bind(wxEVT_NOTEBOOK_PAGE_CHANGING, &InfoNotebook::OnPageChanging, this);
    Bind(wxEVT_NOTEBOOK_PAGE_CHANGED, &InfoNotebook::OnPageChanged, this);

    //  Notebook title
    auto* text = new wxStaticText(controller->m_infoPanel, wxID_ANY, _("Properties"),
        wxDefaultPosition, wxDefaultSize, wxALIGN_CENTER_HORIZONTAL);
    //  Fit this to the parent panel
    auto* sizer = new wxBoxSizer(wxVERTICAL);
    sizer->Add(text, 0, wxEXPAND | wxALL, FromDIP(5));
    sizer->Add(this, 1, wxEXPAND);
    m_controller->m_infoPanel->SetSizer(sizer);
    SetSelection(1);  //  Show "Object" page   
}

void InfoNotebook::ReloadPage(const std::vector<ObjectInfo> &infoList, bool isDocument)
{
    enum ValueType {
        Int, Double, String, Point, Marker, Color,
        StaticInt, StaticDouble, StaticString, StaticPoint,
        FontMenu,
        None
    };
    auto &page = (isDocument ? m_documentPage : m_objectPage);
    auto &infoMap = (isDocument ? m_documentInfoMap : m_objectInfoMap);
    if (isDocument)
        m_documentFocus = nullptr;
    else
        m_objectFocus = nullptr;

    //  Freeze updating window until the entire page is reloaded
    auto locker = std::make_unique<wxWindowUpdateLocker>(page);

    page->DestroyChildren();
    m_ctrlMap.clear();
    infoMap.clear();
    wxFont font = *wxNORMAL_FONT;
    font.SetPointSize(s_fontSize);
    auto sizer = new wxBoxSizer(wxVERTICAL);
    for (auto &info: infoList) {
        wxControl *ctrl = nullptr;
        wxString title = ObjectInfo::NameForType(info.type);
        wxStaticText *text = nullptr;
        //  {Start,End}Marker{SX,SY} packs two controls in one line
        wxStaticText *text2 = nullptr;
        wxControl *ctrl2 = nullptr;
        std::optional<wxString> strValue;
        bool alreadyRegistered = false;
        if (info.type == ObjectInfo::DocFontName) {
            auto choice = new MyOwnerDrawnComboBox(page, (int)info.type,
                wxDefaultPosition, FromDIP(wxSize(110, s_lineHeight)));
            choice->Append(Controller::g_defaultFontDescriptiveName);
            for (auto n: Controller::g_installedFontNames)
                choice->Append(n);
            wxString fontName;
            if (auto p = std::get_if<std::string>(&info.value)) {
                fontName = wxString::FromUTF8(*p);
                if (fontName == ".")
                    fontName = Controller::g_defaultFontDescriptiveName;
            }
            if (info.multiple)
                fontName = "";
            if (fontName != "") {
                choice->SetStringSelection(fontName);
            } else choice->SetSelection(wxNOT_FOUND);
            ctrl = choice;  //  Downcast to wxControl*
            ctrl->SetFont(font);
            if (!info.editable)
                ctrl->Enable(false);
        } else if (info.type == ObjectInfo::Type::StartMarker ||
                   info.type == ObjectInfo::Type::EndMarker) {
            auto choice = new MyOwnerDrawnComboBox(page, (int)info.type,
                wxDefaultPosition, FromDIP(wxSize(80, s_lineHeight)));
            choice->Append("(none)");
            bool invert = (info.type == ObjectInfo::Type::StartMarker);
            for (int i = 0; i < Document::NumberOfMarkers(); ++i) {
                choice->Append(wxEmptyString);
                const class Marker *marker = Document::MarkerForIndex(i);
                if (marker)
                    choice->SetItemBitmap(i + 1, CreateMarkerBitmap(*marker, invert));
            }
            if (auto ip = std::get_if<int>(&info.value)) {
                if (info.multiple)
                    choice->SetSelection(wxNOT_FOUND);
                else
                    choice->SetSelection(*ip + 1);
            }
            ctrl = choice;
            ctrl->SetFont(font);
            if (!info.editable)
                ctrl->Enable(false);
        } else if (info.type == ObjectInfo::StrokeColor) {
            wxColour color;
            auto uip = std::get_if<uint32_t>(&info.value);
            if (!info.multiple && uip) {
                color.SetRGBA(*uip);
            }
            auto colorBtn = new MyColorButton(page, (int)info.type, color,
                wxDefaultPosition, FromDIP(wxSize(80, s_lineHeight)));
            ctrl = colorBtn;  // Downcast to wxControl*
        } else if (info.type == ObjectInfo::FillColor) {
            ColorDesc colorDesc;
            auto dsp = std::get_if<ColorDesc>(&info.value);
            if (!info.multiple && dsp) {
                colorDesc = *dsp;
            }
            auto colorBtn = new MyColorButton(page, (int)info.type, *wxWHITE,
                wxDefaultPosition, FromDIP(wxSize(80, s_lineHeight)));
            SetColorDescToColorButton(colorBtn, colorDesc);
            ctrl = colorBtn;  // Downcast to wxControl*
        } else if (auto ip = std::get_if<int>(&info.value)) {
            strValue = wxString::Format("%d", *ip);
        } else if (auto uip = std::get_if<uint32_t>(&info.value)) {
            strValue = wxString::Format("%ul", *uip);
        } else if (auto dp = std::get_if<double>(&info.value)) {
            //  TODO: we may want customized format
            if (info.type == ObjectInfo::Type::Rotation ||
                info.type == ObjectInfo::Type::SkewAngle ||
                info.type == ObjectInfo::Type::StartAngle ||
                info.type == ObjectInfo::Type::CenterAngle) {
                //  Convert turn to degree
                strValue = wxString::Format("%g", *dp * 360.0);
            } else if (info.type == ObjectInfo::Type::StartMarkerSX ||
                info.type == ObjectInfo::Type::EndMarkerSX) {
                //  Pack two controls in one line
                strValue = wxString::Format("%g", *dp);
                if (info.multiple)
                    strValue = "";
                ctrl = new wxTextCtrl(page, (int)info.type, strValue.value(),
                    wxDefaultPosition, FromDIP(wxSize(40, s_lineHeight)),
                    wxTE_PROCESS_ENTER);
                ctrl->SetFont(font);
                ObjectInfo::Type type2 = (ObjectInfo::Type)((int)info.type + 1);
                wxString title2 = ObjectInfo::NameForType(type2);
                text2 = new wxStaticText(page, wxID_ANY, title2);
                ctrl2 = new wxTextCtrl(page, type2, strValue.value(),
                    wxDefaultPosition, FromDIP(wxSize(40, s_lineHeight)),
                    wxTE_PROCESS_ENTER);
                ctrl2->SetFont(font);
            } else if (info.type == ObjectInfo::Type::StartMarkerSY ||
                info.type == ObjectInfo::Type::EndMarkerSY) {
                //  The control has already been created
                ctrl = m_ctrlMap[info.type];
                alreadyRegistered = true;
            } else {
                strValue = wxString::Format("%g", *dp);
            }
        } else if (auto sp = std::get_if<std::string>(&info.value)) {
            strValue = wxString::FromUTF8(*sp);
        } else if (auto wp = std::get_if<std::wstring>(&info.value)) {
            strValue = *wp;
        }
        if (strValue.has_value() && !ctrl) {
            if (info.multiple)
                strValue = "";
            ctrl = new wxTextCtrl(page, (int)info.type, strValue.value(),
                wxDefaultPosition, FromDIP(wxSize(80, s_lineHeight)),
                wxTE_PROCESS_ENTER);
            ctrl->SetFont(font);
            if (!info.editable)
                ctrl->Enable(false);
        }
        if (!ctrl)
            continue;
        auto hsizer = new wxBoxSizer(wxHORIZONTAL);
        if (!alreadyRegistered)
            text = new wxStaticText(page, wxID_ANY, title);
        if (text2 && ctrl2) {
            hsizer->AddStretchSpacer(1);
            hsizer->Add(text, 0, wxALIGN_CENTRE_VERTICAL | wxRIGHT, FromDIP(2));
            hsizer->Add(ctrl, 0, wxEXPAND | wxRIGHT, FromDIP(4));
            hsizer->Add(text2, 0, wxALIGN_CENTRE_VERTICAL | wxRIGHT, FromDIP(2));
            hsizer->Add(ctrl2, 0, wxEXPAND);
            m_ctrlMap[(int)info.type] = ctrl;
            m_ctrlMap[(int)info.type + 1] = ctrl2;
        } else if (!alreadyRegistered) {
            hsizer->Add(text, 1, wxALIGN_CENTRE_VERTICAL | wxALIGN_LEFT);
            hsizer->Add(ctrl, 0, wxEXPAND);
            m_ctrlMap[(int)info.type] = ctrl;
        }
        infoMap[(int)info.type] = info;  //  Copy
        if (dynamic_cast<wxTextCtrl*>(ctrl)) {
            ctrl->Bind(wxEVT_TEXT_ENTER, &InfoNotebook::OnFinalizeTextEdit, this);
            ctrl->Bind(wxEVT_KILL_FOCUS, &InfoNotebook::OnFinalizeTextEdit, this);
        } else if (dynamic_cast<MyOwnerDrawnComboBox*>(ctrl)) {
            if (info.type == ObjectInfo::Type::StartMarker ||
                info.type == ObjectInfo::Type::EndMarker)
                ctrl->Bind(wxEVT_COMBOBOX, &InfoNotebook::OnChooseMarker, this);
            else
                ctrl->Bind(wxEVT_COMBOBOX, &InfoNotebook::OnChooseFontName, this);
        } else if (dynamic_cast<MyColorButton*>(ctrl)) {
            ctrl->Bind(wxEVT_BUTTON, &InfoNotebook::OnColorButton, this);
        }
        if (ctrl2) {
            ctrl2->Bind(wxEVT_TEXT_ENTER, &InfoNotebook::OnFinalizeTextEdit, this);
            ctrl2->Bind(wxEVT_KILL_FOCUS, &InfoNotebook::OnFinalizeTextEdit, this);
        }
        sizer->Add(hsizer, 0, wxEXPAND | wxALL, FromDIP(2));
    }
    locker.reset();
    page->SetSizer(sizer, true);
    page->FitInside();
    page->Layout();
    page->AdjustScrollbars();
    CallAfter([page]() { page->Refresh(false); });
}

void InfoNotebook::OnPageChanging(wxBookCtrlEvent& event)
{
    const int oldSelection = event.GetOldSelection();
    if (oldSelection != wxNOT_FOUND) {
        wxWindow* oldPage = GetPage(static_cast<size_t>(oldSelection));
        wxWindow* focus = wxWindow::FindFocus();
        for (wxWindow* window = focus; window; window = window->GetParent()) {
            if (window == oldPage) {
                if (oldSelection == 0)
                    m_documentFocus = focus;
                else if (oldSelection == 1)
                    m_objectFocus = focus;
                break;
            }
        }
    }
    event.Skip();
}

void InfoNotebook::OnPageChanged(wxBookCtrlEvent& event)
{
    const int selection = event.GetSelection();
    CallAfter([this, selection]() {
        if (GetSelection() != selection)
            return;
        wxWindow* focus = selection == 0 ? m_documentFocus
            : selection == 1 ? m_objectFocus : nullptr;
        if (focus && focus->IsShownOnScreen() && focus->IsEnabled())
            focus->SetFocus();
    });
    event.Skip();
}

void InfoNotebook::SetColorDescToColorButton(MyColorButton *btn, const ColorDesc &desc)
{
    wxColour col;
    wxGraphicsGradientStops wxstops;
    if (desc.IsGradient() &&
        ColorDesc::CalcWxGradientStops(desc.gradientStops, wxstops)) {
        btn->SetGradientStops(wxstops);
    } else if (desc.type == ColorDesc::Type::Single) {
        col.SetRGBA(desc.rgba);
        btn->SetColor(col);
    } else {
        btn->SetColor(col);
    }
}

void InfoNotebook::UpdateValue(const ObjectInfo &info)
{
    if (m_ctrlMap.count((int)info.type) == 0)
        return;
    auto ctrl = m_ctrlMap[(int)info.type];
    bool isDocument = ((int)info.type >= ObjectInfo::DocInfoTypeFirst &&
        (int)info.type <= ObjectInfo::DocInfoTypeEnd);
    auto &infoMap = (isDocument ? m_documentInfoMap : m_objectInfoMap);
    infoMap[(int)info.type] = info; //  Copy
    std::optional<wxString> strValue;
    if (info.type == ObjectInfo::Type::StartMarker ||
        info.type == ObjectInfo::Type::EndMarker) {
        if (auto cctrl = dynamic_cast<MyOwnerDrawnComboBox*>(ctrl)) {
            if (info.multiple)
                cctrl->SetSelection(wxNOT_FOUND);
            else if (auto ip = std::get_if<int>(&info.value))
                cctrl->SetSelection(*ip + 1);
        }
        return;
    } else if (info.type == ObjectInfo::DocFontName) {
        if (auto p = std::get_if<std::string>(&info.value)) {
            auto str = wxString::FromUTF8(*p);
            auto cctrl = dynamic_cast<MyOwnerDrawnComboBox*>(ctrl);
            if (cctrl)
                cctrl->SetStringSelection(str);
        }
    } else if (auto ip = std::get_if<int>(&info.value)) {
        strValue = wxString::Format("%d", *ip);
    } else if (auto uip = std::get_if<uint32_t>(&info.value)) {
        if (info.type == ObjectInfo::Type::StrokeColor)
            strValue = wxString::Format("%08X", *uip);
        else
            strValue = wxString::Format("%ul", *uip);
    } else if (auto dp = std::get_if<double>(&info.value)) {
        //  TODO: we may want customized format
        if (info.type == ObjectInfo::Type::Rotation ||
            info.type == ObjectInfo::Type::SkewAngle ||
            info.type == ObjectInfo::Type::StartAngle ||
            info.type == ObjectInfo::Type::CenterAngle) {
            //  Convert turn to degree
            strValue = wxString::Format("%g", *dp * 360.0);
        } else {
            strValue = wxString::Format("%g", *dp);
        }
    } else if (auto sp = std::get_if<std::string>(&info.value)) {
        strValue = wxString::FromUTF8(*sp);
    } else if (auto wp = std::get_if<std::wstring>(&info.value)) {
        strValue = *wp;
    }
    if (strValue.has_value()) {
        if (info.multiple)
            strValue = "";
        auto tctrl = dynamic_cast<wxTextCtrl*>(ctrl);
        if (tctrl)
            tctrl->SetValue(strValue.value());
    }
}

void InfoNotebook::UpdateValues(const std::vector<ObjectInfo> &infoList)
{
    //  Freeze updating window until all page is reloaded
    wxWindowUpdateLocker lock(GetCurrentPage());

    for (auto info: infoList)
        UpdateValue(info);
}

void InfoNotebook::OnFinalizeTextEdit(wxEvent &event)
{
    ObjectInfo::Type type = (ObjectInfo::Type)event.GetId();
    ObjectInfo info;
    wxTextCtrl *ctrl = dynamic_cast<wxTextCtrl*>(event.GetEventObject());
    if (!ctrl) {
        event.Skip();
        return;
    }
    wxString str = ctrl->GetValue();
    //  Look for the original ObjectInfo
    ObjectInfo *oinfo = nullptr;
    if (m_objectInfoMap.count((int)type) > 0) {
        oinfo = &m_objectInfoMap[(int)type];
    } else if (m_documentInfoMap.count((int)type) > 0) {
        oinfo = &m_documentInfoMap[(int)type];
    }
    if (!oinfo) {
        event.Skip();
        return;
    }
    if (auto dp = std::get_if<double>(&oinfo->value)) {
        //  Double value
        double d;
        if (!str.ToDouble(&d)) {
            ctrl->SetValue(wxString::Format("%g", *dp));
            event.Skip();
            return;
        }
        double scale = 1.0;
        //  Clamp the value if necessary
        if (type == ObjectInfo::Type::LineWidth) {
            d = std::clamp(d, 0.0, 100.0);
        } else if (type == ObjectInfo::Type::DocBondLength) {
            d = std::clamp(d, 1.0, 200.0);
        } else if (type == ObjectInfo::Type::DocBondWidth) {
            d = std::clamp(d, 0.01, 100.0);
        } else if (type == ObjectInfo::Type::DocBondSpacing) {
            d = std::clamp(d, -1.0, 200.0);
        } else if (type == ObjectInfo::Type::DocMarginWidth) {
            d = std::clamp(d, 0.01, 20.0);
        } else if (type == ObjectInfo::Type::DocFontSize) {
            d = std::clamp(d, 2.0, 200.0);
        } else if (type == ObjectInfo::Type::DocWedgeWidth) {
            d = std::clamp(d, 0.01, 100.0);
        } else if (type == ObjectInfo::Type::WedgeWidth) {
            d = std::clamp(d, 0.0, 100.0);
        } else if (type == ObjectInfo::Type::DocHashSpacing) {
            d = std::clamp(d, 0.01, 20.0);
        } else if (type == ObjectInfo::Type::HashSpacing) {
            d = std::clamp(d, 0.0, 20.0);
        } else if (type == ObjectInfo::Type::DocBoldWidth) {
            d = std::clamp(d, 0.01, 100.0);
        } else if (type == ObjectInfo::Type::BoldWidth) {
            d = std::clamp(d, 0.0, 100.0);
        } else if (type == ObjectInfo::Type::Rotation ||
            type == ObjectInfo::Type::SkewAngle ||
            type == ObjectInfo::Type::StartAngle ||
            type == ObjectInfo::Type::CenterAngle) {
            d = d - std::floor(d / 720.0) * 720.0;
            if (d >= 360.0)
                d -= 720.0;
            scale = 1.0 / 360.0;
        }
        ctrl->SetValue(wxString::Format("%g", d));
        info.value = d * scale;
        info.type = type;
    } else if (auto ip = std::get_if<int>(&oinfo->value)) {
        //  integer value
        int i;
        if (!str.ToInt(&i)) {
            ctrl->SetValue(wxString::Format("%d", *ip));
            event.Skip();
            return;
        }
        //  Clamp the value if necessary
        if (type == ObjectInfo::Type::BondStyle) {
            i = std::clamp(i, 0, 4);
        } else if (type == ObjectInfo::Type::BondOrder) {
            i = std::clamp(i, 1, 4);
        } else if (type == ObjectInfo::Type::BondAlign) {
            i = std::clamp(i, 0, 2);
        }
        ctrl->SetValue(wxString::Format("%d", i));
        info.value = i;
        info.type = type;
    } else if (auto uip = std::get_if<uint32_t>(&oinfo->value)) {
        //  unsigned integer value
        uint32_t ui;
        if (type == ObjectInfo::Type::StrokeColor) {
            if (!str.ToUInt(&ui, 16)) {
                ctrl->SetValue(wxString::Format("%08X", *uip));
                event.Skip();
                return;
            }
            ctrl->SetValue(wxString::Format("%08X", ui));
        } else {
            if (!str.ToUInt(&ui)) {
                ctrl->SetValue(wxString::Format("%ul", *uip));
                event.Skip();
                return;
            }
           //  TODO: Clamp the value if necessary
            ctrl->SetValue(wxString::Format("%d", ui));
        }
        info.value = ui;
        info.type = type;
    }
    if (info.type == oinfo->type && 
        ((info.multiple && str == "") || info.value == oinfo->value)) {
        //  Value has not chaned
        event.Skip();
        return;
    }
    if (info.type != ObjectInfo::Type::None && m_controller && m_controller->m_doc)
        m_controller->m_doc->ApplyObjectInfo(info);
    event.Skip();
}

void InfoNotebook::OnChooseFontName(wxCommandEvent &event)
{
    ObjectInfo::Type type = (ObjectInfo::Type)event.GetId();
    ObjectInfo info;
    MyOwnerDrawnComboBox *choice = dynamic_cast<MyOwnerDrawnComboBox*>(event.GetEventObject());
    if (!choice) {
        event.Skip();
        return;
    }
    wxString str = choice->GetValue();
    info.type = type;
    if (type == ObjectInfo::Type::DocFontName) {
        if (str == Controller::g_defaultFontDescriptiveName)
            str = ".";
        info.value = str.ToStdString();
    }
    if (m_controller && m_controller->m_doc) {
        m_controller->m_doc->ApplyObjectInfo(info);
        m_controller->UpdateFontRecords();
    }
    event.Skip();
}

void InfoNotebook::OnChooseMarker(wxCommandEvent &event)
{
    ObjectInfo::Type type = (ObjectInfo::Type)event.GetId();
    auto choice = dynamic_cast<MyOwnerDrawnComboBox*>(event.GetEventObject());
    if (!choice) {
        event.Skip();
        return;
    }

    ObjectInfo info;
    info.type = type;
    info.value = choice->GetSelection() - 1;
    if (m_controller && m_controller->m_doc)
        m_controller->m_doc->ApplyObjectInfo(info);
    event.Skip();
}

void InfoNotebook::OnColorButton(wxCommandEvent &event)
{
    ObjectInfo::Type type = (ObjectInfo::Type)event.GetId();
    ObjectInfo info;
    MyColorButton *btn = dynamic_cast<MyColorButton*>(event.GetEventObject());
    if (!btn)
        return;
    ObjectInfo *oinfo = nullptr;
    if (m_objectInfoMap.count((int)type) > 0) {
        oinfo = &m_objectInfoMap[(int)type];
    } else if (m_documentInfoMap.count((int)type) > 0) {
        oinfo = &m_documentInfoMap[(int)type];
    }
    if (!oinfo)
        return;
    ColorDesc oldColorDesc;
    if (auto uip = std::get_if<uint32_t>(&oinfo->value)) {
        oldColorDesc.type = ColorDesc::Type::Single;
        oldColorDesc.rgba = *uip;
    } else if (auto dcp = std::get_if<ColorDesc>(&oinfo->value)) {
        oldColorDesc = *dcp;
    } else return;
    if (oinfo->multiple) {
        oldColorDesc.type = ColorDesc::Type::Single;
        oldColorDesc.rgba = 0xffffffff;
    }
    MyColorDialog colorDialog(this, oldColorDesc, nullptr,
        (type == ObjectInfo::Type::StrokeColor));
    auto ret = colorDialog.ShowModal();
    if (ret != wxID_OK) return;
    ColorDesc newDesc = colorDialog.GetColorDesc();
    if (type == ObjectInfo::Type::StrokeColor)
        info.value = newDesc.rgba;
    else
        info.value = newDesc;
    if (oinfo->value != info.value) {
        info.type = type;
        if (m_controller && m_controller->m_doc) {
            m_controller->m_doc->ApplyObjectInfo(info);
        }
        SetColorDescToColorButton(btn, newDesc);
    }
}
