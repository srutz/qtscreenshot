#ifndef EDITDOCUMENT_H
#define EDITDOCUMENT_H

#include <QColor>
#include <QImage>
#include <QObject>
#include <QPointF>
#include <QUndoStack>
#include <QVector>

class QPainter;

// one arrow or highlight marker, in image coordinates
struct Annotation {
    enum Kind { Arrow, Marker };
    Kind kind = Arrow;
    QPointF a;
    QPointF b;
    QColor color;
    double width = 3;
};

/*
 * Everything that makes up the edited picture, as layers:
 *   - base layer:       the pixels
 *   - annotation layer: arrows and markers, kept as vectors above the base
 * An EditState is a complete snapshot of those layers. QImage is copy-on-write,
 * so snapshots that only touch the annotations share the base pixels.
 */
struct EditState {
    QImage base;
    QVector<Annotation> annotations;
};

/*
 * The document. All mutations go through the undo stack as snapshot commands,
 * so every edit (rotate, crop, new arrow, clear...) is undoable and redoable.
 */
class EditDocument : public QObject
{
    Q_OBJECT

public:
    enum class Transform { RotateCW, RotateCCW, FlipH, FlipV };

    explicit EditDocument(const QImage &base, QObject *parent = nullptr);

    const EditState &state() const { return m_state; }
    QSize size() const { return m_state.base.size(); }
    QUndoStack *undoStack() { return &m_undo; }

    void addAnnotation(const Annotation &annotation);
    void clearAnnotations();
    void transform(Transform kind);
    // bakes the selection (image coordinates) into the base layer, scaled to outWidth
    void crop(const QRect &selection, int outWidth);

    // base and annotation layers merged. opaque fills the background white
    QImage flatten(bool opaque = false) const;

    // maps a selection rect the same way transform() maps the pixels
    static QRectF mapRect(Transform kind, const QRectF &r, const QSize &imageSize);
    static void paintAnnotations(QPainter &painter, const QVector<Annotation> &annotations);

signals:
    // the layers changed (edit, undo or redo)
    void changed();

private:
    friend class SnapshotCommand;

    void setState(const EditState &state);
    void push(const QString &text, EditState next);

    EditState m_state;
    QUndoStack m_undo;
};

#endif // EDITDOCUMENT_H
