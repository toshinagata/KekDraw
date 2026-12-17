#pragma once

#include "MyGeometry.h"
#include "CObject.h"
#include "MyStyledTextEdit.h"

#include <wx/image.h>
#include <wx/cursor.h>
#include <wx/event.h>
#include <map>
#include <algorithm>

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

class MyCursorSet
{
public:
    //  Default constructor
    MyCursorSet() {}

    /**
     * @param pngPath        Path to a high-resolution PNG (e.g., 128x128 or 256x256).
     * @param hotSpotX       Hotspot X coordinate relative to the base size.
     * @param hotSpotY       Hotspot Y coordinate relative to the base size.
     * @param baseSize       Logical size of the cursor at 100% (1.0) DPI scaling. Default is 16x16.
     */
    MyCursorSet(const wxString& pngPath, int hotSpotX, int hotSpotY, wxSize baseSize = wxSize(16, 16));

    /**
     * Returns a cached or newly scaled wxCursor for the given DPI scaling factor.
     */
    wxCursor GetCursor(double dpiScaling);

    void ClearCache();
    bool IsOk() const { return m_masterImage.IsOk(); }

private:
    wxImage m_masterImage;
    wxPoint m_baseHotSpot;
    wxSize  m_baseSize;
    std::map<int, wxCursor> m_cache;
};

class ToolSet : public wxEvtHandler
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

    wxCursor CursorForCanvas(MyCursorSet &cursorSet);

    Document *m_doc = nullptr;
    CObjPtr m_mouseObject;
    int m_mouseObjectHit = 0;
    MyPoint2D m_dragStartPos;
    MyPoint2D m_dragPos;
};
