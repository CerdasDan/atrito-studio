#include "layerspanel.h"
#include "atritowidgets.h"

// Tnz6 includes
#include "animationfolder.h"
#include "atritoscene.h"
#include "layercolors.h"
#include "atritobranding.h"
#include "columnselection.h"
#include "menubarcommandids.h"
#include "tapp.h"

// TnzQt includes
#include "toonzqt/gutil.h"
#include "toonzqt/icongenerator.h"
#include "toonzqt/menubarcommand.h"

// TnzLib includes
#include "toonz/preferences.h"
#include "toonz/tcolumnhandle.h"
#include "toonz/tframehandle.h"
#include "toonz/tobjecthandle.h"
#include "toonz/toonzscene.h"
#include "toonz/tscenehandle.h"
#include "toonz/tstageobject.h"
#include "toonz/tstageobjectcmd.h"
#include "toonz/txsheet.h"
#include "toonz/txsheethandle.h"
#include "toonz/txshfoldercolumn.h"
#include "toonz/txshlevelcolumn.h"
#include "toonz/txshlevelhandle.h"
#include "toonz/txshleveltypes.h"
#include "toonz/txshsimplelevel.h"

// TnzCore includes
#include "historytypes.h"
#include "tundo.h"

// Qt includes
#include <QApplication>
#include <QContextMenuEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSlider>
#include <QSpinBox>
#include <QToolTip>
#include <QVBoxLayout>

namespace {

const int Margin       = 10;
const int FolderHeight = 44;
const int LayerHeight  = 31;
const int Indent       = 21;  // of the layers of a folder

TXsheet *currentXsheet() {
  return TApp::instance()->getCurrentXsheet()->getXsheet();
}


QString layerName(TXsheet *xsh, int col) {
  return QString::fromStdString(
      xsh->getStageObject(TStageObjectId::ColumnId(col))->getName());
}

QString layerType(TXsheet *xsh, int col) {
  TXshColumn *column = xsh->getColumn(col);
  if (column->isOutOfVideo()) return QObject::tr("fora do vídeo");
  if (AnimationFolder::isLoose(xsh, col)) return QObject::tr("solta");
  if (column->getSoundColumn()) return QObject::tr("som");
  if (column->getSoundTextColumn()) return QObject::tr("nota");
  if (column->getPaletteColumn()) return QObject::tr("paleta");
  if (column->getPegbarColumn()) return QObject::tr("pegbar");
  if (column->getMeshColumn()) return QObject::tr("malha");
  if (column->getColumnType() == TXshColumn::eZeraryFxType)
    return QObject::tr("efeito");
  int r0, r1;
  if (!xsh->getCellRange(col, r0, r1)) return QObject::tr("vazia");
  TXshLevel *level = xsh->getCell(r0, col).m_level.getPointer();
  switch (level ? level->getType() : NO_XSHLEVEL) {
  case PLI_XSHLEVEL:
    return QObject::tr("vetor");
  case TZP_XSHLEVEL:
    return QObject::tr("pixel");
  case CHILD_XSHLEVEL:
    return QObject::tr("subcena");
  case NO_XSHLEVEL:
    return QObject::tr("vazia");
  default:
    return QObject::tr("imagem");
  }
}

//-----------------------------------------------------------------------------

// The eye and the lock, in pixels of 1
void drawEye(QPainter &p, const QRect &rect, const QColor &color, bool open) {
  const QPoint o = rect.center() - QPoint(8, 4);
  auto r = [&](int x, int y, int w, int h) {
    p.fillRect(o.x() + x, o.y() + y, w, h, color);
  };
  if (open) {
    r(5, 0, 8, 2);
    r(2, 2, 3, 2);
    r(13, 2, 3, 2);
    r(0, 4, 2, 2);
    r(16, 4, 2, 2);
    r(2, 6, 3, 2);
    r(13, 6, 3, 2);
    r(5, 8, 8, 2);
    r(7, 3, 4, 4);
  } else {
    r(0, 3, 2, 2);
    r(16, 3, 2, 2);
    r(2, 5, 3, 2);
    r(13, 5, 3, 2);
    r(5, 7, 8, 2);
  }
}

void drawLock(QPainter &p, const QRect &rect, const QColor &color,
              bool locked) {
  const QPoint o = rect.center() - QPoint(4, 6);
  auto r = [&](int x, int y, int w, int h) {
    p.fillRect(o.x() + x, o.y() + y, w, h, color);
  };
  r(3, 0, 4, 2);
  r(1, 2, 2, 3);
  if (locked) r(7, 2, 2, 3);
  r(0, 5, 10, 7);
}

void drawPicture(QPainter &p, const QRect &rect, const QPixmap &picture) {
  // paper is always white: the drawings are made for it. So the frame is black,
  // which shows on any background
  p.fillRect(rect.adjusted(-1, -1, 1, 1), Qt::black);
  p.fillRect(rect, Qt::white);
  if (picture.isNull()) return;
  QPixmap scaled = picture.scaled(rect.size(), Qt::KeepAspectRatio,
                                  Qt::SmoothTransformation);
  scaled.setDevicePixelRatio(1.0);
  QRect target(QPoint(), scaled.size());
  target.moveCenter(rect.center());
  p.drawPixmap(target.topLeft(), scaled);
}

// The color of the layer, on the left of its picture
void drawLabel(QPainter &p, const QRect &picture, const QColor &color) {
  const QRect r(picture.left() - 7, picture.top() - 1, 7, picture.height() + 2);
  p.fillRect(r, Qt::black);
  p.fillRect(r.adjusted(1, 1, 0, -1), color);
}

//-----------------------------------------------------------------------------

void notifyLayersChanged() {
  TApp *app = TApp::instance();
  app->getCurrentScene()->setDirtyFlag(true);
  app->getCurrentScene()->notifySceneChanged();
  app->getCurrentXsheet()->notifyXsheetChanged();
}

//=============================================================================
// Undo
//-----------------------------------------------------------------------------

// Moves a block of columns, and puts it in the folders given
class MoveLayersUndo final : public TUndo {
  int m_from, m_count, m_to;  // first column, before and after
  std::vector<QStack<int>> m_oldFolders, m_newFolders;
  bool m_oldLoose;
  // A layer with a timing of its own stays so in an animation folder: it must
  // not become the one the others follow
  mutable bool m_newLoose;

  void move(int from, int to, const std::vector<QStack<int>> &folders) const {
    TXsheet *xsh = currentXsheet();
    for (int i = 0; i < m_count; i++)
      if (to > from)
        xsh->moveColumn(from, to + m_count - 1);
      else if (to < from)
        xsh->moveColumn(from + m_count - 1, to);
    for (int i = 0; i < m_count; i++)
      xsh->getColumn(to + i)->setFolderIdStack(folders[i]);
    TApp::instance()->getCurrentColumn()->setColumnIndex(to + m_count - 1);
    notifyLayersChanged();
  }

public:
  MoveLayersUndo(int from, int count, int to,
                 const std::vector<QStack<int>> &oldFolders,
                 const std::vector<QStack<int>> &newFolders)
      : m_from(from)
      , m_count(count)
      , m_to(to)
      , m_oldFolders(oldFolders)
      , m_newFolders(newFolders)
      , m_oldLoose(currentXsheet()->getColumn(from)->isLooseInFolder())
      , m_newLoose(m_oldLoose) {}

  void redo() const override {
    TXsheet *xsh = currentXsheet();
    if (m_count == 1 && m_oldFolders != m_newFolders) {
      // hidden from the others while looking for their timing
      xsh->getColumn(m_from)->setLooseInFolder(true);
      m_newLoose = false;
      for (int c = 0; c < xsh->getColumnCount(); c++) {
        TXshColumn *folder = xsh->getColumn(c);
        if (!folder || !folder->isAnimationFolder() ||
            m_newFolders[0].isEmpty() ||
            folder->getFolderColumn()->getFolderColumnFolderId() !=
                m_newFolders[0].top())
          continue;
        const int timing = AnimationFolder::getTimingLayer(xsh, c);
        m_newLoose =
            timing >= 0 && !AnimationFolder::sameTiming(
                               AnimationFolder::getCells(xsh->getColumn(timing)),
                               AnimationFolder::getCells(xsh->getColumn(m_from)));
      }
      xsh->getColumn(m_from)->setLooseInFolder(m_newLoose);
    }
    move(m_from, m_to, m_newFolders);
  }
  void undo() const override {
    if (m_count == 1)
      currentXsheet()->getColumn(m_to)->setLooseInFolder(m_oldLoose);
    move(m_to, m_from, m_oldFolders);
  }
  int getSize() const override { return sizeof(*this) + m_count * 64; }
  QString getHistoryString() override { return QObject::tr("Mover camada"); }
  int getHistoryType() override { return HistoryType::Xsheet; }
};

//-----------------------------------------------------------------------------

class LayerOpacityUndo final : public TUndo {
  int m_col, m_old, m_new;

  void set(int opacity) const {
    if (TXshColumn *column = currentXsheet()->getColumn(m_col))
      column->setOpacity(opacity);
    notifyLayersChanged();
  }

public:
  LayerOpacityUndo(int col, int oldOpacity, int newOpacity)
      : m_col(col), m_old(oldOpacity), m_new(newOpacity) {}
  void redo() const override { set(m_new); }
  void undo() const override { set(m_old); }
  int getSize() const override { return sizeof(*this); }
  QString getHistoryString() override {
    return QObject::tr("Opacidade da camada");
  }
  int getHistoryType() override { return HistoryType::Xsheet; }
};

//-----------------------------------------------------------------------------

class LayerClipUndo final : public TUndo {
  int m_col;
  bool m_on;

  void set(bool on) const {
    TXshColumn *column = currentXsheet()->getColumn(m_col);
    if (!column) return;
    column->setAlphaLocked(on);
    TApp::instance()->getCurrentScene()->notifySceneChanged();
    TApp::instance()->getCurrentScene()->setDirtyFlag(true);
    TApp::instance()->getCurrentXsheet()->notifyXsheetChanged();
  }

public:
  LayerClipUndo(int col, bool on) : m_col(col), m_on(on) {}
  void undo() const override { set(!m_on); }
  void redo() const override { set(m_on); }
  int getSize() const override { return sizeof(*this); }
  QString getHistoryString() override { return QObject::tr("Recortar camada"); }
  int getHistoryType() override { return HistoryType::Xsheet; }
};

//-----------------------------------------------------------------------------

class LayerBlendUndo final : public TUndo {
  int m_col;
  TXshColumn::BlendMode m_old, m_new;

  void set(TXshColumn::BlendMode mode) const {
    if (TXshColumn *column = currentXsheet()->getColumn(m_col))
      column->setBlendMode(mode);
    TApp::instance()->getCurrentScene()->notifySceneChanged();
    notifyLayersChanged();
  }

public:
  LayerBlendUndo(int col, TXshColumn::BlendMode before,
                 TXshColumn::BlendMode after)
      : m_col(col), m_old(before), m_new(after) {}
  void undo() const override { set(m_old); }
  void redo() const override { set(m_new); }
  int getSize() const override { return sizeof(*this); }
  QString getHistoryString() override { return QObject::tr("Modo da camada"); }
  int getHistoryType() override { return HistoryType::Xsheet; }
};

const struct {
  TXshColumn::BlendMode m_mode;
  const char *m_name, *m_help;
} BlendModes[] = {
    {TXshColumn::NormalBlend, QT_TRANSLATE_NOOP("LayersPane", "Normal"), ""},
    {TXshColumn::MultiplyBlend, QT_TRANSLATE_NOOP("LayersPane", "Multiplicar"),
     QT_TRANSLATE_NOOP("LayersPane", "escurece: sombra")},
    {TXshColumn::ScreenBlend, QT_TRANSLATE_NOOP("LayersPane", "Tela"),
     QT_TRANSLATE_NOOP("LayersPane", "clareia: luz suave")},
    {TXshColumn::AddBlend, QT_TRANSLATE_NOOP("LayersPane", "Somar"),
     QT_TRANSLATE_NOOP("LayersPane", "brilho forte")}};

}  // namespace

//=============================================================================
// LayerList
//-----------------------------------------------------------------------------

LayerList::LayerList(QWidget *parent)
    : QWidget(parent)
    , m_selection(new TColumnSelection)
    , m_nameField(new QLineEdit(this))
    , m_renamedCol(-1)
    , m_pressedRow(-1)
    , m_dragging(false)
    , m_dropRow(-1)
    , m_dropPlace(0)
    , m_hoverRow(-1) {
  setObjectName("LayerList");
  setMouseTracking(true);
  m_nameField->hide();
  connect(m_nameField, SIGNAL(editingFinished()), this, SLOT(onRenamed()));
}

//-----------------------------------------------------------------------------

QSize LayerList::sizeHint() const {
  int bottom = 0;
  for (const Row &row : m_rows)
    bottom = std::max(
        bottom, std::max(row.m_rect.bottom(), row.m_box.bottom()) + Margin);
  return QSize(200, std::max(bottom, 60));
}

//-----------------------------------------------------------------------------

void LayerList::rebuild() {
  m_rows.clear();
  if (TXsheet *xsh = currentXsheet()) {
    int y = 2;
    layoutRows(xsh, xsh->getColumnCount() - 1, 0, 2, width() - 1, y);
  }
  setMinimumHeight(sizeHint().height());
  updateGeometry();
  update();
}

//-----------------------------------------------------------------------------

void LayerList::layoutRows(TXsheet *xsh, int top, int bottom, int left,
                           int right, int &y) {
  for (int c = top; c >= bottom; c--) {
    TXshColumn *column = xsh->getColumn(c);
    if (!column) continue;
    TXshFolderColumn *folder = column->getFolderColumn();
    if (!folder) {
      // the empty columns Tahoma2D keeps at the top are of no use here
      if (xsh->isColumnEmpty(c) && column->folderDepth() == 0) continue;
      Row row = {LayerRow, c, c, QRect(left, y, right - left, LayerHeight)};
      m_rows.push_back(row);
      y += LayerHeight;
      continue;
    }

    int first = c;
    while (first - 1 >= bottom && xsh->getColumn(first - 1) &&
           xsh->getColumn(first - 1)
               ->isContainedInFolder(folder->getFolderColumnFolderId()))
      first--;

    const int top      = y;
    const size_t index = m_rows.size();
    Row row = {FolderRow, c, first, QRect(left, y, right - left, FolderHeight)};
    m_rows.push_back(row);
    y += FolderHeight;
    if (folder->isExpanded()) {
      layoutRows(xsh, c - 1, first, left + Indent, right, y);
      Row add = {AddRow, c, first,
                 QRect(left + Indent, y, right - left - Indent, 26)};
      m_rows.push_back(add);
      y += 26;
    }
    m_rows[index].m_box = QRect(left, top, right - left, y - top);
    c = first;
  }
}

//-----------------------------------------------------------------------------

int LayerList::rowAt(const QPoint &pos) const {
  for (int i = 0; i < (int)m_rows.size(); i++)
    if (m_rows[i].m_rect.contains(pos)) return i;
  return -1;
}

QRect LayerList::lockRect(const Row &row) const {
  return QRect(row.m_rect.right() - 45, row.m_rect.top(), 18,
               row.m_rect.height());
}

QRect LayerList::eyeRect(const Row &row) const {
  return QRect(row.m_rect.right() - 27, row.m_rect.top(), 26,
               row.m_rect.height());
}

QRect LayerList::arrowRect(const Row &row) const {
  return QRect(row.m_rect.left() + 2, row.m_rect.center().y() - 12, 22, 24);
}

QRect LayerList::nameRect(const Row &row) const {
  if (row.m_kind == FolderRow)
    return QRect(QPoint(row.m_rect.left() + 76, row.m_rect.top() + 4),
                 QPoint(lockRect(row).left() - 4, row.m_rect.center().y()));
  return QRect(QPoint(row.m_rect.left() + (row.m_rect.left() < Indent ? 57 : 48),
                      row.m_rect.top()),
               QPoint(lockRect(row).left() - 4, row.m_rect.bottom()));
}

//-----------------------------------------------------------------------------

static QPixmap cellPicture(TXsheet *xsh, int col, int frame) {
  TXshCell cell = xsh->getCell(frame, col);
  if (cell.isEmpty() || cell.getFrameId().isStopFrame()) return QPixmap();
  int type = cell.m_level->getType();
  if (!cell.getSimpleLevel() && type != CHILD_XSHLEVEL) return QPixmap();
  return AtritoScene::cropToVideo(
      IconGenerator::instance()->getIcon(cell.m_level.getPointer(),
                                         cell.getFrameId(), false),
      cell.getSimpleLevel());
}

// The drawing of the layer, or the ones of the folder put together
void drawLayerPicture(QPainter &p, const QRect &rect, int col) {
  TXsheet *xsh       = currentXsheet();
  const int frame    = TApp::instance()->getCurrentFrame()->getFrame();
  TXshColumn *column = xsh->getColumn(col);
  if (!column) return;
  drawPicture(p, rect, QPixmap());
  p.save();
  p.setCompositionMode(QPainter::CompositionMode_Multiply);
  std::vector<int> cols(1, col);
  if (TXshFolderColumn *folder = column->getFolderColumn()) {
    cols.clear();
    for (int c = col - 1; c >= 0; c--) {
      TXshColumn *layer = xsh->getColumn(c);
      if (!layer ||
          !layer->isContainedInFolder(folder->getFolderColumnFolderId()))
        break;
      if (!layer->getFolderColumn() && layer->isCamstandVisible())
        cols.insert(cols.begin(), c);
    }
  }
  for (int c : cols) {
    const QPixmap picture = cellPicture(xsh, c, frame);
    if (picture.isNull()) continue;
    QPixmap scaled = picture.scaled(rect.size(), Qt::KeepAspectRatio,
                                    Qt::SmoothTransformation);
    scaled.setDevicePixelRatio(1.0);
    QRect target(QPoint(), scaled.size());
    target.moveCenter(rect.center());
    p.drawPixmap(target.topLeft(), scaled);
  }
  p.restore();
}

QPixmap LayerList::getPicture(TXsheet *xsh, int col, int frame) const {
  return cellPicture(xsh, col, frame);
}

//-----------------------------------------------------------------------------

void LayerList::paintEvent(QPaintEvent *) {
  QPainter p(this);
  const AtritoLook &look = atritoLook();
  const QColor ink       = look.ink;
  p.fillRect(rect(), look.well);
  TXsheet *xsh = currentXsheet();
  if (!xsh) return;

  const int currentCol =
      TApp::instance()->getCurrentColumn()->getColumnIndex();
  const int frame = TApp::instance()->getCurrentFrame()->getFrame();
  const QFont font = Atrito::textFont(14), smallFont = Atrito::textFont(13);
  QFont boldFont = Atrito::textFont(15);
  boldFont.setBold(true);

  if (m_rows.empty()) {
    p.setFont(font);
    p.setPen(ink);
    p.drawText(rect().adjusted(12, 12, -12, 0),
               Qt::AlignTop | Qt::AlignHCenter | Qt::TextWordWrap,
               tr("Crie uma pasta de animação para começar."));
    return;
  }

  for (int i = 0; i < (int)m_rows.size(); i++) {
    const Row &row = m_rows[i];
    const QRect r  = row.m_rect;

    if (row.m_kind == AddRow) {
      p.setPen(look.note);
      p.setFont(smallFont);
      p.drawText(r.adjusted(48, 0, -4, 0), Qt::AlignVCenter | Qt::AlignLeft,
                 tr("+ Nova camada"));
      continue;
    }

    TXshColumn *column  = xsh->getColumn(row.m_col);
    const bool selected = row.m_col == currentCol;
    const QColor fg     = selected ? QColor(Qt::white) : ink;
    const QColor label  = LayerColors::get(xsh, row.m_col);

    if (selected) {
      const QRect line(2, r.top(), width() - 3, r.height());
      p.fillRect(line, Qt::black);
      p.fillRect(line.adjusted(0, 1, 0, -1), look.active);
    }
    if (row.m_kind == FolderRow) {
      if (!selected) {
        p.fillRect(r, look.line);
        p.fillRect(r.adjusted(0, 0, 0, -1), look.light);
        p.fillRect(r.adjusted(1, 1, 0, -1),
                   label.isValid() ? LayerColors::over(label, look.body, 0.55)
                                   : look.body);
      }
      const QRect arrow = arrowRect(row);
      Atrito::drawArrow(p, arrow.center(),
                        column->getFolderColumn()->isExpanded(), fg);
      if (selected) Atrito::drawLamp(p, QPoint(r.left() + 6, r.top() + 7));

      // the layers put together
      const QSize size(40, 29);
      const QRect pictureRect(QPoint(r.left() + 28, r.top() + 7), size);
      if (label.isValid()) drawLabel(p, pictureRect, label);
      drawPicture(p, pictureRect, QPixmap());
      p.setCompositionMode(QPainter::CompositionMode_Multiply);
      int count = 0;
      const int id = column->getFolderColumn()->getFolderColumnFolderId();
      for (int c = row.m_bottom; c < row.m_col; c++) {
        TXshColumn *layer = xsh->getColumn(c);
        if (!layer || layer->getFolderColumn()) continue;
        if (layer->getFolderId() == id) count++;
        if (!layer->isCamstandVisible()) continue;
        QPixmap picture = getPicture(xsh, c, frame);
        if (picture.isNull()) continue;
        QPixmap scaled = picture.scaled(size, Qt::KeepAspectRatio,
                                        Qt::SmoothTransformation);
        scaled.setDevicePixelRatio(1.0);
        QRect target(QPoint(), scaled.size());
        target.moveCenter(pictureRect.center());
        p.drawPixmap(target.topLeft(), scaled);
      }
      p.setCompositionMode(QPainter::CompositionMode_SourceOver);

      p.setPen(fg);
      p.setFont(boldFont);
      const QRect name = nameRect(row);
      p.drawText(name, Qt::AlignLeft | Qt::AlignBottom,
                 QFontMetrics(boldFont).elidedText(layerName(xsh, row.m_col),
                                                   Qt::ElideRight,
                                                   name.width()));
      p.setFont(smallFont);
      p.drawText(QRect(name.left(), name.bottom(), name.width(), 18),
                 Qt::AlignLeft | Qt::AlignVCenter,
                 count == 1 ? tr("1 camada") : tr("%1 camadas").arg(count));
    } else {
      // room for the lamp, out of the folders
      const int out = r.left() < Indent ? 9 : 0;
      if (selected)
        Atrito::drawLamp(
            p, QPoint(r.left() < Indent ? 5 : r.left() - 8, r.center().y()));
      if (label.isValid() && !selected)
        p.fillRect(r.adjusted(0, 1, 0, -1),
                   LayerColors::over(label, look.well, 0.3));
      if (label.isValid())
        drawLabel(p, QRect(r.left() + 9 + out, r.top() + 5, 30, 21), label);
      drawPicture(p, QRect(r.left() + 9 + out, r.top() + 5, 30, 21),
                  getPicture(xsh, row.m_col, frame));
      const QRect name   = nameRect(row);
      const QString type = layerType(xsh, row.m_col);
      p.setPen(fg);
      p.setFont(smallFont);
      const int typeWidth = QFontMetrics(smallFont).horizontalAdvance(type);
      p.drawText(name, Qt::AlignRight | Qt::AlignVCenter, type);
      p.setFont(font);
      p.drawText(name.adjusted(0, 0, -typeWidth - 6, 0),
                 Qt::AlignLeft | Qt::AlignVCenter,
                 QFontMetrics(font).elidedText(layerName(xsh, row.m_col),
                                               Qt::ElideRight,
                                               name.width() - typeWidth - 6));
    }

    // hidden or locked by its folder
    const bool hidden = column->isCamstandVisible(false) &&
                        !column->isCamstandVisible();
    p.setOpacity(hidden ? 0.4 : 1.0);
    if (!column->getPegbarColumn())
      drawEye(p, eyeRect(row), fg, column->isCamstandVisible(false));
    // the open lock only shows up under the mouse
    if (!column->isLocked() && i != m_hoverRow) {
      p.setOpacity(1.0);
      continue;
    }
    p.setOpacity(column->isLocked() && !column->isLocked(false) ? 0.4 : 1.0);
    drawLock(p, lockRect(row), fg, column->isLocked());
    p.setOpacity(1.0);
  }

  // Where the layer being dragged will go
  if (m_dragging && m_dropRow >= 0) {
    const Row &row = m_rows[m_dropRow];
    if (m_dropPlace == 2) {
      Atrito::drawFrame(p, row.m_rect.adjusted(2, 2, -2, -2), Qt::black);
      Atrito::drawFrame(p, row.m_rect.adjusted(4, 4, -4, -4), Atrito::Yellow);
    } else {
      const QRect r =
          m_dropPlace == 1 && row.m_kind == FolderRow ? row.m_box : row.m_rect;
      const QRect mark(r.left(),
                       (m_dropPlace == 0 ? r.top() : r.bottom() + 1) - 2,
                       r.width(), 4);
      p.fillRect(mark.adjusted(0, -1, 0, 1), Qt::black);
      p.fillRect(mark, Atrito::Yellow);
    }
  }
}

//-----------------------------------------------------------------------------

void LayerList::resizeEvent(QResizeEvent *e) {
  QWidget::resizeEvent(e);
  if (e->oldSize().width() != e->size().width()) rebuild();
}

//-----------------------------------------------------------------------------

void LayerList::selectLayer(int col) {
  TApp *app    = TApp::instance();
  TXsheet *xsh = currentXsheet();
  if (!xsh->getColumn(col)) return;
  app->getCurrentColumn()->setColumnIndex(col);
  TObjectHandle *object = app->getCurrentObject();
  if (object->isSpline()) object->setIsSpline(false);
  object->setObjectId(TStageObjectId::ColumnId(col));
  m_selection->selectNone();
  m_selection->selectColumn(col);
  m_selection->makeCurrent();
  update();
}

//-----------------------------------------------------------------------------

void LayerList::mousePressEvent(QMouseEvent *e) {
  if (m_nameField->isVisible()) onRenamed();
  m_pressedRow = -1;
  m_dragging   = false;
  const int i  = rowAt(e->pos());
  if (i < 0) return;
  const Row row = m_rows[i];
  if (e->button() == Qt::RightButton) {
    if (row.m_kind != AddRow) selectLayer(row.m_col);
    return;
  }
  if (e->button() != Qt::LeftButton) return;

  TXshColumn *column = currentXsheet()->getColumn(row.m_col);
  if (!column) return;
  if (row.m_kind == AddRow) {
    openAddMenu(row, mapToGlobal(QPoint(row.m_rect.left(),
                                        row.m_rect.bottom() + 1)));
    return;
  }
  if (row.m_kind == FolderRow && arrowRect(row).contains(e->pos())) {
    TXsheet *xsh = currentXsheet();
    const bool open = !column->getFolderColumn()->isExpanded();
    xsh->openCloseFolder(row.m_col, open);
    // the current layer must not be one that can no longer be seen
    const int current = TApp::instance()->getCurrentColumn()->getColumnIndex();
    if (!open && current >= row.m_bottom && current < row.m_col)
      selectLayer(row.m_col);
    notifyLayersChanged();
    return;
  }
  if (eyeRect(row).contains(e->pos()) && !column->getPegbarColumn()) {
    toggleLayerEye(row.m_col);
    return;
  }
  if (lockRect(row).contains(e->pos())) {
    column->lock(!column->isLocked(false));
    notifyLayersChanged();
    return;
  }

  selectLayer(row.m_col);
  m_pressedRow = i;
  m_pressPos   = e->pos();
}

//-----------------------------------------------------------------------------

void LayerList::leaveEvent(QEvent *) {
  m_hoverRow = -1;
  update();
}

void LayerList::mouseMoveEvent(QMouseEvent *e) {
  const int hover = rowAt(e->pos());
  if (hover != m_hoverRow) {
    m_hoverRow = hover;
    update();
  }
  if (m_pressedRow < 0 || m_pressedRow >= (int)m_rows.size() ||
      !(e->buttons() & Qt::LeftButton))
    return;
  if (!m_dragging && (e->pos() - m_pressPos).manhattanLength() <
                         QApplication::startDragDistance() + 4)
    return;
  m_dragging = true;
  setCursor(Qt::ClosedHandCursor);

  const Row &source = m_rows[m_pressedRow];
  m_dropRow         = -1;
  // below everything, or on the nearest row
  int best = INT_MAX;
  for (int i = 0; i < (int)m_rows.size(); i++) {
    const Row &row = m_rows[i];
    // not into itself
    if (row.m_col >= source.m_bottom && row.m_col <= source.m_col) continue;
    const QRect r      = row.m_rect;
    const int distance = e->pos().y() < r.top()
                             ? r.top() - e->pos().y()
                             : std::max(0, e->pos().y() - r.bottom());
    if (distance >= best) continue;
    best             = distance;
    m_dropRow        = i;
    const double pos = double(e->pos().y() - r.top()) / r.height();
    if (row.m_kind == AddRow)
      // the bottom of the folder: below the box, when past it
      m_dropPlace = 1;
    else if (row.m_kind == FolderRow)
      m_dropPlace = pos < 0.3 ? 0 : 2;
    else
      m_dropPlace = pos < 0.5 ? 0 : 1;
  }
  if (QScrollArea *area =
          qobject_cast<QScrollArea *>(parentWidget()->parentWidget()))
    area->ensureVisible(e->pos().x(), e->pos().y(), 0, 20);
  update();
}

//-----------------------------------------------------------------------------

void LayerList::mouseReleaseEvent(QMouseEvent *) {
  if (m_dragging) {
    unsetCursor();
    drop();
  }
  m_dragging   = false;
  m_pressedRow = m_dropRow = -1;
  update();
}

//-----------------------------------------------------------------------------

void LayerList::drop() {
  if (m_dropRow < 0 || m_dropRow >= (int)m_rows.size() || m_pressedRow < 0 ||
      m_pressedRow >= (int)m_rows.size())
    return;
  TXsheet *xsh     = currentXsheet();
  const Row source = m_rows[m_pressedRow], target = m_rows[m_dropRow];
  TXshColumn *targetColumn = xsh->getColumn(target.m_col);
  if (!targetColumn) return;

  // Columns are counted from the bottom: the block goes just before this one
  int before;
  QStack<int> folders = targetColumn->getFolderIdStack();
  if (target.m_kind == FolderRow && m_dropPlace == 2) {  // top of the folder
    before = target.m_col;
    folders.push(targetColumn->getFolderColumn()->getFolderColumnFolderId());
    if (!targetColumn->getFolderColumn()->isExpanded())
      xsh->openCloseFolder(target.m_col, true);
  } else if (target.m_kind == AddRow) {  // bottom of the folder
    before = target.m_bottom;
    folders.push(targetColumn->getFolderColumn()->getFolderColumnFolderId());
  } else
    before = m_dropPlace == 0 ? target.m_col + 1 : target.m_bottom;

  const int from = source.m_bottom, count = source.m_col - source.m_bottom + 1;
  if (before > from && before < from + count) return;
  const int to = before > from ? before - count : before;

  std::vector<QStack<int>> oldFolders, newFolders;
  const int oldDepth = xsh->getColumn(source.m_col)->folderDepth();
  for (int c = from; c < from + count; c++) {
    QStack<int> stack = xsh->getColumn(c)->getFolderIdStack();
    oldFolders.push_back(stack);
    stack.remove(0, std::min(oldDepth, stack.size()));
    QStack<int> newStack = folders;
    for (int id : stack) newStack.push(id);
    newFolders.push_back(newStack);
  }
  if (to == from && oldFolders == newFolders) return;

  MoveLayersUndo *undo =
      new MoveLayersUndo(from, count, to, oldFolders, newFolders);
  undo->redo();
  TUndoManager::manager()->add(undo);
  selectLayer(to + count - 1);
}

//-----------------------------------------------------------------------------

void LayerList::mouseDoubleClickEvent(QMouseEvent *e) {
  const int i = rowAt(e->pos());
  if (i < 0 || e->button() != Qt::LeftButton) return;
  const Row &row = m_rows[i];
  if (row.m_kind == AddRow || eyeRect(row).contains(e->pos()) ||
      lockRect(row).contains(e->pos()) ||
      (row.m_kind == FolderRow && arrowRect(row).contains(e->pos()))) {
    mousePressEvent(e);
    return;
  }
  m_pressedRow = -1;
  m_renamedCol = row.m_col;
  m_nameField->setText(layerName(currentXsheet(), row.m_col));
  QRect field = nameRect(row);
  field.setHeight(24);
  if (row.m_kind == LayerRow) field.moveTop(row.m_rect.top() + 4);
  m_nameField->setGeometry(field);
  m_nameField->show();
  m_nameField->setFocus();
  m_nameField->selectAll();
}

//-----------------------------------------------------------------------------

void LayerList::onRenamed() {
  if (m_renamedCol < 0) return;
  const int col = m_renamedCol;
  m_renamedCol  = -1;
  m_nameField->hide();
  const QString name = m_nameField->text().trimmed();
  if (name.isEmpty() || name == layerName(currentXsheet(), col)) return;
  TStageObjectCmd::rename(TStageObjectId::ColumnId(col), name.toStdString(),
                          TApp::instance()->getCurrentXsheet());
  TApp::instance()->getCurrentXsheet()->notifyXsheetChanged();
}

//-----------------------------------------------------------------------------

void LayerList::openAddMenu(const Row &row, const QPoint &globalPos) {
  // the new layer goes above the current one, if it is in this folder
  const int current = TApp::instance()->getCurrentColumn()->getColumnIndex();
  if (AnimationFolder::getFolder(currentXsheet(), current) != row.m_col)
    selectLayer(row.m_col);

  CommandManager *commands = CommandManager::instance();
  QMenu menu(this);
  auto add = [&](const char *id, const QString &text) {
    QAction *command = commands->getAction(id);
    connect(menu.addAction(text), SIGNAL(triggered()), command,
            SLOT(trigger()));
  };
  add(MI_NewFolderSketchLayer, tr("Esboço (não sai no vídeo)"));
  add(MI_NewFolderLineLayer, AnimationFolder::isLineVector()
                                 ? tr("Linha, em vetor")
                                 : tr("Linha, em pixel"));
  add(MI_NewFolderPaintLayer, tr("Cor, sombra ou luz"));
  menu.addSeparator();
  menu.addAction(commands->getAction(MI_ToggleVectorLine));
  menu.exec(globalPos);
}

//-----------------------------------------------------------------------------

void LayerList::contextMenuEvent(QContextMenuEvent *e) {
  const int i              = rowAt(e->pos());
  CommandManager *commands = CommandManager::instance();
  QMenu menu(this);
  if (i >= 0 && m_rows[i].m_kind != AddRow) {
    selectLayer(m_rows[i].m_col);
    TXsheet *xsh       = currentXsheet();
    TXshColumn *column = xsh->getColumn(m_rows[i].m_col);
    auto add = [&](const char *id, const QString &text) {
      QAction *command = commands->getAction(id);
      QAction *action  = menu.addAction(text);
      action->setEnabled(command->isEnabled());
      connect(action, SIGNAL(triggered()), command, SLOT(trigger()));
    };
    add(MI_Cut, tr("Recortar"));
    add(MI_Copy, tr("Copiar"));
    add(MI_Paste, tr("Colar"));
    add(MI_Clear, tr("Excluir"));
    menu.addSeparator();
    if (column && column->getLevelColumn()) {
      menu.addAction(commands->getAction(MI_ToggleOutOfVideo));
      if (column->getAnimationFolder())
        menu.addAction(commands->getAction(MI_ToggleLooseLayer));
      menu.addSeparator();
    }
    LayerColors::addMenu(&menu, m_rows[i].m_col);
    menu.addSeparator();
    menu.addAction(commands->getAction(MI_Group));
    menu.addAction(commands->getAction(MI_Ungroup));
    menu.addSeparator();
  }
  menu.addAction(commands->getAction(MI_NewAnimationFolder));
  menu.addAction(commands->getAction(MI_NewLineLayer));
  menu.addAction(commands->getAction(MI_NewPaintLayer));
  menu.exec(e->globalPos());
}

//-----------------------------------------------------------------------------

bool LayerList::event(QEvent *e) {
  if (e->type() != QEvent::ToolTip) return QWidget::event(e);
  QHelpEvent *help = static_cast<QHelpEvent *>(e);
  const int i      = rowAt(help->pos());
  QString text;
  if (i >= 0) {
    const Row &row = m_rows[i];
    if (row.m_kind == AddRow)
      text = tr("Adiciona uma camada a esta pasta, com o mesmo tempo.");
    else if (eyeRect(row).contains(help->pos()))
      text = tr("Mostrar ou esconder");
    else if (lockRect(row).contains(help->pos()))
      text = tr("Travar ou destravar");
    else if (row.m_kind == FolderRow && arrowRect(row).contains(help->pos()))
      text = tr("Abrir ou fechar a pasta");
    else
      text = tr("Arraste para mudar de lugar. Clique duas vezes para mudar o "
                "nome.");
  }
  if (text.isEmpty())
    QToolTip::hideText();
  else
    QToolTip::showText(help->globalPos(), text, this);
  return true;
}

//=============================================================================
// LayersPane
//-----------------------------------------------------------------------------

namespace {
class WellFrame final : public QWidget {
public:
  WellFrame(QWidget *parent) : QWidget(parent) {}

protected:
  void paintEvent(QPaintEvent *) override {
    QPainter p(this);
    Atrito::drawWell(p, rect());
  }
};
}  // namespace

LayersPane::LayersPane(QWidget *parent) : QFrame(parent), m_oldOpacity(-1) {
  setObjectName("LayersPane");

  QHBoxLayout *newLay = new QHBoxLayout;
  newLay->setContentsMargins(Margin, Margin, Margin, Margin);
  newLay->setSpacing(4);
  auto addButton = [&](const QString &text, const char *id) {
    AtritoButton *button = AtritoButton::forCommand(id, text, this);
    newLay->addWidget(button, 1);
  };
  addButton(tr("+ Pasta"), MI_NewAnimationFolder);
  addButton(tr("+ Linha"), MI_NewLineLayer);
  addButton(tr("+ Pintura"), MI_NewPaintLayer);

  m_scrollArea = new QScrollArea(this);
  m_scrollArea->setObjectName("LayersScrollArea");
  m_scrollArea->setFrameShape(QFrame::NoFrame);
  m_scrollArea->setWidgetResizable(true);
  m_scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  m_list = new LayerList(m_scrollArea);
  m_scrollArea->setWidget(m_list);

  m_options       = new QWidget(this);
  m_opacityLabel  = new QLabel(m_options);
  m_opacityLabel->setFont(Atrito::textFont(14));
  m_opacitySlider = new AtritoSlider(m_options);
  m_opacitySlider->setRange(0, 100);
  m_opacityField = new QSpinBox(m_options);
  m_opacityField->setRange(0, 100);
  m_opacityField->setFont(Atrito::textFont(14));
  m_opacityField->setButtonSymbols(QAbstractSpinBox::NoButtons);
  m_opacityField->setObjectName("AtritoValue");
  m_opacityField->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
  m_opacityField->setFixedSize(46, 22);
  m_looseButton = new AtritoButton(tr("Tempo solto"), m_options);
  m_looseButton->setCheckable(true);
  m_clipButton = new AtritoButton(tr("Recortar"), m_options);
  m_clipButton->setCheckable(true);
  m_looseButton->setToolTip(
      tr("Ligado, a camada tem um tempo só dela, e vai junto quando a pasta "
         "anda. Desligado, segue a pasta."));
  m_clipButton->setToolTip(
      tr("Ligado, a camada só aparece dentro do desenho da camada de baixo. "
         "Bom para sombra."));

  m_colorBar = new LayerColorBar(m_options);
  connect(m_colorBar, &LayerColorBar::chosen, this, [](int id) {
    LayerColors::set(TApp::instance()->getCurrentColumn()->getColumnIndex(),
                     id);
  });
  QHBoxLayout *opacityLay = new QHBoxLayout;
  opacityLay->setSpacing(6);
  opacityLay->addWidget(m_opacityLabel, 1);
  opacityLay->addWidget(m_opacityField);
  m_opacityLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
  QHBoxLayout *buttonsLay = new QHBoxLayout;
  buttonsLay->setSpacing(4);
  buttonsLay->addWidget(m_looseButton, 1);
  buttonsLay->addWidget(m_clipButton, 1);
  QVBoxLayout *optionsLay = new QVBoxLayout(m_options);
  optionsLay->setContentsMargins(Margin, 8, Margin, Margin);
  optionsLay->setSpacing(4);
  optionsLay->addWidget(m_colorBar);
  optionsLay->addSpacing(4);
  optionsLay->addLayout(opacityLay);
  optionsLay->addWidget(m_opacitySlider);
  optionsLay->addSpacing(4);
  m_blendButton = new AtritoChoice(QString(), m_options);
  m_blendButton->setToolTip(
      tr("Como a camada se mistura com o que está embaixo"));
  optionsLay->addWidget(m_blendButton);
  optionsLay->addLayout(buttonsLay);

  WellFrame *well       = new WellFrame(this);
  QVBoxLayout *wellLay = new QVBoxLayout(well);
  wellLay->setContentsMargins(0, 2, 1, 1);
  wellLay->addWidget(m_scrollArea);
  QVBoxLayout *lay = new QVBoxLayout(this);
  lay->setContentsMargins(0, 0, 0, 0);
  lay->setSpacing(0);
  lay->addLayout(newLay);
  QHBoxLayout *wellLine = new QHBoxLayout;
  wellLine->setContentsMargins(Margin, 0, Margin, 0);
  wellLine->addWidget(well);
  lay->addLayout(wellLine, 1);
  lay->addWidget(m_options);

  connect(m_opacitySlider, SIGNAL(sliderPressed()), SLOT(onOpacityPressed()));
  connect(m_opacitySlider, SIGNAL(valueChanged(int)), SLOT(onOpacityMoved(int)));
  connect(m_opacitySlider, SIGNAL(sliderReleased()), SLOT(onOpacityReleased()));
  connect(m_opacityField, SIGNAL(editingFinished()), SLOT(onOpacityTyped()));
  connect(m_looseButton, SIGNAL(clicked()),
          CommandManager::instance()->getAction(MI_ToggleLooseLayer),
          SLOT(trigger()));
  connect(m_clipButton, SIGNAL(clicked()), SLOT(onClipClicked()));
  connect(m_blendButton, SIGNAL(clicked()), SLOT(onBlendClicked()));
}

//-----------------------------------------------------------------------------

void LayersPane::showEvent(QShowEvent *e) {
  QFrame::showEvent(e);
  TApp *app = TApp::instance();
  connect(app->getCurrentXsheet(), SIGNAL(xsheetChanged()), SLOT(refresh()));
  connect(app->getCurrentXsheet(), SIGNAL(xsheetSwitched()), SLOT(refresh()));
  connect(app->getCurrentScene(), SIGNAL(sceneSwitched()), SLOT(refresh()));
  connect(app->getCurrentScene(), SIGNAL(preferenceChanged(const QString &)),
          SLOT(refresh()));
  connect(app->getCurrentColumn(), SIGNAL(columnIndexSwitched()),
          SLOT(refresh()));
  connect(app->getCurrentFrame(), SIGNAL(frameSwitched()),
          SLOT(refreshPictures()));
  connect(app->getCurrentObject(), SIGNAL(objectChanged(bool)),
          SLOT(refreshPictures()));
  connect(IconGenerator::instance(), SIGNAL(iconGenerated()),
          SLOT(refreshPictures()));
  refresh();
}

//-----------------------------------------------------------------------------

void LayersPane::hideEvent(QHideEvent *e) {
  QFrame::hideEvent(e);
  TApp *app = TApp::instance();
  disconnect(app->getCurrentXsheet(), 0, this, 0);
  disconnect(app->getCurrentScene(), 0, this, 0);
  disconnect(app->getCurrentColumn(), 0, this, 0);
  disconnect(app->getCurrentFrame(), 0, this, 0);
  disconnect(app->getCurrentObject(), 0, this, 0);
  disconnect(IconGenerator::instance(), 0, this, 0);
}

//-----------------------------------------------------------------------------

TXshColumn *LayersPane::currentColumn() const {
  const int col = TApp::instance()->getCurrentColumn()->getColumnIndex();
  TXsheet *xsh  = currentXsheet();
  return xsh && col >= 0 && col < xsh->getColumnCount() ? xsh->getColumn(col)
                                                        : 0;
}

//-----------------------------------------------------------------------------

void LayersPane::refreshPictures() {
  // nothing to see, and time to lose, while it plays
  if (!TApp::instance()->getCurrentFrame()->isPlaying()) m_list->update();
}

//-----------------------------------------------------------------------------

void LayersPane::refresh() {
  m_list->rebuild();

  TXshColumn *column = currentColumn();
  const bool enabled =
      column && (column->getLevelColumn() || column->getFolderColumn()) &&
      !currentXsheet()->isColumnEmpty(column->getIndex());
  m_options->setEnabled(enabled);
  m_colorBar->setCurrent(
      enabled ? LayerColors::getOwnId(currentXsheet(), column->getIndex()) : 0);
  m_opacityLabel->setText(
      enabled ? tr("Opacidade de %1")
                    .arg(layerName(currentXsheet(), column->getIndex()))
              : tr("Opacidade"));
  if (!m_opacitySlider->isSliderDown()) {
    const int percent =
        enabled ? qRound(column->getOpacity() * 100.0 / 255.0) : 100;
    const bool sliderBlocked = m_opacitySlider->blockSignals(true);
    m_opacitySlider->setValue(percent);
    m_opacitySlider->blockSignals(sliderBlocked);
    m_opacityField->setValue(percent);
  }
  // the opacity of a folder takes the place of its layers' one
  const bool byFolder = enabled && column->getParentFolderOpacity() != 255;
  m_opacitySlider->setEnabled(!byFolder);
  m_opacityField->setEnabled(!byFolder);
  const bool isLevel = enabled && column->getLevelColumn();
  m_looseButton->setEnabled(isLevel && column->getAnimationFolder());
  m_looseButton->setChecked(
      isLevel &&
      AnimationFolder::isLoose(currentXsheet(), column->getIndex()));
  m_clipButton->setEnabled(isLevel);
  m_blendButton->setEnabled(isLevel);
  for (const auto &blend : BlendModes)
    if (blend.m_mode ==
        (isLevel ? column->getBlendMode() : TXshColumn::NormalBlend))
      m_blendButton->setText(tr("Mistura: %1").arg(tr(blend.m_name)));
  m_blendButton->update();
  m_clipButton->setChecked(isLevel && column->isAlphaLocked());
}

//-----------------------------------------------------------------------------

void LayersPane::onOpacityPressed() {
  if (TXshColumn *column = currentColumn()) m_oldOpacity = column->getOpacity();
}

void LayersPane::onOpacityMoved(int percent) {
  TXshColumn *column = currentColumn();
  if (!column) return;
  m_opacityField->setValue(percent);
  if (!m_opacitySlider->isSliderDown()) {  // wheel, keys, click on the groove
    setOpacity(percent);
    return;
  }
  column->setOpacity(qRound(percent * 255.0 / 100.0));
  TApp::instance()->getCurrentScene()->notifySceneChanged();
}

void LayersPane::onOpacityReleased() {
  TXshColumn *column = currentColumn();
  if (!column || m_oldOpacity < 0) return;
  column->setOpacity(m_oldOpacity);
  m_oldOpacity = -1;
  setOpacity(m_opacitySlider->value());
}

void LayersPane::onOpacityTyped() {
  m_opacityField->clearFocus();
  setOpacity(m_opacityField->value());
}

void LayersPane::onBlendClicked() {
  TXshColumn *column = currentColumn();
  if (!column) return;
  QMenu menu(m_blendButton);
  for (const auto &blend : BlendModes) {
    const QString help = blend.m_help[0] ? " (" + tr(blend.m_help) + ")" : "";
    QAction *action    = menu.addAction(tr(blend.m_name) + help);
    action->setData((int)blend.m_mode);
    action->setCheckable(true);
    action->setChecked(column->getBlendMode() == blend.m_mode);
  }
  menu.setMinimumWidth(m_blendButton->width());
  QAction *action =
      menu.exec(m_blendButton->mapToGlobal(QPoint(0, m_blendButton->height())));
  if (!action) return;
  const TXshColumn::BlendMode mode =
      (TXshColumn::BlendMode)action->data().toInt();
  if (mode == column->getBlendMode()) return;
  LayerBlendUndo *undo =
      new LayerBlendUndo(column->getIndex(), column->getBlendMode(), mode);
  undo->redo();
  TUndoManager::manager()->add(undo);
}

//-----------------------------------------------------------------------------

void LayersPane::onClipClicked() {
  TXshColumn *column = currentColumn();
  if (!column) return;
  LayerClipUndo *undo =
      new LayerClipUndo(column->getIndex(), !column->isAlphaLocked());
  undo->redo();
  TUndoManager::manager()->add(undo);
}

void LayersPane::setOpacity(int percent) {
  TXshColumn *column = currentColumn();
  if (!column) return;
  const int opacity = qRound(percent * 255.0 / 100.0);
  if (qRound(column->getOpacity() * 100.0 / 255.0) == percent) return;
  LayerOpacityUndo *undo =
      new LayerOpacityUndo(column->getIndex(), column->getOpacity(), opacity);
  undo->redo();
  TUndoManager::manager()->add(undo);
}

//=============================================================================

void drawLayerEye(QPainter &p, const QRect &rect, const QColor &color,
                  bool open) {
  drawEye(p, rect, color, open);
}

void toggleLayerEye(int col) {
  TXshColumn *column = col >= 0 ? currentXsheet()->getColumn(col) : nullptr;
  if (!column || column->getPegbarColumn()) return;
  column->setCamstandVisible(!column->isCamstandVisible(false));
  if (Preferences::instance()->isUnifyColumnVisibilityTogglesEnabled())
    column->setPreviewVisible(column->isCamstandVisible(false));
  notifyLayersChanged();
  if (column->getSoundColumn() || column->getFolderColumn())
    TApp::instance()->getCurrentXsheet()->notifyXsheetSoundChanged();
}
