#pragma once

#include <cstdint>
#include <vector>

#include <wx/bitmap.h>
#include <wx/image.h>

#include "CObject.h"

class Image : public CObject {
public:
    Image() = default;
    ~Image() override = default;

    ObjectType GetType() const override { return ObjectType::Image; }

    bool LoadFile(const wxString& path, wxString* error = nullptr);
    bool LoadClipboardImage(const wxImage& image,
        std::vector<unsigned char> encoded = {}, int imageType = wxBITMAP_TYPE_ANY);
    void SetPlacement(Document* doc, MyPoint2D center);
    void SetTrimPreview(bool enabled) { m_trimPreview = enabled; }
    bool IsTrimPreview() const { return m_trimPreview; }
    int GetImageWidth() const { return m_image.IsOk() ? m_image.GetWidth() : 0; }
    int GetImageHeight() const { return m_image.IsOk() ? m_image.GetHeight() : 0; }
    const wxImage& GetImage() const { return m_image; }

    json ToDict(const std::vector<CObjSPtr>& objlist, IndexLists& indexLists) override;
    int FromDict(json& dict, const std::vector<CObjSPtr>& objlist,
        const IndexMaps& indexMaps) override;

    void UpdateBoundsForDoc(Document* doc) override;
    void DrawForDoc(Document* doc, MyGraphicsContext* gc, MyRect2D rect,
        bool printing = false, bool selected = false) override;
    void DrawSelectionMarkForDoc(Document* doc, MyGraphicsContext* gc,
        MyRect2D rect) override;
    int HitTestInDoc(MyPoint2D pos, Document* doc) override;
    PosInfo TransformPositionInDoc(Document* doc, const wxAffineMatrix2D& tr) override;
    PosInfo RestorePositionInDoc(Document* doc, const PosInfo& pos) override;
    bool IsObjectContainedInPolygon(const std::vector<MyPoint2D>& points,
        wxPolygonFillMode rule = wxODDEVEN_RULE) override;
    std::vector<ObjectInfo> GetObjectInfoInDoc(Document* doc) const override;
    ObjectInfo ApplyObjectInfoInDoc(Document* doc, const ObjectInfo& info) override;
    std::string DumpForDoc(Document* doc) override;

    static std::string EncodeBase64(const std::vector<unsigned char>& input);
    static bool DecodeBase64(const std::string& input, std::vector<unsigned char>* output);

    // The full, untrimmed image rectangle in document coordinates.
    ParaBase m_para;
    // double m_scaleX = 1.0;
    // double m_scaleY = 1.0;
    // double m_angle = 0.0; // turns, clockwise in document coordinates
    double m_trimX = 0.0;
    double m_trimY = 0.0;
    double m_trimWidth = 0.0;
    double m_trimHeight = 0.0;

private:
    bool SetImageData(const wxImage& image, std::vector<unsigned char> encoded,
        int imageType);
    void RebuildBasisAroundCenter();
    void NormalizeTrim();
    MyPoint2D ImagePointToDoc(double x, double y) const;
    bool DocPointToImage(MyPoint2D point, MyPoint2D* imagePoint) const;

    wxImage m_image;
    wxBitmap m_bitmap;
    std::vector<unsigned char> m_encodedData;
    int m_imageType = wxBITMAP_TYPE_ANY;
    bool m_trimPreview = false;
};

inline std::shared_ptr<Image> lockAsImage(CObjPtr ptr)
{
    auto object = ptr.lock();
    return object && object->GetType() == ObjectType::Image
        ? std::static_pointer_cast<Image>(object) : nullptr;
}