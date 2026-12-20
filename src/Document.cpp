#include "Document.h"
#include "DocumentManager.h"
#include "Controller.h"
#include "Atom.h"
#include "Bond.h"
#include "Line.h"
#include "CArc.h"
#include "Caption.h"
#include "Modifier.h"
#include "Image.h"
#include "RectShape.h"
#include "Curve.h"
#include "ImageExportSettings.h"
#include "Canvas.h"
#include "ToolSet.h"
#include "MySVGGraphicsContext.h"
#include "MyPDFGraphicsContext.h"
#include "InfoNotebook.h"

#include <wx/file.h>
#include <wx/filename.h>
#include <wx/image.h>
#include <wx/mstream.h>
#include <wx/wfstream.h>
#include <wx/zipstrm.h>
#include <wx/pdfdocument.h>
#include <wx/pdfdoc.h>
#include <wx/pdfdc.h>
#include <wx/fontenum.h>

#include <algorithm>

namespace {
wxString ExtensionForBitmapType(wxBitmapType type)
{
    wxImageHandler* handler = wxImage::FindHandler(type);
    if (handler) {
        return handler->GetExtension();
    }
    //  Fallback for resource, embedded data, and legacy platform constants
    switch (type)
    {
        case wxBITMAP_TYPE_BMP_RESOURCE:
            return "bmp";
        case wxBITMAP_TYPE_ICO_RESOURCE:
        case wxBITMAP_TYPE_ICON_RESOURCE:
            return "ico";
        case wxBITMAP_TYPE_CUR_RESOURCE:
        case wxBITMAP_TYPE_MACCURSOR_RESOURCE:
            return "cur";
        case wxBITMAP_TYPE_PNG_RESOURCE:
            return "png";
        case wxBITMAP_TYPE_JPEG_RESOURCE:
            return "jpg";
        case wxBITMAP_TYPE_GIF_RESOURCE:
            return "gif";
        case wxBITMAP_TYPE_XBM_DATA:
            return "xbm";
        case wxBITMAP_TYPE_XPM_DATA:
            return "xpm";
        case wxBITMAP_TYPE_PICT_RESOURCE:
            return "pict";
        default:
            return wxEmptyString;
    }
}
}

json DocumentSettings::ToDict() const
{
    json dict = {
        {"bondLength", bondLength},
        {"bondWidth", bondWidth},
        {"bondSpacing", bondSpacing},
        {"marginWidth", marginWidth},
        {"wedgeWidth", wedgeWidth},
        {"hashSpacing", hashSpacing},
        {"boldWidth", boldWidth},
        {"labelFontName", labelFontName},
        {"labelFontSize", labelFontSize},
        {"fixedLength", fixedLength},
        {"fixedAngle", fixedAngle},
        {"paperId", paperId},
        {"orientation", orientation},
        {"pageMargin", pageMargin},
        {"paperSize", { paperSize.GetWidth(), paperSize.GetHeight() }},
        {"scale", scale}
    };
    return dict;
}

int DocumentSettings::FromDict(const json& dict)
{
    try {
        if (!dict.is_object())
            return 1;
        if (dict.contains("bondLength")) bondLength = dict.at("bondLength").get<double>();
        if (dict.contains("bondWidth")) bondWidth = dict.at("bondWidth").get<double>();
        if (dict.contains("bondSpacing")) bondSpacing = dict.at("bondSpacing").get<double>();
        if (dict.contains("wedgeWidth")) wedgeWidth = dict.at("wedgeWidth").get<double>();
        if (dict.contains("hashSpacing")) hashSpacing = dict.at("hashSpacing").get<double>();
        if (dict.contains("boldWidth")) boldWidth = dict.at("boldWidth").get<double>();
        if (dict.contains("marginWidth")) marginWidth = dict.at("marginWidth").get<double>();
        if (dict.contains("labelFontName")) labelFontName = dict.at("labelFontName").get<std::string>();
        if (dict.contains("labelFontSize")) labelFontSize = dict.at("labelFontSize").get<double>();
        if (dict.contains("fixedLength")) fixedLength = dict.at("fixedLength").get<bool>();
        if (dict.contains("fixedAngle")) fixedAngle = dict.at("fixedAngle").get<bool>();
        if (dict.contains("paperId")) paperId = dict.at("paperId").get<int>();
        if (dict.contains("orientation")) orientation = dict.at("orientation").get<int>();
        if (dict.contains("pageMargin")) pageMargin = dict.at("pageMargin").get<double>();
        if (dict.contains("paperSize")) {
            const auto& size = dict.at("paperSize");
            if (!size.is_array() || size.size() != 2)
                return 1;
            const int width = size[0].get<int>();
            const int height = size[1].get<int>();
            if (width <= 0 || height <= 0)
                return 1;
            paperSize = wxSize(width, height);
        }
        if (dict.contains("scale")) scale = dict.at("scale").get<double>();
    } catch (const json::exception&) {
        return 1;
    }
    return 0;
}

void Document::InitializeMarkerList()
{
    //  Default markers
    //  Arrow
    s_markerList.push_back({
        0.0, {}, {},  //  width, color, fillColor are none
        (MyPathCommandList){
            { MyPathCommand::Type::MoveTo, {  0, 0 }},
            { MyPathCommand::Type::LineTo, { 4.8, 0 }},
            { MyPathCommand::Type::MoveTo, { -3, 3.3 }},
            { MyPathCommand::Type::LineTo, { 4.8, 0 }},
            { MyPathCommand::Type::LineTo, { -3, -3.3 }}
        }
    });
    //  Left arrow
    s_markerList.push_back({
        0.0, {}, {},
        (MyPathCommandList){
            { MyPathCommand::Type::MoveTo, { 0, 0 }},
            { MyPathCommand::Type::LineTo, { 4.8, 0 }},
            { MyPathCommand::Type::LineTo, { -3, -3.3 }}
        }
    });
    //  Right arrow
    s_markerList.push_back({
        0.0, {}, {},
        (MyPathCommandList){
            { MyPathCommand::Type::MoveTo, { 0, 0 }},
            { MyPathCommand::Type::LineTo, { 4.8, 0 }},
            { MyPathCommand::Type::LineTo, { -3, 3.3 }}
        }
    });  
}

void Document::InitializeModifierList()
{
    //  Modifiers
    double r = 1.2;
    double c = r * (4.0/3.0) * std::tan(PI/8);
    double rp = 1.7;
    double rm = 1.5;
    //  Lone pair
    s_modifierList.push_back({
        10, 5,
        { //  List of ModifierParts
            {  // parts[0]
                { 2.5, 2.5 },
                0, true,
                MyPathCommandList{
                    { MyPathCommand::Type::MoveTo, {-r, 0} },
                    { MyPathCommand::Type::CurveTo, {0, -r}, {-r, -c}, {-c, -r} },
                    { MyPathCommand::Type::CurveTo, {r, 0}, {c, -r}, {r, -c} },
                    { MyPathCommand::Type::CurveTo, {0, r}, {r, c}, {c, r} },
                    { MyPathCommand::Type::CurveTo, {-r, 0}, {-c, r}, {-r, c} },
                    { MyPathCommand::Type::Close }
                }
            },
            {  // parts[1]
                { 7.5, 2.5 },
                0, true,
                MyPathCommandList{
                    { MyPathCommand::Type::MoveTo, {-1.5, 0} },
                    { MyPathCommand::Type::CurveTo, {0, -r}, {-r, -c}, {-c, -r} },
                    { MyPathCommand::Type::CurveTo, {r, 0}, {c, -r}, {r, -c} },
                    { MyPathCommand::Type::CurveTo, {0, r}, {r, c}, {c, r} },
                    { MyPathCommand::Type::CurveTo, {-r, 0}, {-c, r}, {-r, c} },
                    { MyPathCommand::Type::Close }
                }
            }
        }
    });
    //  Radical
    s_modifierList.push_back({
        8, 5,
        { //  List of ModifierParts
            {  // parts[0]
                { 4, 2.5 },
                0, true,
                MyPathCommandList{
                    { MyPathCommand::Type::MoveTo, {-r, 0} },
                    { MyPathCommand::Type::CurveTo, {0, -r}, {-r, -c}, {-c, -r} },
                    { MyPathCommand::Type::CurveTo, {r, 0}, {c, -r}, {r, -c} },
                    { MyPathCommand::Type::CurveTo, {0, r}, {r, c}, {c, r} },
                    { MyPathCommand::Type::CurveTo, {-r, 0}, {-c, r}, {-r, c} },
                    { MyPathCommand::Type::Close }
                }
            }
        }
    });
    //  Anion
    s_modifierList.push_back({
        8, 5,
        { //  List of ModifierParts
            {  // parts[0]
                { 4, 2.5 },
                0.8, false,
                MyPathCommandList{
                    { MyPathCommand::Type::MoveTo, {-rm, 0} },
                    { MyPathCommand::Type::LineTo, {rm, 0} }
                }
            }
        }
    });
    //  Cation
    s_modifierList.push_back({
        8, 5,
        { //  List of ModifierParts
            {  // parts[0]
                { 4, 2.5 },
                0.8, false,
                MyPathCommandList{
                    { MyPathCommand::Type::MoveTo, {-rp, 0} },
                    { MyPathCommand::Type::LineTo, {rp, 0} },
                    { MyPathCommand::Type::MoveTo, {0, -rp} },
                    { MyPathCommand::Type::LineTo, {0, rp} }
                }
            }
        }
    });
    //  Radical anion
    s_modifierList.push_back({
        8, 5,
        { //  List of ModifierParts
            {  // parts[0]
                { 2, 2.5 },
                0, true,
                MyPathCommandList{
                    { MyPathCommand::Type::MoveTo, {-r, 0} },
                    { MyPathCommand::Type::CurveTo, {0, -r}, {-r, -c}, {-c, -r} },
                    { MyPathCommand::Type::CurveTo, {r, 0}, {c, -r}, {r, -c} },
                    { MyPathCommand::Type::CurveTo, {0, r}, {r, c}, {c, r} },
                    { MyPathCommand::Type::CurveTo, {-r, 0}, {-c, r}, {-r, c} },
                    { MyPathCommand::Type::Close }
                }
            },
            {  // parts[1]
                { 6, 2.5 },
                0.8, false,
                MyPathCommandList{
                    { MyPathCommand::Type::MoveTo, {-rm, 0} },
                    { MyPathCommand::Type::LineTo, {rm, 0} }
                }
            }
        }
    });
    //  Radical cation
    s_modifierList.push_back({
        8, 5,
        { //  List of ModifierParts
            {  // parts[0]
                { 2, 2.5 },
                0, true,
                MyPathCommandList{
                    { MyPathCommand::Type::MoveTo, {-r, 0} },
                    { MyPathCommand::Type::CurveTo, {0, -r}, {-r, -c}, {-c, -r} },
                    { MyPathCommand::Type::CurveTo, {r, 0}, {c, -r}, {r, -c} },
                    { MyPathCommand::Type::CurveTo, {0, r}, {r, c}, {c, r} },
                    { MyPathCommand::Type::CurveTo, {-r, 0}, {-c, r}, {-r, c} },
                    { MyPathCommand::Type::Close }
                }
            },
            {  // parts[1]
                { 6, 2.5 },
                0.8, false,
                MyPathCommandList{
                    { MyPathCommand::Type::MoveTo, {-rp, 0} },
                    { MyPathCommand::Type::LineTo, {rp, 0} },
                    { MyPathCommand::Type::MoveTo, {0, -rp} },
                    { MyPathCommand::Type::LineTo, {0, rp} }
                }
            }
        }
    });
}

Document::Document(wxString name)
{
    //  Initialize application-wide data (if necessary)
    if (s_markerList.size() == 0) {
        InitializeMarkerList();
    }
    if (s_modifierList.size() == 0) {
        InitializeModifierList();
    }
    m_undoManager.SetChangeCallback([this]() { ShowModifiedState(); });
    if (name == "") {
        s_untitledCount++;
        name = wxString::Format(_("Untitled %d"), s_untitledCount);
    }
    m_name = name;
    GetUndoManager().SetSavedState();
}

//  Make this document top
void Document::MakeTop(bool showAndRaise)
{
    DocumentManager::Get().MakeDocumentTop(this, showAndRaise);
}

//  Static method: serialize given objects
json Document::ToDict(const std::vector<CObjSPtr>& objlist)
{
    json dict;
    dict["class"] = "Document";
    json objs = json::array();
    IndexLists indexLists;
    for (auto obj: objlist) {
        if (obj) {
            json j = obj->ToDict(objlist, indexLists);
            objs.push_back(j);  // j may be empty
        }
    }
    dict["objects"] = objs;
    if (indexLists.markers.size() > 0) {
        //  Serialize marker list
        json markers = json::array();
        for (int i = 0; i < indexLists.markers.size(); i++) {
            int index = indexLists.markers[i];
            const Marker *mp = Document::MarkerForIndex(index);
            if (mp) {
                json marker = mp->ToDict();
                json entry = {};
                entry["index"] = index;
                entry["marker"] = marker;
                markers.push_back(entry);
            }
        }
        dict["markers"] = markers;
    }
    if (indexLists.modifiers.size() > 0) {
        //  Serialize modifier list
        json modifiers = json::array();
        for (int i = 0; i < indexLists.modifiers.size(); i++) {
            int index = indexLists.modifiers[i];
            const ModifierDef *dp = Document::ModifierForIndex(index);
            if (dp) {
                json mdict = dp->ToDict();
                json entry = {};
                entry["index"] = index;
                entry["modifierDef"] = mdict;
                modifiers.push_back(entry);
            }
        }
        dict["modifierDefs"] = modifiers;
    }
    return dict;
}

std::string Document::ToJSONString(const std::vector<CObjSPtr>& objlist)
{
    json dict = Document::ToDict(objlist);
    return dict.dump();
}

//  Static method: deserialize from dict
//  m_settings is ignored. Existing objects are not touched
//  Returns 0 if success. Returns N+1 when N-th object in "objects" had a problem.
//  Returns -1 if dict does not have "objects" element, or that element is not an array
int Document::FromDict(json &dict, std::vector<CObjSPtr>& outObjects)
{
    if (!dict.contains("objects"))
        return -1;
    std::vector<CObjSPtr> objlist;
    IndexMaps indexMaps;
    json &objs = dict["objects"];
    if (!objs.is_array())
        return -1;
    try {
        //  Build marker map from dict["markers"]
        if (dict.contains("markers")) {
            json &markers = dict["markers"];
            for (int i = 0; i < markers.size(); i++) {
                json &m = markers[i];
                if (m.contains("index") && m.contains("marker")) {
                    int index = m["index"];
                    Marker marker;
                    if (marker.FromDict(m["marker"]) == 0) {
                        int docIndex = Document::IndexOfMarker(marker);
                        if (docIndex >= 0) {
                            indexMaps.markers[index] = docIndex;
                        }
                    }
                }
            }
        }
        //  Build modifier map from dict["modifierDefs"]
        if (dict.contains("modifierDefs")) {
            json &mdefs = dict["modifierDefs"];
            for (int i = 0; i < mdefs.size(); i++) {
                json &m = mdefs[i];
                if (m.contains("index") && m.contains("modifierDef")) {
                    int index = m["index"];
                    ModifierDef modifier;
                    if (modifier.FromDict(m["modifierDef"]) == 0) {
                        int docIndex = Document::IndexOfModifier(modifier);
                        if (docIndex >= 0) {
                            indexMaps.modifiers[index] = docIndex;
                        }
                    }
                }
            }
        }
        //  Pass 1: create empty objects and build objlist
        for (int i = 0; i < objs.size(); i++) {
            CObjSPtr newobj;
            json o = objs[i];
            if (o.contains("class") && o["class"].is_string()) {
                std::string cname = o["class"];
                if (cname == "Atom")
                    newobj = std::make_shared<Atom>();
                else if (cname == "Bond")
                    newobj = std::make_shared<Bond>();
                else if (cname == "Line")
                    newobj = std::make_shared<Line>();
                else if (cname == "CArc")
                    newobj = std::make_shared<CArc>();
                else if (cname == "Caption")
                    newobj = std::make_shared<Caption>();
                else if (cname == "Modifier")
                    newobj = std::make_shared<Modifier>();
                else if (cname == "Image")
                    newobj = std::make_shared<Image>();
                else if (cname == "RectShape")
                    newobj = std::make_shared<RectShape>();
                else if (cname == "Curve")
                    newobj = std::make_shared<Curve>();
                else return i + 1;
            } else return i + 1;
            objlist.push_back(newobj);
        }
        //  Pass 2: initialize objects
        int i = 0;
        for (int i = 0; i < objs.size(); i++) {
            auto &ob = objlist[i];
            if (ob) {
                int result = ob->FromDict(objs[i], objlist, indexMaps);
                if (result != 0)
                    return i + 1;
            }
        }
        outObjects = std::move(objlist);
        return 0;
    } catch(...) {
        return -1;
    }
}

int Document::FromJSONString(const std::string& jsonStr, std::vector<CObjSPtr>& outObjects)
{
    try {
        auto j = nlohmann::json::parse(jsonStr);
        return Document::FromDict(j, outObjects);
    } catch(...) {
        return -1;
    }
}

int Document::IndexOfMarker(const Marker &marker)
{
    for (int i = 0; i < s_markerList.size(); i++) {
        if (marker == s_markerList[i])
            return i;
    }
    s_markerList.push_back(marker);
    return s_markerList.size() - 1;
}

const Marker *Document::MarkerForIndex(int index)
{
    if (index >= 0 && index < s_markerList.size())
        return &s_markerList[index];
    else return nullptr;
}

int Document::IndexOfModifier(const ModifierDef &modifierDef)
{
    for (int i = 0; i < s_modifierList.size(); i++) {
        if (modifierDef == s_modifierList[i])
            return i;
    }
    s_modifierList.push_back(modifierDef);
    return s_modifierList.size() - 1;
}

const ModifierDef *Document::ModifierForIndex(int index)
{
    if (index >= 0 && index < s_modifierList.size())
        return &s_modifierList[index];
    else return nullptr;
}

bool Document::SaveToPath(const wxString& path)
{
    wxFrame *frame = (m_controller ? m_controller->m_frame : nullptr);

    if (path.IsEmpty())
        return false;

    wxFFileOutputStream stream(path);
    if (!stream.IsOk()) {
        wxMessageBox(_("The document could not be opened for writing."),
            _("Save Failed"), wxOK | wxICON_ERROR, frame);
        return false;
    }
    json data = Document::ToDict(m_objects);
    data["settings"] = m_settings.ToDict();
    data["pageSize"] = { m_settings.pageSize.GetWidth(),
        m_settings.pageSize.GetHeight() };
    
    if (path.EndsWith(".kekdraw")) {
        //  Plain text format
        const std::string contents = data.dump(0) + "\n";
        if (!stream.WriteAll(contents.data(), contents.size()) ||
            !stream.Close()) {
            wxMessageBox(_("The document could not be written completely."),
                _("Save Failed"), wxOK | wxICON_ERROR, frame);
            return false;
        }
    } else {
        //  Zipped archive
        //  kekdraw/content.json: JSON text, except for the image binaries
        //  kekdraw/[0-9]+.EXT: image binaries (number begins with 1; EXT is the standard extension)
        std::vector<std::vector<uint8_t>> binaries;
        std::vector<wxString> imagePaths;
        try {
            json &objs = data.at("objects");
            for (int i = 0; i < objs.size(); i++) {
                json &o = objs[i];
                if (o["class"] == "Image") {
                    std::string data = o.at("data").get<std::string>();
                    int imageType = o.at("imageType").get<int>();
                    std::vector<uint8_t> encoded;
                    if (!Image::DecodeBase64(data, &encoded) || encoded.empty())
                        throw std::runtime_error(_("The Base64 encoding is incorrect."));
                    binaries.push_back(std::move(encoded));
                    imagePaths.push_back(
                        wxString::Format("%d.", static_cast<int>(binaries.size())) +
                        ExtensionForBitmapType(static_cast<wxBitmapType>(imageType)));
                    o["data"] = imagePaths.back().ToStdString();
                }
            }
            wxZipOutputStream zipStream(stream);
            if (!zipStream.IsOk())
                throw std::runtime_error(_("The ZIP compression cannot be initialized."));
            const std::string contents = data.dump(0) + "\n";
            if (!zipStream.PutNextEntry("kekdraw/contents.json") ||
                !zipStream.Write(contents.data(), contents.size()).IsOk())
                throw std::runtime_error(_("The JSON contents cannot be put into the ZIP archive."));
            for (int i = 0; i < binaries.size(); i++) {
                if (!zipStream.PutNextEntry("kekdraw/" + imagePaths[i]) ||
                !zipStream.Write(binaries[i].data(), binaries[i].size()).IsOk())
                throw std::runtime_error(
                    wxString::Format(_("The image file %s cannot be put into the ZIP archive."), imagePaths[i]));
            }
            zipStream.Close();
        } catch (const std::exception& e) {
            wxMessageBox(wxString::Format(_("The document could not be written correctly.\n%s"),
                wxString::FromUTF8(e.what())),
                _("Save Failed"), wxOK | wxICON_ERROR, frame);
            return false;
        }
    }
    stream.Close();
    m_filePath = path;
    m_name = wxFileName(path).GetName();
    GetUndoManager().SetSavedState();
    ShowModifiedState();
    return true;
}

static bool HasZipSignature(wxInputStream& stream)
{
    // Save current position (usually 0)
    wxFileOffset startPos = stream.TellI();

    unsigned char header[4] = {0};
    stream.Read(header, 4);
    size_t bytesRead = stream.LastRead();

    // Always rewind back to the original position
    stream.SeekI(startPos);

    if (bytesRead < 4) {
        return false;
    }

    // Standard ZIP Local File Header signature: "PK\x03\x04"
    static const unsigned char zipMagic[4] = { 0x50, 0x4B, 0x03, 0x04 };
    // Empty ZIP archive signature: "PK\x05\x06"
    static const unsigned char emptyZipMagic[4] = { 0x50, 0x4B, 0x05, 0x06 };

    return (std::memcmp(header, zipMagic, 4) == 0) ||
           (std::memcmp(header, emptyZipMagic, 4) == 0);
}

bool Document::LoadFromPath(const wxString& path)
{
    wxFrame *frame = (m_controller ? m_controller->m_frame : nullptr);

    if (path.IsEmpty())
        return false;

    wxFFileInputStream stream(path);
    if (!stream.IsOk()) {
        wxMessageBox(_("The document could not be opened for reading."),
            _("Load Failed"), wxOK | wxICON_ERROR, frame);
        return false;
    }

    bool loadAsZip = false;
    std::string contents;
    std::unordered_map<std::string, std::vector<uint8_t>> binaries;
    wxString errmsg;

    if (HasZipSignature(stream)) {
        // Keep wxLogNull in case a file starts with "PK.." but is truncated/corrupted
        wxLogNull logNo;
        wxZipInputStream zipStream(stream);
        std::unique_ptr<wxZipEntry> entry;
        while ((entry.reset(zipStream.GetNextEntry())),
            entry != nullptr) {
            // Normalize path separators in case the zip was created on Windows
            wxString name = entry->GetName(wxPATH_UNIX);
            wxString key;
            if (name == "kekdraw/contents.json") {
                // Read stream directly into a buffer
                char buffer[4096];
                while (!zipStream.Eof()) {
                    zipStream.Read(buffer, sizeof(buffer));
                    size_t bytesRead = zipStream.LastRead();
                    if (bytesRead > 0)
                        contents.append(buffer, bytesRead);
                }
            } else if (name.StartsWith("kekdraw/", &key)) {
                // Pre-allocate if size is known (GetSize() returns wxInvalidOffset if unknown)
                wxFileOffset size = entry->GetSize();
                std::vector<uint8_t> imageData;
                if (size != wxInvalidOffset && size > 0) {
                    imageData.resize(static_cast<size_t>(size));
                    zipStream.Read(imageData.data(), imageData.size());
                    if (zipStream.LastRead() != imageData.size()) {
                        errmsg = wxString::Format(_("Bad image data for %s"),
                            key.utf8_str());
                        break;
                    }
                } else {
                    // Fallback chunked read if entry size isn't stored in the local header
                    uint8_t buffer[4096];
                    while (!zipStream.Eof()) {
                        zipStream.Read(buffer, sizeof(buffer));
                        size_t bytesRead = zipStream.LastRead();
                        if (bytesRead > 0)
                            imageData.insert(imageData.end(), buffer, buffer + bytesRead);
                    }
                }
                binaries[key.ToStdString()] = std::move(imageData);
            }
        }
        if (zipStream.GetLastError() != wxSTREAM_NO_ERROR
            && zipStream.GetLastError() != wxSTREAM_EOF)
            errmsg = _("Invalid zip archive.");
        if (errmsg.IsEmpty())
            loadAsZip = true;
    }
    if (!loadAsZip) {
        //  Fallback to plain text
        stream.SeekI(0);
        const wxFileOffset length = stream.GetLength();
        if (length == wxInvalidOffset || length < 0 ||
            static_cast<unsigned long long>(length) > 64ULL * 1024 * 1024) {
            errmsg = _("The document file has an invalid or excessive size.");
        } else {
            contents.resize(static_cast<size_t>(length), '\0');
            if (length > 0 &&
                !stream.ReadAll(contents.data(), static_cast<size_t>(length))) {
                errmsg = _("The document could not be read completely.");
            }
        }
    }
    if (!errmsg.IsEmpty()) {
        wxMessageBox(errmsg, _("Load Failed"), wxOK | wxICON_ERROR, frame);
        return false;
    }

    try {
        json data = json::parse(contents);
        if (!data.is_object() || !data.contains("class") || data.at("class") != "Document")
            throw std::runtime_error(_("Not a KekDraw document"));
        //  Replace Image data tag with binary data
        if (binaries.size() > 0) {
            json &objs = data.at("objects");
            for (int i = 0; i < objs.size(); i++) {
                json &o = objs[i];
                if (o["class"] == "Image") {
                    std::string data = o.at("data").get<std::string>();
                    if (binaries.count(data) == 0)
                        throw std::runtime_error(
                            wxString::Format(_("Image file %s is not found"), data.c_str()));
                    o["data"] = Image::EncodeBase64(binaries[data]);
                }
            }
        }
        std::vector<CObjSPtr> objects;
        const int objectError = Document::FromDict(data, objects);
        if (objectError != 0)
            throw std::runtime_error("The document contains an invalid object");

        if (data.contains("settings") && m_settings.FromDict(data.at("settings")) != 0)
            throw std::runtime_error("The document settings are invalid");
        if (data.contains("pageSize")) {
            const auto& pageSize = data.at("pageSize");
            if (!pageSize.is_array() || pageSize.size() != 2
                || !pageSize[0].is_number_integer() || !pageSize[1].is_number_integer())
                throw std::runtime_error("The document page size is invalid");
            const int width = pageSize[0].get<int>();
            const int height = pageSize[1].get<int>();
            if (width <= 0 || height <= 0)
                throw std::runtime_error("The document page size is invalid");
            m_settings.pageSize = wxSize(width, height);
        }

        m_objects = std::move(objects);
        m_selection.clear();
        m_selectionPara = {};
        m_selectionBoundRect = {};
        m_undoManager.ClearHistory();
        m_filePath = path;
        m_name = wxFileName(path).GetName();
        GetUndoManager().SetSavedState();
        return true;
    } catch (const std::exception& e) {
        errmsg = wxString::Format(_("The document could not be loaded.\n%s"),
                wxString::FromUTF8(e.what()));
    }
    wxMessageBox(errmsg, _("Load Failed"), wxOK | wxICON_ERROR, frame);
    return false;
}

void Document::ShowModifiedState()
{
    bool modified = GetUndoManager().IsDirty();
    auto frame = (m_controller ? m_controller->m_frame : nullptr);
#if defined(__WXOSX__)
    if (frame) {
        frame->OSXSetModified(modified);
        frame->SetTitle(m_name);
    }
#else
    auto title = (modified ? m_name + " *" : m_name);
    if (frame)
        frame->SetTitle(title);
#endif
}

//  Document closing sequence
//  See comments on Controller::OnClose().
bool Document::CanClose(bool canVeto)
{
    if (GetUndoManager().IsDirty()) {
        wxString message = wxString::Format(
            _("The document \"%s\" is modified. Do you want to save it?"),
            (const char *)m_name.utf8_str());
        long style = wxYES_NO | wxCANCEL | wxICON_QUESTION;
        wxFrame *parent = (m_controller ? m_controller->m_frame : nullptr);
        if (!canVeto) {
            message = message + "\n" + _("(This operation cannot be canceled.)");
            style = wxYES_NO | wxICON_QUESTION;
        }
        int answer = wxMessageBox(
            message,
            _("Save Change"),
            style,
            parent
        );

        if (answer == wxYES) {
            return m_controller && m_controller->SaveDocument();
        }
        else if (answer == wxNO) {
            return true;
        } else return false;
    }
    return true;
}

//  Create an atom and append as the last object
//  (undo is implemented in InsertObjectsAtIndices())
void Document::CreateAnAtom(MyPoint2D pos, std::wstring label)
{
    auto atom = std::make_shared<Atom>(pos, label);
    atom->UpdateBoundsForDoc(this);
    InsertAnObjectAtIndex(std::move(atom), m_objects.size());
}

//  Create a bond between two atoms
//  (undo is implemented in InsertObjectsAtIndices())
void Document::CreateABond(CObjPtr atom1, CObjPtr atom2)
{
    auto bond = std::make_shared<Bond>(atom1, atom2);
    bond->UpdateBoundsForDoc(this);
    InsertAnObjectAtIndex(std::move(bond), m_objects.size());
}

//  Insert an object at the specified position
void Document::InsertAnObjectAtIndex(const CObjSPtr obj, size_t index, bool withUndo)
{
    if (index > m_objects.size())
        return;  //  Do nothing
    //  Redraw the bounding rect
    m_controller->SetNeedsDisplay(obj->m_mouseBoundRect);
    //  If the object is a Bond, then we need to update the 'bonded' member of Atoms
    if (obj->GetType() == ObjectType::Bond) {
        auto bp = std::static_pointer_cast<Bond>(obj);
        auto ap1 = bp->m_atom1.lock();
        auto ap2 = bp->m_atom2.lock();
        if (ap1 && ap1->GetType() == ObjectType::Atom
            && ap2 && ap2->GetType() == ObjectType::Atom) {
            Atom *a1 = static_cast<Atom *>(ap1.get());
            if (!containsWeakPtr(a1->m_bonded, bp->m_atom2)) {
                a1->m_bonded.push_back(bp->m_atom2);
                a1->UpdateBoundsForDoc(this);
                m_controller->SetNeedsDisplay(a1->m_mouseBoundRect);
            }
            Atom *a2 = static_cast<Atom *>(ap2.get());
            if (!containsWeakPtr(a2->m_bonded, bp->m_atom1)) {
                a2->m_bonded.push_back(bp->m_atom1);
                a2->UpdateBoundsForDoc(this);
                m_controller->SetNeedsDisplay(a2->m_mouseBoundRect);
            }
        }
        //  The bonds that include the terminal atoms should be redrawn
        auto blist = FindBondsIncludingAtoms({ bp->m_atom1, bp->m_atom2 }, std::vector<CObjPtr>{ obj });
        for (auto bb: blist) {
            //  We can safely assume bb is valid
            bb->UpdateBoundsForDoc(this);
            m_controller->SetNeedsDisplay(bb->m_mouseBoundRect);
        }
    }
    m_objects.insert(m_objects.begin() + index, std::move(obj));
    if (withUndo) {
    //    GetUndoManager().RegisterUndoWithArgs(&Document::RemoveAnObjectAtIndex,
    //        this, index, true);
        GetUndoManager().RegisterUndo([this, index]()
            { this->RemoveAnObjectAtIndex(index, true); });
    }
}

//  Remove an object at the specified position
void Document::RemoveAnObjectAtIndex(size_t index, bool withUndo)
{
    if (index >= m_objects.size())
        return;
    //  Remove the object and move into a local storage (obj)
    auto it = m_objects.begin() + index;
    auto obj = std::move(*it);
    m_objects.erase(it);
    //  If it is included in the selection, remove it
    auto it_sel = findWeakPtr(m_selection, (CObjPtr)(obj));
    if (it_sel != m_selection.end()) {
        m_selection.erase(it_sel);
        ChangeSelection(m_selection); // Request OnChangeSelection
    }
    //  Redraw the bounding rect
    m_controller->SetNeedsDisplay(obj->m_mouseBoundRect);
    //  If the object is a Bond, then we need to update the 'bonded' member of Atoms
    if (obj->GetType() == ObjectType::Bond) {
        auto bp = std::static_pointer_cast<Bond>(obj);
        auto ap1 = bp->m_atom1.lock();
        auto ap2 = bp->m_atom2.lock();
        if (ap1 && ap1->GetType() == ObjectType::Atom
            && ap2 && ap2->GetType() == ObjectType::Atom) {
            Atom *a1 = static_cast<Atom *>(ap1.get());
            auto it1 = findWeakPtr(a1->m_bonded, bp->m_atom2);
            if (it1 != a1->m_bonded.end()) {
                a1->m_bonded.erase(it1);
                a1->UpdateBoundsForDoc(this);
                m_controller->SetNeedsDisplay(a1->m_mouseBoundRect);
            }
            Atom *a2 = static_cast<Atom *>(ap2.get());
            auto it2 = findWeakPtr(a2->m_bonded, bp->m_atom1);
            if (it2 != a2->m_bonded.end()) {
                a2->m_bonded.erase(it2);
                a2->UpdateBoundsForDoc(this);
                m_controller->SetNeedsDisplay(a2->m_mouseBoundRect);
            }
        }
        //  The bonds that include the terminal atoms should be redrawn
        auto blist = FindBondsIncludingAtoms({ bp->m_atom1, bp->m_atom2 }, std::vector<CObjPtr>{ obj });
        for (auto bb: blist) {
            //  We can safely assume bb is valid
            bb->UpdateBoundsForDoc(this);
            m_controller->SetNeedsDisplay(bb->m_mouseBoundRect);
        }
    }
    if (withUndo) {
        GetUndoManager().RegisterUndo([this, obj = std::move(obj), index]()
            { InsertAnObjectAtIndex(std::move(obj), index); });
    }
}

//  Insert objects at the specified positions
//  Note: the indices are those _after_ all objects are inserted successfully.
void Document::InsertObjectsAtIndices(
    const std::vector<CObjSPtr>& objs,
    const std::vector<size_t>& indices)
{
    size_t len = std::min(objs.size(), indices.size());
    if (len == 0)
        return;  //  No objects are inserted
    //  Construct a vector of pairs <obj, size_t> in ascending order of indices
    std::vector<std::pair<CObjSPtr, size_t>> vec;
    for (int i = 0; i < len; i++) {
        vec.push_back({objs[i], indices[i]});
    }
    std::sort(vec.begin(), vec.end(), [](const auto &a, const auto &b)
        { return a.second < b.second; });
    //  Insert objects in ascending order of indices
    for (auto p: vec) {
        if (p.second > m_objects.size())
            continue;  //  Cannot insert
        //  Call the single object version without undo
        InsertAnObjectAtIndex(std::move(p.first), p.second, false);
    }
    GetUndoManager().RegisterUndo([this, indices = indices]()
        { this->RemoveObjectsAtIndices(indices); });
}

//  Remove objects at the specified positions
void Document::RemoveObjectsAtIndices(
    const std::vector<size_t>& indices)
{
    if (indices.size() == 0)
        return;  //  No objects are removed
    //  Copy the indices and sort in ascending order
    auto vec = indices;
    std::sort(vec.begin(), vec.end());
    std::vector<CObjSPtr> objs;
    //  Remove objects in descending order, and store to a temporary buffer
    for (int i = vec.size() - 1; i >= 0; i--) {
        auto idx = vec[i];
        if (idx < m_objects.size()) {
            auto obj = m_objects[idx];  //  temporary copy
            RemoveAnObjectAtIndex(idx, false);  //  call the single object version without undo
            objs.push_back(std::move(obj));  //  objs is in reverse order
        }
    }
    //  Sort the removed objects in ascending order of indices
    std::reverse(objs.begin(), objs.end());
    GetUndoManager().RegisterUndo([this, objs = std::move(objs), vec = std::move(vec)]()
        { InsertObjectsAtIndices(objs, vec); });
}

void Document::ModifyAtomPositions(
    const std::vector<CObjPtr> &atoms,
    const std::vector<MyPoint2D> &poslist)
{
    size_t len = std::min(atoms.size(), poslist.size());
    //  1. Find bonds including the atoms
    auto bonds = FindBondsIncludingAtoms(atoms);
    //  2. Request redraw the screen area of atoms and bonds before move
    for (auto a: atoms) {
        if (auto as = a.lock()) {  // Convert to a shared_ptr
            m_controller->SetNeedsDisplay(as->m_mouseBoundRect);
        }
    }
    for (auto b: bonds) {
        //  We can safely assume b is valid
        m_controller->SetNeedsDisplay(b->m_mouseBoundRect);
    }
    //  3. Move the atoms to the new positions, calculate the bounding rect, and
    //  request redrawing
    std::vector<MyPoint2D> oposlist;
    for (size_t i = 0; i < len; i++) {
        auto &a = atoms[i];
        auto as = a.lock();
        if (as && as->GetType() == ObjectType::Atom) {
            auto ap = std::static_pointer_cast<Atom>(as);
            oposlist.push_back(ap->m_pos);
            ap->m_pos = poslist[i];
            ap->UpdateBoundsForDoc(this);
            m_controller->SetNeedsDisplay(ap->m_mouseBoundRect);
        } else {
            oposlist.push_back({0.0, 0.0});
        }
    }
    //  4. Update the bounding rect of bonds, and request redrawing
    for (auto b: bonds) {
        //  We can safely assume b is valid
        b->UpdateBoundsForDoc(this);
        m_controller->SetNeedsDisplay(b->m_mouseBoundRect);
    }
    //  5. Register undo (atoms and oposlist will be copied)
    m_undoManager.RegisterUndo([this, atoms = atoms, oposlist = std::move(oposlist)]()
        { ModifyAtomPositions(atoms, oposlist); });
}

void Document::TransformPositionsOfObjects(const std::vector<CObjPtr> &objs,
    const wxAffineMatrix2D &tr, std::vector<PosInfo> *oposlist)
{
    bool undoEnabled = m_undoManager.IsUndoEnabled();
    std::vector<PosInfo> olist;
    std::vector<CObjPtr> atomlist;
    for (auto o: objs) {
        PosInfo opos;
        if (auto op = o.lock()) {
            if (m_controller)
                m_controller->SetNeedsDisplay(op->m_mouseBoundRect);
            opos = op->TransformPositionInDoc(this, tr);
            if (m_controller)
                m_controller->SetNeedsDisplay(op->m_mouseBoundRect);
            if (op->GetType() == ObjectType::Atom) {
                atomlist.push_back(o);
            }
        }
        if (undoEnabled || oposlist)
            olist.push_back(opos);
    }
    if (atomlist.size() > 0) {
        auto bonds = FindBondsIncludingAtoms(atomlist);
        for (auto b: bonds) {
            b->UpdateBoundsForDoc(this);
            if (m_controller)
                m_controller->SetNeedsDisplay(b->m_mouseBoundRect);
        }
    }
    if (oposlist)
        *oposlist = olist;
    if (undoEnabled) {
        m_undoManager.RegisterUndo([this, objs = objs, poslist = std::move(olist)]()
            { RestorePositionsOfObjects(objs, poslist); });
    }
}

void Document::RestorePositionsOfObjects(const std::vector<CObjPtr> &objs,
    const std::vector<PosInfo> &poslist, std::vector<PosInfo> *oposlist)
{
    bool undoEnabled = m_undoManager.IsUndoEnabled();
    std::vector<PosInfo> olist;
    std::vector<CObjPtr> atomlist;
    for (int i = 0; i < objs.size(); i++) {
        auto &o = objs[i];
        PosInfo opos;
        if (auto op = o.lock()) {
            if (m_controller)
                m_controller->SetNeedsDisplay(op->m_mouseBoundRect);
            //  If oposlist[i] has no value, then we do not call RestorePositionInDoc
            if (!std::holds_alternative<std::monostate>(poslist[i])) {
                opos = op->RestorePositionInDoc(this, poslist[i]);
                if (m_controller)
                    m_controller->SetNeedsDisplay(op->m_mouseBoundRect);
            }
            if (op->GetType() == ObjectType::Atom) {
                atomlist.push_back(o);
            }
        }
        if (undoEnabled || oposlist)
            olist.push_back(opos);
    }
    if (atomlist.size() > 0) {
        auto bonds = FindBondsIncludingAtoms(atomlist);
        for (auto b: bonds) {
            b->UpdateBoundsForDoc(this);
            if (m_controller)
                m_controller->SetNeedsDisplay(b->m_mouseBoundRect);
        }
    }
    if (oposlist)
        *oposlist = olist;
    if (undoEnabled) {
        m_undoManager.RegisterUndo([this, objs = objs, poslist = std::move(olist)]()
            { RestorePositionsOfObjects(objs, poslist); });
    }
}

std::vector<CObjSPtr> Document::FindBondsIncludingAtoms(
    std::vector<CObjPtr> atoms,
    std::optional<std::vector<CObjPtr>> ignore)
{
    std::vector<CObjSPtr> retval;
    for (const auto& obj: m_objects) {
        if (obj->GetType() != ObjectType::Bond)
            continue;
        if (ignore.has_value() && containsWeakPtr(ignore.value(), CObjPtr(obj)))
            continue; 
        //  Downcasting to Bond
        std::shared_ptr<Bond> b = std::static_pointer_cast<Bond>(obj);
        if (containsWeakPtr(atoms, b->m_atom1) || containsWeakPtr(atoms, b->m_atom2)) {
            retval.push_back(obj);
        }
    }
    return retval;
}

//  Find bond between the two specified atoms
CObjSPtr Document::FindBondBetweenAtoms(CObjPtr atom1, CObjPtr atom2, 
    std::optional<std::vector<CObjPtr>> ignore)
{
    for (int i = 0; i < m_objects.size(); i++) {
        auto &b = m_objects[i];
        if (b->GetType() == ObjectType::Bond
            && (!ignore.has_value() || !containsWeakPtr(ignore.value(), (CObjPtr)(b)))) {
            Bond *bp = static_cast<Bond *>(b.get());
            if ((compareWeakPtr(bp->m_atom1, atom1) && compareWeakPtr(bp->m_atom2, atom2))
                || (compareWeakPtr(bp->m_atom1, atom2) && compareWeakPtr(bp->m_atom2, atom1))) {
                return b;
            }
        }
    }
    return nullptr;
}

void Document::ChangeLabelOfAtom(CObjPtr atom, const MyStyledText& styledLabel)
{
    auto ap = atom.lock();
    if (!ap || ap->GetType() != ObjectType::Atom)
        return;  //  Do nothing
    Atom *a = static_cast<Atom *>(ap.get());
    m_controller->SetNeedsDisplay(a->m_mouseBoundRect);
    auto oldLabel = std::move(a->m_styledLabel);
    a->m_styledLabel = styledLabel;
    a->m_label = a->m_styledLabel.m_content;
    a->UpdateBoundsForDoc(this);
    m_controller->SetNeedsDisplay(a->m_mouseBoundRect);
    auto bonds = FindBondsIncludingAtoms( { atom } );
    for (auto b: bonds) {
        //  We can safely assume b is not empty
        b->UpdateBoundsForDoc(this);
        m_controller->SetNeedsDisplay(b->m_mouseBoundRect);
    }
    GetUndoManager().RegisterUndo([this, atom = std::move(atom), oldLabel = std::move(oldLabel)]()
        { ChangeLabelOfAtom(atom, oldLabel); });
}

void Document::ChangeCaption(CObjPtr caption, const MyStyledText& styledText)
{
    auto cp = lockAsCaption(caption);
    if (!cp)
        return;
    m_controller->SetNeedsDisplay(cp->m_mouseBoundRect);
    auto oldText = styledText;
    std::swap(oldText, cp->m_styledText);
    cp->UpdateBoundsForDoc(this);
    m_controller->SetNeedsDisplay(cp->m_mouseBoundRect);
    GetUndoManager().RegisterUndo([this, caption = std::move(caption), oldText = std::move(oldText)]()
        { ChangeCaption(caption, oldText); });
}

void Document::ApplyTextAttrToObject(CObjPtr obj, const MyTextAttr &attr)
{
    auto op = obj.lock();
    if (!op)
        return;
    auto type = op->GetType();
    if (type == ObjectType::Atom) {
        auto styledText = static_cast<Atom *>(op.get())->m_styledLabel;
        auto len = styledText.m_content.size();
        if (len == 0)
            return;
        styledText.ApplyAttrForRange(0, len, attr);
        ChangeLabelOfAtom(obj, styledText);
    } else if (type == ObjectType::Caption) {
        auto styledText = static_cast<Caption *>(op.get())->m_styledText;
        auto len = styledText.m_content.size();
        if (len == 0)
            return;
        styledText.ApplyAttrForRange(0, len, attr);
        ChangeCaption(obj, styledText);
    }
}

void Document::ModifyBondAttributes(CObjPtr bond, const BondAttr &attr)
{
    auto bp = bond.lock();
    if (!bp || bp->GetType() != ObjectType::Bond)
        return;
    Bond *b = static_cast<Bond *>(bp.get());
    BondAttr uattr = b->m_attr;
    uattr.m_flags = attr.m_flags;  //  Limit the attributes to be modified

    if (attr.m_flags & BondAttr::Flags::HasStyle) {
        b->m_attr.m_style = attr.m_style;
    }
    if (attr.m_flags & BondAttr::Flags::HasMulti) {
        b->m_attr.m_multi = attr.m_multi;
    }
    if (attr.m_flags & BondAttr::Flags::HasAlign) {
        b->m_attr.m_align = attr.m_align;
    }
    if (attr.m_flags & BondAttr::Flags::HasWidth) {
        b->m_attr.m_width = attr.m_width;
    }
    if (attr.m_flags & BondAttr::Flags::HasSpacing) {
        b->m_attr.m_spacing = attr.m_spacing;
    }
    if (attr.m_flags & BondAttr::Flags::HasWedgeWidth) {
        b->m_attr.m_wedgeWidth = attr.m_wedgeWidth;
    }
    if (attr.m_flags & BondAttr::Flags::HasHashSpacing) {
        b->m_attr.m_hashSpacing = attr.m_hashSpacing;
    }
    if (attr.m_flags & BondAttr::Flags::HasBoldWidth) {
        b->m_attr.m_boldWidth = attr.m_boldWidth;
    }
    b->UpdateBoundsForDoc(this);
    m_controller->SetNeedsDisplay(b->m_mouseBoundRect);
    GetUndoManager().RegisterUndo([this, bond = std::move(bond), uattr = std::move(uattr)]()
        { ModifyBondAttributes(bond, uattr); });
}

//  Guess the double bond alignment (right, center, left)
BondAttr::Align Document::GuessDoubleBondAlignment(CObjPtr a1, CObjPtr a2)
{
    auto ap1 = lockAsAtom(a1);
    auto ap2 = lockAsAtom(a2);
    if (!ap1 || !ap2)
        return BondAttr::Align::Default;
    auto v1 = ap2->m_pos - ap1->m_pos;
    size_t n = ap1->m_bonded.size();
    double op1, op2;
    if (n != 2) {
        return BondAttr::Align::Center;
    }
    auto ap3 = lockAsAtom(ap1->m_bonded[0]);
    if (ap3 == ap2)
        ap3 = lockAsAtom(ap1->m_bonded[1]);
    auto v2 = ap3->m_pos - ap1->m_pos;
    op1 = v1.m_x * v2.m_y - v1.m_y * v2.m_x;
    n = ap2->m_bonded.size();
    if (n == 1) {
        op2 = op1;
    } else if (n == 2) {
        auto ap4 = lockAsAtom(ap2->m_bonded[0]);
        if (ap4 == ap1)
            ap4 = lockAsAtom(ap2->m_bonded[1]);
        auto v3 = ap4->m_pos - ap2->m_pos;
        op2 = v1.m_x * v3.m_y - v1.m_y * v3.m_x;
    } else {
        return BondAttr::Align::Center;
    }
    if (op1 > 0 && op2 > 0) {
        return BondAttr::Align::Right;
    } else if (op1 < 0 && op2 < 0) {
        return BondAttr::Align::Left;
    } else {
        return BondAttr::Align::Center;
    }
}

void Document::SwapBondTerminalAtoms(CObjPtr bond)
{
    if (auto bp = lockAsBond(bond)) {
        std::swap(bp->m_atom1, bp->m_atom2);
        GetUndoManager().RegisterUndo([this, bond]()
            { SwapBondTerminalAtoms(bond); });
    }
}

void Document::SetImageTrimForUndo(CObjPtr imageObj, 
    double x, double y, double width, double height)
{
    auto image = lockAsImage(imageObj);
    if (!image)
        return;
    const double oldX = image->m_trimX;
    const double oldY = image->m_trimY;
    const double oldWidth = image->m_trimWidth;
    const double oldHeight = image->m_trimHeight;
    image->m_trimX = x;
    image->m_trimY = y;
    image->m_trimWidth = width;
    image->m_trimHeight = height;
    image->UpdateBoundsForDoc(this);
    GetUndoManager().RegisterUndo([this, imageObj, oldX, oldY, oldWidth, oldHeight]() {
        SetImageTrimForUndo(imageObj, oldX, oldY, oldWidth, oldHeight);
    });
    if (m_controller) {
        m_controller->SetNeedsDisplay();
        m_controller->UpdateObjectInfo(false);
    }
}

void Document::ApplyObjectInfo(const ObjectInfo &info)
{
    if (info.type > ObjectInfo::Type::DocInfoTypeFirst &&
        info.type < ObjectInfo::Type::DocInfoTypeEnd) {
        ObjectInfo undoInfo;
        const double *dp = std::get_if<double>(&info.value);
        const std::string *sp = std::get_if<std::string>(&info.value);
        const std::wstring *wp = std::get_if<std::wstring>(&info.value);
        double *udp = nullptr;
        std::string *usp = nullptr;
        std::wstring *uwp = nullptr;
        switch (info.type) {
            case ObjectInfo::Type::DocBondLength:
                udp = &m_settings.bondLength;
                break;
            case ObjectInfo::Type::DocBondWidth:
                udp = &m_settings.bondWidth;
                break;
            case ObjectInfo::Type::DocBondSpacing:
                udp = &m_settings.bondSpacing;
                break;
            case ObjectInfo::Type::DocMarginWidth:
                udp = &m_settings.marginWidth;
                break;
            case ObjectInfo::Type::DocFontName:
                usp = &m_settings.labelFontName;
                break;
            case ObjectInfo::Type::DocFontSize:
                udp = &m_settings.labelFontSize;
                break;
            case ObjectInfo::Type::DocWedgeWidth:
                udp = &m_settings.wedgeWidth;
                break;
            case ObjectInfo::Type::DocHashSpacing:
                udp = &m_settings.hashSpacing;
                break;
            case ObjectInfo::Type::DocBoldWidth:
                udp = &m_settings.boldWidth;
                break;
            default:
                break;
        }
        if (dp && udp) {
            if (*udp != *dp) {
                //  The value has really changed
                undoInfo.value = *udp;
                *udp = *dp;
                undoInfo.type = info.type;
            }
        } else if (sp && usp) {
            if (*usp != *sp) {
                //  The value has really changed
                undoInfo.value = *usp;
                *usp = *sp;
                undoInfo.type = info.type;
            }
        } else if (wp && uwp) {
            if (*uwp != *wp) {
                //  The value has really changed
                undoInfo.value = *uwp;
                *uwp = *wp;
                undoInfo.type = info.type;
            }
        }
        if (undoInfo.type != ObjectInfo::Type::None) {
            GetUndoManager().RegisterUndo([this, info = std::move(undoInfo)]() {
                ApplyObjectInfo(info);
                m_controller->m_infoNotebook->UpdateValue(info);
            });
        }
    } else {
        //  Apply the object info to the selected objects
        //  StrokeColor info to Atom/Caption will change the text attributes
        wxColour newColor;
        MyTextAttr newAttr;
        auto uintp = std::get_if<uint32_t>(&info.value);
        for (auto o: m_selection) {
            if (auto os = o.lock()) {
                auto type = os->GetType();
                if (uintp && info.type == ObjectInfo::Type::StrokeColor &&
                    (type == ObjectType::Atom || type == ObjectType::Caption)) {
                    if (!newAttr.HasTextColour()) {
                        newColor.SetRGBA(*uintp);
                        newAttr.SetFlags(wxTEXT_ATTR_TEXT_COLOUR);
                        newAttr.SetTextColour(newColor);
                    }
                    //  Undo is handled in ApplyTextAttrToObject
                    ApplyTextAttrToObject(o, newAttr);
                } else {
                    auto undoInfo = os->ApplyObjectInfoInDoc(this, info);
                    if (undoInfo.type != ObjectInfo::Type::None) {
                        GetUndoManager().RegisterUndo(
                            [doc = this, os, info = std::move(undoInfo)]()
                            { if (os) os->ApplyObjectInfoInDoc(doc, info); });
                    }
                }
            }
        }
    }
    UpdateObjects();
    RecalcSelectionRect();
    m_controller->SetNeedsDisplay();
    m_controller->UpdateObjectInfo(true);
    if (info.type == ObjectInfo::Type::DocFontName || info.type == ObjectInfo::Type::DocFontSize)
        m_controller->UpdateFontRecords();
}

void Document::RecalcSelectionRect()
{
    if (m_selection.size() == 0) {
        m_selectionPara = {};
        m_selectionBoundRect = MyRect2D(0, 0, 0, 0);
    } else {
        ParaBase para;
        MyRect2D rect;
        for (int i = 0; i < m_selection.size(); i++) {
            auto mp = m_selection[i].lock();
            if (!mp)
                continue;
            if (para.v1.GetVectorLength() == 0.0) {
                para = mp->m_boundPara;
                rect = para.EnclosingRect();
            } else {
                rect.Union(mp->m_boundPara.EnclosingRect());
                para.SetRect(rect);
            }
        }
        double scale = 1.0;
        if (m_controller && m_controller->m_canvas)
            scale = m_controller->m_canvas->m_scale;
        double offset = 4.0 / scale;
        para.Inset(-offset);
        m_selectionPara = para;
        MyPoint2D tc = para.o + para.v1 * 0.5;
        MyPoint2D knob = tc - (10.0 / (scale * para.v2.GetVectorLength())) * para.v2;
        auto rect2 = MyRect2D::RectEnclosingPoints(
            { para.o, para.o + para.v1, para.o + para.v1 + para.v2, para.o + para.v2, knob }
        );
        offset = 6.0 / scale;
        rect2.Inset(-offset, -offset, -offset, -offset);
        m_selectionBoundRect = rect2;
    }
}

//  Change selection (does not support undo)
void Document::ChangeSelection(std::vector<CObjPtr> sel)
{
    if (!m_controller) {
        m_selection = std::move(sel);
        RecalcSelectionRect();
        return;
    }
    if (m_selection.size() > 0) {
        m_controller->SetNeedsDisplay(m_selectionBoundRect);
        if (m_selection.size() > 0) {
            for (auto m: m_selection) {
                if (auto mp = m.lock()) {
                    m_controller->SetNeedsDisplay(mp->m_mouseBoundRect);
                }
            }
        }
    }
    m_selection = std::move(sel);
    RecalcSelectionRect();
    m_controller->SetNeedsDisplay(m_selectionBoundRect);
    m_controller->SetSelectionHasChanged(true);
}

void Document::UpdateObjects(std::optional<std::vector<CObjPtr>> objects)
{
    if (objects.has_value()) {
        for (const auto& obj: objects.value()) {
            if (auto sobj = obj.lock()) {
                sobj->UpdateBoundsForDoc(this);
                if (m_controller)
                    m_controller->SetNeedsDisplay(sobj->m_mouseBoundRect);
            }
        }
    } else {
        for (const auto& sobj : m_objects) {
            sobj->UpdateBoundsForDoc(this);
            if (m_controller)
                m_controller->SetNeedsDisplay(sobj->m_mouseBoundRect);
        }
    }
}

void Document::ReorderObjects(std::vector<size_t> newOrder)
{
    std::vector<CObjSPtr> newObjects;
    newObjects.reserve(newOrder.size());
    for (auto idx: newOrder) {
        if (idx < m_objects.size())
            newObjects.push_back(std::move(m_objects[idx]));
    }
    std::swap(m_objects, newObjects);
    UpdateObjects();
    m_controller->SetNeedsDisplay();  //  Redraw all canvas
}

ExportDataType Document::ExportDataForObjects(ExportType type,
    std::optional<std::vector<CObjPtr>> objects,
    std::optional<MyRect2D> boundingBoxOverride,
    bool separateImages)
{
    ImageExportSettings &settings = ImageExportSettings::g_imageExportSettings;
    std::vector<CObjSPtr> obj;
    if (objects.has_value()) {
        //  Sort the objects by index order
        std::vector<size_t> indices;
        for (auto o: objects.value()) {
            auto idx = findIndex(m_objects, o.lock());
            if (idx != SIZE_MAX)
                indices.push_back(idx);
        }
        std::sort(indices.begin(), indices.end());
        for (auto idx: indices) {
            obj.push_back(m_objects[idx]);
        }
    } else {
        //  Collect all objects
        obj = m_objects; //  Copy
    }
    //  Calculate the bounding box
    MyRect2D boundingBox;
    if (boundingBoxOverride.has_value()) {
        boundingBox = boundingBoxOverride.value();
    } else {
        std::vector<MyRect2D> rects;
        for (auto so: obj) {
            rects.push_back(so->m_boundPara.EnclosingRect());
        }
        boundingBox = MyRect2D::RectEnclosingRects(rects);
        const double margin = settings.margin;
        boundingBox.Inset(-margin, -margin, -margin, -margin);
    }
    if (type == ExportType::SVG) {
        //  Create MySVGGraphicsContext
        const bool exportSeparateImages = separateImages && type == ExportType::SVG;
        MySVGGraphicsContext con(boundingBox, settings.convertTextToPath,
            exportSeparateImages);
        //  Draw background (if not transparent)
        if (!settings.transparentBackground) {
            con.SetPen(*wxTRANSPARENT_PEN);
            con.SetBrush(*wxWHITE_BRUSH);
            con.DrawRectangle(boundingBox.m_x, boundingBox.m_y,
                boundingBox.m_width, boundingBox.m_height);
        }
        //  Draw contents
        for (auto so: obj) {
            so->SetDrawingMode(DrawingMode::SVGExport);
            so->DrawForDoc(this, &con, boundingBox, true, false);
            so->SetDrawingMode(DrawingMode::Normal);
        }
        //  Get the result
        auto svgStr = con.GetSVGData();
        if (exportSeparateImages)
            return std::make_pair(std::move(svgStr), con.GetImageData());
        return svgStr;
    } else if (type == ExportType::PDF) {
        double w = boundingBox.m_width;
        double h = boundingBox.m_height;
        int orientation = wxPORTRAIT;
        if (boundingBox.m_width > boundingBox.m_height) {
            orientation = wxLANDSCAPE;
            std::swap(w, h);
        }
        wxPdfDocument pdf(orientation, w, h, wxT("pt"));
        pdf.SetMargins(0, 0, 0);
        pdf.SetAutoPageBreak(false);
        pdf.AddPage();
        wxPdfDC dc(&pdf, w, h);
        //  TODO: "convert text to path" is not tested yet
        MyPDFGraphicsContext *pgc = MyPDFGraphicsContext::Create(dc);
        if (pgc) {
            //  Set flag for scaling font (to calculate the baseline correctly)
            if (MyStyledText::PixelIsPoint) {
                pgc->m_scaleFontForMeasuringGC = true;
            }
            pgc->gc->Translate(-boundingBox.m_x, -boundingBox.m_y);
            //  Draw background (if not transparent)
            if (!settings.transparentBackground) {
                pgc->SetPen(*wxTRANSPARENT_PEN);
                pgc->SetBrush(*wxWHITE_BRUSH);
                pgc->DrawRectangle(boundingBox.m_x, boundingBox.m_y,
                    boundingBox.m_width, boundingBox.m_height);
            }
            //  Draw contents
            for (auto so: obj) {
                so->SetDrawingMode(DrawingMode::PDFExport);
                so->DrawForDoc(this, pgc, boundingBox, true, false);
                so->SetDrawingMode(DrawingMode::Normal);
            }
            delete pgc;
            //  Get the result
            const wxMemoryOutputStream &memStream = pdf.CloseAndGetBuffer();
            size_t bufferSize = memStream.GetOutputStreamBuffer()->GetBufferSize();
            std::vector<uint8_t> vec(bufferSize);
            memStream.CopyTo(vec.data(), vec.size());
            return vec;
        } else {
            return {};
        }
    } else if (type == ExportType::PNG || type == ExportType::JPEG) {
        const int width = settings.targetWidth;
        const int height = settings.targetHeight;
        if (width <= 0 || height <= 0 || boundingBox.m_width <= 0.0 ||
            boundingBox.m_height <= 0.0)
            return {};

        wxImage image(width, height, true);
        if (!image.IsOk())
            return {};
        image.SetRGB(wxRect(0, 0, width, height), 255, 255, 255);
        const bool isJpeg = type == ExportType::JPEG;
        image.InitAlpha();
        if (!isJpeg && settings.transparentBackground)
            std::fill_n(image.GetAlpha(), static_cast<size_t>(width) * height, 0);

        {
            MyGraphicsContext con;
            con.gc = wxGraphicsContext::Create(image);
            if (!con.gc)
                return {};
            con.Scale(width / boundingBox.m_width, height / boundingBox.m_height);
            con.Translate(-boundingBox.m_x, -boundingBox.m_y);
            if (isJpeg || !settings.transparentBackground) {
                con.SetPen(*wxTRANSPARENT_PEN);
                con.SetBrush(*wxWHITE_BRUSH);
                con.DrawRectangle(boundingBox.m_x, boundingBox.m_y,
                    boundingBox.m_width, boundingBox.m_height);
            }
            for (auto so: obj) {
                so->SetDrawingMode(DrawingMode::BitmapExport);
                so->DrawForDoc(this, &con, boundingBox, true, false);
                so->SetDrawingMode(DrawingMode::Normal);
            }
        }

        // On wxOSX, the image context renders through a bitmap and copies the
        // result back to wxImage when the graphics context is destroyed.
        if (isJpeg)
            image.SetOption(wxIMAGE_OPTION_QUALITY, settings.jpegQuality);
        wxMemoryOutputStream stream;
        const wxBitmapType bitmapType = isJpeg ? wxBITMAP_TYPE_JPEG : wxBITMAP_TYPE_PNG;
        if (!image.SaveFile(stream, bitmapType))
            return {};
        std::vector<uint8_t> bytes(static_cast<size_t>(stream.GetSize()));
        if (!bytes.empty())
            stream.CopyTo(bytes.data(), bytes.size());
        return bytes;
    }
    return {};  //  Return no value
}
