#include "atritopanels.h"
#include "atritobranding.h"
#include "atritowidgets.h"

// Tnz6 includes
#include "tapp.h"
#include "menubarcommandids.h"
#include "sceneviewer.h"

// TnzTools includes
#include "tools/tool.h"
#include "tools/toolcommandids.h"
#include "tools/toolhandle.h"
#include "tools/tooloptions.h"

// TnzQt includes
#include "toonzqt/menubarcommand.h"

// TnzLib includes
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
#include <QCheckBox>
#include <QComboBox>
#include <QContextMenuEvent>
#include <QDoubleSpinBox>
#include <QFile>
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
#include <QVBoxLayout>

#include <cmath>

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
const int PresetHeight = 38;
}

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
  return QSize(150, PresetHeight * (int)m_items.size());
}

void PresetList::paintEvent(QPaintEvent *) {
  QPainter p(this);
  p.setFont(Atrito::textFont(14));
  for (int i = 0; i < (int)m_items.size(); i++) {
    const Item &item = m_items[i];
    const QRect row(0, i * PresetHeight, width(), PresetHeight);
    const bool on   = item.m_id == m_current;
    const QColor bg = on             ? Atrito::inkColor()
                      : i == m_hover ? Atrito::hoverColor()
                                     : Atrito::paperColor();
    const QColor fg = on ? Atrito::paperColor() : Atrito::inkColor();
    p.fillRect(row, bg);

    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.translate(12, row.y() + 7);
    QPainterPath stroke(QPointF(7, 16));
    stroke.cubicTo(18, 2, 26, 22, 36, 12);
    stroke.cubicTo(43, 5, 50, 6, 55, 11);
    p.setPen(QPen(fg, qBound(1.2, item.m_size, 13.0), Qt::SolidLine,
                  Qt::RoundCap));
    p.drawPath(stroke);
    p.restore();

    p.setPen(fg);
    const QRect text = row.adjusted(86, 0, -32, 0);
    p.drawText(text, Qt::AlignVCenter | Qt::AlignLeft,
               p.fontMetrics().elidedText(item.m_name, Qt::ElideRight,
                                          text.width()));
    if (item.m_number > 0)
      p.drawText(row.adjusted(0, 0, -12, 0), Qt::AlignVCenter | Qt::AlignRight,
                 QString::number(item.m_number));
  }
}

void PresetList::mousePressEvent(QMouseEvent *e) {
  const int i = e->pos().y() / PresetHeight;
  if (e->button() == Qt::LeftButton && i >= 0 && i < (int)m_items.size())
    emit chosen(QString(m_items[i].m_id));
}

void PresetList::contextMenuEvent(QContextMenuEvent *e) {
  const int i = e->pos().y() / PresetHeight;
  if (i >= 0 && i < (int)m_items.size())
    emit menuRequested(QString(m_items[i].m_id), e->globalPos());
}

void PresetList::mouseMoveEvent(QMouseEvent *e) {
  m_hover = e->pos().y() / PresetHeight;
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
  setFixedHeight(36);
  setCursor(Qt::PointingHandCursor);
  m_content->setVisible(open);
}

void FoldHeader::paintEvent(QPaintEvent *) {
  QPainter p(this);
  const QColor ink = Atrito::inkColor();
  p.fillRect(rect(), Atrito::paperColor());
  p.fillRect(0, 0, width(), 2, ink);
  p.setPen(ink);
  p.setFont(Atrito::textFont(14));
  p.drawText(rect().adjusted(12, 2, -32, 0), Qt::AlignVCenter | Qt::AlignLeft,
             m_text);
  QPolygonF arrow;
  if (m_content->isHidden())
    arrow << QPointF(0, 0) << QPointF(12, 0) << QPointF(6, 8);
  else
    arrow << QPointF(0, 8) << QPointF(12, 8) << QPointF(6, 0);
  p.setRenderHint(QPainter::Antialiasing);
  p.setPen(Qt::NoPen);
  p.setBrush(ink);
  p.drawPolygon(arrow.translated(width() - 24, 15));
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

bool BrushPane::hasOptions(TTool *tool) {
  if (!tool) return false;
  static const std::set<std::string> others = {
      T_Edit,    T_Selection, T_Skeleton,        T_Plastic, T_Hook,
      T_Tracker, T_Ruler,     T_PerspectiveGrid, T_Symmetry, T_Type,
      T_RGBPicker};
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
      {T_Skeleton, tr("Esqueleto")},
      {T_Plastic, tr("Malha")},
      {T_Hook, tr("Ganchos")},
      {T_Tracker, tr("Rastrear")},
      {T_Finger, tr("Borrar")},
      {T_PerspectiveGrid, tr("Perspectiva")},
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
                           {"Marcador", 12, 14, 8, 100}};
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
                  .arg(brush.m_name)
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
          : QStringList({"Nanquim", "Lapis", "Marcador"});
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
                          std::function<void(double)> set) {
  QWidget *parent = layout->parentWidget();
  QLabel *label   = new QLabel(text, parent);
  label->setFont(Atrito::textFont(14));
  AtritoSlider *slider = new AtritoSlider(parent);
  slider->setRange(0, 1000);
  NumberField *field = new NumberField(parent);
  field->setObjectName("AtritoField");
  field->setButtonSymbols(QAbstractSpinBox::NoButtons);
  field->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
  field->setFont(Atrito::textFont(14));
  field->setRange(min, max);
  field->setDecimals(integer ? 0 : 1);
  field->setFixedSize(48, 25);
  field->setKeyboardTracking(false);

  layout->addWidget(label);
  layout->addSpacing(4);
  QHBoxLayout *line = new QHBoxLayout;
  line->setSpacing(12);
  line->addWidget(slider, 1);
  line->addWidget(field);
  layout->addLayout(line);
  layout->addSpacing(14);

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
    QCheckBox *box = new QCheckBox(name, parent);
    box->setFont(Atrito::textFont(14));
    box->setFocusPolicy(Qt::NoFocus);
    layout->addWidget(box);
    layout->addSpacing(10);
    m_refreshers.push_back([=]() { box->setChecked(flag->getValue()); });
    connect(box, &QCheckBox::toggled, this, [=](bool on) {
      if (m_refreshing) return;
      flag->setValue(on);
      changed(flag);
    });
  } else if (TEnumProperty *choice = dynamic_cast<TEnumProperty *>(property)) {
    QLabel *label = new QLabel(name, parent);
    label->setFont(Atrito::textFont(14));
    QComboBox *combo = new QComboBox(parent);
    combo->setFont(Atrito::textFont(14));
    combo->setFixedHeight(26);
    combo->setFocusPolicy(Qt::NoFocus);
    combo->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    layout->addWidget(label);
    layout->addSpacing(4);
    layout->addWidget(combo);
    layout->addSpacing(12);
    m_refreshers.push_back([=]() {
      const TEnumProperty::Range &range = choice->getRange();
      const TEnumProperty::Items &items = choice->getItems();
      if (combo->count() != (int)range.size()) {
        combo->clear();
        for (size_t i = 0; i < range.size(); i++)
          combo->addItem(items[i].UIName.isEmpty()
                             ? QString::fromStdWString(range[i])
                             : items[i].UIName);
      }
      combo->setCurrentIndex(choice->getIndex());
    });
    connect(combo, QOverload<int>::of(&QComboBox::activated), this,
            [=](int index) {
              if (m_refreshing || index < 0 ||
                  index >= (int)choice->getRange().size())
                return;
              choice->setValue(std::wstring(choice->getRange()[index]));
              changed(choice);
            });
  }
}

//-----------------------------------------------------------------------------

void BrushPane::build() {
  m_refreshers.clear();
  if (parentWidget()) parentWidget()->setWindowTitle(toolName(m_tool));

  QWidget *content = new QWidget;
  content->setObjectName("BrushContent");
  QVBoxLayout *main = new QVBoxLayout(content);
  main->setContentsMargins(0, 4, 0, 0);
  main->setSpacing(0);

  auto box = [&](int top) {
    QWidget *widget     = new QWidget(content);
    QVBoxLayout *layout = new QVBoxLayout(widget);
    layout->setContentsMargins(12, top, 12, 4);
    layout->setSpacing(0);
    main->addWidget(widget);
    return layout;
  };
  auto line = [&]() {
    QFrame *rule = new QFrame(content);
    rule->setObjectName("LayersLine");
    rule->setFixedHeight(2);
    main->addWidget(rule);
  };
  auto section = [&](const QString &text) {
    QWidget *widget     = new QWidget(content);
    QVBoxLayout *layout = new QVBoxLayout(widget);
    layout->setContentsMargins(12, 6, 12, 4);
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

  if (!m_tool || !hasOptions(m_tool) || !group ||
      group->getPropertyCount() == 0) {
    if (m_tool && !hasOptions(m_tool))
      note(tr("As opções desta ferramenta ficam na barra acima do desenho."));
    else
      note(tr("Esta ferramenta não tem ajustes."));
  } else if (m_tool->getName() == T_Brush) {
    // favorites, and the others in a section
    TEnumProperty *preset = dynamic_cast<TEnumProperty *>(property("Preset:"));
    PresetList *top = new PresetList(content), *others = nullptr;
    main->addWidget(top);
    main->addSpacing(4);
    QVBoxLayout *all = section(tr("Todos os pincéis"));
    all->setContentsMargins(0, 0, 0, 10);
    others = new PresetList(all->parentWidget());
    all->addWidget(others);
    all->addSpacing(8);
    QHBoxLayout *saveLine = new QHBoxLayout;
    saveLine->setContentsMargins(12, 0, 12, 0);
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
                                                               : 4.0)
                                .toDouble();
        const int number = inFirst && first.size() < 3 ? first.size() + 1 : 0;
        (inFirst ? first : rest)
            .push_back({id, presetName(id), size * 0.86, number});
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

    line();
    QVBoxLayout *sliders = box(14);
    if (m_myPaint) {
      addProperty(sliders, property("ModifierSize"));
      addProperty(sliders, property("ModifierOpacity"));
    } else {
      addProperty(sliders, property("Size"));
      addProperty(sliders, property("Opacity"));
      if (!property("Opacity")) addProperty(sliders, property("Hardness:"));
    }
    addProperty(sliders, property("Smooth:"));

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
      dialogButton(ends, tr("Ponta do pincel..."), "Brush Tip");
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
    line();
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
    line();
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

  QRect square() const { return QRect(0, 0, width() - 38, height()); }
  QRect strip() const { return QRect(width() - 26, 0, 26, height()); }

public:
  ColorField(QWidget *parent)
      : QWidget(parent), m_h(0), m_s(0), m_v(0), m_drag(0), m_usable(false) {
    setFixedHeight(78);
  }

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
    const QColor ink = Atrito::inkColor();
    const QRect a = square().adjusted(2, 2, -2, -2),
                b = strip().adjusted(2, 2, -2, -2);
    p.fillRect(square(), ink);
    p.fillRect(strip(), ink);
    if (!m_usable) {
      p.fillRect(a, Atrito::paperColor());
      p.fillRect(b, Atrito::paperColor());
      return;
    }
    QLinearGradient colors(a.topLeft(), a.topRight());
    colors.setColorAt(0, Qt::white);
    colors.setColorAt(1, QColor::fromHsvF(m_h, 1, 1));
    p.fillRect(a, colors);
    QLinearGradient shade(a.topLeft(), a.bottomLeft());
    shade.setColorAt(0, QColor(0, 0, 0, 0));
    shade.setColorAt(1, Qt::black);
    p.fillRect(a, shade);
    QLinearGradient hues(b.topLeft(), b.bottomLeft());
    for (int i = 0; i <= 6; i++)
      hues.setColorAt(i / 6.0, QColor::fromHsvF((i % 6) / 6.0, 1, 1));
    p.fillRect(b, hues);

    const QPoint c(a.x() + m_s * (a.width() - 1),
                   a.y() + (1 - m_v) * (a.height() - 1));
    p.setClipRect(a);
    p.setPen(QPen(Qt::black, 1));
    p.drawRect(c.x() - 7, c.y() - 7, 13, 13);
    p.setPen(QPen(Qt::white, 2));
    p.drawRect(c.x() - 5, c.y() - 5, 10, 10);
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

  static const int Side = 34, Gap = 11, Margin = 5;

  int perRow() const {
    return std::max(1, (width() - 2 * Margin + Gap) / (Side + Gap));
  }
  QRect rectOf(int i) const {
    return QRect(Margin + i % perRow() * (Side + Gap),
                 Margin + i / perRow() * (Side + Gap), Side, Side);
  }
  int at(const QPoint &pos) const {
    for (int i = 0; i < (int)m_styles.size(); i++)
      if (rectOf(i).adjusted(-3, -3, 3, 3).contains(pos)) return i;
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
    const int rows = ((int)m_styles.size() + perRow() - 1) / perRow();
    setFixedHeight(std::max(1, rows) * (Side + Gap) - Gap + 2 * Margin);
  }

protected:
  void resizeEvent(QResizeEvent *) override { adjust(); }

  void paintEvent(QPaintEvent *) override {
    QPainter p(this);
    TPalette *palette = paletteHandle()->getPalette();
    if (!palette) return;
    const int current = paletteHandle()->getStyleIndex();
    const QColor ink = Atrito::inkColor(), paper = Atrito::paperColor();
    for (int i = 0; i < (int)m_styles.size(); i++) {
      const QRect box = rectOf(i);
      if (m_styles[i] < 0) {
        Atrito::drawFrame(p, box, ink);
        p.fillRect(box.center().x() - 6, box.center().y(), 14, 2, ink);
        p.fillRect(box.center().x(), box.center().y() - 6, 2, 14, ink);
        continue;
      }
      TColorStyle *style = palette->getStyle(m_styles[i]);
      if (m_styles[i] == current) {
        p.fillRect(box.adjusted(-5, -5, 5, 5), ink);
        p.fillRect(box.adjusted(-2, -2, 2, 2), paper);
      } else
        p.fillRect(box.adjusted(-2, -2, 2, 2), ink);
      const TPixel32 c = style->getMainColor();
      if (c.m < 255) {
        p.fillRect(box, Qt::white);
        for (int y = 0; y < Side; y += 8)
          for (int x = y % 16; x < Side; x += 16)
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

//=============================================================================
// ColorPane
//-----------------------------------------------------------------------------

ColorPane::ColorPane(QWidget *parent) : QFrame(parent) {
  setObjectName("ColorPane");
  QVBoxLayout *layout = new QVBoxLayout(this);
  layout->setContentsMargins(12, 12, 12, 8);
  layout->setSpacing(0);
  m_field = new ColorField(this);
  layout->addWidget(m_field);
  layout->addSpacing(12);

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
  layout->setSpacing(10);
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
  layout->addSpacing(-8);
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
  m_sizeLabel = new QLabel(this);
  m_sizeLabel->setFont(Atrito::textFont(14));
  layout->addWidget(m_sizeLabel);
  AtritoButton *fit = new AtritoButton(tr("Ajustar à tela"), this);
  layout->addWidget(fit);

  connect(m_flipButton, SIGNAL(clicked()), viewer, SLOT(flipX()));
  connect(viewer, SIGNAL(onFlipHChanged(bool)), m_flipButton,
          SLOT(setChecked(bool)));
  connect(fit, SIGNAL(clicked()), viewer, SLOT(fitToCamera()));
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
  p.fillRect(0, 0, width(), 2, Atrito::inkColor());
}

void ViewerBar::showEvent(QShowEvent *) { refresh(); }

void ViewerBar::refresh() {
  if (!isVisible()) return;
  ToonzScene *scene = TApp::instance()->getCurrentScene()->getScene();
  if (!scene || !scene->getCurrentCamera()) return;
  const TDimension size = scene->getCurrentCamera()->getRes();
  m_sizeLabel->setText(
      QString("%1 %2 %3").arg(size.lx).arg(QChar(0xd7)).arg(size.ly));
}

//=============================================================================
// FunctionSearch
//-----------------------------------------------------------------------------

FunctionSearch::FunctionSearch(QWidget *parent) : QLineEdit(parent) {
  setObjectName("FunctionSearch");
  setFont(Atrito::textFont(14));
  setFixedHeight(34);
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
  QLineEdit::paintEvent(e);
  QPainter p(this);
  p.setRenderHint(QPainter::Antialiasing);
  p.setPen(QPen(Atrito::inkColor(), 2));
  p.drawEllipse(QPointF(17, 15.5), 4.5, 4.5);
  p.drawLine(QPointF(20.5, 19), QPointF(25, 23.5));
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
