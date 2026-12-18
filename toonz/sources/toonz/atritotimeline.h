#pragma once

#ifndef ATRITOTIMELINE_INCLUDED
#define ATRITOTIMELINE_INCLUDED

#include <QWidget>

class AtritoButton;
class QRect;
class QLabel;
class QToolButton;

//=============================================================================
// TimelineBar
//-----------------------------------------------------------------------------
// Atrito Studio: the bar above the timeline. Playback and current frame on the
// left, the operations on the drawings on the right.

class TimelineBar final : public QWidget {
  Q_OBJECT

  AtritoButton *m_play;
  QLabel *m_frameLabel;
  QToolButton *m_rateButton;

public:
  static const int Height = 38;

  TimelineBar(QWidget *parent);

protected:
  void paintEvent(QPaintEvent *) override;
  void showEvent(QShowEvent *) override;

private slots:
  void refresh();
  void onRateClicked();
};

//! Where the eye of a layer is, among the names of the timeline
QRect timelineEyeRect(int width, int top, int rowHeight, bool hasColor);

#endif  // ATRITOTIMELINE_INCLUDED
