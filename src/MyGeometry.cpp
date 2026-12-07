#include "MyGeometry.h"
#include <algorithm>
#include <cmath>
#include <regex>
#include <cstdio>
#include <charconv>

namespace {
std::vector<double> DoublesFromString(std::string_view str, std::size_t expected_count) {
    if (expected_count == 0 || str.size() < 3 || str.front() != '(' || str.back() != ')') {
        return {};
    }

    std::string_view inner = str.substr(1, str.size() - 2);

    auto trim = [](std::string_view sv) -> std::string_view {
        constexpr std::string_view ws = " \t\n\r\f\v";
        size_t start = sv.find_first_not_of(ws);
        if (start == std::string_view::npos) {
            return {};
        }
        size_t end = sv.find_last_not_of(ws);
        return sv.substr(start, end - start + 1);
    };

    std::vector<double> result;
    result.reserve(expected_count);

    for (std::size_t i = 0; i < expected_count; ++i) {
        size_t comma_pos = inner.find(',');
        bool is_last = (i == expected_count - 1);

        // Fail early if there are too few commas or too many commas
        if (is_last != (comma_pos == std::string_view::npos)) {
            return {};
        }

        std::string_view token = trim(inner.substr(0, comma_pos));

        double val = 0.0;
#if defined(__APPLE__)
        char buf[64];
        size_t sz = std::min(token.size(), sizeof(buf) - 1);
        std::memcpy(buf, token.data(), sz);
        buf[sz] = '\0';
        char* end = nullptr;
        errno = 0; // Must reset before calling strtod
        val = std::strtod(buf, &end);
        if (errno == ERANGE || end != buf + sz) {
            return {};
        }
#else
        auto [ptr, ec] = std::from_chars(token.data(), token.data() + token.size(), val);
        if (ec != std::errc{} || ptr != token.data() + token.size()) {
            return {};
        }
#endif        

        result.push_back(val);

        if (!is_last) {
            inner.remove_prefix(comma_pos + 1);
        }
    }

    return result;
}
}

// ============================================================================
// MyPoint2D クラスの実装
// ============================================================================

MyPoint2D MyPoint2D::Invalid{ DBL_MAX, DBL_MAX };

bool MyPoint2D::IsContainedInPolygon(const std::vector<MyPoint2D>& points, wxPolygonFillMode rule) const {
    if (points.empty()) {
        return false;
    }

    const double x0 = this->m_x;
    const double y0 = this->m_y;
    int wn = 0;
    MyPoint2D pp = points.back();

    for (const auto& p : points) {
        //  The given point can be separated into multiple polygons by Invalid points
        if (!p.IsValid()) {
            //  If the point is contained so far, then return true
            if ((rule == wxODDEVEN_RULE && (wn % 2) == 0) || wn != 0)
                return true;
            wn = 0;
        }

        const double y1 = p.m_y - y0;
        const double y2 = pp.m_y - y0;

        const bool condition1 = (y1 > 0) != (y2 > 0);
        const bool condition2 = (y1 > y2) == ((y2 * (p.m_x - x0)) > (y1 * (pp.m_x - x0)));

        if (condition1 && condition2) {
            wn += (y1 > y2) ? 1 : -1;
        }
        pp = p;
    }

    if ((rule == wxODDEVEN_RULE && (wn % 2) == 0) || wn != 0)
        return true;
    else return false;
}

double MyPoint2D::DistanceFromPointToLineSegment(const MyPoint2D& p1, const MyPoint2D& p2, double *t) const
{
    const double p1x = this->m_x - p1.m_x;
    const double p1y = this->m_y - p1.m_y;
    
    double v1x = p2.m_x - p1.m_x;
    double v1y = p2.m_y - p1.m_y;
    
    const double d = std::sqrt(v1x * v1x + v1y * v1y);
    if (d > 1e-9) {
        v1x /= d;
        v1y /= d;
    } else return DBL_MAX;

    const double x = p1x * v1x + p1y * v1y;
    const double y = -p1x * v1y + p1y * v1x;

    if (x < 0.0) {
        if (t) *t = 0.0;
        return std::sqrt(p1x * p1x + p1y * p1y);
    } 
    else if (x <= d) {
        if (t) *t = x / d;
        return std::abs(y);
    } 
    else {
        if (t) *t = 1.0;
        const double p2x = p2.m_x - this->m_x;
        const double p2y = p2.m_y - this->m_y;
        return std::sqrt(p2x * p2x + p2y * p2y);
    }
}

std::string MyPoint2D::ToString() const {
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "(%g,%g)", this->m_x, this->m_y);
    return std::string(buffer);
}

wxGraphicsPath MyPoint2D::PathFromPolygon(wxGraphicsContext* gc, const std::vector<MyPoint2D>& points) {
    if (!gc || points.empty()) {
        return wxGraphicsPath();
    }

    wxGraphicsPath path = gc->CreatePath();
    path.MoveToPoint(points[0]);

    for (size_t i = 1; i < points.size(); ++i) {
        path.AddLineToPoint(points[i]);
    }

    path.CloseSubpath();
    return path;
}

//  Example of using this method:
//  if (auto res = MyPoint2D::CalcCrossingPoint(p1, p2, q1, q2); res.has_value()) {
//      // 構造化束縛で s と t に分解
//      auto [s, t] = *res;
//      if (s >= 0.0 && s <= 1.0 && t >= 0.0 && t <= 1.0) {
//          wxLogMessage("線分同士が交差しています。 s=%f, t=%f", s, t);
//      } else {
//          wxLogMessage("直線としては交わりますが、線分上ではありません。");
//      }
//  } else {
//      wxLogMessage("2つの直線は平行、または重なっています。");
//  }
std::optional<std::pair<double, double>> MyPoint2D::CalcCrossingPoint(
    const MyPoint2D& p1, const MyPoint2D& p2, 
    const MyPoint2D& q1, const MyPoint2D& q2) 
{
    const double dpx = p2.m_x - p1.m_x;
    const double dpy = p2.m_y - p1.m_y;
    const double dqx = q2.m_x - q1.m_x;
    const double dqy = q2.m_y - q1.m_y;
    const double qpx = q1.m_x - p1.m_x;
    const double qpy = q1.m_y - p1.m_y;
    
    const double d = dqx * dpy - dpx * dqy;
    const double max_val = std::max({std::abs(dpx), std::abs(dpy), std::abs(dqx), std::abs(dqy)});
    
    if (std::abs(d) > 1e-6 * max_val) {
        double s = (-dqy * qpx + dqx * qpy) / d;
        double t = (-dpy * qpx + dpx * qpy) / d;
        return std::make_pair(s, t);
    } else {
        return std::nullopt;
    }
}

//  Call of this method like MyPoint2D.ClipLine(p1, p2, segments, (b.bounds for b in blist)) can be
//  written in C++ as below:
// std::vector<std::vector<MyPoint2D>&> bounds_list;
// bounds_list.reserve(blist.size());
// for (const auto& b : blist) {
//   bounds_list.push_back(&b.bounds); // 各オブジェクトからポリゴン点配列を取り出して詰める
//}
// auto visible_segments = MyPoint2D::ClipLine(p1, p2, current_segments, bounds_list);
std::vector<MyPoint2D::Segment> MyPoint2D::ClipLine(
    const MyPoint2D& p1, const MyPoint2D& p2, 
    const std::vector<Segment>& segments, 
    const std::vector<std::vector<MyPoint2D>*>& bounds_list) 
{
    std::vector<Segment> s = segments.empty() ? std::vector<Segment>{{0.0, 1.0}} : segments;

    wxPoint2DDouble v1(p2.m_x - p1.m_x, p2.m_y - p1.m_y);
    double w = v1.GetVectorLength();
    if (w < 0.01) {
        return s;
    }

    v1 = v1 / (w * w);
    wxPoint2DDouble v2(-v1.m_y, v1.m_x);

    for (const auto& bounds : bounds_list) {
        auto it1 = bounds->begin();
        //  If there is a invalid point in bounds, then it is a separator
        while (it1 != bounds->end()) {
            auto it2 = std::find(it1, bounds->end(), MyPoint2D::Invalid);
            //  Scan from it1 to it2 (not included)
            wxPoint2DDouble q1((it2 - 1)->m_x - p1.m_x, (it2 - 1)->m_y - p1.m_y);
            wxPoint2DDouble t1(v1.GetDotProduct(q1), v2.GetDotProduct(q1));
            std::vector<double> ss;
            while (it1 < it2) {
                auto &p_node = *it1;
                wxPoint2DDouble q2(p_node.m_x - p1.m_x, p_node.m_y - p1.m_y);
                wxPoint2DDouble t2(v1.GetDotProduct(q2), v2.GetDotProduct(q2));
                if (std::abs(t2.m_y - t1.m_y) < 0.01) {
                    if (std::abs(t1.m_y) < 0.01) {
                        ss.push_back(t1.m_x);
                        ss.push_back(t2.m_x);
                    }
                } else {
                    double wt = -t1.m_y / (t2.m_y - t1.m_y);
                    if (wt >= 0.0 && wt <= 1.0) {
                        double wu = t1.m_x + (t2.m_x - t1.m_x) * wt;
                        ss.push_back(wu);
                    }
                }
                t1 = t2;
                q1 = q2;
                it1++;
            }
            if (!ss.empty()) {
                auto [min_it, max_it] = std::minmax_element(ss.begin(), ss.end());
                double s1 = *min_it;
                double s2 = *max_it;
                for (int i = static_cast<int>(s.size()) - 1; i >= 0; --i) {
                    double si0 = s[i].first;
                    double si1 = s[i].second;
                    if (s1 <= si0) {
                        if (s2 >= si1) {
                            s.erase(s.begin() + i);
                        } else if (s2 > si0) {
                            s[i].first = s2;
                        }
                    } else if (s1 < si1) {
                        if (s2 >= si1) {
                            s[i].second = s1;
                        } else {
                            Segment left_part = {si0, s1};
                            s.insert(s.begin() + i, left_part);
                            s[i + 1].first = s2;
                        }
                        break;
                    }
                }
            }
            if (it2 != bounds->end())
                it1 = it2 + 1;
            else break;
        }
    }
    return s;
}

// Usage example:
// if (auto point_opt = MyPoint2D::FromString(input); point_opt.has_value()) {
//    MyPoint2D p = *point_opt; // 値を取り出す
// }
std::optional<MyPoint2D> MyPoint2D::FromString(const std::string& str) {
    std::vector<double> vec = DoublesFromString(str, 2);
    if (vec.size() == 2) {
        return MyPoint2D(vec[0], vec[1]);
    }
    return std::nullopt;
}
#if 0
std::optional<MyPoint2D> MyPoint2D::FromString(const std::string& str) {
    std::regex pattern(R"(\(([^,]*),([^,]*)\))");
    std::smatch matches;

    if (std::regex_match(str, matches, pattern)) {
        try {
            double x = std::stod(matches[1].str());
            double y = std::stod(matches[2].str());
            return MyPoint2D(x, y);
        } 
        catch (const std::exception&) {
            return std::nullopt;
        }
    }
    return std::nullopt;
}
#endif

// ============================================================================
// MyRect2D クラスの実装
// ============================================================================

std::string MyRect2D::ToString() const {
    char buffer[128];
    std::snprintf(buffer, sizeof(buffer), "(%g,%g,%g,%g)", 
                 this->m_x, this->m_y, this->m_width, this->m_height);
    return std::string(buffer);
}

std::optional<MyRect2D> MyRect2D::FromString(const std::string& str) {
    std::vector<double> vec = DoublesFromString(str, 4);
    if (vec.size() == 4) {
        return MyRect2D(vec[0], vec[1], vec[2], vec[3]);
    }
    return std::nullopt;
#if 0
    std::regex pattern(R"(\(([^,]*),([^,]*),([^,]*),([^,]*)\))");
    std::smatch matches;

    if (std::regex_match(str, matches, pattern)) {
        try {
            double x = std::stod(matches[1].str());
            double y = std::stod(matches[2].str());
            double w = std::stod(matches[3].str());
            double h = std::stod(matches[4].str());
            return MyRect2D(x, y, w, h);
        }
        catch (const std::exception&) {
            return std::nullopt;
        }
    }
    return std::nullopt;
#endif
}

MyRect2D MyRect2D::RectEnclosingPoints(const std::vector<MyPoint2D>& points) {
    if (points.empty()) {
        return MyRect2D{0, 0, 0, 0};
    }

    auto [min_x_it, max_x_it] = std::minmax_element(
        points.begin(), points.end(),
        [](const MyPoint2D& a, const MyPoint2D& b) { return a.m_x < b.m_x; }
    );

    auto [min_y_it, max_y_it] = std::minmax_element(
        points.begin(), points.end(),
        [](const MyPoint2D& a, const MyPoint2D& b) { return a.m_y < b.m_y; }
    );

    double x1 = min_x_it->m_x;
    double y1 = min_y_it->m_y;
    double x2 = max_x_it->m_x;
    double y2 = max_y_it->m_y;

    return MyRect2D(x1, y1, x2 - x1, y2 - y1);
}

MyRect2D MyRect2D::RectEnclosingRects(const std::vector<MyRect2D>& rects)
{
    // Return a zero or default rectangle if the input vector is empty
    if (rects.empty()) {
        return MyRect2D{0.0, 0.0, 0.0, 0.0};
    }

    // Initialize boundaries with extreme values
    double min_x = std::numeric_limits<double>::infinity();
    double min_y = std::numeric_limits<double>::infinity();
    double max_r = -std::numeric_limits<double>::infinity();
    double max_b = -std::numeric_limits<double>::infinity();

    // Single pass to find the global boundaries
    for (const auto& rect : rects) {
        min_x = std::min(min_x, rect.m_x);
        min_y = std::min(min_y, rect.m_y);
        max_r = std::max(max_r, rect.m_x + rect.m_width);
        max_b = std::max(max_b, rect.m_y + rect.m_height);
    }

    // Convert back to (x, y, w, h) representation
    return MyRect2D{ min_x, min_y, max_r - min_x, max_b - min_y };
}

