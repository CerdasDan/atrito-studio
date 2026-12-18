#include "atritoscene.h"
#include "atritobranding.h"
#include "atritowidgets.h"
#include "viewerdraw.h"

// Tnz6 includes
#include "animationfolder.h"
#include "iocommand.h"
#include "mainwindow.h"
#include "menubarcommandids.h"
#include "sceneviewer.h"
#include "tapp.h"

// TnzTools includes
#include "tools/tool.h"
#include "tools/toolcommandids.h"

// TnzQt includes
#include "toonzqt/dvdialog.h"
#include "toonzqt/gutil.h"
#include "toonzqt/icongenerator.h"
#include "toonzqt/menubarcommand.h"

// TnzLib includes
#include "toonz/levelproperties.h"
#include "toonz/levelset.h"
#include "toonz/sceneproperties.h"
#include "toonz/tcamera.h"
#include "toonz/toonzfolders.h"
#include "toonz/toonzscene.h"
#include "toonz/tproject.h"
#include "toonz/tscenehandle.h"
#include "toonz/txshleveltypes.h"
#include "toonz/txshsimplelevel.h"
#include "toonz/txsheethandle.h"
#include "toonz/txshlevelhandle.h"
#include "toutputproperties.h"

// TnzCore includes
#include "tsystem.h"
#include "ttoonzimage.h"
#include "tundo.h"

// Qt includes
#include <QMainWindow>
#include <QAbstractButton>
#include <QApplication>
#include <QButtonGroup>
#include <QDoubleSpinBox>
#include <QFile>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QSettings>
#include <QSpinBox>
#include <QTextStream>

#include <cmath>
#include <functional>

//=============================================================================
// AtritoScene
//-----------------------------------------------------------------------------

namespace {

QSettings &settings() {
  static QSettings theSettings(
      (ToonzFolder::getMyModuleDir() + "atrito.ini").getQString(),
      QSettings::IniFormat);
  return theSettings;
}

ToonzScene *currentScene() {
  return TApp::instance()->getCurrentScene()->getScene();
}

TFilePath extrasPath(const TFilePath &scenePath) {
  return scenePath.withType("atrito");
}

// The drawings made from now on
void applyPaper(const TPointD &paper) {
  if (ToonzScene *scene = currentScene()) scene->setPaperScale(paper);
}

}  // namespace

namespace AtritoScene {

Extras &extras() {
  static Extras theExtras;
  return theExtras;
}

//-----------------------------------------------------------------------------

const QList<SafeArea> &safeAreas() {
  // Reels: what Meta asks to keep free in the ads. Its interface covers the
  // same places in the other videos
  static const QList<SafeArea> areas = {
      {QObject::tr("YouTube e TV: 5 % de cada lado"), 5, 5, 5},
      {QObject::tr("Reels e TikTok: 14 % em cima, 35 % embaixo, 6 % dos lados"),
       14, 35, 6},
      {QObject::tr("Quadrado e feed: 5 % de cada lado"), 5, 5, 5},
      {QObject::tr("Sem área segura"), 0, 0, 0}};
  return areas;
}

SafeArea safeAreaFor(int width, int height) {
  const double ratio = width / (double)std::max(1, height);
  return safeAreas()[ratio > 1.2 ? 0 : ratio < 0.7 ? 1 : 2];
}

//-----------------------------------------------------------------------------

// What was chosen to be used in all the scenes
static TPointD usualPaper(const TDimension &res) {
  const int space = settings().value("scene/space", 0).toInt();
  if (space == 2)
    return limitPaper(
        res.lx, res.ly,
        TPointD(settings().value("scene/spaceWidth", 2 * res.lx).toDouble() /
                    res.lx,
                settings().value("scene/spaceHeight", 2 * res.ly).toDouble() /
                    res.ly));
  const double paper = paperFor(res.lx, res.ly, space == 1);
  return TPointD(paper, paper);
}

void reset() {
  Extras fresh;
  if (ToonzScene *scene = currentScene()) {
    const TDimension res = scene->getCurrentCamera()->getRes();
    fresh.m_paper        = usualPaper(res);
    fresh.m_safe         = safeAreaFor(res.lx, res.ly);
  } else
    fresh.m_safe = safeAreas()[0];
  extras() = fresh;
  applyPaper(fresh.m_paper);
  if (TTool *tool = TTool::getTool(T_Perspective, TTool::VectorImage))
    tool->setSceneData(std::string());
}

//-----------------------------------------------------------------------------

void load(const TFilePath &scenePath) {
  Extras loaded;
  bool chosen = false;
  if (ToonzScene *scene = currentScene()) {
    const TDimension res = scene->getCurrentCamera()->getRes();
    loaded.m_safe        = safeAreaFor(res.lx, res.ly);
  }
  QFile file(extrasPath(scenePath).getQString());
  if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
    QTextStream in(&file);
    in.setCodec("UTF-8");
    while (!in.atEnd()) {
      const QString line = in.readLine();
      const int equal    = line.indexOf('=');
      if (equal < 1) continue;
      const QString key = line.left(equal), value = line.mid(equal + 1);
      if (key == "paper") {  // until 0.8.1
        const double size = qBound(1.0, value.toDouble(), 4.0);
        if (!chosen) loaded.m_paper = TPointD(size, size);
      } else if (key == "space") {
        const QStringList parts = value.split('x');
        if (parts.size() == 2) {
          loaded.m_paper = TPointD(qBound(1.0, parts[0].toDouble(), 100.0),
                                   qBound(1.0, parts[1].toDouble(), 100.0));
          chosen         = true;
        }
      } else if (key == "safe") {
        const QStringList parts = value.split('|');
        if (parts.size() == 4)
          loaded.m_safe = {parts[3], parts[0].toDouble(), parts[1].toDouble(),
                           parts[2].toDouble()};
      } else if (key == "perspective")
        loaded.m_perspective = value;
    }
  }
  // scenes made before one could draw out of the video get the room too
  if (ToonzScene *scene = chosen ? nullptr : currentScene()) {
    const TDimension res = scene->getCurrentCamera()->getRes();
    const double normal  = paperFor(res.lx, res.ly, false);
    loaded.m_paper       = TPointD(std::max(loaded.m_paper.x, normal),
                             std::max(loaded.m_paper.y, normal));
  }
  extras() = loaded;
  applyPaper(loaded.m_paper);
  if (TTool *tool = TTool::getTool(T_Perspective, TTool::VectorImage))
    tool->setSceneData(loaded.m_perspective.toStdString());
}

//-----------------------------------------------------------------------------

void save(const TFilePath &scenePath) {
  Extras &current = extras();
  if (TTool *tool = TTool::getTool(T_Perspective, TTool::VectorImage))
    current.m_perspective = QString::fromStdString(tool->getSceneData());
  QFile file(extrasPath(scenePath).getQString());
  if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) return;
  QTextStream out(&file);
  out.setCodec("UTF-8");
  out << "space=" << current.m_paper.x << "x" << current.m_paper.y << "\n"
      << "safe=" << current.m_safe.m_top << "|" << current.m_safe.m_bottom << "|"
      << current.m_safe.m_side << "|" << current.m_safe.m_name << "\n";
  if (!current.m_perspective.isEmpty())
    out << "perspective=" << current.m_perspective << "\n";
}

//-----------------------------------------------------------------------------

double paperFor(int width, int height, bool big) {
  // one more half of the video on each side. In very big videos less, or each
  // drawing would take too much memory
  const double normal = qBound(
      1.25, std::sqrt(9e6 / std::max(1.0, (double)width * height)), 2.0);
  return big ? limitPaper(width, height, TPointD(normal, normal) * 1.5).x
             : normal;
}

TPointD limitPaper(int width, int height, TPointD paper) {
  paper.x = std::max(1.0, paper.x);
  paper.y = std::max(1.0, paper.y);
  // a drawing takes 4 bytes for each pixel of this
  const double most = std::max(24e6, (double)width * height);
  while (paper.x * width * paper.y * height > most * 1.0001) {
    // what is not at its least gets smaller
    const double factor = most / (paper.x * width * paper.y * height);
    const bool both     = paper.x > 1 && paper.y > 1;
    const double f      = both ? std::sqrt(factor) : factor;
    if (paper.x > 1) paper.x = std::max(1.0, paper.x * f);
    if (paper.y > 1) paper.y = std::max(1.0, paper.y * f);
  }
  return paper;
}

// The drawings already made get more room around them, and stay in place
static bool growLevel(TXshSimpleLevel *sl) {
  ToonzScene *scene = currentScene();
  // only the layers drawn here: imported pictures keep their size
  if (!scene || !sl || sl->getType() != TZP_XSHLEVEL || sl->isReadOnly())
    return false;
  const TCamera *camera = scene->getCurrentCamera();
  const TDimension res  = camera->getRes();
  const TPointD paper   = extras().m_paper;
  const TDimension paperSize(tround(res.lx * paper.x),
                             tround(res.ly * paper.y));
  if (std::abs(sl->getDpi().x - camera->getDpi().x) > 0.5) return false;
  std::vector<TFrameId> fids;
  sl->getFids(fids);
  TDimension size = sl->getProperties()->getImageRes();
  bool changed    = false;
  for (const TFrameId &fid : fids) {
    TToonzImageP image = sl->getFrame(fid, true);
    if (!image) continue;
    const TDimension old = image->getSize();
    // growing by an even number keeps the center where it was
    const int dx = std::max(0, (paperSize.lx - old.lx + 1) / 2),
              dy = std::max(0, (paperSize.ly - old.ly + 1) / 2);
    if (dx == 0 && dy == 0) continue;
    TRasterCM32P raster(old.lx + 2 * dx, old.ly + 2 * dy);
    raster->fill(TPixelCM32());
    const TPoint offset(dx, dy);
    raster->copy(image->getRaster(), offset);
    TToonzImageP bigger(raster, image->getSavebox() + offset);
    double dpiX, dpiY;
    image->getDpi(dpiX, dpiY);
    bigger->setDpi(dpiX, dpiY);
    bigger->setPalette(sl->getPalette());
    sl->setFrame(fid, bigger);
    sl->touchFrame(fid);
    IconGenerator::instance()->invalidate(sl, fid);
    size    = raster->getSize();
    changed = true;
  }
  if (!changed) return false;
  sl->getProperties()->setImageRes(size);
  sl->getProperties()->setDirtyFlag(true);
  return true;
}

static void notifyGrowth() {
  // the drawings kept to be undone have the old size
  TUndoManager::manager()->reset();
  TApp::instance()->getCurrentLevel()->notifyCanvasSizeChange();
  TApp::instance()->getCurrentLevel()->notifyLevelChange();
}

void setPaper(const TPointD &paper) {
  ToonzScene *scene = currentScene();
  if (!scene) return;
  extras().m_paper = paper;
  applyPaper(paper);
  TLevelSet *levels = scene->getLevelSet();
  bool changed      = false;
  for (int i = 0; i < levels->getLevelCount(); i++)
    if (growLevel(levels->getLevel(i)->getSimpleLevel())) changed = true;
  if (changed) notifyGrowth();
  TApp::instance()->getCurrentScene()->setDirtyFlag(true);
  TApp::instance()->getCurrentScene()->notifySceneChanged();
}

QPixmap cropToVideo(const QPixmap &icon, TXshSimpleLevel *sl) {
  ToonzScene *scene = currentScene();
  if (icon.isNull() || !scene || !sl || sl->getType() != TZP_XSHLEVEL)
    return icon;
  const TDimension size = sl->getProperties()->getImageRes();
  const TDimension res = scene->getCurrentCamera()->getRes();
  if (size.lx <= 0 || size.ly <= 0 || (size.lx <= res.lx && size.ly <= res.ly))
    return icon;
  // the whole drawing is in the middle of the icon
  const double scale = std::min(icon.width() / (double)size.lx,
                                icon.height() / (double)size.ly);
  QRect part(0, 0,
             std::max(1, qRound(std::min(size.lx, res.lx) * scale)),
             std::max(1, qRound(std::min(size.ly, res.ly) * scale)));
  part.moveCenter(icon.rect().center());
  return icon.copy(part);
}

//-----------------------------------------------------------------------------

void growCurrentLevel() {
  ToonzScene *scene   = currentScene();
  TXshSimpleLevel *sl = TApp::instance()->getCurrentLevel()->getSimpleLevel();
  if (!scene || !sl || sl->getType() != TZP_XSHLEVEL) return;
  // all the drawings of a level have the same size
  TToonzImageP first = sl->getFrame(sl->getFirstFid(), false);
  if (!first) return;
  const TDimension res  = scene->getCurrentCamera()->getRes();
  const TDimension size = first->getSize();
  if (size.lx + 2 >= res.lx * extras().m_paper.x &&
      size.ly + 2 >= res.ly * extras().m_paper.y)
    return;
  QApplication::setOverrideCursor(Qt::WaitCursor);
  if (growLevel(sl)) notifyGrowth();
  QApplication::restoreOverrideCursor();
}

}  // namespace AtritoScene

//=============================================================================
// ScenePopup
//-----------------------------------------------------------------------------

namespace {

struct Format {
  QString m_name;
  int m_width, m_height;
};
const QList<Format> &formats() {
  static const QList<Format> list = {
      {"YouTube", 1920, 1080},  {"Reels", 1080, 1920},
      {QObject::tr("Quadrado"), 1080, 1080},
      {QObject::tr("Feed 4:5"), 1080, 1350},
      {"4K", 3840, 2160},       {QObject::tr("Outro"), 0, 0}};
  return list;
}

// A video size, with its shape
class FormatButton final : public QAbstractButton {
  Format m_format;

public:
  FormatButton(const Format &format, QWidget *parent)
      : QAbstractButton(parent), m_format(format) {
    setCheckable(true);
    setFixedHeight(104);
    setFocusPolicy(Qt::NoFocus);
  }

protected:
  void paintEvent(QPaintEvent *) override {
    QPainter p(this);
    const AtritoLook &look = atritoLook();
    const bool on          = isChecked();
    if (on)
      Atrito::drawPressed(p, rect());
    else
      Atrito::drawRaised(p, rect(),
                         underMouse() ? Atrito::hoverColor() : look.body);
    const bool other = m_format.m_width == 0;
    const double w = other ? 36 : m_format.m_width,
                 h = other ? 28 : m_format.m_height;
    const double scale = std::min(46.0 / w, 36.0 / h);
    QRect shape(0, 0, (int)(w * scale), (int)(h * scale));
    shape.moveCenter(QPoint(width() / 2, 33));
    p.fillRect(shape, on ? Atrito::Yellow : look.well);
    p.setPen(QPen(on ? QColor(Qt::black) : look.ink, 2,
                  other ? Qt::DashLine : Qt::SolidLine));
    p.drawRect(shape);
    QFont font = Atrito::textFont(15);
    font.setBold(true);
    p.setFont(font);
    p.setPen(on ? QColor(Qt::white) : look.ink);
    p.drawText(QRect(0, 56, width(), 20), Qt::AlignCenter, m_format.m_name);
    p.setFont(Atrito::textFont(13));
    p.drawText(QRect(0, 76, width(), 18), Qt::AlignCenter,
               other ? QObject::tr("você escolhe")
                     : QString("%1 %2 %3")
                           .arg(m_format.m_width)
                           .arg(QChar(0xd7))
                           .arg(m_format.m_height));
  }
};

}  // namespace

//-----------------------------------------------------------------------------

class ScenePopup::Impl {
public:
  bool m_isNew = true;
  QString m_open;  // a scene to open instead, or "?" to look for one
  QLineEdit *m_name = nullptr;
  QDoubleSpinBox *m_seconds = nullptr, *m_rate = nullptr;
  QSpinBox *m_width = nullptr, *m_height = nullptr;
  QList<FormatButton *> m_formats;
  QList<AtritoButton *> m_papers;
  QSpinBox *m_spaceWidth = nullptr, *m_spaceHeight = nullptr;
  QWidget *m_spaceFields = nullptr;
  QLabel *m_paperLabel = nullptr;
  AtritoChoice *m_safe = nullptr;
  AtritoCheck *m_folder = nullptr, *m_always = nullptr;
  QWidget *m_preview = nullptr;
  int m_safeIndex = 0;
  bool m_refreshing = false;
  QPoint m_grab;

  // normal, big, or what was typed
  int space() const {
    for (int i = 0; i < m_papers.size(); i++)
      if (m_papers[i]->isChecked()) return i;
    return 0;
  }
  TPointD paper() const {
    const int w = m_width->value(), h = m_height->value();
    if (space() == 2)
      return AtritoScene::limitPaper(
          w, h,
          TPointD(m_spaceWidth->value() / (double)w,
                  m_spaceHeight->value() / (double)h));
    const double size = AtritoScene::paperFor(w, h, space() == 1);
    return TPointD(size, size);
  }
  void setPaper(const TPointD &value) {
    const int w = m_width->value(), h = m_height->value();
    int found = 2;
    for (int i = 0; i < 2; i++) {
      const double size = AtritoScene::paperFor(w, h, i == 1);
      if (std::abs(value.x - size) < 0.01 && std::abs(value.y - size) < 0.01)
        found = i;
    }
    m_papers[found]->setChecked(true);
    showSpace(value);
  }
  void showSpace(const TPointD &value) {
    m_spaceWidth->setValue(qRound(value.x * m_width->value()));
    m_spaceHeight->setValue(qRound(value.y * m_height->value()));
  }
  void refresh() {
    if (m_refreshing) return;
    m_refreshing = true;
    int found    = formats().size() - 1;
    for (int i = 0; i + 1 < formats().size(); i++)
      if (formats()[i].m_width == m_width->value() &&
          formats()[i].m_height == m_height->value())
        found = i;
    m_formats[found]->setChecked(true);
    const TPointD size = paper();
    const int w = qRound(m_width->value() * size.x),
              h = qRound(m_height->value() * size.y);
    const bool custom = space() == 2;
    m_spaceFields->setVisible(custom);
    QString text = QString("%1 %2 %3").arg(w).arg(QChar(0xd7)).arg(h);
    if (custom && (std::abs(w - m_spaceWidth->value()) > 1 ||
                   std::abs(h - m_spaceHeight->value()) > 1)) {
      const bool bigger = m_spaceWidth->value() >= m_width->value() &&
                          m_spaceHeight->value() >= m_height->value();
      text = (bigger ? QObject::tr("grande demais, fica em %1")
                     : QObject::tr("menor que o vídeo, fica em %1"))
                 .arg(text);
    }
    m_paperLabel->setText(text);
    m_safe->setText(AtritoScene::safeAreas()[m_safeIndex].m_name);
    m_safe->update();
    m_preview->update();
    m_refreshing = false;
  }
};

namespace {

// The paper, the video inside it, and what stays visible in the video
class PaperPreview final : public QWidget {
public:
  std::function<void(double &, double &, TPointD &, AtritoScene::SafeArea &)>
      m_get;

  PaperPreview(QWidget *parent) : QWidget(parent) { setFixedWidth(372); }

protected:
  void paintEvent(QPaintEvent *) override {
    QPainter p(this);
    Atrito::drawWell(p, rect());
    p.fillRect(rect().adjusted(2, 2, -1, -1), atritoLook().stage);
    double w = 1920, h = 1080;
    TPointD paper(1, 1);
    AtritoScene::SafeArea safe = {"", 0, 0, 0};
    m_get(w, h, paper, safe);
    if (w <= 0 || h <= 0) return;
    const double scale = std::min((width() - 48) / (w * paper.x),
                                  (height() - 48) / (h * paper.y));
    auto box = [&](double bw, double bh) {
      QRect r(0, 0, (int)(bw * scale), (int)(bh * scale));
      r.moveCenter(rect().center());
      return r;
    };
    const QRect sheet = box(w * paper.x, h * paper.y), video = box(w, h);
    p.fillRect(rect().adjusted(2, 2, -1, -1), ViewerDraw::outsideColor());
    p.setFont(Atrito::textFont(13));
    const QColor ink(0x1a, 0x1a, 0x1a);
    p.setPen(ink);
    // how far one can draw, as in the viewer
    for (const QPoint &c : {sheet.topLeft(), sheet.topRight(),
                            sheet.bottomLeft(), sheet.bottomRight()}) {
      const bool isRight = c.x() != sheet.left(), isLow = c.y() != sheet.top();
      p.fillRect(isRight ? c.x() - 11 : c.x(), c.y(), 12, 1, ink);
      p.fillRect(c.x(), isLow ? c.y() - 11 : c.y(), 1, 12, ink);
    }
    const int margin = video.top() - sheet.top();
    if (margin > 18)
      p.drawText(QRect(sheet.left(), sheet.top(), sheet.width(), margin),
                 Qt::AlignCenter, QObject::tr("Aqui também se desenha"));
    p.fillRect(video, Qt::white);
    QRect inner = video;
    if (safe.m_top + safe.m_bottom + safe.m_side > 0) {
      inner.adjust((int)(video.width() * safe.m_side / 100),
                   (int)(video.height() * safe.m_top / 100),
                   -(int)(video.width() * safe.m_side / 100),
                   -(int)(video.height() * safe.m_bottom / 100));
      p.fillRect(video, QColor(0xde, 0xde, 0xde));
      p.fillRect(inner, Qt::white);
    }
    p.setPen(QPen(ink, 5));
    p.drawRect(video);
    p.setPen(QPen(Atrito::Yellow, 2));
    p.drawRect(video);
    if (inner != video) {
      p.setPen(QPen(ink, 1, Qt::DashLine));
      p.drawRect(inner);
      QFont bold = Atrito::textFont(13);
      bold.setBold(true);
      p.setFont(bold);
      p.setPen(ink);
      p.drawText(inner.adjusted(0, 0, 0, -18), Qt::AlignCenter,
                 QObject::tr("Área segura"));
      p.setFont(Atrito::textFont(13));
      if (inner.width() > 140)
        p.drawText(inner.adjusted(0, 18, 0, 0), Qt::AlignCenter,
                   QObject::tr("textos e rostos aqui"));
      if (safe.m_bottom > 20) {
        p.drawText(QRect(QPoint(video.left(), video.top()),
                         QPoint(video.right(), inner.top())),
                   Qt::AlignCenter, QObject::tr("Nome e menu"));
        p.drawText(QRect(QPoint(video.left(), inner.bottom()),
                         QPoint(video.right(), video.bottom())),
                   Qt::AlignCenter, QObject::tr("Legenda e botões"));
      }
    } else {
      p.setPen(ink);
      p.drawText(video, Qt::AlignCenter, QObject::tr("Vídeo"));
    }
  }
};

// The bar with the name; the window is moved by it
class TitleStrip final : public QWidget {
  QPoint m_grab;

public:
  TitleStrip(QWidget *parent) : QWidget(parent) { setFixedHeight(26); }

protected:
  void paintEvent(QPaintEvent *) override {
    QPainter p(this);
    const AtritoLook &look = atritoLook();
    p.fillRect(rect(), look.title);
    p.fillRect(0, height() - 1, width(), 1, Qt::black);
    const QRect box(8, 7, 11, 11);
    p.fillRect(box.adjusted(-1, -1, 1, 1), Qt::white);
    p.fillRect(box, look.shade);
    p.fillRect(box.adjusted(0, 0, -1, -1), look.light);
    p.fillRect(box.adjusted(1, 1, -1, -1), look.body);
    for (int y = 6; y < 19; y += 3)
      p.fillRect(28, y, width() - 35, 1, Qt::white);
    p.setFont(Atrito::titleFont(11));
    const int w = p.fontMetrics().horizontalAdvance(window()->windowTitle());
    const QRect text((width() - w) / 2 - 9, 0, w + 18, height() - 1);
    p.fillRect(text, look.title);
    p.setPen(Qt::white);
    p.drawText(text, Qt::AlignCenter, window()->windowTitle());
  }
  void mousePressEvent(QMouseEvent *e) override {
    if (QRect(2, 2, 24, 22).contains(e->pos())) {
      static_cast<QDialog *>(window())->reject();
      return;
    }
    m_grab = e->globalPos() - window()->pos();
  }
  void mouseMoveEvent(QMouseEvent *e) override {
    if (e->buttons() & Qt::LeftButton) window()->move(e->globalPos() - m_grab);
  }
};

}  // namespace

//-----------------------------------------------------------------------------

ScenePopup::ScenePopup(QWidget *parent, bool isNew)
    : QDialog(parent, Qt::Dialog | Qt::FramelessWindowHint)
    , m_imp(new Impl) {
  m_imp->m_isNew = isNew;
  setWindowTitle(isNew ? tr("Cena nova") : tr("Tamanho da cena"));
  setModal(true);
  setFont(Atrito::textFont(14));

  QVBoxLayout *main = new QVBoxLayout(this);
  main->setContentsMargins(2, 2, 2, 2);
  main->setSpacing(0);
  main->addWidget(new TitleStrip(this));
  QHBoxLayout *body = new QHBoxLayout;
  body->setContentsMargins(18, 18, 18, 14);
  body->setSpacing(22);
  main->addLayout(body);
  QVBoxLayout *left = new QVBoxLayout;
  left->setSpacing(5);
  body->addLayout(left, 1);

  auto label = [this](const QString &text) {
    QLabel *widget = new QLabel(text, this);
    widget->setFont(Atrito::textFont(14));
    return widget;
  };
  auto column = [&](const QString &text, QWidget *field) {
    QVBoxLayout *lay = new QVBoxLayout;
    lay->setSpacing(5);
    lay->addWidget(label(text));
    field->setObjectName("AtritoField");
    field->setFont(Atrito::textFont(14));
    field->setFixedHeight(28);
    lay->addWidget(field);
    return lay;
  };
  auto number = [this](double value, double min, double max, int decimals) {
    QDoubleSpinBox *box = new QDoubleSpinBox(this);
    box->setButtonSymbols(QAbstractSpinBox::NoButtons);
    box->setRange(min, max);
    box->setDecimals(decimals);
    box->setValue(value);
    return box;
  };
  auto whole = [this](int value) {
    QSpinBox *box = new QSpinBox(this);
    box->setButtonSymbols(QAbstractSpinBox::NoButtons);
    box->setRange(16, 16000);
    box->setValue(value);
    return box;
  };

  ToonzScene *scene    = currentScene();
  const TDimension res = isNew ? TDimension(settings().value("scene/width", 1920).toInt(),
                                            settings().value("scene/height", 1080).toInt())
                               : scene->getCurrentCamera()->getRes();
  const double rate =
      isNew ? settings().value("scene/rate", 24).toDouble()
            : scene->getProperties()->getOutputProperties()->getFrameRate();

  if (isNew) {
    QHBoxLayout *first = new QHBoxLayout;
    first->setSpacing(12);
    m_imp->m_name = new QLineEdit(this);
    m_imp->m_name->setPlaceholderText(tr("sem nome, por enquanto"));
    m_imp->m_seconds = number(2, 0.1, 600, 1);
    m_imp->m_seconds->setSuffix(tr(" segundos"));
    first->addLayout(column(tr("Nome"), m_imp->m_name), 2);
    first->addLayout(column(tr("Duração"), m_imp->m_seconds), 1);
    left->addLayout(first);
    left->addSpacing(10);
  }

  left->addWidget(label(tr("Tamanho do vídeo")));
  QGridLayout *grid = new QGridLayout;
  grid->setSpacing(5);
  QButtonGroup *group = new QButtonGroup(this);
  for (int i = 0; i < formats().size(); i++) {
    FormatButton *button = new FormatButton(formats()[i], this);
    group->addButton(button);
    grid->addWidget(button, i / 3, i % 3);
    m_imp->m_formats << button;
    connect(button, &QAbstractButton::clicked, this, [this, i]() {
      const Format &format = formats()[i];
      if (format.m_width == 0) {
        m_imp->m_width->setFocus();
        m_imp->m_width->selectAll();
        return;
      }
      m_imp->m_refreshing = true;
      m_imp->m_width->setValue(format.m_width);
      m_imp->m_height->setValue(format.m_height);
      m_imp->m_refreshing = false;
      const QString safe =
          AtritoScene::safeAreaFor(format.m_width, format.m_height).m_name;
      for (int k = 0; k < AtritoScene::safeAreas().size(); k++)
        if (AtritoScene::safeAreas()[k].m_name == safe) m_imp->m_safeIndex = k;
      m_imp->refresh();
    });
  }
  left->addLayout(grid);
  left->addSpacing(10);

  QHBoxLayout *sizes = new QHBoxLayout;
  sizes->setSpacing(12);
  m_imp->m_width  = whole(res.lx);
  m_imp->m_height = whole(res.ly);
  m_imp->m_rate   = number(rate, 1, 120, rate == std::floor(rate) ? 0 : 2);
  sizes->addLayout(column(tr("Largura"), m_imp->m_width), 1);
  sizes->addLayout(column(tr("Altura"), m_imp->m_height), 1);
  sizes->addLayout(column(tr("Quadros por segundo"), m_imp->m_rate), 1);
  left->addLayout(sizes);
  left->addSpacing(10);

  QHBoxLayout *paperLine = new QHBoxLayout;
  paperLine->addWidget(label(tr("Espaço para desenhar fora do vídeo")));
  paperLine->addStretch(1);
  m_imp->m_paperLabel = label(QString());
  paperLine->addWidget(m_imp->m_paperLabel);
  left->addLayout(paperLine);
  QHBoxLayout *papers = new QHBoxLayout;
  papers->setSpacing(4);
  QButtonGroup *paperGroup = new QButtonGroup(this);
  const QString paperNames[] = {tr("Normal"), tr("Grande"),
                                tr("Personalizado")};
  for (const QString &name : paperNames) {
    AtritoButton *button = new AtritoButton(name, this);
    button->setCheckable(true);
    paperGroup->addButton(button);
    papers->addWidget(button, 1);
    m_imp->m_papers << button;
    connect(button, &QAbstractButton::clicked, this,
            [this]() {
              // begins with what was there
              if (m_imp->space() != 2) m_imp->showSpace(m_imp->paper());
              m_imp->refresh();
              if (m_imp->space() == 2) {
                m_imp->m_spaceWidth->setFocus();
                m_imp->m_spaceWidth->selectAll();
              }
              layout()->activate();
              adjustSize();
            });
  }
  left->addLayout(papers);
  m_imp->m_spaceFields = new QWidget(this);
  QHBoxLayout *space   = new QHBoxLayout(m_imp->m_spaceFields);
  space->setContentsMargins(0, 5, 0, 0);
  space->setSpacing(12);
  m_imp->m_spaceWidth  = whole(res.lx);
  m_imp->m_spaceHeight = whole(res.ly);
  space->addLayout(column(tr("Largura total"), m_imp->m_spaceWidth), 1);
  space->addLayout(column(tr("Altura total"), m_imp->m_spaceHeight), 1);
  left->addWidget(m_imp->m_spaceFields);
  left->addSpacing(10);

  left->addWidget(label(tr("Área segura")));
  m_imp->m_safe = new AtritoChoice(QString(), this);
  left->addWidget(m_imp->m_safe);
  connect(m_imp->m_safe, &QAbstractButton::clicked, this, [this]() {
    QMenu menu(this);
    for (int i = 0; i < AtritoScene::safeAreas().size(); i++) {
      QAction *action = menu.addAction(AtritoScene::safeAreas()[i].m_name);
      action->setData(i);
      action->setCheckable(true);
      action->setChecked(i == m_imp->m_safeIndex);
    }
    menu.setMinimumWidth(m_imp->m_safe->width());
    QAction *action = menu.exec(
        m_imp->m_safe->mapToGlobal(QPoint(0, m_imp->m_safe->height())));
    if (!action) return;
    m_imp->m_safeIndex = action->data().toInt();
    m_imp->refresh();
  });
  left->addSpacing(10);
  if (isNew) {
    m_imp->m_folder = new AtritoCheck(
        tr("Começar com uma pasta (esboço, linha e cor)"), this);
    m_imp->m_folder->setChecked(settings().value("scene/folder", true).toBool());
    m_imp->m_always = new AtritoCheck(tr("Usar sempre estas escolhas"), this);
    m_imp->m_always->setChecked(settings().value("scene/always", false).toBool());
    left->addWidget(m_imp->m_folder);
    left->addWidget(m_imp->m_always);
  } else {
    QLabel *note = label(tr("Nada do que está desenhado é cortado. Aumentar o "
                            "espaço limpa o histórico de desfazer."));
    note->setWordWrap(true);
    left->addWidget(note);
  }
  left->addStretch(1);

  PaperPreview *preview = new PaperPreview(this);
  preview->m_get = [this](double &w, double &h, TPointD &paper,
                          AtritoScene::SafeArea &safe) {
    w     = m_imp->m_width->value();
    h     = m_imp->m_height->value();
    paper = m_imp->paper();
    safe  = AtritoScene::safeAreas()[m_imp->m_safeIndex];
  };
  m_imp->m_preview = preview;
  body->addWidget(preview);

  QHBoxLayout *end = new QHBoxLayout;
  end->setContentsMargins(18, 0, 18, 16);
  end->setSpacing(6);
  if (isNew) {
    // or one of the scenes made before
    end->addWidget(label(tr("Abrir:")));
    RecentFiles *recent = RecentFiles::instance();
    const int count = recent->getFilesNameList(RecentFiles::Scene).size();
    int shown       = 0;
    for (int i = 0; i < count && shown < 4; i++) {
      const QString path = recent->getFilePath(i, RecentFiles::Scene);
      const TFilePath fp(path.toStdWString());
      if (!TSystem::doesExistFileOrLevel(fp)) continue;
      AtritoButton *open = new AtritoButton(
          QString::fromStdWString(fp.getWideName()), this);
      open->setHelp(path);
      open->setMaximumWidth(150);
      end->addWidget(open);
      connect(open, &QAbstractButton::clicked, this, [this, path]() {
        m_imp->m_open = path;
        done(2);
      });
      shown++;
    }
    AtritoButton *other = new AtritoButton(
        shown ? tr("Outra...") : tr("Uma cena salva..."), this);
    end->addWidget(other);
    connect(other, &QAbstractButton::clicked, this, [this]() {
      m_imp->m_open = "?";
      done(2);
    });
  }
  end->addStretch(1);
  AtritoButton *cancel = new AtritoButton(tr("Cancelar"), this);
  AtritoButton *accept =
      new AtritoButton(isNew ? tr("Criar cena") : tr("Aplicar"), this);
  accept->setFilled(true);
  cancel->setMinimumWidth(100);
  accept->setMinimumWidth(138);
  end->addWidget(cancel);
  end->addWidget(accept);
  main->addLayout(end);
  connect(cancel, SIGNAL(clicked()), this, SLOT(reject()));
  connect(accept, SIGNAL(clicked()), this, SLOT(accept()));
  for (QSpinBox *box : {m_imp->m_width, m_imp->m_height, m_imp->m_spaceWidth,
                        m_imp->m_spaceHeight})
    connect(box, QOverload<int>::of(&QSpinBox::valueChanged), this,
            [this]() { m_imp->refresh(); });

  const AtritoScene::SafeArea safe =
      isNew ? AtritoScene::safeAreaFor(res.lx, res.ly)
            : AtritoScene::extras().m_safe;
  for (int k = 0; k < AtritoScene::safeAreas().size(); k++)
    if (AtritoScene::safeAreas()[k].m_name == safe.m_name) m_imp->m_safeIndex = k;
  m_imp->setPaper(isNew ? AtritoScene::usualPaper(res)
                        : AtritoScene::extras().m_paper);
  m_imp->refresh();
  setFixedWidth(960);
  adjustSize();
  if (m_imp->m_name) m_imp->m_name->setFocus();
}

ScenePopup::~ScenePopup() { delete m_imp; }

void ScenePopup::paintEvent(QPaintEvent *) {
  QPainter p(this);
  drawAtritoWindow(p, rect());
}

//-----------------------------------------------------------------------------

void ScenePopup::apply() {
  ToonzScene *scene  = currentScene();
  TCamera *camera    = scene->getCurrentCamera();
  const TPointD dpi  = camera->getDpi();
  const double dots  = dpi.x > 1 ? dpi.x : 120;
  const TDimension res(m_imp->m_width->value(), m_imp->m_height->value());
  camera->setRes(res);
  camera->setSize(TDimensionD(res.lx / dots, res.ly / dots));
  TOutputProperties *output = scene->getProperties()->getOutputProperties();
  if (output->getFrameRate() != m_imp->m_rate->value()) {
    output->setFrameRate(m_imp->m_rate->value());
    scene->getProperties()->getPreviewProperties()->setFrameRate(
        m_imp->m_rate->value());
    scene->updateSoundColumnFrameRate();
  }
  AtritoScene::extras().m_safe = AtritoScene::safeAreas()[m_imp->m_safeIndex];
}

//-----------------------------------------------------------------------------

bool ScenePopup::createScene(QWidget *parent) {
  ScenePopup popup(parent, true);
  Impl *imp = popup.m_imp;
  TFilePath path;
  while (true) {
    const int result = popup.exec();
    if (result == 2) {
      if (imp->m_open == "?")
        IoCmd::loadScene();
      else
        IoCmd::loadScene(TFilePath(imp->m_open.toStdWString()), true, true);
      return false;
    }
    if (result != QDialog::Accepted) return false;
    QString name = imp->m_name->text().trimmed();
    if (name.isEmpty()) break;
    static const QString forbidden = "\\/:*?\"<>|";
    for (const QChar c : forbidden) name.remove(c);
    path = currentScene()->decodeFilePath(TFilePath("+scenes")) +
           TFilePath(name.toStdWString() + L".tnz");
    if (name.isEmpty() || TSystem::doesExistFileOrLevel(path)) {
      DVGui::warning(tr("Já existe uma cena com esse nome. Escolha outro."));
      imp->m_name->setFocus();
      imp->m_name->selectAll();
      continue;
    }
    break;
  }
  if (!IoCmd::newScene()) return false;
  popup.apply();
  const TPointD paper           = imp->paper();
  AtritoScene::extras().m_paper = paper;
  applyPaper(paper);
  settings().setValue("scene/always", imp->m_always->isChecked());
  settings().setValue("scene/folder", imp->m_folder->isChecked());
  if (imp->m_always->isChecked()) {
    settings().setValue("scene/width", imp->m_width->value());
    settings().setValue("scene/height", imp->m_height->value());
    settings().setValue("scene/rate", imp->m_rate->value());
    settings().setValue("scene/space", imp->space());
    settings().setValue("scene/spaceWidth", imp->m_spaceWidth->value());
    settings().setValue("scene/spaceHeight", imp->m_spaceHeight->value());
  }
  TApp *app = TApp::instance();
  if (imp->m_folder->isChecked())
    AnimationFolder::createFolder(std::max(
        1, qRound(imp->m_seconds->value() * imp->m_rate->value())));
  if (!path.isEmpty()) {
    TSystem::touchParentDir(path);
    currentScene()->setScenePath(path);
    IoCmd::saveScene(path, IoCmd::SILENTLY_OVERWRITE);
  }
  app->getCurrentScene()->notifySceneSwitched();
  app->getCurrentScene()->notifyNameSceneChange();
  app->getCurrentXsheet()->notifyXsheetChanged();
  if (app->getActiveViewer()) app->getActiveViewer()->fitToCamera();
  CommandManager::instance()->execute(T_Brush);
  return true;
}

//-----------------------------------------------------------------------------

void ScenePopup::editScene(QWidget *parent) {
  ScenePopup popup(parent, false);
  if (popup.exec() != QDialog::Accepted) return;
  popup.apply();
  QApplication::setOverrideCursor(Qt::WaitCursor);
  AtritoScene::setPaper(popup.m_imp->paper());
  QApplication::restoreOverrideCursor();
  TApp *app = TApp::instance();
  app->getCurrentScene()->setDirtyFlag(true);
  app->getCurrentScene()->notifySceneSwitched();
  app->getCurrentXsheet()->notifyXsheetChanged();
  if (app->getActiveViewer()) app->getActiveViewer()->fitToCamera();
}

//-----------------------------------------------------------------------------

class SceneSizeCommand final : public MenuItemHandler {
public:
  SceneSizeCommand() : MenuItemHandler(MI_SceneSize) {}
  void execute() override {
    ScenePopup::editScene(TApp::instance()->getMainWindow());
  }
} sceneSizeCommand;
