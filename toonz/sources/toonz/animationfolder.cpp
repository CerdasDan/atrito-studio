#include "animationfolder.h"

// Tnz6 includes
#include "cellselection.h"
#include "menubarcommandids.h"
#include "filmstripcommand.h"
#include "tapp.h"

// TnzQt includes
#include "toonzqt/dvdialog.h"
#include "toonzqt/icongenerator.h"
#include "toonzqt/menubarcommand.h"

// TnzTools includes
#include "tools/tool.h"
#include "tools/toolcommandids.h"
#include "tools/toolhandle.h"
#include "tools/toolutils.h"

// TnzLib includes
#include "toonz/levelset.h"
#include "toonz/palettecontroller.h"
#include "toonz/preferences.h"
#include "toonz/tcolumnhandle.h"
#include "toonz/tframehandle.h"
#include "toonz/toonzscene.h"
#include "toonz/tscenehandle.h"
#include "toonz/tobjecthandle.h"
#include "toonz/tstageobject.h"
#include "toonz/tstageobjecttree.h"
#include "toonz/txshchildlevel.h"
#include "toonz/txsheet.h"
#include "toonz/txsheethandle.h"
#include "toonz/txshfoldercolumn.h"
#include "toonz/txshlevelcolumn.h"
#include "toonz/txshlevelhandle.h"
#include "toonz/txshleveltypes.h"

// TnzCore includes
#include "historytypes.h"
#include "tenv.h"
#include "tpalette.h"
#include "tundo.h"

// Qt includes
#include <QApplication>
#include <QTimer>

#include <algorithm>
#include <map>
#include <set>

//=============================================================================
// AnimationFolder
//-----------------------------------------------------------------------------

std::vector<TXshCell> AnimationFolder::getCells(TXshColumn *column) {
  std::vector<TXshCell> cells;
  TXshCellColumn *cellColumn = column ? column->getCellColumn() : 0;
  if (!cellColumn || cellColumn->isEmpty()) return cells;
  cells.resize(cellColumn->getMaxFrame() + 1);
  if (!cells.empty())
    cellColumn->getCells(0, (int)cells.size(), &cells[0], false, false);
  while (!cells.empty() && cells.back().isEmpty()) cells.pop_back();
  return cells;
}

//-----------------------------------------------------------------------------

TXshSimpleLevel *AnimationFolder::getLevel(const std::vector<TXshCell> &cells) {
  TXshLevel *level = 0;
  for (const TXshCell &cell : cells) {
    if (cell.isEmpty()) continue;
    if (level && level != cell.m_level.getPointer()) return 0;
    level = cell.m_level.getPointer();
  }
  return level ? level->getSimpleLevel() : 0;
}

//-----------------------------------------------------------------------------

bool AnimationFolder::sameTiming(const std::vector<TXshCell> &a,
                                 const std::vector<TXshCell> &b) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); i++) {
    if (a[i].isEmpty() != b[i].isEmpty()) return false;
    if (!a[i].isEmpty() && a[i].getFrameId() != b[i].getFrameId()) return false;
  }
  return true;
}

//-----------------------------------------------------------------------------

int AnimationFolder::getFolder(TXsheet *xsh, int col) {
  TXshColumn *column = col >= 0 ? xsh->getColumn(col) : 0;
  if (!column) return -1;
  if (column->isAnimationFolder()) return col;
  TXshColumn *folder = column->getAnimationFolder();
  return folder ? folder->getIndex() : -1;
}

//-----------------------------------------------------------------------------

std::vector<int> AnimationFolder::getLayers(TXsheet *xsh, int folderCol) {
  std::vector<int> layers;
  TXshColumn *folder = folderCol >= 0 ? xsh->getColumn(folderCol) : 0;
  if (!folder || !folder->getFolderColumn()) return layers;
  int id = folder->getFolderColumn()->getFolderColumnFolderId();
  for (int c = folderCol - 1; c >= 0; c--) {
    TXshColumn *column = xsh->getColumn(c);
    if (!column || !column->isContainedInFolder(id)) break;
    if (column->getFolderId() == id && column->getLevelColumn())
      layers.push_back(c);
  }
  return layers;
}

//-----------------------------------------------------------------------------

int AnimationFolder::getTimingLayer(TXsheet *xsh, int folderCol) {
  for (int c : getLayers(xsh, folderCol)) {
    TXshColumn *column = xsh->getColumn(c);
    if (!column->isLooseInFolder() && getLevel(getCells(column))) return c;
  }
  return -1;
}

//-----------------------------------------------------------------------------

bool AnimationFolder::isLoose(TXsheet *xsh, int col) {
  TXshColumn *column = col >= 0 ? xsh->getColumn(col) : 0;
  if (!column || !column->getLevelColumn() || !column->getAnimationFolder())
    return false;
  if (column->isLooseInFolder()) return true;
  int first = getTimingLayer(xsh, getFolder(xsh, col));
  return first >= 0 && first != col &&
         !sameTiming(getCells(column), getCells(xsh->getColumn(first)));
}

//=============================================================================
// Undo
//-----------------------------------------------------------------------------

namespace {

using namespace AnimationFolder;

void notifyChange() {
  TApp *app = TApp::instance();
  app->getCurrentScene()->setDirtyFlag(true);
  app->getCurrentXsheet()->notifyXsheetChanged();
  app->getCurrentLevel()->notifyLevelChange();
}

//-----------------------------------------------------------------------------

void setCells(TXsheet *xsh, int col, std::vector<TXshCell> cells) {
  TXshColumn *column         = xsh->getColumn(col);
  TXshCellColumn *cellColumn = column ? column->getCellColumn() : 0;
  if (!cellColumn) return;
  // empty cells at the end, to clear what was there
  cells.resize(std::max((int)cells.size(), cellColumn->getMaxFrame() + 1));
  if (cells.empty()) return;
  cellColumn->setCells(0, (int)cells.size(), &cells[0]);
  xsh->updateFrameCount();
}

//-----------------------------------------------------------------------------

void renumber(TXshSimpleLevel *sl, const std::vector<TFrameId> &oldFids,
              const std::vector<TFrameId> &newFids) {
  if (oldFids == newFids) return;
  TXsheet *xsh = TApp::instance()->getCurrentScene()->getScene()->getTopXsheet();
  std::vector<TXshChildLevel *> childLevels;
  ToolUtils::doUpdateXSheet(sl, oldFids, newFids, xsh, childLevels);
  // the level wants the new numbers in the order its frames are now
  std::map<TFrameId, TFrameId> table;
  for (size_t i = 0; i < oldFids.size(); i++) table[oldFids[i]] = newFids[i];
  std::vector<TFrameId> fids;
  sl->getFids(fids);
  for (TFrameId &fid : fids) {
    auto it = table.find(fid);
    if (it != table.end()) fid = it->second;
  }
  sl->renumber(fids);
}

//-----------------------------------------------------------------------------

// The drawings of a layer, one after the other. The holds may be written, or
// be blank cells: here they are the same

struct Timing {
  struct Block {
    int m_start;
    TXshCell m_cell;  // empty or a stop frame: nothing is seen
    bool isDrawing() const {
      return !m_cell.isEmpty() && !m_cell.getFrameId().isStopFrame();
    }
  };
  std::vector<Block> m_blocks;
  int m_length = 0;

  Timing(const std::vector<TXshCell> &cells) {
    const bool implicit = Preferences::instance()->isImplicitHoldEnabled();
    m_length            = (int)cells.size();
    for (int r = 0; r < m_length; r++) {
      if (!m_blocks.empty() && (cells[r] == m_blocks.back().m_cell ||
                                (implicit && cells[r].isEmpty())))
        continue;
      m_blocks.push_back({r, cells[r]});
    }
  }

  int end(int i) const {
    return i + 1 < (int)m_blocks.size() ? m_blocks[i + 1].m_start : m_length;
  }
  int count(int i) const { return end(i) - m_blocks[i].m_start; }
  bool isLastDrawing(int i) const {
    for (int k = i + 1; k < (int)m_blocks.size(); k++)
      if (m_blocks[k].isDrawing()) return false;
    return true;
  }
  int blockAt(int row) const {
    for (int i = (int)m_blocks.size() - 1; i >= 0; i--)
      if (row >= m_blocks[i].m_start) return row < m_length ? i : -1;
    return -1;
  }

  std::vector<TXshCell> cells() const {
    const bool implicit = Preferences::instance()->isImplicitHoldEnabled();
    std::vector<TXshCell> result(m_length);
    for (int i = 0; i < (int)m_blocks.size(); i++) {
      const bool isLast = i + 1 == (int)m_blocks.size();
      for (int r = m_blocks[i].m_start; r < end(i); r++)
        // a blank would not last in the end of the layer
        if (r == m_blocks[i].m_start ||
            (m_blocks[i].isDrawing() && (!implicit || isLast)))
          result[r] = m_blocks[i].m_cell;
    }
    return result;
  }
};

//-----------------------------------------------------------------------------

// The folder got more frames, or lost some, in the given row: its loose layers
// go along, and keep what they have of different. False if nothing changes.
// The numbers of the drawings of the folder are the ones of now.

bool pushLooseLayer(const Timing &before, const Timing &now,
                    const std::vector<TXshCell> &cells,
                    std::vector<TXshCell> &result) {
  const int delta = now.m_length - before.m_length;
  if (delta == 0 || cells.empty()) return false;

  // frame by frame, what is equal in the beginning and in the end
  const int least = std::min(before.m_length, now.m_length);
  auto cellAt     = [](const Timing &timing, int row) {
    return timing.m_blocks[timing.blockAt(row)].m_cell;
  };
  int head = 0, tail = 0;
  while (head < least && cellAt(before, head) == cellAt(now, head)) head++;
  while (tail < least - head && cellAt(before, before.m_length - 1 - tail) ==
                                    cellAt(now, now.m_length - 1 - tail))
    tail++;
  if (head + tail < least) return false;  // more than more or less frames

  // from this row on everything moves
  const int from = delta > 0 ? head : head - delta;
  Timing loose(cells);
  std::vector<Timing::Block> &blocks = loose.m_blocks;

  // a whole drawing that left the folder leaves the loose layers too
  if (delta < 0) {
    const int gone = before.blockAt(head);
    if (gone >= 0 && before.m_blocks[gone].isDrawing() &&
        before.m_blocks[gone].m_start == head && before.end(gone) == from) {
      const TFrameId fid = before.m_blocks[gone].m_cell.getFrameId();
      for (int i = 0; i < (int)blocks.size() && blocks.size() > 1; i++) {
        if (!blocks[i].isDrawing() || blocks[i].m_cell.getFrameId() != fid)
          continue;
        const int common = std::min(from, loose.end(i)) -
                           std::max(head, blocks[i].m_start);
        if (common * 2 < loose.end(i) - blocks[i].m_start) continue;
        // the next one takes its place, before moving
        const int start = blocks[i].m_start;
        if (i + 1 < (int)blocks.size() && start < from)
          blocks[i + 1].m_start = std::max(from, blocks[i + 1].m_start);
        else if (i + 1 == (int)blocks.size())
          loose.m_length = std::max(from, loose.m_length);
        blocks.erase(blocks.begin() + i);
        break;
      }
    }
  }

  // the same drawing may begin a little before in the loose layer
  int first = 0;
  while (first < (int)blocks.size() && blocks[first].m_start < from) first++;
  const int next = before.blockAt(from);
  if (first > 1 && next >= 0 && before.m_blocks[next].m_start == from &&
      before.m_blocks[next].isDrawing() && blocks[first - 1].isDrawing() &&
      blocks[first - 1].m_cell.getFrameId() ==
          before.m_blocks[next].m_cell.getFrameId())
    first--;

  if (loose.m_length >= from || first < (int)blocks.size())
    loose.m_length += delta;
  for (int i = first; i < (int)blocks.size(); i++) blocks[i].m_start += delta;

  // everybody keeps a frame
  loose.m_length = std::max(loose.m_length, (int)blocks.size());
  int limit      = loose.m_length;
  for (int i = (int)blocks.size() - 1; i >= 0; i--) {
    blocks[i].m_start = std::max(i, std::min(blocks[i].m_start, limit - 1));
    limit             = blocks[i].m_start;
  }
  if (!blocks.empty()) blocks[0].m_start = 0;
  result = loose.cells();
  return !sameTiming(result, cells);
}

//-----------------------------------------------------------------------------

// What was done to a layer to make it follow another one
struct LayerChange {
  int m_col;
  TXshSimpleLevelP m_level;
  std::vector<TXshCell> m_oldCells, m_newCells;
  std::vector<TFrameId> m_oldFids, m_newFids;  // before any frame is created
  // new drawings, and the ones they are copies of, or no number if they are
  // blank. The images are not kept: each one takes a lot of memory
  std::vector<std::pair<TFrameId, TFrameId>> m_created;
  bool m_oldLoose, m_newLoose;
};

//-----------------------------------------------------------------------------

class FollowTimingUndo final : public TUndo {
  std::vector<LayerChange> m_changes;
  QString m_name;

public:
  FollowTimingUndo(const std::vector<LayerChange> &changes, const QString &name)
      : m_changes(changes), m_name(name) {}

  void redo() const override {
    TXsheet *xsh = TApp::instance()->getCurrentXsheet()->getXsheet();
    for (const LayerChange &c : m_changes) {
      TXshSimpleLevel *sl = c.m_level.getPointer();
      if (sl) {
        renumber(sl, c.m_oldFids, c.m_newFids);
        for (const std::pair<TFrameId, TFrameId> &frame : c.m_created) {
          TImageP img, source;
          if (frame.second != TFrameId())
            source = sl->getFrame(frame.second, false);
          if (source) img = source->cloneImage();
          if (!img) img = sl->createEmptyFrame();
          sl->setFrame(frame.first, img);
          IconGenerator::instance()->invalidate(sl, frame.first);
        }
        sl->setDirtyFlag(true);
      }
      setCells(xsh, c.m_col, c.m_newCells);
      if (TXshColumn *column = xsh->getColumn(c.m_col))
        column->setLooseInFolder(c.m_newLoose);
    }
    notifyChange();
  }

  void undo() const override {
    TXsheet *xsh = TApp::instance()->getCurrentXsheet()->getXsheet();
    for (auto it = m_changes.rbegin(); it != m_changes.rend(); ++it) {
      const LayerChange &c = *it;
      TXshSimpleLevel *sl  = c.m_level.getPointer();
      if (sl) {
        for (const std::pair<TFrameId, TFrameId> &frame : c.m_created)
          sl->eraseFrame(frame.first);
        renumber(sl, c.m_newFids, c.m_oldFids);
        sl->setDirtyFlag(true);
      }
      setCells(xsh, c.m_col, c.m_oldCells);
      if (TXshColumn *column = xsh->getColumn(c.m_col))
        column->setLooseInFolder(c.m_oldLoose);
    }
    notifyChange();
  }

  int getSize() const override {
    int size = sizeof(*this);
    for (const LayerChange &c : m_changes)
      size += sizeof(c) + (int)((c.m_oldCells.size() + c.m_newCells.size()) *
                                sizeof(TXshCell));
    return size;
  }

  QString getHistoryString() override { return m_name; }
  int getHistoryType() override { return HistoryType::Xsheet; }
};

//-----------------------------------------------------------------------------

// Prepares the change that gives a layer the timing of the leader. The frames
// the level is missing are to be created: copies, for the duplicated ones, and
// blanks. The leader had oldFids, which are now newFids, plus addedFids.
// False when the layer cannot follow.
bool makeFollow(TXsheet *xsh, int col, const std::vector<TXshCell> &leader,
                const std::vector<TFrameId> &oldFids,
                const std::vector<TFrameId> &newFids,
                const std::set<TFrameId> &addedFids,
                const std::vector<std::pair<TFrameId, TFrameId>> &duplicates,
                LayerChange &change) {
  TXshColumn *column  = xsh->getColumn(col);
  change.m_col        = col;
  change.m_oldCells   = getCells(column);
  change.m_oldLoose   = column->isLooseInFolder();
  change.m_newLoose   = false;
  TXshSimpleLevel *sl = getLevel(change.m_oldCells);
  if (!sl || sl->isReadOnly() || sl->isSubsequence() || sl->isSingleFileLevel())
    return false;
  change.m_level = sl;

  // Renumbering, when the operation inserted a drawing among the others.
  // Drawings only this level has, usually left there by deleted cells, give
  // their number up if it is needed, and go to the end.
  sl->getFids(change.m_oldFids);
  change.m_newFids = change.m_oldFids;
  std::set<TFrameId> taken(newFids.begin(), newFids.end());
  taken.insert(addedFids.begin(), addedFids.end());
  int last = 0;
  for (const TFrameId &fid : change.m_oldFids)
    last = std::max(last, fid.getNumber());
  for (const TFrameId &fid : taken) last = std::max(last, fid.getNumber());
  for (TFrameId &fid : change.m_newFids) {
    auto it = std::find(oldFids.begin(), oldFids.end(), fid);
    if (it != oldFids.end())
      fid = newFids[it - oldFids.begin()];
    else if (taken.count(fid))
      fid = TFrameId(++last);
  }
  std::set<TFrameId> fids(change.m_newFids.begin(), change.m_newFids.end());
  if (fids.size() != change.m_newFids.size()) return false;

  for (const TXshCell &cell : leader) {
    if (cell.isEmpty()) {
      change.m_newCells.push_back(TXshCell());
      continue;
    }
    TFrameId fid = cell.getFrameId();
    change.m_newCells.push_back(TXshCell(sl, fid));
    if (fid.isStopFrame() || !fids.insert(fid).second) continue;

    TFrameId source;
    for (const std::pair<TFrameId, TFrameId> &duplicate : duplicates)
      if (duplicate.second == fid &&
          std::find(change.m_newFids.begin(), change.m_newFids.end(),
                    duplicate.first) != change.m_newFids.end())
        source = duplicate.first;
    change.m_created.push_back(std::make_pair(fid, source));
  }
  return true;
}

}  // namespace

//-----------------------------------------------------------------------------

std::vector<TXshCell> AnimationFolder::moveDrawingEnd(
    const std::vector<TXshCell> &cells, int row, int end) {
  Timing timing(cells);
  const int i = timing.blockAt(row);
  if (i < 0) return cells;
  end = std::max(end, timing.m_blocks[i].m_start + 1);
  if (i + 1 < (int)timing.m_blocks.size())
    timing.m_blocks[i + 1].m_start = std::min(end, timing.end(i + 1) - 1);
  else
    timing.m_length = end;
  return timing.cells();
}

void AnimationFolder::setLayerCells(TXsheet *xsh, int col,
                                    const std::vector<TXshCell> &cells) {
  setCells(xsh, col, cells);
}

void AnimationFolder::addLayerCellsUndo(int col,
                                        const std::vector<TXshCell> &before,
                                        const std::vector<TXshCell> &after,
                                        const QString &name) {
  TXsheet *xsh = TApp::instance()->getCurrentXsheet()->getXsheet();
  LayerChange change;
  change.m_col      = col;
  change.m_oldCells = before;
  change.m_newCells = after;
  change.m_oldLoose = change.m_newLoose =
      xsh->getColumn(col)->isLooseInFolder();
  TUndoManager::manager()->add(
      new FollowTimingUndo(std::vector<LayerChange>(1, change), name));
}

//=============================================================================
// AnimationFolderSync
//-----------------------------------------------------------------------------

AnimationFolderSync::AnimationFolderSync()
    : m_xsheet(0), m_pending(false), m_running(false) {
  TApp *app = TApp::instance();
  connect(TUndoManager::manager(), SIGNAL(historyChanged()), this,
          SLOT(onHistoryChanged()));
  connect(app->getCurrentXsheet(), SIGNAL(xsheetSwitched()), this,
          SLOT(onXsheetSwitched()));
  connect(app->getCurrentScene(), SIGNAL(sceneSwitched()), this,
          SLOT(onXsheetSwitched()));
  connect(app->getCurrentObject(), SIGNAL(objectSwitched()), this,
          SLOT(onObjectSwitched()));
  connect(app->getCurrentTool(), SIGNAL(toolSwitched()), this,
          SLOT(onObjectSwitched()));
}

//-----------------------------------------------------------------------------

AnimationFolderSync *AnimationFolderSync::instance() {
  static AnimationFolderSync *theInstance = new AnimationFolderSync;
  return theInstance;
}

//-----------------------------------------------------------------------------

void AnimationFolderSync::onXsheetSwitched() {
  m_duplicates.clear();
  takeSnapshot();
}

void AnimationFolderSync::onObjectSwitched() { AnimationFolder::chooseMoved(); }

//-----------------------------------------------------------------------------

// Some commands add their undo before doing what they have to: wait for the
// whole operation to be over
void AnimationFolderSync::onHistoryChanged() {
  if (m_pending || m_running) return;
  m_pending = true;
  QTimer::singleShot(0, this, SLOT(onTimeout()));
}

//-----------------------------------------------------------------------------

void AnimationFolderSync::onTimeout() {
  m_pending             = false;
  TUndoManager *manager = TUndoManager::manager();
  if (manager->isInBlock()) return;  // its end will call again

  m_running = true;
  // The history going back and forth already brings every layer with it
  if (manager->atEnd() && !manager->atBeginning() &&
      m_xsheet == TApp::instance()->getCurrentXsheet()->getXsheet()) {
    holdNewDrawing();
    sync();
  }
  m_duplicates.clear();
  // Used up: must not be taken for the renumbering of a later operation
  if (QApplication::mouseButtons() == Qt::NoButton) TTool::m_newFids.clear();
  takeSnapshot();
  m_running = false;
}

//-----------------------------------------------------------------------------

void AnimationFolderSync::takeSnapshot() {
  m_layers.clear();
  m_looseLayers.clear();
  m_timings.clear();
  m_xsheet = TApp::instance()->getCurrentXsheet()->getXsheet();
  if (!m_xsheet) return;
  AnimationFolder::linkLayers(m_xsheet);
  for (int c = 0; c < m_xsheet->getColumnCount(); c++) {
    TXshColumn *column = m_xsheet->getColumn(c);
    if (!column || !column->getLevelColumn()) continue;
    Layer &layer  = m_timings[column];
    layer.m_cells = getCells(column);
    if (TXshSimpleLevel *sl = getLevel(layer.m_cells))
      sl->getFids(layer.m_levelFids);
  }
  for (int c = 0; c < m_xsheet->getColumnCount(); c++) {
    TXshColumn *folder = m_xsheet->getColumn(c);
    if (!folder || !folder->isAnimationFolder()) continue;
    for (int i : getLayers(m_xsheet, c)) {
      TXshColumn *column = m_xsheet->getColumn(i);
      if (AnimationFolder::isLoose(m_xsheet, i))
        m_looseLayers[column] = getCells(column);
      if (column->isLooseInFolder()) continue;
      Layer &layer  = m_layers[column];
      layer.m_cells = getCells(column);
      if (TXshSimpleLevel *sl = getLevel(layer.m_cells))
        sl->getFids(layer.m_levelFids);
    }
  }
}

//-----------------------------------------------------------------------------

// A drawing made in an empty frame, after the last one, lasts as long as it
void AnimationFolderSync::holdNewDrawing() {
  const int col = TApp::instance()->getCurrentColumn()->getColumnIndex();
  TXshColumn *column = col >= 0 ? m_xsheet->getColumn(col) : 0;
  auto it            = m_timings.find(column);
  if (!column || it == m_timings.end() || column->isLocked()) return;
  const std::vector<TXshCell> cells = getCells(column);
  if (cells.size() <= it->second.m_cells.size()) return;
  const Timing before(it->second.m_cells), now(cells);
  const int count = (int)before.m_blocks.size(), last = count;
  if (count == 0 || (int)now.m_blocks.size() != count + 1 ||
      !now.m_blocks[last].isDrawing() || now.count(last) != 1 ||
      !before.m_blocks[count - 1].isDrawing())
    return;
  for (int i = 0; i < count; i++)
    if (before.m_blocks[i].m_start != now.m_blocks[i].m_start ||
        !(before.m_blocks[i].m_cell == now.m_blocks[i].m_cell))
      return;
  // made now, and not brought from somewhere else
  const std::vector<TFrameId> &fids = it->second.m_levelFids;
  if (getLevel(cells) != getLevel(it->second.m_cells) ||
      std::find(fids.begin(), fids.end(),
                now.m_blocks[last].m_cell.getFrameId()) != fids.end())
    return;
  const int step = before.count(count - 1);
  if (step < 2 || step > 12) return;

  LayerChange change;
  Timing held = now;
  held.m_length += step - 1;
  change.m_col      = col;
  change.m_oldCells = cells;
  change.m_newCells = held.cells();
  change.m_oldLoose = change.m_newLoose = column->isLooseInFolder();
  TUndoManager *manager = TUndoManager::manager();
  TUndo *lastUndo       = manager->getUndoItem(manager->getHistoryCount());
  FollowTimingUndo *undo =
      new FollowTimingUndo(std::vector<LayerChange>(1, change),
                           lastUndo ? lastUndo->getHistoryString() : "");
  undo->redo();
  if (!manager->mergeIntoLast(undo)) delete undo;
}

//-----------------------------------------------------------------------------

void AnimationFolderSync::sync() {
  TXsheet *xsh  = m_xsheet;
  int currentCol = TApp::instance()->getCurrentColumn()->getColumnIndex();
  std::vector<LayerChange> changes;

  for (int c = 0; c < xsh->getColumnCount(); c++) {
    TXshColumn *folder = xsh->getColumn(c);
    if (!folder || !folder->isAnimationFolder()) continue;

    // The layers following the folder, and the one that was changed
    std::vector<int> layers;
    int leader = -1;
    for (int i : getLayers(xsh, c)) {
      TXshColumn *column = xsh->getColumn(i);
      auto it            = m_layers.find(column);
      if (column->isLooseInFolder() || it == m_layers.end()) continue;
      layers.push_back(i);
      if ((leader < 0 || i == currentCol) &&
          !sameTiming(getCells(column), it->second.m_cells))
        leader = i;
    }
    if (leader < 0) continue;

    const Layer &before             = m_layers[xsh->getColumn(leader)];
    const std::vector<TXshCell> now = getCells(xsh->getColumn(leader));
    TXshSimpleLevel *oldLevel       = getLevel(before.m_cells);
    TXshSimpleLevel *level          = getLevel(now);
    // Other levels came in: the numbers no longer mean the same drawings
    if (!oldLevel || (!now.empty() && level != oldLevel)) continue;

    // The drawings of the leader may have new numbers
    std::vector<TFrameId> oldFids, newFids, levelFids;
    oldLevel->getFids(levelFids);
    // (TTool::m_isLevelRenumbererd was already reset by some tools)
    if (!TTool::m_newFids.empty() && TTool::m_oldFids == before.m_levelFids &&
        TTool::m_newFids.size() == TTool::m_oldFids.size() &&
        std::all_of(TTool::m_newFids.begin(), TTool::m_newFids.end(),
                    [oldLevel](const TFrameId &fid) {
                      return oldLevel->isFid(fid);
                    })) {
      oldFids = TTool::m_oldFids;
      newFids = TTool::m_newFids;
    } else {
      bool lost = false;
      for (const TFrameId &fid : before.m_levelFids)
        if (std::find(levelFids.begin(), levelFids.end(), fid) ==
            levelFids.end())
          lost = true;
      // Renumbered in some other way: nobody can tell which one is which
      if (lost) continue;
      oldFids = newFids = before.m_levelFids;
    }
    std::set<TFrameId> addedFids(levelFids.begin(), levelFids.end());
    for (const TFrameId &fid : newFids) addedFids.erase(fid);

    // the loose ones go along, when it is the folder that changed
    if (!m_looseLayers.count(xsh->getColumn(leader)) && !now.empty()) {
      std::vector<TXshCell> renumbered = before.m_cells;
      for (TXshCell &cell : renumbered) {
        auto it = cell.isEmpty() ? oldFids.end()
                                 : std::find(oldFids.begin(), oldFids.end(),
                                             cell.getFrameId());
        if (it != oldFids.end())
          cell = TXshCell(cell.m_level, newFids[it - oldFids.begin()]);
      }
      const Timing oldTiming(renumbered), newTiming(now);
      for (int i : getLayers(xsh, c)) {
        TXshColumn *column = xsh->getColumn(i);
        auto it            = m_looseLayers.find(column);
        // what was changed by the same command already has its place
        if (it == m_looseLayers.end() || column->isLocked() ||
            !sameTiming(getCells(column), it->second))
          continue;
        LayerChange change;
        change.m_col      = i;
        change.m_oldCells = it->second;
        change.m_oldLoose = change.m_newLoose = column->isLooseInFolder();
        if (pushLooseLayer(oldTiming, newTiming, it->second,
                           change.m_newCells))
          changes.push_back(change);
      }
    }

    for (int i : layers) {
      TXshColumn *column = xsh->getColumn(i);
      if (i == leader ||
          !sameTiming(m_layers[column].m_cells, before.m_cells) ||
          sameTiming(getCells(column), now))
        continue;
      TXshSimpleLevel *sl = getLevel(getCells(column));
      if (!sl || sl == oldLevel) continue;
      LayerChange change;
      if (makeFollow(xsh, i, now, oldFids, newFids, addedFids, m_duplicates,
                     change))
        changes.push_back(change);
    }
  }

  if (changes.empty()) return;

  TUndoManager *manager = TUndoManager::manager();
  TUndo *last           = manager->getUndoItem(manager->getHistoryCount());
  FollowTimingUndo *undo =
      new FollowTimingUndo(changes, last ? last->getHistoryString() : "");
  undo->redo();
  if (!manager->mergeIntoLast(undo)) delete undo;
}

//=============================================================================
// Commands
//-----------------------------------------------------------------------------

namespace {

enum LayerKind { Sketch, Line, Paint };

// The line is drawn in pixels, unless the user wants vectors
TEnv::IntVar VectorLine("AnimationFolderVectorLine", 0);
TEnv::IntVar MoveWholeFolder("AnimationFolderMoveWhole", 1);

struct NewLayer {
  TXshColumnP m_column;
  TXshSimpleLevelP m_level;  // 0 for the folder
  QString m_name;
};

//-----------------------------------------------------------------------------

class InsertLayersUndo final : public TUndo {
  int m_col, m_oldCol, m_newCol;
  std::vector<NewLayer> m_layers;  // from bottom to top
  QString m_name;

public:
  InsertLayersUndo(int col, int oldCol, int newCol,
                   const std::vector<NewLayer> &layers, const QString &name)
      : m_col(col)
      , m_oldCol(oldCol)
      , m_newCol(newCol)
      , m_layers(layers)
      , m_name(name) {}

  void redo() const override {
    TApp *app           = TApp::instance();
    TXsheet *xsh        = app->getCurrentXsheet()->getXsheet();
    TLevelSet *levelSet = app->getCurrentScene()->getScene()->getLevelSet();
    for (size_t i = 0; i < m_layers.size(); i++) {
      const NewLayer &layer = m_layers[i];
      int col               = m_col + (int)i;
      if (layer.m_level && !levelSet->hasLevel(layer.m_level->getName()))
        levelSet->insertLevel(layer.m_level.getPointer());
      // inserting takes the folders of the previous column
      QStack<int> folders = layer.m_column->getFolderIdStack();
      xsh->insertColumn(col, layer.m_column.getPointer());
      layer.m_column->setFolderIdStack(folders);
      xsh->getStageObject(TStageObjectId::ColumnId(col))
          ->setName(layer.m_name.toStdString());
    }
    xsh->updateFrameCount();
    app->getCurrentColumn()->setColumnIndex(m_newCol);
    app->getCurrentScene()->notifyCastChange();
    notifyChange();
  }

  void undo() const override {
    TApp *app           = TApp::instance();
    TXsheet *xsh        = app->getCurrentXsheet()->getXsheet();
    TLevelSet *levelSet = app->getCurrentScene()->getScene()->getLevelSet();
    for (int i = (int)m_layers.size() - 1; i >= 0; i--) {
      xsh->removeColumn(m_col + i);
      if (m_layers[i].m_level)
        levelSet->removeLevel(m_layers[i].m_level.getPointer());
    }
    xsh->updateFrameCount();
    app->getCurrentColumn()->setColumnIndex(m_oldCol);
    app->getCurrentScene()->notifyCastChange();
    notifyChange();
  }

  int getSize() const override {
    return sizeof(*this) + (int)m_layers.size() * 1000;
  }
  QString getHistoryString() override { return m_name; }
  int getHistoryType() override { return HistoryType::Xsheet; }
};

//-----------------------------------------------------------------------------

QString kindName(LayerKind kind) {
  return kind == Sketch ? QObject::tr("Esboço")
                        : kind == Line ? QObject::tr("Linha")
                                       : QObject::tr("Cor");
}

//-----------------------------------------------------------------------------

// A layer with a blank drawing for each drawing of the given timing
NewLayer createLayer(LayerKind kind, const QString &name, int folderId,
                     const std::vector<std::pair<int, TFrameId>> &timing,
                     const QStack<int> &folders) {
  // folderId 0: a layer of its own
  static const wchar_t *fileNames[] = {L"esboco", L"linha", L"cor"};

  TApp *app         = TApp::instance();
  ToonzScene *scene = app->getCurrentScene()->getScene();
  int type = kind == Line && VectorLine ? PLI_XSHLEVEL : TZP_XSHLEVEL;
  // file names without accents, to travel between computers
  std::wstring levelName =
      folderId ? L"pasta" + std::to_wstring(folderId) + L"_" + fileNames[kind]
               : std::wstring(fileNames[kind]);
  TXshLevel *xl       = scene->createNewLevel(type, levelName);
  TXshSimpleLevel *sl = xl->getSimpleLevel();
  TPalette *palette   = app->getPaletteController()->getDefaultPalette(type);
  if (palette) sl->setPalette(palette->clone());

  TXshLevelColumn *column = new TXshLevelColumn;
  column->setXsheet(app->getCurrentXsheet()->getXsheet());
  for (const std::pair<int, TFrameId> &cell : timing) {
    if (!cell.second.isStopFrame() && !sl->isFid(cell.second))
      sl->setFrame(cell.second, sl->createEmptyFrame());
    column->setCell(cell.first, TXshCell(sl, cell.second));
  }
  column->setFolderIdStack(folders);
  // The sketch guides the drawing, but is not in the final video
  if (kind == Sketch) column->setOutOfVideo(true);

  NewLayer layer;
  layer.m_column = column;
  layer.m_level  = sl;
  layer.m_name   = name;
  return layer;
}

//-----------------------------------------------------------------------------

// A new layer lasts as long as the scene, from the current frame

int theLeastLength = 0;  // see createFolder()

std::vector<std::pair<int, TFrameId>> wholeScene(TXsheet *xsh, int row) {
  std::vector<std::pair<int, TFrameId>> timing;
  for (int r = row; r < std::max({row + 1, xsh->getFrameCount(),
                                       row + theLeastLength});
       r++)
    timing.push_back(std::make_pair(r, TFrameId(1)));
  return timing;
}

//-----------------------------------------------------------------------------

void insertLayers(int col, int newCol, const std::vector<NewLayer> &layers,
                  const QString &name) {
  int oldCol = TApp::instance()->getCurrentColumn()->getColumnIndex();
  InsertLayersUndo *undo =
      new InsertLayersUndo(col, oldCol, newCol, layers, name);
  undo->redo();
  TUndoManager::manager()->add(undo);
}

//-----------------------------------------------------------------------------

QString uniqueName(TXsheet *xsh, const std::vector<int> &cols,
                   const QString &name, bool alwaysNumber) {
  std::set<QString> names;
  for (int c : cols)
    names.insert(QString::fromStdString(
        xsh->getStageObject(TStageObjectId::ColumnId(c))->getName()));
  if (!alwaysNumber && !names.count(name)) return name;
  for (int i = alwaysNumber ? 1 : 2;; i++) {
    QString numbered = name + " " + QString::number(i);
    if (!names.count(numbered)) return numbered;
  }
}

//-----------------------------------------------------------------------------

// Above the current layer, and out of the folder it may be in
int getNewColumn(TXsheet *xsh) {
  int col =
      std::max(0, TApp::instance()->getCurrentColumn()->getColumnIndex());
  col = std::min(col, xsh->getColumnCount());
  TXshColumn *column = xsh->getColumn(col);
  if (column && column->isInFolder()) {
    while (column && column->isInFolder()) column = xsh->getColumn(++col);
    col++;  // the folder itself
  } else if (column && !xsh->isColumnEmpty(col))
    col++;
  return col;
}

//-----------------------------------------------------------------------------

// Who animates in twos keeps on animating in twos: the new drawing lasts as
// many frames as the one it comes after. Drawings held for longer than this are
// not the rhythm of anything
const int LongestStep = 12;

// The last drawing of a layer may only be waiting for the next ones, until the
// end of the scene. When that is short it looks like a drawing held on purpose,
// so it is written down here
struct Rest {
  const TXshColumn *m_column;
  int m_start, m_end;
} theRest = {nullptr, 0, 0};

// the layers of a folder share it
const TXshColumn *restOwner(const TXshColumn *column) {
  const TXshColumn *folder =
      const_cast<TXshColumn *>(column)->getAnimationFolder();
  return folder && !column->isLooseInFolder() ? folder : column;
}

void keepRest(TXshColumn *column) {
  const Timing timing(getCells(column));
  const int last = (int)timing.m_blocks.size() - 1;
  if (last >= 0)
    theRest = {restOwner(column), timing.m_blocks[last].m_start,
               timing.end(last)};
}

bool isRest(const TXshColumn *column, const Timing &timing, int i) {
  if (!timing.isLastDrawing(i)) return false;
  return timing.count(i) > LongestStep ||
         (theRest.m_column == restOwner(column) &&
          theRest.m_start == timing.m_blocks[i].m_start &&
          theRest.m_end == timing.end(i));
}

//-----------------------------------------------------------------------------

void newLayer(LayerKind kind) {
  TXsheet *xsh = TApp::instance()->getCurrentXsheet()->getXsheet();
  int row      = std::max(0, TApp::instance()->getCurrentFrame()->getFrame());
  int col      = getNewColumn(xsh);
  std::vector<int> cols;
  for (int c = 0; c < xsh->getColumnCount(); c++)
    if (xsh->getColumn(c) && xsh->getColumn(c)->folderDepth() == 0)
      cols.push_back(c);
  std::vector<NewLayer> layers(
      1, createLayer(kind, uniqueName(xsh, cols, kindName(kind), false), 0,
                     wholeScene(xsh, row), QStack<int>()));
  insertLayers(col, col, layers, QObject::tr("Nova camada"));
  keepRest(xsh->getColumn(col));
}

//-----------------------------------------------------------------------------

// The drawing of the current frame stays one frame more, or one less; the
// following ones move. The other layers of an animation folder follow.
void changeHold(bool longer) {
  TApp *app    = TApp::instance();
  TXsheet *xsh = app->getCurrentXsheet()->getXsheet();
  int col      = app->getCurrentColumn()->getColumnIndex();
  int row      = app->getCurrentFrame()->getFrame();
  TXshColumn *column = col >= 0 ? xsh->getColumn(col) : 0;
  if (column && column->isAnimationFolder()) {
    col    = getTimingLayer(xsh, col);
    column = col >= 0 ? xsh->getColumn(col) : 0;
  }
  if (!column || !column->getLevelColumn() || row < 0) return;
  if (column->isLocked()) {
    DVGui::warning(QObject::tr("A camada está travada."));
    return;
  }

  const std::vector<TXshCell> cells = getCells(column);
  const bool implicit = Preferences::instance()->isImplicitHoldEnabled();
  int start           = std::min(row, (int)cells.size() - 1);
  while (implicit && start >= 0 && cells[start].isEmpty()) start--;
  if (start < 0 || cells[start].isEmpty()) return;
  const TXshCell drawing = cells[start];
  while (start > 0 &&
         (cells[start - 1] == drawing ||
          (implicit && cells[start - 1].isEmpty() &&
           [&]() {  // blanks between two cells of the same drawing
             int r = start - 1;
             while (r >= 0 && cells[r].isEmpty()) r--;
             return r >= 0 && cells[r] == drawing;
           }())))
    start--;
  int end = start;
  while (end + 1 < (int)cells.size() &&
         (cells[end + 1] == drawing ||
          (implicit && cells[end + 1].isEmpty())))
    end++;

  LayerChange change;
  change.m_col      = col;
  change.m_oldCells = change.m_newCells = cells;
  change.m_oldLoose = change.m_newLoose = column->isLooseInFolder();
  if (isLoose(xsh, col)) {
    // only the line between this drawing and the next one
    change.m_newCells = moveDrawingEnd(cells, start, end + (longer ? 2 : 0));
    if (Timing(change.m_newCells).cells() == Timing(cells).cells()) return;
  } else if (longer) {
    // at the end of the layer a blank would not last: repeat the drawing
    const bool isLast = end + 1 == (int)cells.size();
    change.m_newCells.insert(change.m_newCells.begin() + end + 1,
                             implicit && !isLast ? TXshCell() : drawing);
  } else {
    if (end == start) return;
    change.m_newCells.erase(change.m_newCells.begin() + end);
  }
  FollowTimingUndo *undo = new FollowTimingUndo(
      std::vector<LayerChange>(1, change),
      longer ? QObject::tr("Segurar mais 1 quadro")
             : QObject::tr("Segurar menos 1 quadro"));
  undo->redo();
  TUndoManager::manager()->add(undo);
}

//-----------------------------------------------------------------------------

// On the current layer and frame, whatever is selected. On a folder, it is
// done on the layer that has its timing
// A drawing created in the middle of a hold takes the rest of it: the former
// drawing does not come back after the new one

void takeRestOfHold(TXsheet *xsh, int col, const std::vector<TXshCell> &before) {
  TXshColumn *column = xsh->getColumn(col);
  if (!column || !column->getLevelColumn()) return;
  const std::vector<TXshCell> cells = getCells(column);
  int row                           = 0;
  while (row < (int)cells.size() && row < (int)before.size() &&
         cells[row] == before[row])
    row++;
  if (row >= (int)cells.size() || cells[row].isEmpty()) return;
  int held = row - 1;
  while (held >= 0 && cells[held].isEmpty()) held--;
  if (held < 0 || cells[held] == cells[row]) return;

  LayerChange change;
  change.m_col      = col;
  change.m_oldCells = change.m_newCells = cells;
  change.m_oldLoose = change.m_newLoose = column->isLooseInFolder();
  bool changed                          = false;
  for (int r = row + 1; r < (int)cells.size() &&
                        (cells[r].isEmpty() || cells[r] == cells[held]);
       r++) {
    changed              = changed || !cells[r].isEmpty();
    change.m_newCells[r] = cells[row];
  }
  if (!changed) return;
  TUndo *undo = new FollowTimingUndo(std::vector<LayerChange>(1, change),
                                     QObject::tr("Desenho novo"));
  undo->redo();
  TUndoManager::manager()->add(undo);
}

//-----------------------------------------------------------------------------

void newDrawing(bool duplicate) {
  TApp *app     = TApp::instance();
  TXsheet *xsh  = app->getCurrentXsheet()->getXsheet();
  const int col = app->getCurrentColumn()->getColumnIndex();
  int row       = app->getCurrentFrame()->getFrame();
  if (col < 0 || row < 0) return;
  TXshColumn *column = xsh->getColumn(col);
  int target         = col;
  if (column && column->isAnimationFolder()) target = getTimingLayer(xsh, col);
  if (target < 0) return;
  column = xsh->getColumn(target);
  std::vector<TXshCell> before = getCells(column);

  const Timing timing(before);
  const int i = column && column->getLevelColumn() && !column->isLocked()
                    ? timing.blockAt(row)
                    : -1;
  LayerChange longer;
  bool isLonger = false, rest = false;
  if (i >= 0 && timing.m_blocks[i].isDrawing()) {
    const int start = timing.m_blocks[i].m_start, end = timing.end(i);
    const bool last = timing.isLastDrawing(i);
    int room        = 0;  // frames to add, for the new drawing
    if (isRest(column, timing, i)) {
      rest = true;
      if (row == start) {
        const int step = i > 0 && timing.m_blocks[i - 1].isDrawing() &&
                                 timing.count(i - 1) <= LongestStep
                             ? timing.count(i - 1)
                             : 1;
        row            = std::min(end, start + step);
        if (row == end) {  // it was the last one that fits in the scene
          room = step;
          rest = false;
        }
      }
    } else if (last ? row == start || row == end - 1 || end - start <= 4
                    : row == start && !isLoose(xsh, target)) {
      room = end - start;
      row  = end;
    }
    // in the middle of a hold, the new drawing takes what is left of it
    if (room > 0) {
      Timing more = timing;
      for (int k = i + 1; k < (int)more.m_blocks.size(); k++)
        more.m_blocks[k].m_start += room;
      more.m_length += room;
      longer.m_col      = target;
      longer.m_oldCells = before;
      longer.m_newCells = before = more.cells();
      longer.m_oldLoose = longer.m_newLoose = column->isLooseInFolder();
      isLonger                              = true;
    }
  }

  const QString name = duplicate ? QObject::tr("Duplicar desenho")
                                 : QObject::tr("Desenho novo");
  TUndoManager::manager()->beginBlock();
  if (isLonger) {
    TUndo *undo =
        new FollowTimingUndo(std::vector<LayerChange>(1, longer), name);
    undo->redo();
    TUndoManager::manager()->add(undo);
  }
  app->getCurrentFrame()->setFrame(row);
  TCellSelection selection;
  selection.selectCell(row, target);
  if (duplicate)
    selection.duplicateFrames();
  else
    selection.createBlankDrawings();
  takeRestOfHold(xsh, target, before);
  TUndoManager::manager()->endBlock();
  if (target != col) app->getCurrentColumn()->setColumnIndex(col);
  if (rest) {
    keepRest(column);
  }
}

//-----------------------------------------------------------------------------

void newAnimationFolder() {
  TApp *app    = TApp::instance();
  TXsheet *xsh = app->getCurrentXsheet()->getXsheet();
  int row      = std::max(0, app->getCurrentFrame()->getFrame());
  int col      = getNewColumn(xsh);

  std::vector<int> folders;
  for (int c = 0; c < xsh->getColumnCount(); c++)
    if (xsh->isFolderColumn(c)) folders.push_back(c);

  int id = xsh->getNewFolderId();
  QStack<int> stack;
  stack.push(id);
  std::vector<std::pair<int, TFrameId>> timing = wholeScene(xsh, row);

  std::vector<NewLayer> layers;
  for (LayerKind kind : {Paint, Line, Sketch})
    layers.push_back(createLayer(kind, kindName(kind), id, timing, stack));

  TXshFolderColumn *folderColumn = new TXshFolderColumn;
  folderColumn->setXsheet(xsh);
  folderColumn->setFolderColumnFolderId(id);
  folderColumn->setAnimationFolder(true);
  NewLayer folder;
  folder.m_column = folderColumn;
  folder.m_name = uniqueName(xsh, folders, QObject::tr("Animação"), true);
  layers.push_back(folder);

  insertLayers(col, col + 1, layers, QObject::tr("Nova pasta de animação"));
  const int timingCol = getTimingLayer(xsh, getFolder(xsh, col + 1));
  if (timingCol >= 0) keepRest(xsh->getColumn(timingCol));
}

//-----------------------------------------------------------------------------

void newFolderLayer(LayerKind kind) {
  TApp *app     = TApp::instance();
  TXsheet *xsh  = app->getCurrentXsheet()->getXsheet();
  int col       = app->getCurrentColumn()->getColumnIndex();
  int folderCol = getFolder(xsh, col);
  if (folderCol < 0) {
    DVGui::warning(QObject::tr(
        "Escolha antes uma pasta de animação, ou uma camada dentro dela."));
    return;
  }

  TXshFolderColumn *folder = xsh->getColumn(folderCol)->getFolderColumn();
  int id                   = folder->getFolderColumnFolderId();
  QStack<int> stack        = folder->getFolderIdStack();
  stack.push(id);

  std::vector<std::pair<int, TFrameId>> timing;
  int timingCol = getTimingLayer(xsh, folderCol);
  if (timingCol >= 0) {
    std::vector<TXshCell> cells = getCells(xsh->getColumn(timingCol));
    for (int r = 0; r < (int)cells.size(); r++)
      if (!cells[r].isEmpty())
        timing.push_back(std::make_pair(r, cells[r].getFrameId()));
  } else
    timing.push_back(std::make_pair(
        std::max(0, app->getCurrentFrame()->getFrame()), TFrameId(1)));

  if (!folder->isExpanded()) xsh->openCloseFolder(folderCol, true);

  std::vector<NewLayer> layers(
      1, createLayer(kind,
                     uniqueName(xsh, getLayers(xsh, folderCol), kindName(kind),
                                false),
                     id, timing, stack));
  // Above the current layer, or on the top of the folder
  int newCol = col == folderCol ? folderCol : col + 1;
  insertLayers(newCol, newCol, layers, QObject::tr("Nova camada na pasta"));
}

//-----------------------------------------------------------------------------

void toggleLoose() {
  TApp *app          = TApp::instance();
  TXsheet *xsh       = app->getCurrentXsheet()->getXsheet();
  int col            = app->getCurrentColumn()->getColumnIndex();
  TXshColumn *column = col >= 0 ? xsh->getColumn(col) : 0;
  if (!column || !column->getLevelColumn() || !column->getAnimationFolder()) {
    DVGui::warning(
        QObject::tr("Escolha antes uma camada de uma pasta de animação."));
    return;
  }

  LayerChange change;
  QString name;
  if (!AnimationFolder::isLoose(xsh, col)) {
    change.m_col      = col;
    change.m_oldCells = change.m_newCells = getCells(column);
    change.m_oldLoose                     = column->isLooseInFolder();
    change.m_newLoose                     = true;
    name = QObject::tr("Soltar camada do tempo da pasta");
  } else {
    int folderCol = getFolder(xsh, col), leader = -1;
    for (int c : getLayers(xsh, folderCol))
      if (c != col && leader < 0 && !xsh->getColumn(c)->isLooseInFolder() &&
          getLevel(getCells(xsh->getColumn(c))))
        leader = c;
    if (leader < 0 ||
        !makeFollow(xsh, col, getCells(xsh->getColumn(leader)), {}, {}, {},
                    {}, change)) {
      DVGui::warning(
          QObject::tr("Esta camada não pode seguir o tempo da pasta."));
      return;
    }
    name = QObject::tr("Seguir o tempo da pasta");
  }

  FollowTimingUndo *undo =
      new FollowTimingUndo(std::vector<LayerChange>(1, change), name);
  undo->redo();
  TUndoManager::manager()->add(undo);
}

//-----------------------------------------------------------------------------

class OutOfVideoUndo final : public TUndo {
  int m_col;

public:
  OutOfVideoUndo(int col) : m_col(col) {}
  void redo() const override {
    TXshColumn *column =
        TApp::instance()->getCurrentXsheet()->getXsheet()->getColumn(m_col);
    if (column) column->setOutOfVideo(!column->isOutOfVideo());
    notifyChange();
  }
  void undo() const override { redo(); }
  int getSize() const override { return sizeof(*this); }
  QString getHistoryString() override {
    return QObject::tr("Sair ou não no vídeo final");
  }
  int getHistoryType() override { return HistoryType::Xsheet; }
};

//-----------------------------------------------------------------------------

void toggleOutOfVideo() {
  TApp *app          = TApp::instance();
  int col            = app->getCurrentColumn()->getColumnIndex();
  TXshColumn *column =
      col >= 0 ? app->getCurrentXsheet()->getXsheet()->getColumn(col) : 0;
  if (!column || !column->getLevelColumn()) return;
  TUndo *undo = new OutOfVideoUndo(col);
  undo->redo();
  TUndoManager::manager()->add(undo);
}

//-----------------------------------------------------------------------------

class ToggleVectorLineCommand final : public MenuItemHandler {
public:
  ToggleVectorLineCommand() : MenuItemHandler(MI_ToggleVectorLine) {}
  void execute() override {
    VectorLine =
        CommandManager::instance()->getAction(MI_ToggleVectorLine)->isChecked()
            ? 1
            : 0;
  }
} toggleVectorLineCommand;

class ToggleOutOfVideoCommand final : public MenuItemHandler {
public:
  ToggleOutOfVideoCommand() : MenuItemHandler(MI_ToggleOutOfVideo) {}
  void execute() override { toggleOutOfVideo(); }
} toggleOutOfVideoCommand;

class NewAnimationFolderCommand final : public MenuItemHandler {
public:
  NewAnimationFolderCommand() : MenuItemHandler(MI_NewAnimationFolder) {}
  void execute() override { newAnimationFolder(); }
} newAnimationFolderCommand;

class NewFolderLayerCommand final : public MenuItemHandler {
  LayerKind m_kind;

public:
  NewFolderLayerCommand(const char *id, LayerKind kind)
      : MenuItemHandler(id), m_kind(kind) {}
  void execute() override { newFolderLayer(m_kind); }
};
NewFolderLayerCommand newSketchLayerCommand(MI_NewFolderSketchLayer, Sketch);
NewFolderLayerCommand newLineLayerCommand(MI_NewFolderLineLayer, Line);
NewFolderLayerCommand newPaintLayerCommand(MI_NewFolderPaintLayer, Paint);

class NewLayerCommand final : public MenuItemHandler {
  LayerKind m_kind;

public:
  NewLayerCommand(const char *id, LayerKind kind)
      : MenuItemHandler(id), m_kind(kind) {}
  void execute() override { newLayer(m_kind); }
};
NewLayerCommand newLineCommand(MI_NewLineLayer, Line);
NewLayerCommand newPaintCommand(MI_NewPaintLayer, Paint);

class NewDrawingCommand final : public MenuItemHandler {
  bool m_duplicate;

public:
  NewDrawingCommand(const char *id, bool duplicate)
      : MenuItemHandler(id), m_duplicate(duplicate) {}
  void execute() override { newDrawing(m_duplicate); }
};
NewDrawingCommand newDrawingCommand(MI_NewDrawing, false);
NewDrawingCommand duplicateDrawingCommand(MI_DuplicateDrawing, true);

class ChangeHoldCommand final : public MenuItemHandler {
  bool m_longer;

public:
  ChangeHoldCommand(const char *id, bool longer)
      : MenuItemHandler(id), m_longer(longer) {}
  void execute() override { changeHold(m_longer); }
};
ChangeHoldCommand holdLongerCommand(MI_HoldLonger, true);
ChangeHoldCommand holdShorterCommand(MI_HoldShorter, false);

class ToggleLooseLayerCommand final : public MenuItemHandler {
public:
  ToggleLooseLayerCommand() : MenuItemHandler(MI_ToggleLooseLayer) {}
  void execute() override { toggleLoose(); }
} toggleLooseLayerCommand;

}  // namespace

//-----------------------------------------------------------------------------

void AnimationFolder::createFolder(int frames) {
  theLeastLength = frames;
  newAnimationFolder();
  theLeastLength = 0;
}

//-----------------------------------------------------------------------------

int AnimationFolder::getDropRow(TXsheet *xsh, int col, int first, int last,
                                double time) {
  TXshColumn *column = xsh->getColumn(col);
  if (!column) return -1;
  const std::vector<TXshCell> cells = getCells(column);
  const int count                   = (int)cells.size();
  // between two drawings, or at the ends
  int best = -1;
  for (int r = 0; r <= count; r++) {
    if (r > 0 && r < count && cells[r] == cells[r - 1]) continue;
    if (best < 0 || std::abs(r - time) < std::abs(best - time)) best = r;
  }
  return best >= first && best <= last + 1 ? -1 : best;
}

//-----------------------------------------------------------------------------

int AnimationFolder::moveDrawing(int col, int first, int last, int before) {
  TXsheet *xsh       = TApp::instance()->getCurrentXsheet()->getXsheet();
  TXshColumn *column = xsh->getColumn(col);
  if (!column || !column->getLevelColumn() || column->isLocked()) return -1;
  const std::vector<TXshCell> cells = getCells(column);
  if (first < 0 || last < first || last >= (int)cells.size() || before < 0 ||
      before > (int)cells.size() || (before >= first && before <= last + 1))
    return -1;
  LayerChange change;
  change.m_col      = col;
  change.m_oldCells = change.m_newCells = cells;
  change.m_oldLoose = change.m_newLoose = column->isLooseInFolder();
  auto begin                            = change.m_newCells.begin();
  if (before > last)
    std::rotate(begin + first, begin + last + 1, begin + before);
  else
    std::rotate(begin + before, begin + first, begin + last + 1);
  TUndo *undo = new FollowTimingUndo(std::vector<LayerChange>(1, change),
                                     QObject::tr("Mudar desenho de lugar"));
  undo->redo();
  TUndoManager::manager()->add(undo);
  return before > last ? before - (last - first + 1) : before;
}

//-----------------------------------------------------------------------------

void AnimationFolder::linkLayers(TXsheet *xsh) {
  for (int c = 0; c < xsh->getColumnCount(); c++) {
    TXshColumn *column = xsh->getColumn(c);
    if (!column || column->isAnimationFolder()) continue;
    const TStageObjectId id = TStageObjectId::ColumnId(c);
    TXshColumn *folder      = column->getAnimationFolder();
    if (!folder && !xsh->getStageObjectTree()->getStageObject(id, false))
      continue;
    TStageObject *object        = xsh->getStageObject(id);
    const TStageObjectId parent = object->getParent();
    TXshColumn *old =
        parent.isColumn() ? xsh->getColumn(parent.getIndex()) : nullptr;
    // a link made by hand, with something else, is respected
    const bool isOurs = old && old->isAnimationFolder();
    if (folder ? (folder != old && (isOurs || parent.isTable() ||
                                    parent == TStageObjectId::NoneId))
               : isOurs)
      object->setParent(folder ? TStageObjectId::ColumnId(folder->getIndex())
                               : TStageObjectId::TableId);
  }
}

bool AnimationFolder::movesWhole() { return MoveWholeFolder != 0; }

void AnimationFolder::setMovesWhole(bool on) {
  MoveWholeFolder = on ? 1 : 0;
  chooseMoved();
  TApp::instance()->getCurrentTool()->notifyToolChanged();
}

void AnimationFolder::chooseMoved() {
  TApp *app                = TApp::instance();
  TTool *tool              = app->getCurrentTool()->getTool();
  const int col            = app->getCurrentColumn()->getColumnIndex();
  TXsheet *xsh             = app->getCurrentXsheet()->getXsheet();
  const TStageObjectId now = app->getCurrentObject()->getObjectId();
  if (!tool || col < 0 || !xsh->getColumn(col) || !now.isColumn()) return;
  const int folder   = getFolder(xsh, col);
  const bool isWhole = tool->getName() == T_Move && movesWhole() && folder >= 0;
  const TStageObjectId id = TStageObjectId::ColumnId(isWhole ? folder : col);
  if (now == id) return;
  if (isWhole) linkLayers(xsh);
  app->getCurrentObject()->setObjectId(id);
  tool->updateMatrix();
  tool->updateEnabled();
}

bool AnimationFolder::isLineVector() { return VectorLine != 0; }
