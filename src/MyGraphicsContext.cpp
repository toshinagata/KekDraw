#include "MyGraphicsContext.h"

#include <algorithm>
#include <cmath>
#include <vector>
#include <wx/fontutil.h>

// Platform-specific headers, for tight-bounding rectangle for text
#if defined(__WXMSW__)
    #include <wx/msw/private.h>
    #include <gdiplus.h>
    // Note: If using the newer Direct2D renderer in wxWidgets, you would need ID2D1FontFace / ID2D1PathGeometry.
    // This example focuses on the default GDI+ renderer fallback used heavily by wxGraphicsContext.
#elif defined(__WXOSX__)
    #include <wx/osx/font.h>
    #include <CoreGraphics/CoreGraphics.h>
    #include <CoreText/CoreText.h>
#elif defined(__WXGTK__)
    #include <cairo.h>
    // GTK uses Cairo natively
#endif

void MyGraphicsPath::MoveToPoint(const wxPoint2DDouble &p)
{
    if (auto pp = std::get_if<wxGraphicsPath>(&content)) {
        pp->MoveToPoint(p);
    } else if (auto cp = std::get_if<MyPathCommandList>(&content)) {
        cp->push_back({ MyPathCommand::Type::MoveTo, p });
    }
}

void MyGraphicsPath::AddLineToPoint(const wxPoint2DDouble &p)
{
    if (auto pp = std::get_if<wxGraphicsPath>(&content)) {
        pp->AddLineToPoint(p);
    } else if (auto cp = std::get_if<MyPathCommandList>(&content)) {
        cp->push_back({ MyPathCommand::Type::LineTo, p });
    }
}

void MyGraphicsPath::AddCurveToPoint(const wxPoint2DDouble &c1,
    const wxPoint2DDouble &c2, const wxPoint2DDouble &p)
{
    if (auto pp = std::get_if<wxGraphicsPath>(&content)) {
        pp->AddCurveToPoint(c1, c2, p);
    } else if (auto cp = std::get_if<MyPathCommandList>(&content)) {
        cp->push_back({ MyPathCommand::Type::CurveTo, p, c1, c2 });
    }
}

void MyGraphicsPath::CloseSubpath()
{
    if (auto pp = std::get_if<wxGraphicsPath>(&content)) {
        pp->CloseSubpath();
    } else if (auto cp = std::get_if<MyPathCommandList>(&content)) {
        cp->push_back({ MyPathCommand::Type::Close, wxPoint2DDouble() });
    }
}

//  Transform path (only for MyPathCommandList types; for the native wxGraphicsPath,
//  the caller should create wxGraphicsMatrix from the wxGraphicsContext in action
//  and use it directly. (MyGraphicsPath has no information about the wxGraphicsContext
//  in action)
void MyGraphicsPath::Transform(const wxAffineMatrix2D &tr)
{
    auto cp = std::get_if<MyPathCommandList>(&content);
    if (!cp)
        return;
    for (int i = 0; i < cp->size(); i++) {
        auto &c = (*cp)[i];
        switch (c.type) {
            case MyPathCommand::Type::MoveTo:
            case MyPathCommand::Type::LineTo:
                c.point = tr.TransformPoint(c.point);
                break;
            case MyPathCommand::Type::CurveTo:
                c.point = tr.TransformPoint(c.point);
                c.cpoint1 = tr.TransformPoint(c.cpoint1);
                c.cpoint2 = tr.TransformPoint(c.cpoint2);
                break;
            default:
                break;
        }
    }
}

//  Compare two MyGraphicsPaths (only for MyPathCommandList types)
bool MyGraphicsPath::operator==(const MyGraphicsPath &other) const
{
    auto cp1 = std::get_if<MyPathCommandList>(&content);
    auto cp2 = std::get_if<MyPathCommandList>(&other.content);
    if (!cp1 || !cp2)
        return false;
    if (cp1->size() != cp2->size())
        return false;
    for (int i = 0; i < cp1->size(); i++) {
        auto &c1 = (*cp1)[i];
        auto &c2 = (*cp2)[i];
        if (c1.type != c2.type)
            return false;
        switch (c1.type) {
            case MyPathCommand::Type::MoveTo:
            case MyPathCommand::Type::LineTo:
                if (c1.point != c2.point)
                    return false;
                break;
            case MyPathCommand::Type::CurveTo:
                if (c1.point != c2.point || c1.cpoint1 != c2.cpoint1 ||
                    c1.cpoint2 != c2.cpoint2)
                    return false;
                break;
            default:
                break;
        }
    }
    return true;
}

//  Serialize MyGraphicsPath (only for MyPathCommandList type)
json MyGraphicsPath::ToDict() const
{
    json path = json::array();
    auto cp = std::get_if<MyPathCommandList>(&content);
    if (cp) {
        for (int i = 0; i < cp->size(); i++) {
            std::string s;
            auto &c = (*cp)[i];
            switch (c.type) {
                case MyPathCommand::Type::MoveTo:
                    s = string_format("m %g %g", c.point.m_x, c.point.m_y);
                    break;
                case MyPathCommand::Type::LineTo:
                    s = string_format("l %g %g", c.point.m_x, c.point.m_y);
                    break;
                case MyPathCommand::Type::CurveTo:
                    s = string_format("c %g %g %g %g %g %g", c.cpoint1.m_x, c.cpoint1.m_y,
                        c.cpoint2.m_x, c.cpoint2.m_y, c.point.m_x, c.point.m_y);
                    break;
                case MyPathCommand::Type::Close:
                    s = "q";
                    break;
                default:
                    continue;
            }
            path.push_back(s);
        }
    }
    return path;
}

int MyGraphicsPath::FromDict(json &j)
{
    int status = 0;
    try {
        int sz = j.size();
        double p[6];
        MyPathCommand c;
        MyPathCommandList list;
        for (int i = 0; i < sz; i++) {
            status = i + 1;
            std::string s = j[i];
            if (s == "")
                continue;
            switch (s[0]) {
                case 'm':
                    if (sscanf(s.c_str() + 1, " %lg %lg", &p[0], &p[1]) == 2) {
                        c.type = MyPathCommand::Type::MoveTo;
                        c.point = wxPoint2DDouble(p[0], p[1]);
                    }
                    break;
                case 'l':
                    if (sscanf(s.c_str() + 1, " %lg %lg", &p[0], &p[1]) == 2) {
                        c.type = MyPathCommand::Type::LineTo;
                        c.point = wxPoint2DDouble(p[0], p[1]);
                    }
                    break;
                case 'c':
                    if (sscanf(s.c_str() + 1, " %lg %lg %lg %lg %lg %lg",
                        &p[0], &p[1], &p[2], &p[3], &p[4], &p[5]) == 6) {
                        c.type = MyPathCommand::Type::CurveTo;
                        c.point = wxPoint2DDouble(p[4], p[5]);
                        c.cpoint1 = wxPoint2DDouble(p[0], p[1]);
                        c.cpoint2 = wxPoint2DDouble(p[2], p[3]);
                    }
                    break;
                case 'q':
                    c.type = MyPathCommand::Type::Close;
                    break;
                default:
                    continue;
            }
            list.push_back(c);
        }
        if (list.size() > 0)
            content = std::move(list);
    } catch (const json::exception& e) {
        return status;
    }
    return 0;
}

//  Taken from https://zenn.dev/kurogitsune/articles/7caf52733747ef
//  「3次ベジエ曲線のバウンディングボックス」
static int CalcExtreme(double a, double b, double c, double d, double *v)
{
    int n;
    if (std::abs(c - d) < 1e-8) {
        if (std::abs(b - c) < 1e-8)
            return 0;
        double r = 0.5 * (b - a) / (b - c);
        if (r > 0.0) {
            v[0] = r / (1.0 + r);
            n = 1;
        } else return 0;
    } else {
        double det = (b - c) * (b - c) - (a - b) * (c - d);
        if (det < 0.0)
            return 0;
        double sdet = std::sqrt(det);
        double r1 = (-b + c + sdet) / (c - d);
        n = 0;
        if (r1 > 0.0) {
            v[n++] = r1 / (1.0 + r1);
        }
        double r2 = (-b + c - sdet) / (c - d);
        if (r2 > 0.0) {
            v[n++] = r2 / (1.0 + r2);
        }
    }
    for (int i = 0; i < n; i++) {
        double t = v[i];
        double s = 1 - v[i];
        v[i] = a * s * s * s + 3 * b * s * s * t + 3 * c * s * t * t + d * t * t * t;
    }
    return n;
}

//  Rotation: rotation angle (in turn unit)
//  The result must be rotated by rotation by caller
wxRect2DDouble MyGraphicsPath::CalcBox(double rotation) const
{
    if (auto cp = std::get_if<MyPathCommandList>(&content)) {
        //  Only available for MyPathCommandList
        double angle = -rotation * 2 * 3.14159265358979;
        double cs = std::cos(angle);
        double sn = std::sin(angle);
        double xmin = DBL_MAX;
        double ymin = DBL_MAX;
        double xmax = -DBL_MAX;
        double ymax = -DBL_MAX;
        double x[3], y[3];
        int nx, ny;
        wxPoint2DDouble pt{0, 0};
        wxPoint2DDouble cpt, ccp1, ccp2;
        for (auto c: *cp) {
            cpt.m_x = c.point.m_x * cs - c.point.m_y * sn;
            cpt.m_y = c.point.m_x * sn + c.point.m_y * cs;
            switch (c.type) {
                case MyPathCommand::Type::LineTo:
                case MyPathCommand::Type::MoveTo:
                    nx = ny = 1;
                    x[0] = cpt.m_x;
                    y[0] = cpt.m_y;
                    pt = cpt;
                    break;
                case MyPathCommand::Type::CurveTo:
                    ccp1.m_x = c.cpoint1.m_x * cs - c.cpoint1.m_y * sn;
                    ccp1.m_y = c.cpoint1.m_x * sn + c.cpoint1.m_y * cs;
                    ccp2.m_x = c.cpoint2.m_x * cs - c.cpoint2.m_y * sn;
                    ccp2.m_y = c.cpoint2.m_x * sn + c.cpoint2.m_y * cs;
                    nx = CalcExtreme(pt.m_x, ccp1.m_x, ccp2.m_x, cpt.m_x, x);
                    x[nx++] = cpt.m_x;
                    ny = CalcExtreme(pt.m_y, ccp1.m_y, ccp2.m_y, cpt.m_y, y);
                    y[ny++] = cpt.m_y;
                    pt = cpt;
                    break;
                default:
                    break;
            }
            for (int i = 0; i < nx; i++) {
                xmin = std::min(xmin, x[i]);
                xmax = std::max(xmax, x[i]);
            }
            for (int i = 0; i < ny; i++) {
                ymin = std::min(ymin, y[i]);
                ymax = std::max(ymax, y[i]);
            }
        }
        return wxRect2DDouble{xmin * cs + ymin * sn, -xmin * sn + ymin * cs,
            xmax - xmin, ymax - ymin};
    } else {
        return wxRect2DDouble{};
    }
}

//  Solver of quintic polymonial equation
//  Cf. https://blog.pkh.me/p/46-fast-calculation-of-the-distance-to-cubic-bezier-curves-on-the-gpu.html

// Quadratic: solve ax²+bx+c=0, within the range [0,1]
static int root_find2(double *r, double a, double b, double c)
{
    int count = 0;
    if (std::abs(a) < 1e-15) {
        //  Linear: solve bx+c = 0
        if (std::abs(b) < 1e-15)
            return 0;  //  No solution
        r[count++] = -c / b;
        return count;
    }
    double m = -b / (2.0 * a);
    double d = m * m - c / a;
    if (d < 0) // no root
        return count;
    if (d == 0) {
        r[count++] = m; // single root
        return count;
    }
    double z = sqrt(d);
    double r1 = m - z;
    double r2 = m + z;
    if (r1 >= 0.0 && r1 <= 1.0)
        r[count++] = r1;
    if (r2 >= 0.0 && r2 <= 2.0)
        r[count++] = r2;
    return count;
}

static double poly5(double a, double b, double c, double d, double e, double f, double t)
{
     return ((((a * t + b) * t + c) * t + d) * t + e) * t + f;
}

// Newton bisection
//
// a,b,c,d,e,f: 5th degree polynomial parameters
// tx, ty: x-axis boundaries
// vx, vy: respectively f(x) and f(y)
static float bisect5(double a, double b, double c, double d, double e, double f,
    double tx, double ty, double vx, double vy)
{
    double x = (tx + ty) * 0.5;        // mid point
    double s = (vx < vy ? 1.0 : -1.0); // sign flip
    for (int i = 0; i < 32; i++) {
        // Evaluate polynomial (y) and its derivative (q) using Horner's method in one pass
        double y = a * x + b;
        double q = a * x + y;
        y = y * x + c;
        q = q * x + y;
        y = y * x + d;
        q = q * x + y;
        y = y * x + e;
        q = q * x + y;
        y = y * x + f;
        if (s * y < 0) {
            tx = x;
        } else {
            ty = x;
        }
        double next = x - y / q; // Newton iteration
        next = (next >= tx && next <= ty ? next : (tx + ty) * 0.5);
        if (std::abs(next - x) < 1e-15)
            return next;
        x = next;
    }
    return x;
}

// Quintic: solve ax⁵+bx⁴+cx³+dx²+ex+f=0
static int cy_find5(double *r, const double *r4, int n, float a, float b, float c, float d, float e, float f) {
    int count = 0;
    double px = 0;
    double py = poly5(a,b,c,d,e,f,0);
    for (int i = 0; i <= n; i++) {
        double x = (i == n ? 1.0 : r4[i]);
        double y = poly5(a,b,c,d,e,f,x);
        if (py * y > 0)
            continue;
        double v = bisect5(a,b,c,d,e,f,px,x,py,y);
        r[count++] = v;
        px = x;
        py = y;
    }
    return count;
}

static int root_find5_cy(double *r, double a, double b, double c, double d, double e, double f)
{
    double r2[5], r3[5], r4[5];
    int n = root_find2(r2,            10.0*a, 4.0*b,     c);            // degree 2
    n = cy_find5(r3, r2, n, 0.0, 0.0, 10.0*a, 6.0*b, 3.0*c,   d);       // degree 3
    n = cy_find5(r4, r3, n,      0.0,  5.0*a, 4.0*b, 3.0*c, d+d, e);    // degree 4
    n = cy_find5(r,  r4, n,                a,     b,     c,   d, e, f); // degree 5
    return n;
}

double MyGraphicsPath::BezierDistance(MyPoint2D p, MyPoint2D p0, MyPoint2D p1,
    MyPoint2D p2, MyPoint2D p3, double *t, bool maxDistance)
{
    //  If maxDistance is true, then find maximum distance
    double sign = (maxDistance ? -1.0 : 1.0);

    // Start by testing the distance to the boundary points at t=0 (p0) and t=1 (p3)
    MyPoint2D dp0 = p0 - p;
    MyPoint2D dp3 = p3 - p;

    double dist = DotProduct(dp0, dp0);
    double td = 0.0;
    double dist2 = DotProduct(dp3, dp3);
    if (dist * sign > dist2 * sign) {
        dist = dist2;
        td = 1.0;
    }

    // Bezier cubic points to polynomial coefficients
    MyPoint2D a = p0 * (-1) + (p1 - p2) * 3.0 + p3;
    MyPoint2D b = (p0 - p1 * 2.0 + p2) * 3.0;
    MyPoint2D c = (p1 - p0) * 3.0;
    MyPoint2D d = p0;

    // Solve D'(t)=0 where D(t) is the distance squared
    MyPoint2D dmp = d - p;
    double da = 3.0 * DotProduct(a, a);
    double db = 5.0 * DotProduct(a, b);
    double dc = 4.0 * DotProduct(a, c) + 2.0 * DotProduct(b, b);
    double dd = 3.0 * (DotProduct(a, dmp) + DotProduct(b, c));
    double de = 2.0 * DotProduct(b, dmp) + DotProduct(c, c);
    double df = DotProduct(c, dmp);

    double roots[5];
    int count = root_find5_cy(roots, da, db, dc, dd, de, df);
    for (int i = 0; i < count; i++) {
        double rt = roots[i];
        // Evaluate the distance to our point p and keep the smallest
        MyPoint2D dp = ((a * rt + b) * rt + c) * rt + dmp;
        double dpd = DotProduct(dp, dp);
        if (dpd * sign < dist * sign) {
            dist = dpd;
            td = rt;
        }
    }

    // We've been working with the squared distance so far, it's time to get its
    // square root
    if (t)
        *t = td;
    return std::sqrt(dist);
}

//  Hit test: find the point within w (>0) from the path, and returns
//  the index of the path element and parameter t (in [0, 1])
//  Note: it may return index of Close subcommand, in which case
//  the calculation of the hit point will require finding the last moveTo subcommand.
bool MyGraphicsPath::HitTest(MyPoint2D point, double w, int *outIndex, double *t) const
{
    const MyPathCommandList *clist = std::get_if<MyPathCommandList>(&content);
    if (!clist)
        return false;
    std::vector<MyPoint2D> p(4);
    p[0] = MyPoint2D::Invalid;
    MyPoint2D moveToPoint = MyPoint2D::Invalid;

    for (int i = 0; i < clist->size(); i++) {
        auto &c = (*clist)[i];
        if (c.type == MyPathCommand::Type::MoveTo) {
            p[0] = c.point;
            moveToPoint = c.point;
        } else if (c.type == MyPathCommand::Type::LineTo) {
            if (p[0].IsValid()) {
                p[3] = c.point;
                if (point.DistanceFromPointToLineSegment(p[0], p[3], t) < w) {
                    if (outIndex) *outIndex = i;
                    return true;
                }
            }
            p[0] = c.point;
        } else if (c.type == MyPathCommand::Type::Close) {
            if (p[0].IsValid() && moveToPoint.IsValid()) {
                p[3] = moveToPoint;
                if (point.DistanceFromPointToLineSegment(p[0], p[3], t) < w) {
                    if (outIndex) *outIndex = i;
                    return true;
                }
            }
            p[0] = MyPoint2D::Invalid;
        } else if (c.type == MyPathCommand::Type::CurveTo) {
            if (p[0].IsValid()) {
                p[1] = c.cpoint1;
                p[2] = c.cpoint2;
                p[3] = c.point;
                if (point.IsContainedInPolygon(p)) {
                    double tdist;
                    double dist = MyGraphicsPath::BezierDistance(point,
                        p[0], p[1], p[2], p[3], &tdist);
                    if (dist < w) {
                        if (t) *t = tdist;
                        if (outIndex) *outIndex = i;
                        return true;
                    }
                }
            }
            p[0] = c.point;
        } else {
            p[0] = MyPoint2D::Invalid;
        }
    }
    return false;
}

//  Calculate the point from the element index and t (in [0, 1])
MyPoint2D MyGraphicsPath::CalcPointFromIndexAndT(int index, double t) const
{
    const MyPathCommandList *clist = std::get_if<MyPathCommandList>(&content);
    if (!clist)
        return MyPoint2D::Invalid;
    t = std::clamp(t, 0.0, 1.0);
    index = std::clamp(index, 0, (int)clist->size() - 1);
    auto &c = (*clist)[index];
    if (c.type == MyPathCommand::Type::MoveTo) {
        return c.point;
    } else if (c.type == MyPathCommand::Type::LineTo) {
        if (index == 0)
            return c.point;
        auto p = (*clist)[index - 1].point;
        return p * (1.0 - t) + c.point * t;
    } else if (c.type == MyPathCommand::Type::CurveTo) {
        if (index == 0)
            return c.point;
        auto p = (*clist)[index - 1].point;
        double s = 1.0 - t;
        return p * s * s * s + c.cpoint1 * 3 * s * s * t
            + c.cpoint2 * 3 * s * t * t + c.point * t * t * t;
    } else return c.point;
}

//  Find farthest point from the given point, and returns
//  the index of the path element and parameter t (in [0, 1])
double MyGraphicsPath::FindFarthestPoint(MyPoint2D point,
    int *outIndex, double *t) const
{
    const MyPathCommandList *clist = std::get_if<MyPathCommandList>(&content);
    if (!clist)
        return 0.0;
    std::vector<MyPoint2D> p(4);
    p[0] = MyPoint2D::Invalid;
    double dist = -1.0;  //  Any negative number will do
    double d;
    int index = -1;
    double tt = 0.0;
    for (int i = 0; i < clist->size(); i++) {
        auto &c = (*clist)[i];
        if (c.type == MyPathCommand::Type::MoveTo) {
            p[0] = c.point;
            d = (point - p[0]).GetVectorLength();
            if (d > dist) {
                dist = d;
                index = i;
                tt = 0.0;
            }
        } else if (c.type == MyPathCommand::Type::LineTo) {
            if (p[0].IsValid()) {
                d = (point - c.point).GetVectorLength();
                if (d > dist) {
                    dist = d;
                    index = i;
                    tt = 1.0;
                }
            }
            p[0] = c.point;
        } else if (c.type == MyPathCommand::Type::CurveTo) {
            if (p[0].IsValid()) {
                p[1] = c.cpoint1;
                p[2] = c.cpoint2;
                p[3] = c.point;
                //  Check if any of the points is farther than dist
                if ((point - p[1]).GetVectorLength() >= dist ||
                    (point - p[2]).GetVectorLength() >= dist ||
                    (point - p[3]).GetVectorLength() >= dist) {
                    double tdist;
                    d = MyGraphicsPath::BezierDistance(point,
                        p[0], p[1], p[2], p[3], &tdist, true);
                    if (d > dist) {
                        dist = d;
                        index = i;
                        tt = tdist;
                    }
                }
            }
            p[0] = c.point;
        } else {
            p[0] = MyPoint2D::Invalid;
        }
    }
    if (outIndex) *outIndex = index;
    if (t) *t = tt;
    return dist;
}

MyGraphicsContext::MyGraphicsContext()
{
}

MyGraphicsContext::~MyGraphicsContext()
{
    if (gc)
        delete gc;
}

MyGraphicsContext *MyGraphicsContext::Create(const wxWindowDC &dc)
{
    MyGraphicsContext *mygc = new MyGraphicsContext();
    mygc->gc = wxGraphicsContext::Create(dc);
    if (!mygc->gc) {
        delete mygc;
        return nullptr;
    }
    return mygc;
}

MyGraphicsContext *MyGraphicsContext::Create(const wxAutoBufferedPaintDC &dc)
{
    MyGraphicsContext *mygc = new MyGraphicsContext();
    mygc->gc = wxGraphicsContext::Create(dc);
    if (!mygc->gc) {
        delete mygc;
        return nullptr;
    }
    return mygc;
}

MyGraphicsContext *MyGraphicsContext::Create(const wxMemoryDC &dc)
{
    MyGraphicsContext *mygc = new MyGraphicsContext();
    mygc->gc = wxGraphicsContext::Create(dc);
    if (!mygc->gc) {
        delete mygc;
        return nullptr;
    }
    return mygc;
}

MyGraphicsContext *MyGraphicsContext::Create(wxImage &image)
{
    MyGraphicsContext *mygc = new MyGraphicsContext();
    mygc->gc = wxGraphicsContext::Create(image);
    if (!mygc->gc) {
        delete mygc;
        return nullptr;
    }
    return mygc;
}

MyGraphicsContext *MyGraphicsContext::Create(const wxPrinterDC &dc)
{
    MyGraphicsContext *mygc = new MyGraphicsContext();
    mygc->gc = wxGraphicsContext::Create(dc);
    if (!mygc->gc) {
        delete mygc;
        return nullptr;
    }
    return mygc;
}

MyGraphicsContext *MyGraphicsContext::CreateMeasuringContext()
{
    MyGraphicsContext *mygc = new MyGraphicsContext();
    mygc->gc = wxGraphicsRenderer::GetDefaultRenderer()->CreateMeasuringContext();
    if (!mygc->gc) {
        delete mygc;
        return nullptr;
    }
    return mygc;
}

void MyGraphicsContext::PushState()
{
    if (gc) gc->PushState();
}

void MyGraphicsContext::PopState()
{
    if (gc) gc->PopState();
}

void MyGraphicsContext::SetPen(const wxPen &pen)
{
    if (gc) gc->SetPen(pen);
}

void MyGraphicsContext::SetPen(const wxColour &color, double width, int ndashes, const wxDash *dashes)
{
    if (gc) {
        wxGraphicsPenInfo info(color);
        info.Width(width);
        if (ndashes > 0) {
            info.Style(wxPENSTYLE_USER_DASH);
            info.Dashes(ndashes, dashes);
        }
        gc->SetPen(gc->CreatePen(info));
    }
}

void MyGraphicsContext::SetBrush(const wxBrush &brush)
{
    if (gc) gc->SetBrush(brush);
}

void MyGraphicsContext::SetBrush(const wxGraphicsBrush &brush)
{
    if (gc) gc->SetBrush(brush);
}

void MyGraphicsContext::SetLinearGradientBrush(double x1, double y1,
    double x2, double y2, const GradientStopList &stops)
{
    if (gc) {
        wxGraphicsGradientStops wxstops;
        if (!ColorDesc::CalcWxGradientStops(stops, wxstops)) return;
        auto linear = gc->CreateLinearGradientBrush(x1, y1, x2, y2, wxstops);
        gc->SetBrush(linear);
    }
}

void MyGraphicsContext::SetRadialGradientBrush(double x1, double y1,
    double radius, const GradientStopList &stops)
{
    if (gc) {
        wxGraphicsGradientStops wxstops;
        if (!ColorDesc::CalcWxGradientStops(stops, wxstops)) return;
        auto radial = gc->CreateRadialGradientBrush(x1, y1, x1, y1, radius, wxstops);
        gc->SetBrush(radial);
    }
}

void MyGraphicsContext::SetFont(const wxFont &font, const wxColour &color)
{
    m_cachedFont = font;
    m_cachedColor = color;
    if (gc) gc->SetFont(font, color);
}

void MyGraphicsContext::GetDPI(wxDouble *dpiX, wxDouble *dpiY)
{
    if (gc) gc->GetDPI(dpiX, dpiY);
}

void MyGraphicsContext::DrawText(const wxString &text, wxDouble x, wxDouble y)
{
    if (gc) gc->DrawText(text, x, y);
}

void MyGraphicsContext::StrokeLine(wxDouble x1, wxDouble y1, wxDouble x2, wxDouble y2)
{
    if (gc) gc->StrokeLine(x1, y1, x2, y2);
}

void MyGraphicsContext::DrawLines(size_t n, const wxPoint2DDouble *points, wxPolygonFillMode
    fillStyle)
{
    if (gc) gc->DrawLines(n, points, fillStyle);
}

void MyGraphicsContext::DrawRectangle(wxDouble x, wxDouble y, wxDouble w, wxDouble h)
{
    if (gc) gc->DrawRectangle(x, y, w, h);
}

void MyGraphicsContext::DrawEllipse(wxDouble x, wxDouble y, wxDouble w, wxDouble h)
{
    if (gc) gc->DrawEllipse(x, y, w, h);
}

void MyGraphicsContext::DrawBitmap(const wxBitmap& bitmap, wxDouble x, wxDouble y,
    wxDouble w, wxDouble h)
{
    if (gc && bitmap.IsOk()) gc->DrawBitmap(bitmap, x, y, w, h);
}

void MyGraphicsContext::DrawEncodedImage(const wxBitmap& fallback,
    const std::vector<unsigned char>& encoded, const std::string& mimeType,
    wxDouble x, wxDouble y, wxDouble w, wxDouble h)
{
    (void)encoded;
    (void)mimeType;
    DrawBitmap(fallback, x, y, w, h);
}

void MyGraphicsContext::Scale(wxDouble xScale, wxDouble yScale)
{
    if (gc) gc->Scale(xScale, yScale);
}

void MyGraphicsContext::Translate(wxDouble dx, wxDouble dy)
{
    if (gc) gc->Translate(dx, dy);
}

void MyGraphicsContext::ConcatTransform(wxDouble a, wxDouble b, wxDouble c,
    wxDouble d, wxDouble tx, wxDouble ty)
{
    if (gc)
        gc->ConcatTransform(gc->CreateMatrix(a, b, c, d, tx, ty));
}

MyGraphicsPath MyGraphicsContext::CreatePath() const
{
    MyGraphicsPath mpath;
    if (gc) {
        mpath.content = gc->CreatePath();
    }
    return mpath;
}

void MyGraphicsContext::DrawPath(const MyGraphicsPath &path, wxPolygonFillMode fillStyle)
{
    if (!gc) return;
    if (auto pp = std::get_if<wxGraphicsPath>(&path.content)) {
        gc->DrawPath(*pp, fillStyle);
    } else if (auto cp = std::get_if<MyPathCommandList>(&path.content)) {
        wxGraphicsPath path = gc->CreatePath();
        for (auto c: *cp) {
            switch (c.type) {
                case MyPathCommand::Type::MoveTo:
                    path.MoveToPoint(c.point);
                    break;
                case MyPathCommand::Type::LineTo:
                    path.AddLineToPoint(c.point);
                    break;
                case MyPathCommand::Type::CurveTo:
                    path.AddCurveToPoint(c.cpoint1, c.cpoint2, c.point);
                    break;
                case MyPathCommand::Type::Close:
                    path.CloseSubpath();
                    break;
            }
        }
        gc->DrawPath(path, fillStyle);
    }
}

void MyGraphicsContext::Clip(wxDouble x, wxDouble y, wxDouble w, wxDouble h)
{
    if (gc) gc->Clip(x, y, w, h);
}

//  Helper functions for converting font to path
#if defined(__WXMSW__)
static void TextToPathMSW(Gdiplus::Graphics* gdiGraphics, Gdiplus::GraphicsPath &gdiPath,
    const wxString& text, const wxFont& font)
{
    // 1. Create a native GDI+ Font
    HFONT hFont = font.GetHFONT();
    LOGFONT lf;
    GetObject(hFont, sizeof(LOGFONT), &lf);
    
    // Setup font family and style
    Gdiplus::FontFamily fontFamily(lf.lfFaceName);
    int style = Gdiplus::FontStyleRegular;
    if (lf.lfWeight >= FW_BOLD) style |= Gdiplus::FontStyleBold;
    if (lf.lfItalic) style |= Gdiplus::FontStyleItalic;

    // Get point size (1pt = 1/72 inch)
    float pointSize = font.GetFractionalPointSize(); 
    
    // Convert pointSize to GDI+ Internal Layout Units based on active DPI
    // Formula: Points * DPI / 72
    Gdiplus::REAL emSize = pointSize * gdiGraphics->GetDpiY() / 72.0f;

    std::wstring wstr = text.ToStdWstring();
    Gdiplus::StringFormat stringFormat(Gdiplus::StringFormat::GenericTypographic());
    gdiPath.AddString(wstr.c_str(), -1, &fontFamily, style, emSize,
        Gdiplus::PointF(0, 0), &stringFormat);
}
#endif

#if defined(__WXOSX__)
static CGMutablePathRef TextToPathOSX(const wxString& text, const wxFont& font)
{
    //  Create a CoreText font descriptor from the active wxFont
    CTFontRef ctFont = font.OSXGetCTFont();
    if (!ctFont)
        return NULL;

    // Build an attributed string
    CFStringRef cfStr = CFStringCreateWithCString(kCFAllocatorDefault,
        text.utf8_str(), kCFStringEncodingUTF8);
    CFStringRef keys[] = { kCTFontAttributeName };
    CFTypeRef values[] = { ctFont };

    CFDictionaryRef attributes = CFDictionaryCreate(
        kCFAllocatorDefault,
        (const void**)keys, 
        (const void**)values, 
        1,
        &kCFTypeDictionaryKeyCallBacks,
        &kCFTypeDictionaryValueCallBacks
    );

    CFAttributedStringRef attrString = CFAttributedStringCreate(
        kCFAllocatorDefault, cfStr, attributes);

    CFRelease(cfStr);
    CFRelease(attributes);
    if (!attrString)
        return NULL;
    
    //  Generate a line layout
    CTLineRef line = CTLineCreateWithAttributedString(attrString);
    CFRelease(attrString);
    if (!line)
        return NULL;

    //  extract exact text paths
    CGMutablePathRef cgPath = CGPathCreateMutable();
    CFArrayRef runArray = CTLineGetGlyphRuns(line);
            
    for (CFIndex i = 0; i < CFArrayGetCount(runArray); ++i) {
        CTRunRef run = (CTRunRef)CFArrayGetValueAtIndex(runArray, i);
        CTFontRef runFont = (CTFontRef)CFDictionaryGetValue(
            CTRunGetAttributes(run), kCTFontAttributeName);
        for (CFIndex j = 0; j < CTRunGetGlyphCount(run); ++j) {
            CGGlyph glyph;
            CGPoint position;
            CTRunGetGlyphs(run, CFRangeMake(j, 1), &glyph);
            CTRunGetPositions(run, CFRangeMake(j, 1), &position);
            CGPathRef glyphPath = CTFontCreatePathForGlyph(runFont, glyph, nullptr);
            if (glyphPath) {
                CGAffineTransform transform = CGAffineTransformMakeTranslation(
                    position.x, position.y);
                CGPathAddPath(cgPath, &transform, glyphPath);
                CGPathRelease(glyphPath);
            }
        }
    }
    CFRelease(line);
    return cgPath;
}
#endif

#if defined(__WXGTK__)
static void SetFontToCairo(cairo_t *cr, const wxFont &font)
{
    wxString faceName = "Sans"; // フォールバック用
    cairo_font_slant_t slant = CAIRO_FONT_SLANT_NORMAL;
    cairo_font_weight_t weight = CAIRO_FONT_WEIGHT_NORMAL;
    if (font.IsOk()) {
        wxString name = font.GetFaceName();
        if (!name.IsEmpty())
            faceName = name;
        else
            faceName = font.GetFamilyString();
        if (font.GetStyle() == wxFONTSTYLE_ITALIC)
            slant = CAIRO_FONT_SLANT_ITALIC;
        else if (font.GetStyle() == wxFONTSTYLE_SLANT)
            slant = CAIRO_FONT_SLANT_OBLIQUE;
        if (font.GetWeight() >= wxFONTWEIGHT_BOLD)
            weight = CAIRO_FONT_WEIGHT_BOLD;
    }
    cairo_select_font_face(cr, faceName.utf8_str(), slant, weight);
}

static void TextToPathGTK(cairo_t* cr, const wxString& text, const wxFont& font, double fontsize)
{
    //  Reset hint style and hit metrics
    cairo_font_options_t* options = cairo_font_options_create();
    cairo_font_options_set_hint_style(options, CAIRO_HINT_STYLE_NONE);
    cairo_font_options_set_hint_metrics(options, CAIRO_HINT_METRICS_OFF);
    cairo_set_font_options(cr, options);
    cairo_font_options_destroy(options);
    cairo_new_path(cr);
    cairo_move_to(cr, 0.0, 0.0);
    SetFontToCairo(cr, font);
    cairo_set_font_size(cr, fontsize);
    cairo_text_path(cr, text.utf8_str().data());
}
#endif

#if defined(__WXOSX__)
struct CGPathToMyPathData
{
    MyGraphicsPath* path;
    double x, y, scale;
    wxPoint2DDouble current;

    wxPoint2DDouble Convert(const CGPoint& point) const
    {
        return { x + point.x * scale, y - point.y * scale };
    }
};

static void AppendCGPathElement(void* info, const CGPathElement* element)
{
    auto* data = static_cast<CGPathToMyPathData*>(info);
    switch (element->type) {
    case kCGPathElementMoveToPoint:
        data->current = data->Convert(element->points[0]);
        data->path->MoveToPoint(data->current);
        break;
    case kCGPathElementAddLineToPoint:
        data->current = data->Convert(element->points[0]);
        data->path->AddLineToPoint(data->current);
        break;
    case kCGPathElementAddQuadCurveToPoint: {
        const wxPoint2DDouble control = data->Convert(element->points[0]);
        const wxPoint2DDouble end = data->Convert(element->points[1]);
        const wxPoint2DDouble c1(data->current.m_x + (control.m_x - data->current.m_x) * 2.0 / 3.0,
            data->current.m_y + (control.m_y - data->current.m_y) * 2.0 / 3.0);
        const wxPoint2DDouble c2(end.m_x + (control.m_x - end.m_x) * 2.0 / 3.0,
            end.m_y + (control.m_y - end.m_y) * 2.0 / 3.0);
        data->path->AddCurveToPoint(c1, c2, end);
        data->current = end;
        break;
    }
    case kCGPathElementAddCurveToPoint: {
        const wxPoint2DDouble c1 = data->Convert(element->points[0]);
        const wxPoint2DDouble c2 = data->Convert(element->points[1]);
        const wxPoint2DDouble end = data->Convert(element->points[2]);
        data->path->AddCurveToPoint(c1, c2, end);
        data->current = end;
        break;
    }
    case kCGPathElementCloseSubpath:
        data->path->CloseSubpath();
        break;
    }
}
#endif

//  Calculate tight bounding box of the text
//  The y coordinate of the result is in bottom-positive axis, and
//  the baseline of the text is considered to be y=0
bool MyGraphicsContext::GetTightTextBoundingBox(
    const wxString& text, const wxFont& font,
    wxDouble* tightX, wxDouble* tightY, wxDouble* tightWidth, wxDouble* tightHeight)
{
    if (!gc) return false;

#if defined(__WXMSW__)
    // --- 1. WINDOWS (GDI+ Renderer) ---
    Gdiplus::Graphics* gdiGraphics = static_cast<Gdiplus::Graphics*>(gc->GetNativeContext());
    if (gdiGraphics)
    {
        Gdiplus::GraphicsPath gdiPath;
        TextToPathMSW(gdiGraphics, gdiPath, text, font);

        // 3. Extract the tight bounding rectangle
        Gdiplus::RectF bounds;
        gdiPath.GetBounds(&bounds);

        gc->SetFont(font, *wxBLACK);
        wxDouble textHeight = 0.0, descent = 0.0;
        gc->GetTextExtent(text, nullptr, &textHeight, &descent, nullptr);

        *tightX = bounds.X;
        *tightY = bounds.Y - (textHeight - descent);
        *tightWidth = bounds.Width;
        *tightHeight = bounds.Height;
        return true;
    } else return false;

#elif defined(__WXOSX__)
    // --- 2. macOS (CoreGraphics + CoreText) ---
    CGMutablePathRef cgPath = TextToPathOSX(text, font);
    if (cgPath != NULL) {
        //  Calculate tight bounding box
        CGRect bounds = CGPathGetBoundingBox(cgPath);
        //  The y origin is flipped (i.e. bottom is positive), and
        //  converted with the baseline to be y=0
        *tightX = bounds.origin.x;
        *tightY = -(bounds.size.height + bounds.origin.y);  // -ascent
        *tightWidth = bounds.size.width;
        *tightHeight = bounds.size.height;

        // Cleanup Core Foundation objects
        CGPathRelease(cgPath);
        return true;
    } else return false;

#elif defined(__WXGTK__)
    // --- 3. GTK / Linux (Cairo Backend) ---
    //wxGraphicsFont gFont = gc->CreateFont(font, *wxBLACK);
    gc->SetFont(font, *wxBLACK);
    wxDouble dpiX, dpiY;
    gc->GetDPI(&dpiX, &dpiY);
    double fontsize = font.GetFractionalPointSize();
    fontsize *= dpiX / 72.0;
    cairo_t* cr = static_cast<cairo_t*>(gc->GetNativeContext());
    if (cr)
    {
        // Save state before altering paths
        cairo_save(cr);
        // Set text path
        TextToPathGTK(cr, text, font, fontsize);
        // Fetch tight bounds from the generated path
        double extX1, extY1, extX2, extY2;
        cairo_fill_extents(cr, &extX1, &extY1, &extX2, &extY2);
        *tightX = extX1;
        *tightY = extY1;
        *tightWidth = extX2 - extX1;
        *tightHeight = extY2 - extY1;
        // Restore to clear the temporary layout text path
        cairo_restore(cr);
        return true;
    }
    return false;
#endif
}

//  On GTK, bypass the minimum font size restriction
//  We need fontsize, because wxGTK may have silently changed the fontsize as suggested by Pango
//  fontsize is given in points; the size will be scaled to pixel unit for wxGTK
void MyGraphicsContext::MyDrawText(const wxString& text, wxDouble x, wxDouble y, wxDouble fontsize)
{
    if (!gc) return;
#if defined(__WXGTK__)
    wxDouble dpiX, dpiY;
    gc->GetDPI(&dpiX, &dpiY);
    double original_fontsize = fontsize;
    fontsize *= dpiX / 72.0;
    cairo_t* cr = static_cast<cairo_t*>(gc->GetNativeContext());
    if (cr) 
    {
        cairo_save(cr);
        
        // Cairoはヒンティングを強制しないように設定
        cairo_font_options_t* options = cairo_font_options_create();
        cairo_font_options_set_hint_style(options, CAIRO_HINT_STYLE_NONE);
        cairo_font_options_set_hint_metrics(options, CAIRO_HINT_METRICS_OFF);
        cairo_set_font_options(cr, options);
        cairo_font_options_destroy(options);

        SetFontToCairo(cr, m_cachedFont);
        // DPIを考慮してフォントサイズを設定
        cairo_set_font_size(cr, fontsize);
        
        // 現在のwxGraphicsContextで設定されているブラシの色（文字色）を取得して反映
        // (簡易的に黒にする場合は cairo_set_source_rgb(cr, 0, 0, 0);)
        cairo_set_source_rgb(cr, m_cachedColor.Red() / 255.0,
            m_cachedColor.Green() / 255.0, m_cachedColor.Blue() / 255.0);

        cairo_font_extents_t fontExtents;
        cairo_font_extents(cr, &fontExtents);
        double y_baseline = y + fontExtents.ascent;
        // 描画位置へ移動して直接テキストを描画 (path化せず show_text の方が高速・滑らかです)
        cairo_new_path(cr);
        cairo_move_to(cr, x, y_baseline);
        cairo_show_text(cr, text.utf8_str());
        cairo_restore(cr);
        return; // 処理完了
    }
#endif

    //  Leave to wxWidgets standard method
    gc->DrawText(text, x, y);
}

// Pangoの最小サイズクランプを回避して、正確なテキストサイズを計測する関数
//  fontsize is given in points; the size will be scaled to pixel unit for wxGTK
void MyGraphicsContext::MyGetTextExtent(const wxString& text, double fontsize,
    wxDouble* width, wxDouble* height, wxDouble* descent, wxDouble* externalLeading)
{
    if (!gc) return;
#if defined(__WXGTK__)
    wxDouble dpiX, dpiY;
    gc->GetDPI(&dpiX, &dpiY);
    fontsize *= dpiX / 72.0;
    cairo_t* cr = static_cast<cairo_t*>(gc->GetNativeContext());
    if (cr) 
    {
        cairo_save(cr);
        
        // 描画時と完全に同じ条件（ヒンティング無効・サイズ）にする
        cairo_font_options_t* options = cairo_font_options_create();
        cairo_font_options_set_hint_style(options, CAIRO_HINT_STYLE_NONE);
        cairo_font_options_set_hint_metrics(options, CAIRO_HINT_METRICS_OFF);
        cairo_set_font_options(cr, options);
        cairo_font_options_destroy(options);

        SetFontToCairo(cr, m_cachedFont);
        cairo_set_font_size(cr, fontsize);

        // Cairoの構造体を使ってテキストを計測
        cairo_text_extents_t extents;
        cairo_text_extents(cr, text.utf8_str(), &extents);
        cairo_font_extents_t fontExtents;
        cairo_font_extents(cr, &fontExtents);

        // wxWidgetsの戻り値の仕様に合わせてマッピング
        if (width)           *width  = extents.x_advance; // 文字列全体の進み幅（幅として最適）
        if (height)          *height = fontExtents.ascent + fontExtents.descent;
        if (descent)         *descent = fontExtents.descent;
        if (externalLeading) *externalLeading = 0;        // 行間（通常は0で問題ありません）

        cairo_restore(cr);
        return; // 処理完了
    }
#endif

    //  Leave to wxWidgets standard method
    wxDouble h, e;
    gc->GetTextExtent(text, width, &h, descent, &e);
#if defined(__WXOSX__)
    //  macOS sometimes gives very large externalLeading, so
    //  we need to subtract it from the calculated text height.
    h -= e;
    e = 0.0;
#endif
    if (height) *height = h;
    if (externalLeading) *externalLeading = e;   
}

// Pangoのサイズ制限を回避して、各文字までの累積幅を正確に計算する関数
void MyGraphicsContext::MyGetPartialTextExtents(const wxString& text, wxDouble fontsize,
                               wxArrayDouble& widths)
{
    if (!gc) return;
    widths.Clear();
    if (text.IsEmpty()) return;

#if defined(__WXGTK__)
    wxDouble dpiX, dpiY;
    gc->GetDPI(&dpiX, &dpiY);
    fontsize *= dpiX / 72.0;
    cairo_t* cr = static_cast<cairo_t*>(gc->GetNativeContext());
    if (cr) 
    {
        cairo_save(cr);
        
        //  Disable hinting
        cairo_font_options_t* options = cairo_font_options_create();
        cairo_font_options_set_hint_style(options, CAIRO_HINT_STYLE_NONE);
        cairo_font_options_set_hint_metrics(options, CAIRO_HINT_METRICS_OFF);
        cairo_set_font_options(cr, options);
        cairo_font_options_destroy(options);

        SetFontToCairo(cr, m_cachedFont);
        cairo_set_font_size(cr, fontsize);

        // 【重要】1文字ずつ増やしながら、先頭からの進み幅（x_advance）を計測
        // UTF-8 のマルチバイト文字（日本語など）にも安全に対応するため、wxString の部分文字列機能を使用
        size_t textLen = text.length();
        widths.reserve(textLen);

        for (size_t i = 1; i <= textLen; ++i)
        {
            // 先頭から i 文字分を切り出す
            wxString subText = text.SubString(0, i - 1);

            cairo_text_extents_t extents;
            cairo_text_extents(cr, subText.utf8_str(), &extents);

            // 先頭からその文字の右端までの累積幅（x_advance）を配列に追加
            widths.Add(extents.x_advance);
        }

        cairo_restore(cr);
        return; // 処理完了
    }
#endif

    //  Leave to wxWidgets standard method
    gc->GetPartialTextExtents(text, widths);
}

MyGraphicsPath MyGraphicsContext::ConvertTextToPath(const wxString &text, const wxFont &font,
    wxDouble x, wxDouble ybase, wxDouble fontsize, wxRect2DDouble *outBoundRect)
{
    wxFont pathFont = font.IsOk() ? font : *wxNORMAL_FONT;
    pathFont.SetFractionalPointSize(fontsize);
    wxGraphicsContext *tgc = gc;
    if (tgc == nullptr) {
        tgc = wxGraphicsRenderer::GetDefaultRenderer()->CreateMeasuringContext();
        if (tgc == nullptr)
            return MyGraphicsPath{};
    }
    tgc->SetFont(pathFont, *wxBLACK);

    wxDouble targetDpiX = 72.0, targetDpiY = 72.0;
    GetDPI(&targetDpiX, &targetDpiY);

    //  Create MyGraphicsPath to store the internal path commands
    MyGraphicsPath path;
    path.content = MyPathCommandList{};

    //  Get bounding box (to )
    wxRect2DDouble boundRect;
    if (!outBoundRect)
        outBoundRect = &boundRect;

#if defined(__WXMSW__)

    Gdiplus::Graphics* gdiGraphics = static_cast<Gdiplus::Graphics*>(tgc->GetNativeContext());
    if (gdiGraphics)
    {
        Gdiplus::GraphicsPath gdiPath;
        TextToPathMSW(gdiGraphics, gdiPath, text, pathFont);

        const double sx = targetDpiX / gdiGraphics->GetDpiX();
        const double sy = targetDpiY / gdiGraphics->GetDpiY();

        //  Measure the text ascent; we need to subtract ascent from the
        //  path coordinate to align it to the baseline
        wxFont measureFont = font;
        measureFont.SetFractionalPointSize(fontsize * sx);
        tgc->SetFont(measureFont, *wxBLACK);
        wxDouble textHeight = 0.0, descent = 0.0;
        tgc->GetTextExtent(text, nullptr, &textHeight, &descent, nullptr);
    
        Gdiplus::RectF bounds;
        gdiPath.GetBounds(&bounds);
        outBoundRect->m_x = bounds.X * sx;
        outBoundRect->m_y = bounds.Y * sy;
        outBoundRect->m_width = bounds.Width * sx;
        outBoundRect->m_height = bounds.Height * sy;
        double yofs = -(textHeight - descent + outBoundRect->m_y);
        //dprintf("MyGraphicsContext::ConvertTextToPath: ybase=%g, yofs=%g, outBoundRect->m_y=%g\n", ybase, yofs, outBoundRect->m_y);
        // y -= outBoundRect->m_y;

        const INT count = gdiPath.GetPointCount();
        if (count > 0) {
            std::vector<Gdiplus::PointF> points(static_cast<size_t>(count));
            std::vector<BYTE> types(static_cast<size_t>(count));
            if (gdiPath.GetPathPoints(points.data(), count) == Gdiplus::Ok &&
                gdiPath.GetPathTypes(types.data(), count) == Gdiplus::Ok) {
                for (INT i = 0; i < count;) {
                    const BYTE type = types[static_cast<size_t>(i)];
                    const BYTE baseType = type & 0x07;
                    auto pointAt = [&](INT index) {
                        const auto& p = points[static_cast<size_t>(index)];
                        return wxPoint2DDouble(x + p.X * sx, ybase + yofs + p.Y * sy);
                    };
                    if (baseType == Gdiplus::PathPointTypeStart) {
                        path.MoveToPoint(pointAt(i));
                        ++i;
                    } else if (baseType == Gdiplus::PathPointTypeLine) {
                        path.AddLineToPoint(pointAt(i));
                        if (type & Gdiplus::PathPointTypeCloseSubpath)
                            path.CloseSubpath();
                        ++i;
                    } else if (baseType == Gdiplus::PathPointTypeBezier3 && i + 2 < count) {
                        path.AddCurveToPoint(pointAt(i), pointAt(i + 1), pointAt(i + 2));
                        if (types[static_cast<size_t>(i + 2)] & Gdiplus::PathPointTypeCloseSubpath)
                            path.CloseSubpath();
                        i += 3;
                    } else {
                        ++i;
                    }
                }
            }
        }
    }

#elif defined(__WXOSX__)

    CGMutablePathRef cgPath = TextToPathOSX(text, pathFont);
    if (cgPath) {
        CGRect bounds = CGPathGetBoundingBox(cgPath);
        //  The y origin is flipped (i.e. bottom is positive), and
        //  converted with the baseline to be y=0
        outBoundRect->m_x = bounds.origin.x;
        outBoundRect->m_y = -(bounds.size.height + bounds.origin.y);  // -ascent
        outBoundRect->m_width = bounds.size.width;
        outBoundRect->m_height = bounds.size.height;
        CTFontRef ctFont = pathFont.OSXGetCTFont();
        const double scale = targetDpiY / 72.0;
        //const double ascent = ctFont ? CTFontGetAscent(ctFont) * scale : 0.0;
        CGPathToMyPathData data{ &path, x, ybase, scale, {} };
        CGPathApply(cgPath, &data, AppendCGPathElement);
        CGPathRelease(cgPath);
    }

#elif defined(__WXGTK__)

    cairo_t* cr = static_cast<cairo_t*>(tgc->GetNativeContext());
    if (cr)
    {
        cairo_path_t* oldPath = cairo_copy_path(cr);
        cairo_save(cr);
        TextToPathGTK(cr, text, pathFont, fontsize * targetDpiX / 72.0);
        double extX1, extY1, extX2, extY2;
        cairo_fill_extents(cr, &extX1, &extY1, &extX2, &extY2);
        outBoundRect->m_x = extX1;
        outBoundRect->m_y = extY1;
        outBoundRect->m_width = extX2 - extX1;
        outBoundRect->m_height = extY2 - extY1;
        //cairo_font_extents_t fontExtents;
        //cairo_font_extents(cr, &fontExtents);
        cairo_path_t* cairoPath = cairo_copy_path(cr);
        if (cairoPath && cairoPath->status == CAIRO_STATUS_SUCCESS) {
            const double yScale = targetDpiY / targetDpiX;
            //const double baselineY = y + fontExtents.ascent * yScale;
            const double baselineY = ybase;
            for (int i = 0; i < cairoPath->num_data;) {
                const cairo_path_data_t* item = &cairoPath->data[i];
                const cairo_path_data_type_t type = item->header.type;
                const int length = item->header.length;
                if (type == CAIRO_PATH_MOVE_TO && length >= 2) {
                    const auto& p = cairoPath->data[i + 1].point;
                    path.MoveToPoint({ x + p.x, baselineY + p.y * yScale });
                } else if (type == CAIRO_PATH_LINE_TO && length >= 2) {
                    const auto& p = cairoPath->data[i + 1].point;
                    path.AddLineToPoint({ x + p.x, baselineY + p.y * yScale });
                } else if (type == CAIRO_PATH_CURVE_TO && length >= 4) {
                    const auto& c1 = cairoPath->data[i + 1].point;
                    const auto& c2 = cairoPath->data[i + 2].point;
                    const auto& p = cairoPath->data[i + 3].point;
                    path.AddCurveToPoint({ x + c1.x, baselineY + c1.y * yScale },
                        { x + c2.x, baselineY + c2.y * yScale },
                        { x + p.x, baselineY + p.y * yScale });
                } else if (type == CAIRO_PATH_CLOSE_PATH) {
                    path.CloseSubpath();
                }
                i += std::max(1, length);
            }
        }
        if (cairoPath) cairo_path_destroy(cairoPath);
        cairo_restore(cr);
        cairo_new_path(cr);
        if (oldPath && oldPath->status == CAIRO_STATUS_SUCCESS)
            cairo_append_path(cr, oldPath);
        if (oldPath) cairo_path_destroy(oldPath);
    }
#endif

    if (tgc && tgc != gc) {
        delete tgc;
    }
    return path;
}

//  Get the native font path
wxString MyGraphicsContext::GetNativeFontFilePath(const wxFont& font)
{
    wxString path = wxEmptyString;
    
#if defined(__WXOSX__)
    //  Access the Core Text Font Reference
    CTFontRef ctFont = (CTFontRef)font.OSXGetCTFont();
    if (ctFont) {
        //  Query Core Text for the Font Descriptor and its File URL
        CTFontDescriptorRef descriptor = CTFontCopyFontDescriptor(ctFont);
        CFURLRef url = (CFURLRef)CTFontDescriptorCopyAttribute(descriptor, kCTFontURLAttribute);

        if (url) {
            UInt8 buffer[PATH_MAX];
            if (CFURLGetFileSystemRepresentation(url, true, buffer, sizeof(buffer))) {
                path = wxString::FromUTF8((const char*)buffer);
            }
            CFRelease(url);
        }
        CFRelease(descriptor);
    }
#endif

    return path;
}

//  Solve ax^3 + bx^2 + cx + d = 0.  Three real roots are returned in roots;
//  for one real root, roots[0] is the real root and roots[1]/[2] are the real
//  and imaginary parts of a conjugate pair.
static int SolveCubicEquation(double a, double b, double c, double d, double roots[3])
{
    if (std::abs(a) < 1e-14)
        return 0;

    const double p = c / (a * 3.0) - b * b / (a * a * 9.0);
    const double h = -d / (a * 2.0) - b * b * b / (a * a * a * 27.0)
        + b * c / (a * a * 6.0);
    const double k = h * h + p * p * p;
    const double w = b / (-3.0 * a);

    if (k > 1e-14) {
        const double m = std::cbrt(h + std::sqrt(k));
        const double n = std::cbrt(h - std::sqrt(k));
        roots[0] = w + m + n;
        roots[1] = w - (m + n) * 0.5;
        roots[2] = 0.86602540378443859659 * (m - n);
        return 1;
    }

    const double r = std::pow(std::abs(h * h - k), 1.0 / 6.0);
    const double th = std::atan2(std::sqrt(std::max(0.0, -k)), h) / 3.0;
    const double cs = std::cos(th);
    const double sn = std::sqrt(3.0) * std::sin(th);
    roots[0] = w + 2.0 * r * cs;
    roots[1] = w + r * (-cs + sn);
    roots[2] = w + r * (-cs - sn);
    return 3;
}

//  Get the crossing points of a path and a line segment.
//  The return value is n+t, where n is the path command index and t is the
//  parameter position within that element.  -1 is returned when no crossing exists.
double MyGraphicsPath::CrossLineSegmentWithStartPoint(const wxPoint2DDouble &spoint,
    const wxPoint2DDouble &epoint, wxPoint2DDouble **crossPoints, int *count) const
{
    if (count)
        *count = 0;

    const MyPathCommandList *clist = std::get_if<MyPathCommandList>(&content);
    if (!clist)
        return -1.0;

    std::vector<wxPoint2DDouble> crossings;
    double retval = -1.0;
    wxPoint2DDouble p0(0.0, 0.0);
    wxPoint2DDouble moveToPoint(0.0, 0.0);
    bool haveP0 = false;
    bool haveMove = false;

    auto addCrossing = [&](double segmentT, double lineT,
                           const wxPoint2DDouble &point, int index) {
        if (lineT < -1e-12 || lineT > 1.0 + 1e-12)
            return;
        if (segmentT < -1e-12 || segmentT > 1.0 + 1e-12)
            return;
        if (retval < 0.0)
            retval = static_cast<double>(index) + std::clamp(segmentT, 0.0, 1.0);
        crossings.push_back(point);
    };

    for (int i = 0; i < static_cast<int>(clist->size()); ++i) {
        const MyPathCommand &c = (*clist)[i];

        if (c.type == MyPathCommand::Type::MoveTo) {
            p0 = c.point;
            moveToPoint = c.point;
            haveP0 = true;
            haveMove = true;
        } else if (c.type == MyPathCommand::Type::Close) {
            if (haveP0 && haveMove) {
                const wxPoint2DDouble p1 = moveToPoint;
                const double dx = p1.m_x - p0.m_x;
                const double dy = p1.m_y - p0.m_y;
                const double d1x = spoint.m_x - p0.m_x;
                const double d1y = spoint.m_y - p0.m_y;
                const double a12 = spoint.m_x - epoint.m_x;
                const double a22 = spoint.m_y - epoint.m_y;
                const double det = dx * a22 - a12 * dy;
                if (std::abs(det) > 1e-14) {
                    const double s = (a22 * d1x - a12 * d1y) / det;
                    const double t = (-dy * d1x + dx * d1y) / det;
                    if (s >= -1e-12 && s <= 1.0 + 1e-12 &&
                        t >= -1e-12 && t <= 1.0 + 1e-12) {
                        addCrossing(s, t, wxPoint2DDouble(
                            spoint.m_x + t * (epoint.m_x - spoint.m_x),
                            spoint.m_y + t * (epoint.m_y - spoint.m_y)), i);
                    }
                }
            }
            p0 = wxPoint2DDouble(0.0, 0.0);
            moveToPoint = wxPoint2DDouble(0.0, 0.0);
            haveP0 = false;
            haveMove = false;
        } else if (c.type == MyPathCommand::Type::LineTo) {
            if (haveP0) {
                const wxPoint2DDouble p1 = c.point;
                const double dx = p1.m_x - p0.m_x;
                const double dy = p1.m_y - p0.m_y;
                const double d1x = spoint.m_x - p0.m_x;
                const double d1y = spoint.m_y - p0.m_y;
                const double a12 = spoint.m_x - epoint.m_x;
                const double a22 = spoint.m_y - epoint.m_y;
                const double det = dx * a22 - a12 * dy;
                if (std::abs(det) > 1e-14) {
                    const double s = (a22 * d1x - a12 * d1y) / det;
                    const double t = (-dy * d1x + dx * d1y) / det;
                    if (s >= -1e-12 && s <= 1.0 + 1e-12 &&
                        t >= -1e-12 && t <= 1.0 + 1e-12) {
                        addCrossing(s, t, wxPoint2DDouble(
                            spoint.m_x + t * (epoint.m_x - spoint.m_x),
                            spoint.m_y + t * (epoint.m_y - spoint.m_y)), i);
                    }
                }
                p0 = p1;
            }
        } else if (c.type == MyPathCommand::Type::CurveTo) {
            if (haveP0) {
                const wxPoint2DDouble p1 = c.cpoint1;
                const wxPoint2DDouble p2 = c.cpoint2;
                const wxPoint2DDouble p3 = c.point;

                const double a = epoint.m_y - spoint.m_y;
                const double b = spoint.m_x - epoint.m_x;
                const double cc = spoint.m_y * epoint.m_x - spoint.m_x * epoint.m_y;
                const double a3 = a * (-p0.m_x + 3 * p1.m_x - 3 * p2.m_x + p3.m_x)
                    + b * (-p0.m_y + 3 * p1.m_y - 3 * p2.m_y + p3.m_y);
                const double b3 = 3 * a * (p0.m_x - 2 * p1.m_x + p2.m_x)
                    + 3 * b * (p0.m_y - 2 * p1.m_y + p2.m_y);
                const double c3 = 3 * a * (-p0.m_x + p1.m_x)
                    + 3 * b * (-p0.m_y + p1.m_y);
                const double d3 = cc + a * p0.m_x + b * p0.m_y;

                double roots[3];
                int n = 0;
                if (std::abs(a3) > 1e-10) {
                    const int result = SolveCubicEquation(a3, b3, c3, d3, roots);
                    n = (result == 3 ? 3 : 1);
                    if (result == 1) n = 1;
                } else if (std::abs(b3) > 1e-10) {
                    const double discriminant = c3 * c3 - 4.0 * b3 * d3;
                    if (discriminant >= 0.0) {
                        const double s = std::sqrt(discriminant);
                        roots[n++] = (-c3 + s) / (2.0 * b3);
                        roots[n++] = (-c3 - s) / (2.0 * b3);
                    }
                } else if (std::abs(c3) > 1e-10) {
                    roots[n++] = -d3 / c3;
                }

                const bool useY = std::abs(epoint.m_y - spoint.m_y) >=
                                  std::abs(epoint.m_x - spoint.m_x);
                for (int j = 0; j < n; ++j) {
                    const double t = roots[j];
                    if (t < -1e-12 || t > 1.0 + 1e-12)
                        continue;

                    wxPoint2DDouble point;
                    double lineT;
                    const double s = 1.0 - t;
                    if (useY) {
                        point.m_y = p0.m_y * s * s * s + 3 * p1.m_y * s * s * t
                            + 3 * p2.m_y * s * t * t + p3.m_y * t * t * t;
                        if (std::abs(epoint.m_y - spoint.m_y) > 1e-14)
                            lineT = (point.m_y - spoint.m_y) /
                                    (epoint.m_y - spoint.m_y);
                        else
                            continue;
                        point.m_x = spoint.m_x + lineT * (epoint.m_x - spoint.m_x);
                    } else {
                        point.m_x = p0.m_x * s * s * s + 3 * p1.m_x * s * s * t
                            + 3 * p2.m_x * s * t * t + p3.m_x * t * t * t;
                        if (std::abs(epoint.m_x - spoint.m_x) > 1e-14)
                            lineT = (point.m_x - spoint.m_x) /
                                    (epoint.m_x - spoint.m_x);
                        else
                            continue;
                        point.m_y = spoint.m_y + lineT * (epoint.m_y - spoint.m_y);
                    }
                    addCrossing(t, lineT, point, i);
                }
                p0 = p3;
            }
        }
    }

    //  The path is implicitly closed by a final segment back to its subpath start.
    if (haveP0 && haveMove) {
        const wxPoint2DDouble p1 = moveToPoint;
        const double dx = p1.m_x - p0.m_x;
        const double dy = p1.m_y - p0.m_y;
        const double d1x = spoint.m_x - p0.m_x;
        const double d1y = spoint.m_y - p0.m_y;
        const double a12 = spoint.m_x - epoint.m_x;
        const double a22 = spoint.m_y - epoint.m_y;
        const double det = dx * a22 - a12 * dy;
        if (std::abs(det) > 1e-14) {
            const double s = (a22 * d1x - a12 * d1y) / det;
            const double t = (-dy * d1x + dx * d1y) / det;
            if (s >= -1e-12 && s <= 1.0 + 1e-12 &&
                t >= -1e-12 && t <= 1.0 + 1e-12) {
                addCrossing(s, t, wxPoint2DDouble(
                    spoint.m_x + t * (epoint.m_x - spoint.m_x),
                    spoint.m_y + t * (epoint.m_y - spoint.m_y)),
                    static_cast<int>(clist->size()));
            }
        }
    }

    if (crossPoints && count) {
        *count = static_cast<int>(crossings.size());
        if (crossings.empty()) {
            *crossPoints = nullptr;
        } else {
            *crossPoints = new wxPoint2DDouble[crossings.size()];
            std::copy(crossings.begin(), crossings.end(), *crossPoints);
        }
    }
    return retval;
}

bool MyGraphicsPath::PointInPath(const wxPoint2DDouble &pt) const
{
    if (const wxGraphicsPath *path = std::get_if<wxGraphicsPath>(&content))
        return path->Contains(pt);

    const MyPathCommandList *clist = std::get_if<MyPathCommandList>(&content);
    if (!clist || clist->empty())
        return false;

    const wxRect2DDouble box = CalcBox();
    if (!box.Contains(pt))
        return false;

    const wxPoint2DDouble endpoint(box.m_x + box.m_width + 1.0,
                                   pt.m_y);
    wxPoint2DDouble *crossings = nullptr;
    int crossingCount = 0;
    CrossLineSegmentWithStartPoint(pt, endpoint, &crossings, &crossingCount);

    //  Remove duplicate intersections at shared vertices.
    int uniqueCount = 0;
    for (int i = 0; i < crossingCount; ++i) {
        bool duplicate = false;
        for (int j = 0; j < i; ++j) {
            if (std::abs(crossings[i].m_x - crossings[j].m_x) < 1e-7 &&
                std::abs(crossings[i].m_y - crossings[j].m_y) < 1e-7) {
                duplicate = true;
                break;
            }
        }
        if (!duplicate)
            ++uniqueCount;
    }
    delete[] crossings;
    return (uniqueCount & 1) != 0;
}
