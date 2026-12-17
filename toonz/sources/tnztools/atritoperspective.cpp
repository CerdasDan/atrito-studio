#include "tools/atritoperspective.h"

// TnzTools includes
#include "tools/cursors.h"
#include "tools/toolcommandids.h"
#include "tools/toolhandle.h"

// TnzLib includes
#include "toonz/tcamera.h"
#include "toonz/toonzscene.h"
#include "toonz/tscenehandle.h"
#include "toonz/txsheethandle.h"
#include "toonz/stage.h"

// TnzQt includes
#include "toonzqt/menubarcommand.h"

// TnzCore includes
#include "tgl.h"
#include "tundo.h"

#include <QAction>
#include <QObject>
#include <QString>
#include <QStringList>

#include <cmath>

//=============================================================================

namespace {

const TPixel32 Dark(0x1a, 0x1a, 0x1a), Lit(0xed, 0xff, 0x00);
const TPixel32 Colors[] = {TPixel32(0xd9, 0x6f, 0x6f), TPixel32(0x5b, 0x8f, 0xd9),
                           TPixel32(0x8f, 0x8f, 0x8f)};

TRectD videoRect() {
  TTool::Application *app = TTool::getApplication();
  ToonzScene *scene       = app ? app->getCurrentScene()->getScene() : nullptr;
  if (!scene || !scene->getCurrentCamera()) return TRectD(-960, -540, 960, 540);
  return scene->getCurrentCamera()->getStageRect();
}

TRectD paperRect() {
  TTool::Application *app = TTool::getApplication();
  ToonzScene *scene       = app ? app->getCurrentScene()->getScene() : nullptr;
  const TPointD scale = scene ? scene->getPaperScale() : TPointD(1, 1);
  return TScale(scale.x, scale.y) * videoRect();
}

// Where the line by p along u meets the line by q along v
bool meet(const TPointD &p, const TPointD &u, const TPointD &q, const TPointD &v,
          TPointD &result) {
  const double d = cross(u, v);
  if (std::abs(d) < 1e-9 * (norm(u) * norm(v) + 1e-12)) return false;
  result = p + u * (cross(q - p, v) / d);
  return true;
}

bool isChecked(const char *command) {
  QAction *action = CommandManager::instance()->getAction(command);
  return action && action->isChecked();
}

// Lines as wide as asked in pixels, whatever the graphics card allows
void line(const TPointD &a, const TPointD &b, double half,
          const TPixel32 &color) {
  const double length = tdistance(a, b);
  if (length <= 0) return;
  const TPointD u = (b - a) * (half / length), n(-u.y, u.x);
  tglColor(color);
  glBegin(GL_QUADS);
  tglVertex(a + n);
  tglVertex(b + n);
  tglVertex(b - n);
  tglVertex(a - n);
  glEnd();
}

void dashes(const TPointD &a, const TPointD &b, double half, double step,
            const TPixel32 &color) {
  const double length = tdistance(a, b);
  if (length <= 0 || length / step > 4000) return;
  const TPointD u = (b - a) * (1 / length);
  for (double d = 0; d < length; d += step)
    line(a + u * d, a + u * std::min(length, d + step * 0.65), half, color);
}

}  // namespace

//=============================================================================
// AtritoPerspective
//-----------------------------------------------------------------------------

AtritoPerspective *AtritoPerspective::instance() {
  static AtritoPerspective theInstance;
  return &theInstance;
}

//-----------------------------------------------------------------------------

bool AtritoPerspective::placeIfNeeded() {
  if (m_data.m_placed) return false;
  const TRectD r  = videoRect();
  const double lx = r.getLx(), ly = r.getLy(), top = ly * 0.12,
               far_ = std::max(videoRect().getLx() * 0.85, lx * 0.75);
  m_data.m_placed       = true;
  m_data.m_vanishing[0] = m_data.m_points == 1 ? TPointD(0, top)
                                               : TPointD(-far_, top);
  m_data.m_vanishing[1] = TPointD(far_, top);
  m_data.m_vanishing[2] = TPointD(0, -ly * 2.2);
  m_data.m_anchor[0]    = TPointD(lx * 0.22, -ly * 0.30);
  m_data.m_anchor[1]    = TPointD(-lx * 0.22, -ly * 0.30);
  m_data.m_anchor[2]    = TPointD(lx * 0.30, ly * 0.34);
  return true;
}

void AtritoPerspective::setPoints(int count) {
  if (count == m_data.m_points && m_data.m_placed) return;
  const TRectD r = videoRect();
  placeIfNeeded();
  // one point is better in the middle, and two outside
  const double y = horizonPoint().y;
  if (count == 1)
    m_data.m_vanishing[0] = TPointD(0, y);
  else if (m_data.m_points == 1)
    m_data.m_vanishing[0] = TPointD(-videoRect().getLx() * 0.85, y),
    m_data.m_vanishing[1] = TPointD(videoRect().getLx() * 0.85, y);
  m_data.m_points = count;
  m_data.m_plane  = 0;
}

//-----------------------------------------------------------------------------

double AtritoPerspective::horizonAngle() const {
  if (m_data.m_points < 2) return 0;
  const TPointD d = m_data.m_vanishing[1] - m_data.m_vanishing[0];
  if (norm(d) < 1e-6) return 0;
  double angle = std::atan2(d.y, d.x);
  if (angle > (M_PI * 0.5)) angle -= M_PI;
  if (angle < -(M_PI * 0.5)) angle += M_PI;
  return angle;
}

TPointD AtritoPerspective::horizonPoint() const {
  if (m_data.m_points < 2) return m_data.m_vanishing[0];
  // in front of the middle of the video
  const TPointD c = 0.5 * (videoRect().getP00() + videoRect().getP11());
  const TPointD a = m_data.m_vanishing[0];
  const double w  = horizonAngle();
  const TPointD u(std::cos(w), std::sin(w));
  return a + u * ((c - a) * u);
}

void AtritoPerspective::levelHorizon() {
  if (m_data.m_points < 2) return;
  const double y = horizonPoint().y;
  m_data.m_vanishing[0].y = m_data.m_vanishing[1].y = y;
}

//-----------------------------------------------------------------------------

bool AtritoPerspective::isShown() const {
  return m_data.m_placed && isChecked("MI_PerspectiveGuides");
}

bool AtritoPerspective::isSnapping() const {
  return isShown() && isChecked("MI_PerspectiveSnap");
}

//-----------------------------------------------------------------------------

TPointD AtritoPerspective::Direction::at(const TPointD &pos) const {
  const TPointD d = m_isPoint ? m_value - pos : m_value;
  const double n  = norm(d);
  return n > 1e-9 ? d * (1 / n) : TPointD(1, 0);
}

std::vector<AtritoPerspective::Direction> AtritoPerspective::directions(
    bool all) const {
  std::vector<Direction> result;
  const double w = horizonAngle();
  const TPointD along(std::cos(w), std::sin(w)), up(-along.y, along.x);
  if (m_data.m_points == 1) {
    if (all || m_data.m_snaps[0]) result.push_back({true, m_data.m_vanishing[0]});
    if (all || m_data.m_snaps[1]) result.push_back({false, along});
    if (all || m_data.m_snaps[2]) result.push_back({false, up});
    return result;
  }
  if (all || m_data.m_snaps[0]) result.push_back({true, m_data.m_vanishing[0]});
  if (all || m_data.m_snaps[1]) result.push_back({true, m_data.m_vanishing[1]});
  if (all || m_data.m_snaps[2])
    result.push_back(m_data.m_points == 3 ? Direction{true, m_data.m_vanishing[2]}
                                          : Direction{false, up});
  return result;
}

//-----------------------------------------------------------------------------

void AtritoPerspective::startStroke(const TPointD &pos, bool straight) {
  m_active   = isSnapping() && (straight ? m_data.m_shapes : m_data.m_strokes) &&
             !directions(false).empty();
  m_straight = straight;
  m_decided  = false;
  m_origin   = pos;
}

TPointD AtritoPerspective::followStroke(const TPointD &pos, double pixelSize) {
  if (!m_active) return pos;
  const TPointD moved = pos - m_origin;
  if (!m_decided || m_straight) {
    // too short to know: wait, instead of drawing the wrong way
    if (norm(moved) < 7 * pixelSize) return m_origin;
    double best = -1;
    for (const Direction &direction : directions(false)) {
      const double closeness = std::abs(direction.at(m_origin) * moved);
      if (closeness <= best) continue;
      best        = closeness;
      m_direction = direction;
    }
    // a parallel has two ends: the one the stroke goes to
    if (!m_direction.m_isPoint && m_direction.m_value * moved < 0)
      m_direction.m_value = -m_direction.m_value;
    m_decided = true;
  }
  const TPointD u = m_direction.at(m_origin);
  return m_origin + u * (moved * u);
}

bool AtritoPerspective::strokeTarget(TPointD &from, TPointD &to) const {
  if (!m_active || !m_decided) return false;
  from = m_origin;
  to   = m_direction.m_isPoint
             ? m_direction.m_value
             : m_origin + m_direction.m_value * (paperRect().getLx() * 2);
  return true;
}

//-----------------------------------------------------------------------------

bool AtritoPerspective::hasPlanes() const {
  return isSnapping() && m_data.m_shapes && m_data.m_plane > 0;
}

std::vector<std::string> AtritoPerspective::planeNames() const {
  auto name = [](const QString &text) { return text.toStdString(); };
  if (m_data.m_points == 1)
    return {name(QObject::tr("De frente")), name(QObject::tr("No chão")),
            name(QObject::tr("Na parede do lado"))};
  return {name(QObject::tr("De frente")), name(QObject::tr("No chão")),
          name(QObject::tr("Na parede que foge para a esquerda")),
          name(QObject::tr("Na parede que foge para a direita"))};
}

std::vector<TPointD> AtritoPerspective::rectangle(const TPointD &a,
                                                  const TPointD &b,
                                                  const TAffine &toStage) const {
  std::vector<TPointD> corners;
  const std::vector<Direction> d = directions(true);
  if (!hasPlanes() || d.size() != 3) return corners;
  int i = 0, j = 2;
  if (m_data.m_plane == 1)
    j = 1;  // the floor: the two points, or the point and the horizon
  else if (m_data.m_plane == 3)
    i = 1;
  const TPointD p = toStage * a, q = toStage * b;
  TPointD c1, c2;
  if (!meet(p, d[i].at(p), q, d[j].at(q), c1) ||
      !meet(p, d[j].at(p), q, d[i].at(q), c2))
    return corners;
  // across the horizon there is no such rectangle
  const double limit = paperRect().getLx() * 20;
  if (norm(c1) > limit || norm(c2) > limit) return corners;
  const TAffine back = toStage.inv();
  corners            = {a, back * c1, b, back * c2};
  return corners;
}

std::vector<TPointD> AtritoPerspective::ellipse(
    const std::vector<TPointD> &q) const {
  // the projection that takes a square to the four corners
  std::vector<TPointD> points;
  if (q.size() != 4) return points;
  const TPointD s = q[0] - q[1] + q[2] - q[3];
  const TPointD d1 = q[1] - q[2], d2 = q[3] - q[2];
  const double den = cross(d1, d2);
  if (std::abs(den) < 1e-9) return points;
  const double g = cross(s, d2) / den, h = cross(d1, s) / den;
  const double a = q[1].x - q[0].x + g * q[1].x, b = q[3].x - q[0].x + h * q[3].x,
               d = q[1].y - q[0].y + g * q[1].y, e = q[3].y - q[0].y + h * q[3].y;
  const int count = 48;
  for (int i = 0; i <= count; i++) {
    const double t = 2 * M_PI * (i % count) / count;
    const double u = 0.5 + 0.5 * std::cos(t), v = 0.5 + 0.5 * std::sin(t);
    const double w = g * u + h * v + 1;
    if (w < 1e-6) return std::vector<TPointD>();
    points.push_back(TPointD((a * u + b * v + q[0].x) / w,
                             (d * u + e * v + q[0].y) / w));
  }
  return points;
}

//-----------------------------------------------------------------------------

std::string AtritoPerspective::toString() const {
  if (!m_data.m_placed) return std::string();
  QStringList words;
  words << "1" << QString::number(m_data.m_points);
  for (int i = 0; i < 3; i++)
    words << QString::number(m_data.m_vanishing[i].x, 'f', 3)
          << QString::number(m_data.m_vanishing[i].y, 'f', 3)
          << QString::number(m_data.m_anchor[i].x, 'f', 3)
          << QString::number(m_data.m_anchor[i].y, 'f', 3)
          << QString::number(m_data.m_snaps[i] ? 1 : 0);
  words << QString::number(m_data.m_lines) << QString::number(m_data.m_opacity)
        << QString::number(m_data.m_locked ? 1 : 0)
        << QString::number(m_data.m_plane)
        << QString::number(m_data.m_strokes ? 1 : 0)
        << QString::number(m_data.m_shapes ? 1 : 0);
  return words.join(' ').toStdString();
}

void AtritoPerspective::fromString(const std::string &text) {
  m_active = false;
  m_data   = Data();
  const QStringList words =
      QString::fromStdString(text).split(' ', Qt::SkipEmptyParts);
  if (words.size() < 21 || words[0] != "1") return;
  int k           = 1;
  m_data.m_points = qBound(1, words[k++].toInt(), 3);
  for (int i = 0; i < 3; i++) {
    m_data.m_vanishing[i].x = words[k++].toDouble();
    m_data.m_vanishing[i].y = words[k++].toDouble();
    m_data.m_anchor[i].x    = words[k++].toDouble();
    m_data.m_anchor[i].y    = words[k++].toDouble();
    m_data.m_snaps[i]       = words[k++].toInt() != 0;
  }
  m_data.m_lines   = qBound(4, words[k++].toInt(), 60);
  m_data.m_opacity = qBound(5, words[k++].toInt(), 100);
  m_data.m_locked  = words[k++].toInt() != 0;
  m_data.m_plane   = qBound(0, words[k++].toInt(), 3);
  if (words.size() >= k + 2) {
    m_data.m_strokes = words[k++].toInt() != 0;
    m_data.m_shapes  = words[k++].toInt() != 0;
  }
  m_data.m_placed = true;
}

//-----------------------------------------------------------------------------

void AtritoPerspective::drawGuides(const TRectD &paper, double pixel) const {
  if (!m_data.m_placed) return;
  const GLboolean hadBlend = glIsEnabled(GL_BLEND);
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

  auto faded = [this](TPixel32 color) {
    color.m = (int)(m_data.m_opacity * 2.55);
    return color;
  };
  // the part of a line that is on the paper
  auto clipped = [&](const TPointD &p, const TPointD &u, double from,
                     const TPixel32 &color, double half) {
    double t0 = from, t1 = 1e30;
    const double lo[] = {paper.x0 - p.x, paper.y0 - p.y},
                 hi[] = {paper.x1 - p.x, paper.y1 - p.y}, v[] = {u.x, u.y};
    for (int k = 0; k < 2; k++) {
      if (std::abs(v[k]) < 1e-12) {
        if (lo[k] > 0 || hi[k] < 0) return;
        continue;
      }
      double a = lo[k] / v[k], b = hi[k] / v[k];
      if (a > b) std::swap(a, b);
      t0 = std::max(t0, a);
      t1 = std::min(t1, b);
    }
    if (t0 < t1) line(p + u * t0, p + u * t1, half * pixel, color);
  };

  const int count = m_data.m_points;
  for (int i = 0; i < count; i++) {
    const TPointD v = m_data.m_vanishing[i];
    const TPixel32 color = faded(Colors[i]);
    if (paper.enlarge(paper.getLx() * 0.02).contains(v)) {
      const int lines = m_data.m_lines * 2;
      for (int k = 0; k < lines; k++) {
        const double w = 2 * M_PI * k / lines;
        clipped(v, TPointD(std::cos(w), std::sin(w)), 0, color, 0.75);
      }
      continue;
    }
    // only as open as the paper, seen from the point
    const TPointD c    = 0.5 * (paper.getP00() + paper.getP11()) - v;
    const double axis  = std::atan2(c.y, c.x);
    double low = 0, high = 0;
    for (const TPointD &corner :
         {paper.getP00(), paper.getP10(), paper.getP01(), paper.getP11()}) {
      double w = std::atan2(corner.y - v.y, corner.x - v.x) - axis;
      while (w > M_PI) w -= 2 * M_PI;
      while (w < -M_PI) w += 2 * M_PI;
      low  = std::min(low, w);
      high = std::max(high, w);
    }
    for (int k = 0; k <= m_data.m_lines; k++) {
      const double w = axis + low + (high - low) * k / m_data.m_lines;
      clipped(v, TPointD(std::cos(w), std::sin(w)), 0, color, 0.75);
    }
  }

  // the horizon
  const double w = horizonAngle();
  const TPointD u(std::cos(w), std::sin(w)), h = horizonPoint();
  const double reach = paper.getLx() * 0.5 / std::max(0.2, std::cos(w));
  dashes(h - u * reach, h + u * reach, 1.2 * pixel, 18 * pixel, faded(Dark));

  // where the stroke is going
  TPointD from, to;
  if (strokeTarget(from, to)) {
    const TPointD d = normalize(to - from);
    const double length =
        std::min(tdistance(from, to), paper.getLx() * 3);
    line(from - d * (paper.getLx() * 0.0), from + d * length, 2.5 * pixel, Dark);
    line(from, from + d * length, 1.2 * pixel, Lit);
  }
  if (!hadBlend) glDisable(GL_BLEND);
}

//=============================================================================
// PerspectiveGuideTool
//-----------------------------------------------------------------------------

namespace {

class PerspectiveUndo final : public TUndo {
  std::string m_before, m_after;

  void set(const std::string &text) const {
    AtritoPerspective::instance()->fromString(text);
    TTool::Application *app = TTool::getApplication();
    app->getCurrentScene()->notifySceneChanged();
    app->getCurrentTool()->notifyToolChanged();
  }

public:
  PerspectiveUndo(const std::string &before, const std::string &after)
      : m_before(before), m_after(after) {}
  void undo() const override { set(m_before); }
  void redo() const override { set(m_after); }
  int getSize() const override { return 400; }
  QString getHistoryString() override { return QObject::tr("Perspectiva"); }
};

class PerspectiveGuideTool final : public TTool {
  enum Part { Nothing, Horizon, Turn, Vanishing, RulerA, RulerB };
  Part m_part;
  int m_index;
  bool m_dragging;
  TPointD m_first;
  AtritoPerspective::Data m_old;
  std::string m_before;
  // looking for a point in the drawing: the two ends of each line
  std::vector<TPointD> m_lines;

  AtritoPerspective *model() const { return AtritoPerspective::instance(); }

public:
  PerspectiveGuideTool()
      : TTool("T_Perspective")
      , m_part(Nothing)
      , m_index(0)
      , m_dragging(false) {
    bind(TTool::AllTargets);
  }

  ToolType getToolType() const override { return TTool::GenericTool; }
  void updateMatrix() override { setMatrix(TAffine()); }
  std::string getSceneData() override { return model()->toString(); }
  void setSceneData(const std::string &data) override {
    model()->fromString(data);
    model()->m_finding = -1;
  }

  void onActivate() override {
    if (model()->placeIfNeeded()) changed();
    QAction *guides =
        CommandManager::instance()->getAction("MI_PerspectiveGuides");
    if (guides && !guides->isChecked()) guides->trigger();
  }
  void onDeactivate() override { model()->m_finding = -1; }

  bool onPropertyChanged(std::string name) override {
    if (name != "find") return false;
    model()->m_finding = model()->m_finding < 0 ? 0 : -1;
    m_lines.clear();
    invalidate();
    return true;
  }

  int getCursorId() const override {
    return model()->m_finding >= 0    ? ToolCursor::PenCursor
           : m_part == Turn  ? ToolCursor::RotCursor
           : m_part != Nothing ? ToolCursor::MoveCursor
                               : ToolCursor::StrokeSelectCursor;
  }

  //---------------------------------------------------------------------------

  void mouseMove(const TPointD &pos, const TMouseEvent &) override {
    int index       = 0;
    const Part part = partAt(pos, index);
    if (part == m_part && index == m_index) return;
    m_part  = part;
    m_index = index;
    invalidate();
  }

  void leftButtonDown(const TPointD &pos, const TMouseEvent &) override {
    m_first  = pos;
    m_before = model()->toString();
    m_old    = model()->data();
    if (model()->m_finding >= 0) {
      m_lines.push_back(pos);
      m_lines.push_back(pos);
      m_dragging = true;
      return;
    }
    m_part     = partAt(pos, m_index);
    m_dragging = m_part != Nothing;
  }

  void leftButtonDrag(const TPointD &pos, const TMouseEvent &) override {
    if (!m_dragging) return;
    if (model()->m_finding >= 0) {
      if (!m_lines.empty()) m_lines.back() = pos;
      invalidate();
      return;
    }
    AtritoPerspective::Data &data = model()->data();
    data                          = m_old;
    const TPointD delta           = pos - m_first;
    const TPointD center          = model()->horizonPoint();
    const double w                = model()->horizonAngle();
    const TPointD along(std::cos(w), std::sin(w));
    const int count = std::min(2, data.m_points);
    if (m_part == Horizon) {
      for (int i = 0; i < count; i++)
        data.m_vanishing[i] += data.m_points == 1 ? delta : TPointD(0, delta.y);
    } else if (m_part == Turn && data.m_points > 1) {
      const TPointD a = m_first - center, b = pos - center;
      const double turn = std::atan2(b.y, b.x) - std::atan2(a.y, a.x);
      const TAffine aff = TRotation(center, turn * M_180_PI);
      for (int i = 0; i < count; i++)
        data.m_vanishing[i] = aff * data.m_vanishing[i];
    } else if (m_part == Vanishing) {
      // a point that is far away moves faster
      const TPointD v    = m_old.m_vanishing[m_index];
      const double speed = isVisible(v) ? 1 : 4;
      const TPointD d    = delta * speed;
      data.m_vanishing[m_index] =
          v + (data.m_locked && m_index < 2 && data.m_points > 1
                   ? along * (d * along)
                   : d);
    } else if (m_part == RulerA || m_part == RulerB) {
      TPointD a, b;
      ruler(m_old, m_index, a, b);
      (m_part == RulerA ? a : b) = pos;
      TPointD v;
      bool found;
      if (m_index < 2 && (data.m_locked || data.m_points == 1))
        found = meet(a, b - a, center, along, v);
      else  // as far as before, along the ruler
        found = norm(b - a) > 1e-6,
        v     = a + normalize(b - a) * tdistance(m_old.m_vanishing[m_index], a);
      if (found && norm(v) < paperRect().getLx() * 200)
        data.m_vanishing[m_index] = v;
      data.m_anchor[m_index] = a;
    }
    TTool::getApplication()->getCurrentTool()->notifyToolChanged();
    invalidate();
  }

  void leftButtonUp(const TPointD &, const TMouseEvent &) override {
    if (!m_dragging) return;
    m_dragging = false;
    if (model()->m_finding >= 0) {
      const size_t n = m_lines.size();
      if (n >= 2 && tdistance(m_lines[n - 1], m_lines[n - 2]) < 10 * pixel())
        m_lines.resize(n - 2);  // a click, not a line
      if (m_lines.size() == 4) found();
      invalidate();
      return;
    }
    changed();
  }

  //---------------------------------------------------------------------------

  void draw() override {
    if (!getViewer()) return;
    const double px                     = pixel();
    const AtritoPerspective::Data &data = model()->data();
    if (model()->m_finding >= 0) {
      for (size_t i = 0; i + 1 < m_lines.size(); i += 2) {
        line(m_lines[i], m_lines[i + 1], 3.5 * px, Dark);
        line(m_lines[i], m_lines[i + 1], 1.5 * px, Lit);
      }
      return;
    }
    for (int i = 0; i < data.m_points; i++) {
      TPointD a, b;
      ruler(data, i, a, b);
      line(a, b, 3 * px, Dark);
      line(a, b, 1.5 * px, Colors[i]);
      disk(a, hot(RulerA, i) ? 9 : 7, TPixel32::White);
      disk(b, hot(RulerB, i) ? 9 : 7, TPixel32::White);
    }
    const TPointD h = model()->horizonPoint();
    if (data.m_points > 1) {
      const TPointD t = turnPoint();
      line(h, t, 3 * px, Dark);
      line(h, t, 1.2 * px, Lit);
      disk(t, hot(Turn, 0) ? 8 : 6, Lit);
      box(h, hot(Horizon, 0) ? 9 : 7, Lit);
    }
    for (int i = 0; i < data.m_points; i++) {
      const TPointD v = data.m_vanishing[i], p = shownPoint(v);
      const double size = hot(Vanishing, i) ? 13 : 11;
      if (isVisible(v))
        diamond(p, size, Lit);
      else  // there it is
        arrow(p, normalize(v - p), size, Lit);
    }
  }

private:
  double pixel() const { return getPixelSize(); }
  bool hot(Part part, int index) const {
    return m_part == part && m_index == index;
  }

  // what is seen of the stage
  TRectD screen() const {
    return getViewer()->getGeometry().enlarge(-20 * pixel());
  }
  bool isVisible(const TPointD &p) const { return screen().contains(p); }
  // at the edge, when the point itself is out of sight
  TPointD shownPoint(const TPointD &p) const {
    const TRectD s = screen();
    if (s.contains(p)) return p;
    const TPointD c = model()->horizonPoint();
    const TPointD from(tcrop(c.x, s.x0, s.x1), tcrop(c.y, s.y0, s.y1));
    const TPointD d = p - from;
    double t        = 1;
    if (d.x > 0) t = std::min(t, (s.x1 - from.x) / d.x);
    if (d.x < 0) t = std::min(t, (s.x0 - from.x) / d.x);
    if (d.y > 0) t = std::min(t, (s.y1 - from.y) / d.y);
    if (d.y < 0) t = std::min(t, (s.y0 - from.y) / d.y);
    return from + d * std::max(0.0, t);
  }

  static void ruler(const AtritoPerspective::Data &data, int i, TPointD &a,
                    TPointD &b) {
    a               = data.m_anchor[i];
    const TPointD d = data.m_vanishing[i] - a;
    const double length = videoRect().getLx() * 0.17, n = norm(d);
    b = n > 1e-6 ? a + d * (std::min(length, n * 0.6) / n) : a + TPointD(1, 0);
  }

  TPointD turnPoint() const {
    const double w = model()->horizonAngle();
    return model()->horizonPoint() +
           TPointD(std::cos(w), std::sin(w)) * (64 * pixel());
  }

  Part partAt(const TPointD &pos, int &index) const {
    index                               = 0;
    const AtritoPerspective::Data &data = model()->data();
    const double reach                  = 13 * pixel();
    for (int i = 0; i < data.m_points; i++) {
      TPointD a, b;
      ruler(data, i, a, b);
      index = i;
      if (tdistance(pos, b) < reach) return RulerB;
      if (tdistance(pos, a) < reach) return RulerA;
    }
    for (int i = 0; i < data.m_points; i++) {
      index = i;
      if (tdistance(pos, shownPoint(data.m_vanishing[i])) < reach * 1.2)
        return Vanishing;
    }
    index = 0;
    if (data.m_points > 1) {
      if (tdistance(pos, turnPoint()) < reach) return Turn;
      // anywhere on the horizon
      const double w  = model()->horizonAngle();
      const TPointD d = pos - model()->horizonPoint();
      if (std::abs(cross(TPointD(std::cos(w), std::sin(w)), d)) < 8 * pixel())
        return Horizon;
    }
    return Nothing;
  }

  void found() {
    TPointD v;
    AtritoPerspective::Data &data = model()->data();
    if (meet(m_lines[0], m_lines[1] - m_lines[0], m_lines[2],
             m_lines[3] - m_lines[2], v) &&
        norm(v) < paperRect().getLx() * 200) {
      data.m_vanishing[model()->m_finding] = v;
      data.m_anchor[model()->m_finding]    = m_lines[0];
      model()->m_finding++;
    }
    m_lines.clear();
    if (model()->m_finding >= data.m_points) {
      model()->m_finding = -1;
      changed();
    }
    TTool::getApplication()->getCurrentTool()->notifyToolChanged();
  }

  void changed() {
    const std::string after = model()->toString();
    if (after != m_before)
      TUndoManager::manager()->add(new PerspectiveUndo(m_before, after));
    m_before                = after;
    TTool::Application *app = TTool::getApplication();
    app->getCurrentScene()->setDirtyFlag(true);
    app->getCurrentTool()->notifyToolChanged();
    if (getViewer()) invalidate();
  }

  void disk(const TPointD &p, double radius, const TPixel32 &color) const {
    tglColor(Dark);
    tglDrawDisk(p, (radius + 2.5) * pixel());
    tglColor(color);
    tglDrawDisk(p, radius * pixel());
  }
  void box(const TPointD &p, double half, const TPixel32 &color) const {
    for (int pass = 0; pass < 2; pass++) {
      const double d = (pass ? half : half + 2.5) * pixel();
      tglColor(pass ? color : Dark);
      tglFillRect(p.x - d, p.y - d, p.x + d, p.y + d);
    }
  }
  void arrow(const TPointD &p, const TPointD &u, double half,
             const TPixel32 &color) const {
    const TPointD n(-u.y, u.x);
    for (int pass = 0; pass < 2; pass++) {
      const double d = (pass ? half : half + 3) * pixel(),
                   b = (pass ? half * 0.7 : half * 0.7 + 3) * pixel();
      tglColor(pass ? color : Dark);
      glBegin(GL_TRIANGLES);
      tglVertex(p + u * d);
      tglVertex(p - u * b + n * d);
      tglVertex(p - u * b - n * d);
      glEnd();
    }
  }
  void diamond(const TPointD &p, double half, const TPixel32 &color) const {
    for (int pass = 0; pass < 2; pass++) {
      const double d = (pass ? half : half + 3.5) * pixel();
      tglColor(pass ? color : Dark);
      glBegin(GL_QUADS);
      glVertex2d(p.x - d, p.y);
      glVertex2d(p.x, p.y - d);
      glVertex2d(p.x + d, p.y);
      glVertex2d(p.x, p.y + d);
      glEnd();
    }
  }
} perspectiveGuideTool;

}  // namespace
