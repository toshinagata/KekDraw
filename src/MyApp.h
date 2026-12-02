#pragma once

#include <wx/app.h>
#include <wx/intl.h>
#include <memory>

class Document;

class MyApp : public wxApp 
{
public:
    void OnAbout(wxCommandEvent &event);
    virtual bool OnInit() override;
    static wxString GetResourceDir();

private:
    std::unique_ptr<wxLocale> m_locale;
}; 

wxDECLARE_APP(MyApp);
