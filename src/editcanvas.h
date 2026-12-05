#ifndef EDITCANVAS_H
#define EDITCANVAS_H

#include "croprect.h"
#include "editdocument.h"
#include <QWidget>
#include <optional>

/*
 * Shows an EditDocument fitted into the widget and lets the user draw
 * arrows / markers or drag a crop selection. Edits are handed to the document,
 * the canvas itself only holds transient state (selection, draft, tool).
 */
class EditCanvas : public QWidget
{
    Q_OBJECT

public:
    enum class Tool { None, Crop, Arrow, Marker };

    explicit EditCanvas(EditDocument *doc, QWidget *parent = nullptr);

    Tool tool() const { return m_tool; }
    void setTool(Tool tool);
    QColor color() const { return m_color; }
    void setColor(const QColor &color) { m_color = color; }
    bool annotationsVisible() const { return m_annotationsVisible; }
    void setAnnotationsVisible(bool visible);
    void setAspect(double aspect); // <= 0 is free

    QRect selection() const; // integer crop rect in image coordinates
    bool hasSelection() const; // differs from the whole image
    void resetSelection();
    void transform(EditDocument::Transform kind); // keeps the selection on the same pixels

signals:
    void selectionChanged();

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    QSize sizeHint() const override { return QSize(640, 420); }

private:
    double scale() const;
    QRectF imageRect() const; // where the image sits in widget coordinates
    QPointF toImage(const QPointF &p) const;
    QPointF toWidget(const QPointF &p) const;
    QRectF selectionWidgetRect() const;
    std::optional<CropRect::Handle> hitTest(const QPointF &p) const;
    void setSelection(const QRectF &r);

    EditDocument *m_doc;
    Tool m_tool = Tool::None;
    QColor m_color = QColor("#dc2626");
    bool m_annotationsVisible = true;
    double m_aspect = 0;
    QRectF m_selection;

    std::optional<Annotation> m_draft;
    struct Drag { CropRect::Handle handle; QPointF start; QRectF rect; };
    std::optional<Drag> m_drag;
};

#endif // EDITCANVAS_H
