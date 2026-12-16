#pragma once

#include <wx/app.h>
#include <wx/intl.h>
#include <wx/fileconf.h>
#include <wx/webrequest.h>
#include <memory>

class Document;
class wxSingleInstanceChecker;

enum {
    OPEN_ONLINE_DOCUMENT_MENU_ID = wxID_HIGHEST + 1,
    APPID_HIGHEST
};

#if defined(__WXGTK__) || defined(__WXMSW__)
class AppIPCServer;
#endif

class MyApp : public wxApp 
{
public:
    void OnAbout(wxCommandEvent &event);
    void HandleIncomingFiles(const wxArrayString &files);
    void HandleExit(wxCommandEvent &event);
    virtual bool OnInit() override;
    virtual int OnExit() override;
#if defined(__WXMAC__) 
    virtual void MacOpenFiles(const wxArrayString &fileNames) override;
#endif
    static wxString GetResourceDir();

    wxString GetLastDirectory(const wxString &subkey = "") const;
    void SaveLastDirectory(const wxString &filePath,
        const wxString &subkey = "") const;

    void OnOpenOnlineDocument(wxCommandEvent &event);

private:
    static constexpr int docRequestID = 1234;
    wxWebRequest m_docRequest;
    wxString m_pendingOnlineUrl;
    wxString m_pendingDocLocale;
    void OnDocWebRequestState(wxWebRequestEvent& event);

    std::unique_ptr<wxLocale> m_locale;
    std::unique_ptr<wxFileConfig> m_fileConfig;

#if defined(__WXGTK__) || defined(__WXMSW__)
    void SendArgumentsToFirstInstance();
    std::unique_ptr<wxSingleInstanceChecker> m_instanceChecker;
    std::unique_ptr<AppIPCServer> m_server;
#endif
}; 

wxDECLARE_APP(MyApp);
