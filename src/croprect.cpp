#include "croprect.h"
#include <algorithm>

using namespace std;

namespace CropRect {

QRectF fitRect(const QRectF &r, double W, double H)
{
    const double w = clamp(r.width(), MinSize, W);
    const double h = clamp(r.height(), MinSize, H);
    return QRectF(clamp(r.x(), 0.0, W - w), clamp(r.y(), 0.0, H - h), w, h);
}

QRectF resizeRect(const QRectF &start, Handle handle, double dx, double dy,
                  double W, double H, double aspect)
{
    if (handle == Handle::Move) {
        return fitRect(start.translated(dx, dy), W, H);
    }
    const bool hasW = handle == Handle::W || handle == Handle::NW || handle == Handle::SW;
    const bool hasE = handle == Handle::E || handle == Handle::NE || handle == Handle::SE;
    const bool hasN = handle == Handle::N || handle == Handle::NW || handle == Handle::NE;
    const bool hasS = handle == Handle::S || handle == Handle::SW || handle == Handle::SE;

    double l = start.left();
    double t = start.top();
    double r = start.right();
    double b = start.bottom();
    if (hasW) l = min(max(l + dx, 0.0), r - MinSize);
    if (hasE) r = max(min(r + dx, W), l + MinSize);
    if (hasN) t = min(max(t + dy, 0.0), b - MinSize);
    if (hasS) b = max(min(b + dy, H), t + MinSize);
    if (aspect <= 0) return QRectF(l, t, r - l, b - t);

    const bool corner = (hasW || hasE) && (hasN || hasS);
    const bool horizontal = (hasW || hasE) && !corner;
    const bool vertical = (hasN || hasS) && !corner;
    // width drives unless a pure n/s edge is dragged
    double w = r - l;
    double h = b - t;
    if (vertical) w = h * aspect;
    else h = w / aspect;

    // largest size that still fits from the anchor
    const double anchorX = hasW ? start.right() : hasE ? start.left() : start.center().x();
    const double anchorY = hasN ? start.bottom() : hasS ? start.top() : start.center().y();
    const double maxW = (horizontal || corner)
        ? (hasW ? anchorX : W - anchorX)
        : 2 * min(anchorX, W - anchorX);
    const double maxH = (vertical || corner)
        ? (hasN ? anchorY : H - anchorY)
        : 2 * min(anchorY, H - anchorY);
    const double k = min({1.0, maxW / w, maxH / h});
    w *= k;
    h *= k;
    const double x = hasW ? anchorX - w : hasE ? anchorX : anchorX - w / 2;
    const double y = hasN ? anchorY - h : hasS ? anchorY : anchorY - h / 2;
    return QRectF(x, y, w, h);
}

}
