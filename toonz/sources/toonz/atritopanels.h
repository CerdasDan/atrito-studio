#pragma once

#ifndef ATRITOPANELS_INCLUDED
#define ATRITOPANELS_INCLUDED

#include <QFrame>
#include <QLineEdit>
#include <QStringList>

#include <functional>
#include <vector>

class AtritoButton;
class AtritoPerspective;
class SceneViewer;
class ToolOptions;
class TPaletteHandle;
class TProperty;
class TPropertyGroup;
class TTool;
class QLabel;
class QListWidget;
class QMenu;
class QScrollArea;
class QVBoxLayout;

//=============================================================================
// PresetList
//-----------------------------------------------------------------------------
// The saved brushes, each one with its stroke

class PresetList final : public QWidget {
  Q_OBJECT

public:
  struct Item {
    QString m_id, m_name;
    double m_size;
    int m_number;  // of its shortcut, or 0
    QString m_kind;   // of layer
  };

  PresetList(QWidget *parent);
  void setItems(const std::vector<Item> &items, const QString &current);
  QSize sizeHint() const override;
  QSize minimumSizeHint() const override { return sizeHint(); }

signals:
  void chosen(const QString &id);
  void menuRequested(const QString &id, const QPoint &globalPos);

protected:
  void paintEvent(QPaintEvent *) override;
  void mousePressEvent(QMouseEvent *) override;
  void contextMenuEvent(QContextMenuEvent *) override;
  void mouseMoveEvent(QMouseEvent *) override;
  void leaveEvent(QEvent *) override;

private:
  std::vector<Item> m_items;
  QString m_current;
  int m_hover;
};

//=============================================================================
// FoldHeader
//-----------------------------------------------------------------------------
// A line of the panel that opens and closes what is under it

class FoldHeader final : public QWidget {
  Q_OBJECT

  QString m_text;
  QWidget *m_content;

public:
  FoldHeader(const QString &text, QWidget *content, bool open, QWidget *parent);

protected:
  void paintEvent(QPaintEvent *) override;
  void mousePressEvent(QMouseEvent *) override;
  QSize sizeHint() const override { return QSize(100, 36); }
};

//=============================================================================
// BrushPane
//-----------------------------------------------------------------------------
// Atrito Studio: the options of the tool in use, in one column. For the brush,
// the favorites first, and what is seldom changed in sections.

class BrushPane final : public QFrame {
  Q_OBJECT

  QScrollArea *m_scrollArea;
  QWidget *m_content;
  // not visible: it has the dialogs of the brush (save, pen curves, tips)
  ToolOptions *m_options;
  TTool *m_tool;
  TPropertyGroup *m_group;
  bool m_myPaint;
  std::vector<std::function<void()>> m_refreshers;
  bool m_refreshing;

public:
  BrushPane(QWidget *parent);

  //! The tools whose options are not properties use the old bar
  static bool hasOptions(TTool *tool);
  static QString toolName(TTool *tool);
  //! Writes the first brushes, if there are none yet
  static void installBrushes();

protected:
  void showEvent(QShowEvent *) override;
  void hideEvent(QHideEvent *) override;

private:
  void build();
  void buildCamera(QWidget *content, QVBoxLayout *main);
  void buildPerspective(QWidget *content, QVBoxLayout *main);
  void buildMove(QWidget *content, QVBoxLayout *main);
  void planeChoice(QVBoxLayout *layout,
                   std::function<bool(AtritoPerspective *)> isUseful);
  void addProperty(QVBoxLayout *layout, TProperty *property, bool minimum = false);
  void addSlider(QVBoxLayout *layout, const QString &text, double min,
                 double max, bool integer, bool curved,
                 std::function<double()> get, std::function<void(double)> set,
                 const QString &suffix = QString());
  //! Two numbers side by side
  void addPair(QVBoxLayout *layout, const QString &nameA, const QString &nameB,
               std::function<double()> getA, std::function<void(double)> setA,
               std::function<double()> getB, std::function<void(double)> setB);
  void changed(TProperty *property);
  void openDialog(const char *which, QWidget *from);
  void presetMenu(const QString &id, const QPoint &globalPos);
  QStringList favorites(const QStringList &all) const;
  QString brushKind() const;

public slots:
  void onToolSwitched();
  void refresh();
  void refreshPosition();
  void choosePreset(const QString &id);
  void chooseFavorite(int index);
};

//=============================================================================
// ColorPane
//-----------------------------------------------------------------------------

class ColorField;
class SwatchGrid;

class ColorPane final : public QFrame {
  Q_OBJECT

  ColorField *m_field;
  SwatchGrid *m_swatches;
  QLabel *m_title, *m_styleName;

public:
  ColorPane(QWidget *parent);

protected:
  void showEvent(QShowEvent *) override;
  void hideEvent(QHideEvent *) override;

private slots:
  void refresh();
};

//=============================================================================
// ViewerBar
//-----------------------------------------------------------------------------
// Atrito Studio: the bar under the drawing

class ViewerBar final : public QWidget {
  Q_OBJECT

  SceneViewer *m_viewer;
  AtritoButton *m_flipButton, *m_moreButton, *m_fitButton, *m_throughButton,
      *m_paperButton,
      *m_snapButton, *m_guidesButton;
  std::vector<AtritoButton *> m_drawingButtons, m_cameraButtons;

public:
  ViewerBar(QWidget *parent, SceneViewer *viewer);
  //! Which drawings the onion skin shows
  static void fillOnionMenu(QMenu *menu);
  AtritoButton *moreButton() const { return m_moreButton; }

protected:
  void paintEvent(QPaintEvent *) override;
  void resizeEvent(QResizeEvent *) override;
  void showEvent(QShowEvent *) override;

private slots:
  void refresh();
};

//=============================================================================
// FunctionSearch
//-----------------------------------------------------------------------------
// Atrito Studio: finds any command by its name, and runs it

class FunctionSearch final : public QLineEdit {
  Q_OBJECT

  QListWidget *m_list;

public:
  FunctionSearch(QWidget *parent);

protected:
  void paintEvent(QPaintEvent *) override;
  void keyPressEvent(QKeyEvent *) override;
  void focusInEvent(QFocusEvent *) override;
  void focusOutEvent(QFocusEvent *) override;

private:
  void run();

private slots:
  void search();
};

//=============================================================================
// InfoBar
//-----------------------------------------------------------------------------
// Atrito Studio: the line at the bottom of the window. What the tool in use
// does, where the pen is, the zoom, the size of the video and the last save.

class InfoBar final : public QWidget {
  Q_OBJECT

  SceneViewer *m_viewer;
  QString m_hint, m_position, m_zoom, m_size, m_saved;

public:
  InfoBar(QWidget *parent);

protected:
  void paintEvent(QPaintEvent *) override;
  bool eventFilter(QObject *object, QEvent *e) override;

private slots:
  void onViewerChanged();
  void refresh();
};

#endif  // ATRITOPANELS_INCLUDED
