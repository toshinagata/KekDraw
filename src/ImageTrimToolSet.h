#pragma once

#include "ToolSet.h"
#include "Image.h"

class ImageTrimToolSet final : public ToolSet {
public:
    ImageTrimToolSet(Document* doc, std::shared_ptr<Image> image);
    wxCursor GetCursor() override;
    ToolSetType GetType() override { return ToolSetType::Unknown; }
    void DoMouseDown(wxMouseEvent& event, MyPoint2D pos) override;
    void DoMouseDragging(wxMouseEvent& event, MyPoint2D pos) override;
    void DoMouseUp(wxMouseEvent& event, MyPoint2D pos) override;
    void DoKey(wxKeyEvent& event) override;
    void CleanUp() override;

    std::shared_ptr<Image> GetImage() const { return m_image; }
    void RestoreOriginalCrop();
    bool HasChangedCrop() const;
    double OriginalX() const { return m_originalX; }
    double OriginalY() const { return m_originalY; }
    double OriginalWidth() const { return m_originalWidth; }
    double OriginalHeight() const { return m_originalHeight; }

private:
    bool ImagePoint(MyPoint2D docPoint, MyPoint2D* imagePoint) const;
    void UpdateCrop(MyPoint2D docPoint);

    std::shared_ptr<Image> m_image;
    double m_originalX = 0.0, m_originalY = 0.0;
    double m_originalWidth = 0.0, m_originalHeight = 0.0;
    MyPoint2D m_startPixel;
    bool m_dragging = false;
    bool m_hasDragged = false;

    static MyCursorSet s_trimHorizontalCursor;
    static MyCursorSet s_trimVerticalCursor;
    static MyCursorSet s_trimNorthWestCursor;
    static MyCursorSet s_trimNorthEastCursor;
};