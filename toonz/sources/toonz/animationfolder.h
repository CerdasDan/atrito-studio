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
  void sync();

private slots:
  void onHistoryChanged();
  void onXsheetSwitched();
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

//! The new line layers are vector levels, and not raster ones
bool isLineVector();

}  // namespace AnimationFolder

#endif  // ANIMATIONFOLDER_INCLUDED
