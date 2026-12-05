
#ifndef TITLEBAR_H
#define TITLEBAR_H

#include <QApplication>
#include <QMainWindow>
#include <QToolBar>
#include <QPushButton>
#include <QHBoxLayout>
#include <QWidget>
#include <QLabel>
#include <QMouseEvent>

class TitleBar : public QWidget
{
    Q_OBJECT

public:
    TitleBar(QWidget *parent = nullptr);
    QPushButton* menuButton() const;

protected:
    void mousePressEvent(QMouseEvent *event) override;

private:
    QPushButton *m_menuButton;
};

#endif // TITLEBAR_H

