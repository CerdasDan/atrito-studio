#pragma once

#ifndef ATRITOWIDGETS_INCLUDED
#define ATRITOWIDGETS_INCLUDED

#include <QAbstractButton>
#include <QAbstractSlider>
#include <QColor>
#include <QPainterPath>

class QAction;
class QPainter;

//=============================================================================
// Atrito Studio: the controls of the interface, in 1 bit: 2 pixel lines,
// buttons without corners, and inverted when they are on.
//-----------------------------------------------------------------------------

namespace Atrito {

// Black on white, or white on black in the negative theme
QColor inkColor();
QColor paperColor();
QColor hoverColor();

// The 2 px frame without the corners, around the rectangle
void drawFrame(QPainter &p, const QRect &rect, const QColor &color);

}  // namespace Atrito

//=============================================================================

class AtritoButton final : public QAbstractButton {
  Q_OBJECT

  QPainterPath m_icon;  // in a 16 x 16 square
  bool m_filled, m_double, m_hover;
  QString m_help;

public:
  AtritoButton(const QString &text, QWidget *parent = nullptr);

  //! Runs the command, and follows its name, tooltip and state
  static AtritoButton *forCommand(const char *commandId, const QString &text,
                                  QWidget *parent);

  //! Shown in the tooltip, after the name and the shortcut
  void setHelp(const QString &help);
  void setIconPath(const QPainterPath &path);
  //! Always inverted
  void setFilled(bool on);
  //! A second frame around the first one
  void setDoubleFrame(bool on);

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
  QSize sizeHint() const override { return QSize(120, 26); }
  QSize minimumSizeHint() const override { return QSize(40, 26); }

protected:
  void paintEvent(QPaintEvent *) override;
  void mousePressEvent(QMouseEvent *) override;
  void mouseMoveEvent(QMouseEvent *) override;
  void mouseReleaseEvent(QMouseEvent *) override;
  void changeEvent(QEvent *) override;

private:
  void follow(int x);
};

#endif  // ATRITOWIDGETS_INCLUDED
