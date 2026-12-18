#pragma once

#ifndef ANIMATIONFOLDER_INCLUDED
#define ANIMATIONFOLDER_INCLUDED

#include "toonz/txshcell.h"
#include "toonz/txshcolumn.h"
#include "toonz/txshsimplelevel.h"

#include <QObject>

#include <map>
#include <vector>

class TXsheet;

// Animation folders of Atrito Studio.
//
// The layers of an animation folder share the same timing: drawing number N of
// a layer is exposed exactly where drawing number N of the others is. Whatever
// the operation that changed the timing of a layer was, when it is over this
// class repeats the result on the layers that were following it, and joins
// that to the operation in the undo history.
//
// Layers whose timing was already different are left alone.

class AnimationFolderSync final : public QObject {
  Q_OBJECT

  struct Layer {
    std::vector<TXshCell> m_cells;
    std::vector<TFrameId> m_levelFids;
  };
  // timing of the layers when the last operation ended
  std::map<TXshColumn *, Layer> m_layers;
  // the ones with a timing of their own
  std::map<TXshColumn *, std::vector<TXshCell>> m_looseLayers;
  // all of them
  std::map<TXshColumn *, Layer> m_timings;
  TXsheet *m_xsheet;
  bool m_pending, m_running;
  std::vector<std::pair<TFrameId, TFrameId>> m_duplicates;

  AnimationFolderSync();

public:
  static AnimationFolderSync *instance();

  //! The duplicated drawing is to be duplicated in the other layers too
  void addDuplicate(const TFrameId &src, const TFrameId &dst) {
    m_duplicates.push_back(std::make_pair(src, dst));
  }

private:
  void takeSnapshot();
  void holdNewDrawing();
  void sync();

private slots:
  void onHistoryChanged();
  void onXsheetSwitched();
  void onObjectSwitched();
  void onTimeout();
};

namespace AnimationFolder {

//! The cells as they are written in the column: no implicit holds or loops
std::vector<TXshCell> getCells(TXshColumn *column);
//! The only drawing level of the cells, or 0 (none, several, or not drawings)
TXshSimpleLevel *getLevel(const std::vector<TXshCell> &cells);
bool sameTiming(const std::vector<TXshCell> &a, const std::vector<TXshCell> &b);

//! Index of the layers directly inside the folder, from top to bottom
std::vector<int> getLayers(TXsheet *xsh, int folderCol);
//! Index of the animation folder the column is, or is directly in; or -1
int getFolder(TXsheet *xsh, int col);
//! The layer that shows the timing of the folder: the first one following it
int getTimingLayer(TXsheet *xsh, int folderCol);
//! True when the layer has, or may have, a timing of its own
bool isLoose(TXsheet *xsh, int col);
//! A loose layer has its own timing, but not its own clock: to make a drawing
//! last more, or less, only moves the line between it and the next one, which
//! always keeps a frame. The last one is free. Returns the new cells; end is
//! the frame after the last one of the drawing that is in the given row
std::vector<TXshCell> moveDrawingEnd(const std::vector<TXshCell> &cells,
                                     int row, int end);
//! The cells of a layer, without undo, and the undo for what was done
void setLayerCells(TXsheet *xsh, int col, const std::vector<TXshCell> &cells);
void addLayerCellsUndo(int col, const std::vector<TXshCell> &before,
                       const std::vector<TXshCell> &after, const QString &name);

//! An animation folder whose drawing lasts that many frames
void createFolder(int frames);

//! Where a drawing dropped at that time would go: the row it would be before,
//! or -1 when it would stay in its place
int getDropRow(TXsheet *xsh, int col, int first, int last, double time);
//! Returns the new row of the drawing, or -1. Can be undone, and the other
//! layers of the folder follow
int moveDrawing(int col, int first, int last, int before);

//! The layers are linked to their folder, so that moving it moves them all.
//! Nothing changes of place: the folders start in the origin
void linkLayers(TXsheet *xsh);
//! The tool that moves things takes the whole folder, or only the layer
bool movesWhole();
void setMovesWhole(bool on);
//! Gives that tool the folder or the layer, according to movesWhole()
void chooseMoved();

//! The new line layers are vector levels, and not raster ones
bool isLineVector();

}  // namespace AnimationFolder

#endif  // ANIMATIONFOLDER_INCLUDED
