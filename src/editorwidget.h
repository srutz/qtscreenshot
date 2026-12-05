#ifndef EDITORWIDGET_H
#define EDITORWIDGET_H

#include "editcanvas.h"
#include "editdocument.h"
#include <QWidget>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <memory>

/*
 * In-place editor for one image: crop / scale, rotate, flip, arrows, markers,
 * with undo and redo. It is a plain widget that the gallery shows instead of
 * its image area. Cancel (or Esc) rolls the document back to how it was when
 * editing started. Done leaves the result in the document, the owner reads it
 * with document()->flatten(). Either way finished() is emitted.
 */
class EditorWidget : public QWidget
{
    Q_OBJECT

public:
    explicit EditorWidget(std::shared_ptr<EditDocument> doc, QWidget *parent = nullptr);

    EditDocument *document() const { return m_doc.get(); }

    void accept(); // keep the edits
    void reject(); // roll back to the state at construction

signals:
    void finished(bool accepted);

private:
    void updateInfo();
    void applyCrop();

    std::shared_ptr<EditDocument> m_doc;
    int m_openIndex;
    EditCanvas *m_canvas;
    QPushButton *m_undoButton;
    QPushButton *m_redoButton;
    QPushButton *m_clearButton;
    QPushButton *m_cropButton;
    QSpinBox *m_widthBox;
    QLabel *m_info;
};

#endif // EDITORWIDGET_H
