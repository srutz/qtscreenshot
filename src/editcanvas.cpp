#include "editcanvas.h"
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <algorithm>
#include <cmath>

using CropRect::Handle;

static constexpr double HandleRadius = 7;
static constexpr double HitRadius = 11;

EditCanvas::EditCanvas(EditDocument *doc, QWidget *parent)
    : QWidget(parent), m_doc(doc)
{
    setMouseTracking(true);
    setMinimumSize(240, 160);
    m_selection = QRectF(QPointF(0, 0), QSizeF(doc->size()));
    // any change of the layers (edit, undo, redo) resets the selection to the whole image
    connect(doc, &EditDocument::changed, this, [this] {
        m_draft.reset();
        m_drag.reset();
        setSelection(QRectF(QPointF(0, 0), QSizeF(m_doc->size())));
    });
}

double EditCanvas::scale() const
{
    const QSize s = m_doc->size();
    if (s.isEmpty()) return 1;
    return std::min({(width() - 32.0) / s.width(), (height() - 32.0) / s.height(), 1.0});
}

QRectF EditCanvas::imageRect() const
{
    const double k = std::max(scale(), 0.01);
    const QSizeF s(std::max(1.0, std::floor(m_doc->size().width() * k)),
                   std::max(1.0, std::floor(m_doc->size().height() * k)));
    return QRectF(QPointF((width() - s.width()) / 2, (height() - s.height()) / 2).toPoint(), s);
}

QPointF EditCanvas::toImage(const QPointF &p) const
{
    const QRectF r = imageRect();
    return QPointF((p.x() - r.left()) / r.width() * m_doc->size().width(),
                   (p.y() - r.top()) / r.height() * m_doc->size().height());
}

QPointF EditCanvas::toWidget(const QPointF &p) const
{
    const QRectF r = imageRect();
    return QPointF(r.left() + p.x() / m_doc->size().width() * r.width(),
                   r.top() + p.y() / m_doc->size().height() * r.height());
}

QRectF EditCanvas::selectionWidgetRect() const
{
    return QRectF(toWidget(m_selection.topLeft()), toWidget(m_selection.bottomRight()));
}

QRect EditCanvas::selection() const
{
    return QRect(std::lround(m_selection.x()), std::lround(m_selection.y()),
                 std::lround(m_selection.width()), std::lround(m_selection.height()));
}

bool EditCanvas::hasSelection() const
{
    return selection().size() != m_doc->size();
}

void EditCanvas::resetSelection()
{
    setSelection(QRectF(QPointF(0, 0), QSizeF(m_doc->size())));
}

void EditCanvas::setSelection(const QRectF &r)
{
    m_selection = r;
    update();
    emit selectionChanged();
}

void EditCanvas::setTool(Tool tool)
{
    m_tool = tool;
    m_draft.reset();
    m_drag.reset();
    setCursor(tool == Tool::Arrow || tool == Tool::Marker ? Qt::CrossCursor : Qt::ArrowCursor);
    update();
}

void EditCanvas::setAnnotationsVisible(bool visible)
{
    m_annotationsVisible = visible;
    update();
}

void EditCanvas::setAspect(double aspect)
{
    m_aspect = aspect;
    if (aspect <= 0) return;
    // re-fit the current selection around its center to the new ratio
    const QPointF c = m_selection.center();
    double w = m_selection.width();
    double h = w / aspect;
    if (h > m_selection.height()) {
        h = m_selection.height();
        w = h * aspect;
    }
    setSelection(CropRect::fitRect(QRectF(c.x() - w / 2, c.y() - h / 2, w, h),
                                   m_doc->size().width(), m_doc->size().height()));
}

void EditCanvas::transform(EditDocument::Transform kind)
{
    const QRectF mapped = EditDocument::mapRect(kind, m_selection, m_doc->size());
    m_doc->transform(kind); // resets the selection through changed()
    setSelection(mapped);
}

std::optional<Handle> EditCanvas::hitTest(const QPointF &p) const
{
    const QRectF r = selectionWidgetRect();
    const struct { Handle h; QPointF pt; } handles[] = {
        {Handle::NW, r.topLeft()},
        {Handle::N, QPointF(r.center().x(), r.top())},
        {Handle::NE, r.topRight()},
        {Handle::E, QPointF(r.right(), r.center().y())},
        {Handle::SE, r.bottomRight()},
        {Handle::S, QPointF(r.center().x(), r.bottom())},
        {Handle::SW, r.bottomLeft()},
        {Handle::W, QPointF(r.left(), r.center().y())},
    };
    for (const auto &h : handles) {
        if (QLineF(p, h.pt).length() <= HitRadius) return h.h;
    }
    if (r.contains(p)) return Handle::Move;
    return std::nullopt;
}

void EditCanvas::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.fillRect(rect(), QColor("#737373"));
    const QRectF ir = imageRect();

    // checkerboard behind transparent pixels
    QPixmap tile(16, 16);
    tile.fill(QColor(0, 0, 0, 0));
    {
        QPainter t(&tile);
        t.fillRect(0, 0, 16, 16, QColor("#8a8a8a"));
        t.fillRect(0, 0, 8, 8, QColor("#7c7c7c"));
        t.fillRect(8, 8, 8, 8, QColor("#7c7c7c"));
    }
    p.fillRect(ir, QBrush(tile));

    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.drawImage(ir, m_doc->state().base);

    if (m_annotationsVisible) {
        p.save();
        p.setClipRect(ir);
        p.translate(ir.topLeft());
        p.scale(ir.width() / m_doc->size().width(), ir.height() / m_doc->size().height());
        auto anns = m_doc->state().annotations;
        if (m_draft) anns.append(*m_draft);
        EditDocument::paintAnnotations(p, anns);
        p.restore();
    }

    if (m_tool == Tool::Crop) {
        const QRectF sr = selectionWidgetRect();
        QPainterPath dim;
        dim.addRect(ir);
        QPainterPath hole;
        hole.addRect(sr);
        p.setRenderHint(QPainter::Antialiasing);
        p.fillPath(dim.subtracted(hole), QColor(28, 25, 23, 153));
        p.setPen(QPen(Qt::white, 2));
        p.setBrush(Qt::NoBrush);
        p.drawRect(sr);
        const QPointF pts[] = {
            sr.topLeft(), QPointF(sr.center().x(), sr.top()), sr.topRight(),
            QPointF(sr.right(), sr.center().y()), sr.bottomRight(),
            QPointF(sr.center().x(), sr.bottom()), sr.bottomLeft(),
            QPointF(sr.left(), sr.center().y()),
        };
        p.setPen(QPen(Qt::white, 2));
        p.setBrush(Qt::black);
        for (const auto &pt : pts) p.drawEllipse(pt, HandleRadius, HandleRadius);
    }
}

void EditCanvas::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton) return;
    const QPointF pos = event->position();
    if (m_tool == Tool::Arrow || m_tool == Tool::Marker) {
        if (!imageRect().contains(pos)) return;
        const QPointF p = toImage(pos);
        const QSize s = m_doc->size();
        const double base = std::max(s.width(), s.height()) / 250.0;
        Annotation a;
        a.kind = m_tool == Tool::Marker ? Annotation::Marker : Annotation::Arrow;
        a.a = a.b = p;
        a.color = m_color;
        a.width = m_tool == Tool::Marker ? std::max(base * 8, 12.0) : std::max(base, 3.0);
        m_draft = a;
        update();
    } else if (m_tool == Tool::Crop) {
        if (auto h = hitTest(pos)) m_drag = Drag{*h, pos, m_selection};
    }
}

void EditCanvas::mouseMoveEvent(QMouseEvent *event)
{
    const QPointF pos = event->position();
    if (m_draft) {
        m_draft->b = toImage(pos);
        update();
    } else if (m_drag) {
        const QRectF ir = imageRect();
        const QSize s = m_doc->size();
        const double sx = s.width() / ir.width();
        const double sy = s.height() / ir.height();
        setSelection(CropRect::resizeRect(m_drag->rect, m_drag->handle,
                                          (pos.x() - m_drag->start.x()) * sx,
                                          (pos.y() - m_drag->start.y()) * sy,
                                          s.width(), s.height(), m_aspect));
    } else if (m_tool == Tool::Crop) {
        Qt::CursorShape shape = Qt::ArrowCursor;
        if (auto h = hitTest(pos)) {
            switch (*h) {
            case Handle::Move: shape = Qt::SizeAllCursor; break;
            case Handle::N: case Handle::S: shape = Qt::SizeVerCursor; break;
            case Handle::E: case Handle::W: shape = Qt::SizeHorCursor; break;
            case Handle::NW: case Handle::SE: shape = Qt::SizeFDiagCursor; break;
            case Handle::NE: case Handle::SW: shape = Qt::SizeBDiagCursor; break;
            }
        }
        setCursor(shape);
    }
}

void EditCanvas::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton) return;
    m_drag.reset();
    if (m_draft) {
        const Annotation a = *m_draft;
        m_draft.reset();
        if (QLineF(a.a, a.b).length() > 4) m_doc->addAnnotation(a);
        update();
    }
}
