#include "ToolSet.h"
#include "Document.h"
#include "Controller.h"
#include "Canvas.h"
#include "Atom.h"

MyCursorSet::MyCursorSet(const wxString& pngPath, int hotSpotX, int hotSpotY, wxSize baseSize)
    : m_baseHotSpot(hotSpotX, hotSpotY), m_baseSize(baseSize)
{
    // Load the high-res master image once. Ensure PNG handler is initialized in your app.
    if (!m_masterImage.LoadFile(pngPath, wxBITMAP_TYPE_PNG) || !m_masterImage.IsOk())
    {
        wxLogError("MyCursorSet: Failed to load cursor image from '%s'", pngPath);
    }
}

wxCursor MyCursorSet::GetCursor(double dpiScaling)
{
    if (!m_masterImage.IsOk())
    {
        return wxNullCursor;
    }

    // Guard against invalid scaling values
    if (dpiScaling <= 0.0)
    {
        dpiScaling = 1.0;
    }

    // Calculate target pixel dimensions and use targetWidth as the cache key
    int targetWidth = std::max(1, wxRound(m_baseSize.GetWidth() * dpiScaling));
    int targetHeight = std::max(1, wxRound(m_baseSize.GetHeight() * dpiScaling));

    // 1. Return cached cursor if it already exists for this pixel width
    auto it = m_cache.find(targetWidth);
    if (it != m_cache.end())
    {
        return it->second;
    }

    // 2. Clone and rescale the master image
    wxImage scaledImg = m_masterImage.Copy();
    if (scaledImg.GetWidth() != targetWidth || scaledImg.GetHeight() != targetHeight)
    {
        // wxIMAGE_QUALITY_HIGH uses Bicubic/Box-averaging for crisp downscaling
        scaledImg.Rescale(targetWidth, targetHeight, wxIMAGE_QUALITY_HIGH);
    }

    // 3. Scale hotspot coordinates proportionally and clamp within image bounds
    int scaledHotX = std::clamp(wxRound(m_baseHotSpot.x * dpiScaling), 0, targetWidth - 1);
    int scaledHotY = std::clamp(wxRound(m_baseHotSpot.y * dpiScaling), 0, targetHeight - 1);

    scaledImg.SetOption(wxIMAGE_OPTION_CUR_HOTSPOT_X, scaledHotX);
    scaledImg.SetOption(wxIMAGE_OPTION_CUR_HOTSPOT_Y, scaledHotY);

    // 4. Create, cache, and return the wxCursor
    // Note: wxCursor uses reference counting (COW), so returning by value is cheap.
    wxCursor cursor(scaledImg);
    m_cache.emplace(targetWidth, cursor);

    return cursor;
}

void MyCursorSet::ClearCache()
{
    m_cache.clear();
}

ToolSet::ToolSet(Document *doc)
    : m_doc(doc)
{
}

void ToolSet::Activate()
{
    if (m_doc && m_doc->m_controller && m_doc->m_controller->m_canvas)
        m_doc->m_controller->m_canvas->SetCursor(GetCursor());
}

wxCursor ToolSet::GetCursor()
{
    return wxCursor(wxCURSOR_PENCIL);
}

void ToolSet::DoMouseDown(wxMouseEvent &event, MyPoint2D pos)
{
    m_dragStartPos = pos;
}

void ToolSet::DoMouseRightDown(wxMouseEvent &event, MyPoint2D pos)
{
    event.Skip();
}

void ToolSet::DoMouseDragging(wxMouseEvent &event, MyPoint2D pos)
{
    m_dragPos = pos;
}

void ToolSet::DoMouseUp(wxMouseEvent &event, MyPoint2D pos)
{
    auto mobj = m_mouseObject.lock();
    //  If mouse object is a bond, then try to change bond order or alignment
    //  -> This should be done in BondToolSet
    #if 0
    if (mobj && mobj->GetType() == ObjectType::Bond) {
        Bond *bp = static_cast<Bond *>(mobj.get());
        if (bp) {
            int c = event.GetClickCount();
            BondAttr attr;
            if (c == 1) {
                if (bp->m_attr.m_multi == 2) {
                    attr.m_flags = BondAttr::Flags::HasAlign;
                    switch (bp->m_attr.m_align) {
                        case BondAttr::Align::Right:  attr.m_align = BondAttr::Align::Center; break;
                        case BondAttr::Align::Center: attr.m_align = BondAttr::Align::Left; break;
                        default:                      attr.m_align = BondAttr::Align::Right; break;
                    }
                    m_doc->ModifyBondAttributes(m_mouseObject, attr);
                } else {
                    attr.m_flags = BondAttr::Flags::HasMulti;
                    attr.m_multi = bp->m_attr.m_multi + 1;
                    if (attr.m_multi == 5)
                        attr.m_multi = 1;
                    m_doc->ModifyBondAttributes(m_mouseObject, attr);
                    //  We need two separate call to ModifyBondAttributes(), because
                    //  GuessDoubleBondAlignment requires that the bond order to be updated
                    attr.m_flags = BondAttr::Flags::HasAlign;
                    attr.m_align = m_doc->GuessDoubleBondAlignment(bp->m_atom1, bp->m_atom2);
                    m_doc->ModifyBondAttributes(m_mouseObject, attr);
                }
            } else if (c == 2) {
                //  TODO: double click
            }
        }
    }
    #endif
}

//  Mouse is moving
//  If the mouse is on a certain object, that object is set to self.mouseObject
void ToolSet::DoMouseMoving(wxMouseEvent &event, MyPoint2D pos)
{
    if (!m_doc || !m_doc->m_controller)
        return;
    auto [obj, n] = m_doc->m_controller->FindObjectAtPos(pos);
    if (auto m = m_mouseObject.lock()) {
        m_doc->m_controller->SetNeedsDisplay(m->m_mouseBoundRect);
    }
    if (obj) {
        m_doc->m_controller->SetNeedsDisplay(obj->m_mouseBoundRect);
    }
    m_mouseObject = obj;  //  Implicitly converted to weak_ptr
    m_mouseObjectHit = n;
    if (m_doc->m_controller->m_canvas) {
        m_doc->m_controller->m_canvas->SetCursor(GetCursor());
    }
}

void ToolSet::DoMouseDClick(wxMouseEvent &event, MyPoint2D pos)
{
    //  Do nothing by default
}

void ToolSet::DoKey(wxKeyEvent &event) 
{
    int code = event.GetKeyCode();
    if (m_doc && (event.GetEventType() == wxEVT_KEY_DOWN ||
                  event.GetEventType() == wxEVT_CHAR_HOOK)
        && (code == WXK_BACK || code == WXK_DELETE || code == WXK_NUMPAD_DELETE)) {
        //  Delete selection
        auto &sel = m_doc->m_selection;
        if (sel.size() > 0) {
            if (auto ap = lockAsAtom(sel[0]); ap && sel.size() == 1) {
                //  Only one atom is selected
                //  Label is deleted if present, otherwise do nothing
                m_doc->ChangeLabelOfAtom(sel[0], {});
            } else {
                auto s = sel;  //  copied
                for (int i = s.size() - 1; i >= 0; i--) {
                    if (auto ap = lockAsAtom(s[i])) {
                        //  Atom will not be deleted if any bond remains undeleted
                        for (auto a: ap->m_bonded) {
                            if (!containsWeakPtr(sel, a)) {
                                s.erase(s.begin() + i);
                                break;
                            }
                        }
                    }
                }
                auto &objects = m_doc->m_objects;
                std::vector<size_t> indices;
                for (auto obj: s) {
                    auto op = obj.lock();
                    auto it = std::find(objects.begin(), objects.end(), op);
                    if (it != objects.end()) {
                        indices.push_back(it - objects.begin());
                    }
                }
                m_doc->RemoveObjectsAtIndices(indices);
            }
        }
    } else {
        event.Skip();
    }
}

void ToolSet::CleanUp()
{  
}

void ToolSet::SetIndexValueFromPopup(int indexValue)
{
}

wxCursor ToolSet::CursorForCanvas(MyCursorSet &cursorSet)
{
#if defined(__WXOSX__)
    double dpiScaling = 1.0;
#else
    double dpiScaling = (m_doc && m_doc->m_controller &&
        m_doc->m_controller->m_canvas ?
        m_doc->m_controller->m_canvas->GetDPIScaleFactor() : 1.0);
#endif
    return cursorSet.GetCursor(dpiScaling);
}
