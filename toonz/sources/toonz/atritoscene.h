#pragma once

#ifndef ATRITOSCENE_INCLUDED
#define ATRITOSCENE_INCLUDED

#include "tgeometry.h"

#include <QPixmap>

class TXshSimpleLevel;

#include <QDialog>
#include <QString>

class TFilePath;

//=============================================================================
// What Atrito Studio knows about a scene and the scene file does not hold: how
// much paper there is around the video, the safe area and the perspective.
//
// It goes in a small text file beside the scene, with the same name and the
// extension "atrito", so that the scenes stay as Tahoma2D writes them. Without
// that file a scene opens as usual, with paper of the size of the video.
//-----------------------------------------------------------------------------

namespace AtritoScene {

struct SafeArea {
  QString m_name;
  // per cent of the height (top, bottom) and of the width (sides)
  double m_top, m_bottom, m_side;
};

struct Extras {
  // where one can draw, relative to the video
  TPointD m_paper = TPointD(1, 1);
  SafeArea m_safe;
  QString m_perspective;  // as the perspective tool writes it
};

//! Of the current scene
Extras &extras();
void reset();
void load(const TFilePath &scenePath);
void save(const TFilePath &scenePath);

const QList<SafeArea> &safeAreas();
//! The one made for a video of that size
SafeArea safeAreaFor(int width, int height);

//! Gives the current scene more or less paper. The drawings that are already
//! there grow with it, and never lose anything
void setPaper(const TPointD &scale);
//! How much can be drawn out of the video, for a video of that size
double paperFor(int width, int height, bool big);
//! Not smaller than the video, nor too much for the memory
TPointD limitPaper(int width, int height, TPointD paper);
//! The small picture of a drawing without what is out of the video
QPixmap cropToVideo(const QPixmap &icon, TXshSimpleLevel *level);
//! Gives the current level that room, if it was made without it
void growCurrentLevel();

}  // namespace AtritoScene

//=============================================================================
// ScenePopup: a new scene, or the size of the current one
//-----------------------------------------------------------------------------

class ScenePopup final : public QDialog {
  Q_OBJECT

public:
  //! Returns false when the user gives up
  static bool createScene(QWidget *parent);
  static void editScene(QWidget *parent);

private:
  class Impl;
  Impl *m_imp;

  ScenePopup(QWidget *parent, bool isNew);
  ~ScenePopup();
  void apply();

protected:
  void paintEvent(QPaintEvent *) override;
};

#endif  // ATRITOSCENE_INCLUDED
