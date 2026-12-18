#pragma once

#ifndef ATRITOCAMERA_INCLUDED
#define ATRITOCAMERA_INCLUDED

#include "tgeometry.h"
#include "toonz/tstageobjectid.h"

#include <QWidget>
#include <set>

class XsheetViewer;

//=============================================================================
// The camera of the scene, as a frame that is moved over the paper.
//
// It is the camera of Tahoma2D: its positions are the keyframes of the stage
// object, the shake is a pegbar above it, and the depth of a layer is its Z
// with the change of size undone. So the scenes open anywhere.
//-----------------------------------------------------------------------------

namespace AtritoCamera {

struct Position {
  double m_x = 0, m_y = 0;  // inches
  double m_zoom  = 1;       // 2: the double of the size
  double m_angle = 0;       // degrees
};

enum Ease { Linear = 0, Smooth, SlowStart, SlowEnd };

Position position(double frame);
//! Marks a position in the frame, that can be undone
void setPosition(int frame, const Position &position);
//! From the camera to the stage, with the shake
TAffine placement(double frame);
TRectD frameRect();

// The positions of the camera, or of a layer or folder (id); NoneId is the
// camera
std::set<int> keys(const TStageObjectId &id = TStageObjectId::NoneId);
void addKey(int frame, const TStageObjectId &id = TStageObjectId::NoneId);
void removeKey(int frame, const TStageObjectId &id = TStageObjectId::NoneId);
//! It stays where it was in the first one
void removeAllKeys(const TStageObjectId &id = TStageObjectId::NoneId);
bool moveKey(int from, int to,
             const TStageObjectId &id = TStageObjectId::NoneId);
//! Stays still from the last position to here
void holdUntil(int frame, const TStageObjectId &id = TStageObjectId::NoneId);
//! Nothing changes between the two
bool isStill(int k0, int k1, const TStageObjectId &id);
//! What the row under the ruler shows: the layer of the Move tool, or NoneId
//! for the camera
TStageObjectId laneId();
//! Clicked in that row; -1 for none
extern int theSelectedKey;
//! Del: the selected position, or else all of them
void deleteSelected();
//! Marks the layer, or the folder, in the frame with a new value. Can be
//! undone. It turns around what is drawn, unless a center was chosen before
void setMove(const TStageObjectId &id, int frame, int channel, double value);
void prepareCenter(const TStageObjectId &id, int frame);
//! What is drawn in the layer, or in the folder; aff is applied to it
TRectD drawnArea(int col, int frame, const TAffine &aff);
//! Frames what the current layer shows
void frameLayer(int frame);

//! Of the movement that goes through the frame
Ease ease(int frame, const TStageObjectId &id = TStageObjectId::NoneId);
void setEase(int frame, Ease ease,
             const TStageObjectId &id = TStageObjectId::NoneId);

double shake();  // 0 - 100
//! count 0: in the whole scene
void setShake(double amount, int from, int count);
bool isShakeImpact();

//! -2 (far) to 2 (near), and 0 for the ones that are in their place
int depth(int col);
void setDepth(int col, int depth);

//! Puts the changes made until endChange() in one undo
void beginChange(const TStageObjectId &id = TStageObjectId::NoneId);
void cancelChange();
void endChange(const QString &name);

}  // namespace AtritoCamera

//=============================================================================
// CameraLane
//-----------------------------------------------------------------------------
// The row of the camera in the timeline, under the ruler

class CameraLane final : public QWidget {
  Q_OBJECT

  XsheetViewer *m_viewer;
  int m_pressed, m_dragged;  // frame of the key, or -1
  int m_hover;

public:
  static const int Height = 40;

  CameraLane(XsheetViewer *viewer);
  //! While the camera is in use, or when it has positions
  static bool isNeeded();

protected:
  void paintEvent(QPaintEvent *) override;
  void mousePressEvent(QMouseEvent *) override;
  void mouseMoveEvent(QMouseEvent *) override;
  void mouseReleaseEvent(QMouseEvent *) override;
  void contextMenuEvent(QContextMenuEvent *) override;
  void leaveEvent(QEvent *) override;
  void keyPressEvent(QKeyEvent *) override;
  bool event(QEvent *) override;

private:
  int headerWidth() const;
  int xOf(double frame) const;
  int frameAt(int x) const;
  int keyAt(const QPoint &pos) const;
};

#endif  // ATRITOCAMERA_INCLUDED
