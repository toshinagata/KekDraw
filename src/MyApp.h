#pragma once

#include <wx/app.h>
#include <wx/intl.h>
#include <wx/fileconf.h>
#include <memory>

class Document;

class MyApp : public wxApp 
{
public:
    void OnAbout(wxCommandEvent &event);
    void HandleExit(wxCommandEvent &event);
    virtual bool OnInit() override;
    virtual int OnExit() override;
    static wxString GetResourceDir();

    wxString GetLastDirectory(const wxString &subkey = "") const;
    void SaveLastDirectory(const wxString &filePath,
        const wxString &subkey = "") const;

private:
    std::unique_ptr<wxLocale> m_locale;
    std::unique_ptr<wxFileConfig> m_fileConfig;
}; 

wxDECLARE_APP(MyApp);
