#pragma once

#include <string>
#include <vector>
#include <memory>
#include <vector>
#include <optional>
#include <wx/textctrl.h>
#include <wx/window.h>
#include <wx/timer.h>
#include <wx/cursor.h>

#include "MyGeometry.h"
#include "MyGraphicsContext.h"

class MyTextAttr : public wxTextAttr
{
public:
    // Default constructor
    MyTextAttr();

    // Copy constructor (handles cloning from another wxTextAttr or MyTextAttr)
    MyTextAttr(const wxTextAttr& attr);

    // Forwarding constructor for other wxTextAttr constructor variants (e.g., color, font)
    template<typename... Args>
    MyTextAttr(Args&&... args) 
        : wxTextAttr(std::forward<Args>(args)...), m_fractPointSize(0.0)
    {
        m_fractPointSize = static_cast<double>(GetFontSize());
    }

    // Getters and Setters
    double GetFractionalPointSize() const;
    void SetFractionalPointSize(double pointSize);
    std::string ToString() const;
    bool FromString(std::string str);
    void CalcFontSizeAndOffset(double *fontsize, double *offset,
        MyGraphicsContext *gc = nullptr) const;

    // Note: If MyStyledText::PixelIsPoint is true, the font point size
    // is interpreted as pixel size; i.e. a 10-point font will be set
    // as a "7.5-point" font (= 10-pixel font) on GTK and MSW, where
    // the DPI of the wxGraphicsContext is 96.
    // These methods accept defaultFaceName to interpret "."
    wxFont GetFontForGC(MyGraphicsContext *gc,
        const wxString &defaultFaceName = "") const;
    void SetTextAttribute(MyGraphicsContext* gc,
        const wxString &defaultFaceName = "") const;

    // We disable GetFont() method, and implement GetFontForGC(), because
    // the scaling factor for the font size depends on the DPI of GC.
    wxFont GetFont() const { return wxFont(); } //  Returns an invalid font
   
    //  Override of the wxTextAttr method
    bool Apply(const MyTextAttr& style, const MyTextAttr* compareWith = nullptr);

    //  Equality check
    bool IsEqual(const MyTextAttr& attr);

    // デフォルトのテキスト属性
    static const MyTextAttr &GetDefaultTextAttr();
    static const wxString &GetSystemFaceName();

    // Utility functions for converting facenames
    // Convert faceName to available name (first look at installed fonts,
    // then look up conversion map, then return the fallback name)
    // This method accepts defaultFaceName to interpret "."
    static wxString AmendFaceName(const wxString &faceName,
        const wxString &defaultFaceName = "");
    // Set conversion map
    static void SetReplacementFaceName(const wxString &srcFaceName,
        const wxString &replacementFaceName);

private:
    double m_fractPointSize;
    static MyTextAttr s_defaultAttr;
    //  map from non-existent facename to existing facename
    static std::unordered_map<wxString, wxString, wxStringHash, wxStringEqual>
         s_faceNameMap;
    //  default font name
    static wxString s_defaultFaceName;
    static wxString s_systemFaceName;
};

// Represents a position where a style begins
struct AttrEntry {
    MyTextAttr attr;
    size_t start;
};

// Return type of AttrForPos
struct AttrRange {
    MyTextAttr attr;
    size_t start;
    size_t end;
};

// Struct representing lineCache entries
struct LineCacheEntry {
    MyTextAttr attr;
    size_t startPos = 0;     //  文字列の開始位置
    size_t endPos = 0;       //  文字列の終了位置
    double x = 0.0;       //  描画開始位置
    double y = 0.0;       //  ベースラインの位置
    double ascent = 0.0;  //  アセント：行のベースラインより上の高さ
    double descent = 0.0; //  ディセント：行のベースラインより下にはみ出す高さ
    double baseOffset = 0.0;  //  行のベースライン位置に対するフォントベースラインのオフセット
    double ascent_l = 0.0;    //  この物理行全体のアセント
    double descent_l = 0.0;   //  この物理行全体のディセント
    std::vector<double> listOfWidths; // 部分文字列の幅
    int lnum = 0;      // 物理行番号
    int endOfLine = 0; // 1 = \n, 2 = wrapping point
};

//  Callback for getting default document font
using DefaultFontCallback = std::function<wxString()>;

class MyStyledText {
public:
    MyStyledText();

    // Copy constructor; do not copy cached internal data
    MyStyledText(const MyStyledText& text) {
        m_content = text.m_content;
        m_attrlist = text.m_attrlist;
        m_defaultFontCallback = text.m_defaultFontCallback;
    }

    //  Methods
    size_t AttrIndexForPos(size_t pos) const;
    AttrRange AttrForPos(size_t pos, const MyTextAttr *defaultAttr = nullptr) const;
    std::string AttrToString(const MyTextAttr& attr) const;

    void SetDefaultFontCallback(DefaultFontCallback callback)
        { m_defaultFontCallback = callback; }

    //  Apply attributes for the selected range
    // compare が nullptr でなければ、attr と *compare で異なる属性のみを変更する
    void ApplyAttrForRange(size_t s, size_t e,
        const MyTextAttr& attr, const MyTextAttr *compare = nullptr);

    // データ変更のコアロジック（置換後の新しいカーソル位置を返す）
    size_t ReplaceTextData(size_t s, size_t e, const std::wstring& text, const MyTextAttr& currentAttr);

    // 他のスタイル付きテキストデータを指定位置 s に挿入する（挿入後の文字数を返す）
    size_t InsertStyledTextData(size_t s, const MyStyledText& srcData);

    // クリップボード用のシリアライズ（JSON文字列を返す）
    std::string ToJsonString(size_t s = 0, size_t e = std::string::npos) const;

    // JSON文字列からデータを復元する（成功したらtrue）
    bool FromJsonString(const std::string& jsonStr);

    //  lineCache のハンドリング
    // 行キャッシュの再計算（m_targetWidthが0の場合は論理行の途中で折返ししない）
    void SetTargetWidth(double width);
    void RecalcLineCache();
    void RecalcLineCacheIfNeeded();
    void ClearLineCache();
    // For debug
    void DumpLineCache();

    // 座標（左上からの相対値）に対応する文字位置を返す
    // （戻り値：文字位置、およびEOLフラグ）
    std::pair<std::optional<size_t>, bool> PositionForCoord(double x, double y);
    
    // 指定位置の文字を囲む四角形を計算（位置は左上からの相対値）
    // 文字が範囲外の場合は std::nullopt を返す
    // outBaseline が nullptr でなければベースラインのy座標を返す
    std::optional<MyRect2D> RectForPosition(size_t pos, bool rectAtEOL = false,
        bool fullLineHeight = true, double *outBaseline = nullptr);

    // 指定範囲を囲む四角形の並びを計算（位置は左上からの相対値）
    // 範囲内に文字がないときは長さ0のvectorを返す
    // tightBound が true のときは内部で wxGraphicsPath を作成して余白なしの四角形を計算する（遅い）
    std::vector<MyRect2D> RectsForRange(size_t start, size_t end, bool tightBound = false);

    // Rectangle to enclose all text
    // If outBaseline is not nullptr, then returns the y-coordinate of the
    // baseline of the first character
    MyRect2D EnclosingRect(double *outBaseline = nullptr);
    
    std::pair<double, double> CalcOptimumSize(double limitWidth = 0.0);

    // Draw the content in MyGraphicsContext. If start and len are
    // given, the specified substring is drawn.
    void DrawInGC(MyGraphicsContext *gc, double x, double y,
        int start = 0, int len = INT_MAX);

    // Data members
    std::wstring m_content; 
    std::vector<AttrEntry> m_attrlist;

    // internal information for text drawing (with wrapping)
    std::vector<LineCacheEntry> m_lineCache;
    double m_targetWidth = 0.0;

    //  Callback for obtaining default document font
    DefaultFontCallback m_defaultFontCallback = nullptr;

    //  Global flag
    //  This affects all methods of MyTextAttr, MyStyledText, and MyStyledTextEdit
    //  that handles font size. If true, then the font size is adjusted so that
    //  the pixel size of the font becomes the specified point size.
    static bool PixelIsPoint;
};

// Define the custom selection changed event (replaces wx.lib.newevent)
wxDECLARE_EVENT(wxEVT_SELECTIONCHANGED, wxCommandEvent);

class MyStyledTextEdit : public wxWindow {
public:
    MyStyledTextEdit(wxWindow* parent, wxWindowID id, 
                     const wxPoint& pos = wxDefaultPosition, 
                     const wxSize& size = wxDefaultSize, 
                     long style = 0);
    virtual ~MyStyledTextEdit();

    // GUI側の置換メソッド
    void Replace(size_t s, size_t e, const std::wstring& text);
    void InsertStyledText(size_t, const MyStyledText &srcText);

    // Setter and getter for the selection
    void SetSelection(size_t s, size_t e, 
                      bool drawCursorAtEOL = false, 
                      std::optional<size_t> extendingPosition = std::nullopt, 
                      bool sendSelectionChangedEvent = true);
    std::pair<size_t, size_t> GetSelection() const { return m_selection; }
    bool HasSelection() const { return m_selection.first < m_selection.second; }
                      
    void SetCurrentStyle(std::optional<MyTextAttr> style = std::nullopt);
    MyTextAttr GetCurrentStyle() const;
    
    void SetDefaultStyle(const MyTextAttr& style);
    MyTextAttr GetDefaultStyle() const;

    // データモデルの ApplyAttrForRange を呼び出すラッパーメソッド
    // compare が nullptr でなければ、attr と *compare で異なる属性のみを変更する
    void ApplyAttrForRange(size_t s, size_t e,
        const MyTextAttr& attr, const MyTextAttr *compare = nullptr);

    // 表示スケールの設定
    void SetScale(double scale);

    // 選択範囲のショートカット
    void SelectAll();
    void SelectNone();

    // テキスト全体の取得と設定（標準の wxTextCtrl/wxTextEntry に近い命名）
    std::wstring GetValue() const;
    void SetValue(const std::wstring& str);

    // 指定範囲のテキスト取得
    std::wstring GetRange(size_t s, size_t e) const;

    // Get the whole styled text
    MyStyledText GetStyledText() const { return m_textData; }

    // テキスト編集メソッド
    void InsertText(size_t pos, const std::wstring& text);
    void Remove(size_t s, size_t e);
    void GetSelection(size_t *s, size_t *e);
    void Clear();
    void WriteText(const std::wstring& text);
    void StartEditing();
    void EndEditing();
    void Undo();
    void Redo();
    bool CanUndo() const { return !m_undoHistory.empty(); }
    bool CanRedo() const { return !m_redoHistory.empty(); }

    // クリップボードのサポート
    void Copy();
    bool IsPastable();
    void Paste();

    // インサーションポイントのセッター／ゲッター
    void SetInsertionPoint(size_t pos);
    size_t GetInsertionPoint() const;

    void SetCompositionText(const std::wstring& text, size_t cursorPos);
    wxRect GetCompositionCaretRect();

    void SetAutoResize(bool autoResize) { m_autoResize = autoResize; }
    bool GetAutoResize() { return m_autoResize; }

    //  This window can accept focus
    bool AcceptsFocus() const override { return true; }

    //  Pass the callback to the internal m_textData
    void SetDefaultFontCallback(DefaultFontCallback callback)
        { m_textData.SetDefaultFontCallback(callback); }

    static const wxString ClipboardID;

private:
    struct EditState {
        std::wstring content;
        std::vector<AttrEntry> attrlist;
        std::pair<size_t, size_t> selection;
    };

    // Event Handlers
    void OnPaint(wxPaintEvent& event);
    void OnResize(wxSizeEvent& event);
    void OnTimer(wxTimerEvent& event);
    void OnChar(wxKeyEvent& event);
#if defined(__WXMSW__)
    void OnKeyDown(wxKeyEvent& event);
#endif

    // マウスイベント関連のメソッド
    void OnMouseEvents(wxMouseEvent& event);
    void DoMouseDown(wxMouseEvent& event);
    void DoMouseDragging(wxMouseEvent& event);
    void DoMouseUp(wxMouseEvent& event);

#if defined(__WXOSX__)
    friend void MyStyledTextEditCocoaAttach(MyStyledTextEdit* textEdit);
    friend void MyStyledTextEditCocoaDetach(MyStyledTextEdit* textEdit);
#endif

#if defined(__WXMSW__)
    bool MSWHandleMessage(WXLRESULT* result, WXUINT message,
                          WXWPARAM wParam, WXLPARAM lParam) override;
    void UpdateImePosition();
#endif

#if defined(__WXGTK__)
    void GTKHandleRealized() override;
    int GTKIMFilterKeypress(GdkEventKey* event) const override;
    void EnsureGtkImePreedit();
    void UpdateGtkImePreedit();
    void UpdateGtkImePosition();
    bool m_gtkUsePreeditEnabled{false};
    unsigned long m_gtkPreeditStartHandler{0};
    unsigned long m_gtkPreeditChangedHandler{0};
    unsigned long m_gtkPreeditEndHandler{0};
    unsigned long m_gtkCommitHandler{0};
#endif

    // 指定された文字位置（カーソル位置）が画面内に収まるようにスクロール位置を調整
    void MakePositionVisible(size_t cpos, bool needsRefresh = true);

    std::pair<double, double> CalcOptimumSize(); // 戻り値は幅、高さ

    // 描画のコアロジック (引数に MyRect2D を使用)
    void DrawContentsOnGC(MyGraphicsContext* gc, const MyRect2D& rect);


    void RestartTimer();

    // Static member
    // Initialized as an invalid cursor and later a real IBeam cursor will be loaded at runtime
    //static inline wxCursor s_ibeamCursor;

    // Data-Model Instance
    MyStyledText m_textData;

    // Default and current text attribues
    MyTextAttr m_defaultAttr;
    MyTextAttr m_currentAttr;

    // GUI and State Variables (C++17 std::optional replaces Python's None equivalents)
    std::pair<size_t, size_t> m_selection{0, 0};
    std::wstring m_compositionText;
    size_t m_compositionCursorPos{0};
    
    bool m_isEditing{false};
    bool m_drawCursorAtEOL{false};
    
    std::optional<double> m_lastHorizontalCoord; // std::optional handles "None"
    std::optional<size_t> m_extendingPosition;
    std::optional<size_t> m_mouseDownPos;

    wxTimer m_timer;
    int m_timerCount{0};

    //  Treat one pixel as one point. If true, N-point font is drawn as N-pixel font.
    //  This causes smaller fonts on MSW and GTK platforms (where screen is 96 dpi).
    bool m_pixelIsPoint = false;

    //  Scaling factor: only used for scaling the graphic context.
    //  All metrics calculation will be done without this scaling factor.
    double m_scale{1.0};

    //  Drawing offset from the left-top side of the bounding rectangle.
    //  These are in "logical" (internal) coordinates
    double m_offset_x{0.0};
    double m_offset_y{0.0};

    bool m_autoResize{false};

private:
    //  テキスト変更直後の内部処理
    void ProcessAfterEdit(size_t spos);
    EditState CaptureEditState() const;
    void CommitEdit(const EditState& before);
    bool HasSameData(const EditState& state) const;
    void RestoreEditState(const EditState& state);

    wxDECLARE_EVENT_TABLE();

    std::vector<EditState> m_undoHistory;
    std::vector<EditState> m_redoHistory;
    bool m_suppressUndoRecording{false};
};
