#include "atritocamera.h"
#include "atritobranding.h"
#include "atritoscene.h"
#include "atritowidgets.h"
#include "animationfolder.h"

// Tnz6 includes
#include "menubarcommandids.h"
#include "tapp.h"
#include "sceneviewer.h"
#include "xsheetviewer.h"

// TnzTools includes
#include "tools/cursors.h"
#include "tools/tool.h"
#include "tools/toolcommandids.h"
#include "tools/toolhandle.h"

// TnzQt includes
#include "toonzqt/gutil.h"
#include "toonzqt/menubarcommand.h"

// TnzLib includes
#include "toonz/preferences.h"
#include "toonz/stage.h"
#include "toonz/tstageobjectid.h"
#include "toonz/tcamera.h"
#include "toonz/tcolumnhandle.h"
#include "toonz/tframehandle.h"
#include "toonz/tobjecthandle.h"
#include "toonz/toonzimageutils.h"
#include "toonz/toonzscene.h"
#include "toonz/tscenehandle.h"
#include "toonz/tstageobject.h"
#include "toonz/tstageobjecttree.h"
#include "toonz/txsheet.h"
#include "toonz/txsheethandle.h"
#include "toonz/txshcell.h"
#include "toonz/txshcolumn.h"
#include "toonz/txshfoldercolumn.h"
#include "toonz/txshlevelcolumn.h"
#include "toonz/txshsimplelevel.h"

// TnzCore includes
#include "historytypes.h"
#include "tdoublekeyframe.h"
#include "tdoubleparam.h"
#include "tgl.h"
#include "ttoonzimage.h"
#include "trasterimage.h"
#include "trop.h"
#include "tundo.h"
#include "tvectorimage.h"

// Qt includes
#include <QDateTime>
#include <QHash>
#include <QKeyEvent>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>

#include <cmath>
#include <map>

//=============================================================================

namespace {

const std::string ShakeName = "Tremida";

TXsheet *currentXsheet() {
  return TApp::instance()->getCurrentXsheet()->getXsheet();
}

TStageObjectId cameraId() {
  return currentXsheet()->getStageObjectTree()->getCurrentCameraId();
}

TStageObject *cameraObject() {
  return currentXsheet()->getStageObject(cameraId());
}

const TStageObject::Channel Channels[] = {
    TStageObject::T_X,      TStageObject::T_Y,      TStageObject::T_Z,
    TStageObject::T_SO,     TStageObject::T_Path,   TStageObject::T_Angle,
    TStageObject::T_ScaleX, TStageObject::T_ScaleY, TStageObject::T_Scale,
    TStageObject::T_ShearX, TStageObject::T_ShearY};

void notifyStage() {
  TApp *app = TApp::instance();
  app->getCurrentScene()->setDirtyFlag(true);
  app->getCurrentObject()->notifyObjectIdChanged(false);
  app->getCurrentXsheet()->notifyXsheetChanged();
}

//-----------------------------------------------------------------------------
// The movement of some objects of the stage, to be put back later

struct Snapshot {
  struct Item {
    std::vector<TDoubleParamP> m_params;
    double m_noScaleZ;
    std::string m_name;
    TStageObjectId m_parent;
    TPointD m_center, m_offset;
  };
  std::map<TStageObjectId, Item> m_items;

  void take(const TStageObjectId &id) {
    TStageObject *object = currentXsheet()->getStageObject(id);
    Item item;
    for (TStageObject::Channel channel : Channels)
      item.m_params.push_back(TDoubleParamP(
          static_cast<TDoubleParam *>(object->getParam(channel)->clone())));
    item.m_noScaleZ = object->getNoScaleZ();
    item.m_name     = object->getName();
    item.m_parent   = object->getParent();
    object->getCenterAndOffset(item.m_center, item.m_offset);
    m_items[id]     = item;
  }
  void restore() const {
    for (const auto &it : m_items) {
      TStageObject *object = currentXsheet()->getStageObject(it.first);
      if (!object) continue;
      int i = 0;
      for (TStageObject::Channel channel : Channels)
        object->getParam(channel)->copy(it.second.m_params[i++].getPointer());
      object->setNoScaleZ(it.second.m_noScaleZ);
      object->setCenterAndOffset(it.second.m_center, it.second.m_offset);
      object->setName(it.second.m_name);
      if (object->getParent() != it.second.m_parent)
        object->setParent(it.second.m_parent);
    }
    currentXsheet()->updateFrameCount();
  }
};

class StageUndo final : public TUndo {
  Snapshot m_before, m_after;
  QString m_name;

public:
  StageUndo(const Snapshot &before, const Snapshot &after, const QString &name)
      : m_before(before), m_after(after), m_name(name) {}
  void undo() const override {
    m_before.restore();
    notifyStage();
  }
  void redo() const override {
    m_after.restore();
    notifyStage();
  }
  int getSize() const override {
    return sizeof(*this) + (int)m_before.m_items.size() * 20000;
  }
  QString getHistoryString() override { return m_name; }
  int getHistoryType() override { return HistoryType::Xsheet; }
};

Snapshot theBefore;
int theDepth = 0;

void commit(const Snapshot &before, const QString &name) {
  Snapshot after;
  for (const auto &item : before.m_items) after.take(item.first);
  TUndoManager::manager()->add(new StageUndo(before, after, name));
}

// The pegbar that shakes the camera, or None
TStageObjectId shakeId() {
  const TStageObjectId parent = cameraObject()->getParent();
  if (!parent.isPegbar()) return TStageObjectId::NoneId;
  return currentXsheet()->getStageObject(parent)->getName().compare(
             0, ShakeName.size(), ShakeName) == 0
             ? parent
             : TStageObjectId::NoneId;
}

// the camera, or a layer that moves
TStageObject *objectOf(const TStageObjectId &id) {
  return id == TStageObjectId::NoneId ? cameraObject()
                                      : currentXsheet()->getStageObject(id);
}

class Change {
  QString m_name;

public:
  Change(const QString &name,
         const TStageObjectId &id = TStageObjectId::NoneId)
      : m_name(name) {
    AtritoCamera::beginChange(id);
  }
  ~Change() { AtritoCamera::endChange(m_name); }
};

// The two ends of the movement that goes through the frame
bool spanAt(int frame, int &k0, int &k1,
            const TStageObjectId &id = TStageObjectId::NoneId) {
  const std::set<int> keys = AtritoCamera::keys(id);
  if (keys.size() < 2) return false;
  auto it = keys.upper_bound(frame);
  if (it == keys.begin()) it++;
  if (it == keys.end()) it--;
  k1 = *it;
  k0 = *--it;
  return true;
}

void setSpanEase(int k0, int k1, AtritoCamera::Ease ease,
                 const TStageObjectId &id = TStageObjectId::NoneId) {
  static const double outs[] = {0, 50, 80, 0}, ins[] = {0, 50, 0, 80};
  for (TStageObject::Channel channel : Channels) {
    TDoubleParam *param = objectOf(id)->getParam(channel);
    const int a = param->getClosestKeyframe(k0),
              b = param->getClosestKeyframe(k1);
    if (a < 0 || b < 0 || a == b) continue;
    TDoubleKeyframe from = param->getKeyframe(a), to = param->getKeyframe(b);
    if ((int)from.m_frame != k0 || (int)to.m_frame != k1) continue;
    from.m_linkedHandles = to.m_linkedHandles = false;
    from.m_type = ease == AtritoCamera::Linear
                      ? TDoubleKeyframe::Linear
                      : TDoubleKeyframe::EaseInOutPercentage;
    from.m_speedOut = TPointD(outs[ease], 0);
    to.m_speedIn    = TPointD(-ins[ease], 0);
    param->setKeyframe(a, from);
    param->setKeyframe(b, to);
  }
}

AtritoCamera::Ease theLastEase = AtritoCamera::Smooth;

}  // namespace

//=============================================================================
// AtritoCamera
//-----------------------------------------------------------------------------

namespace AtritoCamera {

void beginChange(const TStageObjectId &id) {
  if (theDepth++ > 0) return;
  theBefore = Snapshot();
  if (id != TStageObjectId::NoneId) {
    theBefore.take(id);
    return;
  }
  theBefore.take(cameraId());
  if (shakeId() != TStageObjectId::NoneId) theBefore.take(shakeId());
}

void endChange(const QString &name) {
  if (--theDepth > 0) return;
  commit(theBefore, name);
  theBefore = Snapshot();
  notifyStage();
}

void cancelChange() {
  if (--theDepth > 0) return;
  theBefore.restore();
  theBefore = Snapshot();
}

//-----------------------------------------------------------------------------

Position position(double frame) {
  TStageObject *object = cameraObject();
  Position position;
  position.m_x       = object->getParam(TStageObject::T_X, frame);
  position.m_y       = object->getParam(TStageObject::T_Y, frame);
  position.m_angle   = object->getParam(TStageObject::T_Angle, frame);
  const double scale = object->getParam(TStageObject::T_Scale, frame);
  position.m_zoom    = std::abs(scale) > 1e-6 ? 1 / scale : 1;
  return position;
}

void setPosition(int frame, const Position &position) {
  Change change(QObject::tr("Mover a câmera"));
  // the first movement starts where the camera was, in the first frame
  if (frame > 0 && keys().empty()) addKey(0);
  addKey(frame);
  TStageObject *object = cameraObject();
  object->getParam(TStageObject::T_X)->setValue(frame, position.m_x);
  object->getParam(TStageObject::T_Y)->setValue(frame, position.m_y);
  object->getParam(TStageObject::T_Angle)->setValue(frame, position.m_angle);
  object->getParam(TStageObject::T_Scale)
      ->setValue(frame, 1 / qBound(0.02, position.m_zoom, 50.0));
}

TAffine placement(double frame) {
  const double z = cameraObject()->getZ(frame);
  return cameraObject()->getPlacement(frame) * TScale((1000 + z) / 1000);
}

TRectD frameRect() {
  return TApp::instance()
      ->getCurrentScene()
      ->getScene()
      ->getCurrentCamera()
      ->getStageRect();
}

//-----------------------------------------------------------------------------

std::set<int> keys(const TStageObjectId &id) {
  std::set<int> frames;
  TStageObject *object = objectOf(id);
  if (!object) return frames;
  TStageObject::KeyframeMap map;
  object->getKeyframes(map);
  for (const auto &item : map) frames.insert(item.first);
  return frames;
}

void addKey(int frame, const TStageObjectId &id) {
  const std::set<int> before = keys(id);
  if (before.count(frame) && objectOf(id)->isFullKeyframe(frame)) return;
  Change change(id == TStageObjectId::NoneId
                    ? QObject::tr("Marcar posição da câmera")
                    : QObject::tr("Marcar posição"),
                id);
  // a position in the middle of a movement keeps its kind on both sides
  const bool inside = !before.empty() && frame > *before.begin() &&
                      frame < *before.rbegin();
  const Ease kind = inside ? ease(frame, id) : theLastEase;
  objectOf(id)->setKeyframeWithoutUndo(frame);
  const std::set<int> after = keys(id);
  auto it                   = after.find(frame);
  if (it == after.end()) return;
  if (it != after.begin()) setSpanEase(*std::prev(it), frame, kind, id);
  if (std::next(it) != after.end())
    setSpanEase(frame, *std::next(it), kind, id);
}

void removeKey(int frame, const TStageObjectId &id) {
  if (!keys(id).count(frame)) return;
  Change change(id == TStageObjectId::NoneId
                    ? QObject::tr("Tirar posição da câmera")
                    : QObject::tr("Tirar posição"),
                id);
  objectOf(id)->removeKeyframeWithoutUndo(frame);
}

void removeAllKeys(const TStageObjectId &id) {
  const std::set<int> frames = keys(id);
  if (frames.empty()) return;
  Change change(id == TStageObjectId::NoneId
                    ? QObject::tr("Tirar o movimento da câmera")
                    : QObject::tr("Tirar o movimento"),
                id);
  TStageObject *object = objectOf(id);
  // it stays where it was in the first position
  const int first = *frames.begin();
  std::vector<double> values;
  for (TStageObject::Channel channel : Channels)
    values.push_back(object->getParam(channel, first));
  for (int frame : frames) object->removeKeyframeWithoutUndo(frame);
  int i = 0;
  for (TStageObject::Channel channel : Channels)
    object->getParam(channel)->setDefaultValue(values[i++]);
}

bool moveKey(int from, int to, const TStageObjectId &id) {
  const std::set<int> frames = keys(id);
  if (from == to || to < 0 || frames.count(to) || !frames.count(from))
    return false;
  Change change(id == TStageObjectId::NoneId
                    ? QObject::tr("Mudar posição da câmera de quadro")
                    : QObject::tr("Mudar posição de quadro"),
                id);
  std::set<int> moved;
  moved.insert(from);
  return objectOf(id)->moveKeyframes(moved, to - from);
}

void holdUntil(int frame, const TStageObjectId &id) {
  const std::set<int> frames = keys(id);
  auto it                    = frames.lower_bound(frame);
  if (it == frames.begin()) return;  // nothing before: it is already still
  const int before = *--it;
  if (id == TStageObjectId::NoneId) {
    const Position still = position(before);
    Change change(QObject::tr("Segurar a câmera parada"));
    setPosition(frame, still);
    return;
  }
  Change change(QObject::tr("Segurar parado"), id);
  TStageObject *object = objectOf(id);
  std::vector<double> values;
  for (TStageObject::Channel channel : Channels)
    values.push_back(object->getParam(channel, before));
  addKey(frame, id);
  int i = 0;
  for (TStageObject::Channel channel : Channels)
    object->getParam(channel)->setValue(frame, values[i++]);
}

bool isStill(int k0, int k1, const TStageObjectId &id) {
  TStageObject *object = objectOf(id);
  for (TStageObject::Channel channel : Channels)
    if (std::abs(object->getParam(channel, k0) -
                 object->getParam(channel, k1)) > 1e-4)
      return false;
  return true;
}

TStageObjectId laneId() {
  TTool *tool = TApp::instance()->getCurrentTool()->getTool();
  if (!tool || tool->getName() != "T_Move") return TStageObjectId::NoneId;
  const TStageObjectId id = TApp::instance()->getCurrentObject()->getObjectId();
  TXsheet *xsh            = currentXsheet();
  if (!id.isColumn() || !xsh->getColumn(id.getIndex())) return id.NoneId;
  TXshColumn *column = xsh->getColumn(id.getIndex());
  if (!column->getLevelColumn() && !column->isAnimationFolder())
    return TStageObjectId::NoneId;
  return id;
}

int theSelectedKey = -1;

void deleteSelected() {
  const TStageObjectId id = laneId();
  if (keys(id).count(theSelectedKey))
    removeKey(theSelectedKey, id);
  else
    removeAllKeys(id);
  theSelectedKey = -1;
}

//-----------------------------------------------------------------------------

// The part of the picture that has something. It is asked for many times while
// the mouse moves
static TRect drawnRect(const TRasterP &raster) {
  struct Known {
    TRect m_rect;
    qint64 m_time;
  };
  static QHash<const void *, Known> known;
  const qint64 now = QDateTime::currentMSecsSinceEpoch();
  if (!raster) return TRect();
  const void *key = raster->getRawData();
  auto it         = known.find(key);
  if (it != known.end() && now - it->m_time < 700) return it->m_rect;
  TRect rect;
  TRop::computeBBox(raster, rect);
  if (known.size() > 50) known.clear();
  known[key] = {rect, now};
  return rect;
}

TRectD drawnArea(int col, int frame, const TAffine &aff) {
  TXsheet *xsh = currentXsheet();
  TRectD box;
  if (col < 0 || !xsh->getColumn(col)) return box;
  std::vector<int> layers(1, col);
  if (xsh->getColumn(col)->getFolderColumn())
    layers = AnimationFolder::getLayers(xsh, col);
  for (int layer : layers) {
    const TXshCell cell = xsh->getCell(frame, layer);
    if (cell.isEmpty() || !cell.getSimpleLevel()) continue;
    TImageP image = cell.getImage(false);
    TRectD area;
    if (TVectorImageP vi = image)
      area = vi->getBBox();
    else if (TToonzImageP ti = image)
      area = ToonzImageUtils::convertRasterToWorld(drawnRect(ti->getRaster()),
                                                   ti);
    else if (TRasterImageP ri = image) {
      const TPointD middle = ri->getRaster()->getCenterD();
      const TRect rect     = drawnRect(ri->getRaster());
      if (!rect.isEmpty()) area = convert(rect) - middle;
    }
    if (area.getLx() <= 1 || area.getLy() <= 1) continue;
    const TPointD dpi = cell.getSimpleLevel()->getDpi();
    TScale scale;
    if (dpi.x > 0 && dpi.y > 0)
      scale = TScale(Stage::inch / dpi.x, Stage::inch / dpi.y);
    if (image->getType() == TImage::VECTOR) scale = TScale();
    box += aff * xsh->getPlacement(TStageObjectId::ColumnId(layer), frame) *
           scale * area;
  }
  return box;
}

void prepareCenter(const TStageObjectId &id, int frame) {
  TStageObject *object = currentXsheet()->getStageObject(id);
  TPointD center, offset;
  object->getCenterAndOffset(center, offset);
  TStageObject::KeyframeMap keys;
  object->getKeyframes(keys);
  const TAffine aff = object->getPlacement(frame);
  if (!keys.empty() || center != TPointD() || offset != TPointD() ||
      std::abs(aff.det()) < 1e-9)
    return;
  const TRectD box = drawnArea(id.getIndex(), frame, aff.inv());
  if (box.getLx() > 1 && box.getLy() > 1)
    object->setCenter(frame,
                      (0.5 / Stage::inch) * (box.getP00() + box.getP11()));
}

void setMove(const TStageObjectId &id, int frame, int channel, double value) {
  TStageObject *object = currentXsheet()->getStageObject(id);
  beginChange(id);
  prepareCenter(id, frame);
  object->setKeyframeWithoutUndo(frame);
  object->getParam((TStageObject::Channel)channel)->setValue(frame, value);
  endChange(QObject::tr("Mover"));
}

void frameLayer(int frame) {
  const TRectD box = drawnArea(
      TApp::instance()->getCurrentColumn()->getColumnIndex(), frame, TAffine());
  if (box.getLx() <= 1 || box.getLy() <= 1) return;
  Position target    = position(frame);
  const TPointD c    = 0.5 * (box.getP00() + box.getP11());
  const TRectD video = frameRect();
  target.m_x         = c.x / Stage::inch;
  target.m_y         = c.y / Stage::inch;
  target.m_angle     = 0;
  target.m_zoom      = 0.8 * std::min(video.getLx() / box.getLx(),
                                      video.getLy() / box.getLy());
  setPosition(frame, target);
}

//-----------------------------------------------------------------------------

Ease ease(int frame, const TStageObjectId &id) {
  int k0, k1;
  if (!spanAt(frame, k0, k1, id)) return theLastEase;
  TDoubleParam *param = objectOf(id)->getParam(TStageObject::T_X);
  const int a         = param->getClosestKeyframe(k0),
            b         = param->getClosestKeyframe(k1);
  if (a < 0 || b < 0) return Linear;
  const TDoubleKeyframe from = param->getKeyframe(a), to = param->getKeyframe(b);
  if (from.m_type == TDoubleKeyframe::Linear) return Linear;
  const double out = std::abs(from.m_speedOut.x), in = std::abs(to.m_speedIn.x);
  return out > 1 && in > 1 ? Smooth : out > 1 ? SlowStart : in > 1 ? SlowEnd
                                                                   : Linear;
}

void setEase(int frame, Ease ease, const TStageObjectId &id) {
  theLastEase = ease;
  int k0, k1;
  if (!spanAt(frame, k0, k1, id)) return;
  Change change(QObject::tr("Movimento"), id);
  setSpanEase(k0, k1, ease, id);
}

//-----------------------------------------------------------------------------
// The shake is written frame by frame in a pegbar over the camera, named after
// its strength. Its parameters: strength, first frame, how many (0: all).

namespace {

bool shakeValues(double &amount, int &from, int &count) {
  amount = from = count   = 0;
  const TStageObjectId id = shakeId();
  if (id == TStageObjectId::NoneId) return false;
  const QStringList words =
      QString::fromStdString(currentXsheet()->getStageObject(id)->getName())
          .split(' ', Qt::SkipEmptyParts);
  if (words.size() > 1) amount = words[1].toDouble();
  if (words.size() > 2) from = words[2].toInt() - 1;
  if (words.size() > 3) count = words[3].toInt();
  return true;
}

// Between -1 and 1, always the same for the same frame
double noise(int frame, int channel) {
  unsigned int n = (unsigned int)(frame * 374761393 + channel * 668265263);
  n              = (n ^ (n >> 13)) * 1274126177u;
  return ((n ^ (n >> 16)) % 20001) / 10000.0 - 1;
}

}  // namespace

double shake() {
  double amount;
  int from, count;
  shakeValues(amount, from, count);
  return amount;
}

bool isShakeImpact() {
  double amount;
  int from, count;
  return shakeValues(amount, from, count) && count > 0;
}

void setShake(double amount, int from, int count) {
  TXsheet *xsh      = currentXsheet();
  TStageObjectId id = shakeId();
  if (id == TStageObjectId::NoneId && amount <= 0) return;
  Change change(QObject::tr("Tremida da câmera"));
  if (id == TStageObjectId::NoneId) {
    int index = 0;
    while (xsh->getStageObjectTree()->getStageObject(
        TStageObjectId::PegbarId(index), false))
      index++;
    id = TStageObjectId::PegbarId(index);
    TStageObject *peg = xsh->getStageObject(id);
    peg->setParent(cameraObject()->getParent());
    if (theDepth > 0) theBefore.take(id);
    cameraObject()->setParent(id);
  }
  TStageObject *peg = xsh->getStageObject(id);
  for (TStageObject::Channel channel : Channels) {
    TDoubleParam *param = peg->getParam(channel);
    param->clearKeyframes();
    param->setDefaultValue(channel == TStageObject::T_ScaleX ||
                                   channel == TStageObject::T_ScaleY ||
                                   channel == TStageObject::T_Scale
                               ? 1
                               : 0);
  }
  amount = qBound(0.0, amount, 100.0);
  peg->setName(ShakeName + " " +
               QString("%1 %2 %3").arg(amount).arg(from + 1).arg(count)
                   .toStdString());
  if (amount <= 0) return;
  // at most 6 % of the width of the video
  const double size = frameRect().getLx() / Stage::inch * 0.06 * amount / 100;
  const int first = count > 0 ? from : 0;
  const int last = count > 0 ? from + count
                             : std::max(1, xsh->getFrameCount()) - 1;
  auto write = [&](TStageObject::Channel channel, int frame, double value) {
    TDoubleKeyframe key;
    key.m_frame = frame;
    key.m_value = value;
    key.m_type  = TDoubleKeyframe::Linear;
    peg->getParam(channel)->setKeyframe(key);
  };
  for (int frame = first; frame <= last; frame++) {
    double strength = 1;
    if (count > 0) strength = std::pow(1 - (frame - first) / double(count), 1.5);
    write(TStageObject::T_X, frame, size * strength * noise(frame, 0));
    write(TStageObject::T_Y, frame, size * strength * noise(frame, 1) * 0.8);
    write(TStageObject::T_Angle, frame,
          2.0 * amount / 100 * strength * noise(frame, 2));
  }
  if (count > 0 && first > 0)
    for (TStageObject::Channel channel :
         {TStageObject::T_X, TStageObject::T_Y, TStageObject::T_Angle})
      write(channel, first - 1, 0);
}

//-----------------------------------------------------------------------------

namespace {
const double Depths[] = {-1500, -500, 0, 250, 450};
}

int depth(int col) {
  TXsheet *xsh = currentXsheet();
  if (!xsh->getColumn(col)) return 0;
  const double z = xsh->getStageObject(TStageObjectId::ColumnId(col))
                       ->getParam(TStageObject::T_Z, 0);
  int best = 0;
  for (int i = 0; i < 5; i++)
    if (std::abs(Depths[i] - z) < std::abs(Depths[best] - z)) best = i;
  return best - 2;
}

void setDepth(int col, int depth) {
  TXsheet *xsh = currentXsheet();
  if (!xsh->getColumn(col)) return;
  const double z = Depths[qBound(0, depth + 2, 4)];
  // the folder and what is in it go together, linked or not
  std::vector<int> cols(1, col);
  if (xsh->getColumn(col)->getFolderColumn())
    for (int c : AnimationFolder::getLayers(xsh, col))
      if (xsh->getStageObject(TStageObjectId::ColumnId(c))->getParent() !=
          TStageObjectId::ColumnId(col))
        cols.push_back(c);
  Snapshot before;
  for (int c : cols) {
    const TStageObjectId id = TStageObjectId::ColumnId(c);
    before.take(id);
    TStageObject *object = xsh->getStageObject(id);
    TDoubleParam *param  = object->getParam(TStageObject::T_Z);
    if (param->getKeyframeCount() > 0)
      for (int k = 0; k < param->getKeyframeCount(); k++) {
        TDoubleKeyframe key = param->getKeyframe(k);
        key.m_value         = z;
        param->setKeyframe(k, key);
      }
    else
      param->setDefaultValue(z);
    object->setNoScaleZ(z);  // farther, but of the same size
  }
  commit(before, QObject::tr("Profundidade"));
  notifyStage();
}

}  // namespace AtritoCamera

//=============================================================================
// CameraTool
//-----------------------------------------------------------------------------

namespace {

using AtritoCamera::Position;

const TPixel32 Dark(0x1a, 0x1a, 0x1a), Lit(0xed, 0xff, 0x00);

// What the tools that move things draw
class HandlesTool : public TTool {
public:
  HandlesTool(const std::string &name) : TTool(name) {}

  static bool isDelete(QEvent *e) {
    if (e->type() != QEvent::ShortcutOverride && e->type() != QEvent::KeyPress)
      return false;
    QKeyEvent *key = static_cast<QKeyEvent *>(e);
    return key->modifiers() == Qt::NoModifier &&
           (key->key() == Qt::Key_Delete || key->key() == Qt::Key_Backspace);
  }
  bool isEventAcceptable(QEvent *e) override {
    return isDelete(e) &&
           !AtritoCamera::keys(AtritoCamera::laneId()).empty();
  }
  bool keyDown(QKeyEvent *e) override {
    if (!isDelete(e) || AtritoCamera::keys(AtritoCamera::laneId()).empty())
      return false;
    AtritoCamera::deleteSelected();
    return true;
  }

protected:
  // Lines as wide as asked in pixels, whatever the graphics card allows
  void line(const TPointD &a, const TPointD &b, double width,
            const TPixel32 &color) const {
    const double length = tdistance(a, b);
    if (length <= 0) return;
    const double half = width * 0.5 * getPixelSize();
    const TPointD u = (b - a) * (half / length), n(-u.y, u.x);
    tglColor(color);
    glBegin(GL_QUADS);
    tglVertex(a - u + n);
    tglVertex(b + u + n);
    tglVertex(b + u - n);
    tglVertex(a - u - n);
    glEnd();
  }
  void dashes(const TPointD &a, const TPointD &b, double width) const {
    const double length = tdistance(a, b), step = 14 * getPixelSize();
    if (length <= 0 || length / step > 2000) return;
    const TPointD u = (b - a) * (1 / length);
    for (double d = 0; d < length; d += step)
      line(a + u * d, a + u * std::min(length, d + step * 0.55), width, Dark);
  }
  void disk(const TPointD &p, double radius, const TPixel32 &color,
            double border) const {
    tglColor(Dark);
    tglDrawDisk(p, (radius + border) * getPixelSize());
    tglColor(color);
    tglDrawDisk(p, radius * getPixelSize());
  }
  void box(const TPointD &p, double half) const {
    const double pixel = getPixelSize();
    for (int pass = 0; pass < 2; pass++) {
      const double d = (pass ? half : half + 3) * pixel;
      tglColor(pass ? TPixel32::White : Dark);
      tglFillRect(p.x - d, p.y - d, p.x + d, p.y + d);
    }
  }
};

//-----------------------------------------------------------------------------

class CameraTool final : public HandlesTool {
  enum Part { Nothing, Frame, Corner, Handle, Key };
  Part m_part;
  int m_key;
  bool m_dragging, m_cameraView;
  Position m_old, m_new;
  TAffine m_parent;  // of the camera, when the button was pressed
  TPointD m_first;

public:
  CameraTool()
      : HandlesTool("T_Camera")
      , m_part(Nothing)
      , m_key(-1)
      , m_dragging(false)
      , m_cameraView(false) {
    bind(TTool::AllTargets);
  }

  ToolType getToolType() const override { return TTool::GenericTool; }
  void updateMatrix() override { setMatrix(TAffine()); }
  void onActivate() override { refresh(); }
  void onDeactivate() override { refresh(); }

  int getCursorId() const override {
    return m_part == Corner   ? ToolCursor::ScaleCursor
           : m_part == Handle ? ToolCursor::RotCursor
           : m_part == Key    ? ToolCursor::StrokeSelectCursor
                              : ToolCursor::MoveCursor;
  }

  //---------------------------------------------------------------------------

  void mouseMove(const TPointD &pos, const TMouseEvent &) override {
    int key         = -1;
    const Part part = partAt(pos, key);
    if (part == m_part && key == m_key) return;
    m_part = part;
    m_key  = key;
    invalidate();
  }

  void leftButtonDown(const TPointD &pos, const TMouseEvent &) override {
    m_part = partAt(pos, m_key);
    if (m_part == Key) {
      TTool::getApplication()->getCurrentFrame()->setFrame(m_key);
      return;
    }
    m_cameraView = isCameraView();
    m_old = m_new = AtritoCamera::position(getFrame());
    TXsheet *xsh  = currentXsheet();
    m_parent      = xsh->getParentPlacement(cameraId(), getFrame());
    m_first       = m_cameraView ? placement().inv() * pos : pos;
    m_start       = placement();
    m_dragging    = true;
    AtritoCamera::beginChange();
  }

  void leftButtonDrag(const TPointD &pos, const TMouseEvent &e) override {
    if (!m_dragging) return;
    m_new                = m_old;
    const TPointD center = m_start * TPointD();
    if (m_cameraView) {
      // the hand takes the scene, and the camera goes the other way
      const TPointD now = placement().inv() * pos;
      TAffine turn      = m_start;
      turn.a13 = turn.a23 = 0;
      move(turn * (m_first - now), e.isShiftPressed());
    } else if (m_part == Corner) {
      const double before = tdistance(m_first, center);
      if (before > 0)
        m_new.m_zoom =
            m_old.m_zoom * before / std::max(1e-3, tdistance(pos, center));
      if (e.isShiftPressed())  // 10 % at a time
        m_new.m_zoom = std::max(0.1, tround(m_new.m_zoom * 10) / 10.0);
    } else if (m_part == Handle) {
      const TPointD a = m_first - center, b = pos - center;
      double angle = (std::atan2(b.y, b.x) - std::atan2(a.y, a.x)) * M_180_PI;
      m_new.m_angle = m_old.m_angle + angle;
      if (e.isShiftPressed())
        m_new.m_angle = 15 * tround(m_new.m_angle / 15);
    } else
      move(pos - m_first, e.isShiftPressed());
    AtritoCamera::setPosition(getFrame(), m_new);
    TTool::getApplication()->getCurrentObject()->notifyObjectIdChanged(true);
    invalidate();
  }

  void leftButtonUp(const TPointD &, const TMouseEvent &) override {
    if (!m_dragging) return;
    m_dragging = false;
    AtritoCamera::endChange(QObject::tr("Mover a câmera"));
    invalidate();
  }

  //---------------------------------------------------------------------------

  void draw() override {
    TTool::Viewer *viewer = getViewer();
    if (!viewer || viewer->is3DView() || isCameraView()) return;
    const double pixel  = getPixelSize();
    const TRectD rect   = AtritoCamera::frameRect();
    const TAffine aff   = placement();
    const TPointD q[4]  = {aff * rect.getP00(), aff * rect.getP10(),
                           aff * rect.getP11(), aff * rect.getP01()};

    // what stays out of the video
    const double far_ = 1e5;
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4ub(0x1a, 0x1a, 0x1a, 70);
    const TPointD c = aff * TPointD();
    for (int i = 0; i < 4; i++) {
      const TPointD a = q[i], b = q[(i + 1) % 4];
      const TPointD outA = c + (a - c) * (far_ / std::max(1.0, norm(a - c)));
      const TPointD outB = c + (b - c) * (far_ / std::max(1.0, norm(b - c)));
      glBegin(GL_QUADS);
      tglVertex(a);
      tglVertex(b);
      tglVertex(outB);
      tglVertex(outA);
      glEnd();
    }
    glDisable(GL_BLEND);

    // where it goes by
    const std::set<int> keys = AtritoCamera::keys();
    if (showPath() && keys.size() > 1) {
      // only the ones before and after: more than that is a mess
      auto next = keys.upper_bound(getFrame()), same = keys.lower_bound(getFrame());
      std::vector<int> around;
      if (same != keys.begin()) around.push_back(*std::prev(same));
      if (next != keys.end()) around.push_back(*next);
      for (int key : around) {
        const TAffine other = AtritoCamera::placement(key);
        const TPointD o[4]  = {other * rect.getP00(), other * rect.getP10(),
                               other * rect.getP11(), other * rect.getP01()};
        for (int i = 0; i < 4; i++) {
          line(o[i], o[(i + 1) % 4], 3, TPixel32::White);
          dashes(o[i], o[(i + 1) % 4], 1.5);
        }
      }
      const int first = *keys.begin(), last = *keys.rbegin();
      for (int pass = 0; pass < 2; pass++)
        for (int f = first * 2; f < last * 2; f++)
          line(center(f / 2.0), center((f + 1) / 2.0), pass ? 2 : 5,
               pass ? TPixel32::White : Dark);
      // a point for each frame: close together, it is slow
      if (last - first < 600)
        for (int f = first + 1; f < last; f++)
          if (!keys.count(f)) disk(center(f), 3.2, TPixel32::White, 1.2);
      for (int key : keys)
        disk(center(key), key == m_key && m_part == Key ? 9 : 7,
             key == getFrame() ? Lit : TPixel32::White, 2.5);
    }

    for (int i = 0; i < 4; i++) line(q[i], q[(i + 1) % 4], 8, Dark);
    for (int i = 0; i < 4; i++) line(q[i], q[(i + 1) % 4], 4, Lit);
    const TPointD top = 0.5 * (q[2] + q[3]), knob = handlePoint();
    line(top, knob, 3, Dark);
    disk(knob, m_part == Handle ? 10 : 8, Lit, 3);
    for (int i = 0; i < 4; i++) box(q[i], m_part == Corner ? 7 : 6);
    for (int pass = 0; pass < 2; pass++) {
      const double d = (pass ? 9 : 11) * pixel;
      line(c - TPointD(d, 0), c + TPointD(d, 0), pass ? 2 : 5,
           pass ? Lit : Dark);
      line(c - TPointD(0, d), c + TPointD(0, d), pass ? 2 : 5,
           pass ? Lit : Dark);
    }
  }

private:
  TAffine m_start;

  static bool showPath() {
    QAction *action = CommandManager::instance()->getAction(MI_CameraPath);
    return !action || action->isChecked();
  }

  static bool isCameraView() {
    SceneViewer *viewer = TApp::instance()->getActiveViewer();
    return viewer && viewer->isCameraView();
  }

  TAffine placement() const { return AtritoCamera::placement(getFrame()); }
  static TPointD center(double frame) {
    return AtritoCamera::placement(frame) * TPointD();
  }
  int getFrame() const {
    return TTool::getApplication()->getCurrentFrame()->getFrame();
  }

  // delta: on the stage
  void move(TPointD delta, bool straight) {
    if (straight) {
      if (std::abs(delta.x) > std::abs(delta.y))
        delta.y = 0;
      else
        delta.x = 0;
    }
    TAffine parent = m_parent.inv();
    parent.a13 = parent.a23 = 0;
    delta                   = parent * delta;
    m_new.m_x               = m_old.m_x + delta.x / Stage::inch;
    m_new.m_y               = m_old.m_y + delta.y / Stage::inch;
  }

  TPointD handlePoint() const {
    const TRectD rect = AtritoCamera::frameRect();
    const TAffine aff = placement();
    const TPointD top = aff * (0.5 * (rect.getP01() + rect.getP11()));
    const TPointD c   = aff * TPointD();
    return top + (top - c) * (34 * getPixelSize() / std::max(1e-3, norm(top - c)));
  }

  Part partAt(const TPointD &pos, int &key) const {
    key = -1;
    if (isCameraView()) return Frame;
    const double near_ = 12 * getPixelSize();
    if (tdistance(pos, handlePoint()) < near_) return Handle;
    const TRectD rect = AtritoCamera::frameRect();
    const TAffine aff = placement();
    for (const TPointD &p :
         {rect.getP00(), rect.getP10(), rect.getP11(), rect.getP01()})
      if (tdistance(pos, aff * p) < near_) return Corner;
    if (showPath() && AtritoCamera::keys().size() > 1)
      for (int k : AtritoCamera::keys())
        if (k != getFrame() && tdistance(pos, center(k)) < near_) {
          key = k;
          return Key;
        }
    return Frame;
  }

  void refresh() {
    TApp::instance()->getCurrentXsheet()->notifyXsheetChanged();
    if (getViewer()) getViewer()->invalidateAll();
  }
} cameraTool;

//=============================================================================
// MoveTool
//-----------------------------------------------------------------------------
// Moves, resizes and turns a layer, or a whole animation folder: what is the
// current object, see AnimationFolder::chooseMoved()

class MoveTool final : public HandlesTool {
  enum Part { Nothing, Inside, Corner, Handle };
  Part m_part;
  int m_corner;
  bool m_dragging;
  TPointD m_first;
  TAffine m_start, m_parent;  // of the object and of its parent, when pressed
  TRectD m_box;
  double m_x, m_y, m_angle, m_scale;

public:
  MoveTool()
      : HandlesTool("T_Move"), m_part(Nothing), m_corner(0), m_dragging(false) {
    bind(TTool::AllTargets);
  }

  ToolType getToolType() const override { return TTool::GenericTool; }

  // The depth changes where the layers are seen: the tool works where they are
  void updateMatrix() override {
    TStageObject *object = target();
    if (!object) {
      setMatrix(TAffine());
      return;
    }
    const int frame      = getFrame();
    TStageObject *camera = cameraObject();
    const TAffine own    = object->getPlacement(frame);
    TAffine seen;
    if (std::abs(own.det()) < 1e-9 ||
        !TStageObject::perspective(seen, camera->getPlacement(frame),
                                   camera->getZ(frame), own,
                                   object->getZ(frame),
                                   object->getGlobalNoScaleZ()))
      seen = own;
    setMatrix(std::abs(own.det()) < 1e-9 ? TAffine() : seen * own.inv());
  }

  int getCursorId() const override {
    return !target() || isLocked() ? ToolCursor::DisableCursor
           : m_part == Corner     ? ToolCursor::ScaleCursor
           : m_part == Handle     ? ToolCursor::RotCursor
                                  : ToolCursor::MoveCursor;
  }

  void mouseMove(const TPointD &pos, const TMouseEvent &) override {
    int corner      = 0;
    const Part part = partAt(pos, corner);
    if (part == m_part && corner == m_corner) return;
    m_part   = part;
    m_corner = corner;
    invalidate();
  }

  void leftButtonDown(const TPointD &pos, const TMouseEvent &) override {
    TStageObject *object = target();
    if (!object || isLocked()) return;
    const int frame = getFrame();
    AtritoCamera::beginChange(object->getId());
    AtritoCamera::prepareCenter(object->getId(), frame);
    const TRectD box = area();
    m_part     = partAt(pos, m_corner);
    m_box      = box;
    m_start    = object->getPlacement(frame);
    m_parent   = currentXsheet()->getParentPlacement(object->getId(), frame);
    m_first    = pos;
    m_x        = object->getParam(TStageObject::T_X, frame);
    m_y        = object->getParam(TStageObject::T_Y, frame);
    m_angle    = object->getParam(TStageObject::T_Angle, frame);
    m_scale    = object->getParam(TStageObject::T_Scale, frame);
    m_dragging = true;
    m_moved    = false;
  }

  void leftButtonDrag(const TPointD &pos, const TMouseEvent &e) override {
    TStageObject *object = target();
    if (!m_dragging || !object) return;
    if (!m_moved && tdistance(pos, m_first) < 3 * getPixelSize()) return;
    const int frame = getFrame();
    if (!m_moved) object->setKeyframeWithoutUndo(frame);
    m_moved = true;

    const TPointD middle = 0.5 * (m_box.getP00() + m_box.getP11());
    TPointD fixed        = middle;  // what stays in its place
    double angle = m_angle, scale = m_scale;
    TPointD delta;
    if (m_part == Corner) {
      if (!e.isAltPressed()) fixed = cornerOf(m_box, (m_corner + 2) % 4);
      const TPointD c     = m_start * fixed;
      const TPointD old   = m_start * cornerOf(m_box, m_corner) - c;
      const double factor = ((pos - m_first + old) * old) / (old * old);
      scale = m_scale * (std::abs(factor) < 0.02 ? 0.02 : factor);
      if (scale * m_scale < 0) scale = m_scale * 0.02;
    } else if (m_part == Handle) {
      const TPointD c = m_start * middle;
      const TPointD a = m_first - c, b = pos - c;
      angle += (std::atan2(b.y, b.x) - std::atan2(a.y, a.x)) * M_180_PI *
               (m_start.det() < 0 ? -1 : 1);
      if (e.isShiftPressed()) angle = 15 * tround(angle / 15);
    } else {
      delta = pos - m_first;
      if (e.isShiftPressed()) {
        if (std::abs(delta.x) > std::abs(delta.y))
          delta.y = 0;
        else
          delta.x = 0;
      }
    }
    set(object, TStageObject::T_X, m_x);
    set(object, TStageObject::T_Y, m_y);
    if (m_part == Handle) set(object, TStageObject::T_Angle, angle);
    if (m_part == Corner) set(object, TStageObject::T_Scale, scale);
    TAffine back = m_parent.inv();
    back.a13 = back.a23 = 0;
    const TPointD move =
        back * (m_start * fixed + delta - object->getPlacement(frame) * fixed);
    set(object, TStageObject::T_X, m_x + move.x / Stage::inch);
    set(object, TStageObject::T_Y, m_y + move.y / Stage::inch);
    TTool::getApplication()->getCurrentObject()->notifyObjectIdChanged(true);
    invalidate();
  }

  void leftButtonUp(const TPointD &, const TMouseEvent &) override {
    if (!m_dragging) return;
    m_dragging = false;
    if (m_moved)
      AtritoCamera::endChange(QObject::tr("Mover"));
    else
      AtritoCamera::cancelChange();
    updateMatrix();
    invalidate();
  }

  void draw() override {
    TTool::Viewer *viewer = getViewer();
    TStageObject *object  = target();
    if (!viewer || viewer->is3DView() || !object) return;
    const TRectD box  = area();
    const TAffine aff = object->getPlacement(getFrame());
    TPointD q[4];
    for (int i = 0; i < 4; i++) q[i] = aff * cornerOf(box, i);
    for (int i = 0; i < 4; i++) line(q[i], q[(i + 1) % 4], 5, Dark);
    for (int i = 0; i < 4; i++) line(q[i], q[(i + 1) % 4], 2, Lit);
    if (isLocked()) return;
    const TPointD top = 0.5 * (q[2] + q[3]), knob = handlePoint(box, aff);
    line(top, knob, 3, Dark);
    disk(knob, m_part == Handle ? 9 : 7, Lit, 3);
    for (int i = 0; i < 4; i++)
      this->box(q[i], m_part == Corner && m_corner == i ? 7 : 5.5);
    const TPointD c = 0.5 * (q[0] + q[2]);
    const double px = getPixelSize();
    for (int pass = 0; pass < 2; pass++) {
      const double d = (pass ? 7 : 9) * px;
      line(c - TPointD(d, 0), c + TPointD(d, 0), pass ? 2 : 5,
           pass ? Lit : Dark);
      line(c - TPointD(0, d), c + TPointD(0, d), pass ? 2 : 5,
           pass ? Lit : Dark);
    }
  }

private:
  bool m_moved = false;

  static int getFrame() {
    return TTool::getApplication()->getCurrentFrame()->getFrame();
  }

  static TStageObject *target() {
    const TStageObjectId id =
        TApp::instance()->getCurrentObject()->getObjectId();
    TXsheet *xsh = currentXsheet();
    if (!id.isColumn() || !xsh->getColumn(id.getIndex())) return nullptr;
    TXshColumn *column = xsh->getColumn(id.getIndex());
    if (!column->getLevelColumn() && !column->isAnimationFolder())
      return nullptr;
    return xsh->getStageObject(id);
  }
  static bool isLocked() {
    TStageObject *object = target();
    return object &&
           currentXsheet()->getColumn(object->getId().getIndex())->isLocked();
  }

  // What is drawn, in the coordinates of the object. The size of the video when
  // there is nothing
  static TRectD area() {
    TStageObject *object = target();
    const int frame      = getFrame();
    const TAffine aff    = object->getPlacement(frame);
    TRectD box;
    if (std::abs(aff.det()) > 1e-9)
      box = AtritoCamera::drawnArea(object->getId().getIndex(), frame,
                                    aff.inv());
    if (box.getLx() <= 1 || box.getLy() <= 1) return AtritoCamera::frameRect();
    return box;
  }

  static TPointD cornerOf(const TRectD &r, int i) {
    return i == 0   ? r.getP00()
           : i == 1 ? r.getP10()
           : i == 2 ? r.getP11()
                    : r.getP01();
  }

  static void set(TStageObject *object, TStageObject::Channel channel,
                  double value) {
    object->getParam(channel)->setValue(getFrame(), value);
  }

  TPointD handlePoint(const TRectD &r, const TAffine &aff) const {
    const TPointD top = aff * (0.5 * (r.getP01() + r.getP11()));
    const TPointD c   = aff * (0.5 * (r.getP00() + r.getP11()));
    return top +
           (top - c) * (28 * getPixelSize() / std::max(1e-3, norm(top - c)));
  }

  Part partAt(const TPointD &pos, int &corner) const {
    corner               = 0;
    TStageObject *object = target();
    if (!object) return Nothing;
    const TRectD box   = area();
    const TAffine aff  = object->getPlacement(getFrame());
    const double near_ = 11 * getPixelSize();
    if (tdistance(pos, handlePoint(box, aff)) < near_) return Handle;
    for (int i = 0; i < 4; i++)
      if (tdistance(pos, aff * cornerOf(box, i)) < near_) {
        corner = i;
        return Corner;
      }
    return Inside;
  }
} moveTool;

}  // namespace

//=============================================================================
// CameraLane
//-----------------------------------------------------------------------------

CameraLane::CameraLane(XsheetViewer *viewer)
    : QWidget(viewer)
    , m_viewer(viewer)
    , m_pressed(-1)
    , m_dragged(-1)
    , m_hover(-1) {
  setMouseTracking(true);
  setFocusPolicy(Qt::ClickFocus);
}

bool CameraLane::isNeeded() {
  TTool *tool = TApp::instance()->getCurrentTool()->getTool();
  if (tool && tool->getName() == T_Camera) return true;
  if (!currentXsheet()) return false;
  if (AtritoCamera::laneId() != TStageObjectId::NoneId) return true;
  return !AtritoCamera::keys().empty();
}

int CameraLane::headerWidth() const { return m_viewer->getTimelineHeaderWidth(); }

int CameraLane::xOf(double frame) const {
  return headerWidth() - m_viewer->getTimelineScroll() +
         (int)(frame * m_viewer->rowToFrameAxis(100) / 100.0);
}

int CameraLane::frameAt(int x) const {
  const double width = m_viewer->rowToFrameAxis(100) / 100.0;
  return (int)std::floor((x - headerWidth() + m_viewer->getTimelineScroll()) /
                         std::max(0.5, width));
}

int CameraLane::keyAt(const QPoint &pos) const {
  if (pos.x() < headerWidth()) return -1;
  for (int key : AtritoCamera::keys(AtritoCamera::laneId()))
    if (std::abs(pos.x() - xOf(key + 0.5)) <= 11) return key;
  return -1;
}

//-----------------------------------------------------------------------------

void CameraLane::paintEvent(QPaintEvent *) {
  QPainter p(this);
  const AtritoLook &look = atritoLook();
  const bool light       = Preferences::instance()->getIconTheme();
  const int header = headerWidth(), middle = height() / 2 - 1;
  p.fillRect(rect(), look.well);
  p.fillRect(0, height() - 1, width(), 1, look.line);

  const TStageObjectId id  = AtritoCamera::laneId();
  const bool isCamera      = id == TStageObjectId::NoneId;
  const std::set<int> keys = AtritoCamera::keys(id);
  p.setClipRect(header, 0, width() - header, height());
  if (keys.size() > 1) {
    auto next = keys.begin();
    for (auto it = next++; next != keys.end(); it = next++) {
      const bool still = AtritoCamera::isStill(*it, *next, id);
      const int x0 = xOf(*it + 0.5), x1 = xOf(*next + 0.5);
      if (still)
        p.fillRect(x0, middle - 1, x1 - x0, 3, look.shade);
      else
        p.fillRect(x0, middle - 5, x1 - x0, 11,
                   light ? look.active : QColor(0xd9, 0xd9, 0xd9));
    }
  } else {
    p.setPen(look.note);
    p.setFont(Atrito::textFont(13));
    p.drawText(QRect(header + (keys.empty() ? 12 : 12), 0, width(), height() - 1),
               Qt::AlignVCenter | Qt::AlignLeft,
               keys.empty()
                   ? (isCamera ? tr("Mova a câmera para marcar a primeira "
                                    "posição")
                               : tr("Mova a camada para marcar a primeira "
                                    "posição"))
                   : QString());
  }
  // the current frame
  const int frame = TApp::instance()->getCurrentFrame()->getFrame();
  if (TApp::instance()->getCurrentFrame()->isEditingScene()) {
    const int x = xOf(frame + 0.5);
    p.fillRect(x - 2, 0, 4, height(), Qt::black);
    p.fillRect(x - 1, 0, 2, height(), Atrito::Yellow);
  }
  for (int key : keys) {
    const int shown = key == m_pressed && m_dragged >= 0 ? m_dragged : key;
    const QPoint c(xOf(shown + 0.5), middle);
    const int size = key == m_hover || key == m_pressed ? 13 : 12;
    // the one that Del takes out
    if (key == AtritoCamera::theSelectedKey && m_dragged < 0)
      for (int i = -size - 3; i <= size + 3; i++) {
        const int half = size + 3 - std::abs(i);
        p.fillRect(c.x() - half, c.y() + i, 2 * half + 1, 1, Atrito::Yellow);
      }
    // a diamond, in steps
    for (int i = -size; i <= size; i++) {
      const int half = size - std::abs(i);
      p.fillRect(c.x() - half, c.y() + i, 2 * half + 1, 1, Qt::black);
    }
    for (int i = -size + 2; i <= size - 2; i++) {
      const int half = size - 2 - std::abs(i);
      p.fillRect(c.x() - half, c.y() + i, 2 * half + 1, 1,
                 key == frame ? Atrito::Yellow : QColor(Qt::white));
    }
  }
  p.setClipping(false);

  TTool *tool       = TApp::instance()->getCurrentTool()->getTool();
  const bool active =
      tool && (tool->getName() == T_Camera || tool->getName() == "T_Move");
  const QRect name(0, 0, header - 1, height() - 1);
  p.fillRect(name, active ? QColor(Qt::black) : look.shade);
  if (active)
    p.fillRect(name.adjusted(1, 1, -1, -1), look.active);
  else {
    p.fillRect(name.adjusted(0, 0, -1, -1), look.light);
    p.fillRect(name.adjusted(1, 1, -1, -1), look.body);
  }
  p.fillRect(header - 1, 0, 1, height(), Qt::black);
  const QColor fg = active ? QColor(Qt::white) : look.ink;
  if (active) Atrito::drawLamp(p, QPoint(13, middle));
  QFont font = Atrito::textFont(15);
  font.setBold(true);
  p.setFont(font);
  p.setPen(fg);
  if (isCamera) {
    p.drawPixmap(24, middle - 10, Atrito::pixelIcon("camera", fg, 1));
    p.drawText(QRect(52, 0, header - 56, height() - 1),
               Qt::AlignVCenter | Qt::AlignLeft, tr("Câmera"));
  } else {
    const QString name = tr("Mover: %1").arg(QString::fromStdString(
        currentXsheet()->getStageObject(id)->getName()));
    const QRect area(24, 0, header - 28, height() - 1);
    p.drawText(area, Qt::AlignVCenter | Qt::AlignLeft,
               QFontMetrics(font).elidedText(name, Qt::ElideRight,
                                             area.width()));
  }
}

//-----------------------------------------------------------------------------

void CameraLane::mousePressEvent(QMouseEvent *e) {
  if (e->button() != Qt::LeftButton) return;
  TTool *tool = TApp::instance()->getCurrentTool()->getTool();
  if (!tool ||
      (tool->getName() != T_Camera && tool->getName() != "T_Move"))
    CommandManager::instance()->execute(T_Camera);
  if (e->pos().x() < headerWidth()) return;
  m_pressed                    = keyAt(e->pos());
  AtritoCamera::theSelectedKey = m_pressed;
  m_dragged = -1;
  TApp::instance()->getCurrentFrame()->setFrame(
      m_pressed >= 0 ? m_pressed : std::max(0, frameAt(e->pos().x())));
  update();
}

void CameraLane::mouseMoveEvent(QMouseEvent *e) {
  if (m_pressed >= 0 && (e->buttons() & Qt::LeftButton)) {
    const int frame = std::max(0, frameAt(e->pos().x()));
    if (frame != m_dragged && (m_dragged >= 0 || frame != m_pressed)) {
      m_dragged = frame;
      update();
    }
    return;
  }
  const int key = keyAt(e->pos());
  setCursor(key >= 0 ? Qt::SizeHorCursor : Qt::ArrowCursor);
  if (key == m_hover) return;
  m_hover = key;
  setToolTip(key < 0 ? QString()
                     : tr("Arraste para mudar de quadro. Botão direito para "
                          "mais opções."));
  update();
}

void CameraLane::mouseReleaseEvent(QMouseEvent *) {
  const int from = m_pressed, to = m_dragged;
  m_pressed = m_dragged = -1;
  if (from >= 0 && to >= 0 &&
      AtritoCamera::moveKey(from, to, AtritoCamera::laneId())) {
    AtritoCamera::theSelectedKey = to;
    TApp::instance()->getCurrentFrame()->setFrame(to);
  }
  update();
}

void CameraLane::contextMenuEvent(QContextMenuEvent *e) {
  const int key = keyAt(e->pos());
  const int frame =
      key >= 0 ? key : std::max(0, frameAt(e->pos().x()));
  const TStageObjectId id = AtritoCamera::laneId();
  QMenu menu(this);
  QAction *add    = key < 0 ? menu.addAction(tr("Marcar posição aqui")) : nullptr;
  QAction *hold   = menu.addAction(tr("Segurar parada até aqui"));
  QAction *remove =
      key >= 0 ? menu.addAction(tr("Tirar esta posição") + "\tDel") : nullptr;
  QAction *removeAll =
      AtritoCamera::keys(id).empty()
          ? nullptr
          : menu.addAction(id == TStageObjectId::NoneId
                               ? tr("Tirar todo o movimento da câmera")
                               : tr("Tirar todo o movimento"));
  QMenu *kinds    = menu.addMenu(tr("Movimento"));
  const QString names[] = {tr("Constante"), tr("Suave"), tr("Começa devagar"),
                           tr("Termina devagar")};
  for (int i = 0; i < 4; i++) {
    QAction *action = kinds->addAction(names[i]);
    action->setCheckable(true);
    action->setChecked(AtritoCamera::ease(frame, id) == i);
    action->setData(i);
  }
  kinds->setEnabled(AtritoCamera::keys(id).size() > 1);
  QAction *chosen = menu.exec(e->globalPos());
  if (!chosen) return;
  if (chosen == add)
    AtritoCamera::addKey(frame, id);
  else if (chosen == hold)
    AtritoCamera::holdUntil(frame, id);
  else if (chosen == remove)
    AtritoCamera::removeKey(frame, id);
  else if (chosen == removeAll)
    AtritoCamera::removeAllKeys(id);
  else
    AtritoCamera::setEase(frame, (AtritoCamera::Ease)chosen->data().toInt(),
                          id);
}

// Del takes out the selected position, or all of them
bool CameraLane::event(QEvent *e) {
  if (e->type() == QEvent::ShortcutOverride) {
    QKeyEvent *key = static_cast<QKeyEvent *>(e);
    if (key->key() == Qt::Key_Delete || key->key() == Qt::Key_Backspace) {
      e->accept();
      return true;
    }
  }
  return QWidget::event(e);
}

void CameraLane::keyPressEvent(QKeyEvent *e) {
  if (e->key() == Qt::Key_Delete || e->key() == Qt::Key_Backspace) {
    AtritoCamera::deleteSelected();
    update();
    return;
  }
  QWidget::keyPressEvent(e);
}

void CameraLane::leaveEvent(QEvent *) {
  m_hover = -1;
  update();
}
