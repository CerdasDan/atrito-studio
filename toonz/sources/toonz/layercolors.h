#pragma once

#ifndef LAYERCOLORS_INCLUDED
#define LAYERCOLORS_INCLUDED

#include <QColor>
#include <QList>
#include <QWidget>

class QMenu;
class TXsheet;

// Atrito Studio: the colors that tell the layers and the folders apart, in the
// list of layers and in the timeline. They do not change the drawings.
//
// They are kept where Tahoma2D keeps the color filter of a column, with the
// nearest of its colors, so the scenes are the same for both.

namespace LayerColors {

struct Item {
  int m_id;  // as written in the scene; 0 is none
  QString m_name;
  QColor m_color;
};
const QList<Item> &items();

//! The color shown for a layer: its own, or else the one of its folder.
//! Not valid when there is none
QColor get(TXsheet *xsh, int col);
int getOwnId(TXsheet *xsh, int col);
bool canHave(TXsheet *xsh, int col);
//! Can be undone
void set(int col, int id);
void addMenu(QMenu *menu, int col);

//! Some of the color over the other one
QColor over(const QColor &color, const QColor &under, double amount);

}  // namespace LayerColors

//=============================================================================

class LayerColorBar final : public QWidget {
  Q_OBJECT

  int m_current, m_hover;

public:
  LayerColorBar(QWidget *parent);
  void setCurrent(int id);
  QSize sizeHint() const override { return QSize(180, 20); }
  QSize minimumSizeHint() const override { return QSize(130, 20); }

signals:
  void chosen(int id);

protected:
  void paintEvent(QPaintEvent *) override;
  void mousePressEvent(QMouseEvent *) override;
  void mouseMoveEvent(QMouseEvent *) override;
  void leaveEvent(QEvent *) override;
  bool event(QEvent *) override;

private:
  QRect rectOf(int i) const;
  int at(const QPoint &pos) const;
};

#endif  // LAYERCOLORS_INCLUDED
