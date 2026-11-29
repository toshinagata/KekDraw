#include "CaptionToolSet.h"
#include "Document.h"
#include "Controller.h"
#include "Canvas.h"
#include "MyApp.h"

wxCursor CaptionToolSet::s_captionCursor;

wxCursor CaptionToolSet::GetCursor()
{
    if (!s_captionCursor.IsOk()) {
        wxImage image;
        wxString dir = MyApp::GetResourceDir() + "/images/";
        image = wxImage(dir + "caption16.png", wxBITMAP_TYPE_PNG);
        image.SetOption(wxIMAGE_OPTION_CUR_HOTSPOT_X, 8);
        image.SetOption(wxIMAGE_OPTION_CUR_HOTSPOT_Y, 8);
        CaptionToolSet::s_captionCursor = wxCursor(image);
    }
    return s_captionCursor;
}

void CaptionToolSet::DoMouseDown(wxMouseEvent &event, MyPoint2D pos)
{
    if (m_text) {
        //  mouse down outside MyStyledTextEdit
        DoEndEditing();
        return;
    }
    if (!m_doc || !m_doc->m_controller || !m_doc->m_controller->m_canvas)
        return;
    Canvas *canvas = m_doc->m_controller->m_canvas;
    double scale = canvas->m_scale;
    MyTextAttr attr;
    auto mo = lockAsCaption(m_mouseObject);
    MyRect2D textBound;
    if (mo) {
        m_captionObject = mo;
        pos = mo->m_captionBase;  //  Overwrite the mouse position
        m_isNewCaption = false;
        m_saveStyledText = mo->m_styledText; // Copy
        textBound = mo->m_styledText.EnclosingRect();
//        m_saveRect = mo->m_boundRect;
    } else {
        mo = std::make_shared<Caption>(pos);
        m_captionObject = mo;
        m_isNewCaption = true;
        wxString faceName = m_doc->m_settings.labelFontName; // may be "."
        double psize = m_doc->m_settings.labelFontSize;
        attr = MyTextAttr::GetDefaultTextAttr();
        attr.SetFontFaceName(faceName);
        attr.SetFractionalPointSize(psize);
        //  The y-position of the Caption object is the baseline of the first character.
        //  However, we have no text yet. So, we calculate the character height of 
        //  a character "M" (em-height) for the default text attribute, and shift 
        //  the baseline down by this amount.
        auto mgc = MyGraphicsContext::CreateMeasuringContext();
        wxFont font = attr.GetFontForGC(mgc, m_doc->m_defaultFontCallback());
        wxDouble w, h, d, e;
        mgc->SetFont(font, *wxBLACK);
        mgc->MyGetTextExtent("M", psize, &w, &h, &d, &e);
        //#if defined(__WXOSX__)
        //h = h - e;
        //#endif
        delete mgc;
        mo->m_pos = MyPoint2D(pos.m_x, pos.m_y + (h - d));
        mo->UpdateBoundsForDoc(m_doc);
        textBound = mo->m_styledText.EnclosingRect();
        m_doc->GetUndoManager().SetUndoEnabled(false);
        m_doc->InsertAnObjectAtIndex(m_captionObject, m_doc->m_objects.size(), false);
        m_doc->GetUndoManager().SetUndoEnabled(true);
    }
    if (m_doc->m_selection.size() > 0)
        m_doc->ChangeSelection({});
    wxPoint2DDouble epos = canvas->ConvertPointToFrame(pos);
    wxRect2DDouble frameBound = canvas->ConvertRectToFrame(textBound);
    m_text = new MyStyledTextEdit(canvas, 1,
        wxPoint((int)epos.m_x, (int)epos.m_y),
        wxSize(std::max(100, (int)frameBound.m_width + 4), (int)(frameBound.m_height + 4)));
    m_text->SetDefaultFontCallback(m_doc->m_defaultFontCallback);
    m_text->SetScale(scale);
    m_text->SetAutoResize(mo->m_autoResize);
    m_text->Bind(wxEVT_TEXT, &CaptionToolSet::DoEditing, this);
    m_text->Bind(wxEVT_TEXT_ENTER, &CaptionToolSet::EndEditing, this);
    m_text->Bind(wxEVT_SELECTIONCHANGED, &CaptionToolSet::SelectionChanged, this);
    if (m_isNewCaption) {
        m_text->SetDefaultStyle(attr);
    } else {
        m_text->InsertStyledText(0, mo->m_styledText);
    }
    m_text->Show();
    m_text->SetFocus();
    m_text->SelectAll();
    m_text->StartEditing();
    m_doc->m_controller->SetFontToolsEnabled(true);
}

void CaptionToolSet::DoEditing(wxCommandEvent &event)
{
    if (!m_captionObject)
        return;
    m_captionObject->UpdateBoundsForDoc(m_doc);
}

void CaptionToolSet::EndEditing(wxCommandEvent &event)
{
    DoEndEditing();
}

void CaptionToolSet::SelectionChanged(wxCommandEvent &event)
{
    if (!m_captionObject)
        return;
    if (!m_doc || !m_doc->m_controller)
        return;
    auto attr = m_text->GetCurrentStyle();
    m_doc->m_controller->UpdateFontToolsForAttribute(attr);
}

void CaptionToolSet::SetTextAttribute(const MyTextAttr &attr)
{
    if (!m_text)
        return;  //  Do nothing
    auto sel = m_text->GetSelection();
    if (attr.GetFlags() != 0) {
        m_text->ApplyAttrForRange(sel.first, sel.second, attr);
    }
    m_text->SetFocus();
}

void CaptionToolSet::CleanUp()
{
    if (m_text)
        DoEndEditing();
}

void CaptionToolSet::DoEndEditing()
{
    if (!m_captionObject)
        return;
    auto cp = static_cast<Caption *>(m_captionObject.get());
    m_text->EndEditing();
    if (!m_doc || !m_doc->m_controller)
        return;
    //  Undo support
    if (m_isNewCaption) {
        //  Undo will delete the newly created caption
        auto idx = findIndex(m_doc->m_objects, m_captionObject);
        if (idx != SIZE_MAX) {
            m_doc->GetUndoManager().RegisterUndo([doc = m_doc, idx]()
                { doc->RemoveAnObjectAtIndex(idx); });
        }
    } else {
        //  Undo will replace the content of the caption
        m_doc->GetUndoManager().RegisterUndo(
            [doc = m_doc, cap = m_captionObject,
            styledText = std::move(m_saveStyledText)]() {
                if (auto cp = cap.get()) {
                    static_cast<Caption *>(cp)->ReplaceContentForDoc(doc, styledText);
                }
            });
    }
    cp->ReplaceContentForDoc(m_doc, m_text->GetStyledText());
    m_text->Show(false);
    m_captionObject->UpdateBoundsForDoc(m_doc);
    m_doc->m_controller->SetNeedsDisplay(m_captionObject->m_mouseBoundRect);
    m_captionObject.reset();
    m_doc->m_controller->SetFontToolsEnabled(false);
    m_text->Destroy();
    m_text = nullptr;
}
