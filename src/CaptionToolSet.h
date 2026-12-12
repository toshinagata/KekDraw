#pragma once

#include "ToolSet.h"
#include "Caption.h"
#include "MyStyledTextEdit.h"

class CaptionToolSet: public ToolSet
{
public:
    using ToolSet::ToolSet;

    wxCursor GetCursor() override;

    void DoMouseDown(wxMouseEvent &event, MyPoint2D pos) override;
    void CleanUp() override;
    ToolSetType GetType() override { return ToolSetType::Caption; }

    void DoEditing(wxCommandEvent &event);
    void EndEditing(wxCommandEvent &event);
    void SelectionChanged(wxCommandEvent &event);

    CObjSPtr EditingObject() const override
        { return (EditingText() ? m_captionObject : nullptr); }
    MyStyledTextEdit *EditingText() const override
        { return (m_text && m_text->IsEnabled() ? m_text : nullptr); }

    void SetTextAttribute(const MyTextAttr &attr) override;

    //  Raw pointer (owned by the parent window)
    MyStyledTextEdit *m_text = nullptr;
    
    bool m_isNewCaption = false;
    bool m_isHandlingTextEvent = false;
    CObjSPtr m_captionObject;
    MyStyledText m_saveStyledText;
    //MyRect2D m_saveRect;

    static MyCursorSet s_captionCursor;

private:
    void DoEndEditing();
};
