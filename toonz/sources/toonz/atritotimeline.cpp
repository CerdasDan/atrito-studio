// Atrito Studio: the look of the timeline. Only names and drawings: each
// drawing is a numbered box, followed by a dotted strip as long as it is held.
// A closed animation folder takes one row, as its layers share the same
// drawings; open, it lists them.
// The vertical xsheet keeps the look and the code of Tahoma2D.

#include <algorithm>
#include "atritotimeline.h"
#include "atritobranding.h"
#include "atritowidgets.h"
#include "animationfolder.h"

// Tnz6 includes
#include "tapp.h"
#include "cellselection.h"
#include "columnselection.h"
#include "menubarcommandids.h"
#include "xsheetviewer.h"
#include "xshcellviewer.h"
#include "xshcolumnviewer.h"
#include "xshrowviewer.h"
#include "xsheetdragtool.h"
#include "onionskinmaskgui.h"

// TnzQt includes
#include "toonzqt/menubarcommand.h"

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

const QColor Yellow(0xed, 0xff, 0x00);
const QColor RowLine(0x4a, 0x4a, 0x4a);

// Squares of 2 pixels, black and the given color
QBrush dots(const QColor &color) {
  QImage tile(4, 4, QImage::Format_RGB32);
  for (int y = 0; y < 4; y++)
    for (int x = 0; x < 4; x++)
      tile.setPixelColor(x, y, (x / 2 + y / 2) % 2 ? color : QColor(Qt::black));
  return QBrush(tile);
}

bool isDrawing(const TXshCell &cell) {
  return !cell.isEmpty() && !cell.getFrameId().isStopFrame();
}

QPainterPath arrow(bool down) {
  QPainterPath path;
  if (down) {
    path.moveTo(0, 2);
    path.lineTo(12, 2);
    path.lineTo(6, 10);
  } else {
    path.moveTo(2, 0);
    path.lineTo(2, 12);
    path.lineTo(10, 6);
  }
  path.closeSubpath();
  return path;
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
  p.fillRect(toBeUpdated, Qt::black);

  CellRange visible = m_viewer->xyRectToRange(toBeUpdated);
  const int r0      = std::max(0, visible.from().frame());
  const int r1      = visible.to().frame();
  const int c0      = visible.from().layer();
  const int c1 = std::min(visible.to().layer(), xsh->getColumnCount() - 1);

  const int frameCount = xsh->getFrameCount();
  const int rowHeight  = o->cellHeight();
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
    if (!fan->isActive(col)) {
      p.fillRect(toBeUpdated.left(), top, toBeUpdated.width(),
                 o->foldedCellSize(), dots(RowLine));
      continue;
    }
    p.fillRect(toBeUpdated.left(), top + rowHeight - 2, toBeUpdated.width(), 2,
               RowLine);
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

    // backgrounds and the like: one picture, no number
    bool single = !folder;
    int a, b;
    if (single && xsh->getCellRange(col, a, b)) {
      const TXshCell first = xsh->getCell(a, col, false);
      for (int r = a + 1; r <= b && single; r++) {
        const TXshCell cell = xsh->getCell(r, col, false);
        single = cell == first || cell.isEmpty() ||
                 cell.getFrameId().isStopFrame();
      }
    }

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
      const QColor color = current ? Yellow : QColor(Qt::white);
      const QRect strip(x0 + 2, top + 4, x1 - x0 - 4, rowHeight - 10);
      p.setBrushOrigin(strip.topLeft());
      p.fillRect(strip, dots(color));

      const QString number =
          single ? QString()
                 : QString::fromStdString(
                       cell.getFrameId().expand(TFrameId::NO_PAD));
      int boxWidth = std::min(
          std::max(m_viewer->rowToFrameAxis(row + 1) - x0 - 2,
                   metrics.horizontalAdvance(number) + 4),
          strip.width());
      boxWidth = std::min(
          boxWidth, std::max(22, metrics.horizontalAdvance(number) + 4));
      const QRect box(strip.topLeft(), QSize(boxWidth, strip.height()));
      p.fillRect(box, color);
      // a drawing that no longer exists
      TXshSimpleLevel *sl = cell.getSimpleLevel();
      p.setPen(sl && !sl->isFid(cell.getFrameId()) ? Qt::red : Qt::black);
      p.setFont(font);
      if (metrics.horizontalAdvance(number) <= boxWidth)
        p.drawText(box.adjusted(-1, 0, 1, 0),
                   Qt::AlignCenter | Qt::TextSingleLine, number);

      // the handle that changes how long the drawing lasts
      const bool hot = m_edge.isValid() && m_edge.m_r1 == end - 1 &&
                       fan->getShownColumn(m_edge.m_col) == col;
      if (!getDragTool() && (hot || strip.width() >= boxWidth + 16)) {
        const QRect handle(strip.right() - 8, strip.top(), 9, strip.height());
        p.fillRect(handle, hot ? Yellow : color);
        if (hot) {
          p.setPen(QPen(Qt::black, 1));
          p.drawRect(handle.adjusted(0, 0, -1, -1));
        }
        for (int i = 0; i < 2; i++)
          p.fillRect(handle.x() + 3 + 2 * i, handle.center().y() - 4, 1, 9,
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
        rowHeight - 2;
    const int x0 = m_viewer->rowToFrameAxis(s0),
              x1 = m_viewer->rowToFrameAxis(s1 + 1);
    const QRect area(x0, std::min(y0, y1), x1 - x0, std::abs(y1 - y0));
    if (s1 > s0 || fan->getShownColumn(sc0) != fan->getShownColumn(sc1)) {
      p.setPen(Qt::NoPen);
      p.fillRect(area, QColor(0xed, 0xff, 0x00, 70));
      Atrito::drawFrame(p, area.adjusted(2, 2, -2, -2), Yellow);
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
    p.fillRect(x0, 0, 2, bottom, Yellow);
    p.fillRect(x1 - 2, 0, 2, bottom, Yellow);
    p.fillRect(x0, bottom - 2, x1 - x0, 2, Yellow);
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

  p.fillRect(toBeUpdated, Qt::black);
  p.fillRect(toBeUpdated.left(), bottom - 2, toBeUpdated.width(), 2, Qt::white);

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

  p.setPen(Qt::white);
  for (int row = r0; row <= r1; row++) {
    const int frame = row + 1;
    if (row != 0 && frame % step != 0) continue;
    // the current frame has its own number
    if (onScene && std::abs(row - currentRow) * frameWidth < 22) continue;
    const QRect cell(m_viewer->rowToFrameAxis(row), 0, frameWidth, bottom - 4);
    p.drawText(cell.adjusted(-20, 0, 20, 0),
               Qt::AlignCenter | Qt::TextSingleLine, QString::number(frame));
  }

  if (onScene) {
    const int x0 = m_viewer->rowToFrameAxis(currentRow),
              x1 = m_viewer->rowToFrameAxis(currentRow + 1);
    const QString number = QString::number(currentRow + 1);
    const int width      = std::max(x1 - x0, metrics.horizontalAdvance(number) + 4);
    p.fillRect(x0, 0, 2, bottom, Yellow);
    p.fillRect(x1 - 2, 0, 2, bottom, Yellow);
    const QRect box(x0, 0, width, 26);
    p.fillRect(box, Yellow);
    p.setPen(Qt::black);
    p.drawText(box.adjusted(-2, 0, 2, -2), Qt::AlignCenter | Qt::TextSingleLine,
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
                       dot.top(), 6, 6);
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

void XsheetGUI::ColumnArea::drawTimelineNames(QPainter &p,
                                              const QRect &toBeUpdated) {
  TXsheet *xsh         = m_viewer->getXsheet();
  const Orientation *o = m_viewer->orientation();
  ColumnFan *fan       = xsh->getColumnFan(o);
  CellRange visible    = m_viewer->xyRectToRange(toBeUpdated);
  const int c0         = visible.from().layer();
  const int c1 = std::min(visible.to().layer(), xsh->getColumnCount() - 1);
  const int currentCol = fan->getShownColumn(m_viewer->getCurrentColumn());
  const int rowHeight  = o->cellHeight();
  const int right      = width() - 2;

  p.fillRect(toBeUpdated, Qt::black);
  const QFont font = Atrito::textFont(14);
  QFont boldFont   = font;
  boldFont.setBold(true);

  for (int col = c0; col <= c1; col++) {
    if (!fan->isVisible(col)) continue;
    const int top = m_viewer->positionToXY(CellPosition(0, col)).y();
    if (!fan->isActive(col)) {
      p.fillRect(0, top, right, o->foldedCellSize(), dots(RowLine));
      continue;
    }
    TXshColumn *column  = col >= 0 ? xsh->getColumn(col) : 0;
    const bool selected =
        col == currentCol || m_viewer->getColumnSelection()->isColumnSelected(col);
    const QColor bg = selected ? Qt::white : Qt::black;
    QColor fg       = selected ? Qt::black : Qt::white;
    if (column && !column->isCamstandVisible()) fg = QColor(0x8a, 0x8a, 0x8a);

    p.fillRect(0, top, right, rowHeight - 2, bg);
    p.fillRect(0, top + rowHeight - 2, right, 2, Qt::white);

    QString name = QString::fromStdString(
        xsh->getStageObject(m_viewer->getObjectId(col))->getName());
    const int depth = column ? column->folderDepth() : 0;
    int x           = 12 + 12 * depth;
    const int middle = top + (rowHeight - 2) / 2;
    p.setRenderHint(QPainter::Antialiasing);
    p.setBrush(Qt::NoBrush);
    p.setFont(font);
    if (column && column->getFolderColumn()) {
      const QPainterPath path =
          arrow(column->getFolderColumn()->isExpanded());
      p.fillPath(path.translated(x - 4, middle - 6), fg);
      x += 14;
      p.setPen(QPen(fg, 2));
      QPainterPath folder(QPointF(1, 16));
      folder.lineTo(1, 2);
      folder.lineTo(8, 2);
      folder.lineTo(10, 5);
      folder.lineTo(21, 5);
      folder.lineTo(21, 16);
      folder.closeSubpath();
      p.drawPath(folder.translated(x, middle - 9));
      if (column->isAnimationFolder())
        p.fillPath(arrow(false).translated(x + 6.5, middle - 4.2), fg);
      x += 30;
      p.setFont(boldFont);
    } else if (column && column->getSoundColumn()) {
      const QPainterPath speaker = icon(
          {Shape({Pt(0, 4), Pt(4, 4), Pt(9, 0), Pt(9, 13), Pt(4, 9), Pt(0, 9)})});
      p.fillPath(speaker.translated(x, middle - 6.5), fg);
      x += 18;
    } else if (depth > 0) {
      p.setPen(QPen(fg, 2));
      p.drawPolyline(Shape({Pt(x - 2, middle - 9), Pt(x - 2, middle + 2),
                            Pt(x + 7, middle + 2)}));
      x += 14;
      if (AnimationFolder::isLoose(xsh, col)) name += QObject::tr(", solta");
    }
    p.setRenderHint(QPainter::Antialiasing, false);
    p.setPen(fg);
    const QRect area(x, top, right - x - 6, rowHeight - 2);
    p.drawText(area, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine,
               QFontMetrics(p.font())
                   .elidedText(name, Qt::ElideRight, area.width()));
  }
  p.fillRect(right, toBeUpdated.top(), 2, toBeUpdated.height(), Qt::white);

  if (getDragTool()) getDragTool()->drawColumnsArea(p);
}

//=============================================================================
// TimelineBar
//-----------------------------------------------------------------------------

TimelineBar::TimelineBar(QWidget *parent) : QWidget(parent) {
  setObjectName("TimelineBar");
  setFixedHeight(Height);
  QHBoxLayout *layout = new QHBoxLayout(this);
  layout->setContentsMargins(12, 0, 12, 0);
  layout->setSpacing(8);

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
  m_play->setFilled(true);
  m_play->setFixedSize(48, 32);
  layout->addWidget(m_play);
  add(MI_NextFrame, forward);
  add(MI_LastFrame, last);

  QFont boldFont = Atrito::textFont(14);
  boldFont.setBold(true);
  m_frameLabel = new QLabel(this);
  m_frameLabel->setObjectName("TimelineFrame");
  m_frameLabel->setFont(boldFont);
  layout->addSpacing(8);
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
                            .arg(frame)
                            .arg(std::max(frame, xsh->getFrameCount())));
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
