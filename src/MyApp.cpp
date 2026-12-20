#include "MyApp.h"
#include "Document.h"
#include "DocumentManager.h"
//#include "MyStyledTextEdit.h"
//#include "MyGraphicsContext.h"
#include <wx/stdpaths.h>
#include <wx/filename.h>
//#include <wx/clipbrd.h>
#include <wx/aboutdlg.h>
#include <wx/generic/aboutdlgg.h> // Required for wxGenericAboutBox
#include <wx/wfstream.h>
#include <wx/txtstrm.h>
#include <wx/button.h>
#include <wx/dialog.h>
#include <wx/sizer.h>
#include <wx/textctrl.h>
#include <wx/stattext.h>
#include <wx/snglinst.h>
#include <wx/hyperlink.h>
#include <wx/ipc.h>
#include <wx/tokenzr.h>
#include <thread>

#include "version.h"

#include "yhirose/httplib.h" // Single-header library from yhirose/cpp-httplib

wxIMPLEMENT_APP(MyApp);

// Helper function to load LICENSE file from the app's directory
wxString LoadLicenseText(const wxString& filename)
{
    wxString resourceDir = MyApp::GetResourceDir();
    wxString filePath = resourceDir + "/licenses/" + filename;
//    wxFileName exePath(wxStandardPaths::Get().GetExecutablePath());
//    wxString filePath = exePath.GetPathWithSep() + filename;

    if (!wxFileExists(filePath)) {
        return _("License file not found at:\n") + filePath + 
            wxString::Format(_("\n\nPlease visit %s"), "https://gnu.org");
    }

    wxFileInputStream input(filePath);
    if (!input.IsOk()) {
        return "Unable to read the license file.";
    }

    wxTextInputStream text(input, "\x09", wxConvUTF8);
    wxString content;
    while (!input.Eof()) {
        content += text.ReadLine() + "\n";
    }
    return content;
}

namespace
{
class KekDrawAboutDialog : public wxDialog
{
public:
    KekDrawAboutDialog(const wxAboutDialogInfo& info, wxWindow* parent,
                       const wxString& license)
        : wxDialog(parent, wxID_ANY,
                wxString::Format(_("About %s"),
                    (const char *)info.GetName().utf8_str()),
                wxDefaultPosition, wxDefaultSize,
                wxDEFAULT_DIALOG_STYLE),
          m_license(license)
    {
        wxBoxSizer* sizer = new wxBoxSizer(wxVERTICAL);

        wxString titleText = info.GetName();
        if (info.HasVersion())
            titleText += " " + info.GetVersion();
        wxStaticText* title = new wxStaticText(this, wxID_ANY, titleText);
        wxFont titleFont = title->GetFont();
        titleFont.MakeBold();
        titleFont.SetPointSize(titleFont.GetPointSize() + 2);
        title->SetFont(titleFont);
        sizer->Add(title, 0, wxALIGN_CENTRE | wxTOP | wxLEFT | wxRIGHT, 12);

        if (info.HasDescription()) {
            wxStaticText* description = new wxStaticText(
                this, wxID_ANY, info.GetDescription(), wxDefaultPosition,
                wxDefaultSize, wxALIGN_CENTRE);
            description->Wrap(420);
            sizer->Add(description, 0, wxEXPAND | wxALL, 12);
        }

        if (info.HasCopyright())
            sizer->Add(new wxStaticText(this, wxID_ANY, info.GetCopyright()),
                       0, wxALIGN_CENTRE | wxLEFT | wxRIGHT | wxBOTTOM, 12);

        if (info.HasDevelopers()) {
            wxString credits = _("Developers / Components:\n");
            const wxArrayString& developers = info.GetDevelopers();
            for (const wxString& developer : developers)
                credits += "  " + developer + "\n";
            wxStaticText* creditsText = new wxStaticText(
                this, wxID_ANY, credits);
            creditsText->Wrap(420);
            sizer->Add(creditsText, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 12);
        }

        if (info.HasWebSite()) {
            wxString website = info.GetWebSiteDescription();
            wxString url = info.GetWebSiteURL();
            sizer->Add(new wxHyperlinkCtrl(this, wxID_ANY, website, url),
                       0, wxALIGN_CENTRE | wxLEFT | wxRIGHT | wxBOTTOM, 12);
        }

        wxBoxSizer* buttonSizer = new wxBoxSizer(wxHORIZONTAL);
        wxButton* showLicense = new wxButton(this, wxID_ANY, _("Show License"));
        wxButton* ok = new wxButton(this, wxID_OK, "OK");
        ok->SetDefault();

        showLicense->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
            ShowLicense();
        });
        ok->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
            EndModal(wxID_OK);
        });

        buttonSizer->Add(showLicense, 0, wxALIGN_CENTRE_VERTICAL);
        buttonSizer->AddStretchSpacer(1);
        buttonSizer->Add(ok, 0, wxALIGN_CENTRE_VERTICAL);
        sizer->Add(buttonSizer, 0, wxEXPAND | wxALL, 12);

        SetSizerAndFit(sizer);
        CentreOnParent();
    }

private:
    void ShowLicense()
    {
        wxDialog dialog(this, wxID_ANY, _("License"),
                        wxDefaultPosition, wxSize(700, 500),
                        wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER);

        wxTextCtrl* text = new wxTextCtrl(&dialog, wxID_ANY, m_license,
                                          wxDefaultPosition, wxDefaultSize,
                                          wxTE_MULTILINE | wxTE_READONLY);

        wxBoxSizer* sizer = new wxBoxSizer(wxVERTICAL);
        sizer->Add(text, 1, wxEXPAND | wxALL, 10);

        wxBoxSizer* buttonSizer = new wxBoxSizer(wxHORIZONTAL);
        wxButton* okButton = new wxButton(&dialog, wxID_OK, "OK");
        okButton->SetDefault();
        buttonSizer->AddStretchSpacer(1);
        buttonSizer->Add(okButton, 0, wxALIGN_CENTRE_VERTICAL);
        sizer->Add(buttonSizer, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);

        dialog.SetSizer(sizer);
        dialog.SetSize(700, 500);
        dialog.CentreOnParent();
        dialog.ShowModal();
    }

    wxString m_license;
};
}

// Keep the local server alive for the lifetime of the app once started
static std::unique_ptr<httplib::Server> s_docServer;
static int s_docPort = 0;

static wxString StartOrGetLocalDocUrl(const wxString& docRootDir, const wxString& documentLocale)
{
    if (!s_docServer) {
        s_docServer = std::make_unique<httplib::Server>();
        // Serve the entire doc directory so relative links, CSS, JS, and images all work
        s_docServer->set_mount_point("/", docRootDir.ToStdString());

        // Bind to 127.0.0.1 on an OS-assigned free ephemeral port
        s_docPort = s_docServer->bind_to_any_port("127.0.0.1");
        if (s_docPort > 0) {
            std::thread([]() {
                s_docServer->listen_after_bind();
            }).detach();
        }
    }

    if (s_docPort > 0) {
        return wxString::Format("http://127.0.0.1:%d/%s/index.html", s_docPort, documentLocale);
    }

    // Last-resort fallback to file:// if localhost binding is blocked
    wxFileName fallbackFile(docRootDir + "/" + documentLocale + "/index.html");
    return wxFileName::FileNameToURL(fallbackFile);
}

void MyApp::OnOpenOnlineDocument(wxCommandEvent& event)
{
    // Ignore if a check is already in flight
    if (m_docRequest.IsOk() && m_docRequest.GetState() == wxWebRequest::State_Active) {
        return;
    }

    wxString localeName = wxLocale::GetLanguageCanonicalName(wxLocale::GetSystemLanguage()).Lower();
    m_pendingDocLocale = localeName.StartsWith("ja") ? "ja" : "en";
    m_pendingOnlineUrl = wxString::Format(
        "https://toshinagata.github.io/KekDraw/doc/%s/index.html", m_pendingDocLocale);

    m_docRequest = wxWebSession::GetDefault().CreateRequest(this, m_pendingOnlineUrl, docRequestID);
    if (!m_docRequest.IsOk()) {
        wxLaunchDefaultBrowser(StartOrGetLocalDocUrl(MyApp::GetResourceDir() + "/docs/doc", m_pendingDocLocale));
        return;
    }

    m_docRequest.SetMethod("HEAD");
    m_docRequest.Start();
}

void MyApp::OnDocWebRequestState(wxWebRequestEvent& event)
{
    // Ensure this event belongs to our documentation request
    if (event.GetRequest().GetId() != docRequestID) {
        event.Skip();
        return;
    }

    wxString docRootDir = MyApp::GetResourceDir() + "/docs/doc";

    switch (event.GetState()) {
        case wxWebRequest::State_Completed:
            if (event.GetResponse().GetStatus() == 200) {
                wxLaunchDefaultBrowser(m_pendingOnlineUrl);
            } else {
                wxLaunchDefaultBrowser(StartOrGetLocalDocUrl(docRootDir, m_pendingDocLocale));
            }
            break;

        case wxWebRequest::State_Failed:
            wxLaunchDefaultBrowser(StartOrGetLocalDocUrl(docRootDir, m_pendingDocLocale));
            break;

        default:
            break;
    }
}

void MyApp::OnAbout(wxCommandEvent& event)
{
    wxAboutDialogInfo info;

    info.SetName(_("KekDraw"));
    info.SetVersion(PROJECT_VERSION_STRING);
    info.SetDescription(_("Drawing Application for Chemical Structures"));
    info.SetCopyright("Copyright (C) 2026 Toshi Nagata");
    info.SetWebSite("https://github.com/toshinagata/KekDraw", _("Source Code / Website"));

    info.AddDeveloper("Toshi Nagata");
    info.AddDeveloper("wxWidgets 3.2.11 " + _("(wxWindows Library License)"));
    info.AddDeveloper("wxPdfDocument " + _("(wxWindows Library License)"));
    info.AddDeveloper("nlohmann::json " + _("(MIT License)"));
    info.AddDeveloper("yhirose/cpp-httplib " + _("(MIT License)"));

    wxString fullLicense = LoadLicenseText("LICENSE.txt") + "\n\n" +
            LoadLicenseText("license-wxwidgets.txt") + "\n\n" +
            LoadLicenseText("license-nlohmann-json.txt");

    wxWindow* parent = wxGetActiveWindow();
    if (!parent) {
        parent = GetTopWindow();
    }

    KekDrawAboutDialog dlg(info, parent, fullLicense);
    dlg.ShowModal();
}

// Unique identifiers for the lock file and IPC service.
// On wxMSW, wxIPC uses DDE (service name). On wxGTK, it uses TCP/Unix sockets (port or path).
const wxString APP_LOCK_NAME = "KekDrawLock-9F8E7D6C";
#if defined(__WXMSW__)
const wxString IPC_SERVICE   = "KekDraw-9F8E7D6C"; // DDE service name
#else
const wxString IPC_SERVICE   = "4242"; // TCP port (wxGTK)
#endif
const wxString IPC_TOPIC     = "OPEN_FILES";
const wxString ARG_SEPARATOR = "\n";   // Delimiter for serializing arguments

// IPC Connection (Handles data transfer between client and server)
class AppIPCConnection : public wxConnection {
public:
    AppIPCConnection() = default;

    // Called in the FIRST instance when the second instance sends data
    bool OnExecute(const wxString& topic, const void* data,
        size_t size, wxIPCFormat format) override {
        if (topic != IPC_TOPIC) return false;

        // Decode the incoming wxString payload
        wxString payload = wxConnection::GetTextFromData(data, size, format);
        wxArrayString files = wxStringTokenize(payload,
            ARG_SEPARATOR, wxTOKEN_STRTOK);

        // Forward the files to MyApp on the main UI thread
        wxGetApp().CallAfter([files]() {
            wxGetApp().HandleIncomingFiles(files);
        });
        return true;
    }
};

// IPC Server (Runs in the FIRST instance to listen for new launches)
class AppIPCServer : public wxServer {
public:
    wxConnectionBase* OnAcceptConnection(const wxString& topic) override {
        if (topic == IPC_TOPIC) {
            return new AppIPCConnection();
        }
        return nullptr;
    }
};

// IPC Client (Used by the SECOND instance to talk to the first)
class AppIPCClient : public wxClient {
public:
    wxConnectionBase* OnMakeConnection() override {
        return new AppIPCConnection();
    }
};


bool MyApp::OnInit()
{
    //  Set up application name and config
    SetAppName("KekDraw");
#if defined(__WXGTK__) || defined(__WXMSW__)
    m_instanceChecker = std::make_unique<wxSingleInstanceChecker>(
        APP_LOCK_NAME,
        wxStandardPaths::Get().GetTempDir());
    if (m_instanceChecker->IsAnotherRunning()) {
        //  Second instance: send arguments to the first instance
        //  and exit immediately
        SendArgumentsToFirstInstance();
        return false;
    } else {
        //  First instance: start the IPC server
        m_server = std::make_unique<AppIPCServer>();
        if (!m_server->Create(IPC_SERVICE)) {
            wxLogWarning("Failed to initialize IPC server.");
        }
    }
#endif
#if defined(__WXGTK__)
    //  Enforce XDG layout on Linux (~/.config/<appname>)
    wxStandardPaths::Get().SetFileLayout(wxStandardPaths::FileLayout_XDG);
    wxString configDir = wxStandardPaths::Get().GetUserConfigDir();
#else
    //  Get the OS-standard preference directory and ensure it exists
    wxString configDir = wxStandardPaths::Get().GetUserDataDir();
#endif
    if (!wxDirExists(configDir)) {
        wxFileName::Mkdir(configDir, wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL);
    }
    wxFileName iniPath(configDir, GetAppName() + ".conf");
    //  Create wxFileConfig and set it as the global default
    m_fileConfig = std::make_unique<wxFileConfig>(
        GetAppName(),
        wxEmptyString,                  // Vendor name (optional)
        iniPath.GetFullPath(),          // Local config file path
        wxEmptyString,                  // Global config file (none)
        wxCONFIG_USE_LOCAL_FILE         // Only use the local user file
    );
    wxConfigBase::Set(m_fileConfig.get());

    //  Set up locale settings
    m_locale = std::make_unique<wxLocale>(wxLANGUAGE_DEFAULT);
    const wxString resourceDir = GetResourceDir();
    m_locale->AddCatalogLookupPathPrefix(resourceDir + wxFileName::GetPathSeparator() + "locale");
    wxString executableDir = wxFileName(wxStandardPaths::Get().GetExecutablePath()).GetPath();
    m_locale->AddCatalogLookupPathPrefix(executableDir + wxFileName::GetPathSeparator() + "locale");
    m_locale->AddCatalog("kekdraw");

    wxInitAllImageHandlers();

#if defined(__WXGTK__) || defined(__WXMSW__)
    MyStyledText::PixelIsPoint = true;
#endif

    Bind(wxEVT_MENU, &MyApp::OnAbout, this, wxID_ABOUT);
    Bind(wxEVT_MENU, &MyApp::HandleExit, this, wxID_EXIT);
    Bind(wxEVT_MENU, &MyApp::OnOpenOnlineDocument, this, OPEN_ONLINE_DOCUMENT_MENU_ID);
    Bind(wxEVT_WEBREQUEST_STATE, &MyApp::OnDocWebRequestState, this);

    bool openedDocument = false;
    for (int i = 1; i < argc; ++i) {
        wxString path = argv[i];
        if (path.IsEmpty() || path.StartsWith("-")) {
            continue;
        }
        wxFileName fname(path);
        wxString absPath = (fname.MakeAbsolute() ? fname.GetFullPath() : path);
        if (DocumentManager::Get().CreateDocument(absPath)) {
            openedDocument = true;
        }
    }
    if (!openedDocument) {
        DocumentManager::Get().CreateDocument();
    }
//    pdfsample();             //  For debug
//    MyFrame::Create("TEST"); //  For debug
    return true;
}

#if defined(__WXMAC__)
void MyApp::MacOpenFiles(const wxArrayString &fileNames)
{
    HandleIncomingFiles(fileNames);
}
#endif

void MyApp::HandleIncomingFiles(const wxArrayString& files)
{
    // Open each file (replace with your actual document-loading logic)
    for (const wxString& path : files) {
        if (!path.IsEmpty()) {
            DocumentManager::Get().CreateDocument(path);
        }
    }
}

#if defined(__WXGTK__) || defined(__WXMSW__)
void MyApp::SendArgumentsToFirstInstance()
{
    AppIPCClient client;
#if defined(__WXMSW__)
    // wxMSW uses DDE; 127.0.0.1 is not a DDE machine name.
    const wxString host = "localhost";
#else
    // wxGTK uses wxTCPConnection.
    const wxString host = "127.0.0.1";
#endif
    std::unique_ptr<wxConnectionBase> connection(
        client.MakeConnection(host, IPC_SERVICE, IPC_TOPIC)
    );

    if (connection) {
        // Serialize argv[1..argc-1] into a single newline-separated string
        wxString payload;
        for (int i = 1; i < argc; ++i) {
        // Convert to absolute path
            wxFileName fname(argv[i]);
            wxString absPath = (fname.MakeAbsolute() ? fname.GetFullPath() : argv[i]);
            if (i > 1) payload += ARG_SEPARATOR;
            payload += absPath;
        }

        // Send the arguments (even if empty, so the first instance still raises its window)
        connection->Execute(payload);
        connection->Disconnect();
    }
}
#endif

void MyApp::HandleExit(wxCommandEvent &event)
{
    // Copy the list because closing windows modifies wxTopLevelWindows
    wxWindowList windows = wxTopLevelWindows;
    for (wxWindow* win : windows) {
        // Close(false) allows the window's EVT_CLOSE handler to veto the close
        // (e.g., if the user clicks "Cancel" on a "Save changes?" dialog).
        if (!win->Close(false)) {
            // A window vetoed the close; abort the application exit
            return;
        }
    }
}

int MyApp::OnExit()
{
    if (s_docServer) {
        s_docServer->stop();
    }
#if defined(__WXGTK__) || defined(__WXMSW__)
    m_instanceChecker.reset();
    m_server.reset();
#endif
    wxConfigBase::Set(nullptr);
    m_fileConfig.reset(); 
    return wxApp::OnExit();
}

wxString MyApp::GetResourceDir()
{
#if defined(__WXMAC__)
    return wxStandardPaths::Get().GetResourcesDir();
#elif defined(__WXGTK__)
    wxString exePath = wxStandardPaths::Get().GetExecutablePath();
    wxString exeDir = wxFileName(exePath).GetPath();
    // Check standard Linux / AppImage layout: <prefix>/bin/KekDraw -> <prefix>/share/KekDraw
    wxFileName shareDir(exeDir + "/../share/KekDraw", "");
    shareDir.Normalize(wxPATH_NORM_DOTS | wxPATH_NORM_ABSOLUTE);
    if (wxDirExists(shareDir.GetPath())) {
        return shareDir.GetPath();
    }
    // Fallback for local builds where the resource directories are next to the executable
    return exeDir;
#else
    wxString exePath = wxStandardPaths::Get().GetExecutablePath();
    return wxFileName(exePath).GetPath();
#endif
}

// Retrieve the last used directory, or default to Documents
wxString MyApp::GetLastDirectory(const wxString &subkey) const
{
    wxString dir;
    wxConfigBase* config = wxConfigBase::Get();
    wxString key = (subkey == "Import" ? "Paths/LastImportDirectory"
        : (subkey == "Export" ? "Paths/LastExportDirectory"
        : "Paths/LastDirectory"));
    if (!config->Read(key, &dir) || !wxDirExists(dir)) {
        if (!config->Read("Paths/LastDirectory", &dir) || !wxDirExists(dir)) {
            dir = wxStandardPaths::Get().GetDocumentsDir();
        }
    }
    return dir;
}

// Extract the directory from a full file path and save it
void MyApp::SaveLastDirectory(const wxString& filePath,
    const wxString &subkey) const
{
    wxFileName fn(filePath);
    wxString dir = fn.GetPath(); // Strips the filename, keeps the folder
    wxString key = (subkey == "Import" ? "Paths/LastImportDirectory"
        : (subkey == "Export" ? "Paths/LastExportDirectory"
        : "Paths/LastDirectory"));
    if (!dir.IsEmpty()) {
        wxConfigBase* config = wxConfigBase::Get();
        config->Write(key, dir);
        config->Flush(); // Immediately writes to disk/registry
    }
}
