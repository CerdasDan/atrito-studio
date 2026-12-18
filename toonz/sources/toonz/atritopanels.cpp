#include "atritopanels.h"
#include "atritobranding.h"
#include "atritowidgets.h"
#include "animationfolder.h"
#include "layerspanel.h"
#include "atritocamera.h"
#include "atritoscene.h"

// Tnz6 includes
#include "tapp.h"
#include "menubarcommandids.h"
#include "sceneviewer.h"

// TnzTools includes
#include "tools/tool.h"
#include "tools/atritoperspective.h"
#include "tools/toolcommandids.h"
#include "tools/toolhandle.h"
#include "tools/tooloptions.h"

// TnzQt includes
#include "toonzqt/menubarcommand.h"

#include "toonzqt/gutil.h"

// TnzLib includes
#include "toonz/brushtipmanager.h"
#include "toonz/imagestyles.h"
#include "toonz/mypaintbrushstyle.h"
#include "toonz/palettecmd.h"
#include "toonz/palettecontroller.h"
#include "toonz/tcamera.h"
#include "toonz/tcolumnhandle.h"
#include "toonz/toonzfolders.h"
#include "toonz/toonzscene.h"
#include "toonz/tpalettehandle.h"
#include "toonz/tscenehandle.h"
#include "toonz/tstageobject.h"
#include "toonz/stageobjectutil.h"
#include "toonz/tobjecthandle.h"
#include "toonz/txshcolumn.h"
#include "toonz/txshfoldercolumn.h"
#include "toonz/txshlevelcolumn.h"
#include "toonz/txsheet.h"
#include "toonz/txsheethandle.h"
#include "toonz/tframehandle.h"
#include "toonz/tonionskinmaskhandle.h"
#include "toonz/onionskinmask.h"
#include "toonz/txshlevelhandle.h"

// TnzCore includes
#include "tcolorstyles.h"
#include "tpalette.h"
#include "tproperty.h"
#include "tsystem.h"
#include "tundo.h"
#include "historytypes.h"

// Qt includes
#include <QApplication>
#include <QContextMenuEvent>
#include <QDoubleSpinBox>
#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QHelpEvent>
#include <QRegExp>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QColorDialog>
#include <QMainWindow>
#include <QSettings>
#include <QTabletEvent>
#include <QTimer>
#include <QVBoxLayout>

#include <cmath>
#include <random>

namespace {

ToolHandle *toolHandle() { return TApp::instance()->getCurrentTool(); }

TPaletteHandle *paletteHandle() {
  return TApp::instance()->getPaletteController()->getCurrentPalette();
}

// paletteHandle() only mirrors the palette being edited: good for reading and
// for listening, but a color chosen on it is undone by the palette that owns
// it. Whoever selects, creates or edits a color must use this one.
TPaletteHandle *paletteOwner() {
  PaletteController *controller = TApp::instance()->getPaletteController();
  TPaletteHandle *level         = controller->getCurrentLevelPalette();
  TPaletteHandle *cleanup       = controller->getCurrentCleanupPalette();
  TPalette *shown               = controller->getCurrentPalette()->getPalette();
  return shown && shown != level->getPalette() && shown == cleanup->getPalette()
             ? cleanup
             : level;
}

QSettings &atritoSettings() {
  static QSettings settings(
      (ToonzFolder::getMyModuleDir() + "atrito.ini").getQString(),
      QSettings::IniFormat);
  return settings;
}

// The names of Tahoma2D, in plain words
QString plainName(TProperty *property) {
  static const QHash<QString, QString> names = {
      {"Size", QObject::tr("Tamanho")},
      {"Opacity", QObject::tr("Opacidade")},
      {"Hardness:", QObject::tr("Dureza")},
      {"Smooth:", QObject::tr("Estabilizador")},
      {"Accuracy:", QObject::tr("Precisão do traço")},
      {"Break", QObject::tr("Separar nos cantos")},
      {"Cap", QObject::tr("Pontas")},
      {"Join", QObject::tr("Cantos")},
      {"Miter:", QObject::tr("Limite do canto vivo")},
      {"Pencil", QObject::tr("Borda dura, sem suavizar")},
      {"Draw Order:", QObject::tr("Ordem do desenho")},
      {"Lock Alpha", QObject::tr("Só onde já tem desenho")},
      {"Draw Under", QObject::tr("Desenhar por baixo")},
      {"Paint Behind", QObject::tr("Pintar por trás")},
      {"Auto Close", QObject::tr("Fechar o traço")},
      {"Auto Group", QObject::tr("Agrupar ao fechar")},
      {"Auto Fill", QObject::tr("Preencher ao fechar")},
      {"Range:", QObject::tr("Vários quadros")},
      {"Snap", QObject::tr("Encaixar nas linhas")},
      {"Sensitivity:", QObject::tr("Força do encaixe")},
      {"Grid", QObject::tr("Encaixar na grade")},
      {"ModifierPressure", QObject::tr("Pressão")},
      {"ModifierTilt", QObject::tr("Inclinação")},
      {"ModifierSize", QObject::tr("Tamanho")},
      {"ModifierOpacity", QObject::tr("Opacidade")},
      {"ModifierEraser", QObject::tr("Apagar")},
      {"Refer Visible", QObject::tr("Seguir as linhas das camadas de cima")},
      {"Distance:", QObject::tr("Fechar frestas até (pixels)")},
      {"Selective", QObject::tr("Só na cor escolhida")},
      {"Pressure", QObject::tr("Tamanho pela pressão da caneta")},
      {"Size:", QObject::tr("Tamanho")},
      {"Opacity:", QObject::tr("Opacidade")},
      {"Invert", QObject::tr("Inverter: apagar o lado de fora")},
      {"Pencil Mode", QObject::tr("Borda dura, sem suavizar")},
      {"Frame Range:", QObject::tr("Vários quadros")},
      {"Savebox", QObject::tr("Só na área já desenhada")},
      {"Autopaint Lines", QObject::tr("Pintar também as linhas automáticas")},
      {"Fill Depth", QObject::tr("Até onde entra na linha")},
      {"Segment", QObject::tr("Só um trecho da linha")},
  };
  const QString id = QString::fromStdString(property->getName());
  if (names.contains(id)) return names.value(id);
  QString name = property->getQStringName();
  if (name.isEmpty()) name = id;
  name = name.trimmed();
  if (name.endsWith(':')) name.chop(1);
  return name;
}

// Without zeros that say nothing: 5, not 5.0
class NumberField final : public QDoubleSpinBox {
public:
  NumberField(QWidget *parent) : QDoubleSpinBox(parent) {}
  QString textFromValue(double value) const override {
    QString text = QDoubleSpinBox::textFromValue(value);
    const QString point = locale().decimalPoint();
    if (text.contains(point)) {
      while (text.endsWith('0')) text.chop(1);
      if (text.endsWith(point)) text.chop(point.size());
    }
    return text;
  }
};

QString presetName(const QString &id) {
  // the file of the brushes is kept in plain ASCII
  return id == "Lapis" ? QObject::tr("Lápis") : id;
}

QString withoutAccents(const QString &text) {
  QString result;
  for (const QChar c : text.toLower().normalized(QString::NormalizationForm_D))
    if (c.category() != QChar::Mark_NonSpacing && c != '&') result += c;
  return result;
}

}  // namespace

//=============================================================================
// PresetList
//-----------------------------------------------------------------------------

namespace {

const int PresetHeight = 54;
const int StrokeWidth  = 216, StrokeHeight = 28;

// What a brush looks like, read from the file where the brushes are saved
struct BrushLook {
  double m_min = 1, m_max = 5, m_hardness = 100;
  std::string m_tip;
};

const QHash<QString, BrushLook> &brushLooks(const QString &kind) {
  static QHash<QString, std::pair<QDateTime, QHash<QString, BrushLook>>> cache;
  const QString path =
      (ToonzFolder::getMyModuleDir() +
       ("brush_" + (kind == "toonzraster" ? QString("smartraster") : kind) +
        ".txt")
           .toStdString())
          .getQString();
  auto &entry          = cache[kind];
  const QDateTime when = QFileInfo(path).lastModified();
  if (entry.first == when && when.isValid()) return entry.second;
  entry.first = when;
  entry.second.clear();
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) return entry.second;
  const QString text = QString::fromUtf8(file.readAll());
  for (const QString &brush : text.split("<brush>").mid(1)) {
    auto value = [&brush](const QString &tag) {
      const int from = brush.indexOf("<" + tag + ">");
      const int to   = brush.indexOf("</" + tag + ">", from);
      return from < 0 || to < 0
                 ? QString()
                 : brush.mid(from + tag.size() + 2, to - from - tag.size() - 2)
                       .trimmed()
                       .remove('"');
    };
    BrushLook look;
    const QStringList sizes =
        value("Thickness").split(QRegExp("\\s+"), Qt::SkipEmptyParts);
    if (sizes.size() > 1) {
      look.m_min = sizes[0].toDouble();
      look.m_max = sizes[1].toDouble();
    }
    if (!value("Hardness").isEmpty())
      look.m_hardness = value("Hardness").toDouble();
    look.m_tip = value("Brush_Tip_Id").toStdString();
    entry.second.insert(value("Name"), look);
  }
  return entry.second;
}

// The shape of a tip, in the color asked
QImage tipImage(const std::string &id, const QColor &color, int side) {
  if (id.empty()) return QImage();
  BrushTipData *tip = TBrushTipManager::instance()->getBrushTipById(id);
  if (!tip) return QImage();
  static QHash<QString, QImage> cache;
  const QString key = QString::fromStdString(id) + color.name() +
                      QString::number(side);
  auto it = cache.find(key);
  if (it != cache.end()) return it.value();
  QImage image(tip->m_path.getQString());
  if (image.isNull()) return QImage();
  image = image.convertToFormat(QImage::Format_ARGB32_Premultiplied)
              .scaled(side, side, Qt::KeepAspectRatio, Qt::SmoothTransformation);
  QPainter p(&image);
  p.setCompositionMode(QPainter::CompositionMode_SourceIn);
  p.fillRect(image.rect(), color);
  p.end();
  cache.insert(key, image);
  return image;
}

// A stroke with light ends and a firm middle, as the hand does
QPixmap brushStroke(const BrushLook &look, double size, const QColor &color) {
  static QHash<QString, QPixmap> cache;
  const QString key = QString("%1 %2 %3 %4 %5")
                          .arg(look.m_min)
                          .arg(size)
                          .arg(look.m_hardness)
                          .arg(QString::fromStdString(look.m_tip))
                          .arg(color.name());
  auto it = cache.find(key);
  if (it != cache.end()) return it.value();
  QPixmap result(StrokeWidth, StrokeHeight);
  result.fill(Qt::transparent);
  QPainter p(&result);
  p.setRenderHint(QPainter::Antialiasing);
  p.setRenderHint(QPainter::SmoothPixmapTransform);
  const double top = qBound(1.2, size, 15.0);
  const double low =
      look.m_max > 0 ? std::min(1.0, look.m_min / look.m_max) * top : top;
  auto point = [](double t) {
    return QPointF(8 + t * (StrokeWidth - 16),
                   StrokeHeight / 2.0 + 5.5 * std::sin(M_PI * 2 * t - 0.2));
  };
  auto widthAt = [&](double t) {
    const double press = std::pow(std::sin(M_PI * t), 0.6);
    return low + (top - low) * press;
  };
  const QImage tip = tipImage(look.m_tip, color, 48);
  if (!tip.isNull()) {
    double t = 0;
    while (t <= 1) {
      const double side = std::max(3.0, widthAt(t) * 1.15);
      const QPointF c   = point(t);
      const QPointF d   = point(std::min(1.0, t + 0.01)) -
                        point(std::max(0.0, t - 0.01));
      p.save();
      p.translate(c);
      p.rotate(std::atan2(d.y(), d.x()) * 180 / M_PI);
      p.drawImage(QRectF(-side / 2, -side / 2, side, side), tip);
      p.restore();
      t += std::max(0.4, side * 0.03) / StrokeWidth;
    }
  } else {
    QPolygonF up, down;
    for (int i = 0; i <= 60; i++) {
      const double t  = i / 60.0;
      const QPointF c = point(t);
      const QPointF d =
          point(std::min(1.0, t + 0.01)) - point(std::max(0.0, t - 0.01));
      const double length = std::hypot(d.x(), d.y());
      const QPointF n(-d.y() / length, d.x() / length);
      const double half = std::max(0.5, widthAt(t) / 2);
      up << c + n * half;
      down.prepend(c - n * half);
    }
    if (look.m_hardness < 90) {  // soft: the grain of the paper shows
      std::minstd_rand random(7);
      p.setPen(QPen(color, 0.9));
      for (int i = 0; i < 900; i++) {
        const double t = (random() % 10000) / 10000.0;
        const double half = std::max(1.0, widthAt(t) / 2 + 0.4);
        const double off  = ((random() % 2000) / 1000.0 - 1) * half;
        const QPointF c   = point(t) + QPointF(0, off);
        p.drawLine(c, c + QPointF(0.4 + (random() % 10) / 12.0, 0));
      }
    } else {
      p.setPen(Qt::NoPen);
      p.setBrush(color);
      p.drawPolygon(up + down);
    }
  }
  p.end();
  cache.insert(key, result);
  return result;
}

}  // namespace

PresetList::PresetList(QWidget *parent) : QWidget(parent), m_hover(-1) {
  setMouseTracking(true);
  setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

void PresetList::setItems(const std::vector<Item> &items,
                          const QString &current) {
  m_items   = items;
  m_current = current;
  updateGeometry();
  update();
}

QSize PresetList::sizeHint() const {
  return QSize(150, PresetHeight * (int)m_items.size() + 3);
}

void PresetList::paintEvent(QPaintEvent *) {
  QPainter p(this);
  Atrito::drawWell(p, rect());
  const AtritoLook &theme = atritoLook();
  p.setFont(Atrito::textFont(14));
  for (int i = 0; i < (int)m_items.size(); i++) {
    const Item &item = m_items[i];
    const QRect row(2, 2 + i * PresetHeight, width() - 3, PresetHeight);
    const bool on   = item.m_id == m_current;
    const QColor fg = on ? QColor(Qt::white) : theme.ink;
    if (on) {
      p.fillRect(row, Qt::black);
      p.fillRect(row.adjusted(0, 1, 0, -1), theme.active);
      Atrito::drawLamp(p, QPoint(row.x() + 12, row.y() + 14));
    } else if (i == m_hover)
      p.fillRect(row, Atrito::hoverColor());

    p.setPen(fg);
    const QRect text = QRect(row.x() + (on ? 23 : 10), row.y() + 3,
                             row.width() - 50, 22);
    p.drawText(text, Qt::AlignVCenter | Qt::AlignLeft,
               p.fontMetrics().elidedText(item.m_name, Qt::ElideRight,
                                          text.width()));
    if (item.m_number > 0)
      p.drawText(QRect(row.x(), row.y() + 3, row.width() - 10, 22),
                 Qt::AlignVCenter | Qt::AlignRight,
                 QString::number(item.m_number));
    const BrushLook look = brushLooks(item.m_kind).value(item.m_id);
    const QPixmap stroke = brushStroke(look, item.m_size, fg);
    p.drawPixmap(row.x() + (row.width() - StrokeWidth) / 2, row.y() + 24,
                 stroke);
  }
}

void PresetList::mousePressEvent(QMouseEvent *e) {
  const int i = (e->pos().y() - 2) / PresetHeight;
  if (e->button() == Qt::LeftButton && i >= 0 && i < (int)m_items.size())
    emit chosen(QString(m_items[i].m_id));
}

void PresetList::contextMenuEvent(QContextMenuEvent *e) {
  const int i = (e->pos().y() - 2) / PresetHeight;
  if (i >= 0 && i < (int)m_items.size())
    emit menuRequested(QString(m_items[i].m_id), e->globalPos());
}

void PresetList::mouseMoveEvent(QMouseEvent *e) {
  m_hover = (e->pos().y() - 2) / PresetHeight;
  update();
}

void PresetList::leaveEvent(QEvent *) {
  m_hover = -1;
  update();
}

//=============================================================================
// FoldHeader
//-----------------------------------------------------------------------------

FoldHeader::FoldHeader(const QString &text, QWidget *content, bool open,
                       QWidget *parent)
    : QWidget(parent), m_text(text), m_content(content) {
  setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
  setFixedHeight(35);
  setCursor(Qt::PointingHandCursor);
  m_content->setVisible(open);
}

void FoldHeader::paintEvent(QPaintEvent *) {
  QPainter p(this);
  const QRect box = rect().adjusted(10, 0, -10, -5);
  Atrito::drawRaised(p, box,
                     underMouse() ? Atrito::hoverColor() : atritoLook().body);
  p.setPen(atritoLook().ink);
  p.setFont(Atrito::textFont(14));
  p.drawText(box.adjusted(11, 0, -26, 0), Qt::AlignVCenter | Qt::AlignLeft,
             m_text);
  Atrito::drawArrow(p, QPoint(box.right() - 14, box.center().y()),
                    !m_content->isHidden(), atritoLook().ink);
}

void FoldHeader::mousePressEvent(QMouseEvent *e) {
  if (e->button() != Qt::LeftButton) return;
  m_content->setVisible(m_content->isHidden());
  atritoSettings().setValue("sections/" + m_text.toLatin1().toHex(),
                            !m_content->isHidden());
  update();
}

//=============================================================================
// BrushPane
//-----------------------------------------------------------------------------

BrushPane::BrushPane(QWidget *parent)
    : QFrame(parent)
    , m_content(nullptr)
    , m_options(nullptr)
    , m_tool(nullptr)
    , m_group(nullptr)
    , m_myPaint(false)
    , m_refreshing(false) {
  setObjectName("BrushPane");
  QVBoxLayout *layout = new QVBoxLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);
  m_scrollArea = new QScrollArea(this);
  m_scrollArea->setObjectName("BrushScrollArea");
  m_scrollArea->setFrameShape(QFrame::NoFrame);
  m_scrollArea->setWidgetResizable(true);
  m_scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  layout->addWidget(m_scrollArea);
}

//-----------------------------------------------------------------------------

namespace {

class FavoriteBrushCommand final : public MenuItemHandler {
  int m_index;

public:
  FavoriteBrushCommand(const char *id, int index)
      : MenuItemHandler(id), m_index(index) {}
  void execute() override {
    for (QWidget *widget : QApplication::allWidgets()) {
      BrushPane *pane = qobject_cast<BrushPane *>(widget);
      if (!pane || !pane->isVisible()) continue;
      pane->chooseFavorite(m_index);
      return;
    }
  }
} favoriteBrush1(MI_FavoriteBrush1, 0), favoriteBrush2(MI_FavoriteBrush2, 1),
    favoriteBrush3(MI_FavoriteBrush3, 2);

}  // namespace

//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
// The panels of the tools that are not properties: camera, perspective, move

namespace {

// Small pictures to choose from, side by side
class PictureRow final : public QAbstractButton {
public:
  typedef std::function<void(QPainter &, const QRect &, int, const QColor &)>
      Draw;
  int m_count, m_pressed = -1;
  QStringList m_names;
  bool m_labels;
  std::function<int()> m_current;
  Draw m_draw;

  PictureRow(QWidget *parent, const QStringList &names, bool labels,
             std::function<int()> current, Draw draw)
      : QAbstractButton(parent)
      , m_count(names.size())
      , m_names(names)
      , m_labels(labels)
      , m_current(current)
      , m_draw(draw) {
    setFixedHeight(labels ? 62 : 44);
    setFocusPolicy(Qt::NoFocus);
    setMouseTracking(true);
  }

protected:
  QRect rectOf(int i) const {
    const double step = (width() + 6) / double(m_count);
    return QRect((int)(i * step), 0, (int)((i + 1) * step) - (int)(i * step) - 6,
                 height());
  }
  int at(const QPoint &pos) const {
    for (int i = 0; i < m_count; i++)
      if (rectOf(i).contains(pos)) return i;
    return -1;
  }
  void mousePressEvent(QMouseEvent *e) override {
    m_pressed = at(e->pos());
    QAbstractButton::mousePressEvent(e);
  }
  void mouseMoveEvent(QMouseEvent *e) override {
    const int i = at(e->pos());
    if (!m_labels) setToolTip(i < 0 ? QString() : m_names[i]);
    QAbstractButton::mouseMoveEvent(e);
  }
  void paintEvent(QPaintEvent *) override {
    QPainter p(this);
    const AtritoLook &look = atritoLook();
    const int current      = m_current();
    for (int i = 0; i < m_count; i++) {
      const QRect box = rectOf(i);
      const bool on   = i == current && isEnabled();
      p.fillRect(box, on ? QColor(Qt::black)
                     : Preferences::instance()->getIconTheme() ? look.outline
                                                               : look.off);
      p.fillRect(box.adjusted(1, 1, -1, -1), on ? look.active : look.well);
      const QRect picture = m_labels ? box.adjusted(0, 2, 0, -20) : box;
      p.save();
      p.setRenderHint(QPainter::Antialiasing);
      m_draw(p, picture, i,
             !isEnabled() ? look.off : on ? Atrito::Yellow : look.ink);
      p.restore();
      if (!m_labels) continue;
      p.setFont(Atrito::textFont(13));
      p.setPen(on ? QColor(Qt::white) : look.ink);
      p.drawText(QRect(box.x(), box.bottom() - 22, box.width(), 20),
                 Qt::AlignCenter, m_names[i]);
    }
  }
};

void drawEase(QPainter &p, const QRect &r, int kind, const QColor &color) {
  const QPointF a(r.x() + 10, r.bottom() - 10), b(r.right() - 9, r.y() + 10);
  const double lx = b.x() - a.x();
  QPainterPath path(a);
  static const double out[] = {0, 0.45, 0.75, 0.05}, in[] = {0, 0.45, 0.05, 0.75};
  if (kind == 0)
    path.lineTo(b);
  else
    path.cubicTo(QPointF(a.x() + lx * out[kind], a.y() - (kind == 3 ? 12 : 0)),
                 QPointF(b.x() - lx * in[kind], b.y() + (kind == 2 ? 12 : 0)),
                 b);
  p.setPen(QPen(color, 2.6));
  p.drawPath(path);
}

AtritoButton *addButton(QVBoxLayout *layout, const QString &text,
                        const QString &help, std::function<void()> run) {
  AtritoButton *button = new AtritoButton(text, layout->parentWidget());
  button->setToolTip(help);
  QObject::connect(button, &QAbstractButton::clicked, button, run);
  layout->addWidget(button);
  layout->addSpacing(5);
  return button;
}

QLabel *addLabel(QVBoxLayout *layout, const QString &text) {
  QLabel *label = new QLabel(text, layout->parentWidget());
  label->setFont(Atrito::textFont(14));
  label->setWordWrap(true);
  layout->addWidget(label);
  layout->addSpacing(5);
  return label;
}

// A line across the panel, in relief
class Groove final : public QWidget {
public:
  Groove(QWidget *parent) : QWidget(parent) { setFixedHeight(16); }

protected:
  void paintEvent(QPaintEvent *) override {
    QPainter p(this);
    p.fillRect(0, 7, width(), 1, atritoLook().shade);
    p.fillRect(0, 8, width(), 1, atritoLook().light);
  }
};

// The layers of the scene, and how far each one is
class DepthList final : public QWidget {
  struct Row {
    int m_col;
    QString m_name;
  };
  std::vector<Row> m_rows;
  static const int RowHeight = 30;

public:
  DepthList(QWidget *parent) : QWidget(parent) {}
  static QString depthName(int depth) {
    static const QString names[] = {
        QObject::tr("bem longe"), QObject::tr("longe"), QObject::tr("normal"),
        QObject::tr("perto"), QObject::tr("bem perto")};
    return names[qBound(0, depth + 2, 4)];
  }
  void refresh() {
    m_rows.clear();
    TXsheet *xsh = TApp::instance()->getCurrentXsheet()->getXsheet();
    for (int c = xsh->getColumnCount() - 1; c >= 0; c--) {
      TXshColumn *column = xsh->getColumn(c);
      if (!column || column->folderDepth() > 0 ||
          (!column->getLevelColumn() && !column->getFolderColumn()) ||
          (!column->getFolderColumn() && xsh->isColumnEmpty(c)))
        continue;
      m_rows.push_back({c, QString::fromStdString(
                               xsh->getStageObject(TStageObjectId::ColumnId(c))
                                   ->getName())});
    }
    setFixedHeight(std::max(1, (int)m_rows.size()) * RowHeight + 3);
    update();
  }

protected:
  void paintEvent(QPaintEvent *) override {
    QPainter p(this);
    const AtritoLook &look = atritoLook();
    Atrito::drawWell(p, rect());
    p.setFont(Atrito::textFont(14));
    p.setPen(look.ink);
    if (m_rows.empty())
      p.drawText(rect().adjusted(11, 0, 0, 0), Qt::AlignVCenter,
                 QObject::tr("Sem camadas ainda"));
    for (int i = 0; i < (int)m_rows.size(); i++) {
      const QRect row(2, 2 + i * RowHeight, width() - 3, RowHeight);
      if (i > 0) p.fillRect(row.x(), row.y(), row.width(), 1, look.line);
      const QString depth = depthName(AtritoCamera::depth(m_rows[i].m_col));
      const int w         = p.fontMetrics().horizontalAdvance(depth);
      p.drawText(row.adjusted(0, 0, -24, 0), Qt::AlignVCenter | Qt::AlignRight,
                 depth);
      Atrito::drawArrow(p, QPoint(row.right() - 12, row.center().y()), true,
                        look.ink);
      drawLayerPicture(p, QRect(row.x() + 8, row.y() + 6, 29, 19), m_rows[i].m_col);
      p.drawText(row.adjusted(46, 0, -w - 34, 0),
                 Qt::AlignVCenter | Qt::AlignLeft,
                 p.fontMetrics().elidedText(m_rows[i].m_name, Qt::ElideRight,
                                            row.width() - w - 83));
    }
  }
  void mousePressEvent(QMouseEvent *e) override {
    const int i = (e->pos().y() - 2) / RowHeight;
    if (i < 0 || i >= (int)m_rows.size()) return;
    const int col = m_rows[i].m_col;
    QMenu menu(this);
    for (int d = 2; d >= -2; d--) {
      QAction *action = menu.addAction(depthName(d));
      action->setData(d);
      action->setCheckable(true);
      action->setChecked(AtritoCamera::depth(col) == d);
    }
    QAction *action = menu.exec(
        mapToGlobal(QPoint(width() - 110, 2 + (i + 1) * RowHeight)));
    if (action) AtritoCamera::setDepth(col, action->data().toInt());
  }
};

// The vanishing points, and if the stroke goes to each one
class SnapList final : public QWidget {
  std::function<void()> m_changed;
  static const int RowHeight = 30;

public:
  SnapList(QWidget *parent, std::function<void()> changed)
      : QWidget(parent), m_changed(changed) {
    setFixedHeight(3 * RowHeight + 3);
    setToolTip(QObject::tr("Clique para o traço seguir, ou não, cada um"));
  }

protected:
  void paintEvent(QPaintEvent *) override {
    QPainter p(this);
    const AtritoLook &look               = atritoLook();
    const AtritoPerspective::Data &data = AtritoPerspective::instance()->data();
    const bool one                       = data.m_points == 1;
    const QString names[] = {one ? QObject::tr("Ponto de fuga")
                                 : QObject::tr("Esquerda"),
                             one ? QObject::tr("Horizonte")
                                 : QObject::tr("Direita"),
                             QObject::tr("Vertical")};
    const QColor colors[] = {QColor(0xd9, 0x8a, 0x8a),
                             one ? QColor(0x1a, 0x1a, 0x1a)
                                 : QColor(0x86, 0xa9, 0xd9),
                             QColor(0x8f, 0x8f, 0x8f)};
    Atrito::drawWell(p, rect());
    p.setFont(Atrito::textFont(14));
    for (int i = 0; i < 3; i++) {
      const QRect row(2, 2 + i * RowHeight, width() - 3, RowHeight);
      if (i > 0) p.fillRect(row.x(), row.y(), row.width(), 1, look.line);
      const QRect box(row.x() + 8, row.center().y() - 6, 14, 14);
      p.fillRect(box, Qt::black);
      p.fillRect(box.adjusted(1, 1, -1, -1), colors[i]);
      p.setPen(data.m_snaps[i] ? look.ink : look.off);
      p.drawText(row.adjusted(32, 0, 0, 0), Qt::AlignVCenter | Qt::AlignLeft,
                 names[i]);
      p.drawText(row.adjusted(0, 0, -9, 0), Qt::AlignVCenter | Qt::AlignRight,
                 data.m_snaps[i] ? QObject::tr("encaixa") : QObject::tr("livre"));
    }
  }
  void mousePressEvent(QMouseEvent *e) override {
    const int i = (e->pos().y() - 2) / RowHeight;
    if (i < 0 || i > 2) return;
    bool &snaps = AtritoPerspective::instance()->data().m_snaps[i];
    snaps       = !snaps;
    m_changed();
  }
};

int currentFrame() { return TApp::instance()->getCurrentFrame()->getFrame(); }

}  // namespace

//-----------------------------------------------------------------------------

void BrushPane::buildCamera(QWidget *content, QVBoxLayout *main) {
  QWidget *widget     = new QWidget(content);
  QVBoxLayout *layout = new QVBoxLayout(widget);
  layout->setContentsMargins(10, 0, 10, 2);
  layout->setSpacing(0);
  main->addWidget(widget);

  auto dots = []() {
    TCamera *camera =
        TApp::instance()->getCurrentScene()->getScene()->getCurrentCamera();
    return std::max(1.0, camera->getDpi().x);
  };
  auto change = [](std::function<void(AtritoCamera::Position &)> edit) {
    AtritoCamera::Position position = AtritoCamera::position(currentFrame());
    edit(position);
    AtritoCamera::setPosition(currentFrame(), position);
  };
  addPair(layout, tr("Posição X"), tr("Posição Y"),
          [=]() {
            return std::floor(
                AtritoCamera::position(currentFrame()).m_x * dots() + 0.5);
          },
          [=](double v) {
            change([=](AtritoCamera::Position &p) { p.m_x = v / dots(); });
          },
          [=]() {
            return std::floor(
                -AtritoCamera::position(currentFrame()).m_y * dots() + 0.5);
          },
          [=](double v) {
            change([=](AtritoCamera::Position &p) { p.m_y = -v / dots(); });
          });
  addSlider(layout, tr("Aproximar"), 25, 400, true, false,
            [=]() {
              return std::floor(
                  AtritoCamera::position(currentFrame()).m_zoom * 100 + 0.5);
            },
            [=](double v) {
              change([=](AtritoCamera::Position &p) { p.m_zoom = v / 100; });
            },
            " %");
  addSlider(layout, tr("Girar"), -180, 180, true, false,
            [=]() {
              return std::floor(
                  AtritoCamera::position(currentFrame()).m_angle + 0.5);
            },
            [=](double v) {
              change([=](AtritoCamera::Position &p) { p.m_angle = v; });
            },
            "°");

  const QStringList eases = {tr("Constante"), tr("Suave"), tr("Começa devagar"),
                             tr("Termina devagar")};
  QHBoxLayout *easeLine   = new QHBoxLayout;
  QLabel *easeLabel       = new QLabel(tr("Movimento"), widget),
         *easeName        = new QLabel(widget);
  easeLabel->setFont(Atrito::textFont(14));
  easeName->setFont(Atrito::textFont(14));
  easeLine->addWidget(easeLabel, 1);
  easeLine->addWidget(easeName);
  layout->addLayout(easeLine);
  layout->addSpacing(5);
  PictureRow *ease = new PictureRow(
      widget, eases, false, []() { return (int)AtritoCamera::ease(currentFrame()); }, drawEase);
  layout->addWidget(ease);
  layout->addSpacing(10);
  connect(ease, &QAbstractButton::clicked, this, [ease]() {
    if (ease->m_pressed >= 0)
      AtritoCamera::setEase(currentFrame(),
                            (AtritoCamera::Ease)ease->m_pressed);
  });
  m_refreshers.push_back([=]() {
    ease->update();
    easeName->setText(eases[(int)AtritoCamera::ease(currentFrame())]);
  });

  addButton(layout, tr("Marcar posição aqui"),
            tr("A câmera passa por aqui neste quadro. Mover a câmera já marca "
               "sozinho."),
            []() { AtritoCamera::addKey(currentFrame()); });
  addButton(layout, tr("Segurar parada"),
            tr("Da última posição marcada até este quadro, a câmera não se "
               "mexe."),
            []() { AtritoCamera::holdUntil(currentFrame()); });
  addButton(layout, tr("Enquadrar a camada"),
            tr("Põe na moldura o que a camada ou a pasta atual mostra neste "
               "quadro."),
            []() { AtritoCamera::frameLayer(currentFrame()); });
  layout->addWidget(new Groove(widget));

  static int impactLength = 10;
  AtritoCheck *impact = new AtritoCheck(tr("Só um impacto, a partir daqui"), widget);
  addSlider(layout, tr("Tremida"), 0, 100, true, false,
            []() { return AtritoCamera::shake(); },
            [impact](double v) {
              AtritoCamera::setShake(v, currentFrame(),
                                     impact->isChecked() ? impactLength : 0);
            });
  impact->setToolTip(tr("Treme forte e para em %1 quadros. Desligado, treme na "
                        "cena toda, como câmera na mão.")
                         .arg(impactLength));
  layout->addWidget(impact);
  layout->addSpacing(8);
  connect(impact, &QAbstractButton::clicked, this, [impact]() {
    if (AtritoCamera::shake() > 0)
      AtritoCamera::setShake(AtritoCamera::shake(), currentFrame(),
                             impact->isChecked() ? impactLength : 0);
  });
  m_refreshers.push_back([impact]() {
    if (AtritoCamera::shake() > 0)
      impact->setChecked(AtritoCamera::isShakeImpact());
  });

  addLabel(layout, tr("Profundidade"))
      ->setToolTip(tr("O que está longe anda menos quando a câmera se move, e o "
                      "que está perto anda mais."));
  DepthList *depths = new DepthList(widget);
  layout->addWidget(depths);
  m_refreshers.push_back([depths]() { depths->refresh(); });
}

//-----------------------------------------------------------------------------

// Where the rectangles and the ellipses are drawn
void BrushPane::planeChoice(QVBoxLayout *layout,
                            std::function<bool(AtritoPerspective *)> isUseful) {
  AtritoPerspective *model = AtritoPerspective::instance();
  if (!isUseful(model)) return;
  addLabel(layout, tr("Retângulos e elipses"));
  AtritoChoice *plane = new AtritoChoice(QString(), layout->parentWidget());
  layout->addWidget(plane);
  layout->addSpacing(10);
  auto planeName = [model](int i) {
    const std::vector<std::string> all = model->planeNames();
    return QString::fromStdString(all[qBound(0, i, (int)all.size() - 1)]);
  };
  connect(plane, &QAbstractButton::clicked, this, [=]() {
    QMenu menu(plane);
    for (int i = 0; i < (int)model->planeNames().size(); i++) {
      QAction *action = menu.addAction(planeName(i));
      action->setData(i);
      action->setCheckable(true);
      action->setChecked(i == model->data().m_plane);
    }
    menu.setMinimumWidth(plane->width());
    QAction *action = menu.exec(plane->mapToGlobal(QPoint(0, plane->height())));
    if (!action) return;
    model->data().m_plane = action->data().toInt();
    TApp::instance()->getCurrentScene()->setDirtyFlag(true);
    toolHandle()->notifyToolChanged();
  });
  m_refreshers.push_back([=]() {
    plane->setText(planeName(model->data().m_plane));
    plane->update();
  });
}

//-----------------------------------------------------------------------------

void BrushPane::buildPerspective(QWidget *content, QVBoxLayout *main) {
  QWidget *widget     = new QWidget(content);
  QVBoxLayout *layout = new QVBoxLayout(widget);
  layout->setContentsMargins(10, 0, 10, 2);
  layout->setSpacing(0);
  main->addWidget(widget);
  AtritoPerspective *model = AtritoPerspective::instance();
  auto changed             = []() {
    TApp::instance()->getCurrentScene()->setDirtyFlag(true);
    TApp::instance()->getCurrentScene()->notifySceneChanged();
    toolHandle()->notifyToolChanged();
    if (SceneViewer *viewer = TApp::instance()->getActiveViewer())
      viewer->invalidateAll();
  };

  PictureRow *points = new PictureRow(
      widget, {tr("1 ponto"), tr("2 pontos"), tr("3 pontos")}, true,
      [model]() { return model->data().m_points - 1; },
      [](QPainter &p, const QRect &r, int i, const QColor &color) {
        p.setPen(QPen(color, 1.8));
        const QPointF c = QRectF(r).center() + QPointF(0, 1);
        auto l          = [&](double x0, double y0, double x1, double y1) {
          p.drawLine(c + QPointF(x0, y0), c + QPointF(x1, y1));
        };
        if (i == 0) {
          for (double x : {-19.0, 19.0})
            for (double y : {-13.0, 13.0}) l(0, 0, x, y);
          l(-21, 0, 21, 0);
        } else if (i == 1) {
          l(0, -12, 0, 12);
          for (double s : {-1.0, 1.0}) {
            l(0, -12, 20 * s, 0);
            l(0, 12, 20 * s, 0);
          }
          l(-21, 0, 21, 0);
        } else {
          l(0, -13, 0, 14);
          for (double s : {-1.0, 1.0}) {
            l(0, -13, 20 * s, -6);
            l(20 * s, -6, 4 * s, 14);
          }
          l(-21, -6, 21, -6);
          l(-4, 14, 4, 14);
        }
      });
  layout->addWidget(points);
  layout->addSpacing(8);
  connect(points, &QAbstractButton::clicked, this, [=]() {
    if (points->m_pressed < 0) return;
    model->setPoints(points->m_pressed + 1);
    changed();
    m_tool = nullptr;
    QMetaObject::invokeMethod(this, "onToolSwitched", Qt::QueuedConnection);
  });
  m_refreshers.push_back([points]() { points->update(); });

  auto commandCheck = [&](const char *command, const QString &text) {
    AtritoCheck *box = new AtritoCheck(text, widget);
    layout->addWidget(box);
    QAction *action = CommandManager::instance()->getAction(command);
    auto refresh    = [box, action]() { box->setChecked(action->isChecked()); };
    refresh();
    connect(action, &QAction::toggled, box, refresh);
    connect(box, &QAbstractButton::clicked, box, [=]() {
      action->trigger();
      refresh();
      changed();
    });
  };
  commandCheck(MI_PerspectiveGuides, tr("Mostrar as guias"));
  auto flagCheck = [&](const QString &text, bool AtritoPerspective::Data::*flag) {
    AtritoCheck *box = new AtritoCheck(text, widget);
    layout->addWidget(box);
    connect(box, &QAbstractButton::clicked, this, [=]() {
      model->data().*flag = box->isChecked();
      changed();
    });
    m_refreshers.push_back([=]() { box->setChecked(model->data().*flag); });
  };
  flagCheck(tr("Encaixar o traço à mão livre"),
            &AtritoPerspective::Data::m_strokes);
  flagCheck(tr("Encaixar as formas"), &AtritoPerspective::Data::m_shapes);
  AtritoCheck *locked =
      new AtritoCheck(tr("Prender os pontos no horizonte"), widget);
  layout->addWidget(locked);
  layout->addSpacing(8);
  connect(locked, &QAbstractButton::clicked, this, [=]() {
    model->data().m_locked = locked->isChecked();
    changed();
  });
  m_refreshers.push_back(
      [=]() { locked->setChecked(model->data().m_locked); });

  addLabel(layout, tr("Pontos de fuga"));
  SnapList *snaps = new SnapList(widget, changed);
  layout->addWidget(snaps);
  layout->addSpacing(10);
  m_refreshers.push_back([snaps]() { snaps->update(); });

  planeChoice(layout, [](AtritoPerspective *) { return true; });

  addSlider(layout, tr("Quantidade de linhas"), 4, 60, true, false,
            [=]() { return (double)model->data().m_lines; },
            [=](double v) {
              model->data().m_lines = (int)v;
              changed();
            });
  addSlider(layout, tr("Força das guias"), 5, 100, true, false,
            [=]() { return (double)model->data().m_opacity; },
            [=](double v) {
              model->data().m_opacity = (int)v;
              changed();
            });
  addButton(layout, tr("Deixar o horizonte reto"), QString(), [=]() {
    model->levelHorizon();
    changed();
  });
  addButton(layout, tr("Achar pelo desenho"),
            tr("Risque, por cima do desenho, duas linhas que deveriam se "
               "encontrar no mesmo ponto. Faça isso para cada ponto de fuga."),
            [=]() {
              if (m_tool) m_tool->onPropertyChanged("find");
              changed();
            });
  layout->addSpacing(5);
  addLabel(layout, tr("Guardadas"));
  AtritoChoice *saved = new AtritoChoice(tr("Escolher ou guardar..."), widget);
  layout->addWidget(saved);
  connect(saved, &QAbstractButton::clicked, this, [=]() {
    QSettings &settings = atritoSettings();
    settings.beginGroup("perspectives");
    const QStringList keys = settings.childKeys();
    settings.endGroup();
    QMenu menu(saved);
    for (const QString &key : keys) {
      QAction *action = menu.addAction(QString::fromUtf8(
          QByteArray::fromHex(key.toLatin1())));
      action->setData(key);
    }
    if (!keys.isEmpty()) menu.addSeparator();
    QAction *keep   = menu.addAction(tr("Guardar esta..."));
    QMenu *removing = menu.addMenu(tr("Apagar"));
    removing->setEnabled(!keys.isEmpty());
    for (const QString &key : keys) {
      QAction *action = removing->addAction(
          QString::fromUtf8(QByteArray::fromHex(key.toLatin1())));
      action->setData("-" + key);
    }
    menu.setMinimumWidth(saved->width());
    QAction *action = menu.exec(saved->mapToGlobal(QPoint(0, saved->height())));
    if (!action) return;
    if (action == keep) {
      bool ok            = false;
      const QString name = QInputDialog::getText(
          this, tr("Guardar perspectiva"), tr("Nome:"), QLineEdit::Normal,
          tr("Rua"), &ok);
      if (ok && !name.trimmed().isEmpty())
        settings.setValue(
            "perspectives/" + QString(name.trimmed().toUtf8().toHex()),
            QString::fromStdString(model->toString()));
      return;
    }
    const QString key = action->data().toString();
    if (key.startsWith('-')) {
      settings.remove("perspectives/" + key.mid(1));
      return;
    }
    model->fromString(
        settings.value("perspectives/" + key).toString().toStdString());
    changed();
    m_tool = nullptr;
    QMetaObject::invokeMethod(this, "onToolSwitched", Qt::QueuedConnection);
  });
}

//-----------------------------------------------------------------------------

void BrushPane::buildMove(QWidget *content, QVBoxLayout *main) {
  QWidget *widget     = new QWidget(content);
  QVBoxLayout *layout = new QVBoxLayout(widget);
  layout->setContentsMargins(10, 0, 10, 2);
  layout->setSpacing(0);
  main->addWidget(widget);

  addLabel(layout, tr("O que se move"));
  AtritoButton *whole = new AtritoButton(tr("A pasta"), widget),
               *layer = new AtritoButton(tr("Só a camada"), widget);
  QHBoxLayout *line   = new QHBoxLayout;
  line->setSpacing(4);
  for (AtritoButton *button : {whole, layer}) {
    button->setCheckable(true);
    line->addWidget(button, 1);
  }
  layout->addLayout(line);
  layout->addSpacing(12);
  connect(whole, &QAbstractButton::clicked, this,
          []() { AnimationFolder::setMovesWhole(true); });
  connect(layer, &QAbstractButton::clicked, this,
          []() { AnimationFolder::setMovesWhole(false); });
  m_refreshers.push_back([=]() {
    whole->setChecked(AnimationFolder::movesWhole());
    layer->setChecked(!AnimationFolder::movesWhole());
  });

  typedef TStageObject::Channel Channel;
  auto object = []() -> TStageObject * {
    TXsheet *xsh = TApp::instance()->getCurrentXsheet()->getXsheet();
    const TStageObjectId id =
        TApp::instance()->getCurrentObject()->getObjectId();
    return id == TStageObjectId::NoneId || id.isCamera()
               ? nullptr
               : xsh->getStageObject(id);
  };
  auto get = [=](Channel channel) {
    TStageObject *o = object();
    return o ? o->getParam(channel, currentFrame())
             : channel == TStageObject::T_Scale ? 1.0 : 0.0;
  };
  auto set = [=](Channel channel, double value) {
    TStageObject *o = object();
    if (!o) return;
    AtritoCamera::setMove(o->getId(), currentFrame(), channel, value);
  };
  const double dots = std::max(
      1.0, TApp::instance()->getCurrentScene()->getScene()
               ->getCurrentCamera()->getDpi().x);
  addPair(layout, tr("Posição X"), tr("Posição Y"),
          [=]() { return std::floor(get(TStageObject::T_X) * dots + 0.5); },
          [=](double v) { set(TStageObject::T_X, v / dots); },
          [=]() { return std::floor(-get(TStageObject::T_Y) * dots + 0.5); },
          [=](double v) { set(TStageObject::T_Y, -v / dots); });
  addSlider(layout, tr("Tamanho"), 5, 400, true, false,
            [=]() { return std::floor(get(TStageObject::T_Scale) * 100 + 0.5); },
            [=](double v) { set(TStageObject::T_Scale, v / 100); },
            " %");
  addSlider(layout, tr("Girar"), -180, 180, true, false,
            [=]() { return std::floor(get(TStageObject::T_Angle) + 0.5); },
            [=](double v) { set(TStageObject::T_Angle, v); },
            "°");
  addButton(layout, tr("Marcar posição aqui"),
            tr("Cria um quadro-chave. Mover já marca sozinho."), [=]() {
              TStageObject *o = object();
              if (!o || o->isFullKeyframe(currentFrame())) return;
              AtritoCamera::setMove(
                  o->getId(), currentFrame(), TStageObject::T_X,
                  o->getParam(TStageObject::T_X, currentFrame()));
            });
  addButton(layout, tr("Voltar ao lugar"),
            tr("Neste quadro, volta para a posição, o tamanho e o ângulo de "
               "origem."),
            [=]() {
              TUndoManager::manager()->beginBlock();
              set(TStageObject::T_X, 0);
              set(TStageObject::T_Y, 0);
              set(TStageObject::T_Scale, 1);
              set(TStageObject::T_Angle, 0);
              TUndoManager::manager()->endBlock();
            });
  layout->addSpacing(4);
  addLabel(layout, tr("Cada mudança vira um quadro-chave. Com duas posições "
                      "marcadas, o movimento entre elas sai sozinho."));
}

//-----------------------------------------------------------------------------

bool BrushPane::hasOptions(TTool *tool) {
  if (!tool) return false;
  static const std::set<std::string> others = {
      T_Edit,    T_Selection, T_Skeleton,        T_Plastic, T_Hook,
      T_Tracker, T_Ruler,     T_PerspectiveGrid, T_Symmetry, T_Type,
      T_RGBPicker};
  if (tool->getName() == T_Camera || tool->getName() == T_Perspective ||
      tool->getName() == T_Move)
    return true;
  if (others.count(tool->getName())) return false;
  return true;
}

//-----------------------------------------------------------------------------

QString BrushPane::toolName(TTool *tool) {
  static const QHash<QString, QString> names = {
      {T_Brush, tr("Pincel")},
      {T_Geometric, tr("Formas")},
      {T_Type, tr("Texto")},
      {T_Eraser, tr("Borracha")},
      {T_Selection, tr("Seleção")},
      {T_Fill, tr("Balde")},
      {T_PaintBrush, tr("Pincel de cor")},
      {T_Tape, tr("Fechar frestas")},
      {T_StylePicker, tr("Pegar cor")},
      {T_RGBPicker, tr("Pegar cor")},
      {T_ControlPointEditor, tr("Pontos")},
      {T_Pinch, tr("Puxar")},
      {T_Pump, tr("Espessura")},
      {T_Magnet, tr("Ímã")},
      {T_Bender, tr("Dobrar")},
      {T_Iron, tr("Alisar")},
      {T_Cutter, tr("Cortar")},
      {T_Edit, tr("Mover e girar")},
      {T_Move, tr("Mover e girar")},
      {T_Camera, tr("Câmera")},
      {T_Skeleton, tr("Esqueleto")},
      {T_Plastic, tr("Malha")},
      {T_Hook, tr("Ganchos")},
      {T_Tracker, tr("Rastrear")},
      {T_Finger, tr("Borrar")},
      {T_PerspectiveGrid, tr("Perspectiva")},
      {T_Perspective, tr("Perspectiva")},
      {T_Symmetry, tr("Simetria")},
      {T_Ruler, tr("Régua")},
      {T_Zoom, tr("Lupa")},
      {T_Rotate, tr("Girar tela")},
      {T_Hand, tr("Mão")},
  };
  return tool ? names.value(QString::fromStdString(tool->getName()),
                            tr("Ferramenta"))
              : tr("Pincel");
}

//-----------------------------------------------------------------------------

void BrushPane::installBrushes() {
  struct Brush {
    const char *m_name;
    double m_min, m_max;
    int m_smooth, m_hardness;
  };
  const Brush brushes[] = {{"Nanquim", 1, 5, 12, 100},
                           {"Lapis", 1, 2, 4, 70},
                           {"Marcador", 12, 14, 8, 100},
                           {"Pincel seco", 16, 30, 8, 100}};
  for (const char *file :
       {"brush_smartraster.txt", "brush_raster.txt", "brush_vector.txt"}) {
    const TFilePath path = ToonzFolder::getMyModuleDir() + file;
    if (TSystem::doesExistFileOrLevel(path)) continue;
    TSystem::touchParentDir(path);
    QFile out(path.getQString());
    if (!out.open(QIODevice::WriteOnly | QIODevice::Text)) continue;
    QString text = "<version>\n  1 19 \n</version>\n<brushes>\n";
    const bool vector = QString(file).contains("vector");
    for (const Brush &brush : brushes) {
      text += QString("  <brush>\n    <Name>\n      %1 \n    </Name>\n"
                      "    <Thickness>\n      %2 %3 \n    </Thickness>\n"
                      "    <Smooth>\n      %4 \n    </Smooth>\n")
                  .arg(QString(brush.m_name).contains(' ')
                           ? QString("\"%1\"").arg(brush.m_name)
                           : QString(brush.m_name))
                  .arg(brush.m_min)
                  .arg(brush.m_max)
                  .arg(brush.m_smooth);
      if (vector)
        text += "    <Accuracy>\n      20 \n    </Accuracy>\n"
                "    <Break_Sharp_Angles>\n      1 \n    </Break_Sharp_Angles>\n"
                "    <Pressure_Sensitivity>\n      1 \n"
                "    </Pressure_Sensitivity>\n"
                "    <Cap>\n      1 \n    </Cap>\n    <Join>\n      1 \n"
                "    </Join>\n    <Miter>\n      4 \n    </Miter>\n";
      else
        text += QString("    <Hardness>\n      %1 \n    </Hardness>\n"
                        "    <Opacity>\n      %2 100 \n    </Opacity>\n"
                        "    <Pressure_Sensitivity>\n      1 \n"
                        "    </Pressure_Sensitivity>\n")
                    .arg(brush.m_hardness)
                    .arg(QString(brush.m_name) == "Lapis" ? 40 : 100);
      if (!vector && QString(brush.m_name) == "Pincel seco")
        text += "    <Brush_Tip_AutoRotate>\n      1 \n"
                "    </Brush_Tip_AutoRotate>\n    <Brush_Tip_Id>\n      "
                "\"" + QString::fromStdString(TTextureStyle::staticBrushIdName(
                    L"Atrito/Cerdas.png")) + "\" \n    </Brush_Tip_Id>\n";
      text += "  </brush>\n";
    }
    text += "</brushes>\n";
    out.write(text.toLatin1());
  }
}

//-----------------------------------------------------------------------------

void BrushPane::showEvent(QShowEvent *) {
  connect(toolHandle(), SIGNAL(toolSwitched()), this, SLOT(onToolSwitched()));
  connect(toolHandle(), SIGNAL(toolChanged()), this, SLOT(refresh()));
  // the position of the camera and of the layers
  TApp *app = TApp::instance();
  connect(app->getCurrentFrame(), SIGNAL(frameSwitched()), this,
          SLOT(refreshPosition()));
  connect(app->getCurrentObject(), SIGNAL(objectSwitched()), this,
          SLOT(refreshPosition()));
  connect(app->getCurrentObject(), SIGNAL(objectChanged(bool)), this,
          SLOT(refreshPosition()));
  connect(app->getCurrentXsheet(), SIGNAL(xsheetChanged()), this,
          SLOT(refreshPosition()));
  connect(paletteHandle(), SIGNAL(colorStyleSwitched()), this,
          SLOT(onToolSwitched()));
  connect(paletteHandle(), SIGNAL(paletteSwitched()), this,
          SLOT(onToolSwitched()));
  // without opening it, the hidden bar does not follow the tool
  onToolSwitched();
}

void BrushPane::hideEvent(QHideEvent *) {
  disconnect(toolHandle(), nullptr, this, nullptr);
  disconnect(paletteHandle(), nullptr, this, nullptr);
  disconnect(TApp::instance()->getCurrentFrame(), nullptr, this, nullptr);
  disconnect(TApp::instance()->getCurrentObject(), nullptr, this, nullptr);
  disconnect(TApp::instance()->getCurrentXsheet(), nullptr, this, nullptr);
}

void BrushPane::refreshPosition() {
  const std::string id = m_tool ? m_tool->getName() : std::string();
  if ((id == T_Camera || id == T_Move) &&
      !TApp::instance()->getCurrentFrame()->isPlaying())
    refresh();
}

//-----------------------------------------------------------------------------

void BrushPane::onToolSwitched() {
  TTool *tool           = toolHandle()->getTool();
  TPropertyGroup *group = tool ? tool->getProperties(0) : nullptr;
  const bool myPaint =
      dynamic_cast<TMyPaintBrushStyle *>(paletteHandle()->getStyle()) != 0;
  if (m_content && tool == m_tool && group == m_group &&
      myPaint == m_myPaint) {
    refresh();
    return;
  }
  m_tool    = tool;
  m_group   = group;
  m_myPaint = myPaint;
  build();
}

//-----------------------------------------------------------------------------

void BrushPane::refresh() {
  if (m_refreshing) return;
  m_refreshing = true;
  for (auto &refresher : m_refreshers) refresher();
  m_refreshing = false;
}

//-----------------------------------------------------------------------------

void BrushPane::changed(TProperty *property) {
  if (!m_tool) return;
  m_tool->onPropertyChanged(property->getName());
  toolHandle()->notifyToolChanged();
}

//-----------------------------------------------------------------------------

QString BrushPane::brushKind() const {
  if (!m_tool) return QString();
  const int type = m_tool->getTargetType();
  return type & TTool::Vectors      ? "vector"
         : type & TTool::ToonzImage ? "toonzraster"
                                    : "raster";
}

QStringList BrushPane::favorites(const QStringList &all) const {
  const QString key = "favorites/" + brushKind();
  QStringList chosen =
      atritoSettings().contains(key)
          ? atritoSettings().value(key).toStringList()
          : QStringList({"Nanquim", "Lapis", "Marcador", "Pincel seco"});
  QStringList result;
  for (const QString &id : chosen)
    if (all.contains(id)) result << id;
  return result;
}

//-----------------------------------------------------------------------------

void BrushPane::choosePreset(const QString &id) {
  TEnumProperty *preset =
      m_group ? dynamic_cast<TEnumProperty *>(m_group->getProperty("Preset:"))
              : nullptr;
  if (!preset || !preset->isValue(id.toStdWString())) return;
  atritoSettings().setValue("last/" + brushKind(), id);
  preset->setValue(id.toStdWString());
  changed(preset);
}

void BrushPane::chooseFavorite(int index) {
  if (!m_tool || m_tool->getName() != T_Brush)
    CommandManager::instance()->execute(T_Brush);
  onToolSwitched();
  TEnumProperty *preset =
      m_group ? dynamic_cast<TEnumProperty *>(m_group->getProperty("Preset:"))
              : nullptr;
  if (!preset) return;
  QStringList all;
  for (const std::wstring &value : preset->getRange())
    all << QString::fromStdWString(value);
  const QStringList chosen = favorites(all);
  if (index < chosen.size()) choosePreset(chosen[index]);
}

//-----------------------------------------------------------------------------

void BrushPane::presetMenu(const QString &id, const QPoint &globalPos) {
  TEnumProperty *preset =
      dynamic_cast<TEnumProperty *>(m_group->getProperty("Preset:"));
  if (!preset) return;
  QStringList all;
  for (const std::wstring &value : preset->getRange())
    all << QString::fromStdWString(value);
  QStringList chosen = favorites(all);

  QMenu menu(this);
  const bool isFavorite = chosen.contains(id);
  QAction *favorite = menu.addAction(isFavorite ? tr("Tirar dos favoritos")
                                                : tr("Pôr nos favoritos"));
  QAction *first = isFavorite ? menu.addAction(tr("Subir")) : nullptr;
  if (first) first->setEnabled(chosen.indexOf(id) > 0);
  menu.addSeparator();
  QAction *remove = menu.addAction(tr("Apagar este pincel..."));
  QAction *action = menu.exec(globalPos);
  if (!action) return;
  if (action == remove) {
    choosePreset(id);
    openDialog("removePreset", this);
  } else {
    if (action == favorite) {
      if (isFavorite)
        chosen.removeAll(id);
      else
        chosen << id;
    } else if (action == first) {
      const int i = chosen.indexOf(id);
      chosen.move(i, i - 1);
    }
    atritoSettings().setValue("favorites/" + brushKind(), chosen);
  }
  m_tool = nullptr;
  onToolSwitched();
}

//-----------------------------------------------------------------------------
// The dialogs are the ones of the option bar

void BrushPane::openDialog(const char *which, QWidget *from) {
  if (!m_options) {
    m_options = new ToolOptions;
    m_options->setParent(this);
    m_options->hide();
  }
  QMetaObject::invokeMethod(m_options, "onToolSwitched");
  QWidget *panel = m_options->getPanel();
  if (!panel) return;
  for (QAbstractButton *button : panel->findChildren<QAbstractButton *>()) {
    if (button->property("atrito").toString() != which) continue;
    button->click();
    if (QWidget *popup = QApplication::activePopupWidget())
      popup->move(from->mapToGlobal(QPoint(0, from->height())));
    break;
  }
  refresh();
}

//-----------------------------------------------------------------------------

void BrushPane::addSlider(QVBoxLayout *layout, const QString &text, double min,
                          double max, bool integer, bool curved,
                          std::function<double()> get,
                          std::function<void(double)> set,
                          const QString &suffix) {
  QWidget *parent = layout->parentWidget();
  QLabel *label   = new QLabel(text, parent);
  label->setFont(Atrito::textFont(14));
  AtritoSlider *slider = new AtritoSlider(parent);
  slider->setRange(0, 1000);
  NumberField *field = new NumberField(parent);
  field->setObjectName("AtritoValue");  // only looks like a field when used
  field->setButtonSymbols(QAbstractSpinBox::NoButtons);
  field->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
  field->setFont(Atrito::textFont(14));
  field->setRange(min, max);
  field->setDecimals(integer ? 0 : 1);
  field->setSuffix(suffix);
  field->setFixedSize(suffix.isEmpty() ? 54 : 66, 22);
  field->setKeyboardTracking(false);

  QHBoxLayout *line = new QHBoxLayout;
  line->setSpacing(6);
  label->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
  label->setToolTip(text);
  line->addWidget(label, 1);
  line->addWidget(field);
  layout->addLayout(line);
  layout->addSpacing(3);
  layout->addWidget(slider);
  layout->addSpacing(9);

  // small sizes are used the most, so they take most of the slider
  // and the field still takes the largest ones
  const double power = curved ? 2.5 : 1.0;
  const double top   = curved ? std::min(max, 200.0) : max;
  auto toSlider      = [=](double value) {
    return (int)(1000 * std::pow((std::min(value, top) - min) / (top - min),
                                 1 / power) + 0.5);
  };
  auto fromSlider = [=](int position) {
    const double value =
        min + (top - min) * std::pow(position / 1000.0, power);
    return integer || value >= 10 ? std::floor(value + 0.5)
                                  : std::floor(value * 10 + 0.5) / 10;
  };
  m_refreshers.push_back([=]() {
    const double value = get();
    if (!slider->isSliderDown()) {
      slider->setValue(toSlider(value));
      slider->update();
    }
    if (!field->hasFocus() || field->value() != value) field->setValue(value);
  });
  // dragging is only one change in the history
  if (m_tool && (m_tool->getName() == T_Camera || m_tool->getName() == T_Move)) {
    connect(slider, &QAbstractSlider::sliderPressed, this,
            []() { TUndoManager::manager()->beginBlock(); });
    connect(slider, &QAbstractSlider::sliderReleased, this,
            []() { TUndoManager::manager()->endBlock(); });
  }
  connect(slider, &QAbstractSlider::sliderMoved, this, [=](int position) {
    if (m_refreshing) return;
    set(fromSlider(position));
  });
  connect(field, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this,
          [=](double value) {
            if (m_refreshing) return;
            set(value);
            field->clearFocus();
          });
}

//-----------------------------------------------------------------------------

void BrushPane::addPair(QVBoxLayout *layout, const QString &nameA,
                        const QString &nameB, std::function<double()> getA,
                        std::function<void(double)> setA,
                        std::function<double()> getB,
                        std::function<void(double)> setB) {
  QWidget *parent   = layout->parentWidget();
  QGridLayout *grid = new QGridLayout;
  grid->setHorizontalSpacing(8);
  grid->setVerticalSpacing(5);
  const QString names[]                = {nameA, nameB};
  std::function<double()> gets[]       = {getA, getB};
  std::function<void(double)> sets[]   = {setA, setB};
  for (int i = 0; i < 2; i++) {
    QLabel *label = new QLabel(names[i], parent);
    label->setFont(Atrito::textFont(14));
    NumberField *field = new NumberField(parent);
    field->setObjectName("AtritoField");
    field->setButtonSymbols(QAbstractSpinBox::NoButtons);
    field->setFont(Atrito::textFont(14));
    field->setRange(-100000, 100000);
    field->setDecimals(0);
    field->setFixedHeight(28);
    field->setKeyboardTracking(false);
    grid->addWidget(label, 0, i);
    grid->addWidget(field, 1, i);
    grid->setColumnStretch(i, 1);
    std::function<double()> get     = gets[i];
    std::function<void(double)> set = sets[i];
    m_refreshers.push_back([=]() {
      const double value = get();
      if (!field->hasFocus() || field->value() != value) field->setValue(value);
    });
    connect(field, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this,
            [=](double value) {
              if (m_refreshing) return;
              set(value);
              field->clearFocus();
            });
  }
  layout->addLayout(grid);
  layout->addSpacing(10);
}

//-----------------------------------------------------------------------------

void BrushPane::addProperty(QVBoxLayout *layout, TProperty *property,
                            bool minimum) {
  if (!property) return;
  const QString name = plainName(property);
  QWidget *parent    = layout->parentWidget();
  if (TDoublePairProperty *pair = dynamic_cast<TDoublePairProperty *>(property)) {
    const TDoublePairProperty::Range range = pair->getRange();
    addSlider(
        layout, minimum ? tr("%1 com a caneta leve").arg(name) : name,
        range.first, range.second, false, range.second > 200,
        [=]() {
          return minimum ? pair->getValue().first : pair->getValue().second;
        },
        [=](double value) {
          TDoublePairProperty::Value v = pair->getValue();
          if (minimum) {
            v.first  = value;
            v.second = std::max(v.second, value);
          } else {
            v.second = value;
            v.first  = std::min(v.first, value);
          }
          pair->setValue(v);
          changed(pair);
        });
  } else if (TIntPairProperty *pair =
                 dynamic_cast<TIntPairProperty *>(property)) {
    const TIntPairProperty::Range range = pair->getRange();
    addSlider(
        layout, minimum ? tr("%1 com a caneta leve").arg(name) : name,
        range.first, range.second, true, range.second > 200,
        [=]() {
          return minimum ? pair->getValue().first : pair->getValue().second;
        },
        [=](double value) {
          TIntPairProperty::Value v = pair->getValue();
          if (minimum) {
            v.first  = (int)value;
            v.second = std::max(v.second, (int)value);
          } else {
            v.second = (int)value;
            v.first  = std::min(v.first, (int)value);
          }
          pair->setValue(v);
          changed(pair);
        });
  } else if (TDoubleProperty *number =
                 dynamic_cast<TDoubleProperty *>(property)) {
    const TDoubleProperty::Range range = number->getRange();
    addSlider(
        layout, name, range.first, range.second, range.second >= 50,
        range.second > 200, [=]() { return number->getValue(); },
        [=](double value) {
          number->setValue(value);
          changed(number);
        });
  } else if (TIntProperty *number = dynamic_cast<TIntProperty *>(property)) {
    const TIntProperty::Range range = number->getRange();
    addSlider(
        layout, name, range.first, range.second, true, range.second > 200,
        [=]() { return (double)number->getValue(); },
        [=](double value) {
          number->setValue((int)value);
          changed(number);
        });
  } else if (TBoolProperty *flag = dynamic_cast<TBoolProperty *>(property)) {
    AtritoCheck *box = new AtritoCheck(name, parent);
    layout->addWidget(box);
    layout->addSpacing(3);
    m_refreshers.push_back([=]() { box->setChecked(flag->getValue()); });
    connect(box, &QAbstractButton::toggled, this, [=](bool on) {
      if (m_refreshing) return;
      flag->setValue(on);
      changed(flag);
    });
  } else if (TEnumProperty *choice = dynamic_cast<TEnumProperty *>(property)) {
    QLabel *label = new QLabel(name, parent);
    label->setFont(Atrito::textFont(14));
    AtritoChoice *combo = new AtritoChoice(QString(), parent);
    layout->addWidget(label);
    layout->addSpacing(4);
    layout->addWidget(combo);
    layout->addSpacing(9);
    auto nameOf = [choice](int i) {
      const TEnumProperty::Items &items = choice->getItems();
      return items[i].UIName.isEmpty()
                 ? QString::fromStdWString(choice->getRange()[i])
                 : items[i].UIName;
    };
    m_refreshers.push_back([=]() {
      const int i = choice->getIndex();
      combo->setText(i >= 0 && i < (int)choice->getRange().size() ? nameOf(i)
                                                                  : QString());
      combo->update();
    });
    connect(combo, &QAbstractButton::clicked, this, [=]() {
      QMenu menu(combo);
      for (int i = 0; i < (int)choice->getRange().size(); i++) {
        QAction *action = menu.addAction(nameOf(i));
        action->setData(i);
        action->setCheckable(true);
        action->setChecked(i == choice->getIndex());
      }
      menu.setMinimumWidth(combo->width());
      QAction *action =
          menu.exec(combo->mapToGlobal(QPoint(0, combo->height())));
      if (!action) return;
      choice->setValue(std::wstring(choice->getRange()[action->data().toInt()]));
      changed(choice);
    });
  }
}

//-----------------------------------------------------------------------------

namespace {

// The tips used the most; the last button opens all of them
class TipRow final : public QAbstractButton {
  TBrushTipProperty *m_tip;

public:
  static const int Count = 7;
  int m_pressed          = -1;

  TipRow(QWidget *parent, TBrushTipProperty *tip)
      : QAbstractButton(parent), m_tip(tip) {
    setFixedHeight(32);
    setFocusPolicy(Qt::NoFocus);
    setMouseTracking(true);
    connect(TBrushTipManager::instance(), &TBrushTipManager::itemsUpdated, this,
            [this]() { update(); });
    if (TBrushTipManager::instance()->getBrushTipCount() == 0)
      TBrushTipManager::instance()->loadItems();
  }

  static QString tipName(int i) {
    static const QString names[] = {
        QObject::tr("Redonda"),   QObject::tr("Chanfrada"),
        QObject::tr("Chata"),     QObject::tr("Triângulo"),
        QObject::tr("Grão"),      QObject::tr("Cerdas"),
        QObject::tr("Todas as pontas...")};
    return names[i];
  }

  // null for the round one, which needs no picture
  BrushTipData *tipAt(int i) const {
    if (i < 1 || i > 5) return nullptr;
    static const char *files[] = {"", "Chanfrada", "Chata", "Triangulo", "Grao",
                                  "Cerdas"};
    TBrushTipManager *manager = TBrushTipManager::instance();
    for (int t = 0; t < manager->getBrushTipCount(); t++) {
      BrushTipData *tip = manager->getBrushTip(t);
      if (tip && tip->m_brushTipFolderName == "Atrito" &&
          tip->m_brushTipName == files[i])
        return tip;
    }
    return nullptr;
  }

protected:
  QRect rectOf(int i) const {
    const double step = (width() + 4) / double(Count);
    return QRect((int)(i * step), 0, (int)((i + 1) * step) - (int)(i * step) - 4,
                 height());
  }
  int at(const QPoint &pos) const {
    for (int i = 0; i < Count; i++)
      if (rectOf(i).contains(pos)) return i;
    return -1;
  }
  void mousePressEvent(QMouseEvent *e) override {
    m_pressed = at(e->pos());
    QAbstractButton::mousePressEvent(e);
  }
  void mouseMoveEvent(QMouseEvent *e) override {
    const int i = at(e->pos());
    setToolTip(i < 0 ? QString() : tipName(i));
    QAbstractButton::mouseMoveEvent(e);
  }
  void paintEvent(QPaintEvent *) override {
    QPainter p(this);
    const AtritoLook &look = atritoLook();
    BrushTipData *current  = m_tip->getBrushTip();
    bool found             = false;
    for (int i = 0; i < Count; i++) {
      const QRect box = rectOf(i);
      BrushTipData *tip = tipAt(i);
      const bool last   = i == Count - 1;
      const bool on = last ? !found : i == 0 ? !current : tip && tip == current;
      found = found || on;
      if (last && !on)
        Atrito::drawRaised(p, box);
      else {
        p.fillRect(box, look.outline);
        p.fillRect(box.adjusted(1, 1, -1, -1), on ? look.active : look.well);
      }
      const QColor color = on ? Atrito::Yellow : look.ink;
      if (last && !on) {
        for (int d = -1; d <= 1; d++)
          p.fillRect(box.center().x() - 1 + d * 6, box.center().y(), 3, 3,
                     look.ink);
      } else if (i == 0) {
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        p.drawEllipse(QRectF(box).center(), 8.5, 8.5);
        p.setRenderHint(QPainter::Antialiasing, false);
      } else if (BrushTipData *shown = last ? current : tip) {
        const QImage image = tipImage(shown->m_idName, color, 24);
        p.drawImage(box.center().x() + 1 - image.width() / 2,
                    box.center().y() + 1 - image.height() / 2, image);
      }
    }
  }
};

}  // namespace

void BrushPane::build() {
  m_refreshers.clear();
  if (parentWidget()) parentWidget()->setWindowTitle(toolName(m_tool));

  QWidget *content = new QWidget;
  content->setObjectName("BrushContent");
  QVBoxLayout *main = new QVBoxLayout(content);
  main->setContentsMargins(0, 10, 0, 10);
  main->setSpacing(0);

  auto box = [&](int top) {
    QWidget *widget     = new QWidget(content);
    QVBoxLayout *layout = new QVBoxLayout(widget);
    layout->setContentsMargins(10, top, 10, 2);
    layout->setSpacing(0);
    main->addWidget(widget);
    return layout;
  };
  auto section = [&](const QString &text) {
    QWidget *widget     = new QWidget(content);
    QVBoxLayout *layout = new QVBoxLayout(widget);
    layout->setContentsMargins(14, 2, 14, 6);
    layout->setSpacing(0);
    const bool open = atritoSettings()
                          .value("sections/" + text.toLatin1().toHex(), false)
                          .toBool();
    main->addWidget(new FoldHeader(text, widget, open, content));
    main->addWidget(widget);
    return layout;
  };
  auto note = [&](const QString &text) {
    QVBoxLayout *layout = box(12);
    QLabel *label       = new QLabel(text, content);
    label->setWordWrap(true);
    label->setFont(Atrito::textFont(14));
    layout->addWidget(label);
  };
  auto dialogButton = [&](QVBoxLayout *layout, const QString &text,
                          const char *which) {
    AtritoButton *button = new AtritoButton(text, layout->parentWidget());
    layout->addWidget(button);
    layout->addSpacing(12);
    connect(button, &QAbstractButton::clicked, this,
            [=]() { openDialog(which, button); });
  };

  TPropertyGroup *group = m_group;
  auto property         = [&](const char *name) -> TProperty * {
    if (TProperty *p = group ? group->getProperty(name) : nullptr) return p;
    TPropertyGroup *second = m_tool ? m_tool->getProperties(1) : nullptr;
    return second ? second->getProperty(name) : nullptr;
  };

  const std::string toolId = m_tool ? m_tool->getName() : std::string();
  const bool own = toolId == T_Camera || toolId == T_Perspective ||
                   toolId == T_Move;
  if (!own && (!m_tool || !hasOptions(m_tool) || !group ||
               group->getPropertyCount() == 0)) {
    if (m_tool && !hasOptions(m_tool))
      note(tr("As opções desta ferramenta ficam na barra acima do desenho."));
    else
      note(tr("Esta ferramenta não tem ajustes."));
  } else if (m_tool->getName() == T_Camera) {
    buildCamera(content, main);
  } else if (m_tool->getName() == T_Perspective) {
    buildPerspective(content, main);
  } else if (m_tool->getName() == T_Move) {
    buildMove(content, main);
  } else if (m_tool->getName() == T_Geometric) {
    QVBoxLayout *first = box(0);
    addProperty(first, property("Shape:"));
    planeChoice(first, [](AtritoPerspective *model) {
      return model->data().m_placed;
    });
    addProperty(first, property("Size:"));
    addProperty(first, property("Opacity:"));
    addProperty(first, property("Smooth"));
    QVBoxLayout *more = section(tr("Cantos e pontas"));
    for (const char *name : {"Hardness:", "Pencil Mode", "Cap", "Join", "Miter:"})
      addProperty(more, property(name));
    QVBoxLayout *rest = section(tr("Polígono, encaixe e vários quadros"));
    for (const char *name :
         {"Polygon Sides:", "rotate", "Selective", "Auto Group", "Auto Fill",
          "Draw Under", "Snap", "Sensitivity:", "Range:"})
      addProperty(rest, property(name));
  } else if (m_tool->getName() == T_Brush) {
    // favorites, and the others in a section
    TEnumProperty *preset = dynamic_cast<TEnumProperty *>(property("Preset:"));
    PresetList *top = new PresetList(content), *others = nullptr;
    QVBoxLayout *topLayout = box(0);
    topLayout->addWidget(top);
    topLayout->addSpacing(8);
    QVBoxLayout *all = section(tr("Todos os pincéis"));
    all->setContentsMargins(10, 0, 10, 10);
    others = new PresetList(all->parentWidget());
    all->addWidget(others);
    all->addSpacing(8);
    QHBoxLayout *saveLine = new QHBoxLayout;
    saveLine->setContentsMargins(0, 0, 0, 0);
    AtritoButton *save =
        new AtritoButton(tr("+ Guardar este pincel"), all->parentWidget());
    saveLine->addWidget(save);
    all->addLayout(saveLine);
    connect(save, &QAbstractButton::clicked, this, [this]() {
      openDialog("addPreset", this);
      m_tool = nullptr;
      onToolSwitched();
    });
    for (PresetList *list : {top, others}) {
      connect(list, &PresetList::chosen, this, &BrushPane::choosePreset);
      connect(list, &PresetList::menuRequested, this, &BrushPane::presetMenu);
    }
    m_refreshers.push_back([=]() {
      if (!preset) return;
      QStringList ids;
      for (const std::wstring &value : preset->getRange())
        if (value != L"<custom>") ids << QString::fromStdWString(value);
      const QStringList chosen = favorites(ids);
      // changing the size does not take the mark out of the brush
      QString current = QString::fromStdWString(preset->getValue());
      if (current == "<custom>")
        current = atritoSettings().value("last/" + brushKind()).toString();
      std::vector<PresetList::Item> first, rest;
      for (const QString &id : chosen + ids) {
        const bool inFirst = (int)first.size() < chosen.size();
        if (!inFirst && chosen.contains(id)) continue;
        // without reading the file: the size is remembered when it is used
        const QString key = "sizes/" + brushKind() + "/" + id;
        const double size = atritoSettings()
                                .value(key, id == "Nanquim"    ? 5.0
                                            : id == "Lapis"    ? 2.0
                                            : id == "Marcador" ? 14.0
                                            : id == "Pincel seco" ? 30.0
                                                               : 4.0)
                                .toDouble();
        const int number = inFirst && first.size() < 3 ? first.size() + 1 : 0;
        (inFirst ? first : rest)
            .push_back({id, presetName(id), size, number, brushKind()});
      }
      top->setItems(first, current);
      others->setItems(rest, current);
    });
    if (TDoublePairProperty *size =
            dynamic_cast<TDoublePairProperty *>(property("Size")))
      m_refreshers.push_back([=]() {
        if (!preset || preset->getValue() == L"<custom>") return;
        const QString key = "sizes/" + brushKind() + "/" +
                            QString::fromStdWString(preset->getValue());
        if (atritoSettings().value(key).toDouble() != size->getValue().second)
          atritoSettings().setValue(key, size->getValue().second);
      });

    QVBoxLayout *sliders = box(6);
    if (m_myPaint) {
      addProperty(sliders, property("ModifierSize"));
      addProperty(sliders, property("ModifierOpacity"));
    } else {
      addProperty(sliders, property("Size"));
      addProperty(sliders, property("Opacity"));
      if (!property("Opacity")) addProperty(sliders, property("Hardness:"));
    }
    addProperty(sliders, property("Smooth:"));
    if (TBrushTipProperty *tip =
            m_myPaint ? nullptr
                      : dynamic_cast<TBrushTipProperty *>(
                            property("Brush Tip"))) {
      QLabel *label = new QLabel(tr("Ponta"), content);
      label->setFont(Atrito::textFont(14));
      sliders->addWidget(label);
      sliders->addSpacing(6);
      TipRow *row = new TipRow(sliders->parentWidget(), tip);
      sliders->addWidget(row);
      sliders->addSpacing(9);
      m_refreshers.push_back([row]() { row->update(); });
      connect(row, &QAbstractButton::clicked, this, [=]() {
        const int i = row->m_pressed;
        if (i == TipRow::Count - 1)
          openDialog("Brush Tip", row);
        else if (i >= 0) {
          tip->setBrushTip(row->tipAt(i));
          changed(tip);
        }
      });
    }

    QVBoxLayout *pressure = section(tr("Pressão da caneta"));
    if (m_myPaint) {
      addProperty(pressure, property("ModifierPressure"));
      addProperty(pressure, property("ModifierTilt"));
    } else {
      addProperty(pressure, property("Size"), true);
      addProperty(pressure, property("Opacity"), true);
      dialogButton(pressure, tr("Curva do tamanho..."),
                   "Stylus Settings - Size");
      if (property("Stylus Settings - Opacity"))
        dialogButton(pressure, tr("Curva da opacidade..."),
                     "Stylus Settings - Opacity");
    }

    QVBoxLayout *ends = section(tr("Cantos e pontas"));
    if (property("Brush Tip") && !m_myPaint)
      dialogButton(ends, tr("Todas as pontas..."), "Brush Tip");
    if (property("Opacity") && !m_myPaint)
      addProperty(ends, property("Hardness:"));
    for (const char *name :
         {"Pencil", "Accuracy:", "Break", "Cap", "Join", "Miter:"})
      addProperty(ends, property(name));

    QVBoxLayout *fit = section(tr("Encaixe e preenchimento"));
    for (const char *name :
         {"Snap", "Sensitivity:", "Grid", "Auto Close", "Auto Group",
          "Auto Fill", "Range:", "Draw Order:", "Draw Under", "Lock Alpha",
          "Paint Behind"})
      addProperty(fit, property(name));
    if (m_myPaint) addProperty(fit, property("ModifierEraser"));
  } else {
    // what is used all the time first, the rest in a section
    static const QHash<QString, QStringList> usual = {
        {T_Fill, {"Refer Visible", "Distance:", "Mode:", "Type:"}},
        {T_Eraser,
         {"Size:", "Opacity:", "Hardness:", "Pressure", "Mode:", "Type:"}}};
    const QStringList first =
        usual.value(QString::fromStdString(m_tool->getName()));
    QVBoxLayout *layout = box(14);
    std::vector<TProperty *> others;
    for (const QString &name : first)
      if (TProperty *p = property(name.toStdString().c_str()))
        addProperty(layout, p);
    auto sort = [&](TPropertyGroup *from) {
      for (int i = 0; i < from->getPropertyCount(); i++) {
        TProperty *p = from->getProperty(i);
        if (!first.contains(QString::fromStdString(p->getName())))
          others.push_back(p);
      }
    };
    sort(group);
    if (TPropertyGroup *second = m_tool->getProperties(1))
      if (second != group) sort(second);
    QVBoxLayout *rest = layout;
    if (!first.isEmpty() && !others.empty()) {
      rest = section(tr("Mais ajustes"));
    }
    for (TProperty *p : others) addProperty(rest, p);
  }
  main->addStretch(1);
  m_content = content;
  m_scrollArea->setWidget(content);  // deletes the old one
  refresh();
  if (m_tool && m_tool->getName() == T_Brush && m_group &&
      !atritoSettings().contains("last/" + brushKind()))
    choosePreset("Nanquim");
}

//=============================================================================
// Colors
//-----------------------------------------------------------------------------

namespace {

class ColorUndo final : public TUndo {
  TPaletteHandle *m_handle;
  TPaletteP m_palette;
  int m_styleId;
  TPixel32 m_old, m_new;

  void set(const TPixel32 &color) const {
    TColorStyle *style = m_palette->getStyle(m_styleId);
    if (!style) return;
    style->setMainColor(color);
    style->invalidateIcon();
    m_handle->notifyColorStyleChanged(false, false);
  }

public:
  ColorUndo(TPaletteHandle *handle, int styleId, const TPixel32 &oldColor,
            const TPixel32 &newColor)
      : m_handle(handle)
      , m_palette(handle->getPalette())
      , m_styleId(styleId)
      , m_old(oldColor)
      , m_new(newColor) {}

  void undo() const override { set(m_old); }
  void redo() const override { set(m_new); }
  int getSize() const override { return sizeof(*this); }
  QString getHistoryString() override { return QObject::tr("Trocar cor"); }
  int getHistoryType() override { return HistoryType::Palette; }
};

}  // namespace

// Saturation and brightness in the square, hue in the strip
class ColorField final : public QWidget {
  double m_h, m_s, m_v;
  int m_drag;  // 0 none, 1 square, 2 strip
  bool m_usable;
  TPixel32 m_oldColor;

  static const int Cells = 18, Lines = 8;
  QRect square() const { return QRect(0, 0, width() - 64, height()); }
  QRect strip() const { return QRect(width() - 56, 0, 56, height()); }

public:
  ColorField(QWidget *parent)
      : QWidget(parent), m_h(0), m_s(0), m_v(0), m_drag(0), m_usable(false) {
    setFixedHeight(qBound(MinHeight,
                          atritoSettings().value("color/fieldHeight", 91).toInt(),
                          MaxHeight));
  }
  static const int MinHeight = 70, MaxHeight = 420;

  void refresh() {
    if (m_drag) return;
    TColorStyle *style = paletteHandle()->getStyle();
    m_usable = style && style->hasMainColor() &&
               paletteHandle()->getStyleIndex() > 0;
    if (m_usable) {
      const TPixel32 c = style->getMainColor();
      const QColor color(c.r, c.g, c.b);
      // gray and black have no hue: keep the last one
      if (color.hsvHueF() >= 0) m_h = color.hsvHueF();
      if (c.r || c.g || c.b) m_s = color.hsvSaturationF();
      m_v = color.valueF();
    }
    update();
  }

protected:
  void paintEvent(QPaintEvent *) override {
    QPainter p(this);
    const QRect a = square().adjusted(2, 2, -2, -2),
                b = strip().adjusted(2, 2, -2, -2);
    Atrito::drawWell(p, square());
    Atrito::drawWell(p, strip());
    if (!m_usable) return;
    // in squares, but any color between them can be chosen
    for (int y = 0; y < Lines; y++)
      for (int x = 0; x < Cells; x++) {
        const int x0 = a.x() + a.width() * x / Cells,
                  x1 = a.x() + a.width() * (x + 1) / Cells,
                  y0 = a.y() + a.height() * y / Lines,
                  y1 = a.y() + a.height() * (y + 1) / Lines;
        p.fillRect(x0, y0, x1 - x0, y1 - y0,
                   QColor::fromHsvF(m_h, x / double(Cells - 1),
                                    1 - y / double(Lines - 1)));
      }
    const int hues = 18;
    for (int i = 0; i < hues; i++) {
      const int y0 = b.y() + b.height() * i / hues,
                y1 = b.y() + b.height() * (i + 1) / hues;
      p.fillRect(b.x(), y0, b.width(), y1 - y0,
                 QColor::fromHsvF(i / double(hues), 1, 1));
    }
    const QPoint c(a.x() + m_s * (a.width() - 1),
                   a.y() + (1 - m_v) * (a.height() - 1));
    p.setClipRect(a);
    p.setPen(QPen(Qt::black, 1));
    p.drawRect(c.x() - 6, c.y() - 6, 11, 11);
    p.drawRect(c.x() - 4, c.y() - 4, 7, 7);
    p.setPen(QPen(Qt::white, 1));
    p.drawRect(c.x() - 5, c.y() - 5, 9, 9);
    p.setClipRect(b);
    const int y = b.y() + m_h * (b.height() - 1);
    p.fillRect(b.x(), y - 2, b.width(), 5, Qt::black);
    p.fillRect(b.x(), y - 1, b.width(), 3, Qt::white);
  }

  void mousePressEvent(QMouseEvent *e) override {
    if (!m_usable || e->button() != Qt::LeftButton) return;
    m_drag = square().contains(e->pos())  ? 1
             : strip().contains(e->pos()) ? 2
                                          : 0;
    if (!m_drag) return;
    m_oldColor = paletteHandle()->getStyle()->getMainColor();
    follow(e->pos());
  }
  void mouseMoveEvent(QMouseEvent *e) override {
    if (m_drag) follow(e->pos());
  }
  void mouseReleaseEvent(QMouseEvent *) override {
    if (!m_drag) return;
    m_drag                = 0;
    TPaletteHandle *handle = paletteOwner();
    TColorStyle *style     = handle->getStyle();
    if (!style || !(style->getMainColor() != m_oldColor)) return;
    TUndoManager::manager()->add(new ColorUndo(
        handle, handle->getStyleIndex(), m_oldColor, style->getMainColor()));
    handle->getPalette()->setDirtyFlag(true);
    handle->notifyColorStyleChanged(false);
  }

private:
  void follow(const QPoint &pos) {
    const QRect a = square().adjusted(2, 2, -2, -2);
    if (m_drag == 1) {
      m_s = qBound(0.0, (pos.x() - a.x()) / (double)(a.width() - 1), 1.0);
      m_v = 1 - qBound(0.0, (pos.y() - a.y()) / (double)(a.height() - 1), 1.0);
    } else
      m_h = qBound(0.0, (pos.y() - a.y()) / (double)(a.height() - 1), 0.9999);
    TPaletteHandle *handle = paletteOwner();
    TColorStyle *style     = handle->getStyle();
    if (!style) return;
    const QColor color = QColor::fromHsvF(m_h, m_s, m_v);
    style->setMainColor(TPixel32(color.red(), color.green(), color.blue(),
                                 style->getMainColor().m));
    style->invalidateIcon();
    handle->notifyColorStyleChanged(true);
    update();
  }
};

//=============================================================================

class SwatchGrid final : public QWidget {
  std::vector<int> m_styles;  // -1: new color

  static const int Side = 27, Gap = 5, Margin = 7, Least = 16;

  int perRow() const {
    return std::max(1, (width() - 2 * Margin + Gap) / (Side + Gap));
  }
  // the colors, and free places until the second line ends
  int placeCount() const {
    const int n = std::max((int)m_styles.size(), 2 * perRow());
    return (n + perRow() - 1) / perRow() * perRow();
  }
  QRect rectOf(int i) const {
    const double step = (width() - 2 * Margin + Gap) / double(perRow());
    const int x       = (int)(i % perRow() * step);
    return QRect(Margin + x, Margin + i / perRow() * (Side + Gap),
                 (int)((i % perRow() + 1) * step) - x - Gap, Side);
  }
  int at(const QPoint &pos) const {
    for (int i = 0; i < (int)m_styles.size(); i++)
      if (rectOf(i).adjusted(-2, -2, 2, 2).contains(pos)) return i;
    return -1;
  }

public:
  SwatchGrid(QWidget *parent) : QWidget(parent) {}

  void refresh() {
    m_styles.clear();
    if (TPalette *palette = paletteHandle()->getPalette()) {
      for (int i = 0; i < palette->getPageCount(); i++) {
        TPalette::Page *page = palette->getPage(i);
        for (int j = 0; j < page->getStyleCount(); j++)
          if (page->getStyleId(j) > 0) m_styles.push_back(page->getStyleId(j));
      }
      m_styles.push_back(-1);
    }
    adjust();
    update();
  }

  void adjust() {
    setFixedHeight(placeCount() / perRow() * (Side + Gap) - Gap + 2 * Margin);
  }

protected:
  void resizeEvent(QResizeEvent *) override { adjust(); }

  void paintEvent(QPaintEvent *) override {
    QPainter p(this);
    TPalette *palette = paletteHandle()->getPalette();
    if (!palette) return;
    const int current = paletteHandle()->getStyleIndex();
    const AtritoLook &look = atritoLook();
    const QColor edge =
        Preferences::instance()->getIconTheme() ? QColor(Qt::black) : look.off;
    Atrito::drawWell(p, rect());
    for (int i = (int)m_styles.size(); i < placeCount(); i++) {
      p.setPen(edge);
      p.drawRect(rectOf(i).adjusted(0, 0, -1, -1));
    }
    for (int i = 0; i < (int)m_styles.size(); i++) {
      const QRect box = rectOf(i);
      if (m_styles[i] < 0) {
        p.setPen(edge);
        p.drawRect(box.adjusted(0, 0, -1, -1));
        p.fillRect(box.center().x() - 4, box.center().y(), 9, 1, look.ink);
        p.fillRect(box.center().x(), box.center().y() - 4, 1, 9, look.ink);
        continue;
      }
      TColorStyle *style = palette->getStyle(m_styles[i]);
      if (m_styles[i] == current) {
        p.fillRect(box.adjusted(-4, -4, 4, 4), Qt::black);
        p.fillRect(box.adjusted(-2, -2, 2, 2), Qt::white);
      } else
        p.fillRect(box.adjusted(-1, -1, 1, 1), edge);
      const TPixel32 c = style->getMainColor();
      if (c.m < 255) {
        p.fillRect(box, Qt::white);
        for (int y = 0; y < Side; y += 8)
          for (int x = y % 16; x < box.width(); x += 16)
            p.fillRect(QRect(box.x() + x, box.y() + y, 8, 8) & box,
                       QColor(0xbb, 0xbb, 0xbb));
      }
      if (style->getTagId() == 3 || !style->hasMainColor())
        p.fillRect(box, QColor(c.r, c.g, c.b, c.m));
      else {
        // textures and special strokes: their own picture
        TRaster32P ras = style->getIcon(TDimension(Side, Side));
        if (ras) {
          QImage image(ras->getLx(), ras->getLy(), QImage::Format_ARGB32);
          ras->lock();
          for (int y = 0; y < ras->getLy(); y++) {
            const TPixel32 *pix = ras->pixels(ras->getLy() - 1 - y);
            for (int x = 0; x < ras->getLx(); x++)
              image.setPixelColor(x, y,
                                  QColor(pix[x].r, pix[x].g, pix[x].b, pix[x].m));
          }
          ras->unlock();
          p.drawImage(box, image);
        }
      }
    }
  }

  void mousePressEvent(QMouseEvent *e) override {
    const int i = at(e->pos());
    if (i < 0) return;
    TPaletteHandle *handle = paletteOwner();
    if (m_styles[i] < 0) {
      if (e->button() != Qt::LeftButton) return;
      TPalette *palette = handle->getPalette();
      TPalette::Page *page =
          palette->getStylePage(handle->getStyleIndex());
      if (!page && palette->getPageCount() > 0) page = palette->getPage(0);
      if (page && !palette->isLocked())
        PaletteCmd::createStyle(handle, page);
      return;
    }
    handle->setStyleIndex(m_styles[i]);
  }

  void mouseDoubleClickEvent(QMouseEvent *e) override {
    const int i = at(e->pos());
    if (i >= 0 && m_styles[i] > 0) rename(m_styles[i]);
  }

  void contextMenuEvent(QContextMenuEvent *e) override {
    const int i = at(e->pos());
    QMenu menu(this);
    QAction *name =
        i >= 0 && m_styles[i] > 0 ? menu.addAction(QObject::tr("Dar nome à cor..."))
                                  : nullptr;
    QAction *editor =
        menu.addAction(QObject::tr("Editar em detalhe (texturas, pincéis)..."));
    QAction *palette =
        menu.addAction(QObject::tr("Abrir a paleta completa..."));
    QAction *action = menu.exec(e->globalPos());
    if (!action) return;
    if (action == name)
      rename(m_styles[i]);
    else if (action == editor)
      CommandManager::instance()->execute(MI_OpenStyleControl);
    else if (action == palette)
      CommandManager::instance()->execute(MI_OpenPalette);
  }

  bool event(QEvent *e) override {
    if (e->type() == QEvent::ToolTip) {
      const int i = at(static_cast<QHelpEvent *>(e)->pos());
      TPalette *palette = paletteHandle()->getPalette();
      setToolTip(i < 0 || !palette ? QString()
                 : m_styles[i] < 0
                     ? QObject::tr("Nova cor")
                     : QString::fromStdWString(
                           palette->getStyle(m_styles[i])->getName()));
    }
    return QWidget::event(e);
  }

private:
  void rename(int styleId) {
    TPaletteHandle *handle = paletteOwner();
    handle->setStyleIndex(styleId);
    TColorStyle *style = handle->getStyle();
    if (!style) return;
    bool ok = false;
    const QString name = QInputDialog::getText(
        this, QObject::tr("Nome da cor"), QObject::tr("Nome:"),
        QLineEdit::Normal, QString::fromStdWString(style->getName()), &ok);
    if (ok && !name.isEmpty())
      PaletteCmd::renamePaletteStyle(handle, name.toStdWString());
  }
};

// Dragged to make the colors to choose from bigger or smaller
class FieldGrip final : public QWidget {
  QWidget *m_field;
  int m_startY = 0, m_startHeight = 0;
  bool m_hover = false;

public:
  FieldGrip(QWidget *field, QWidget *parent)
      : QWidget(parent), m_field(field) {
    setFixedHeight(12);
    setCursor(Qt::SizeVerCursor);
    setMouseTracking(true);
    setToolTip(QObject::tr("Arraste para mudar o tamanho"));
    parent->installEventFilter(this);
  }

  // the list of colors keeps a row at least; a taller panel leaves more room
  int most() const {
    return qBound(ColorField::MinHeight, parentWidget()->height() - 150,
                  ColorField::MaxHeight);
  }
  void fit(int wanted) {
    m_field->setFixedHeight(qBound(ColorField::MinHeight, wanted, most()));
  }
  bool eventFilter(QObject *object, QEvent *e) override {
    if (object == parentWidget() && e->type() == QEvent::Resize)
      fit(atritoSettings().value("color/fieldHeight", 91).toInt());
    return false;
  }

protected:
  void paintEvent(QPaintEvent *) override {
    QPainter p(this);
    const QColor ink = m_hover ? QColor(Qt::black) : atritoLook().shade;
    const int y = height() / 2 - 1, x0 = width() / 2 - 15;
    for (int i = 0; i < 6; i++) {
      p.fillRect(x0 + i * 6, y - 2, 2, 2, ink);
      p.fillRect(x0 + i * 6 + 3, y + 1, 2, 2, ink);
    }
  }
  void enterEvent(QEvent *) override {
    m_hover = true;
    update();
  }
  void leaveEvent(QEvent *) override {
    m_hover = false;
    update();
  }
  void mousePressEvent(QMouseEvent *e) override {
    m_startY      = e->globalPos().y();
    m_startHeight = m_field->height();
  }
  void mouseMoveEvent(QMouseEvent *e) override {
    if (!(e->buttons() & Qt::LeftButton)) return;
    fit(m_startHeight + e->globalPos().y() - m_startY);
  }
  void mouseReleaseEvent(QMouseEvent *) override {
    atritoSettings().setValue("color/fieldHeight", m_field->height());
  }
};

//=============================================================================
// ColorPane
//-----------------------------------------------------------------------------

ColorPane::ColorPane(QWidget *parent) : QFrame(parent) {
  setObjectName("ColorPane");
  QVBoxLayout *layout = new QVBoxLayout(this);
  layout->setContentsMargins(10, 10, 10, 10);
  layout->setSpacing(0);
  m_field = new ColorField(this);
  layout->addWidget(m_field);
  layout->addWidget(new FieldGrip(m_field, this));

  QHBoxLayout *names = new QHBoxLayout;
  names->setContentsMargins(2, 0, 2, 0);
  m_title = new QLabel(this);
  m_title->setObjectName("ColorTitle");
  m_title->setFont(Atrito::textFont(14));
  m_styleName = new QLabel(this);
  m_styleName->setFont(Atrito::textFont(14));
  m_styleName->setAlignment(Qt::AlignRight);
  for (QLabel *label : {m_title, m_styleName})
    label->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
  names->addWidget(m_title, 3);
  names->addWidget(m_styleName, 2);
  layout->addLayout(names);
  layout->addSpacing(6);

  QScrollArea *area = new QScrollArea(this);
  area->setObjectName("ColorScrollArea");
  area->setFrameShape(QFrame::NoFrame);
  area->setWidgetResizable(true);
  area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  QWidget *holder        = new QWidget;
  holder->setObjectName("BrushContent");
  QVBoxLayout *holderLay = new QVBoxLayout(holder);
  holderLay->setContentsMargins(0, 0, 0, 0);
  m_swatches = new SwatchGrid(holder);
  holderLay->addWidget(m_swatches);
  holderLay->addStretch(1);
  area->setWidget(holder);
  layout->addWidget(area, 1);
}

void ColorPane::showEvent(QShowEvent *) {
  TPaletteHandle *handle = paletteHandle();
  connect(handle, SIGNAL(paletteSwitched()), this, SLOT(refresh()));
  connect(handle, SIGNAL(paletteChanged()), this, SLOT(refresh()));
  connect(handle, SIGNAL(colorStyleSwitched()), this, SLOT(refresh()));
  connect(handle, SIGNAL(colorStyleChanged(bool)), this, SLOT(refresh()));
  connect(TApp::instance()->getCurrentColumn(), SIGNAL(columnIndexSwitched()),
          this, SLOT(refresh()));
  refresh();
}

void ColorPane::hideEvent(QHideEvent *) {
  disconnect(paletteHandle(), nullptr, this, nullptr);
  disconnect(TApp::instance()->getCurrentColumn(), nullptr, this, nullptr);
}

void ColorPane::refresh() {
  m_field->refresh();
  m_swatches->refresh();
  const int col = TApp::instance()->getCurrentColumn()->getColumnIndex();
  TXsheet *xsh  = TApp::instance()->getCurrentXsheet()->getXsheet();
  QString layer;
  if (xsh && col >= 0 && paletteHandle()->getPalette())
    layer = QString::fromStdString(
        xsh->getStageObject(TStageObjectId::ColumnId(col))->getName());
  m_title->setText(layer.isEmpty() ? tr("Cores") : tr("Cores: %1").arg(layer));
  TColorStyle *style = paletteHandle()->getStyle();
  QString name =
      style ? QString::fromStdWString(style->getName()) : QString();
  // the names the palettes come with
  if (name == "color" || name.startsWith("color_"))
    name = tr("Cor %1").arg(paletteHandle()->getStyleIndex());
  else if (name == "black")
    name = tr("Preto");
  m_styleName->setText(name);
}

//=============================================================================
// ViewerBar
//-----------------------------------------------------------------------------

ViewerBar::ViewerBar(QWidget *parent, SceneViewer *viewer)
    : QWidget(parent), m_viewer(viewer) {
  setFixedHeight(44);
  QHBoxLayout *layout = new QHBoxLayout(this);
  layout->setContentsMargins(10, 2, 10, 0);
  layout->setSpacing(8);

  // with the camera in hand
  m_throughButton = new AtritoButton(tr("Ver pela câmera"), this);
  m_throughButton->setCheckable(true);
  m_throughButton->setToolTip(tr("Mostra só o que sai no vídeo"));
  layout->addWidget(m_throughButton);
  connect(m_throughButton, &QAbstractButton::clicked, this, [this]() {
    m_viewer->setReferenceMode(m_throughButton->isChecked()
                                   ? SceneViewer::CAMERA_REFERENCE
                                   : SceneViewer::NORMAL_REFERENCE);
    m_viewer->fitToCamera();
  });
  AtritoButton *path = AtritoButton::forCommand(MI_CameraPath, tr("Trajeto"), this);
  layout->addWidget(path);
  AtritoButton *safe =
      AtritoButton::forCommand(MI_SafeArea, tr("Área segura"), this);
  layout->addWidget(safe);
  AtritoButton *safeMenu = new AtritoButton(QString(QChar(0x25be)), this);
  safeMenu->setFixedWidth(26);
  safeMenu->setToolTip(tr("Escolher a área segura"));
  layout->addSpacing(-6);
  layout->addWidget(safeMenu);
  connect(safeMenu, &QAbstractButton::clicked, this, [this, safeMenu]() {
    QMenu menu(safeMenu);
    AtritoScene::Extras &extras = AtritoScene::extras();
    for (const AtritoScene::SafeArea &area : AtritoScene::safeAreas()) {
      QAction *action = menu.addAction(area.m_name);
      action->setCheckable(true);
      action->setChecked(extras.m_safe.m_name == area.m_name);
      connect(action, &QAction::triggered, this, [this, area]() {
        AtritoScene::extras().m_safe = area;
        TApp::instance()->getCurrentScene()->setDirtyFlag(true);
        QAction *show = CommandManager::instance()->getAction(MI_SafeArea);
        if (show && !show->isChecked()) show->trigger();
        m_viewer->invalidateAll();
      });
    }
    menu.addSeparator();
    menu.addAction(CommandManager::instance()->getAction(MI_SceneSize));
    menu.exec(safeMenu->mapToGlobal(QPoint(0, 0)) -
              QPoint(0, menu.sizeHint().height()));
  });
  m_cameraButtons = {m_throughButton, path, safe, safeMenu};

  m_snapButton = AtritoButton::forCommand(MI_PerspectiveSnap,
                                          tr("Encaixar na perspectiva"), this);
  m_snapButton->setHelp(tr("O traço segue o ponto de fuga mais próximo. Segure "
                           "Alt para um traço livre"));
  layout->addWidget(m_snapButton);
  m_guidesButton = AtritoButton::forCommand(MI_PerspectiveGuides,
                                            tr("Mostrar guias"), this);
  layout->addWidget(m_guidesButton);

  AtritoButton *onion =
      AtritoButton::forCommand(MI_OnionSkin, tr("Papel-cebola"), this);
  onion->setHelp(tr("Mostra o desenho anterior e o próximo por transparência. "
                    "Botão direito: escolher quantos"));
  onion->setContextMenuPolicy(Qt::CustomContextMenu);
  connect(onion, &QWidget::customContextMenuRequested, this,
          [onion](const QPoint &pos) {
            QMenu menu(onion);
            fillOnionMenu(&menu);
            menu.exec(onion->mapToGlobal(pos));
          });
  layout->addWidget(onion);
  // the same menu, in sight
  AtritoButton *onionMenu = new AtritoButton(QString(QChar(0x25be)), this);
  onionMenu->setFixedWidth(26);
  onionMenu->setToolTip(
      tr("Ajustar o papel-cebola: quantos desenhos, força e cores"));
  connect(onionMenu, &QAbstractButton::clicked, this, [onionMenu]() {
    QMenu menu(onionMenu);
    fillOnionMenu(&menu);
    menu.exec(onionMenu->mapToGlobal(QPoint(0, 0)) -
              QPoint(0, menu.sizeHint().height()));
  });
  layout->addSpacing(-6);
  layout->addWidget(onionMenu);
  AtritoButton *lightTable =
      AtritoButton::forCommand(MI_ToggleLightTable, tr("Clarear outras"), this);
  lightTable->setHelp(tr("Deixa as outras camadas claras, para destacar a que "
                         "você está desenhando"));
  layout->addWidget(lightTable);
  // the onion skin is turned on and off in other places too
  TOnionSkinMaskHandle *mask = TApp::instance()->getCurrentOnionSkin();
  connect(mask, &TOnionSkinMaskHandle::onionSkinMaskChanged, this, [mask]() {
    QAction *action = CommandManager::instance()->getAction(MI_OnionSkin);
    const bool on   = mask->getOnionSkinMask().isEnabled();
    if (action && action->isChecked() != on) {
      const bool blocked = action->blockSignals(true);
      action->setChecked(on);
      action->blockSignals(blocked);
      emit action->changed();
    }
  });
  m_flipButton = new AtritoButton(tr("Espelhar"), this);
  m_flipButton->setCheckable(true);
  m_flipButton->setToolTip(tr("Vira só a vista, para achar erros no desenho"));
  layout->addWidget(m_flipButton);
  m_moreButton = new AtritoButton(tr("Mais..."), this);
  layout->addWidget(m_moreButton);
  layout->addStretch(1);
  m_paperButton = new AtritoButton(tr("Ver em volta"), this);
  layout->addWidget(m_paperButton);
  connect(m_paperButton, &QAbstractButton::clicked, viewer,
          [viewer]() { viewer->fitToPaper(); });
  m_fitButton = new AtritoButton(tr("Ajustar ao vídeo"), this);
  layout->addWidget(m_fitButton);
  m_drawingButtons = {onion, onionMenu, lightTable, m_flipButton, m_moreButton};
  connect(toolHandle(), SIGNAL(toolSwitched()), this, SLOT(refresh()));
  connect(toolHandle(), SIGNAL(toolChanged()), this, SLOT(refresh()));
  connect(viewer, SIGNAL(onZoomChanged()), this, SLOT(refresh()));

  connect(m_flipButton, SIGNAL(clicked()), viewer, SLOT(flipX()));
  connect(viewer, SIGNAL(onFlipHChanged(bool)), m_flipButton,
          SLOT(setChecked(bool)));
  connect(m_fitButton, SIGNAL(clicked()), viewer, SLOT(fitToCamera()));
  TSceneHandle *scene = TApp::instance()->getCurrentScene();
  connect(scene, SIGNAL(sceneSwitched()), this, SLOT(refresh()));
  connect(scene, SIGNAL(sceneChanged()), this, SLOT(refresh()));
  connect(TApp::instance()->getCurrentXsheet(), SIGNAL(xsheetChanged()), this,
          SLOT(refresh()));
}

void ViewerBar::fillOnionMenu(QMenu *menu) {
  TOnionSkinMaskHandle *handle = TApp::instance()->getCurrentOnionSkin();
  OnionSkinMask mask           = handle->getOnionSkinMask();
  // consecutive drawings from the current one
  auto count = [&](int side) {
    int n = 0;
    if (!mask.isRelativeFrameMode())
      while (n < 5 && mask.isDos(side * (n + 1))) n++;
    return n;
  };
  const bool chosen = !mask.isRelativeFrameMode() && !mask.isEmpty();
  const int before = chosen ? count(-1) : 1, after = chosen ? count(1) : 1;

  auto apply = [handle](int newBefore, int newAfter) {
    OnionSkinMask osm = handle->getOnionSkinMask();
    osm.setRelativeFrameMode(false);
    for (int i = 1; i <= 5; i++) {
      osm.setDos(-i, i <= newBefore);
      osm.setDos(i, i <= newAfter);
    }
    osm.enable(newBefore + newAfter > 0);
    handle->setOnionSkinMask(osm);
    handle->notifyOnionSkinMaskChanged();
  };
  for (int side = 0; side < 2; side++) {
    QMenu *sub = menu->addMenu(side == 0 ? tr("Desenhos antes: %1").arg(before)
                                         : tr("Desenhos depois: %1").arg(after));
    for (int n = 0; n <= 5; n++) {
      QAction *action = sub->addAction(n == 0 ? tr("Nenhum") : QString::number(n));
      action->setCheckable(true);
      action->setChecked(n == (side == 0 ? before : after));
      connect(action, &QAction::triggered, handle, [=]() {
        apply(side == 0 ? n : before, side == 0 ? after : n);
      });
    }
  }
  auto refreshViews = [handle]() {
    handle->notifyOnionSkinMaskChanged();
    TApp::instance()->getCurrentLevel()->notifyLevelViewChange();
  };
  Preferences *preferences = Preferences::instance();
  // the thickness of the paper: the thicker, the fainter
  const int thickness = preferences->getIntValue(onionPaperThickness);
  QMenu *strength     = menu->addMenu(tr("Força"));
  const std::pair<QString, int> strengths[] = {
      {tr("Bem fraca"), 85}, {tr("Fraca"), 70}, {tr("Média"), 50},
      {tr("Forte"), 25},     {tr("Bem forte"), 5}};
  for (const std::pair<QString, int> &item : strengths) {
    QAction *action = strength->addAction(item.first);
    action->setCheckable(true);
    action->setChecked(std::abs(thickness - item.second) <= 7);
    const int value = item.second;
    connect(action, &QAction::triggered, handle, [=]() {
      preferences->setValue(onionPaperThickness, value);
      refreshViews();
    });
  }
  for (PreferencesItemId id : {backOnionColor, frontOnionColor}) {
    QAction *action = menu->addAction(id == backOnionColor
                                          ? tr("Cor dos anteriores...")
                                          : tr("Cor dos próximos..."));
    QPixmap swatch(16, 16);
    const TPixel32 value = preferences->getColorValue(id);
    const QColor current(value.r, value.g, value.b);
    swatch.fill(current);
    action->setIcon(QIcon(swatch));
    connect(action, &QAction::triggered, handle, [=]() {
      const QColor color = QColorDialog::getColor(
          current, TApp::instance()->getMainWindow());
      if (!color.isValid()) return;
      preferences->setValue(id, color);
      refreshViews();
    });
  }
  menu->addSeparator();
  QAction *all = menu->addAction(tr("Em todas as camadas"));
  all->setCheckable(true);
  all->setChecked(mask.isWholeScene());
  connect(all, &QAction::triggered, handle, [handle](bool on) {
    OnionSkinMask osm = handle->getOnionSkinMask();
    osm.setIsWholeScene(on);
    handle->setOnionSkinMask(osm);
    handle->notifyOnionSkinMaskChanged();
  });
}

void ViewerBar::paintEvent(QPaintEvent *) {
  QPainter p(this);
  p.fillRect(rect(), Atrito::paperColor());
}

void ViewerBar::showEvent(QShowEvent *) { refresh(); }

void ViewerBar::refresh() {
  if (!isVisible()) return;
  TTool *tool          = toolHandle()->getTool();
  const std::string id = tool ? tool->getName() : std::string();
  const bool camera    = id == T_Camera;
  const bool guides =
      !camera && (id == T_Perspective || AtritoPerspective::instance()->data().m_placed);
  for (AtritoButton *button : m_cameraButtons) button->setVisible(camera);
  for (AtritoButton *button : m_drawingButtons) button->setVisible(!camera);
  m_snapButton->setVisible(guides);
  m_guidesButton->setVisible(guides);
  // without room for everything, the menu has the rest
  m_paperButton->show();
  m_fitButton->show();
  m_throughButton->setChecked(m_viewer->isCameraView());
  m_fitButton->setText(camera ? tr("Ajustar à câmera") : tr("Ajustar ao vídeo"));
  // in small windows the less used ones go away, instead of cutting the names
  const std::vector<QWidget *> order = {
      m_drawingButtons[3], m_paperButton, m_drawingButtons[2], m_guidesButton,
      m_drawingButtons[1], m_drawingButtons[0], m_fitButton};
  for (QWidget *widget : order) {
    int needed = 20;
    for (QWidget *child :
         findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly))
      if (!child->isHidden())
        needed += std::min(child->sizeHint().width(), child->maximumWidth()) + 8;
    if (needed <= width()) break;
    widget->hide();
  }
}

void ViewerBar::resizeEvent(QResizeEvent *e) {
  QWidget::resizeEvent(e);
  refresh();
}

//=============================================================================
// InfoBar
//-----------------------------------------------------------------------------

InfoBar::InfoBar(QWidget *parent) : QWidget(parent), m_viewer(nullptr) {
  setFixedHeight(26);
  setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
  setFont(Atrito::textFont(13));
  TApp *app = TApp::instance();
  connect(app, SIGNAL(activeViewerChanged()), this, SLOT(onViewerChanged()));
  connect(toolHandle(), SIGNAL(toolSwitched()), this, SLOT(refresh()));
  connect(toolHandle(), SIGNAL(toolChanged()), this, SLOT(refresh()));
  connect(app->getCurrentScene(), SIGNAL(sceneSwitched()), this,
          SLOT(refresh()));
  connect(app->getCurrentScene(), SIGNAL(sceneChanged()), this,
          SLOT(refresh()));
  connect(app->getCurrentScene(), SIGNAL(nameSceneChanged()), this,
          SLOT(refresh()));
  QTimer *timer = new QTimer(this);
  connect(timer, SIGNAL(timeout()), this, SLOT(refresh()));
  timer->start(10000);
}

void InfoBar::onViewerChanged() {
  SceneViewer *viewer = TApp::instance()->getActiveViewer();
  if (viewer == m_viewer) return;
  if (m_viewer) {
    m_viewer->removeEventFilter(this);
    disconnect(m_viewer, nullptr, this, nullptr);
  }
  m_viewer = viewer;
  if (!viewer) return;
  viewer->installEventFilter(this);
  connect(viewer, &QObject::destroyed, this, [this]() { m_viewer = nullptr; });
  connect(viewer, SIGNAL(onZoomChanged()), this, SLOT(refresh()));
  refresh();
}

bool InfoBar::eventFilter(QObject *object, QEvent *e) {
  QPointF pos;
  if (e->type() == QEvent::MouseMove)
    pos = static_cast<QMouseEvent *>(e)->localPos();
  else if (e->type() == QEvent::TabletMove)
    pos = static_cast<QTabletEvent *>(e)->posF();
  else
    return false;
  ToonzScene *scene = TApp::instance()->getCurrentScene()->getScene();
  TCamera *camera   = scene ? scene->getCurrentCamera() : nullptr;
  if (object != m_viewer || !camera || m_viewer->is3DView()) return false;
  const TPointD p      = m_viewer->winToWorld(pos * m_viewer->devicePixelRatioF());
  const TRectD area    = camera->getStageRect();
  const TDimension res = camera->getRes();
  if (area.getLx() <= 0 || area.getLy() <= 0) return false;
  const QString text =
      QString("X %1  Y %2")
          .arg((int)std::floor((p.x - area.x0) / area.getLx() * res.lx))
          .arg((int)std::floor((area.y1 - p.y) / area.getLy() * res.ly));
  if (text != m_position) {
    m_position = text;
    update();
  }
  return false;
}

void InfoBar::refresh() {
  static const QHash<QString, QString> hints = {
      {T_Brush, tr("desenha à mão livre, com a pressão da caneta")},
      {T_Geometric, tr("arraste para fazer a forma; Shift deixa regular")},
      {T_Type, tr("clique no desenho e escreva")},
      {T_Eraser, tr("apaga linhas e áreas")},
      {T_Selection,
       tr("arraste em volta para escolher; depois mova, gire ou aumente")},
      {T_Fill, tr("preenche a área fechada com a cor atual")},
      {T_PaintBrush, tr("pinta sem cobrir a linha")},
      {T_Tape, tr("fecha os buracos da linha, para o balde não vazar")},
      {T_StylePicker, tr("clique num traço ou área para usar a cor dela")},
      {T_RGBPicker, tr("pega qualquer cor da tela")},
      {T_Move, tr("arraste para mover a camada ou a pasta inteira")},
      {T_Camera, tr("arraste a moldura para mover, os cantos para aproximar, "
                    "a bolinha para girar")},
      {T_Perspective,
       tr("arraste o horizonte e os pontos de fuga; depois é só desenhar")},
      {T_Symmetry, tr("repete o traço do outro lado do eixo")},
      {T_Ruler, tr("arraste para medir distância e ângulo")},
      {T_Zoom, tr("arraste para aproximar e afastar")},
      {T_Rotate, tr("arraste para girar a tela, sem mexer no desenho")},
      {T_Hand, tr("arraste para andar pela tela")},
  };
  TTool *tool = toolHandle()->getTool();
  if (tool) {
    const QString id = QString::fromStdString(tool->getName());
    m_hint           = BrushPane::toolName(tool);
    QAction *action =
        CommandManager::instance()->getAction(tool->getName().c_str());
    if (action && !action->shortcut().isEmpty())
      m_hint += " (" + action->shortcut().toString(QKeySequence::NativeText) +
                ")";
    const int finding = AtritoPerspective::instance()->m_finding;
    if (id == T_Perspective && finding >= 0)
      m_hint = tr("Ponto de fuga %1 de %2: risque, por cima do desenho, duas "
                  "linhas que vão para o mesmo lugar")
                   .arg(finding + 1)
                   .arg(AtritoPerspective::instance()->data().m_points);
    else if (hints.contains(id))
      m_hint += ": " + hints.value(id);
  }
  if (m_viewer) {
    TAffine aff = m_viewer->getViewMatrix() *
                  m_viewer->getNormalZoomScale().inv();
    m_zoom = tr("Zoom %1 %")
                 .arg(qRound(100 * std::sqrt(std::abs(aff.det()))));
  }
  TSceneHandle *handle = TApp::instance()->getCurrentScene();
  ToonzScene *scene    = handle->getScene();
  if (scene && scene->getCurrentCamera()) {
    const TDimension size = scene->getCurrentCamera()->getRes();
    m_size = QString("%1 %2 %3").arg(size.lx).arg(QChar(0xd7)).arg(size.ly);
    const QFileInfo file(
        scene->decodeFilePath(scene->getScenePath()).getQString());
    if (scene->isUntitled() || !file.exists())
      m_saved = tr("Ainda não foi salvo");
    else {
      const qint64 seconds =
          file.lastModified().secsTo(QDateTime::currentDateTime());
      m_saved = seconds < 60     ? tr("Salvo agora há pouco")
                : seconds < 7200 ? tr("Salvo há %1 min").arg(seconds / 60)
                                 : tr("Salvo há %1 horas").arg(seconds / 3600);
    }
  }
  update();
}

void InfoBar::paintEvent(QPaintEvent *) {
  QPainter p(this);
  const AtritoLook &look = atritoLook();
  p.fillRect(rect(), look.body);
  p.fillRect(0, 0, width(), 1, look.outline);
  p.fillRect(0, 1, width(), 1, look.light);
  int right      = width() - 6;
  auto cell      = [&](int left, int end, const QString &text) {
    const QRect box(left, 4, end - left, 20);
    p.fillRect(box, look.light);
    p.fillRect(box.adjusted(0, 0, -1, -1), look.shade);
    p.fillRect(box.adjusted(1, 1, -1, -1), look.body);
    p.setPen(look.ink);
    p.drawText(box.adjusted(9, 0, -6, 0),
               Qt::AlignVCenter | Qt::AlignLeft | Qt::TextSingleLine,
               fontMetrics().elidedText(text, Qt::ElideRight, box.width() - 14));
  };
  const std::pair<QString, int> cells[] = {{m_saved, 170},
                                           {m_size, 108},
                                           {m_zoom, 98},
                                           {m_position, 130}};
  for (const auto &item : cells) {
    cell(right - item.second, right, item.first);
    right -= item.second + 4;
  }
  cell(6, right, m_hint);
}

//=============================================================================
// FunctionSearch
//-----------------------------------------------------------------------------

FunctionSearch::FunctionSearch(QWidget *parent) : QLineEdit(parent) {
  setObjectName("FunctionSearch");
  setFont(Atrito::textFont(14));
  setFixedHeight(28);
  setMinimumWidth(120);
  setMaximumWidth(290);
  setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
  setPlaceholderText(tr("Procurar função: inverter, alisar..."));
  setTextMargins(28, 0, 0, 0);
  setFocusPolicy(Qt::ClickFocus);
  m_list = new QListWidget(window());
  m_list->setObjectName("FunctionList");
  m_list->setFont(Atrito::textFont(14));
  m_list->setWindowFlags(Qt::ToolTip | Qt::FramelessWindowHint);
  m_list->setFocusPolicy(Qt::NoFocus);
  m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  m_list->setAttribute(Qt::WA_ShowWithoutActivating);
  m_list->hide();
  connect(this, SIGNAL(textEdited(const QString &)), this, SLOT(search()));
  connect(m_list, &QListWidget::itemClicked, this, [this]() { run(); });
}

void FunctionSearch::paintEvent(QPaintEvent *e) {
  {
    QPainter p(this);
    Atrito::drawWell(p, rect());
  }
  QLineEdit::paintEvent(e);
  QPainter p(this);
  const QColor ink = Atrito::inkColor();
  p.translate(10, height() / 2 - 6);
  for (const QRect &r :
       {QRect(3, 0, 5, 2), QRect(1, 2, 2, 5), QRect(8, 2, 2, 5),
        QRect(3, 7, 5, 2), QRect(9, 8, 2, 2), QRect(11, 10, 2, 2)})
    p.fillRect(r, ink);
}

void FunctionSearch::search() {
  m_list->clear();
  const QStringList words =
      withoutAccents(text()).split(' ', Qt::SkipEmptyParts);
  if (words.isEmpty()) {
    m_list->hide();
    return;
  }
  QSet<QString> seen;
  std::vector<std::pair<int, QAction *>> found;
  for (int type = MenuFileCommandType; type <= VisualizationButtonCommandType;
       type++) {
    std::vector<QAction *> actions;
    CommandManager::instance()->getActions((CommandType)type, actions);
    for (QAction *action : actions) {
      const QString name = withoutAccents(action->text());
      if (name.isEmpty() || seen.contains(name)) continue;
      // put away for now: they come back when they are ready
      static const QSet<QAction *> away = []() {
        QSet<QAction *> actions;
        for (const char *id :
             {T_Skeleton, T_Plastic, T_Hook, T_Tracker, MI_Tracking,
              MI_OpenSchematic, MI_InsertFx, MI_FxParamEditor, MI_NewOutputFx,
              MI_OpenStopMotionPanel})
          actions.insert(CommandManager::instance()->getAction(id));
        return actions;
      }();
      if (type == StopMotionCommandType || away.contains(action)) continue;
      bool all = true;
      for (const QString &word : words) all = all && name.contains(word);
      if (!all) continue;
      seen.insert(name);
      // the ones that start with it first
      found.push_back({name.startsWith(words[0])            ? 0
                       : name.contains(' ' + words[0])      ? 1
                                                            : 2,
                       action});
    }
  }
  std::stable_sort(found.begin(), found.end(),
                   [](const std::pair<int, QAction *> &a,
                      const std::pair<int, QAction *> &b) {
                     return a.first < b.first;
                   });
  if (found.size() > 12) found.resize(12);
  for (auto &item : found) {
    QAction *action = item.second;
    QString label   = action->text().remove('&');
    if (!action->shortcut().isEmpty())
      label += "   (" + action->shortcut().toString(QKeySequence::NativeText) +
               ")";
    QListWidgetItem *row = new QListWidgetItem(label, m_list);
    row->setData(Qt::UserRole, QVariant::fromValue((void *)action));
    if (!action->isEnabled()) row->setFlags(Qt::NoItemFlags);
  }
  if (found.empty()) {
    QListWidgetItem *row =
        new QListWidgetItem(tr("Nenhuma função com esse nome"), m_list);
    row->setFlags(Qt::NoItemFlags);
  } else
    m_list->setCurrentRow(0);
  m_list->setGeometry(QRect(mapToGlobal(QPoint(0, height() + 2)),
                            QSize(std::max(width(), 340),
                                  m_list->count() * 26 + 8)));
  m_list->show();
  m_list->raise();
}

void FunctionSearch::run() {
  QListWidgetItem *item = m_list->currentItem();
  if (!item) return;
  QAction *action =
      static_cast<QAction *>(item->data(Qt::UserRole).value<void *>());
  m_list->hide();
  clear();
  clearFocus();
  if (action && action->isEnabled()) action->trigger();
}

void FunctionSearch::keyPressEvent(QKeyEvent *e) {
  switch (e->key()) {
  case Qt::Key_Return:
  case Qt::Key_Enter:
    if (m_list->isVisible()) run();
    return;
  case Qt::Key_Escape:
    m_list->hide();
    clear();
    clearFocus();
    return;
  case Qt::Key_Down:
  case Qt::Key_Up:
    if (m_list->count() > 0)
      m_list->setCurrentRow(qBound(
          0, m_list->currentRow() + (e->key() == Qt::Key_Down ? 1 : -1),
          m_list->count() - 1));
    return;
  default:
    QLineEdit::keyPressEvent(e);
  }
}

void FunctionSearch::focusInEvent(QFocusEvent *e) {
  QLineEdit::focusInEvent(e);
  if (!text().isEmpty()) search();
}

void FunctionSearch::focusOutEvent(QFocusEvent *e) {
  QLineEdit::focusOutEvent(e);
  m_list->hide();
}
