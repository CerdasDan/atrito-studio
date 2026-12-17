#pragma once

#ifndef ATRITOPERSPECTIVE_INCLUDED
#define ATRITOPERSPECTIVE_INCLUDED

#include "tcommon.h"
#include "tgeometry.h"
#include "tools/tool.h"

#include <string>
#include <vector>

#undef DVAPI
#undef DVVAR
#ifdef TNZTOOLS_EXPORTS
#define DVAPI DV_EXPORT_API
#define DVVAR DV_EXPORT_VAR
#else
#define DVAPI DV_IMPORT_API
#define DVVAR DV_IMPORT_VAR
#endif

class TStroke;

//=============================================================================
// Perspective of Atrito Studio: one, two or three vanishing points over a
// horizon. The strokes follow it by themselves, freehand or not.
//
// All the positions are on the stage, so the guides stay in their place over
// the paper whatever the layer or the camera do.
//-----------------------------------------------------------------------------

class DVAPI AtritoPerspective {
public:
  struct Data {
    int m_points = 2;          // 1 - 3
    TPointD m_vanishing[3];    // left, right, and above or below
    TPointD m_anchor[3];       // where the ruler of each point starts
    bool m_snaps[3] = {true, true, true};  // the third: the vertical lines
    bool m_placed   = false;
    bool m_strokes = true, m_shapes = true;  // what follows the guides
    int m_lines     = 12;  // of each point
    int m_opacity   = 60;  // per cent
    bool m_locked   = true;  // the points stay on the horizon
    int m_plane     = 0;     // where the shapes are, see planeNames()
  };

  static AtritoPerspective *instance();

  Data &data() { return m_data; }
  //! The point that is being looked for in the drawing, or -1
  int m_finding = -1;
  //! Places the points around the video. Returns false if they were there
  bool placeIfNeeded();
  void setPoints(int count);

  //! Of the horizon, in radians
  double horizonAngle() const;
  TPointD horizonPoint() const;
  void levelHorizon();

  //! The guides are on the screen
  bool isShown() const;
  bool isSnapping() const;

  // Freehand: the first moments of a stroke tell which point it goes to
  void startStroke(const TPointD &pos, bool straight);
  TPointD followStroke(const TPointD &pos, double pixelSize);
  void endStroke() { m_active = false; }
  bool isFollowing() const { return m_active; }
  //! Where the stroke is going; false before knowing
  bool strokeTarget(TPointD &from, TPointD &to) const;

  //! The shapes of the geometric tool are drawn on a plane
  bool hasPlanes() const;
  std::vector<std::string> planeNames() const;
  //! The corners of a rectangle of that plane, from opposite corners given in
  //! the coordinates of the drawing; empty if there is none
  std::vector<TPointD> rectangle(const TPointD &a, const TPointD &b,
                                 const TAffine &toStage) const;
  //! The circle inside it
  std::vector<TPointD> ellipse(const std::vector<TPointD> &corners) const;

  std::string toString() const;
  void fromString(const std::string &text);

  void drawGuides(const TRectD &paper, double pixelSize) const;

private:
  // Line that goes by pos: to a vanishing point, or along a direction
  struct Direction {
    bool m_isPoint;
    TPointD m_value;
    TPointD at(const TPointD &pos) const;
  };
  std::vector<Direction> directions(bool all) const;

  Data m_data;
  bool m_active = false, m_straight = false, m_decided = false;
  TPointD m_origin;
  Direction m_direction = {false, TPointD(1, 0)};
};

#endif  // ATRITOPERSPECTIVE_INCLUDED
