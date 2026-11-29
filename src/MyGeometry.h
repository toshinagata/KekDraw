#pragma once

#include <wx/wx.h>
#include <wx/geometry.h>
#include <wx/graphics.h>
#include <vector>
#include <array>
#include <string>
#include <optional>
#include <utility>
#include <cfloat>

// ============================================================================
// MyPoint2D クラスの宣言
// ============================================================================
class MyPoint2D : public wxPoint2DDouble {
public:
    // 親クラス (wxPoint2DDouble) のコンストラクタを継承
    using wxPoint2DDouble::wxPoint2DDouble;
    // 基底クラスを受け取るコンストラクタ
    MyPoint2D(const wxPoint2DDouble& base) : wxPoint2DDouble(base) {}

    // 線分の区間を表す型 [start, end]
    using Segment = std::pair<double, double>;

    // メンバ関数
    // 点が多角形に含まれているかどうかをテスト
    bool IsContainedInPolygon(const std::vector<MyPoint2D>& points, wxPolygonFillMode rule = wxODDEVEN_RULE) const;
    // 点から線分への最短距離を計算
    // t != nullptr ならば最短距離を与える点の位置を返す (0:p1, 1:p2)
    double DistanceFromPointToLineSegment(const MyPoint2D& p1, const MyPoint2D& p2, double *t = nullptr) const;
    // 自身の座標を文字列 "(x,y)" に変換する
    std::string ToString() const;

    //  有効な座標かどうか
    bool IsValid() const { return m_x != DBL_MAX || m_y != DBL_MAX; }

    // 静的 (static) 関数
    // ポリゴンからグラフィックスパスを生成
    static wxGraphicsPath PathFromPolygon(wxGraphicsContext* gc, const std::vector<MyPoint2D>& points);
    // 2つの線分の交点係数 (s, t) を計算する。平行または重なる場合は std::nullopt (None) を返す
    static std::optional<std::pair<double, double>> CalcCrossingPoint(
        const MyPoint2D& p1, const MyPoint2D& p2, 
        const MyPoint2D& q1, const MyPoint2D& q2
    );
    // 多角形の集合によって線分 p1->p2 をクリッピングする
    // Note: bounds_list is a vector of raw pointers, so the caller must take
    // care about the validity of the pointers.
    static std::vector<Segment> ClipLine(
        const MyPoint2D& p1, const MyPoint2D& p2, 
        const std::vector<Segment>& segments, 
        const std::vector<std::vector<MyPoint2D>*>& bounds_list
    );
    // 文字列 "(x,y)" からオブジェクトを復元する
    static std::optional<MyPoint2D> FromString(const std::string& str);

    // 無効な座標
    static MyPoint2D Invalid;
};

inline double DotProduct(const MyPoint2D &v1, const MyPoint2D &v2) {
    return v1.m_x * v2.m_x + v1.m_y * v2.m_y;
}
inline double CrossProduct(const MyPoint2D &v1, const MyPoint2D &v2) {
    return v1.m_x * v2.m_y - v1.m_y * v2.m_x;
}

// ============================================================================
// MyRect2D クラスの宣言 (MyPoint2D 依存のため後に配置)
// ============================================================================
class MyRect2D : public wxRect2DDouble {
public:
    // 親クラス (wxRect2DDouble) のコンストラクタを継承
    using wxRect2DDouble::wxRect2DDouble;
    // 基底クラスを受け取るコンストラクタ
    MyRect2D(const wxRect2DDouble& base) : wxRect2DDouble(base) {}

    // メンバメソッド
    // 自身の矩形情報を文字列 "(x,y,w,h)" に変換する
    std::string ToString() const;

    // utility method
    // Returns the list of vertices
    inline std::vector<MyPoint2D> ToPolygon() const {
        return { GetLeftTop(), GetRightTop(), GetRightBottom(), GetLeftBottom() };
    }
    MyPoint2D GetTopCentre() const {
        return MyPoint2D{m_x + m_width * 0.5, m_y};
    }
    MyPoint2D GetBottomCentre() const {
        return MyPoint2D{m_x + m_width * 0.5, m_y + m_height};
    }
    MyPoint2D GetMiddleLeft() const {
        return MyPoint2D(m_x, m_y + m_height * 0.5);
    }
    MyPoint2D GetMiddleRight() const {
        return MyPoint2D(m_x + m_width, m_y + m_height * 0.5);
    }
    // 静的 (static) メソッド
    // 文字列 "(x,y,w,h)" からオブジェクトを復元する
    static std::optional<MyRect2D> FromString(const std::string& str);
    // 与えられた点群をすべて内包する最小の矩形を計算する
    // 点群が空の場合は空のオプション(std::nullopt)を返す
    static MyRect2D RectEnclosingPoints(const std::vector<MyPoint2D>& points);
    // 与えられた矩形をすべて内包する最小の矩形を計算する
    // 点群が空の場合は空のオプション(std::nullopt)を返す
    static MyRect2D RectEnclosingRects(const std::vector<MyRect2D>& rects);
};
