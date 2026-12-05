#include "editorwidget.h"
#include <QButtonGroup>
#include <QColorDialog>
#include <QComboBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QKeySequence>
#include <QShortcut>
#include <QVBoxLayout>
#include <cmath>

static QPushButton *makeButton(const QString &text, const QString &tip, bool checkable = false)
{
    auto b = new QPushButton(text);
    b->setToolTip(tip);
    b->setCheckable(checkable);
    b->setAutoDefault(false);
    return b;
}

// compact square button showing a Lucide glyph
static QPushButton *makeIconButton(ushort glyph, const QString &tip, bool checkable = false)
{
    auto b = makeButton(QString(QChar(glyph)), tip, checkable);
    b->setAccessibleName(tip);
    b->setFont(QFont("Lucide", 14));
    b->setFixedSize(32, 30);
    return b;
}

static QFrame *separator()
{
    auto f = new QFrame;
    f->setFrameShape(QFrame::VLine);
    f->setFrameShadow(QFrame::Plain);
    f->setStyleSheet("color: #d4d4d4;");
    return f;
}

static void styleColorButton(QPushButton *button, const QColor &color)
{
    button->setStyleSheet(QString("QPushButton { background-color: %1; border: 1px solid #666; "
                                  "border-radius: 4px; min-width: 28px; max-width: 28px; }")
                              .arg(color.name()));
}

EditorWidget::EditorWidget(std::shared_ptr<EditDocument> document, QWidget *parent)
    : QWidget(parent), m_doc(std::move(document))
{
    setStyleSheet(
        "QPushButton { border: 1px solid #d4d4d4; border-radius: 4px; padding: 0 8px; color: #0f0f0f; }"
        "QPushButton:hover { background-color: #e5e5e5; }"
        "QPushButton:checked { background-color: #cfcfcf; border-color: #a3a3a3; }"
        "QPushButton:disabled { background-color: #f0f0f0; color: #a0a0a0; }"
        "QLabel { color: #0f0f0f; }");
    m_openIndex = m_doc->undoStack()->index();
    m_canvas = new EditCanvas(m_doc.get(), this);
    m_canvas->setTool(EditCanvas::Tool::Crop);

    // --- single toolbar
    auto bar = new QHBoxLayout;
    bar->setSpacing(4);
    auto rotL = makeIconButton(0xea8c,
                               tr("Rotate the image 90° counter-clockwise"));
    auto rotR = makeIconButton(0xea8d,
                               tr("Rotate the image 90° clockwise"));
    auto flipH = makeIconButton(0xea51,
                                tr("Flip the image horizontally (mirror left / right)"));
    auto flipV = makeIconButton(0xea52,
                                tr("Flip the image vertically (mirror top / bottom)"));
    m_undoButton = makeIconButton(0xeaf3,
                                  tr("Undo the last edit (Ctrl+Z)"));
    m_redoButton = makeIconButton(0xea82,
                                  tr("Redo the undone edit (Ctrl+Shift+Z)"));
    for (auto b : {rotL, rotR, flipH, flipV}) bar->addWidget(b);
    bar->addWidget(separator());
    bar->addWidget(m_undoButton);
    bar->addWidget(m_redoButton);
    bar->addWidget(separator());
    auto ratio = new QComboBox;
    ratio->setToolTip(tr("Aspect ratio of the selection"));
    ratio->addItem("Free", 0.0);
    ratio->addItem("1:1", 1.0);
    ratio->addItem("4:3", 4.0 / 3);
    ratio->addItem("3:2", 3.0 / 2);
    ratio->addItem("16:9", 16.0 / 9);
    bar->addWidget(ratio);
    m_widthBox = new QSpinBox;
    m_widthBox->setToolTip(tr("Output width"));
    m_widthBox->setSuffix(" px");
    m_widthBox->setRange(1, 16384);
    bar->addWidget(m_widthBox);
    m_cropButton = makeIconButton(0xe9b4,
                                  tr("Apply crop / scale: bake the selection and output width into the image"));
    bar->addWidget(m_cropButton);
    bar->addWidget(separator());

    auto cropTool = makeIconButton(0xe99b,
                                   tr("Crop / select"), true);
    auto arrowTool = makeIconButton(0xe921, tr("Arrow"), true);
    auto markerTool = makeIconButton(0xea00,
                                     tr("Highlight marker"), true);
    cropTool->setChecked(true);
    auto tools = new QButtonGroup(this);
    tools->setExclusive(false); // so that the active tool can be deselected
    tools->addButton(cropTool, int(EditCanvas::Tool::Crop));
    tools->addButton(arrowTool, int(EditCanvas::Tool::Arrow));
    tools->addButton(markerTool, int(EditCanvas::Tool::Marker));
    for (auto b : {cropTool, arrowTool, markerTool}) bar->addWidget(b);
    auto colorButton = makeButton(QString(), tr("Annotation color"));
    colorButton->setFixedHeight(30);
    styleColorButton(colorButton, m_canvas->color());
    bar->addWidget(colorButton);
    auto hideButton = makeIconButton(0xe9b7, tr("Hide / show the annotation layer"), true);
    m_clearButton = makeIconButton(0xeae5,
                                   tr("Clear annotations"));
    bar->addWidget(hideButton);
    bar->addWidget(m_clearButton);
    bar->addStretch();

    auto cancel = makeIconButton(0xeb15, tr("Cancel: discard the changes made in this window (Esc)"));
    auto done = makeIconButton(0xe954, tr("Done: keep the edited image"));
    bar->addWidget(cancel);
    bar->addWidget(done);

    // --- status line
    m_info = new QLabel;

    auto layout = new QVBoxLayout(this);
    layout->addLayout(bar);
    layout->addWidget(m_canvas, 1);
    layout->addWidget(m_info);

    // --- wiring
    auto doc = m_doc.get();
    using T = EditDocument::Transform;
    connect(rotL, &QPushButton::clicked, this, [=, this] { m_canvas->transform(T::RotateCCW); });
    connect(rotR, &QPushButton::clicked, this, [=, this] { m_canvas->transform(T::RotateCW); });
    connect(flipH, &QPushButton::clicked, this, [=, this] { m_canvas->transform(T::FlipH); });
    connect(flipV, &QPushButton::clicked, this, [=, this] { m_canvas->transform(T::FlipV); });

    auto stack = doc->undoStack();
    connect(m_undoButton, &QPushButton::clicked, stack, &QUndoStack::undo);
    connect(m_redoButton, &QPushButton::clicked, stack, &QUndoStack::redo);
    connect(stack, &QUndoStack::canUndoChanged, m_undoButton, &QPushButton::setEnabled);
    connect(stack, &QUndoStack::canRedoChanged, m_redoButton, &QPushButton::setEnabled);
    m_undoButton->setEnabled(stack->canUndo());
    m_redoButton->setEnabled(stack->canRedo());
    new QShortcut(QKeySequence::Undo, this, [stack] { stack->undo(); });
    new QShortcut(QKeySequence::Redo, this, [stack] { stack->redo(); });
    new QShortcut(QKeySequence(Qt::Key_Escape), this, [this] { reject(); });

    connect(ratio, &QComboBox::currentIndexChanged, this, [=, this](int i) {
        m_canvas->setAspect(ratio->itemData(i).toDouble());
    });
    connect(m_cropButton, &QPushButton::clicked, this, &EditorWidget::applyCrop);
    connect(m_widthBox, &QSpinBox::valueChanged, this, [this] { updateInfo(); });

    connect(tools, &QButtonGroup::idClicked, this, [=, this](int id) {
        const auto t = EditCanvas::Tool(id);
        // clicking the active tool deselects it
        const bool deselect = m_canvas->tool() == t;
        const auto next = deselect ? EditCanvas::Tool::None : t;
        for (auto b : tools->buttons()) b->setChecked(tools->id(b) == int(next));
        m_canvas->setTool(next);
        if (next == EditCanvas::Tool::Arrow) m_canvas->setColor("#dc2626");
        if (next == EditCanvas::Tool::Marker) m_canvas->setColor("#facc15");
        if (next == EditCanvas::Tool::Arrow || next == EditCanvas::Tool::Marker) {
            hideButton->setChecked(false);
            m_canvas->setAnnotationsVisible(true);
        }
        styleColorButton(colorButton, m_canvas->color());
    });
    connect(colorButton, &QPushButton::clicked, this, [=, this] {
        const QColor c = QColorDialog::getColor(m_canvas->color(), this, tr("Annotation color"));
        if (!c.isValid()) return;
        m_canvas->setColor(c);
        styleColorButton(colorButton, c);
    });
    connect(hideButton, &QPushButton::toggled, this, [=, this](bool hidden) {
        m_canvas->setAnnotationsVisible(!hidden);
        hideButton->setText(QString(QChar(hidden ? 0xe9b6 : 0xe9b7)));
        if (hidden && (m_canvas->tool() == EditCanvas::Tool::Arrow || m_canvas->tool() == EditCanvas::Tool::Marker)) {
            for (auto b : tools->buttons()) b->setChecked(tools->id(b) == int(EditCanvas::Tool::Crop));
            m_canvas->setTool(EditCanvas::Tool::Crop);
        }
    });
    connect(m_clearButton, &QPushButton::clicked, doc, &EditDocument::clearAnnotations);

    connect(m_canvas, &EditCanvas::selectionChanged, this, [this] {
        // the output width follows the selection until the user picks another one
        QSignalBlocker block(m_widthBox);
        m_widthBox->setValue(std::max(1, m_canvas->selection().width()));
        updateInfo();
    });
    connect(doc, &EditDocument::changed, this, [this] { updateInfo(); });
    connect(cancel, &QPushButton::clicked, this, &EditorWidget::reject);
    connect(done, &QPushButton::clicked, this, &EditorWidget::accept);

    QSignalBlocker block(m_widthBox);
    m_widthBox->setValue(doc->size().width());
    updateInfo();
    m_canvas->setFocus();
}

void EditorWidget::updateInfo()
{
    const QRect sel = m_canvas->selection();
    const QSize img = m_doc->size();
    const int outW = m_widthBox->value();
    const int outH = sel.width() ? int(std::lround(double(sel.height()) * outW / sel.width())) : 0;
    m_info->setText(tr("%1×%2 · selection %3×%4 · output %5×%6")
                        .arg(img.width()).arg(img.height())
                        .arg(sel.width()).arg(sel.height())
                        .arg(outW).arg(outH));
    m_cropButton->setEnabled(m_canvas->hasSelection() || outW != sel.width());
    m_clearButton->setEnabled(!m_doc->state().annotations.isEmpty());
}

void EditorWidget::applyCrop()
{
    m_doc->crop(m_canvas->selection(), m_widthBox->value());
}

void EditorWidget::accept()
{
    // a pending selection / output width counts, like it does on export
    if (m_cropButton->isEnabled()) applyCrop();
    emit finished(true);
}

void EditorWidget::reject()
{
    m_doc->undoStack()->setIndex(m_openIndex);
    emit finished(false);
}
