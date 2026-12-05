#include "editorwidget.h"
#include <QButtonGroup>
#include <QColorDialog>
#include <QComboBox>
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

// square button showing a Lucide glyph
static QPushButton *makeIconButton(const QString &glyph, const QString &tip)
{
    auto b = makeButton(glyph, tip);
    b->setAccessibleName(tip);
    b->setFont(QFont("Lucide", 14));
    b->setFixedWidth(40);
    return b;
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
        "QPushButton { border: 1px solid #d4d4d4; border-radius: 4px; padding: 6px 10px; color: #0f0f0f; }"
        "QPushButton:hover { background-color: #e5e5e5; }"
        "QPushButton:checked { background-color: #cfcfcf; border-color: #a3a3a3; }"
        "QPushButton:disabled { background-color: #f0f0f0; color: #a0a0a0; }"
        "QLabel { color: #0f0f0f; }");
    m_openIndex = m_doc->undoStack()->index();
    m_canvas = new EditCanvas(m_doc.get(), this);
    m_canvas->setTool(EditCanvas::Tool::Crop);

    // --- toolbar: image
    auto imageRow = new QHBoxLayout;
    // Lucide codepoints: rotate-ccw, rotate-cw, move-horizontal, move-vertical
    auto rotL = makeIconButton(QString::fromUtf8(u8"\uea8c"), tr("Rotate the image 90° counter-clockwise"));
    auto rotR = makeIconButton(QString::fromUtf8(u8"\uea8d"), tr("Rotate the image 90° clockwise"));
    auto flipH = makeIconButton(QString::fromUtf8(u8"\uea51"), tr("Flip the image horizontally (mirror left / right)"));
    auto flipV = makeIconButton(QString::fromUtf8(u8"\uea52"), tr("Flip the image vertically (mirror top / bottom)"));
    // Lucide codepoints: undo, redo
    m_undoButton = makeIconButton(QString::fromUtf8(u8"\ueaf3"), tr("Undo the last edit (Ctrl+Z)"));
    m_redoButton = makeIconButton(QString::fromUtf8(u8"\uea82"), tr("Redo the undone edit (Ctrl+Shift+Z)"));
    for (auto b : {rotL, rotR, flipH, flipV}) imageRow->addWidget(b);
    imageRow->addSpacing(12);
    imageRow->addWidget(m_undoButton);
    imageRow->addWidget(m_redoButton);
    imageRow->addSpacing(12);
    imageRow->addWidget(new QLabel(tr("Ratio")));
    auto ratio = new QComboBox;
    ratio->addItem("Free", 0.0);
    ratio->addItem("1:1", 1.0);
    ratio->addItem("4:3", 4.0 / 3);
    ratio->addItem("3:2", 3.0 / 2);
    ratio->addItem("16:9", 16.0 / 9);
    imageRow->addWidget(ratio);
    imageRow->addWidget(new QLabel(tr("Width")));
    m_widthBox = new QSpinBox;
    m_widthBox->setRange(1, 16384);
    imageRow->addWidget(m_widthBox);
    m_cropButton = makeButton(tr("Apply crop / scale"), tr("Bake the selection and output width into the image"));
    imageRow->addWidget(m_cropButton);
    imageRow->addStretch();

    // --- toolbar: annotation layer
    auto layerRow = new QHBoxLayout;
    layerRow->addWidget(new QLabel(tr("Layer")));
    auto cropTool = makeButton(tr("Crop / select"), tr("Crop / select"), true);
    auto arrowTool = makeButton(tr("Arrow"), tr("Arrow"), true);
    auto markerTool = makeButton(tr("Marker"), tr("Highlight marker"), true);
    cropTool->setChecked(true);
    auto tools = new QButtonGroup(this);
    tools->setExclusive(false); // so that the active tool can be deselected
    tools->addButton(cropTool, int(EditCanvas::Tool::Crop));
    tools->addButton(arrowTool, int(EditCanvas::Tool::Arrow));
    tools->addButton(markerTool, int(EditCanvas::Tool::Marker));
    for (auto b : {cropTool, arrowTool, markerTool}) layerRow->addWidget(b);
    auto colorButton = makeButton(QString(), tr("Annotation color"));
    styleColorButton(colorButton, m_canvas->color());
    layerRow->addWidget(colorButton);
    auto hideButton = makeButton(tr("Hide"), tr("Hide / show the annotation layer"), true);
    m_clearButton = makeButton(tr("Clear"), tr("Clear annotations"));
    layerRow->addWidget(hideButton);
    layerRow->addWidget(m_clearButton);
    layerRow->addStretch();

    // --- footer
    auto footer = new QHBoxLayout;
    m_info = new QLabel;
    footer->addWidget(m_info);
    footer->addStretch();
    auto cancel = makeButton(tr("Cancel"), tr("Discard the changes made in this window"));
    auto done = makeButton(tr("Done"), tr("Keep the edited image"));
    footer->addWidget(cancel);
    footer->addWidget(done);

    auto layout = new QVBoxLayout(this);
    layout->addLayout(imageRow);
    layout->addLayout(layerRow);
    layout->addWidget(m_canvas, 1);
    layout->addLayout(footer);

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
