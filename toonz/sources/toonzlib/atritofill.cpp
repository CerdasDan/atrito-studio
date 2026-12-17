
// Atrito Studio: the bucket for the way an animation folder works, with the
// lines in one layer and the color in another.
//
// 1. The lines are the ones of the layers above, plus the ink of the layer.
// 2. A disk as wide as the gaps to close goes over the free area from the
//    clicked point: it does not fit through the gaps.
// 3. What the disk could not reach, such as the corners, is added when nothing
//    but corners is there.
// 4. The paint goes under the line up to its darkest part, so there is no
//    light border.

#include "ttoonzimage.h"
#include "toonz/fill.h"

#include "toonz/stage.h"
#include "toonz/toonzscene.h"
#include "toonz/tcamera.h"
#include "toonz/tstageobjectid.h"
#include "toonz/tstageobjecttree.h"
#include "toonz/ttilesaver.h"
#include "toonz/txsheet.h"
#include "toonz/txshcell.h"
#include "toonz/txshcolumn.h"
#include "toonz/txshlevelcolumn.h"

#include "tpixelutils.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace {

const int LineThreshold = 64;  // alpha, from 0 to 255, that stops the paint

class Mask {
public:
  int m_lx, m_ly;
  std::vector<unsigned char> m_data;
  Mask(int lx, int ly) : m_lx(lx), m_ly(ly), m_data((size_t)lx * ly, 0) {}
  void add(int x, int y, int alpha) {
    if (x < 0 || y < 0 || x >= m_lx || y >= m_ly) return;
    unsigned char &value = m_data[(size_t)y * m_lx + x];
    value                = std::max((int)value, alpha);
  }
};

//-----------------------------------------------------------------------------

std::vector<int> getLineColumns(TXsheet *xsh, int col) {
  std::vector<int> lines;
  TXshColumn *column = xsh->getColumn(col);
  if (!column) return lines;
  TXshColumn *folder = column->getAnimationFolder();
  for (int c = col + 1; c < xsh->getColumnCount(); c++) {
    TXshColumn *above = xsh->getColumn(c);
    if (!above || above->isEmpty() || !above->getLevelColumn() ||
        !above->isCamstandVisible() || above->isOutOfVideo())
      continue;
    if (folder && above->getAnimationFolder() != folder) continue;
    lines.push_back(c);
  }
  return lines;
}

//-----------------------------------------------------------------------------

TAffine getPlacement(TXsheet *xsh, int col, int frame) {
  return xsh->getPlacement(TStageObjectId::ColumnId(col), frame);
}

//-----------------------------------------------------------------------------
// The ink, without the paint: a shadow or a light above is not a border

bool addInk(Mask &mask, TXsheet *xsh, int c, int col, int frame,
            const TDimension &size, const TPoint &offset) {
  TXshCell cell = xsh->getCell(frame, c);
  if (cell.isEmpty()) return true;
  TToonzImageP ti = cell.getImage(false);
  double dpiX, dpiY, lineDpiX, lineDpiY;
  if (ti) ti->getDpi(lineDpiX, lineDpiY);
  TToonzImageP painted = xsh->getCell(frame, col).getImage(false);
  if (painted) painted->getDpi(dpiX, dpiY);
  // the layers have their centers in the same place, and not always the same
  // size
  if (!ti || !painted || std::abs(dpiX - lineDpiX) > 0.01 ||
      std::abs(dpiY - lineDpiY) > 0.01 || (ti->getSize().lx - size.lx) % 2 ||
      (ti->getSize().ly - size.ly) % 2 ||
      getPlacement(xsh, c, frame) != getPlacement(xsh, col, frame))
    return false;
  TRasterCM32P ras = ti->getRaster();
  if (!ras) return true;
  const int dx = offset.x + (ras->getLx() - size.lx) / 2,
            dy = offset.y + (ras->getLy() - size.ly) / 2;
  ras->lock();
  for (int y = 0; y < mask.m_ly; y++) {
    if (y + dy < 0 || y + dy >= ras->getLy()) continue;
    const TPixelCM32 *pix = ras->pixels(y + dy);
    for (int x = 0; x < mask.m_lx; x++) {
      if (x + dx < 0 || x + dx >= ras->getLx()) continue;
      const int tone = pix[x + dx].getTone();
      if (tone < 255) mask.add(x, y, 255 - tone);
    }
  }
  ras->unlock();
  return true;
}

//-----------------------------------------------------------------------------
// Vectors, pictures and moved layers: what is seen of them over this layer, in
// the video or out of it

void addRendered(Mask &mask, TXsheet *xsh, const std::vector<int> &columns,
                 int col, int frame, const TDimension &size, const TPoint &offset) {
  struct State {
    TXshColumn *m_column;
    bool m_visible;
    UCHAR m_opacity;
  };
  std::vector<State> states;
  for (int c = 0; c < xsh->getColumnCount(); c++) {
    TXshColumn *column = xsh->getColumn(c);
    if (!column || !column->getLevelColumn()) continue;
    states.push_back(
        {column, column->isCamstandVisible(false), column->getOpacity()});
    const bool used =
        std::find(columns.begin(), columns.end(), c) != columns.end();
    column->setCamstandVisible(used);
    if (used) column->setOpacity(255);
  }
  ToonzScene *scene = xsh->getScene();
  TRaster32P ras(size);
  ras->clear();
  double dpiX = 0, dpiY = 0;
  if (TToonzImageP ti = xsh->getCell(frame, col).getImage(false))
    ti->getDpi(dpiX, dpiY);
  if (dpiX <= 0 || dpiY <= 0) {
    const TPointD dpi = scene->getCurrentCamera()->getDpi();
    dpiX              = dpi.x;
    dpiY              = dpi.y;
  }
  const double lx = size.lx * Stage::inch / dpiX,
               ly = size.ly * Stage::inch / dpiY;
  const TAffine camera = xsh->getPlacement(
      xsh->getStageObjectTree()->getCurrentCameraId(), frame);
  scene->renderFrame(ras, frame, xsh,
                     TRectD(-lx / 2, -ly / 2, lx / 2, ly / 2),
                     getPlacement(xsh, col, frame).inv() * camera, true);
  for (const State &state : states) {
    state.m_column->setCamstandVisible(state.m_visible);
    state.m_column->setOpacity(state.m_opacity);
  }

  const int dx = -offset.x, dy = -offset.y;
  ras->lock();
  for (int y = 0; y < ras->getLy(); y++) {
    const TPixel32 *pix = ras->pixels(y);
    for (int x = 0; x < ras->getLx(); x++)
      if (pix[x].m) mask.add(x + dx, y + dy, pix[x].m);
  }
  ras->unlock();
}

//-----------------------------------------------------------------------------
// Squared distance to the nearest line (Felzenszwalb and Huttenlocher)

void distanceLine(const float *f, float *d, int n, std::vector<int> &v,
                  std::vector<float> &z) {
  const float infinite = 1e20f;
  int k                = 0;
  v[0]                 = 0;
  z[0]                 = -infinite;
  z[1]                 = infinite;
  for (int q = 1; q < n; q++) {
    float s;
    for (;;) {
      const int p = v[k];
      s = ((f[q] + (float)q * q) - (f[p] + (float)p * p)) / (2.0f * (q - p));
      if (s > z[k] || k == 0) break;
      k--;
    }
    if (s <= z[k]) s = z[k];
    k++;
    v[k]     = q;
    z[k]     = s;
    z[k + 1] = infinite;
  }
  k = 0;
  for (int q = 0; q < n; q++) {
    while (z[k + 1] < q) k++;
    d[q] = (float)(q - v[k]) * (q - v[k]) + f[v[k]];
  }
}

std::vector<float> squaredDistance(const Mask &mask) {
  const int lx = mask.m_lx, ly = mask.m_ly, n = std::max(lx, ly);
  // larger than any distance in the picture, and exact in a float
  const float farAway = 1e7f;
  std::vector<float> dist((size_t)lx * ly), f(n), d(n), z(n + 1);
  std::vector<int> v(n);
  for (size_t i = 0; i < dist.size(); i++)
    dist[i] = mask.m_data[i] >= LineThreshold ? 0.0f : farAway;
  for (int x = 0; x < lx; x++) {
    for (int y = 0; y < ly; y++) f[y] = dist[(size_t)y * lx + x];
    distanceLine(&f[0], &d[0], ly, v, z);
    for (int y = 0; y < ly; y++) dist[(size_t)y * lx + x] = d[y];
  }
  for (int y = 0; y < ly; y++) {
    float *row = &dist[(size_t)y * lx];
    distanceLine(row, &d[0], lx, v, z);
    std::copy(d.begin(), d.begin() + lx, row);
  }
  return dist;
}

}  // namespace

//=============================================================================

bool fillByLines(const TRasterCM32P &r, const FillParameters &params,
                 TTileSaverCM32 *saver, double gap, TXsheet *xsh, int frame) {
  const int lx = r->getLx(), ly = r->getLy();
  const TPoint seed = params.m_p;
  if (!r->getBounds().contains(seed)) return false;

  r->lock();
  const int wrap      = r->getWrap();
  TPixelCM32 *pixels  = r->pixels(0);
  const int oldPaint  = pixels[seed.y * wrap + seed.x].getPaint();
  const int newPaint  = params.m_styleId;
  if (oldPaint == newPaint || (params.m_emptyOnly && oldPaint != 0)) {
    r->unlock();
    return false;
  }

  // 1. the lines
  Mask lines(lx, ly);
  for (int y = 0; y < ly; y++)
    for (int x = 0; x < lx; x++) {
      const int tone = pixels[y * wrap + x].getTone();
      if (tone < 255) lines.add(x, y, 255 - tone);
    }
  std::vector<int> rendered;
  for (int c : getLineColumns(xsh, params.m_column))
    if (!addInk(lines, xsh, c, params.m_column, frame, params.m_imageSize,
                params.m_imageOffset))
      rendered.push_back(c);
  if (!rendered.empty())
    addRendered(lines, xsh, rendered, params.m_column, frame,
                params.m_imageSize, params.m_imageOffset);

  const std::vector<float> dist = squaredDistance(lines);
  const int start               = seed.y * lx + seed.x;
  auto isFree                   = [&](int i) {
    return lines.m_data[i] < LineThreshold &&
           pixels[i / lx * wrap + i % lx].getPaint() == oldPaint;
  };
  if (lines.m_data[start] >= LineThreshold) {
    r->unlock();
    return false;
  }

  // 2. the disk; a smaller one when the clicked point is in a narrow place
  float radius = (float)std::max(0.0, gap * 0.5);
  radius = std::min(radius, std::max(0.0f, std::sqrt(dist[start]) - 1.0f));
  const float radius2 = radius * radius;

  enum { None, Filled, Rejected };
  std::vector<unsigned char> state((size_t)lx * ly, None);
  std::vector<int> area, stack;
  auto neighbours = [&](int i, auto visit) {
    const int x = i % lx, y = i / lx;
    if (x > 0) visit(i - 1);
    if (x < lx - 1) visit(i + 1);
    if (y > 0) visit(i - lx);
    if (y < ly - 1) visit(i + lx);
  };
  state[start] = Filled;
  area.push_back(start);
  for (size_t k = 0; k < area.size(); k++)
    neighbours(area[k], [&](int i) {
      if (state[i] != None || dist[i] <= radius2 || !isFree(i)) return;
      state[i] = Filled;
      area.push_back(i);
    });

  // back to the lines, always getting closer to them: in a gap, the closest
  // points are between the two ends, and the paint stops there
  size_t from = 0;
  for (size_t k = 0; k < area.size(); k++)
    neighbours(area[k], [&](int i) {
      if (state[i] != None || dist[i] > radius2 || dist[i] >= dist[area[k]] ||
          !isFree(i))
        return;
      state[i] = Filled;
      area.push_back(i);
    });

  // 3. the corners
  const size_t body = area.size();
  for (size_t k = 0; k < body; k++)
    neighbours(area[k], [&](int first) {
      if (state[first] != None || !isFree(first)) return;
      std::vector<int> pocket(1, first);
      state[first] = Rejected;
      bool corner  = true;
      for (size_t n = 0; n < pocket.size(); n++) {
        const int p = pocket[n], x = p % lx, y = p / lx;
        if (dist[p] > radius2 || x == 0 || y == 0 || x == lx - 1 ||
            y == ly - 1)
          corner = false;
        neighbours(p, [&](int i) {
          if (state[i] != None || !isFree(i)) return;
          state[i] = Rejected;
          pocket.push_back(i);
        });
      }
      if (!corner) return;
      for (int i : pocket) {
        state[i] = Filled;
        area.push_back(i);
      }
    });

  // 4. under the line, uphill and over its top
  from = 0;
  for (int step = 0; step < 6; step++) {
    const size_t to = area.size();
    for (size_t k = from; k < to; k++)
      neighbours(area[k], [&](int i) {
        if (state[i] == Filled || lines.m_data[i] < 8 ||
            lines.m_data[i] < lines.m_data[area[k]])
          return;
        const int paint = pixels[i / lx * wrap + i % lx].getPaint();
        if (paint != 0 && paint != oldPaint) return;
        state[i] = Filled;
        area.push_back(i);
      });
    from = to;
  }

  TRect bounds(lx, ly, -1, -1);
  for (int i : area) {
    const int x = i % lx, y = i / lx;
    bounds.x0 = std::min(bounds.x0, x);
    bounds.y0 = std::min(bounds.y0, y);
    bounds.x1 = std::max(bounds.x1, x);
    bounds.y1 = std::max(bounds.y1, y);
  }
  if (saver) saver->save(bounds);
  for (int i : area) pixels[i / lx * wrap + i % lx].setPaint(newPaint);
  r->unlock();
  return true;
}
