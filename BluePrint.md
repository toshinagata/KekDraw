# Blueprint of Project KekDraw, a Drawing Application for Chemical Structures

## 1. Tech Stack & Environment
- **Language:** C++17
- **GUI Framework:** wxWidgets (using `wxGraphicsContext`)
- **Build System:** CMake
- **Target Platform:** macOS, Linux, Windows

## 2. Core Architecture & Design Patterns
- **Pattern:** MVC (Model-View-Controller)

- **Coordinate System:**

  All coordinates in Document will be in points, but when rendering to `wxGraphicsContext`, the drawing is done in pixels and the font size are scaled to pixel unit; for example, on wxGTK the `wxGraphicsContext` is 96dpi, a 10-point font will be drawn as 7.5-point font (= 10-pixel font). Support of high-resolution displays on wxMSW (using `FromDIP`) is implemented.

- **Wrapper Class for Drawing:**

  A wrapper class `MyGraphicsContext` is defined, which handles `wxGraphicsContext` for screen drawing, and `MySVGGraphicsContext` and `MyPDFGraphicsContext` for SVG/PDF exporting. The PDF export is implemented by use of `wxPdfDocument`, which is externally built and linked, except for some bugfixes (the source files in `wxpdfdoc/src` folder).

  For graphics path, a wrapper class `MyGraphicsPath` is defined. Its `content` member is a variant of `wxGraphicsPath` and `MyPathCommandList`. `MyPathCommandList` is a vector is `MyPathCommand` struct, and also used as an internal representation of drawable objects.

- **Memory Management:**

  Use modern C++ memory management (`std::shared_ptr`, `std::unique_ptr`). Avoid raw pointers for ownership, except where it is certainly safe. 

## 3. Drawing Object Model (The "Model")

- **Base Class:** `CObject` (Abstract)

  All drawable items inherit from a base class `CObject`.

  - `CObjSPtr`: equivalent to `std::shared_ptr<CObject>`. The Document primarily owns `CObject`s as a vector of `CObjSPtr`, named `m_objects`.
  - `CObjPtr`: equivalent to `std::weak_ptr<CObject>`. Other than in `Document::m_objects`, the `CObject` will be referred as `CObjPtr`, except where the Document could release the ownership (e.g. in the undo stack, etc.)
  - Virtual Methods:
    - `virtual ObjectType GetType() const = 0;` // Returns one of the enum ObjectType.
    - `virtual json ToDict(const std::vector<CObjSPtr> &objlist) = 0;` // Serialize. The object is assumed to be contained in objlist.
    - `virtual int FromDict(json &dict, const std::vector<CObjSPtr> &objlist) = 0;` // Deserialize. The object is assumed to be contained in objlist.
    - `virtual void UpdateBoundsForDoc(Document *doc) = 0;` // Calculate the bounding rectangle etc. The member `m_bounds` is a polygon that includes the object, `m_boundRect` is a rectangle (with sides parallel to the horizontal and vertical axes) that includes the object. The members `m_mouseBounds` and `m_mouseBoundRect` are similar to `m_bounds` and `m_boundRect`, but with a small margin for hit test.
    - `virtual void DrawForDoc(Document *doc, wxGraphicsContext *gc, MyRect2D rect, bool printing = false, bool selected = false) = 0;` // Draw itself. Document is passed because the document-wide settings may be necessary during drawing. `rect` is the clipping rectangle, but so far it is not used.
    - `virtual void DrawSelectionMarkForDoc(Document *doc, wxGraphicsContext *gc, MyRect2D rect) = 0;` // Draw selection marks for itself.
    - `virtual void DrawMouseMarkForDoc(Document *doc, MyGraphicsContext *gc, MyRect2D rect);` // Draw editing marks when the appropriate tool is active (not pure virtual; the base class implements filling the mouse-hit area in semi-transparent cyan color.)
    - `virtual int HitTestInDoc(MyPoint2D pos, Document *doc) = 0;` // Hit test for the mouse. `pos` is converted to internal coordinates before this method is called.
    - `virtual PosInfo TransformPositionInDoc(Document *doc, const wxAffineMatrix2D &tr) = 0;` // Transform position. `PosInfo` is a `std::variant` that holds necessary information to restore the original position.
    - `virtual PosInfo RestorePositionInDoc(Document *doc, const PosInfo &pos) = 0;` // Restore position. This method is primarily used for undo. The reason that `TransformPositionInDoc` is not used for undo is that applying inverse transform could be unprecise.
    - `virtual bool IsObjectContainedInPolygon(const std::vector<MyPoint2D>& points, wxPolygonFillMode rule = wxODDEVEN_RULE) = 0;` // Check if this object is contained in a polygon.
    - `virtual std::vector<ObjectInfo> GetObjectInfoInDoc(Document *doc) const = 0;` // Retrieve the object properties for Information Panel.
    - `virtual ObjectInfo ApplyObjectInfoInDoc(Document *doc, const ObjectInfo &info) = 0;` // Edit the object property as requested from Information Panel.
    - `virtual std::string DumpForDoc(Document *doc) = 0;` // This method is for debugging, giving a string representation of an object.

- **Derived Classes:**
  - `Atom`: Represents an atom (in a chemical sense). An atom holds a vector of bonded atoms (as `CObjPtr`).
  - `Bond`: Represents a bond (in a chemical sense). A bond holds the atoms at its terminals (as `CObjPtr`). Because bonds and atoms refer each other, handling of inserting/removing these objects should need special consideration to make these mutual references consistent, which is implemented in `Document::RemoveAnObjectAtIndex()`. 
  - `Line`: Represents a straight line, with optional arrow heads. Arrow heads are implemented as `Marker`, which is not a subclass of `CObject` but defines the drawing path for the arrow heads. `Marker`s are managed as a global list, and referred with integer indices in each `CObject`-derived drawable object.
  - `Caption`: Represents a styled text.
  - `CArc`: Represents an arc, with optional arrow heads. The handling of the arrow heads are similar to that in `Line`.
  - `Modifier`: Represents a small symbol for indicating some chemical meaning. The drawing entity of `Modifier` is defined as `ModifierDef`, which is managed as a global list, in a similar manner as `Marker`s.
  - `Image`: Represents an image that is supported by wxImage. It can be transformed so that the image fits in the parallelogram defined as `m_para`. It can be cropped with the original image untouched.
  - `RectShape`: Represents a rectangle (actually a parallelogram), a corner-rounded rectangle, or an ellipse.
  - `Curve`: Represents a collection of connected line segments and cubic Bezier curve segments. The internal representation `m_path` is a `MyGraphicsPath` object with `MyPathCommandList` variant. A `Curve` may be either open or closed. The closed path starts with a "MoveTo" path command and ends with a "Close" path command, and the second last command should be "LineTo" or "CurveTo" path command with the destination point coincide with the first "MoveTo" point. Each connection point has a boolean "smooth" attribute, which indicates that the tangents of two adjacent bezier curves at the point are colinear.

- **Custom Geometry Classes:** The following classes are defined.
  - `MyPoint2D`: a subclass of wxPoint2DDouble, defined in `MyGeometry.{h,cpp}`.
  - `MyRect2D`: a subclass of wxRect2DDouble, defined in `MyGeometry.{h,cpp}`.

- **Styled Text:** Custom classes `MyTextAttr`, `MyStyledText`, and `MyStyledTextEdit` are implemented to handle styled text (defined in `MyStyledTextEdit.{h,cpp}`).

- **Handling of Font Names:**
  - In objects handling styled texts (`Atom` and `Caption`), the font names are stored, and the corresponding `wxFont`s are created at drawing and text-metrics calculation.
  - If the document is loaded from a file and contains fonts that are not installed in the present system, the font names are preserved, and the `wxFont` with the default font name is used. A special font name "." indicates the default font.
  - At present, the default font is detemined at startup in the following order: (1) if "Noto Sans JP" or "Noto Sans CJK JP" is present, it is used; (2) if "Hiragino Sans" is present, it is used; (3) otherwise, `wxNORMAL_FONT` is used. This logic is hardcoded in `MyTextAttr::AmendFaceName()`. In the future, the choice of default font should be configurable and locale-aware.
  - The font-face and font-size toolbar menus use `MyOwnerDrawnComboBox`, a read-only owner-drawn combo sized for a 24-pixel toolbar. Unavailable font faces are italicized; selected text attributes are shown with a check mark when uniform and hyphens when mixed.

- **Undo Architecture:** The document owns an `UndoManager` object, which takes care of document-level undo/redo capability. The undo/redo stacks are implemented as a vector of `Action = std::function<void()>`. A new undo operation is registered via `UndoManager::RegisterUndo(Action)`. In most cases a lambda expression is passed as the undo action. `MyStyledTextEdit` also maintains per-instance undo/redo history for text and style edits; that history is not persisted.

## 4. Drawing Tools & State Machine (The "Controller")

  The class `Controller` creates a `wxFrame`, which has `Canvas` (see below) and other tool controls.

  `Controller` manages user interactions via a Tool State pattern.

- **Base Tool:** `ToolSet`
  - Virtual Methods for Mouse Events: `DoMouseDown()`, `DoMouseMove()`, `DoMouseUp()`, `DoMouseMoving()`. Each accepts `wxMouseEvent` and `MyPoint2D`, the latter being converted to internal coordinates.
  - Virtual Methods for Key Events: `DoKey()`.
  - Other Virtual Methods:
    - `Activate()` (initializes the tool)
    - `CleanUp()` (closes the tool)
    - `GetCursor()` (returns an appropriate `wxCursur`)
    - `GetType()` (for runtime examination of tool type)
    - `SetIndexValueFromPopup()` (select variant; see below)
    - `IsEditing()` (indicates the tool is in 'editing mode')
    - `IsTextEditing()` (indicates the tool has text-edit box)
    - `SetTextAttribute()` (apply the given text attribute to the text-edit box; only meaningful when IsTextEditing() is true)

- **Derived Tools:**
  Each tool handles creation of a new object, as well as editing an existing object. The editing is usually invoked by mouse down event on the object. The behavior can depend on the hit point of the object, which is given by `CObject::HitTestInDoc`. The hit point can be visualized during mouse moving by `CObject::DrawMouseMarkForDoc`. 

  - `LassoToolSet`: Selects, moves, or resizes existing `CObject`s.
  - `LabelToolSet`: Change the label of `Atom`.
  - `BondToolSet`: Creates a `Bond`, together with `Atom`s if necessary.
  - `CaptionToolSet`: Creates a `Caption`.
  - `LineToolSet`: Creates a `Line`.
  - `RingToolSet`: Creates a ring with `Atom`s and `Bond`s.
  - `EraserToolSet`: Erase clicked objects.
  - `ArcToolSet`: Creates a `CArc`.
  - `ModifierToolSet`: Creates a `Modifier`.
  - `ImageTrimToolSet`: Active during cropping of `Image` object. This tool is exceptional, in that this is not activated by a tool button, but by selecting "Trim Image..." menu command. The `Controller` has `m_imageTrimTool` and `m_savedToolSet` to handle activation and deactivation of the image trim tool.
  - `CurveToolSet`: Creates and edits a `Curve`.

- **Tools having variants:**
  Some of the tools have variants (like `CArc` with different center angles). These variants are expressed with an integer (`m_indexValue`), and selectable by user via `MyBitmapPopupButton` user interface.

## 5. Canvas & Rendering (The "View")
- **Class Name:** `Canvas`, a subclass of `wxScrolledWindow`.
- **Rendering Method:** Handled inside the `EVT_PAINT` event using `wxPaintDC` and drawing onto a `wxGraphicsContext`. Double-buffering is not explicitly used at present.
- **Redraw Strategy:** `Controller::SetNeedsDisplay(wxRect2DDouble rect)` is invoked when the object list changes or during active dragging.
- **Text Style Control:** The main wxFrame has a tool bar at the top, which contains the font name/size menus and bold/italic/superscript/subscript buttons. These are activated when the label or caption is edited or one or more label or caption objects are selected via the lasso tool. The menus are implemented as `MyOwnerDrawnComboBox`, because the standard popup button does not support drawing marks to indicate currently used items.
- **Zoom:** Scale changes keep the document point at the visible viewport center as close as the scroll increments allow. The View menu provides Zoom In/Out commands with Command-Plus and Command-Minus shortcuts; zoom steps vary with the current scale. The tool bar in the main frame also has a scale menu. The zoom factor is stored in `m_scaleDIP`, which means scaling factor based on device-independent pixels (DIP). The canvas also has `m_scale` member, which is a scaling factor based on "logical pixels" in wxWidgets. When drawing, the `wxGraphicsContext` is scaled by `m_scale`, so that the drawing coordinates need not to be processed by `FromDIP`.

## 6. Information Panel

The main window has an information panel (`InfoNotebook.{h,cpp}`), which shows and allows changing various settings of the Document and selected objects. The panel has two tabs, "Document" and "Objects".

- **"Document" tab:** This tab allows user to change the document-wide settings, such as default bond length, bond width, etc. The text boxes are associated with the appropriate entry of `DocumentSettings` (in `Document.h`).
- **"Objects" tab:** This tab shows user the properties of the currently selected objects. Some of them are read-only, and others can be edited. The properties to show in this tab is retrived by `CObject::GetObjectInfoInDoc()`. The text edit triggers call to `CObject::ApplyObjectInfoInDoc()`, which will change the object property.

Some of the properties deserve special attention:
- **width, height, rotation, skew angle**: Some of the objects have internal coordinate, that is expressed by `m_para` member of type `ParaBase`. This member defines the origin and two principle axes. For these objects, the properties `width, height, rotation, skew angle` are calculated and shown to the user in Information Panel. The conversion between `ParaBase` and these properties are described in the class definition os `ParaBase` in `CObject.h`. `rotation` and `skew angle` are shown as turn unit (see below). `height` can be negative, in which case rotation of v1 to v2 is counterclockwise.
- **Angle values**: Some of the objects have angle properties. The `rotation` and `skew angle` described above are examples of such properties. These properties are treated in turn unit internally, and shown to the user in degree unit.

## 7. Coding Standards
When generating code for this project, always adhere to the following rules:
1. **C++17 Standards:** Use `auto`, `std::optional`, structured bindings, and smart pointers where applicable.
2. **wxWidgets Conventions:** Use of `Bind()` is preferred over standard wxWidgets event tables. For text handling, `std::string` is used for handling JSON, `std::wstring` or `wchar_t[]` is used for styled text, and `wxString` is used for interfacing wxWidgets-specific features. Interconversion between `std::string` and `std::wstring` can be done via `wxString`, since that would be the most effortless way.
3. **No Halucinations:** If a class member or helper function is needed but not defined in this project, ask or implement it cleanly within the requested scope.
4. **Do not read _memo_KekDraw.md:** This file is a memo for human and not organized.
