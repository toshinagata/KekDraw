#include "LabelToolSet.h"
#include "Document.h"
#include "Controller.h"
#include "Canvas.h"
#include "MyBitmapButton.h"
#include "MyApp.h"

wxCursor LabelToolSet::s_labelCursor;

wxCursor LabelToolSet::GetCursor()
{
    if (!s_labelCursor.IsOk()) {
        wxImage image;
        wxString dir = MyApp::GetResourceDir() + "/images/";
        image = wxImage(dir + "label16.png", wxBITMAP_TYPE_PNG);
        image.SetOption(wxIMAGE_OPTION_CUR_HOTSPOT_X, 8);
        image.SetOption(wxIMAGE_OPTION_CUR_HOTSPOT_Y, 8);
        LabelToolSet::s_labelCursor = wxCursor(image);
    }
    return s_labelCursor;
}

void LabelToolSet::DoMouseDown(wxMouseEvent &event, MyPoint2D pos)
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
    double psize = m_doc->m_settings.labelFontSize;
    //  Avoid too small text during editing (minimum 6 pt on screen)
    if (psize * scale < 6.0) {
        scale = 6.0 / psize;
    }
    double wid = 100.0 / scale;
    double hei = psize + 10.0 / scale;
    auto mo = lockAsAtom(m_mouseObject);
    if (mo) {
        m_labelObject = m_mouseObject.lock();
        if (mo->m_label.size() > 0) {
            auto &st = mo->m_styledLabel;
            auto r1 = st.EnclosingRect();
            auto r2 = st.RectsForRange(0, 1, true)[0];
            pos = mo->m_pos - r2.GetCentre();
            wid = std::max(wid, r1.m_width);
            hei = std::max(hei, r1.m_height);
        } else {
            pos = mo->m_pos;
            pos.m_x -= psize / 4;
            pos.m_y -= psize / 2;
        }
    } else {
        ToolSet::DoMouseDown(event, pos);
        return;
    }
    if (m_doc->m_selection.size() > 0)
        m_doc->ChangeSelection({});
    wxPoint2DDouble epos = canvas->ConvertPointToFrame(pos);
    m_text = new MyStyledTextEdit(canvas, 1, wxPoint((int)epos.m_x, (int)epos.m_y),
        wxSize((int)(wid * scale), (int)(hei * scale)));
    m_text->SetDefaultFontCallback(m_doc->m_defaultFontCallback);
    m_text->SetScale(scale);
    m_text->SetAutoResize(true);
    m_text->Bind(wxEVT_TEXT, &LabelToolSet::DoEditing, this);
    m_text->Bind(wxEVT_TEXT_ENTER, &LabelToolSet::EndEditing, this);
    m_text->Bind(wxEVT_SELECTIONCHANGED, &LabelToolSet::SelectionChanged, this);
    MyTextAttr attr = m_text->GetDefaultStyle();
    attr.SetFontFaceName(m_doc->m_settings.labelFontName); // may be "."
    attr.SetFractionalPointSize(psize);
    m_text->SetDefaultStyle(attr);
    if (mo->m_label.size() > 0) {
        m_text->InsertStyledText(0, mo->m_styledLabel);
    }
    m_text->Show();
    m_text->SetFocus();
    m_text->SelectAll();
    m_text->StartEditing();
    m_doc->m_controller->SetFontToolsEnabled(true);
}

void LabelToolSet::CleanUp()
{
    if (m_text)
        DoEndEditing();
}

void LabelToolSet::SetTextAttribute(const MyTextAttr &attr)
{
    if (!m_text)
        return;  //  Do nothing
    auto sel = m_text->GetSelection();
    if (attr.GetFlags() != 0) {
        m_text->ApplyAttrForRange(sel.first, sel.second, attr);
    }
    m_text->SetFocus();
}

void LabelToolSet::DoEditing(wxCommandEvent &event)
{
    if (!m_text || m_isHandlingTextEvent)
        return;
    m_isHandlingTextEvent = true;
    auto t = m_text->GetValue();
    auto atom = std::dynamic_pointer_cast<Atom>(m_labelObject);
    if (atom) {
        //  TODO: update label attribute if it has a "formula" style
    }
    m_isHandlingTextEvent = false;
}

void LabelToolSet::DoEndEditing()
{
    if (!m_text || !m_doc || !m_doc->m_controller)
        return;
    m_doc->m_controller->SetFontToolsEnabled(false); // May be later enabled by Document
    auto s = m_text->GetValue();
    auto atom = std::dynamic_pointer_cast<Atom>(m_labelObject);
    if (atom) {
        //  Set label to the atom;
        m_doc->ChangeLabelOfAtom(m_labelObject, m_text->GetStyledText());
    }
    m_text->Show(false);
    m_text->Destroy();
    m_text = nullptr;
    m_doc->m_controller->SetNeedsDisplay({});
}

void LabelToolSet::EndEditing(wxCommandEvent &event)
{
    DoEndEditing();
}

void LabelToolSet::SelectionChanged(wxCommandEvent &event)
{
    if (!m_doc || !m_doc->m_controller)
        return;
    auto attr = m_text->GetCurrentStyle();
    m_doc->m_controller->UpdateFontToolsForAttribute(attr);
}
