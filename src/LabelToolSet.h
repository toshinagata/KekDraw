#pragma once

#include "ToolSet.h"
#include "Atom.h"

class LabelToolSet: public ToolSet
{
public:
    using ToolSet::ToolSet;

    wxCursor GetCursor() override;

    void DoMouseDown(wxMouseEvent &event, MyPoint2D pos) override;
    void CleanUp() override;
    ToolSetType GetType() override { return ToolSetType::Label; }

    void DoEditing(wxCommandEvent &event);
    void EndEditing(wxCommandEvent &event);
    void SelectionChanged(wxCommandEvent &event);

    CObjSPtr EditingObject() const override
        { return (EditingText() ? m_labelObject : nullptr); }
    MyStyledTextEdit *EditingText() const override
        { return (m_text && m_text->IsEnabled() ? m_text : nullptr); }

    void SetTextAttribute(const MyTextAttr &attr) override;

    //  Raw pointer (owned by the parent window)
    MyStyledTextEdit *m_text = nullptr;
    CObjSPtr m_labelObject;
    bool m_isHandlingTextEvent = false;

    static MyCursorSet s_labelCursor;

private:
    void DoEndEditing();
};
