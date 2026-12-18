#pragma once

#ifndef ATRITOWIDGETS_INCLUDED
#define ATRITOWIDGETS_INCLUDED

#include <QAbstractButton>
#include <QAbstractSlider>
#include <QColor>
#include <QPainterPath>
#include <QPixmap>

class QAction;
class QPainter;

//=============================================================================
// Atrito Studio: the controls of the interface, after the painting programs of
// the 90s: gray reliefs, icons in pixels, and a small yellow lamp on what is on.
//-----------------------------------------------------------------------------

namespace Atrito {

QColor inkColor();
QColor paperColor();  // the body of the windows
QColor hoverColor();
QColor activeColor();  // behind what is on; the text over it is white
const QColor Yellow(0xed, 0xff, 0x00);

// A 2 px frame around the rectangle
void drawFrame(QPainter &p, const QRect &rect, const QColor &color);
// Reliefs that fill the rectangle, with a line around them
void drawRaised(QPainter &p, const QRect &rect, const QColor &color);
void drawRaised(QPainter &p, const QRect &rect);
void drawPressed(QPainter &p, const QRect &rect);
// Where things are written or chosen
void drawWell(QPainter &p, const QRect &rect);
// Shows that something is on
void drawLamp(QPainter &p, const QPoint &center);
// Triangles in pixels, pointing down or to the right
void drawArrow(QPainter &p, const QPoint &center, bool down,
               const QColor &color);

// An icon of the program in a grid of 20 x 20 pixels, each one as big as asked
QPixmap pixelIcon(const QString &name, const QColor &color, int pixel);

}  // namespace Atrito

//=============================================================================

class AtritoButton final : public QAbstractButton {
  Q_OBJECT

  QPainterPath m_icon;  // in a 16 x 16 square
  bool m_filled, m_hover;
  QString m_help;

public:
  AtritoButton(const QString &text, QWidget *parent = nullptr);

  //! Runs the command, and follows its name, tooltip and state
  static AtritoButton *forCommand(const char *commandId, const QString &text,
                                  QWidget *parent);

  //! Shown in the tooltip, after the name and the shortcut
  void setHelp(const QString &help);
  void setIconPath(const QPainterPath &path);
  //! With the color of the title of the main window
  void setFilled(bool on);

  QSize sizeHint() const override;
  QSize minimumSizeHint() const override;

protected:
  void paintEvent(QPaintEvent *) override;
  void enterEvent(QEvent *) override;
  void leaveEvent(QEvent *) override;
};

//=============================================================================

class AtritoSlider final : public QAbstractSlider {
  Q_OBJECT

public:
  AtritoSlider(QWidget *parent = nullptr);
  QSize sizeHint() const override { return QSize(120, 18); }
  QSize minimumSizeHint() const override { return QSize(40, 18); }

protected:
  void paintEvent(QPaintEvent *) override;
  void mousePressEvent(QMouseEvent *) override;
  void mouseMoveEvent(QMouseEvent *) override;
  void mouseReleaseEvent(QMouseEvent *) override;
  void changeEvent(QEvent *) override;

private:
  void follow(int x);
};

//=============================================================================
// A list to choose from, or a section that opens, as a long button

class AtritoChoice final : public QAbstractButton {
  Q_OBJECT

  bool m_down, m_hover;

public:
  AtritoChoice(const QString &text, QWidget *parent = nullptr);
  //! Where the arrow points to
  void setArrowDown(bool on);
  QSize sizeHint() const override { return QSize(100, 30); }
  QSize minimumSizeHint() const override { return QSize(60, 30); }

protected:
  void paintEvent(QPaintEvent *) override;
  void enterEvent(QEvent *) override;
  void leaveEvent(QEvent *) override;
};

//=============================================================================
// On and off, with a lamp

class AtritoCheck final : public QAbstractButton {
  Q_OBJECT

public:
  AtritoCheck(const QString &text, QWidget *parent = nullptr);
  QSize sizeHint() const override;
  QSize minimumSizeHint() const override { return QSize(60, 24); }
  bool hasHeightForWidth() const override { return true; }
  int heightForWidth(int width) const override;

protected:
  void paintEvent(QPaintEvent *) override;
};

//=============================================================================
// Dragging the empty parts of a panel scrolls it, as on a phone: who draws
// with a pen does not need the wheel of the mouse

class QScrollBar;

class PenScroller final : public QObject {
  QScrollBar *m_bar = nullptr;
  int m_startY = 0, m_startValue = 0;
  bool m_scrolling = false;

public:
  static void install();

protected:
  bool eventFilter(QObject *, QEvent *) override;
};

#endif  // ATRITOWIDGETS_INCLUDED
