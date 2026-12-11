#include "ImageExportSettings.h"
#include "Document.h"
#include "Image.h"

#include <wx/valgen.h>
#include <wx/valnum.h>
#include <wx/config.h>

#include <limits>

ImageExportSettings ImageExportSettings::g_imageExportSettings;

void ImageExportSettings::LoadFromConfig()
{
    wxConfigBase* config = wxConfigBase::Get();
    auto readInt = [config](const wxString &key, int *ip) {
        long lval = static_cast<long>(*ip);
        auto retval = config->Read(key, &lval);
        *ip = static_cast<int>(lval);
        return retval;
    };
    readInt("Export/margin", &margin);
    config->Read("Export/transparentBackground", &transparentBackground);
    readInt("Export/resolution", &resolution);
    config->Read("Export/resampleImages", &resampleImages);
    readInt("Export/resampleFormat", &resampleFormat);
    readInt("Export/resampleResolution", &resampleResolution);
    readInt("Export/jpegQuality", &jpegQuality);
    readInt("Export/targetWidth", &targetWidth);
    readInt("Export/targetHeight", &targetHeight);
    config->Read("Export/xScalePercent", &xScalePercent);
    config->Read("Export/yScalePercent", &yScalePercent);
    config->Read("Export/keepAspectRatio", &keepAspectRatio);
    config->Read("Export/convertTextToPath", &convertTextToPath);
    config->Read("Export/selectionOnly", &selectionOnly);
    config->Read("Export/separateImages", &separateImages);
}

void ImageExportSettings::SaveToConfig() const
{
    wxConfigBase* config = wxConfigBase::Get();
    config->Write("Export/margin", static_cast<long>(margin));
    config->Write("Export/transparentBackground", transparentBackground);
    config->Write("Export/resolution", static_cast<long>(resolution));
    config->Write("Export/resampleImages", resampleImages);
    config->Write("Export/resampleFormat", static_cast<long>(resampleFormat));
    config->Write("Export/resampleResolution", static_cast<long>(resampleResolution));
    config->Write("Export/jpegQuality", static_cast<long>(jpegQuality));
    config->Write("Export/targetWidth", static_cast<long>(targetWidth));
    config->Write("Export/targetHeight", static_cast<long>(targetHeight));
    config->Write("Export/xScalePercent", xScalePercent);
    config->Write("Export/yScalePercent", yScalePercent);
    config->Write("Export/keepAspectRatio", keepAspectRatio);
    config->Write("Export/convertTextToPath", convertTextToPath);
    config->Write("Export/selectionOnly", selectionOnly);
    config->Write("Export/separateImages", separateImages);
    config->Flush();
}

ImageExportSettingsDialog::ImageExportSettingsDialog(
    wxWindow *parent, Document *doc, int flags)
    : wxDialog(parent, wxID_ANY, _("Export Settings")),
    m_doc(doc), m_flags(flags), m_scaleInputTimer(this)
{
    Bind(wxEVT_TIMER, &ImageExportSettingsDialog::OnScaleInputTimer, this,
        m_scaleInputTimer.GetId());
    Bind(wxEVT_BUTTON, [this](wxCommandEvent& event) {
        FlushPendingScaleInput();
        event.Skip();
    }, wxID_OK);
    
    auto &settings = ImageExportSettings::g_imageExportSettings;
    settings.LoadFromConfig();
    auto vsizer = new wxBoxSizer(wxVERTICAL);
    wxFont font = *wxNORMAL_FONT;
    font.SetPointSize(10);
    auto panelSizer = new wxBoxSizer(wxVERTICAL);
    auto borderPanel = new wxPanel(this, wxID_ANY, wxDefaultPosition, wxDefaultSize,
        wxBORDER_SUNKEN);
    m_boundLabel = new wxStaticText(borderPanel, wxID_ANY, "", wxDefaultPosition,
        wxSize(240, -1));
    m_boundLabel->SetFont(font);
    panelSizer->Add(m_boundLabel, 1, wxEXPAND | wxALL, FromDIP(4));
    borderPanel->SetSizer(panelSizer);
    vsizer->Add(borderPanel, 0, wxEXPAND | wxALL, FromDIP(5));
    if (flags & ASK_SELECTION_ONLY) {
        m_selectionOnlyCheck = new wxCheckBox(this, wxID_ANY,
            _("Selection Only"),
            wxDefaultPosition, wxSize(-1, -1), 0,
            wxGenericValidator(&settings.selectionOnly));
        vsizer->Add(m_selectionOnlyCheck, 0, wxALL | wxEXPAND, FromDIP(5));
        if (doc->m_selection.size() == 0) {
            m_selectionOnlyCheck->SetValue(false);
            settings.selectionOnly = false;
            m_selectionOnlyCheck->Enable(false);
        }
    }
    if (flags & (ASK_SELECTION_ONLY | ALWAYS_SELECTION_ONLY)) {
        auto hsizer = new wxBoxSizer(wxHORIZONTAL);
        m_marginLabel = new wxStaticText(this, wxID_ANY, _("Margin width (pixels)"));
        m_marginText = new wxTextCtrl(this, wxID_ANY, 
            wxString::Format(wxT("%d"), settings.margin),
            wxDefaultPosition, wxSize(FromDIP(60), -1), 0, 
            wxIntegerValidator<int>(&settings.margin, wxNUM_VAL_DEFAULT));
        hsizer->Add(m_marginLabel, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, FromDIP(10));
        hsizer->Add(m_marginText, 1, wxEXPAND);
        vsizer->Add(hsizer, 0, wxALL | wxEXPAND, FromDIP(5));
    }
    if (flags & ASK_BACKGROUND) {
        m_backgroundCheck = new wxCheckBox(this, wxID_ANY,
            _("Transparent background"),
            wxDefaultPosition, wxSize(-1, -1), 0,
            wxGenericValidator(&settings.transparentBackground));
        vsizer->Add(m_backgroundCheck, 0, wxALL | wxEXPAND, FromDIP(5));
    }
    if (flags & (ASK_RESAMPLE_IMAGE | ASK_PNG_JPEG)) { 
        if (flags & ASK_RESAMPLE_IMAGE) {
            m_resampleCheck = new wxCheckBox(this, wxID_ANY,
                _("Resample images"),
                wxDefaultPosition, wxSize(-1, -1), 0,
                wxGenericValidator(&settings.resampleImages));
            vsizer->Add(m_resampleCheck, 0, wxALL | wxEXPAND, FromDIP(5));
        }
        auto hsizer = new wxBoxSizer(wxHORIZONTAL);
        wxArrayString formats = { "PNG", "JPEG" };
        auto str = (flags & ASK_RESAMPLE_IMAGE ? _("Resample format") : _("Bitmap format"));
        m_formatLabel = new wxStaticText(this, wxID_ANY, str);
        settings.resampleFormat =
            std::clamp(settings.resampleFormat,wxNOT_FOUND, (int)(formats.size()) - 1);
        m_formatChoice = new wxChoice(this, wxID_ANY,
            wxDefaultPosition, wxDefaultSize,
            formats, 0,
            wxGenericValidator(&settings.resampleFormat));
        hsizer->Add(m_formatLabel, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, FromDIP(10));
        hsizer->Add(m_formatChoice, 1, wxEXPAND);
        vsizer->Add(hsizer, 0, wxALL | wxEXPAND, FromDIP(5));
        if (flags & ASK_RESAMPLE_IMAGE) {
            auto hsizer2 = new wxBoxSizer(wxHORIZONTAL);
            m_maxResLabel = new wxStaticText(this, wxID_ANY, _("Max resolution (1-9600)"));
            m_maxResText = new wxTextCtrl(this, wxID_ANY, 
                wxString::Format(wxT("%d"), settings.resampleResolution),
                wxDefaultPosition, wxSize(FromDIP(60), -1), 0, 
                wxIntegerValidator<int>(&settings.resampleResolution, 1, 9600, wxNUM_VAL_DEFAULT));
            hsizer2->Add(m_maxResLabel, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, FromDIP(10));
            hsizer2->Add(m_maxResText, 1, wxEXPAND);
            vsizer->Add(hsizer2, 0, wxALL | wxEXPAND, FromDIP(5));
        }
    }
    if (flags & ASK_PNG_JPEG) {
        auto hsizer = new wxBoxSizer(wxHORIZONTAL);
        m_targetWidthLabel = new wxStaticText(this, wxID_ANY, _("Target width"));
        m_targetWidthText = new wxTextCtrl(this, wxID_ANY, 
            wxString::Format(wxT("%d"), settings.targetWidth),
            wxDefaultPosition, wxSize(FromDIP(70), -1), 0, 
            wxIntegerValidator<int>(&settings.targetWidth, 1, 100000, wxNUM_VAL_DEFAULT));
        hsizer->Add(m_targetWidthLabel, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, FromDIP(10));
        hsizer->Add(m_targetWidthText, 1, wxEXPAND);
        m_xScaleLabel = new wxStaticText(this, wxID_ANY, _("Scale (%)"));
        wxFloatingPointValidator<double> val(2, &settings.xScalePercent);
        val.SetRange(0, 10000);
        m_xScaleText = new wxTextCtrl(this, wxID_ANY, 
            wxString::Format(wxT("%g"), settings.xScalePercent),
            wxDefaultPosition, wxSize(FromDIP(70), -1), 0, val);
        hsizer->Add(m_xScaleLabel, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT | wxLEFT, 10);
        hsizer->Add(m_xScaleText, 1, wxEXPAND);
        vsizer->Add(hsizer, 0, wxALL | wxEXPAND, FromDIP(5));
        auto hsizer2 = new wxBoxSizer(wxHORIZONTAL);
        m_targetHeightLabel = new wxStaticText(this, wxID_ANY, _("Target height"));
        m_targetHeightText = new wxTextCtrl(this, wxID_ANY, 
            wxString::Format(wxT("%d"), settings.targetHeight),
            wxDefaultPosition, wxSize(FromDIP(70), -1), 0, 
            wxIntegerValidator<int>(&settings.targetHeight, 1, 100000, wxNUM_VAL_DEFAULT));
        hsizer2->Add(m_targetHeightLabel, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, FromDIP(10));
        hsizer2->Add(m_targetHeightText, 0, wxEXPAND);
        m_yScaleLabel = new wxStaticText(this, wxID_ANY, _("Scale (%)"));
        wxFloatingPointValidator<double> val2(2, &settings.yScalePercent);
        val2.SetRange(0, 10000);
        m_yScaleText = new wxTextCtrl(this, wxID_ANY, 
            wxString::Format(wxT("%g"), settings.yScalePercent),
            wxDefaultPosition, wxSize(FromDIP(70), -1), 0, val2);
        hsizer2->Add(m_yScaleLabel, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT | wxLEFT, 10);
        hsizer2->Add(m_yScaleText, 1, wxEXPAND);
        vsizer->Add(hsizer2, 0, wxALL | wxEXPAND, FromDIP(5));
        m_keepAspectCheck = new wxCheckBox(this, wxID_ANY,
            _("Keep aspect ratio"),
            wxDefaultPosition, wxSize(-1, -1), 0,
            wxGenericValidator(&settings.keepAspectRatio));
        vsizer->Add(m_keepAspectCheck, 0, wxALL | wxEXPAND, FromDIP(5));
        m_targetWidthText->Bind(wxEVT_TEXT, &ImageExportSettingsDialog::OnText, this);
        m_targetHeightText->Bind(wxEVT_TEXT, &ImageExportSettingsDialog::OnText, this);
        m_xScaleText->Bind(wxEVT_TEXT, &ImageExportSettingsDialog::OnText, this);
        m_yScaleText->Bind(wxEVT_TEXT, &ImageExportSettingsDialog::OnText, this);
    }
    if (flags & ASK_RESOLUTION) {
        auto hsizer = new wxBoxSizer(wxHORIZONTAL);
        m_resolutionLabel = new wxStaticText(this, wxID_ANY, _("Resolution (1-9600)"));
        m_resolutionText = new wxTextCtrl(this, wxID_ANY, 
            wxString::Format(wxT("%d"), settings.resolution),
            wxDefaultPosition, wxSize(FromDIP(60), -1), 0, 
            wxIntegerValidator<int>(&settings.resolution, 1, 9600, wxNUM_VAL_DEFAULT));
        hsizer->Add(m_resolutionLabel, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, FromDIP(10));
        hsizer->Add(m_resolutionText, 1, wxEXPAND);
        vsizer->Add(hsizer, 0, wxALL | wxEXPAND, FromDIP(5));
    }
    if (flags & (ASK_JPEG_QUALITY | ASK_RESAMPLE_IMAGE)) {
        auto hsizer = new wxBoxSizer(wxHORIZONTAL);
        m_jpegQualityLabel = new wxStaticText(this, wxID_ANY, _("JPEG Quality (0-100)"));
        m_jpegQualityText = new wxTextCtrl(this, wxID_ANY, 
            wxString::Format(wxT("%d"), settings.jpegQuality),
            wxDefaultPosition, wxSize(FromDIP(60), -1), 0, 
            wxIntegerValidator<int>(&settings.jpegQuality, 0, 100, wxNUM_VAL_DEFAULT));
        hsizer->Add(m_jpegQualityLabel, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, FromDIP(10));
        hsizer->Add(m_jpegQualityText, 1, wxEXPAND);
        vsizer->Add(hsizer, 0, wxALL | wxEXPAND, FromDIP(5));
    }
    if (flags & ASK_CONVERT_TEXT) {
        m_convertTextCheck = new wxCheckBox(this, wxID_ANY,
            _("Convert text to path (curve)"),
            wxDefaultPosition, wxSize(-1, -1), 0,
            wxGenericValidator(&settings.convertTextToPath));
        vsizer->Add(m_convertTextCheck, 0, wxALL | wxEXPAND, FromDIP(5));
    }
    if (flags & ASK_SEPARATE_IMAGE) {
        m_separateImageCheck = new wxCheckBox(this, wxID_ANY,
            _("Images in separate files"),
            wxDefaultPosition, wxSize(-1, -1), 0,
            wxGenericValidator(&settings.separateImages));
        vsizer->Add(m_separateImageCheck, 0, wxALL | wxEXPAND, FromDIP(5));
    }
    if (m_selectionOnlyCheck) {
        m_selectionOnlyCheck->SetValue(settings.selectionOnly);
        m_selectionOnlyCheck->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) {
            UpdateSelectionOnly();
        });
    }
    if (m_marginText) {
        m_marginText->Bind(wxEVT_TEXT, [this](wxCommandEvent&) {
            long margin;
            if (m_marginText->GetValue().ToLong(&margin) &&
                margin >= std::numeric_limits<int>::min() &&
                margin <= std::numeric_limits<int>::max()) {
                ImageExportSettings::g_imageExportSettings.margin =
                    static_cast<int>(margin);
                UpdateSelectionOnly();
            }
        });
    }
    if (m_resampleCheck) {
        m_resampleCheck->SetValue(settings.resampleImages);
        m_resampleCheck->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) {
            UpdateSelectionOnly();
        });
    }
    if (m_keepAspectCheck) {
        m_keepAspectCheck->SetValue(settings.keepAspectRatio);
        m_keepAspectCheck->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) {
            UpdateSelectionOnly();
        });
    }
    if (m_formatChoice) {
        m_formatChoice->SetSelection(settings.resampleFormat);
        m_formatChoice->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) {
            UpdateSelectionOnly();
        });
    }
    UpdateSelectionOnly();
    vsizer->Add(CreateButtonSizer(wxOK | wxCANCEL), 0, wxALL | wxALIGN_CENTER, FromDIP(10));
    SetSizerAndFit(vsizer); 
}

ImageExportSettingsDialog::~ImageExportSettingsDialog()
{
    ImageExportSettings::g_imageExportSettings.SaveToConfig();
}

void ImageExportSettingsDialog::CheckObjects(bool &hasImage, bool &hasText)
{
    auto handleObject = [this, &hasImage, &hasText](CObjSPtr obj) {
        if (!obj) return;
        auto type = obj->GetType();
        if (type == ObjectType::Image) {
            hasImage = true;
        } else if (type == ObjectType::Atom) {
            auto ap = static_cast<Atom *>(obj.get());
            if (ap->HasLabel())
                hasText = true;
        } else if (type == ObjectType::Caption) {
            hasText = true;
        }
        auto rect = obj->m_boundPara.EnclosingRect();
        if (m_boundRect.m_width == 0.0)
            m_boundRect = rect;
        else m_boundRect.Union(rect);
    };
    bool selectionOnly = ((m_flags & ALWAYS_SELECTION_ONLY) != 0);
    if (!selectionOnly && m_selectionOnlyCheck) {
        selectionOnly = m_selectionOnlyCheck->GetValue();
    }
    if (selectionOnly) {
        m_boundRect = {0, 0, 0, 0};
        for (auto o: m_doc->m_selection) {
            handleObject(o.lock());
        }
        const double margin = ImageExportSettings::g_imageExportSettings.margin;
        m_boundRect.Inset(-margin, -margin, -margin, -margin);
    } else {
        for (auto os: m_doc->m_objects) {
            handleObject(os);
        }
        const auto& pageSize = m_doc->GetSettings().pageSize;
        m_boundRect = MyRect2D(0.0, 0.0, pageSize.GetWidth(), pageSize.GetHeight());
    }
}

void ImageExportSettingsDialog::UpdateSelectionOnly()
{
    FlushPendingScaleInput();
    bool hasImage = false;
    bool hasText = false;
    CheckObjects(hasImage, hasText);
    const bool selectionOnly = (m_flags & ALWAYS_SELECTION_ONLY) ||
        (m_selectionOnlyCheck && m_selectionOnlyCheck->GetValue());
    if (m_flags & ASK_MARGIN) {
        if (m_marginLabel) m_marginLabel->Enable(selectionOnly);
        if (m_marginText)  m_marginText->Enable(selectionOnly);
    }
    if (m_flags & ASK_RESAMPLE_IMAGE) {
        bool enable = hasImage;
        if (m_resampleCheck) {
            m_resampleCheck->Enable(enable);
            enable = (enable && m_resampleCheck->GetValue());
        }
        if (m_maxResLabel)   m_maxResLabel->Enable(enable);
        if (m_maxResText)    m_maxResText->Enable(enable);
        if (m_formatLabel)   m_formatLabel->Enable(enable);
        if (m_formatChoice)  m_formatChoice->Enable(enable);
    }
    if (m_formatChoice) {
        bool enableJpeg = (m_formatChoice->GetSelection() == 1);
        if (m_jpegQualityLabel) m_jpegQualityLabel->Enable(enableJpeg);
        if (m_jpegQualityText)  m_jpegQualityText->Enable(enableJpeg);
    }
    if (m_convertTextCheck) m_convertTextCheck->Enable(hasText);
    if (m_separateImageCheck) m_separateImageCheck->Enable(hasImage);
    auto boundStr = wxString::Format("x:%.2f y:%.2f w:%.2f h:%.2f",
        m_boundRect.m_x, m_boundRect.m_y, m_boundRect.m_width, m_boundRect.m_height);
    if (m_boundLabel)
        m_boundLabel->SetLabel(boundStr);
    auto &settings = ImageExportSettings::g_imageExportSettings;
    settings.keepAspectRatio = (m_keepAspectCheck && m_keepAspectCheck->GetValue());
    if (m_boundRect.m_width > 0.0 && m_boundRect.m_height > 0.0) {
        if (settings.keepAspectRatio)
            settings.yScalePercent = settings.xScalePercent;
        settings.targetWidth = std::max(1, static_cast<int>(std::round(
            m_boundRect.m_width * settings.xScalePercent / 100.0)));
        settings.targetHeight = std::max(1, static_cast<int>(std::round(
            m_boundRect.m_height * settings.yScalePercent / 100.0)));
    }
    if (m_targetWidthText) {
        m_targetWidthText->ChangeValue(wxString::Format("%d", settings.targetWidth));
    }
    if (m_targetHeightText) {
        m_targetHeightText->ChangeValue(wxString::Format("%d", settings.targetHeight));
    }
    if (m_xScaleText) {
        m_xScaleText->ChangeValue(wxString::Format("%.2f", settings.xScalePercent));
    }
    if (m_yScaleText) {
        m_yScaleText->ChangeValue(wxString::Format("%.2f", settings.yScalePercent));
    }   
}

void ImageExportSettingsDialog::OnText(wxCommandEvent &event)
{
    wxTextCtrl *ctrl = dynamic_cast<wxTextCtrl*>(event.GetEventObject());
    if (!ctrl)
        return;
    if (ctrl == m_xScaleText || ctrl == m_yScaleText) {
        m_pendingScaleText = ctrl;
        m_scaleInputTimer.StartOnce(1000);
        return;
    }
    ProcessTextInput(ctrl);
}

void ImageExportSettingsDialog::OnScaleInputTimer(wxTimerEvent &event)
{
    FlushPendingScaleInput();
}

void ImageExportSettingsDialog::FlushPendingScaleInput()
{
    if (!m_pendingScaleText)
        return;
    m_scaleInputTimer.Stop();
    wxTextCtrl *ctrl = m_pendingScaleText;
    m_pendingScaleText = nullptr;
    ProcessTextInput(ctrl);
}

void ImageExportSettingsDialog::ProcessTextInput(wxTextCtrl *ctrl)
{
    if (m_boundRect.m_width <= 0.0 || m_boundRect.m_height <= 0.0)
        return;
    double dval;
    auto &settings = ImageExportSettings::g_imageExportSettings;
    bool keepAspectRatio = (m_keepAspectCheck && m_keepAspectCheck->GetValue());
    settings.keepAspectRatio = keepAspectRatio;
    wxString sval = ctrl->GetValue();
    if (!sval.ToDouble(&dval) || dval <= 0.0)
        return;
    double width = 0.0, height = 0.0, xscale = 0.0, yscale = 0.0;
    if (ctrl == m_targetWidthText) {
        width = dval;
        xscale = dval / m_boundRect.m_width * 100.0;
        if (settings.keepAspectRatio) {
            height = std::round(m_boundRect.m_height * xscale / 100.0);
            yscale = xscale;
        }
    } else if (ctrl == m_xScaleText) {
        xscale = dval;
        width = std::round(m_boundRect.m_width * xscale / 100.0);
        if (settings.keepAspectRatio) {
            height = std::round(m_boundRect.m_height * xscale / 100.0);
            yscale = xscale;
        }
    } else if (ctrl == m_targetHeightText) {
        height = dval;
        yscale = dval / m_boundRect.m_height * 100.0;
        if (settings.keepAspectRatio) {
            width = std::round(m_boundRect.m_width * yscale / 100.0);
            xscale = yscale;
        }
    } else if (ctrl == m_yScaleText) {
        yscale = dval;
        height = std::round(m_boundRect.m_height * yscale / 100.0);
        if (settings.keepAspectRatio) {
            width = std::round(m_boundRect.m_width * yscale / 100.0);
            xscale = yscale;
        }
    }
    if (width > 0.0) {
        if (m_targetWidthText)
            m_targetWidthText->ChangeValue(wxString::Format("%d", (int)width));
        settings.targetWidth = width;
    }
    if (xscale > 0.0) {
        if (m_xScaleText)
            m_xScaleText->ChangeValue(wxString::Format("%.2f", xscale));
        settings.xScalePercent = xscale;
    }
    if (height > 0.0) {
        if (m_targetHeightText)
            m_targetHeightText->ChangeValue(wxString::Format("%d", (int)height));
        settings.targetHeight = height;
    }
    if (yscale > 0.0) {
        if (m_yScaleText)
            m_yScaleText->ChangeValue(wxString::Format("%.2f", yscale));
        settings.yScalePercent = yscale;
    }
}
