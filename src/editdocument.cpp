#include "editdocument.h"
#include <QPainter>
#include <QTransform>
#include <QUndoCommand>
#include <cmath>
#include <functional>

// swaps between two complete snapshots of the layers
class SnapshotCommand : public QUndoCommand
{
    EditDocument *m_doc;
    EditState m_before;
    EditState m_after;

public:
    SnapshotCommand(EditDocument *doc, const QString &text, EditState before, EditState after)
        : QUndoCommand(text), m_doc(doc), m_before(std::move(before)), m_after(std::move(after)) {}

    void undo() override { m_doc->setState(m_before); }
    void redo() override { m_doc->setState(m_after); }
};

EditDocument::EditDocument(const QImage &base, QObject *parent)
    : QObject(parent)
{
    m_state.base = base.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    m_undo.setUndoLimit(100);
}

void EditDocument::setState(const EditState &state)
{
    m_state = state;
    emit changed();
}

void EditDocument::push(const QString &text, EditState next)
{
    // push() runs redo() right away, which applies the new state
    m_undo.push(new SnapshotCommand(this, text, m_state, std::move(next)));
}

void EditDocument::addAnnotation(const Annotation &annotation)
{
    EditState next = m_state;
    next.annotations.append(annotation);
    push(annotation.kind == Annotation::Arrow ? tr("Arrow") : tr("Marker"), std::move(next));
}

void EditDocument::clearAnnotations()
{
    if (m_state.annotations.isEmpty()) return;
    EditState next = m_state;
    next.annotations.clear();
    push(tr("Clear annotations"), std::move(next));
}

QRectF EditDocument::mapRect(Transform kind, const QRectF &c, const QSize &size)
{
    const double W = size.width();
    const double H = size.height();
    switch (kind) {
    case Transform::RotateCW:  return QRectF(H - (c.y() + c.height()), c.x(), c.height(), c.width());
    case Transform::RotateCCW: return QRectF(c.y(), W - (c.x() + c.width()), c.height(), c.width());
    case Transform::FlipH:     return QRectF(W - (c.x() + c.width()), c.y(), c.width(), c.height());
    case Transform::FlipV:     return QRectF(c.x(), H - (c.y() + c.height()), c.width(), c.height());
    }
    return c;
}

void EditDocument::transform(Transform kind)
{
    const double W = m_state.base.width();
    const double H = m_state.base.height();
    EditState next;
    std::function<QPointF(QPointF)> f;
    QString text;
    switch (kind) {
    case Transform::RotateCW:
        next.base = m_state.base.transformed(QTransform().rotate(90));
        f = [=](QPointF p) { return QPointF(H - p.y(), p.x()); };
        text = tr("Rotate right");
        break;
    case Transform::RotateCCW:
        next.base = m_state.base.transformed(QTransform().rotate(-90));
        f = [=](QPointF p) { return QPointF(p.y(), W - p.x()); };
        text = tr("Rotate left");
        break;
    case Transform::FlipH:
        next.base = m_state.base.flipped(Qt::Horizontal);
        f = [=](QPointF p) { return QPointF(W - p.x(), p.y()); };
        text = tr("Flip horizontal");
        break;
    case Transform::FlipV:
        next.base = m_state.base.flipped(Qt::Vertical);
        f = [=](QPointF p) { return QPointF(p.x(), H - p.y()); };
        text = tr("Flip vertical");
        break;
    }
    // the annotation layer travels with the pixels
    next.annotations = m_state.annotations;
    for (auto &a : next.annotations) {
        a.a = f(a.a);
        a.b = f(a.b);
    }
    push(text, std::move(next));
}

void EditDocument::crop(const QRect &selection, int outWidth)
{
    const QRect sel = selection.intersected(m_state.base.rect());
    if (sel.isEmpty() || outWidth < 1) return;
    const int outHeight = std::max(1, int(std::lround(double(sel.height()) * outWidth / sel.width())));
    const double k = double(outWidth) / sel.width();

    EditState next;
    next.base = m_state.base.copy(sel);
    if (outWidth != sel.width() || outHeight != sel.height()) {
        next.base = next.base.scaled(outWidth, outHeight, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    }
    next.annotations = m_state.annotations;
    for (auto &a : next.annotations) {
        a.a = (a.a - sel.topLeft()) * k;
        a.b = (a.b - sel.topLeft()) * k;
        a.width *= k;
    }
    push(tr("Crop / scale"), std::move(next));
}

QImage EditDocument::flatten(bool opaque) const
{
    QImage out(m_state.base.size(), QImage::Format_ARGB32_Premultiplied);
    out.fill(opaque ? Qt::white : Qt::transparent);
    QPainter p(&out);
    p.drawImage(0, 0, m_state.base);
    p.setRenderHint(QPainter::Antialiasing);
    paintAnnotations(p, m_state.annotations);
    p.end();
    return out;
}

void EditDocument::paintAnnotations(QPainter &painter, const QVector<Annotation> &annotations)
{
    painter.setRenderHint(QPainter::Antialiasing);
    for (const auto &ann : annotations) {
        painter.save();
        const QPointF a = ann.a;
        const QPointF b = ann.b;
        if (ann.kind == Annotation::Marker) {
            painter.setOpacity(0.4);
            painter.setCompositionMode(QPainter::CompositionMode_Multiply);
            painter.setPen(QPen(ann.color, ann.width, Qt::SolidLine, Qt::FlatCap));
            painter.drawLine(a, b);
        } else {
            const double len = std::hypot(b.x() - a.x(), b.y() - a.y());
            if (len > 0) {
                const double ux = (b.x() - a.x()) / len;
                const double uy = (b.y() - a.y()) / len;
                const double head = std::min(ann.width * 4.5, len);
                painter.setPen(QPen(ann.color, ann.width, Qt::SolidLine, Qt::RoundCap));
                painter.drawLine(a, QPointF(b.x() - ux * head * 0.8, b.y() - uy * head * 0.8));
                QPolygonF tip;
                tip << b
                    << QPointF(b.x() - ux * head - uy * head * 0.45, b.y() - uy * head + ux * head * 0.45)
                    << QPointF(b.x() - ux * head + uy * head * 0.45, b.y() - uy * head - ux * head * 0.45);
                painter.setPen(Qt::NoPen);
                painter.setBrush(ann.color);
                painter.drawPolygon(tip);
            }
        }
        painter.restore();
    }
}
