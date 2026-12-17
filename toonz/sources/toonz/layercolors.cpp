#include "layercolors.h"

// Tnz6 includes
#include "atritowidgets.h"
#include "historytypes.h"
#include "tapp.h"

// TnzLib includes
#include "toonz/tscenehandle.h"
#include "toonz/txsheet.h"
#include "toonz/txsheethandle.h"
#include "toonz/txshcolumn.h"

// TnzCore includes
#include "tundo.h"

// Qt includes
#include <QHelpEvent>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QToolTip>

//-----------------------------------------------------------------------------

const QList<LayerColors::Item> &LayerColors::items() {
  static const QList<Item> list = {
      {0, QObject::tr("Sem cor"), QColor()},
      {1, QObject::tr("Vermelho"), QColor(0xd9, 0x5b, 0x50)},
      {7, QObject::tr("Laranja"), QColor(0xe6, 0x94, 0x45)},
      {4, QObject::tr("Mostarda"), QColor(0xcf, 0xb5, 0x3b)},
      {2, QObject::tr("Verde"), QColor(0x73, 0xae, 0x5c)},
      {5, QObject::tr("Turquesa"), QColor(0x4f, 0xb0, 0xa8)},
      {3, QObject::tr("Azul"), QColor(0x60, 0x93, 0xd4)},
      {6, QObject::tr("Roxo"), QColor(0x9b, 0x7c, 0xc9)},
      {8, QObject::tr("Rosa"), QColor(0xe0, 0x8b, 0xb4)}};
  return list;
}

//-----------------------------------------------------------------------------

bool LayerColors::canHave(TXsheet *xsh, int col) {
  TXshColumn *column = xsh && col >= 0 ? xsh->getColumn(col) : nullptr;
  return column && (column->getLevelColumn() || column->getFolderColumn());
}

int LayerColors::getOwnId(TXsheet *xsh, int col) {
  return canHave(xsh, col) ? xsh->getColumn(col)->getOwnColorFilterId() : 0;
}

QColor LayerColors::get(TXsheet *xsh, int col) {
  if (!canHave(xsh, col)) return QColor();
  TXshColumn *column = xsh->getColumn(col);
  int id             = column->getOwnColorFilterId();
  // from the nearest folder to the farthest one
  for (int i = 0; id == 0 && i < column->folderDepth(); i++)
    if (TXshColumn *folder = column->getParentFolder(i))
      id = folder->getOwnColorFilterId();
  for (const Item &item : items())
    if (item.m_id == id) return item.m_color;
  return QColor();
}

QColor LayerColors::over(const QColor &color, const QColor &under,
                         double amount) {
  auto mix = [amount](int a, int b) { return qRound(a * amount + b * (1 - amount)); };
  return QColor(mix(color.red(), under.red()), mix(color.green(), under.green()),
                mix(color.blue(), under.blue()));
}

//-----------------------------------------------------------------------------

namespace {
class LayerColorUndo final : public TUndo {
  int m_col, m_old, m_new;

  void apply(int id) const {
    TApp *app = TApp::instance();
    if (TXshColumn *column =
            app->getCurrentXsheet()->getXsheet()->getColumn(m_col))
      column->setColorFilterId(id);
    app->getCurrentScene()->setDirtyFlag(true);
    app->getCurrentXsheet()->notifyXsheetChanged();
  }

public:
  LayerColorUndo(int col, int before, int after)
      : m_col(col), m_old(before), m_new(after) {}
  void undo() const override { apply(m_old); }
  void redo() const override { apply(m_new); }
  int getSize() const override { return sizeof(*this); }
  QString getHistoryString() override { return QObject::tr("Cor da camada"); }
  int getHistoryType() override { return HistoryType::Xsheet; }
};
}  // namespace

void LayerColors::set(int col, int id) {
  TXsheet *xsh = TApp::instance()->getCurrentXsheet()->getXsheet();
  if (!canHave(xsh, col) || getOwnId(xsh, col) == id) return;
  LayerColorUndo *undo = new LayerColorUndo(col, getOwnId(xsh, col), id);
  undo->redo();
  TUndoManager::manager()->add(undo);
}

//-----------------------------------------------------------------------------

static void drawSwatch(QPainter &p, const QRect &rect, const QColor &color) {
  p.fillRect(rect, Qt::black);
  const QRect in = rect.adjusted(1, 1, -1, -1);
  if (color.isValid()) {
    p.fillRect(in, color);
    return;
  }
  // none: crossed out
  p.fillRect(in, Qt::white);
  for (int x = 0; x < in.width(); x++)
    p.fillRect(in.left() + x,
               in.bottom() - x * (in.height() - 1) / std::max(1, in.width() - 1),
               1, 2, QColor(0xc8, 0x3c, 0x3c));
  p.fillRect(in.left(), rect.bottom(), in.width(), 1, Qt::black);
}

void LayerColors::addMenu(QMenu *menu, int col) {
  TXsheet *xsh = TApp::instance()->getCurrentXsheet()->getXsheet();
  if (!canHave(xsh, col)) return;
  QMenu *colors = menu->addMenu(xsh->isFolderColumn(col)
                                    ? QObject::tr("Cor da pasta")
                                    : QObject::tr("Cor da camada"));
  const int current = getOwnId(xsh, col);
  for (const Item &item : items()) {
    QPixmap swatch(16, 16);
    QPainter p(&swatch);
    drawSwatch(p, swatch.rect(), item.m_color);
    p.end();
    QAction *action =
        colors->addAction(QIcon(swatch), item.m_name + (item.m_id == current
                                                            ? QObject::tr(" (atual)")
                                                            : QString()));
    action->setIconVisibleInMenu(true);
    const int id = item.m_id;
    QObject::connect(action, &QAction::triggered, [col, id]() { set(col, id); });
  }
}

//=============================================================================
// LayerColorBar
//-----------------------------------------------------------------------------

LayerColorBar::LayerColorBar(QWidget *parent)
    : QWidget(parent), m_current(0), m_hover(-1) {
  setFixedHeight(20);
  setMouseTracking(true);
}

void LayerColorBar::setCurrent(int id) {
  m_current = id;
  update();
}

QRect LayerColorBar::rectOf(int i) const {
  const int count = LayerColors::items().size();
  const int x0 = i * (width() + 3) / count, x1 = (i + 1) * (width() + 3) / count;
  return QRect(x0, 0, x1 - x0 - 3, height());
}

int LayerColorBar::at(const QPoint &pos) const {
  for (int i = 0; i < LayerColors::items().size(); i++)
    if (rectOf(i).contains(pos)) return i;
  return -1;
}

void LayerColorBar::paintEvent(QPaintEvent *) {
  QPainter p(this);
  p.setOpacity(isEnabled() ? 1 : 0.4);
  for (int i = 0; i < LayerColors::items().size(); i++) {
    const LayerColors::Item &item = LayerColors::items()[i];
    const QRect r                 = rectOf(i);
    drawSwatch(p, r, item.m_color);
    if (item.m_id == m_current && isEnabled()) {
      p.fillRect(r.adjusted(0, 0, 0, 0), Qt::black);
      drawSwatch(p, r.adjusted(3, 3, -3, -3), item.m_color);
      Atrito::drawFrame(p, r.adjusted(1, 1, -1, -1), Atrito::Yellow);
    } else if (i == m_hover && isEnabled())
      Atrito::drawFrame(p, r.adjusted(1, 1, -1, -1), Qt::white);
  }
}

void LayerColorBar::mousePressEvent(QMouseEvent *e) {
  const int i = at(e->pos());
  if (e->button() == Qt::LeftButton && i >= 0)
    emit chosen(LayerColors::items()[i].m_id);
}

void LayerColorBar::mouseMoveEvent(QMouseEvent *e) {
  const int i = at(e->pos());
  if (i == m_hover) return;
  m_hover = i;
  update();
}

void LayerColorBar::leaveEvent(QEvent *) {
  m_hover = -1;
  update();
}

bool LayerColorBar::event(QEvent *e) {
  if (e->type() == QEvent::ToolTip) {
    QHelpEvent *help = static_cast<QHelpEvent *>(e);
    const int i      = at(help->pos());
    if (i < 0)
      QToolTip::hideText();
    else
      QToolTip::showText(help->globalPos(), LayerColors::items()[i].m_name, this);
    return true;
  }
  return QWidget::event(e);
}
