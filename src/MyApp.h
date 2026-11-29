#pragma once

#include <wx/app.h>

class Document;

class MyApp : public wxApp 
{
public:
    void OnAbout(wxCommandEvent &event);
    virtual bool OnInit() override;
    static wxString GetResourceDir();
}; 

wxDECLARE_APP(MyApp);
