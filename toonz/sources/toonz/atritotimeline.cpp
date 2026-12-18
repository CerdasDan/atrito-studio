// Atrito Studio: the look of the timeline. Only names and drawings. A folder is
// a tall row with the pictures of its drawings, each one as long as it lasts;
// the layers are thin rows under it.
// The vertical xsheet keeps the look and the code of Tahoma2D.

#include <algorithm>
#include "atritotimeline.h"
#include "atritobranding.h"
#include "atritowidgets.h"
#include "animationfolder.h"
#include "atritoscene.h"
#include "layercolors.h"
#include "layerspanel.h"

// Tnz6 includes
#include "tapp.h"
#include "cellselection.h"
#include "columnselection.h"
#include "keyframeselection.h"
#include "menubarcommandids.h"
#include "xsheetviewer.h"
#include "xshcellviewer.h"
#include "xshcolumnviewer.h"
#include "xshrowviewer.h"
#include "xsheetdragtool.h"
#include "onionskinmaskgui.h"

// TnzQt includes
#include "toonzqt/gutil.h"
#include "toonzqt/icongenerator.h"
#include "toonzqt/menubarcommand.h"
#include "toonzqt/tselectionhandle.h"

// TnzLib includes
#include "toonz/columnfan.h"
#include "toonz/onionskinmask.h"
#include "toonz/preferences.h"
#include "toonz/sceneproperties.h"
#include "toonz/tframehandle.h"
#include "toonz/tonionskinmaskhandle.h"
#include "toonz/toonzscene.h"
#include "toonz/tscenehandle.h"
#include "toonz/tstageobject.h"
#include "toonz/txsheet.h"
#include "toonz/txsheethandle.h"
#include "toonz/txshcell.h"
#include "toonz/txshcolumn.h"
#include "toonz/txshfoldercolumn.h"
#include "toonz/txshlevelcolumn.h"
#include "toonz/txshsimplelevel.h"
#include "toutputproperties.h"

// Qt includes
#include <QCache>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QMenu>
#include <QPainter>
#include <QPaintEvent>
#include <QStyle>
#include <QToolButton>

//=============================================================================

namespace {

using Atrito::Yellow;
const int FolderRow = 40;  // the layers have the height of the cells

// For the layers that are folded
QBrush dots(const QColor &color) {
  QImage tile(4, 4, QImage::Format_RGB32);
  for (int y = 0; y < 4; y++)
    for (int x = 0; x < 4; x++)
      tile.setPixelColor(x, y,
                         (x / 2 + y / 2) % 2 ? color : atritoLook().well);
  return QBrush(tile);
}

bool isDrawing(const TXshCell &cell) {
  return !cell.isEmpty() && !cell.getFrameId().isStopFrame();
}

// What the layers of a folder show together in a frame, on white paper
void drawFolderPicture(QPainter &p, const QRect &rect, TXsheet *xsh, int folder,
                       int row) {
  p.fillRect(rect.adjusted(-1, -1, 1, 1), Qt::black);
  p.fillRect(rect, Qt::white);
  const std::vector<int> layers = AnimationFolder::getLayers(xsh, folder);
  p.setCompositionMode(QPainter::CompositionMode_Multiply);
  for (int i = (int)layers.size() - 1; i >= 0; i--) {
    TXshColumn *column = xsh->getColumn(layers[i]);
    if (!column->isCamstandVisible(false)) continue;
    const TXshCell cell = xsh->getCell(row, layers[i]);
    if (!isDrawing(cell) || !cell.getSimpleLevel()) continue;
    const QPixmap icon = IconGenerator::instance()->getIcon(
        cell.m_level.getPointer(), cell.getFrameId(), false);
    if (icon.isNull()) continue;
    static QCache<qint64, QPixmap> cache(600);
    QPixmap *fitted = cache.object(icon.cacheKey());
    if (!fitted) {
      fitted = new QPixmap(
          AtritoScene::cropToVideo(icon, cell.getSimpleLevel())
              .scaled(rect.size(), Qt::KeepAspectRatio,
                      Qt::SmoothTransformation));
      fitted->setDevicePixelRatio(1.0);
      cache.insert(icon.cacheKey(), fitted);
    }
    p.drawPixmap(rect.center().x() + 1 - fitted->width() / 2,
                 rect.center().y() + 1 - fitted->height() / 2, *fitted);
  }
  p.setCompositionMode(QPainter::CompositionMode_SourceOver);
}


QPainterPath icon(const QList<QPolygonF> &shapes) {
  QPainterPath path;
  for (const QPolygonF &shape : shapes) {
    path.addPolygon(shape);
    path.closeSubpath();
  }
  return path;
}

typedef QPolygonF Shape;
typedef QPointF Pt;

}  // namespace

//=============================================================================
// XsheetViewer: the layers shown in the row of their folder
//-----------------------------------------------------------------------------

void XsheetViewer::updateMergedLayers() {
  TXsheet *xsh = getXsheet();
  if (!xsh || orientation()->isVerticalTimeline()) return;
  std::map<int, int> merged;
  for (int c = 0; c < xsh->getColumnCount(); c++) {
    TXshColumn *column = xsh->getColumn(c);
    if (!column || !column->isAnimationFolder()) continue;
    // an open folder lists its layers
    if (column->getFolderColumn()->isExpanded()) continue;
    if (AnimationFolder::getTimingLayer(xsh, c) < 0) continue;
    for (int layer : AnimationFolder::getLayers(xsh, c)) {
      TXshColumn *layerColumn = xsh->getColumn(layer);
      if (!layerColumn || !layerColumn->getLevelColumn() ||
          AnimationFolder::isLoose(xsh, layer))
        continue;
      // a layer that moves on its own shows its keys
      TStageObject *obj = xsh->getStageObject(TStageObjectId::ColumnId(layer));
      int k0, k1;
      if (obj && obj->getKeyframeRange(k0, k1)) continue;
      merged[layer] = c;
    }
  }
  ColumnFan *fan = xsh->getColumnFan(orientation());
  fan->setMergedColumns(merged, xsh->getColumnCount());
  std::map<int, int> sizes;
  for (int c = 0; c < xsh->getColumnCount(); c++)
    if (xsh->getColumn(c) && xsh->getColumn(c)->getFolderColumn())
      sizes[c] = FolderRow;
  fan->setSizes(sizes, xsh->getColumnCount());
}

//-----------------------------------------------------------------------------
// The row of a folder stands for a layer of it: the current one, or else the
// first one that goes in the video

int XsheetViewer::getRowLayer(int col) const {
  TXsheet *xsh = getXsheet();
  if (!xsh || col < 0 || !xsh->getColumn(col) ||
      !xsh->getColumn(col)->isAnimationFolder())
    return col;
  auto follows = [&](int layer) {
    return layer >= 0 && layer != col && xsh->getColumn(layer) &&
           xsh->getColumn(layer)->getLevelColumn() &&
           AnimationFolder::getFolder(xsh, layer) == col &&
           !AnimationFolder::isLoose(xsh, layer);
  };
  if (follows(getCurrentColumn())) return getCurrentColumn();
  int first = -1;
  for (int layer : AnimationFolder::getLayers(xsh, col)) {
    if (!follows(layer)) continue;
    if (first < 0) first = layer;
    if (!xsh->getColumn(layer)->isOutOfVideo()) return layer;
  }
  return first < 0 ? col : first;
}

//=============================================================================
// CellArea
//-----------------------------------------------------------------------------

// The end of a drawing can be grabbed from both sides of the line where it
// ends, in any layer, selected or not.

XsheetGUI::CellArea::DrawingEdge XsheetGUI::CellArea::drawingEdgeAt(
    const QPoint &pos) const {
  DrawingEdge edge;
  if (m_viewer->orientation()->isVerticalTimeline() ||
      Preferences::instance()->getDragCellsBehaviour() == 2)
    return edge;
  const CellPosition cell = m_viewer->xyToPosition(pos);
  TXsheet *xsh            = m_viewer->getXsheet();
  const int col           = cell.layer();
  TXshColumn *column      = col < 0 ? 0 : xsh->getColumn(col);
  if (!column || column->isLocked() || !column->getLevelColumn()) return edge;

  // keys have their own handles, in the lower part of the row
  const int width = m_viewer->rowToFrameAxis(1);
  const int line  = m_viewer->rowToFrameAxis(cell.frame());
  const int after = std::min(6, width / 4), before = std::min(10, width * 2 / 5);
  int last = -1;
  if (pos.x() - line < after)
    last = cell.frame() - 1;
  else if (line + width - pos.x() <= before)
    last = cell.frame();
  // a drawing held for several frames leaves more room for the handle
  if (last < 0 && cell.frame() > 0 &&
      line + width - pos.x() <= std::min(18, width) &&
      isDrawing(xsh->getCell(cell.frame(), col)) &&
      xsh->getCell(cell.frame() - 1, col) == xsh->getCell(cell.frame(), col))
    last = cell.frame();
  // and so does the blank after the last one
  if (last < 0 && cell.frame() > 0 && pos.x() - line < std::min(12, width) &&
      xsh->getCell(cell.frame(), col).isEmpty())
    last = cell.frame() - 1;
  if (last < 0 || last >= xsh->getFrameCount()) return edge;

  const TXshCell drawing = xsh->getCell(last, col);
  if (!isDrawing(drawing) || (last + 1 < xsh->getFrameCount() &&
                              xsh->getCell(last + 1, col) == drawing))
    return edge;
  int first = last;
  while (first > 0 && xsh->getCell(first - 1, col) == drawing) first--;
  edge.m_r0  = first;
  edge.m_r1  = last;
  edge.m_col = col;
  return edge;
}

bool XsheetGUI::CellArea::selectWholeDrawing(int row, int col) {
  TXsheet *xsh       = m_viewer->getXsheet();
  TXshColumn *column = col < 0 ? 0 : xsh->getColumn(col);
  if (m_viewer->orientation()->isVerticalTimeline() || !column ||
      !column->getLevelColumn() || column->isLocked())
    return false;
  TCellSelection *selection = m_viewer->getCellSelection();
  // several drawings chosen before are moved by the tool for several cells
  int r0, c0, r1, c1;
  selection->getSelectedCells(r0, c0, r1, c1);
  if (!selection->isEmpty() && selection->isCellSelected(row, col) &&
      (c0 != c1 || !(xsh->getCell(r0, c0) == xsh->getCell(r1, c0))))
    return false;
  const TXshCell drawing = xsh->getCell(row, col);
  if (!isDrawing(drawing)) return false;
  int first = row, last = row;
  while (first > 0 && xsh->getCell(first - 1, col) == drawing) first--;
  while (last + 1 < xsh->getFrameCount() &&
         xsh->getCell(last + 1, col) == drawing)
    last++;
  m_viewer->getKeyframeSelection()->selectNone();
  selection->selectCells(first, col, last, col);
  selection->makeCurrent();
  TApp::instance()->getCurrentSelection()->notifySelectionChanged();
  return true;
}

// Once the drag starts the timings differ, so who follows is decided before

void XsheetGUI::CellArea::grabEdge(const DrawingEdge &edge) {
  m_edge = edge;
  m_edgeFollowers.clear();
  TXsheet *xsh     = m_viewer->getXsheet();
  const int folder = AnimationFolder::getFolder(xsh, edge.m_col);
  if (folder < 0 || AnimationFolder::isLoose(xsh, edge.m_col)) return;
  m_edgeFollowers.push_back(folder);
  for (int layer : AnimationFolder::getLayers(xsh, folder))
    if (!AnimationFolder::isLoose(xsh, layer)) m_edgeFollowers.push_back(layer);
}

void XsheetGUI::CellArea::setHighlightedEdge(const DrawingEdge &edge) {
  if (edge.isValid())
    setCursor(Qt::SplitHCursor);
  else if (m_edge.isValid())
    unsetCursor();
  if (edge == m_edge) return;
  m_edge = edge;
  update();
}

//-----------------------------------------------------------------------------

void XsheetGUI::CellArea::drawTimeline(QPainter &p, const QRect &toBeUpdated) {
  TXsheet *xsh         = m_viewer->getXsheet();
  const Orientation *o = m_viewer->orientation();
  ColumnFan *fan       = xsh->getColumnFan(o);

  m_levelExtenderRect      = QRect();
  m_upperLevelExtenderRect = QRect();
  const AtritoLook &look = atritoLook();
  const bool lightTheme  = Preferences::instance()->getIconTheme();
  p.fillRect(toBeUpdated, look.well);

  CellRange visible = m_viewer->xyRectToRange(toBeUpdated);
  const int r0      = std::max(0, visible.from().frame());
  const int r1      = visible.to().frame();
  const int c0      = visible.from().layer();
  const int c1 = std::min(visible.to().layer(), xsh->getColumnCount() - 1);

  const int frameCount = xsh->getFrameCount();
  const bool onScene   = TApp::instance()->getCurrentFrame()->isEditingScene();
  const int currentRow = m_viewer->getCurrentRow();
  const int currentCol = fan->getShownColumn(m_viewer->getCurrentColumn());

  QFont font = Atrito::textFont(13);
  QFontMetrics metrics(font);

  TCellSelection *selection = m_viewer->getCellSelection();
  int s0 = 0, sc0 = 0, s1 = -1, sc1 = -1;
  if (!selection->isEmpty()) selection->getSelectedCells(s0, sc0, s1, sc1);
  if (sc0 > sc1) std::swap(sc0, sc1);

  for (int col = c0; col <= c1; col++) {
    if (!fan->isVisible(col)) continue;
    const int top = m_viewer->positionToXY(CellPosition(0, col)).y();
    const int rowHeight = fan->getSize(col);
    if (!fan->isActive(col)) {
      p.fillRect(toBeUpdated.left(), top, toBeUpdated.width(),
                 o->foldedCellSize(), dots(look.line));
      continue;
    }
    p.fillRect(toBeUpdated.left(), top + rowHeight - 1, toBeUpdated.width(), 1,
               look.line);
    if (col < 0) continue;

    TXshColumn *column = xsh->getColumn(col);
    if (!column) continue;
    if (column->getSoundTextColumn()) {
      drawSoundTextColumn(p, r0, r1, col);
      continue;
    }
    if (column->getSoundColumn()) {
      for (int row = r0; row <= r1; row++) drawSoundCell(p, row, col, false);
      continue;
    }

    int source        = col;
    const bool folder = column->getFolderColumn() != 0;
    if (folder)
      source = column->isAnimationFolder()
                   ? AnimationFolder::getTimingLayer(xsh, col)
                   : -1;
    // while the end of a drawing is dragged, the whole folder shows the result
    if (getDragTool() && m_edge.isValid() &&
        std::find(m_edgeFollowers.begin(), m_edgeFollowers.end(), col) !=
            m_edgeFollowers.end())
      source = m_edge.m_col;
    TXshCellColumn *cells =
        source >= 0 ? xsh->getColumn(source)->getCellColumn() : 0;
    if (!cells) continue;
    const QColor label = LayerColors::get(xsh, col);

    int row = r0;
    while (row > 0 && isDrawing(xsh->getCell(row, source)) &&
           xsh->getCell(row - 1, source) == xsh->getCell(row, source))
      row--;
    while (row <= r1 && row < frameCount) {
      const TXshCell cell = xsh->getCell(row, source);
      if (!isDrawing(cell)) {
        row++;
        continue;
      }
      int end = row + 1;
      while (end < frameCount && xsh->getCell(end, source) == cell) end++;

      const int x0 = m_viewer->rowToFrameAxis(row),
                x1 = m_viewer->rowToFrameAxis(end);
      const bool current = onScene && col == currentCol && row <= currentRow &&
                           currentRow < end;
      // a drawing that no longer exists
      TXshSimpleLevel *sl = cell.getSimpleLevel();
      const bool missing  = sl && !sl->isFid(cell.getFrameId());

      if (folder) {
        const QRect box(x0, top + 2, x1 - x0, rowHeight - 5);
        const QColor face = current      ? QColor(Qt::white)
                            : label.isValid()
                                ? LayerColors::over(label, Qt::white, 0.6)
                            : lightTheme ? look.body
                                         : QColor(0xc9, 0xc9, 0xc9);
        p.fillRect(box, Qt::black);
        p.fillRect(box.adjusted(1, 1, -1, -1), QColor(0x8a, 0x8a, 0x8a));
        p.fillRect(box.adjusted(1, 1, -3, -3), Qt::white);
        p.fillRect(box.adjusted(3, 3, -3, -3), face);
        const QString number =
            QString::fromStdString(cell.getFrameId().expand(TFrameId::NO_PAD));
        p.setPen(missing ? Qt::red : Qt::black);
        p.setFont(font);
        const bool picture = box.width() >= 68;
        const QRect text(box.x() + 1, box.y(),
                         picture ? 22 : box.width() - 2, box.height());
        if (metrics.horizontalAdvance(number) <= box.width() - 2)
          p.drawText(text, Qt::AlignCenter | Qt::TextSingleLine, number);
        if (picture)
          drawFolderPicture(p, QRect(box.x() + 26, box.y() + 5, 38, 25), xsh,
                            col, row);
      } else {
        const QRect strip(x0, top + 4, x1 - x0, rowHeight - 9);
        p.fillRect(strip, Qt::black);
        p.fillRect(strip.adjusted(1, 1, -1, -1),
                   missing                 ? QColor(0xc8, 0x3c, 0x3c)
                   : current && lightTheme ? look.ink
                   : current               ? QColor(0xf1, 0xef, 0xe8)
                   : label.isValid()       ? label
                   : lightTheme            ? look.shade
                                           : QColor(0x7d, 0x7d, 0x7d));
      }

      // the handle that changes how long the drawing lasts
      const bool hot = m_edge.isValid() && m_edge.m_r1 == end - 1 &&
                       fan->getShownColumn(m_edge.m_col) == col;
      if (!getDragTool() && hot) {
        const QRect handle(x1 - 6, top + 1, 11, rowHeight - 3);
        Atrito::drawRaised(p, handle, Qt::white);
        p.fillRect(handle.center().x(), handle.center().y() - 4, 1, 9,
                   Qt::black);
      }

      row = end;
    }

    for (int r = r0; r <= r1; r++) {
      const int markId = cells->getCellMark(r);
      if (markId >= 0)
        drawCellMarker(p, markId,
                       QRect(m_viewer->rowToFrameAxis(r), top,
                             m_viewer->rowToFrameAxis(1) - 1, rowHeight - 2),
                       true, true);
    }
    if (column->hasLoops())
      for (int r = r0; r <= r1; r++) drawLoopFrameMarker(p, r, col);
  }

  // several cells selected: a frame around them, and the handle that repeats
  // them at the end
  if (s1 >= s0 && sc1 >= 0 && !m_viewer->areSoundCellsSelected()) {
    const int y0 = m_viewer->positionToXY(CellPosition(0, sc1)).y();
    const int y1 =
        m_viewer->positionToXY(CellPosition(0, std::max(0, sc0))).y() +
        fan->getSize(std::max(0, sc0)) - 1;
    const int x0 = m_viewer->rowToFrameAxis(s0),
              x1 = m_viewer->rowToFrameAxis(s1 + 1);
    const QRect area(x0, std::min(y0, y1), x1 - x0, std::abs(y1 - y0));
    if (s1 > s0 || fan->getShownColumn(sc0) != fan->getShownColumn(sc1)) {
      p.setPen(Qt::NoPen);
      p.fillRect(area, QColor(0xed, 0xff, 0x00, 70));
      Atrito::drawFrame(p, area.adjusted(3, 3, -3, -3), Yellow);
      p.setPen(Qt::black);
      p.drawRect(area.adjusted(0, 0, -1, -1));
    }
    // one drawing has its own handle; this one repeats several of them
    bool several = fan->getShownColumn(sc0) != fan->getShownColumn(sc1);
    for (int r = s0 + 1; r <= s1 && !several; r++)
      several = xsh->getCell(r, sc0) != xsh->getCell(s0, sc0);
    if (several && Preferences::instance()->getDragCellsBehaviour() != 2) {
      m_levelExtenderRect = QRect(x1 - 1, area.top() + 2, 6, area.height() - 4);
      p.fillRect(m_levelExtenderRect.adjusted(0, 0, 0, 0), Yellow);
      p.fillRect(m_levelExtenderRect.x() + 2, area.center().y() - 4, 2, 8,
                 Qt::black);
    }
  }

  if (Preferences::instance()->isShowKeyframesOnXsheetCellAreaEnabled())
    drawKeyframe(p, toBeUpdated);
  drawNotes(p, toBeUpdated);

  if (onScene) {
    const int x0     = m_viewer->rowToFrameAxis(currentRow),
              x1     = m_viewer->rowToFrameAxis(currentRow + 1);
    const int bottom = height();
    const int middle = (x0 + x1) / 2;
    p.fillRect(middle - 2, 0, 4, bottom, Qt::black);
    p.fillRect(middle - 1, 0, 2, bottom, Yellow);
  }

  if (getDragTool()) getDragTool()->drawCellsArea(p);
}

//=============================================================================
// RowArea: the ruler
//-----------------------------------------------------------------------------

void XsheetGUI::RowArea::drawTimelineRuler(QPainter &p,
                                           const QRect &toBeUpdated) {
  const Orientation *o = m_viewer->orientation();
  CellRange visible    = m_viewer->xyRectToRange(toBeUpdated);
  const int r0         = std::max(0, visible.from().frame() - 1);
  const int r1         = visible.to().frame();
  const bool onScene   = TApp::instance()->getCurrentFrame()->isEditingScene();
  const int currentRow = onScene ? m_viewer->getCurrentRow() : -1;
  const int bottom     = height();

  const AtritoLook &look = atritoLook();
  p.fillRect(toBeUpdated, look.body);
  p.fillRect(toBeUpdated.left(), bottom - 1, toBeUpdated.width(), 1, Qt::black);

  int distance, offset, secDistance;
  TApp::instance()->getCurrentScene()->getScene()->getProperties()->getMarkers(
      distance, offset, secDistance);
  if (distance <= 0) distance = 6;

  p.setFont(Atrito::textFont(13));
  QFontMetrics metrics(p.font());
  const int frameWidth = m_viewer->rowToFrameAxis(1);
  // when the frames are narrow, less numbers
  int step = distance;
  while (step * frameWidth < metrics.horizontalAdvance("0000")) step += distance;
  if (frameWidth >= 40) step = 1;

  p.setPen(look.ink);
  for (int row = r0; row <= r1; row++) {
    const int frame = row + 1;
    const int tick  = frame % distance == 0 ? 6 : 3;
    if (frameWidth >= 6 || tick == 6)
      p.fillRect(m_viewer->rowToFrameAxis(frame), bottom - 1 - tick, 1, tick,
                 look.ink);
    if (row != 0 && frame % step != 0) continue;
    // the current frame has its own number
    if (onScene && std::abs(row - currentRow) * frameWidth < 22) continue;
    const QRect cell(m_viewer->rowToFrameAxis(row), 0, frameWidth, bottom - 5);
    p.drawText(cell.adjusted(-20, 0, 20, 0),
               Qt::AlignCenter | Qt::TextSingleLine, QString::number(frame));
  }

  if (onScene) {
    const int x0 = m_viewer->rowToFrameAxis(currentRow),
              x1 = m_viewer->rowToFrameAxis(currentRow + 1);
    const QString number = QString::number(currentRow + 1);
    const int width      = std::max(x1 - x0, metrics.horizontalAdvance(number) + 4);
    const QRect box((x0 + x1 - width) / 2, 0, width, bottom);
    p.fillRect(box, Qt::black);
    p.fillRect(box.adjusted(1, 0, -1, -1), Yellow);
    QFont boldFont = p.font();
    boldFont.setBold(true);
    p.setFont(boldFont);
    p.setPen(Qt::black);
    p.drawText(box.adjusted(-4, 0, 4, -1), Qt::AlignCenter | Qt::TextSingleLine,
               number);
  }

  if (onScene &&
      CommandManager::instance()->getAction(MI_ShiftTrace)->isChecked())
    drawShiftTraceMarker(p);
  else if (onScene && Preferences::instance()->isOnionSkinEnabled()) {
    // the frames shown through the paper, with the colors of the onion skin
    OnionSkinMask mask =
        TApp::instance()->getCurrentOnionSkin()->getOnionSkinMask();
    TPixel32 front, back;
    bool inksOnly;
    Preferences::instance()->getOnionData(front, back, inksOnly);
    const QRect dot = o->rect(PredefinedRect::ONION_DOT);
    auto draw       = [&](int row, const QColor &color) {
      if (row < 0 || row == currentRow) return;
      const QRect rect(m_viewer->rowToFrameAxis(row) + (frameWidth - 6) / 2,
                       dot.top(), dot.width(), dot.height());
      p.fillRect(rect, color);
    };
    if (mask.isEnabled()) {
      std::vector<std::pair<int, double>> rows;
      mask.getAll(currentRow, rows, m_viewer->getXsheet(),
                  m_viewer->getCurrentColumn());
      for (const std::pair<int, double> &row : rows) {
        const TPixel32 color = row.first < currentRow ? back : front;
        draw(row.first, QColor(color.r, color.g, color.b));
      }
    }
  }

  drawNavigationTags(p, r0, r1);
  if (XsheetGUI::isPlayRangeEnabled()) drawPlayRange(p, r0, r1);
}

//=============================================================================
// ColumnArea: the names
//-----------------------------------------------------------------------------

QRect timelineEyeRect(int width, int top, int rowHeight, bool hasColor) {
  const int right = width - 1 - (hasColor ? 10 : 2);
  return QRect(right - 24, top + (rowHeight - 1) / 2 - 9, 24, 19);
}

void XsheetGUI::ColumnArea::drawTimelineNames(QPainter &p,
                                              const QRect &toBeUpdated) {
  TXsheet *xsh         = m_viewer->getXsheet();
  const Orientation *o = m_viewer->orientation();
  ColumnFan *fan       = xsh->getColumnFan(o);
  CellRange visible    = m_viewer->xyRectToRange(toBeUpdated);
  const int c0         = visible.from().layer();
  const int c1 = std::min(visible.to().layer(), xsh->getColumnCount() - 1);
  const int currentCol = fan->getShownColumn(m_viewer->getCurrentColumn());
  const int right      = width() - 1;
  const AtritoLook &look = atritoLook();

  p.fillRect(toBeUpdated, look.body);
  const QFont font = Atrito::textFont(13);
  QFont boldFont   = Atrito::textFont(15);
  boldFont.setBold(true);

  for (int col = c0; col <= c1; col++) {
    if (!fan->isVisible(col)) continue;
    const int top = m_viewer->positionToXY(CellPosition(0, col)).y();
    if (!fan->isActive(col)) {
      p.fillRect(0, top, right, o->foldedCellSize(), dots(look.line));
      continue;
    }
    TXshColumn *column  = col >= 0 ? xsh->getColumn(col) : 0;
    const bool selected =
        col == currentCol || m_viewer->getColumnSelection()->isColumnSelected(col);
    const int rowHeight = fan->getSize(col);
    QColor fg           = selected ? QColor(Qt::white) : look.ink;
    if (column && !column->isCamstandVisible()) fg = look.off;

    const QRect line(0, top, right, rowHeight - 1);
    if (selected) {
      p.fillRect(line, Qt::black);
      p.fillRect(line.adjusted(1, 1, -1, -1), look.active);
    } else if (column && column->getFolderColumn()) {
      p.fillRect(line, look.shade);
      p.fillRect(line.adjusted(0, 0, -1, -1), look.light);
      p.fillRect(line.adjusted(1, 1, -1, -1), look.body);
    }
    const QColor label = LayerColors::get(xsh, col);
    if (label.isValid()) {
      // where the cells begin, for the colors to be in a column
      p.fillRect(QRect(right - 8, top, 8, rowHeight - 1), Qt::black);
      p.fillRect(QRect(right - 7, top + 1, 7, rowHeight - 3), label);
    }

    QString name = QString::fromStdString(
        xsh->getStageObject(m_viewer->getObjectId(col))->getName());
    const int depth = column ? column->folderDepth() : 0;
    int x           = 10 + 18 * depth;
    // room for the lamp
    if (depth == 0 && !(column && column->getFolderColumn())) x += 9;
    const int middle = top + (rowHeight - 1) / 2;
    p.setFont(font);
    if (selected)
      Atrito::drawLamp(
          p, column && column->getFolderColumn()
                 ? QPoint(6, top + 7)
                 : QPoint(depth > 0 ? x - 11 : 6, middle));
    if (column && column->getFolderColumn()) {
      Atrito::drawArrow(p, QPoint(x + 5, middle),
                        column->getFolderColumn()->isExpanded(), fg);
      x += 18;
      p.setFont(boldFont);
    } else if (column && column->getSoundColumn()) {
      const QPainterPath speaker = icon(
          {Shape({Pt(0, 4), Pt(4, 4), Pt(9, 0), Pt(9, 13), Pt(4, 9), Pt(0, 9)})});
      p.setRenderHint(QPainter::Antialiasing);
      p.fillPath(speaker.translated(x, middle - 6.5), fg);
      x += 18;
    } else if (depth > 0) {
      if (AnimationFolder::isLoose(xsh, col)) name += QObject::tr(", solta");
    }
    p.setRenderHint(QPainter::Antialiasing, false);
    const QRect eye =
        timelineEyeRect(width(), top, rowHeight, label.isValid());
    if (column && !column->getPegbarColumn())
      drawLayerEye(p, eye, fg, column->isCamstandVisible(false));
    p.setPen(fg);
    const QRect area(x, top, eye.left() - x - 4, rowHeight - 1);
    p.drawText(area, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine,
               QFontMetrics(p.font())
                   .elidedText(name, Qt::ElideRight, area.width()));
  }
  p.fillRect(right, toBeUpdated.top(), 1, toBeUpdated.height(), Qt::black);

  if (getDragTool()) getDragTool()->drawColumnsArea(p);
}

//=============================================================================
// TimelineBar
//-----------------------------------------------------------------------------

TimelineBar::TimelineBar(QWidget *parent) : QWidget(parent) {
  setObjectName("TimelineBar");
  setFixedHeight(Height);
  QHBoxLayout *layout = new QHBoxLayout(this);
  layout->setContentsMargins(8, 0, 8, 0);
  layout->setSpacing(6);

  const QPainterPath back =
      icon({Shape({Pt(12, 2), Pt(12, 14), Pt(3, 8)})});
  const QPainterPath forward = icon({Shape({Pt(4, 2), Pt(4, 14), Pt(13, 8)})});
  const QPainterPath first =
      icon({Shape({Pt(2, 2), Pt(4, 2), Pt(4, 14), Pt(2, 14)}),
            Shape({Pt(14, 2), Pt(14, 14), Pt(5, 8)})});
  const QPainterPath last =
      icon({Shape({Pt(12, 2), Pt(14, 2), Pt(14, 14), Pt(12, 14)}),
            Shape({Pt(2, 2), Pt(2, 14), Pt(11, 8)})});
  auto add = [&](const char *command, const QPainterPath &path) {
    AtritoButton *button = AtritoButton::forCommand(command, QString(), this);
    button->setIconPath(path);
    button->setFixedSize(button->sizeHint());
    layout->addWidget(button);
    return button;
  };
  add(MI_FirstFrame, first);
  add(MI_PrevFrame, back);
  m_play = new AtritoButton(QString(), this);
  m_play->setIconPath(icon({Shape({Pt(3, 1), Pt(14, 8), Pt(3, 15)})}));
  m_play->setFixedSize(46, 30);
  layout->addWidget(m_play);
  add(MI_NextFrame, forward);
  add(MI_LastFrame, last);

  QFont boldFont = Atrito::textFont(14);
  boldFont.setBold(true);
  m_frameLabel = new QLabel(this);
  m_frameLabel->setObjectName("TimelineFrame");
  m_frameLabel->setFont(boldFont);
  m_frameLabel->setFixedHeight(26);
  layout->addSpacing(4);
  layout->addWidget(m_frameLabel);
  layout->addSpacing(10);
  m_rateButton = new QToolButton(this);
  m_rateButton->setObjectName("TimelineRate");
  m_rateButton->setFont(Atrito::textFont(14));
  m_rateButton->setFocusPolicy(Qt::NoFocus);
  m_rateButton->setToolTip(tr("Trocar a velocidade"));
  layout->addWidget(m_rateButton);
  layout->addStretch(1);

  const struct {
    const char *m_command;
    QString m_name;
  } operations[] = {{MI_NewDrawing, tr("+ Desenho novo")},
                    {MI_DuplicateDrawing, tr("Duplicar")},
                    {MI_HoldLonger, tr("Segurar mais 1")},
                    {MI_HoldShorter, tr("Segurar menos 1")},
                    {MI_Dup, tr("Repetir")}};
  for (const auto &operation : operations)
    layout->addWidget(AtritoButton::forCommand(operation.m_command,
                                               operation.m_name, this));

  TApp *app = TApp::instance();
  connect(m_play, &QAbstractButton::clicked, this, [app]() {
    CommandManager::instance()->execute(
        app->getCurrentFrame()->isPlaying() ? MI_Pause : MI_Play);
  });
  connect(m_rateButton, SIGNAL(clicked()), this, SLOT(onRateClicked()));
  connect(app->getCurrentFrame(), SIGNAL(frameSwitched()), this,
          SLOT(refresh()));
  connect(app->getCurrentFrame(), SIGNAL(isPlayingStatusChanged()), this,
          SLOT(refresh()));
  connect(app->getCurrentXsheet(), SIGNAL(xsheetChanged()), this,
          SLOT(refresh()));
  connect(app->getCurrentXsheet(), SIGNAL(xsheetSwitched()), this,
          SLOT(refresh()));
  connect(app->getCurrentScene(), SIGNAL(sceneChanged()), this,
          SLOT(refresh()));
  connect(app->getCurrentScene(), SIGNAL(sceneSwitched()), this,
          SLOT(refresh()));
}

//-----------------------------------------------------------------------------

void TimelineBar::paintEvent(QPaintEvent *) {
  QPainter p(this);
  p.fillRect(rect(), Atrito::paperColor());
}

void TimelineBar::showEvent(QShowEvent *) { refresh(); }

//-----------------------------------------------------------------------------

void TimelineBar::refresh() {
  if (!isVisible()) return;
  TApp *app    = TApp::instance();
  TXsheet *xsh = app->getCurrentXsheet()->getXsheet();
  if (!xsh || !app->getCurrentScene()->getScene()) return;
  const int frame = app->getCurrentFrame()->getFrame() + 1;
  m_frameLabel->setText(tr("Quadro %1 de %2")
                            .arg(frame, 3, 10, QChar('0'))
                            .arg(std::max(frame, xsh->getFrameCount()), 3, 10,
                                 QChar('0')));
  const double rate = app->getCurrentScene()
                          ->getScene()
                          ->getProperties()
                          ->getOutputProperties()
                          ->getFrameRate();
  m_rateButton->setText(tr("%1 quadros por segundo").arg(rate));

  const bool playing = app->getCurrentFrame()->isPlaying();
  m_play->setIconPath(
      playing ? icon({Shape({Pt(3, 2), Pt(6, 2), Pt(6, 14), Pt(3, 14)}),
                      Shape({Pt(10, 2), Pt(13, 2), Pt(13, 14), Pt(10, 14)})})
              : icon({Shape({Pt(3, 1), Pt(14, 8), Pt(3, 15)})}));
  m_play->setToolTip(playing ? tr("Pausar") : tr("Tocar"));
}

//-----------------------------------------------------------------------------

void TimelineBar::onRateClicked() {
  TApp *app         = TApp::instance();
  ToonzScene *scene = app->getCurrentScene()->getScene();
  TOutputProperties *properties =
      scene->getProperties()->getOutputProperties();
  const double current = properties->getFrameRate();

  QMenu menu(this);
  for (int rate : {8, 12, 15, 24, 25, 30, 60}) {
    QAction *action = menu.addAction(tr("%1 por segundo").arg(rate));
    action->setData(rate);
    action->setCheckable(true);
    action->setChecked(rate == current);
  }
  menu.addSeparator();
  QAction *other  = menu.addAction(tr("Outra velocidade..."));
  QAction *chosen = menu.exec(
      m_rateButton->mapToGlobal(QPoint(0, m_rateButton->height())));
  if (!chosen) return;
  double rate = chosen->data().toDouble();
  if (chosen == other) {
    bool ok = false;
    rate    = QInputDialog::getDouble(this, tr("Velocidade"),
                                      tr("Quadros por segundo:"), current, 1,
                                      120, 2, &ok);
    if (!ok) return;
  }
  if (rate == current) return;
  // as the Render Settings do
  properties->setFrameRate(rate);
  scene->updateSoundColumnFrameRate();
  app->getCurrentScene()->setDirtyFlag(true);
  app->getCurrentScene()->notifySceneChanged();
  app->getCurrentXsheet()->getXsheet()->updateFrameCount();
  app->getCurrentXsheet()->notifyXsheetChanged();
}
