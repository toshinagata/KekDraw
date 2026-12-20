#pragma once

#include <memory>
#include <wx/event.h>

class Document;
class DocumentManager : public wxEvtHandler {
public:
    DocumentManager();

    std::shared_ptr<Document> CreateDocument(const wxString& path = wxT(""));
    std::shared_ptr<Document> GetNthDocument(size_t n);
    std::shared_ptr<Document> TopDocument();
    std::shared_ptr<Document> SharedPtrOfDocument(Document *doc);
    void MakeDocumentTop(Document *doc, bool showAndRaise = false);

    void OnNewDocument(wxCommandEvent &event);
    void OnOpenDocument(wxCommandEvent& event);

    //  Close a document and destroy the controller
    //  Will be called from the wxEVT_DESTROY handler of the main wxFrame, so that
    //  the controller will be safely deleted after all GUI elements are destroyed
    void DestroyDocument(Document *document);

    static DocumentManager &Get();

    std::vector<std::shared_ptr<Document>> m_documents;

private:
    static DocumentManager *s_documentManager;
};
