#include "DocumentManager.h"
#include "Document.h"
#include "MyApp.h"

DocumentManager *DocumentManager::s_documentManager;

DocumentManager::DocumentManager()
{
}

DocumentManager &DocumentManager::Get()
{
    if (s_documentManager == nullptr)
        s_documentManager = new DocumentManager();
    return *s_documentManager;
}

std::shared_ptr<Document> DocumentManager::CreateDocument(const wxString& path)
{
    if (path.length() > 0) {
        for (int i = 0; i < m_documents.size(); i++) {
            if (m_documents[i] && m_documents[i]->m_filePath == path) {
                MakeDocumentTop(m_documents[i].get());
                return m_documents[i];
            }
        }
    }
    auto doc = std::make_shared<Document>("");
    if (path.length() > 0) {
        if (!doc->LoadFromPath(path)) {
            //  Failed (message is already shown to the user)
            doc.reset();
            return nullptr;
        }
    }
    //  Store the document into the document list
    m_documents.push_back(doc);
    //  Define the default font callback
    doc->m_defaultFontCallback = [dptr = (std::weak_ptr<Document>)(doc)]() {
        auto d = dptr.lock(); return (d ? d->GetDefaultFontName() : "");
    };
    //  Create the GUI parts
    doc->m_controller = std::make_unique<Controller>(doc->m_name, doc.get());
    //  Update all drawable objects
    doc->UpdateObjects();
    return doc;
}

//  Get the N-th document
std::shared_ptr<Document> DocumentManager::GetNthDocument(size_t n)
{
    if (n < m_documents.size()) {
        return m_documents[n];
    } else {
        return nullptr;
    }
}

//  Get the top document
std::shared_ptr<Document> DocumentManager::TopDocument()
{
    return GetNthDocument(0);
}

//  Get the shared pointer of a document
std::shared_ptr<Document> DocumentManager::SharedPtrOfDocument(Document *doc)
{
    for (int i = 0; i < m_documents.size(); i++) {
        if (m_documents[i].get() == doc)
            return m_documents[i];
    }
    return nullptr;
}

//  Make a document top
void DocumentManager::MakeDocumentTop(Document *doc, bool showAndRaise)
{
    for (int i = 0; i < m_documents.size(); i++) {
        if (m_documents[i].get() == doc) {
            if (i > 0) {
                std::swap(m_documents[0], m_documents[i]);
            }
            if (showAndRaise && doc->m_controller && doc->m_controller->m_frame) {
                if (doc->m_controller->m_frame->IsIconized()) {
                    doc->m_controller->m_frame->Iconize(false);
                }
                doc->m_controller->m_frame->Show(true);
                doc->m_controller->m_frame->Raise();
            }
            return;
        }
    }
}

void DocumentManager::OnNewDocument(wxCommandEvent& event)
{
    auto doc = CreateDocument();
}

void DocumentManager::OnOpenDocument(wxCommandEvent& event)
{
    wxFileDialog dialog(nullptr, _("Load Document"), wxGetApp().GetLastDirectory(),
        wxEmptyString, _("KekDraw files (*.kdrz)|*.kdrz|JSON files (*.json)|*.json|All files (*.*)|*.*"),
        wxFD_OPEN | wxFD_FILE_MUST_EXIST);
    if (dialog.ShowModal() != wxID_OK)
        return;
    auto path = dialog.GetPath();
    auto doc = CreateDocument(path);
    wxGetApp().SaveLastDirectory(path);
}

void DocumentManager::DestroyDocument(Document *document)
{
    for (int i = 0; i < m_documents.size(); i++) {
        if (m_documents[i].get() == document) {
            //  Remove this document from m_documents
            m_documents.erase(m_documents.begin() + i);
            //  Destructors of Document and Controller (as unique_ptr) will be called
            return;
        }
    }
}
