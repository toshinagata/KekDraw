#pragma once

#include <vector>

#include "ToolSet.h"
#include "Curve.h"

class CurveToolSet final : public ToolSet {
public:
    enum class Mode { Idle, Create, Edit };

    using ToolSet::ToolSet;
    wxCursor GetCursor() override;
    void DoMouseDown(wxMouseEvent &event, MyPoint2D pos) override;
    void DoMouseRightDown(wxMouseEvent& event, MyPoint2D pos) override;
    void DoMouseDragging(wxMouseEvent& event, MyPoint2D pos) override;
    void DoMouseUp(wxMouseEvent& event, MyPoint2D pos) override;
    void DoMouseMoving(wxMouseEvent& event, MyPoint2D pos) override;
    void DoMouseDClick(wxMouseEvent &event, MyPoint2D pos) override;
    void DoKey(wxKeyEvent &event) override;
    void CleanUp() override;

    ToolSetType GetType() override { return ToolSetType::Curve; }
    CObjSPtr EditingObject() const override { return m_editingCurve; }
    bool HandlesInternalHistory() const override { return m_mode != Mode::Idle; }
    bool CanUndoInternal() const override { return !m_undo.empty(); }
    bool CanRedoInternal() const override { return !m_redo.empty(); }
    void UndoInternal() override;
    void RedoInternal() override;

    bool ShouldDrawCreatingPreview(Curve *curve) const;
    bool IsClosing(Curve *curve) const;

    Mode GetMode() const { return m_mode; }
    std::shared_ptr<Curve> GetEditingCurve() const { return m_editingCurve; }

    MyPoint2D m_tempP1 = MyPoint2D::Invalid;
    MyPoint2D m_tempC1 = MyPoint2D::Invalid;
    MyPoint2D m_tempC2 = MyPoint2D::Invalid;
    MyPoint2D m_tempP2 = MyPoint2D::Invalid;

    bool m_creating = false;

private:
    struct Snapshot {
        MyGraphicsPath path;
        std::vector<bool> smooth;
        MyPoint2D tempC1;
        bool creating;
    };
    enum class DragKind { None, Point, Control1, Control2 };

    Snapshot TakeSnapshot() const;
    void RestoreSnapshot(const Snapshot& snapshot);
    bool SnapshotChanged(const Snapshot& snapshot) const;
    void PushUndo(const Snapshot& snapshot);
    void UpdatePreview(MyPoint2D pos);
    void FinalizeCreateSegment(MyPoint2D endpoint);
    void CloseCurve();
//    void EnterCreateMode(MyPoint2D pos);
    void CreateAndEnterEditMode(MyPoint2D pos);
    void EnterEditMode(const std::shared_ptr<Curve>& curve);
    void FinishMode(bool commit);
    void BeginDrag(int hitCode);
    void ApplyDrag(MyPoint2D pos);
    void SplitSegment(MyPoint2D pos);
    void ApplyPointCommand(int commandIndex, int action);
    void DisconnectClosedPoint(int commandIndex);
    void DisconnectOpenPoint(int commandIndex, bool disconnectLast);
    void ConnectBothEnds(int commandIndex);
    void RemovePoint(int commandIndex);
    void SetSegmentLinear(int segmentCommandIndex);
    int FindSmoothIndex(int commandIndex) const;
    int FindPreviousVertexCommand(int commandIndex) const;
    void UpdateCanvas();
    void ShowPointMenu(int commandIndex, const wxPoint& screenPosition);
    void RegisterDocumentUndo();

    Mode m_mode = Mode::Idle;
    std::shared_ptr<Curve> m_editingCurve;
    Snapshot m_initialEdit;
    Snapshot m_dragSnapshot;
    std::vector<Snapshot> m_undo;
    std::vector<Snapshot> m_redo;
    DragKind m_dragKind = DragKind::None;
    int m_dragCommandIndex = -1;
    int m_dragPointIndex = -1;
    int m_dragControlSegmentIndex = -1;
    bool m_dragged = false;
    bool m_createDragging = false;
    bool m_modifiedEdit = false;
    bool m_createdDuringMode = false;
    bool m_addAnchorPending = false;
    MyPoint2D m_dragMouseStart = MyPoint2D::Invalid;
};
