#pragma once

#include <wx/dialog.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>
#include <wx/choice.h>
#include <wx/checkbox.h>
#include <wx/timer.h>

#include "CObject.h"

//  enum for export settings dialog
enum {
    ASK_SELECTION_ONLY = 1,
    ASK_MARGIN = 2,
    ASK_BACKGROUND = 4,
    ASK_RESAMPLE_IMAGE = 8,
    ASK_RESOLUTION = 16,
    ASK_PNG_JPEG = 32,
    ASK_JPEG_QUALITY = 64,
    ASK_CONVERT_TEXT = 128,
    ASK_SEPARATE_IMAGE = 256,
    ALWAYS_SELECTION_ONLY = 512
};

//  Global setting for export images
class ImageExportSettings {
public:
    int margin = 4;
    bool transparentBackground = true;
    int resolution = 288;
    bool resampleImages = false;
    int resampleFormat = 0;  //  0:PNG, 1:JPEG
    int resampleResolution = 288;
    int jpegQuality = 75;
    int targetWidth = 0;
    int targetHeight = 0;
    double xScalePercent = 100.0;
    double yScalePercent = 100.0;
    bool keepAspectRatio = true;
    bool convertTextToPath = false;
    bool selectionOnly = false;
    bool separateImages = false;
    static ImageExportSettings g_imageExportSettings;
    void LoadFromConfig();
    void SaveToConfig() const;
};

class Document;
class ImageExportSettingsDialog: public wxDialog 
{
public:
    ImageExportSettingsDialog(wxWindow *parent, Document *doc, int flags);
    ~ImageExportSettingsDialog();

    Document *m_doc;
    int m_flags;

    void CheckObjects(bool &hasImage, bool &hasText);
    void UpdateSelectionOnly();
    void OnText(wxCommandEvent &event);
    void OnScaleInputTimer(wxTimerEvent &event);

    MyRect2D m_boundRect;

private:
    void ProcessTextInput(wxTextCtrl *ctrl);
    void FlushPendingScaleInput();

    wxStaticText *m_boundLabel = nullptr;
    wxStaticText *m_marginLabel = nullptr;
    wxTextCtrl *m_marginText = nullptr;
    wxCheckBox *m_selectionOnlyCheck = nullptr;
    wxCheckBox *m_backgroundCheck = nullptr;
    wxCheckBox *m_resampleCheck = nullptr;
    wxStaticText *m_formatLabel = nullptr;
    wxChoice *m_formatChoice = nullptr;
    wxStaticText *m_maxResLabel = nullptr;
    wxTextCtrl *m_maxResText = nullptr;
    wxStaticText *m_resolutionLabel = nullptr;
    wxTextCtrl *m_resolutionText = nullptr;
    wxStaticText *m_jpegQualityLabel = nullptr;
    wxTextCtrl *m_jpegQualityText = nullptr;
    wxStaticText *m_targetWidthLabel = nullptr;
    wxTextCtrl *m_targetWidthText = nullptr;
    wxStaticText *m_xScaleLabel = nullptr;
    wxTextCtrl *m_xScaleText = nullptr;
    wxStaticText *m_targetHeightLabel = nullptr;
    wxTextCtrl *m_targetHeightText = nullptr;
    wxStaticText *m_yScaleLabel = nullptr;
    wxTextCtrl *m_yScaleText = nullptr;
    wxCheckBox *m_keepAspectCheck = nullptr;
    wxCheckBox *m_convertTextCheck = nullptr;
    wxCheckBox *m_separateImageCheck = nullptr;
    wxTimer m_scaleInputTimer;
    wxTextCtrl *m_pendingScaleText = nullptr;
};
