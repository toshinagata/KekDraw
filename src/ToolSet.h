#pragma once

#include "MyGeometry.h"
#include "CObject.h"
#include "MyStyledTextEdit.h"

class Document;

//  Enum for toolset type
enum class ToolSetType {
    Unknown,
    Bond,
    Label,
    Modifier,
    Lasso,
    Ring,
    Line,
    CArc,
    RectShape,
    Curve,
    Caption,
    Eraser
};

class ToolSet
{
public:
    ToolSet(Document *doc);
    virtual ~ToolSet() {}

    virtual void Activate();
    virtual wxCursor GetCursor();
    virtual void DoMouseDown(wxMouseEvent &event, MyPoint2D pos);
    virtual void DoMouseRightDown(wxMouseEvent &event, MyPoint2D pos);
    virtual void DoMouseDragging(wxMouseEvent &event, MyPoint2D pos);
    virtual void DoMouseUp(wxMouseEvent &event, MyPoint2D pos);
    virtual void DoMouseMoving(wxMouseEvent &event, MyPoint2D pos);
    virtual void DoMouseDClick(wxMouseEvent &event, MyPoint2D pos);
    virtual void DoKey(wxKeyEvent &event);
    virtual void CleanUp();
    virtual void SetIndexValueFromPopup(int indexValue);
    virtual ToolSetType GetType() { return ToolSetType::Unknown; }
    virtual CObjSPtr EditingObject() const { return nullptr; }
    virtual MyStyledTextEdit *EditingText() const { return nullptr; }
    virtual void SetTextAttribute(const MyTextAttr &attr) {}
    virtual bool HandlesInternalHistory() const { return false; }
    virtual bool CanUndoInternal() const { return false; }
    virtual bool CanRedoInternal() const { return false; }
    virtual void UndoInternal() {}
    virtual void RedoInternal() {}

    Document *m_doc = nullptr;
    CObjPtr m_mouseObject;
    int m_mouseObjectHit = 0;
    MyPoint2D m_dragStartPos;
    MyPoint2D m_dragPos;
};
