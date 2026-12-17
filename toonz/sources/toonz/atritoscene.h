#pragma once

#ifndef ATRITOSCENE_INCLUDED
#define ATRITOSCENE_INCLUDED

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
  double m_paper = 1;  // size of the paper, relative to the video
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
void setPaper(double scale);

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
