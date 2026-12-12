#include "MyColorDialog.h"
#include <wx/dcbuffer.h>
#include <wx/graphics.h>
#include <algorithm>
#include <cmath>
#include <utility>
#include <sstream>

#include "nlohmann/json.hpp"

bool ColorDesc::operator==(const ColorDesc &other) const
{
    if (type != other.type)
        return false;
    if (type == ColorDesc::Type::Single) {
        if (rgba != other.rgba)
            return false;
    } else {
        if (gradientStops.size() != other.gradientStops.size())
            return false;
        for (int i = 0; i < gradientStops.size(); i++) {
            auto &s1 = gradientStops[i];
            auto &s2 = other.gradientStops[i];
            if (s1.pos != s2.pos || s1.rgba != s2.rgba)
                return false;
        }
        if (type == ColorDesc::Type::LinearGradient) {
            if (direction != other.direction)
                return false;
        } else if (type == ColorDesc::Type::RadialGradient) {
            if (centerX != other.centerX || centerY != other.centerY)
                return false;
        }
    }
    return true;
}

std::string ColorDesc::ToJsonString() const
{
    nlohmann::json j;
    j["type"] = (int)type;
    if (type == Type::Single) {
        std::ostringstream colorString;
        colorString << std::uppercase << std::hex << std::setw(8)
            << std::setfill('0') << rgba;
        j["rgba"] = colorString.str();
    } else if (type != Type::None) {
        j["gradientStops"] = nlohmann::json::array();
        for (auto g: gradientStops) {
            nlohmann::json item;
            std::ostringstream colorString;
            colorString << std::uppercase << std::hex << std::setw(8)
                << std::setfill('0') << g.rgba;
            item["rgba"] = colorString.str();
            item["pos"] = g.pos;
            j["gradientStops"].push_back(item);
        }
        if (type == Type::LinearGradient) {
            j["direction"] = direction;
        } else if (type == Type::RadialGradient) {
            j["center"] = {centerX, centerY};
        }
    }
    return j.dump();
}

bool ColorDesc::FromJsonString(const std::string &str)
{
    ColorDesc desc;
    try {
        auto hexStrToUInt = [](const std::string &str, uint32_t *val) {
            std::istringstream iss(str);
            return (bool)(iss >> std::hex >> *val);
        };
        auto j = nlohmann::json::parse(str);
        if (!j.contains("type")) return false;
        desc.type = (Type)j["type"];
        if (desc.type == Type::Single) {
            if (j.contains("rgba")) {
                std::string s = j["rgba"];
                if (!hexStrToUInt(s, &desc.rgba))
                    return false;
            }
        } else if (desc.type != Type::None) {
            if (!j.contains("gradientStops")) return false;
            for (const auto& item: j["gradientStops"]) {
                GradientStop g;
                g.pos = item["pos"];
                std::string s = item["rgba"];
                if (!hexStrToUInt(s, &g.rgba))
                    return false;
                desc.gradientStops.push_back(g);
            }
            if (j.contains("direction"))
                desc.direction = j["direction"];
            if (j.contains("center")) {
                desc.centerX = j["center"][0].get<double>();
                desc.centerY = j["center"][1].get<double>();
            }
        }
        *this = std::move(desc);
        return true;
    } catch (...) {
        return false;
    }
}

GradientPanel::GradientPanel(wxWindow *parent, ColorDesc *colorDescPtr)
    : wxPanel(parent, wxID_ANY, wxDefaultPosition, wxSize(-1, parent->FromDIP(60))),
    m_colorDescPtr(colorDescPtr)
{
    SetSize(wxSize(-1, FromDIP(60)));
    Bind(wxEVT_PAINT, &GradientPanel::OnPaint, this);
    Bind(wxEVT_LEFT_DOWN, &GradientPanel::OnMouseDown, this);
    Bind(wxEVT_LEFT_UP, &GradientPanel::OnMouseUp, this);
    Bind(wxEVT_MOTION, &GradientPanel::OnMouseDragging, this);
    Bind(wxEVT_LEAVE_WINDOW, [this](wxMouseEvent &event) {
        if (!m_draggingMarker && !m_draggingDirection) {
            m_hitMarkerIndex = -1;
            m_movingMarkerPos = -1.0;
            SetCursor(wxCursor(wxCURSOR_ARROW));
            Refresh();
        }
        event.Skip();
    });
    std::sort(m_colorDescPtr->gradientStops.begin(), m_colorDescPtr->gradientStops.end(),
        [](const GradientStop &a, const GradientStop &b) { return a.pos < b.pos; });
    m_selectedMarkerIndex = m_colorDescPtr->gradientStops.empty() ? -1 : 0;
}

void GradientPanel::OnPaint(wxPaintEvent &event)
{
    if (m_colorDescPtr->type == ColorDesc::Type::Single ||
        m_colorDescPtr->type == ColorDesc::Type::None)
        return;  //  Draw nothing
    wxPaintDC dc(this);
    std::unique_ptr<wxGraphicsContext> gc(wxGraphicsContext::Create(dc));
    if (!gc)
        return;
    wxRect pr = PreviewRect();
    wxRect dr = DirectionRect();
    wxRect mr = MarkerRect();

    //  Create linear gradient brush and fill
    auto &stops = m_colorDescPtr->gradientStops;
    if (stops.size() < 2) {
        //  Draw only the borders
        gc->SetPen(*wxBLACK_PEN);
        gc->SetBrush(*wxWHITE_BRUSH);
        gc->DrawRectangle(pr.x, pr.y, pr.width, pr.height);
        gc->DrawRectangle(dr.x, dr.y, dr.width, dr.height);    
        return;
    }

    int nstops = stops.size();
    std::vector<wxColour> colors(nstops);
    for (int i = 0; i < nstops; i++) {
        colors[i].SetRGBA(stops[i].rgba);
    }
    wxGraphicsGradientStops wxstops(colors[0], colors[nstops - 1]);
    for (int i = 1; i < nstops - 1; i++) {
        wxstops.Add(colors[i], stops[i].pos);
    }
    wxGraphicsBrush linear = gc->CreateLinearGradientBrush(
        pr.x, pr.y, pr.x + pr.width, pr.y, wxstops);
    gc->SetPen(*wxBLACK_PEN);
    gc->SetBrush(linear);
    gc->DrawRectangle(pr.x, pr.y, pr.width, pr.height);

    //  Draw direction panel
    //  Linear: draw center point, direction point, and line
    //  Radial: draw center point
    auto drawPoint = [this, &gc](double x, double y) {
        gc->SetPen(*wxTRANSPARENT_PEN);
        gc->SetBrush(*wxWHITE);
        gc->DrawEllipse(x - FromDIP(4), y - FromDIP(4), FromDIP(8), FromDIP(8));
        gc->SetBrush(wxColour(50, 50, 50));
        gc->DrawEllipse(x - FromDIP(3), y - FromDIP(3), FromDIP(6), FromDIP(6));
    };
    if (m_colorDescPtr->type == ColorDesc::Type::LinearGradient) {
        //  Calculate the farthest point along the direction
        double sn = std::sin(m_colorDescPtr->direction * 2 * 3.14159265358979);
        double cs = std::cos(m_colorDescPtr->direction * 2 * 3.14159265358979);
        auto [dmin, dmax] = std::minmax({0.0, sn, cs, sn + cs});
        double x1 = dr.x + cs * dmin * dr.width;
        double y1 = dr.y + sn * dmin * dr.height;
        double x2 = dr.x + cs * dmax * dr.width;
        double y2 = dr.y + sn * dmax * dr.height;
        wxGraphicsBrush linear2 = gc->CreateLinearGradientBrush(
            x1, y1, x2, y2, wxstops);
        gc->SetPen(*wxBLACK);
        gc->SetBrush(linear2);
        gc->DrawRectangle(dr.x, dr.y, dr.width, dr.height);
        double x3 = dr.x + dr.width * 0.5;
        double y3 = dr.y + dr.height * 0.5;
        double x4 = x3 + (dr.width - 6) * cs * 0.5;
        double y4 = y3 + (dr.height - 6) * sn * 0.5;
        gc->SetPen(wxPen(wxColour(255, 255, 255, 200), FromDIP(3)));
        gc->StrokeLine(x3, y3, x4, y4);
        gc->SetPen(wxPen(*wxBLACK, FromDIP(1)));
        gc->StrokeLine(x3, y3, x4, y4);
        drawPoint(x3, y3);
        drawPoint(x4, y4);        
    } else if (m_colorDescPtr->type == ColorDesc::Type::RadialGradient) {
        //  Calculate the farthest corner from the gradient center
        auto squareSum = [](double x, double y) { return x*x + y*y; };
        double cx = m_colorDescPtr->centerX;
        double cy = m_colorDescPtr->centerY;
        double r = std::sqrt(std::max({ squareSum(cx, cy), squareSum(1.0 - cx, cy),
            squareSum(cx, 1.0 - cy), squareSum(1.0 - cx, 1.0 - cy) }));
        cx = dr.x + dr.width * cx;
        cy = dr.y + dr.height * cy;
        r = r * dr.width;
        wxGraphicsBrush radial = gc->CreateRadialGradientBrush(cx, cy,
            cx, cy, r, wxstops);
        gc->SetPen(*wxBLACK);
        gc->SetBrush(radial);
        gc->DrawRectangle(dr.x, dr.y, dr.width, dr.height);
        drawPoint(cx, cy);
    }
    //  Draw markers
    wxPoint2DDouble p[4];
    const int HIT = 1;
    const int SELECT = 2;
    const int REMOVING = 4;
    auto drawMarker = [this, &gc, &p, &mr](double pos, int flags, const wxColour &colour) {
        double x = mr.x + mr.width * pos;
        double y = mr.y + mr.height;
        if (flags & (SELECT | HIT)) {
            if (flags & HIT)
                gc->SetPen(wxPen(wxColour(255,100,100), 3, wxPENSTYLE_SOLID));
            else
                gc->SetPen(wxPen(wxColour(100,100,255), 3, wxPENSTYLE_SOLID));
            p[0] = { x - FromDIP(3), mr.y + static_cast<double>(FromDIP(1)) };
            p[1] = { x - FromDIP(6), y };
            p[2] = { x + FromDIP(6), y };
            p[3] = { x + FromDIP(3), mr.y + static_cast<double>(FromDIP(1)) };
            gc->DrawLines(4, p);
        }
        if (flags & REMOVING)
            gc->SetPen(*wxLIGHT_GREY_PEN);
        else
            gc->SetPen(*wxBLACK_PEN);
        gc->SetBrush(colour);
        p[0] = { x, (wxDouble)mr.y };
        p[1] = { x - FromDIP(5), y };
        p[2] = { x + FromDIP(5), y };
        gc->DrawLines(3, p);
    };
    for (int i = 0; i < nstops; i++) {
        if (i != m_hitMarkerIndex && i != m_selectedMarkerIndex)
            drawMarker(stops[i].pos, 0, colors[i]);
    }
    if (m_selectedMarkerIndex >= 0 && m_selectedMarkerIndex != m_hitMarkerIndex) {
        int flag = (m_isRemovingMarker ? REMOVING : SELECT);
        drawMarker(stops[m_selectedMarkerIndex].pos, flag,
            colors[m_selectedMarkerIndex]);
    }
    if (m_hitMarkerIndex >= 0)
        drawMarker(stops[m_hitMarkerIndex].pos, HIT,
            colors[m_hitMarkerIndex]);
    if (m_movingMarkerPos >= 0.0)
        drawMarker(m_movingMarkerPos, REMOVING, *wxWHITE);
}

int GradientPanel::HitTestMarker(const wxPoint &pos) const
{
    if (!MarkerRect().Contains(pos)) {
        //  Allow a little vertical reach for the triangular marker.
        wxRect r = MarkerRect();
        r.Inflate(FromDIP(8), FromDIP(8));
        if (!r.Contains(pos)) return -1;
    }
    wxRect mr = MarkerRect();
    int best = -1;
    //  Look for the marker under the mouse with largest pos
    for (int i = 0; i < (int)m_colorDescPtr->gradientStops.size(); ++i) {
        double x = mr.x + mr.width * m_colorDescPtr->gradientStops[i].pos;
        double dx = std::abs(pos.x - x);
        if (dx <= FromDIP(7) && pos.y >= mr.y - FromDIP(2) &&
            pos.y <= mr.y + mr.height + FromDIP(2)) {
            best = i;
        }
        //  For the right-most stops, only the first one is checked
        if (m_colorDescPtr->gradientStops[i].pos >= 1.0)
            break;
    }
    return best;
}

wxPoint GradientPanel::LinearDirectionAnchor() const
{
    wxRect dr = DirectionRect();
    double sn = std::sin(m_colorDescPtr->direction * 2.0 * 3.14159265358979);
    double cs = std::cos(m_colorDescPtr->direction * 2.0 * 3.14159265358979);
    return wxPoint(static_cast<int>(std::round(dr.x + dr.width * 0.5 + (dr.width - FromDIP(6)) * cs * 0.5)),
                   static_cast<int>(std::round(dr.y + dr.height * 0.5 + (dr.height - FromDIP(6)) * sn * 0.5)));
}

wxPoint GradientPanel::RadialCenterAnchor() const
{
    wxRect dr = DirectionRect();
    return wxPoint(static_cast<int>(std::round(dr.x + dr.width * m_colorDescPtr->centerX)),
                   static_cast<int>(std::round(dr.y + dr.height * m_colorDescPtr->centerY)));
}

uint32_t GradientPanel::InterpolateGradient(double pos) const
{
    const auto &stops = m_colorDescPtr->gradientStops;
    if (stops.empty()) return 0xff000000;
    pos = std::clamp(pos, 0.0, 1.0);
    if (pos <= stops.front().pos) return stops.front().rgba;
    if (pos >= stops.back().pos) return stops.back().rgba;
    for (size_t i = 1; i < stops.size(); ++i) {
        if (pos <= stops[i].pos) {
            double span = stops[i].pos - stops[i - 1].pos;
            double t = span > 0.0 ? (pos - stops[i - 1].pos) / span : 0.0;
            wxColour c1, c2;
            c1.SetRGBA(stops[i - 1].rgba);
            c2.SetRGBA(stops[i].rgba);
            auto channel = [t](unsigned char a, unsigned char b) {
                return static_cast<unsigned char>(std::round(a + (b - a) * t));
            };
            return wxColour(channel(c1.Red(), c2.Red()), channel(c1.Green(), c2.Green()),
                            channel(c1.Blue(), c2.Blue()), channel(c1.Alpha(), c2.Alpha())).GetRGBA();
        }
    }
    return stops.back().rgba;
}

void GradientPanel::NotifyGradientChanged()
{
    if (MyColorDialog *dialog = dynamic_cast<MyColorDialog*>(GetParent()))
        dialog->NotifyColorChanged();
    Refresh();
}

void GradientPanel::UpdateCursor(const wxPoint &pos)
{
    if (m_draggingMarker) {
        SetCursor(wxCursor(m_isRemovingMarker ? wxCURSOR_NO_ENTRY : wxCURSOR_HAND));
        return;
    }
    if (m_draggingDirection) {
        SetCursor(wxCursor(wxCURSOR_HAND));
        return;
    }

    wxRect mr = MarkerRect();
    mr.Inflate(8, 8);
    if (mr.Contains(pos)) {
        SetCursor(wxCursor(HitTestMarker(pos) >= 0 ? wxCURSOR_HAND : wxCURSOR_PENCIL));
        return;
    }
    wxRect dr = DirectionRect();
    if (dr.Contains(pos)) {
        wxPoint anchor = m_colorDescPtr->type == ColorDesc::Type::LinearGradient
            ? LinearDirectionAnchor() : RadialCenterAnchor();
        double dx = pos.x - anchor.x;
        double dy = pos.y - anchor.y;
        SetCursor(wxCursor(dx * dx + dy * dy <= 100.0 ? wxCURSOR_HAND : wxCURSOR_ARROW));
        return;
    }
    SetCursor(wxCursor(wxCURSOR_ARROW));
}

void GradientPanel::OnMouseDown(wxMouseEvent &event)
{
    wxPoint pos = event.GetPosition();
    m_mouseDownPos = pos;

    if (MarkerRect().Contains(pos) || wxRect(MarkerRect()).Inflate(8, 8).Contains(pos)) {
        int hit = HitTestMarker(pos);
        if (hit >= 0) {
            m_selectedMarkerIndex = hit;
            m_hitMarkerIndex = hit;
            m_draggingMarker = true;
            m_isRemovingMarker = false;
            m_dragMarkerIdentityPos = m_colorDescPtr->gradientStops[hit].pos;
            m_dragMarkerIdentityRgba = m_colorDescPtr->gradientStops[hit].rgba;
            CaptureMouse();
            SetTargetColorToDialog();
        } else if (m_movingMarkerPos >= 0.0) {
            uint32_t rgba = InterpolateGradient(m_movingMarkerPos);
            GradientStop stop{rgba, m_movingMarkerPos};
            auto &stops = m_colorDescPtr->gradientStops;
            auto it = std::lower_bound(stops.begin(), stops.end(), stop.pos,
                [](const GradientStop &a, double p) { return a.pos < p; });
            int index = (int)(it - stops.begin());
            stops.insert(it, stop);
            m_selectedMarkerIndex = index;
            m_hitMarkerIndex = index;
            SetTargetColorToDialog();
            NotifyGradientChanged();
        }
        UpdateCursor(pos);
        Refresh();
        return;
    }

    wxRect dr = DirectionRect();
    if (dr.Contains(pos)) {
        if (m_colorDescPtr->type == ColorDesc::Type::LinearGradient) {
            wxPoint anchor = LinearDirectionAnchor();
            if (std::abs(pos.x - anchor.x) <= FromDIP(8) && std::abs(pos.y - anchor.y) <= FromDIP(8)) {
                m_draggingDirection = true;
                m_dragDirectionAnchor = 1;
                CaptureMouse();
            }
        } else if (m_colorDescPtr->type == ColorDesc::Type::RadialGradient) {
            wxPoint anchor = RadialCenterAnchor();
            if (std::abs(pos.x - anchor.x) <= FromDIP(8) && std::abs(pos.y - anchor.y) <= FromDIP(8)) {
                m_draggingDirection = true;
                m_dragDirectionAnchor = 0;
                CaptureMouse();
            }
        }
        UpdateCursor(pos);
    }
}

void GradientPanel::OnMouseDragging(wxMouseEvent &event)
{
    wxPoint pos = event.GetPosition();
    wxRect mr = MarkerRect();

    if (m_draggingMarker && m_selectedMarkerIndex >= 0) {
        auto &stops = m_colorDescPtr->gradientStops;
        if (m_selectedMarkerIndex < (int)stops.size()) {
            bool endpoint = (m_selectedMarkerIndex == 0 || m_selectedMarkerIndex == stops.size() - 1);
            if (endpoint) {
                GradientStop clone{stops[m_selectedMarkerIndex].rgba, m_dragMarkerIdentityPos};
                clone.pos = std::clamp((double)(pos.x - mr.x) / mr.width, 0.0, 1.0);
                // Keep the original endpoint and add a separate stop when the mouse moved more than 3.0 pixels
                if (std::abs(clone.pos - m_dragMarkerIdentityPos) > FromDIP(3) / mr.width) {
                    if (m_dragMarkerIdentityPos == 0.0 || m_dragMarkerIdentityPos == 1.0) {
                        clone.rgba = m_dragMarkerIdentityRgba;
                        auto it = std::lower_bound(stops.begin(), stops.end(), clone.pos,
                            [](const GradientStop &a, double p) { return a.pos < p; });
                        it = stops.insert(it, clone);
                        m_selectedMarkerIndex = (int)(it - stops.begin());
                        m_dragMarkerIdentityPos = clone.pos;
                    }
                }
            } else {
                double newPos = std::clamp((double)(pos.x - mr.x) / mr.width, 0.0, 1.0);
                double oldPos = stops[m_selectedMarkerIndex].pos;
                stops[m_selectedMarkerIndex].pos = newPos;
                //  Reorder the stops if necessary
                if (oldPos < newPos) {
                    int i;
                    for (i = m_selectedMarkerIndex + 1; i < (int)stops.size(); i++) {
                        if (newPos <= stops[i].pos)
                            break;
                    }
                    if (i > m_selectedMarkerIndex + 1) {
                        GradientStop st = std::move(stops[m_selectedMarkerIndex]);
                        stops.erase(stops.begin() + m_selectedMarkerIndex);
                        stops.insert(stops.begin() + i - 1, std::move(st));
                        m_selectedMarkerIndex = i - 1;
                    }
                } else {
                    int i;
                    for (i = m_selectedMarkerIndex - 1; i >= 0; i--) {
                        if (newPos >= stops[i].pos)
                            break;
                    }
                    if (i < m_selectedMarkerIndex - 1) {
                        GradientStop st = std::move(stops[m_selectedMarkerIndex]);
                        stops.erase(stops.begin() + m_selectedMarkerIndex);
                        stops.insert(stops.begin() + i + 1, std::move(st));
                        m_selectedMarkerIndex = i + 1;
                    }                    
                }
            }

            m_isRemovingMarker = !endpoint && pos.y > mr.y + mr.height + 4;
            //  Endpoints cannot be removed; and endpoint clones are never removing stops.
            if (endpoint) m_isRemovingMarker = false;
            m_hitMarkerIndex = m_selectedMarkerIndex;
            if (m_selectedMarkerIndex >= 0)
                SetTargetColorToDialog();
            NotifyGradientChanged();
        }
        UpdateCursor(pos);
        return;
    }

    if (m_draggingDirection) {
        wxRect dr = DirectionRect();
        if (m_dragDirectionAnchor == 1) {
            double x = std::clamp((double)pos.x - (dr.x + dr.width * 0.5), -dr.width * 0.5, dr.width * 0.5);
            double y = std::clamp((double)pos.y - (dr.y + dr.height * 0.5), -dr.height * 0.5, dr.height * 0.5);
            if (std::abs(x) > 0.1 || std::abs(y) > 0.1)
                m_colorDescPtr->direction = std::atan2(y, x) / (2.0 * 3.14159265358979);
            NotifyGradientChanged();
        } else if (m_dragDirectionAnchor == 0) {
            m_colorDescPtr->centerX = std::clamp((double)(pos.x - dr.x) / dr.width, 0.0, 1.0);
            m_colorDescPtr->centerY = std::clamp((double)(pos.y - dr.y) / dr.height, 0.0, 1.0);
            NotifyGradientChanged();
        }
        UpdateCursor(pos);
        return;
    }

    int hit = HitTestMarker(pos);
    m_hitMarkerIndex = hit;
    if (mr.Contains(pos) || wxRect(mr).Inflate(8, 8).Contains(pos)) {
        m_movingMarkerPos = hit >= 0 ? -1.0 : std::clamp((double)(pos.x - mr.x) / mr.width, 0.0, 1.0);
    } else {
        m_movingMarkerPos = -1.0;
    }
    UpdateCursor(pos);
    Refresh();
}

void GradientPanel::OnMouseUp(wxMouseEvent &event)
{
    wxPoint pos = event.GetPosition();
    if (m_draggingMarker) {
        if (m_isRemovingMarker && m_selectedMarkerIndex >= 0) {
            auto &stops = m_colorDescPtr->gradientStops;
            if (stops[m_selectedMarkerIndex].pos != 0.0 && stops[m_selectedMarkerIndex].pos != 1.0)
                stops.erase(stops.begin() + m_selectedMarkerIndex);
            m_selectedMarkerIndex = stops.empty() ? -1 : std::min(m_selectedMarkerIndex, (int)stops.size() - 1);
            m_isRemovingMarker = false;
            m_hitMarkerIndex = -1;
            if (m_selectedMarkerIndex >= 0)
                SetTargetColorToDialog();
            NotifyGradientChanged();
        } else {
            m_hitMarkerIndex = m_selectedMarkerIndex;
            m_isRemovingMarker = false;
            if (m_selectedMarkerIndex >= 0)
                SetTargetColorToDialog();
            NotifyGradientChanged();
        }
    }

    if (m_draggingDirection)
        NotifyGradientChanged();

    m_draggingMarker = false;
    m_draggingDirection = false;
    m_dragDirectionAnchor = -1;
    if (HasCapture()) ReleaseMouse();
    m_movingMarkerPos = -1.0;
    UpdateCursor(pos);
    Refresh();
}

void GradientPanel::SetTargetColorFromDialog(uint32_t rgba)
{
    if (m_colorDescPtr->type == ColorDesc::Type::Single) {
        m_colorDescPtr->rgba = rgba;
    } else if (m_colorDescPtr->type != ColorDesc::Type::None) {
        if (m_selectedMarkerIndex >= 0 &&
            m_selectedMarkerIndex < m_colorDescPtr->gradientStops.size()) {
            m_colorDescPtr->gradientStops[m_selectedMarkerIndex].rgba = rgba;
        }
    }
    Refresh();
}

void GradientPanel::SetTargetColorToDialog() const
{
    MyColorDialog *dialog = dynamic_cast<MyColorDialog*>(GetParent());
    if (!dialog)
        return;
    if (m_colorDescPtr->type == ColorDesc::Type::Single) {
        dialog->SetColorFromGradientPanel(m_colorDescPtr->rgba);
    } else if (m_colorDescPtr->type != ColorDesc::Type::None) {
        if (m_selectedMarkerIndex >= 0 &&
            m_selectedMarkerIndex < m_colorDescPtr->gradientStops.size()) {
            dialog->SetColorFromGradientPanel(
                m_colorDescPtr->gradientStops[m_selectedMarkerIndex].rgba);
        }
    }
}

MyColorDialog::MyColorDialog(wxWindow* parent,
    const ColorDesc& initialColorDesc,
    ColorDescChangedCallback onColorChanged,
    bool singleColorOnly)
    : wxDialog(parent, wxID_ANY, _("Color"), wxDefaultPosition, wxDefaultSize,
        wxDEFAULT_DIALOG_STYLE | wxFRAME_FLOAT_ON_PARENT),
      m_currentColorDesc(initialColorDesc),
      m_callback(std::move(onColorChanged)),
      m_singleColorOnly(singleColorOnly) {
    if (singleColorOnly)
        m_currentColorDesc.type = ColorDesc::Type::Single;
    if (m_currentColorDesc.type == ColorDesc::Type::Single)
        m_currentColour.SetRGBA(m_currentColorDesc.rgba);
    else if (m_currentColorDesc.type == ColorDesc::Type::None)
        m_currentColour.SetRGBA(0xffffffff);
    else {
        if (m_currentColorDesc.gradientStops.size() > 0) {
            m_currentColour.SetRGBA(m_currentColorDesc.gradientStops[0].rgba);
        } else {
            m_currentColour.SetRGBA(0xffffffff);
        }
    }
    BuildUI();
    Fit();
    SetMinSize(GetSize());
    ToggleControls(m_currentColorDesc.type != ColorDesc::Type::None);
}

void MyColorDialog::BuildUI() {
    auto* mainSizer = new wxBoxSizer(wxVERTICAL);

    //  Select single or gradient (will be hidden when single color only)
    wxArrayString choices = {
        _("None"), _("Single"),
        _("Linear Gradient"), _("Radial Gradient")
    };
    m_typeChoice = new wxChoice(this, wxID_ANY, wxDefaultPosition,
        wxDefaultSize, choices);
    m_typeChoice->SetSelection((int)m_currentColorDesc.type);
    m_typeChoice->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) {
        int choice = m_typeChoice->GetSelection();
        if (choice >= 0 && choice <= 3) {
            ToggleControls(choice != 0);
            m_currentColorDesc.type = (ColorDesc::Type)choice;
            m_gradientPanel->Refresh();
            m_gradientPanel->SetTargetColorToDialog();
            NotifyColorChanged();
            Refresh();
        }
    });
    mainSizer->Add(m_typeChoice, 0, wxEXPAND | wxALL, FromDIP(10));

    //  Gradient panel (will be hidden when single color is edited)
    m_gradientPanel = new GradientPanel(this, &m_currentColorDesc);
    mainSizer->Add(m_gradientPanel, 0, wxEXPAND | wxLEFT | wxRIGHT, FromDIP(10));

    if (m_singleColorOnly) {
        //  Hide type select menu and gradient panel
        m_typeChoice->Show(false);
        m_gradientPanel->Show(false);
    }

    //  Shared Live Color Swatch Preview with Checkerboard
    m_previewPanel = new wxPanel(this, wxID_ANY, wxDefaultPosition, wxSize(-1, FromDIP(40)), wxBORDER_SIMPLE);
    m_previewPanel->SetBackgroundStyle(wxBG_STYLE_PAINT);
    m_previewPanel->Bind(wxEVT_PAINT, [this](wxPaintEvent&) {
        wxAutoBufferedPaintDC dc(m_previewPanel);
        const wxSize sz = m_previewPanel->GetClientSize();

        constexpr int cell = 8;
        wxColour col;
        if (m_currentColorDesc.type == ColorDesc::Type::None)
            col.SetRGBA(0x00ffffff);
        else col = m_currentColour;
        const double a = col.Alpha() / 255.0;
        dc.SetPen(*wxTRANSPARENT_PEN);

        for (int y = 0; y < sz.y; y += cell) {
            for (int x = 0; x < sz.x; x += cell) {
                bool light = ((x / cell) + (y / cell)) % 2 == 0;
                unsigned char bg = light ? 230 : 180;
                auto blend = [a, bg](unsigned char fg) -> unsigned char {
                    return static_cast<unsigned char>(fg * a + bg * (1.0 - a));
                };
                wxColour blended(blend(col.Red()),
                                 blend(col.Green()),
                                 blend(col.Blue()));
                dc.SetBrush(wxBrush(blended));
                dc.DrawRectangle(x, y, cell, cell);
            }
        }
    });
    mainSizer->Add(m_previewPanel, 0, wxEXPAND | wxALL, FromDIP(10));

    //  Notebook with RGB and Windows-style 2D Picker Tabs
    m_notebook = new wxNotebook(this, wxID_ANY);
    m_notebook->AddPage(CreateRgbTab(m_notebook), _("RGB"), true);
    m_notebook->AddPage(Create2DPickerTab(m_notebook), _("2D Picker"), false);
    mainSizer->Add(m_notebook, 1, wxEXPAND | wxLEFT | wxRIGHT, FromDIP(10));

    //  Shared Alpha Slider
    auto* alphaSizer = new wxBoxSizer(wxHORIZONTAL);
    m_alphaLabel = new wxStaticText(this, wxID_ANY, _("Alpha:"));
    alphaSizer->Add(m_alphaLabel, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, FromDIP(8));

    m_alphaSlider = new wxSlider(this, wxID_ANY, 255, 0, 255, wxDefaultPosition, wxSize(FromDIP(160), -1));
    alphaSizer->Add(m_alphaSlider, 1, wxEXPAND | wxRIGHT, FromDIP(8));

    m_alphaSpin = new wxSpinCtrl(this, wxID_ANY, "255", wxDefaultPosition, wxSize(FromDIP(65), -1),
                                 wxSP_ARROW_KEYS, 0, 255, 255);
    alphaSizer->Add(m_alphaSpin, 0, wxALIGN_CENTER_VERTICAL);

    m_alphaSlider->Bind(wxEVT_SLIDER, [this](wxCommandEvent&) {
        if (!m_isUpdating) UpdateAlpha(static_cast<unsigned char>(m_alphaSlider->GetValue()), true);
    });
    m_alphaSpin->Bind(wxEVT_SPINCTRL, [this](wxSpinEvent&) {
        if (!m_isUpdating) UpdateAlpha(static_cast<unsigned char>(m_alphaSpin->GetValue()), true);
    });

    mainSizer->Add(alphaSizer, 0, wxEXPAND | wxALL, FromDIP(10));

    //  OK/Cancel Button, using the standard sizer
    wxStdDialogButtonSizer* buttonSizer = new wxStdDialogButtonSizer();
    wxButton* okButton = new wxButton(this, wxID_OK);
    okButton->SetDefault(); // Makes pressing Enter trigger the OK button
    buttonSizer->AddButton(okButton);
    wxButton* cancelButton = new wxButton(this, wxID_CANCEL);
    buttonSizer->AddButton(cancelButton);
    buttonSizer->Realize();
    mainSizer->Add(buttonSizer, 0, wxEXPAND | wxALL, FromDIP(10));

    okButton->Bind(wxEVT_BUTTON, [this](wxCommandEvent &event) {
        EndDialog(wxID_OK);
    });
    cancelButton->Bind(wxEVT_BUTTON, [this](wxCommandEvent &event) {
        EndDialog(wxID_CANCEL);
    });
    Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent& event) {
        if (event.CanVeto()) {
            event.Veto();
            EndDialog(wxID_CANCEL);  //  EndModal or Hide, depending on modal or not
        } else {
            Destroy();
        }
    });

    SetSizer(mainSizer);
}

wxPanel* MyColorDialog::CreateRgbTab(wxWindow* parent) {
    auto* tabPanel = new wxPanel(parent, wxID_ANY);
    auto* tabSizer = new wxBoxSizer(wxVERTICAL);

    auto* gridSizer = new wxFlexGridSizer(3, 3, 8, 8);
    gridSizer->AddGrowableCol(1, 1);

    const std::array<wxString, 3> labels = { _("R:"), _("G:"), _("B:") };
    for (size_t i = 0; i < 3; ++i) {
        gridSizer->Add(new wxStaticText(tabPanel, wxID_ANY, labels[i]), 0, wxALIGN_CENTER_VERTICAL);

        m_rgbSliders[i] = new wxSlider(tabPanel, wxID_ANY, 0, 0, 255, wxDefaultPosition, wxSize(FromDIP(160), -1));
        gridSizer->Add(m_rgbSliders[i], 1, wxEXPAND);

        m_rgbSpins[i] = new wxSpinCtrl(tabPanel, wxID_ANY, "0", wxDefaultPosition, wxSize(FromDIP(65), -1),
                                       wxSP_ARROW_KEYS, 0, 255, 0);
        gridSizer->Add(m_rgbSpins[i], 0, wxALIGN_CENTER_VERTICAL);

        auto onRgbChange = [this, i](int val) {
            if (m_isUpdating) return;
            std::array<unsigned char, 3> rgb = {
                m_currentColour.Red(),
                m_currentColour.Green(),
                m_currentColour.Blue()
            };
            rgb[i] = static_cast<unsigned char>(val);
            UpdateFromRgb(rgb[0], rgb[1], rgb[2], true);
        };

        m_rgbSliders[i]->Bind(wxEVT_SLIDER, [this, i, onRgbChange](wxCommandEvent&) {
            onRgbChange(m_rgbSliders[i]->GetValue());
        });
        m_rgbSpins[i]->Bind(wxEVT_SPINCTRL, [this, i, onRgbChange](wxSpinEvent&) {
            onRgbChange(m_rgbSpins[i]->GetValue());
        });
    }
    tabSizer->Add(gridSizer, 0, wxEXPAND | wxALL, 10);

    auto* hexSizer = new wxBoxSizer(wxHORIZONTAL);
    hexSizer->Add(new wxStaticText(tabPanel, wxID_ANY, _("Hex:")), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, FromDIP(8));
    m_hexInput = new wxTextCtrl(tabPanel, wxID_ANY, "#0000FFFF", wxDefaultPosition, wxSize(FromDIP(105), -1));
    hexSizer->Add(m_hexInput, 0, wxALIGN_CENTER_VERTICAL);

    m_hexInput->Bind(wxEVT_TEXT, [this](wxCommandEvent&) {
        if (m_isUpdating) return;
        wxColour parsed;
        if (parsed.Set(m_hexInput->GetValue())) {
            UpdateFromColour(parsed, true);
        }
    });

    tabSizer->Add(hexSizer, 0, wxLEFT | wxRIGHT | wxBOTTOM, FromDIP(10));
    tabPanel->SetSizer(tabSizer);
    return tabPanel;
}

wxPanel* MyColorDialog::Create2DPickerTab(wxWindow* parent) {
    auto* tabPanel = new wxPanel(parent, wxID_ANY);
    auto* tabSizer = new wxBoxSizer(wxHORIZONTAL);

    // 1. 2D Hue (horizontal) x Saturation (vertical) Square
    m_hsSquare = new wxPanel(tabPanel, wxID_ANY, wxDefaultPosition, FromDIP(wxSize(200, 160)), wxBORDER_SIMPLE);
    m_hsSquare->SetBackgroundStyle(wxBG_STYLE_PAINT);

    m_hsSquare->Bind(wxEVT_PAINT, [this](wxPaintEvent&) {
        wxAutoBufferedPaintDC dc(m_hsSquare);
        const wxSize sz = m_hsSquare->GetClientSize();
        if (sz.x <= 0 || sz.y <= 0) return;

        RebuildHSBitmap(sz.x, sz.y);
        dc.DrawBitmap(m_hsBitmap, 0, 0, false);

        // Draw selection crosshair/reticle
        const int cx = static_cast<int>(std::round(m_hue * (sz.x - 1)));
        const int cy = static_cast<int>(std::round((1.0 - m_saturation) * (sz.y - 1)));
        dc.SetBrush(*wxTRANSPARENT_BRUSH);
        dc.SetPen(wxPen(*wxBLACK, 2));
        dc.DrawCircle(cx, cy, 6);
        dc.SetPen(wxPen(*wxWHITE, 1));
        dc.DrawCircle(cx, cy, 5);
    });

    m_hsSquare->Bind(wxEVT_LEFT_DOWN, [this](wxMouseEvent& e) {
        m_draggingHS = true;
        m_hsSquare->CaptureMouse();
        HandleHSMouse(e.GetPosition());
    });
    m_hsSquare->Bind(wxEVT_MOTION, [this](wxMouseEvent& e) {
        if (m_draggingHS) HandleHSMouse(e.GetPosition());
    });
    m_hsSquare->Bind(wxEVT_LEFT_UP, [this](wxMouseEvent&) {
        if (m_draggingHS) {
            m_draggingHS = false;
            if (m_hsSquare->HasCapture()) m_hsSquare->ReleaseMouse();
        }
    });
    m_hsSquare->Bind(wxEVT_MOUSE_CAPTURE_LOST, [this](wxMouseCaptureLostEvent&) {
        m_draggingHS = false;
    });

    tabSizer->Add(m_hsSquare, 1, wxEXPAND | wxALL, FromDIP(10));

    // 2. Vertical Lightness / Brightness Bar (White at top -> Hue in middle -> Black at bottom)
    m_lightnessBar = new wxPanel(tabPanel, wxID_ANY, wxDefaultPosition, FromDIP(wxSize(24, 160)), wxBORDER_SIMPLE);
    m_lightnessBar->SetBackgroundStyle(wxBG_STYLE_PAINT);

    m_lightnessBar->Bind(wxEVT_PAINT, [this](wxPaintEvent&) {
        wxAutoBufferedPaintDC dc(m_lightnessBar);
        const wxSize sz = m_lightnessBar->GetClientSize();
        if (sz.x <= 0 || sz.y <= 0) return;

        RebuildLightnessBitmap(sz.x, sz.y);
        dc.DrawBitmap(m_lightnessBitmap, 0, 0, false);

        // Draw horizontal Lightness indicator line
        const int ly = static_cast<int>(std::round((1.0 - m_lightness) * (sz.y - 1)));
        dc.SetPen(wxPen(*wxBLACK, 2));
        dc.DrawLine(0, ly, sz.x, ly);
        dc.SetPen(wxPen(*wxWHITE, 1));
        dc.DrawLine(0, ly, sz.x, ly);
    });

    m_lightnessBar->Bind(wxEVT_LEFT_DOWN, [this](wxMouseEvent& e) {
        m_draggingLightness = true;
        m_lightnessBar->CaptureMouse();
        HandleLightnessMouse(e.GetPosition());
    });
    m_lightnessBar->Bind(wxEVT_MOTION, [this](wxMouseEvent& e) {
        if (m_draggingLightness) HandleLightnessMouse(e.GetPosition());
    });
    m_lightnessBar->Bind(wxEVT_LEFT_UP, [this](wxMouseEvent&) {
        if (m_draggingLightness) {
            m_draggingLightness = false;
            if (m_lightnessBar->HasCapture()) m_lightnessBar->ReleaseMouse();
        }
    });
    m_lightnessBar->Bind(wxEVT_MOUSE_CAPTURE_LOST, [this](wxMouseCaptureLostEvent&) {
        m_draggingLightness = false;
    });

    tabSizer->Add(m_lightnessBar, 0, wxEXPAND | wxTOP | wxRIGHT | wxBOTTOM, FromDIP(10));
    tabPanel->SetSizer(tabSizer);
    return tabPanel;
}

void MyColorDialog::NotifyColorChanged()
{
    if (m_callback)
        m_callback(m_currentColorDesc);
}

void MyColorDialog::SetColorDesc(const ColorDesc colorDesc)
{
    m_isUpdating = true;
    m_currentColorDesc = colorDesc;
    if (colorDesc.type == ColorDesc::Type::None) {
        ToggleControls(false);
        return;
    }
    ToggleControls(true);
    if (colorDesc.type == ColorDesc::Type::Single) {
        m_currentColour.SetRGBA(colorDesc.rgba);
    } else if (!colorDesc.gradientStops.empty()) {
        m_currentColour.SetRGBA(colorDesc.gradientStops[0].rgba);
    }
    RgbToHsl(m_currentColour.Red(), m_currentColour.Green(), m_currentColour.Blue(),
        m_hue, m_saturation, m_lightness);
    if (m_typeChoice)
        m_typeChoice->SetSelection((int)m_currentColorDesc.type);
    SyncControls();
    m_isUpdating = false;
    if (m_gradientPanel) {
        m_gradientPanel->m_selectedMarkerIndex = m_currentColorDesc.gradientStops.empty() ? -1 : 0;
        m_gradientPanel->Refresh();
    }
}

void MyColorDialog::SetColorFromGradientPanel(uint32_t rgba)
{
    m_isUpdating = true;
    m_currentColour.SetRGBA(rgba);
    RgbToHsl(m_currentColour.Red(), m_currentColour.Green(), m_currentColour.Blue(),
        m_hue, m_saturation, m_lightness);
    SyncControls();
    m_isUpdating = false;
    //  Don't call ColorUpdated()
}

void MyColorDialog::ColorUpdated(bool notify)
{
    m_gradientPanel->SetTargetColorFromDialog(m_currentColour.GetRGBA());
    if (notify && m_callback) {
        m_callback(m_currentColorDesc);
    }
}

void MyColorDialog::UpdateFromColour(const wxColour& colour, bool notify) {
    if (!colour.IsOk() || m_isUpdating) return;

    m_isUpdating = true;
    m_currentColour = colour;
    RgbToHsl(colour.Red(), colour.Green(), colour.Blue(), m_hue, m_saturation, m_lightness);
    SyncControls();
    m_isUpdating = false;
    ColorUpdated(notify);
}

void MyColorDialog::UpdateFromRgb(unsigned char r, unsigned char g, unsigned char b, bool notify) {
    if (m_isUpdating) return;
    m_isUpdating = true;

    m_currentColour.Set(r, g, b, m_currentColour.Alpha());
    RgbToHsl(r, g, b, m_hue, m_saturation, m_lightness);
    SyncControls();

    m_isUpdating = false;
    ColorUpdated(notify);
}

void MyColorDialog::UpdateFromHsl(double h, double s, double l, bool notify) {
    if (m_isUpdating) return;
    m_isUpdating = true;

    m_hue = std::clamp(h, 0.0, 1.0);
    m_saturation = std::clamp(s, 0.0, 1.0);
    m_lightness = std::clamp(l, 0.0, 1.0);

    unsigned char r = 0, g = 0, b = 0;
    HslToRgb(m_hue, m_saturation, m_lightness, r, g, b);
    m_currentColour.Set(r, g, b, m_currentColour.Alpha());
    SyncControls();

    m_isUpdating = false;
    ColorUpdated(notify);
}

void MyColorDialog::UpdateAlpha(unsigned char alpha, bool notify) {
    if (m_isUpdating) return;
    m_isUpdating = true;

    m_currentColour.Set(m_currentColour.Red(), m_currentColour.Green(), m_currentColour.Blue(), alpha);
    SyncControls();

    m_isUpdating = false;
    ColorUpdated(notify);
}

void MyColorDialog::SyncControls() {
    const std::array<int, 3> rgb = {
        m_currentColour.Red(),
        m_currentColour.Green(),
        m_currentColour.Blue()
    };

    for (size_t i = 0; i < 3; ++i) {
        m_rgbSliders[i]->SetValue(rgb[i]);
        m_rgbSpins[i]->SetValue(rgb[i]);
    }

    const int alpha = m_currentColour.Alpha();
    m_alphaSlider->SetValue(alpha);
    m_alphaSpin->SetValue(alpha);

    m_hexInput->ChangeValue(wxString::Format("#%02X%02X%02X%02X", rgb[0], rgb[1], rgb[2], alpha));

    m_previewPanel->Refresh();
    if (m_hsSquare) m_hsSquare->Refresh();
    if (m_lightnessBar) m_lightnessBar->Refresh();
}

void MyColorDialog::ToggleControls(bool enable)
{
    if (m_notebook) m_notebook->Enable(enable);
    if (m_alphaLabel) m_alphaLabel->Enable(enable);
    if (m_alphaSlider) m_alphaSlider->Enable(enable);
    if (m_alphaSpin) m_alphaSpin->Enable(enable);
}

void MyColorDialog::RebuildHSBitmap(int width, int height) {
    if (m_hsBitmap.IsOk() && m_hsBitmap.GetWidth() == width && m_hsBitmap.GetHeight() == height) {
        return;
    }

    wxImage img(width, height, false);
    unsigned char* data = img.GetData();

    for (int y = 0; y < height; ++y) {
        double s = (height > 1) ? 1.0 - (static_cast<double>(y) / (height - 1)) : 1.0;

        for (int x = 0; x < width; ++x) {
            double h = (width > 1) ? static_cast<double>(x) / (width - 1) : 0.0;

            unsigned char r = 0, g = 0, b = 0;
            HslToRgb(h, s, 0.5, r, g, b);

            const size_t idx = static_cast<size_t>((y * width + x) * 3);
            data[idx] = r;
            data[idx + 1] = g;
            data[idx + 2] = b;
        }
    }
    m_hsBitmap = wxBitmap(img);
}

void MyColorDialog::RebuildLightnessBitmap(int width, int height) {
    if (m_lightnessBitmap.IsOk() &&
        m_lightnessBitmap.GetWidth() == width &&
        m_lightnessBitmap.GetHeight() == height &&
        std::abs(m_cachedHue - m_hue) < 1e-5 &&
        std::abs(m_cachedSat - m_saturation) < 1e-5) {
        return;
    }

    m_cachedHue = m_hue;
    m_cachedSat = m_saturation;

    wxImage img(width, height, false);
    unsigned char* data = img.GetData();

    for (int y = 0; y < height; ++y) {
        double l = (height > 1) ? 1.0 - (static_cast<double>(y) / (height - 1)) : 0.5;
        unsigned char r = 0, g = 0, b = 0;
        HslToRgb(m_hue, m_saturation, l, r, g, b);

        for (int x = 0; x < width; ++x) {
            const size_t idx = static_cast<size_t>((y * width + x) * 3);
            data[idx] = r;
            data[idx + 1] = g;
            data[idx + 2] = b;
        }
    }
    m_lightnessBitmap = wxBitmap(img);
}

void MyColorDialog::HandleHSMouse(const wxPoint& pos) {
    const wxSize sz = m_hsSquare->GetClientSize();
    if (sz.x <= 1 || sz.y <= 1) return;

    double h = std::clamp(static_cast<double>(pos.x) / (sz.x - 1), 0.0, 1.0);
    double s = std::clamp(1.0 - (static_cast<double>(pos.y) / (sz.y - 1)), 0.0, 1.0);
    UpdateFromHsl(h, s, m_lightness, true);
    if (0) {
        auto c = m_currentColour.GetRGBA();
        printf("HandleHSMouse: m_currentColour=%08X\n", c);
    }
}

void MyColorDialog::HandleLightnessMouse(const wxPoint& pos) {
    const wxSize sz = m_lightnessBar->GetClientSize();
    if (sz.y <= 1) return;

    double l = std::clamp(1.0 - (static_cast<double>(pos.y) / (sz.y - 1)), 0.0, 1.0);
    UpdateFromHsl(m_hue, m_saturation, l, true);
}

void MyColorDialog::RgbToHsl(unsigned char r, unsigned char g, unsigned char b,
                                    double& h, double& s, double& l) {
    const double rd = r / 255.0;
    const double gd = g / 255.0;
    const double bd = b / 255.0;

    const double maxC = std::max({ rd, gd, bd });
    const double minC = std::min({ rd, gd, bd });
    const double delta = maxC - minC;

    l = (maxC + minC) * 0.5;

    if (delta <= 1e-6) {
        s = 0.0;
        return;
    }

    s = (l > 0.5) ? (delta / (2.0 - maxC - minC)) : (delta / (maxC + minC));

    if (maxC == rd) {
        h = (gd - bd) / delta + (gd < bd ? 6.0 : 0.0);
    } else if (maxC == gd) {
        h = (bd - rd) / delta + 2.0;
    } else {
        h = (rd - gd) / delta + 4.0;
    }
    h /= 6.0;
}

void MyColorDialog::HslToRgb(double h, double s, double l,
                                    unsigned char& r, unsigned char& g, unsigned char& b) {
    if (s <= 0.0) {
        const auto val = static_cast<unsigned char>(std::round(l * 255.0));
        r = g = b = val;
        return;
    }

    auto hueToChannel = [](double p, double q, double t) -> double {
        if (t < 0.0) t += 1.0;
        if (t > 1.0) t -= 1.0;
        if (t < 1.0 / 6.0) return p + (q - p) * 6.0 * t;
        if (t < 1.0 / 2.0) return q;
        if (t < 2.0 / 3.0) return p + (q - p) * (2.0 / 3.0 - t) * 6.0;
        return p;
    };

    const double q = (l < 0.5) ? (l * (1.0 + s)) : (l + s - l * s);
    const double p = 2.0 * l - q;

    const double rd = hueToChannel(p, q, h + 1.0 / 3.0);
    const double gd = hueToChannel(p, q, h);
    const double bd = hueToChannel(p, q, h - 1.0 / 3.0);

    r = static_cast<unsigned char>(std::round(rd * 255.0));
    g = static_cast<unsigned char>(std::round(gd * 255.0));
    b = static_cast<unsigned char>(std::round(bd * 255.0));
}
