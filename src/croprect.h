#ifndef CROPRECT_H
#define CROPRECT_H

#include <QRectF>

// geometry helpers for the crop selection (all values in image coordinates)
namespace CropRect {

enum class Handle { Move, N, S, E, W, NW, NE, SW, SE };

constexpr double MinSize = 8;

// keeps the rect inside the image, shrinking it if needed
QRectF fitRect(const QRectF &r, double W, double H);

// drags a handle by (dx, dy). aspect <= 0 means free
QRectF resizeRect(const QRectF &start, Handle handle, double dx, double dy,
                  double W, double H, double aspect);

}

#endif // CROPRECT_H
