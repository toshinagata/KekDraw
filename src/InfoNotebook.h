#pragma once

#include <wx/notebook.h>

#include "CObject.h"

class Controller;
class MyColorButton;

class InfoNotebook : public wxNotebook {
public:
    InfoNotebook(Controller *controller);

    void ReloadPage(const std::vector<ObjectInfo> &infoList, bool isDocument);
    void UpdateValue(const ObjectInfo &info);
    void UpdateValues(const std::vector<ObjectInfo> &infoList);

    void OnFinalizeTextEdit(wxEvent &event);
    void OnChooseFontName(wxCommandEvent &event);
    void OnChooseMarker(wxCommandEvent &event);
    void OnColorButton(wxCommandEvent &event);
    void OnEndTextEdit(wxCommandEvent &event);
    void OnKillFocusTextEdit(wxFocusEvent& event);
    void OnPageChanging(wxBookCtrlEvent& event);
    void OnPageChanged(wxBookCtrlEvent& event);
    
    void SetColorDescToColorButton(MyColorButton *btn, const ColorDesc &desc);

    Controller *m_controller;
    wxScrolled<wxPanel> *m_documentPage;
    wxScrolled<wxPanel> *m_objectPage;
    wxWindow *m_documentFocus = nullptr;
    wxWindow *m_objectFocus = nullptr;
    std::unordered_map<int, wxControl*> m_ctrlMap;
    std::unordered_map<int, ObjectInfo> m_documentInfoMap;
    std::unordered_map<int, ObjectInfo> m_objectInfoMap;
};
