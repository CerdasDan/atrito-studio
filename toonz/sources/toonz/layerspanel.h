#pragma once

#ifndef LAYERSPANEL_INCLUDED
#define LAYERSPANEL_INCLUDED

#include <QFrame>
#include <QPixmap>
#include <QStack>

#include <vector>

class QLabel;
class QLineEdit;
class AtritoButton;
class AtritoSlider;
class QScrollArea;
class QSlider;
class QSpinBox;
class TColumnSelection;
class TXsheet;
class TXshColumn;

//=============================================================================
// LayerList
//-----------------------------------------------------------------------------
// Atrito Studio: the layers of the scene, top one first, as a list of pictures.
// Folders are boxes with a tab, and their layers are inside the box.

class LayerList final : public QWidget {
  Q_OBJECT

  enum RowKind { FolderRow, LayerRow, AddRow };
  struct Row {
    RowKind m_kind;
    int m_col;     // for AddRow, the folder's one
    int m_bottom;  // lowest column of the folder's content
    QRect m_rect;
    QRect m_box;    // the whole box of the folder
    QRect m_spine;  // strip tying the folder to its layers
  };
  std::vector<Row> m_rows;
  TColumnSelection *m_selection;
  QLineEdit *m_nameField;
  int m_renamedCol;

  // drag & drop
  int m_pressedRow;
  bool m_dragging;
  QPoint m_pressPos;
  int m_dropRow;    // -1: nowhere
  int m_dropPlace;  // 0 above, 1 below, 2 into

public:
  LayerList(QWidget *parent);

  QSize sizeHint() const override;
  void rebuild();
  //! Makes it the current layer, and the target of the layer commands
  void selectLayer(int col);

protected:
  void paintEvent(QPaintEvent *) override;
  void resizeEvent(QResizeEvent *) override;
  void mousePressEvent(QMouseEvent *) override;
  void mouseMoveEvent(QMouseEvent *) override;
  void mouseReleaseEvent(QMouseEvent *) override;
  void mouseDoubleClickEvent(QMouseEvent *) override;
  void contextMenuEvent(QContextMenuEvent *) override;
  bool event(QEvent *e) override;

private:
  void layoutRows(TXsheet *xsh, int top, int bottom, int left, int right,
                  int &y);
  int rowAt(const QPoint &pos) const;
  QRect eyeRect(const Row &row) const;
  QRect lockRect(const Row &row) const;
  QRect arrowRect(const Row &row) const;
  QRect nameRect(const Row &row) const;
  QPixmap getPicture(TXsheet *xsh, int col, int frame) const;
  void drop();
  void openAddMenu(const Row &row, const QPoint &globalPos);

private slots:
  void onRenamed();
};

//=============================================================================
// LayersPane
//-----------------------------------------------------------------------------

class LayersPane final : public QFrame {
  Q_OBJECT

  QScrollArea *m_scrollArea;
  LayerList *m_list;
  QWidget *m_options;
  QLabel *m_opacityLabel;
  AtritoSlider *m_opacitySlider;
  QSpinBox *m_opacityField;
  AtritoButton *m_looseButton, *m_clipButton;
  int m_oldOpacity;  // when the slider was pressed, or -1

public:
  LayersPane(QWidget *parent);

protected:
  void showEvent(QShowEvent *) override;
  void hideEvent(QHideEvent *) override;

private:
  TXshColumn *currentColumn() const;
  void setOpacity(int percent);

private slots:
  void refresh();
  void refreshPictures();
  void onOpacityPressed();
  void onOpacityMoved(int);
  void onOpacityReleased();
  void onOpacityTyped();
  void onClipClicked();
};

#endif  // LAYERSPANEL_INCLUDED
