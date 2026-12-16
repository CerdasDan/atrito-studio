

#include "toolbar.h"
#include "atritobranding.h"
#include "atritowidgets.h"
#include "tapp.h"
#include "pane.h"
#include "floatingpanelcommand.h"
#include "tools/toolhandle.h"
#include "tools/tool.h"
#include "tools/toolcommandids.h"
#include "toonzqt/menubarcommand.h"
#include "toonzqt/gutil.h"
#include "menubarcommandids.h"

#include "toonz/txshleveltypes.h"
#include "toonz/txshlevelhandle.h"
#include "toonz/tframehandle.h"
#include "toonz/txsheethandle.h"
#include "toonz/txshcell.h"
#include "toonz/txshsimplelevel.h"
#include "toonz/tcolumnhandle.h"
#include "toonz/preferences.h"
#include "toonz/tscenehandle.h"

// TnzBase includes
#include "tenv.h"

#include <QLabel>
#include <QPainter>
#include <QScrollArea>
#include <QToolTip>
#include <QAction>
#include <QToolButton>
#include <QVBoxLayout>
#include <QGridLayout>
#include <QObject>
#include <QContextMenuEvent>
#include <QStyle>

TEnv::IntVar ShowAllToolsToggle("ShowAllToolsToggle", 1);

//=============================================================================
// Atrito Studio: the tools by what they are for, each with its explanation
//-----------------------------------------------------------------------------

namespace {

struct ToolInfo {
  const char *m_id, *m_name, *m_text;
};
struct ToolGroup {
  const char *m_name;
  std::vector<ToolInfo> m_tools;
};

const std::vector<ToolGroup> &toolGroups() {
  static const std::vector<ToolGroup> groups = {
      {QT_TRANSLATE_NOOP("Toolbar", "Desenhar"),
       {{T_Brush, "Pincel", "Desenha à mão livre, com a pressão da caneta."},
        {T_Geometric, "Formas", "Retângulo, círculo, reta, curva e polígono."},
        {T_Type, "Texto", "Escreve com as fontes do computador."},
        {T_Eraser, "Borracha", "Apaga linhas e áreas."},
        {T_Selection, "Seleção",
         "Escolhe uma parte do desenho para mover, girar ou aumentar."}}},
      {QT_TRANSLATE_NOOP("Toolbar", "Pintar"),
       {{T_Fill, "Balde", "Preenche uma área fechada com a cor atual."},
        {T_PaintBrush, "Pincel de pintura",
         "Pinta sem cobrir a linha. Só em camadas de pixel."},
        {T_Tape, "Fita",
         "Fecha os buracos da linha, para o balde não vazar."},
        {T_StylePicker, "Pegar cor do desenho",
         "Clique num traço ou numa área para usar a cor dela."},
        {T_RGBPicker, "Conta-gotas",
         "Pega qualquer cor da tela e põe na cor atual."}}},
      {QT_TRANSLATE_NOOP("Toolbar", "Corrigir linha"),
       {{T_ControlPointEditor, "Pontos",
         "Ajusta a linha pelos pontos dela. Só em vetor."},
        {T_Pump, "Engrossar",
         "Engrossa ou afina um trecho da linha. Só em vetor."},
        {T_Pinch, "Puxar", "Puxa um trecho da linha. Só em vetor."},
        {T_Magnet, "Ímã",
         "Empurra e puxa várias linhas de uma vez. Só em vetor."},
        {T_Bender, "Dobrar", "Curva as linhas em volta de um ponto. Só em "
                             "vetor."},
        {T_Iron, "Alisar", "Tira os tremidos da linha. Só em vetor."},
        {T_Cutter, "Cortar", "Corta a linha em duas. Só em vetor."}}},
      {QT_TRANSLATE_NOOP("Toolbar", "Animar"),
       {{T_Edit, "Mover camada",
         "Move, gira e aumenta a camada inteira. Cada mudança vira um "
         "quadro-chave."},
        {T_Skeleton, "Esqueleto",
         "Liga as partes de um personagem, como osso e articulação."},
        {T_Plastic, "Malha",
         "Dobra um desenho pronto como se fosse de borracha. Boa para cabelo "
         "e roupa."},
        {T_Hook, "Gancho",
         "Marca o ponto em que uma camada se prende a outra."},
        {T_Tracker, "Rastrear",
         "Segue um ponto da imagem ao longo dos quadros."}}},
      {QT_TRANSLATE_NOOP("Toolbar", "Guias"),
       {{T_PerspectiveGrid, "Perspectiva",
         "Monta uma grade de perspectiva para desenhar por cima."},
        {T_Symmetry, "Simetria", "Repete o traço do outro lado do eixo."},
        {T_Ruler, "Régua", "Mede distâncias e ângulos no desenho."}}},
      {QT_TRANSLATE_NOOP("Toolbar", "Ver"),
       {{T_Zoom, "Zoom", "Aproxima e afasta a tela."},
        {T_Rotate, "Girar a tela", "Gira a tela, sem mexer no desenho."},
        {T_Hand, "Mão", "Arrasta a tela."}}}};
  return groups;
}

//-----------------------------------------------------------------------------

class ToolGridButton final : public QToolButton {
  ToolInfo m_info;

public:
  ToolGridButton(QWidget *parent, const ToolInfo &info)
      : QToolButton(parent), m_info(info) {}

protected:
  void paintEvent(QPaintEvent *) override {
    QPainter p(this);
    const bool on   = isChecked() || isDown();
    const QRect box = rect().adjusted(2, 2, -2, -2);
    const QColor ink =
        isEnabled() ? Atrito::inkColor() : QColor(0x75, 0x75, 0x75);
    p.fillRect(box, on             ? ink
                    : underMouse() ? Atrito::hoverColor()
                                   : Atrito::paperColor());
    Atrito::drawFrame(p, box, ink);
    QRect area(QPoint(), iconSize());
    area.moveCenter(box.center());
    icon().paint(&p, area, Qt::AlignCenter,
                 isEnabled() ? QIcon::Normal : QIcon::Disabled,
                 on ? QIcon::On : QIcon::Off);
  }
  bool event(QEvent *e) override {
    if (e->type() != QEvent::ToolTip) return QToolButton::event(e);
    const QString shortcut =
        defaultAction()
            ? defaultAction()->shortcut().toString(QKeySequence::NativeText)
            : QString();
    QString text = "<table width='230'><tr><td><b>" +
                   QObject::tr(m_info.m_name) + "</b></td>";
    if (!shortcut.isEmpty())
      text += "<td align='right'><font color='#edff00'>" +
              QObject::tr("Atalho: %1").arg(shortcut.toHtmlEscaped()) +
              "</font></td>";
    text += "</tr><tr><td colspan='2'>" + QObject::tr(m_info.m_text);
    if (!isEnabled())
      text += "<br><i>" +
              QObject::tr("Não funciona na camada ou no quadro atual.") +
              "</i>";
    text += "</td></tr></table>";
    QToolTip::showText(mapToGlobal(QPoint(width() + 4, 0)), text, this);
    return true;
  }
};

}  // namespace

//=============================================================================
// Toolbar
//-----------------------------------------------------------------------------

Toolbar::Toolbar(QWidget *parent, bool isViewerToolbar)
    : QToolBar(parent)
    , m_isExpanded(ShowAllToolsToggle != 0)
    , m_isViewerToolbar(isViewerToolbar)
    , m_isVertical(true) {
  // Fondamentale per lo style sheet
  setObjectName("toolBar");

  if (m_isViewerToolbar) m_isVertical = false;

  m_panel      = dynamic_cast<TPanel *>(parent);
  if (m_panel) m_panel->resize(hasGroups() ? 140 : 44, 780);

  setMovable(false);
  setIconSize(QSize(20, 20));
  setToolButtonStyle(Qt::ToolButtonIconOnly);

  m_moreButton   = findChild<QToolButton *>("qt_toolbar_ext_button");

  m_expandButton = new QToolButton(this);
  m_expandButton->setObjectName("expandButton");
  m_expandButton->setCheckable(true);
  m_expandButton->setChecked(m_isExpanded);
  m_expandButton->hide();
  m_expandAction = addWidget(m_expandButton);

  connect(m_expandButton, SIGNAL(toggled(bool)), this,
          SLOT(setIsExpanded(bool)));

  updateOrientation(m_isVertical);
}

//-----------------------------------------------------------------------------
/*! Layout the tool buttons according to the state of the expandButton
 */
void Toolbar::updateToolbar() {
  TApp *app                 = TApp::instance();
  TFrameHandle *frameHandle = app->getCurrentFrame();

  if (frameHandle->isPlaying()) return;

  TXshLevelHandle *currlevel = app->getCurrentLevel();
  TXshLevel *level           = currlevel ? currlevel->getLevel() : 0;
  int levelType              = level ? level->getType() : NO_XSHLEVEL;

  TColumnHandle *colHandle = app->getCurrentColumn();
  int colIndex             = colHandle->getColumnIndex();

  int rowIndex = frameHandle->getFrameIndex();

  if (Preferences::instance()->isAutoCreateEnabled() &&
      Preferences::instance()->isAnimationSheetEnabled()) {
    // If in an empty cell, find most recent level
    if (levelType == NO_XSHLEVEL) {
      TXsheetHandle *xshHandle = app->getCurrentXsheet();
      TXsheet *xsh             = xshHandle->getXsheet();

      if (colIndex >= 0 && !xsh->isColumnEmpty(colIndex)) {
        int r0, r1;
        xsh->getCellRange(colIndex, r0, r1);
        if (0 <= r0 && r0 <= r1) {
          // level type depends on previous occupied cell
          for (int r = std::min(r1, rowIndex); r >= r0; r--) {
            TXshCell cell = xsh->getCell(r, colIndex);
            if (cell.isEmpty()) continue;
            levelType = cell.m_level->getType();
            rowIndex  = r;
            break;
          }

          if (levelType == NO_XSHLEVEL) {
            TXshCell cell = xsh->getCell(r0, colIndex);
            levelType     = cell.m_level->getType();
            rowIndex      = r0;
          }
        }
      }
    }
  }

  m_toolbarLevel = levelType;

  TTool::ToolTargetType targetType = TTool::NoTarget;

  switch (m_toolbarLevel) {
  case OVL_XSHLEVEL:
    targetType = TTool::RasterImage;
    break;
  case TZP_XSHLEVEL:
    targetType = TTool::ToonzImage;
    break;
  case PLI_XSHLEVEL:
  default:
    targetType = TTool::VectorImage;
    break;
  case MESH_XSHLEVEL:
    targetType = TTool::MeshImage;
    break;
  }

  // Hide action for now
  for (int idx = 0; m_buttonLayout[idx].toolName; idx++) {
    if (m_buttonLayout[idx].action) removeAction(m_buttonLayout[idx].action);
  }

  removeAction(m_expandAction);

  int levelBasedDisplay = Preferences::instance()->getLevelBasedToolsDisplay();

  const bool inGroups = hasGroups();
  QList<QAction *> gridTools;

  bool actionEnabled     = false;
  ToolHandle *toolHandle = TApp::instance()->getCurrentTool();

  for (int idx = 0; m_buttonLayout[idx].toolName; idx++) {
    TTool *tool = TTool::getTool(m_buttonLayout[idx].toolName, targetType);
    if (tool) tool->updateEnabled(rowIndex, colIndex);
    bool enable =
        !levelBasedDisplay ? true : (!tool ? actionEnabled : tool->isEnabled());

    // Plastic tool should always be available so you can create a mesh
    if (!enable && !strncmp(m_buttonLayout[idx].toolName, T_Plastic, 9) &&
        (m_toolbarLevel & LEVELCOLUMN_XSHLEVEL))
      enable = true;

    if (!m_isExpanded && m_buttonLayout[idx].collapsible) continue;
    if (inGroups && m_buttonLayout[idx].isSeparator) continue;

    if (!m_buttonLayout[idx].action) {
      if (m_buttonLayout[idx].isSeparator)
        m_buttonLayout[idx].action = addSeparator();
      else
        m_buttonLayout[idx].action =
            CommandManager::instance()->getAction(m_buttonLayout[idx].toolName);
    }

    if (levelBasedDisplay != 2)
      m_buttonLayout[idx].action->setEnabled(enable);
    else if (!enable)
      continue;

    if (inGroups) {
      if (m_buttonLayout[idx].action)
        gridTools.append(m_buttonLayout[idx].action);
      continue;
    }

    actionEnabled = addAction(m_buttonLayout[idx].action) || actionEnabled;

    if (m_buttonLayout[idx].isSeparator) actionEnabled = false;
  }

  if (inGroups) fillGrid(gridTools);
  if (m_gridAction) m_gridAction->setVisible(inGroups);

  addAction(m_expandAction);

  if (m_isExpanded) {
    m_expandButton->setArrowType(
        (orientation() == Qt::Vertical) ? Qt::UpArrow : Qt::LeftArrow);
    m_expandButton->setToolTip(tr("Collapse toolbar"));
  } else {
    m_expandButton->setArrowType(
        (orientation() == Qt::Vertical) ? Qt::DownArrow : Qt::RightArrow);
    m_expandButton->setToolTip(tr("Expand toolbar"));
  }

  update();
}

//----------------------------------------------------------------------------

void Toolbar::setIsExpanded(bool expand) {
  m_isExpanded       = expand;
  ShowAllToolsToggle = (expand) ? 1 : 0;
  updateToolbar();
}

//-----------------------------------------------------------------------------

Toolbar::~Toolbar() {}

//-----------------------------------------------------------------------------

bool Toolbar::hasGroups() const {
  return m_isVertical && !m_isViewerToolbar && isOneBitTheme();
}

//-----------------------------------------------------------------------------

void Toolbar::fillGrid(const QList<QAction *> &tools) {
  // The toolbar is updated at every frame change: rebuild only when needed
  if (m_grid && tools == m_gridTools) return;
  m_gridTools = tools;

  // On a small screen the tools scroll
  QScrollArea *area = static_cast<QScrollArea *>(m_grid);
  if (!area) {
    area = new QScrollArea(this);
    area->setObjectName("toolGridArea");
    area->setFrameShape(QFrame::NoFrame);
    area->setWidgetResizable(true);
    area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    area->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    area->setMinimumHeight(120);
    m_grid       = area;
    m_gridAction = insertWidget(m_expandAction, m_grid);
  }

  QWidget *content = new QWidget;
  content->setObjectName("toolGrid");
  QGridLayout *layout = new QGridLayout(content);
  layout->setContentsMargins(6, 6, 6, 6);
  layout->setHorizontalSpacing(6);
  layout->setVerticalSpacing(6);
  layout->setAlignment(Qt::AlignLeft | Qt::AlignTop);

  int row = 0;
  for (const ToolGroup &group : toolGroups()) {
    int count = 0;
    for (const ToolInfo &info : group.m_tools) {
      QAction *action = CommandManager::instance()->getAction(info.m_id);
      if (!action || !tools.contains(action)) continue;
      if (count == 0) {
        QLabel *label = new QLabel(tr(group.m_name), content);
        label->setObjectName("toolGroupLabel");
        QFont font = Atrito::textFont(14);
        font.setBold(true);
        label->setFont(font);
        layout->addWidget(label, row++, 0, 1, 3);
      }
      ToolGridButton *button = new ToolGridButton(content, info);
      button->setObjectName("toolGridButton");
      button->setDefaultAction(action);
      button->setToolButtonStyle(Qt::ToolButtonIconOnly);
      button->setIconSize(QSize(20, 20));
      button->setFixedSize(36, 36);
      button->setFocusPolicy(Qt::NoFocus);
      layout->addWidget(button, row + count / 3, count % 3);
      count++;
    }
    row += (count + 2) / 3;
  }
  area->setWidget(content);  // deletes the previous one
  content->show();
}

//-----------------------------------------------------------------------------

bool Toolbar::addAction(QAction *act) {
  if (!act) return false;
  QToolBar::addAction(act);
  return true;
}

//-----------------------------------------------------------------------------

void Toolbar::showEvent(QShowEvent *e) {
  TColumnHandle *columnHandle = TApp::instance()->getCurrentColumn();
  connect(columnHandle, SIGNAL(columnIndexSwitched()), this,
          SLOT(updateToolbar()));

  TFrameHandle *frameHandle = TApp::instance()->getCurrentFrame();
  connect(frameHandle, SIGNAL(frameSwitched()), this, SLOT(updateToolbar()));
  connect(frameHandle, SIGNAL(frameTypeChanged()), this, SLOT(updateToolbar()));

  TXsheetHandle *xsheetHandle = TApp::instance()->getCurrentXsheet();
  connect(xsheetHandle, SIGNAL(xsheetChanged()), this, SLOT(updateToolbar()));

  connect(TApp::instance()->getCurrentTool(), SIGNAL(toolSwitched()),
          SLOT(onToolChanged()));

  TXshLevelHandle *levelHandle = TApp::instance()->getCurrentLevel();
  connect(levelHandle, SIGNAL(xshLevelSwitched(TXshLevel *)), this,
          SLOT(updateToolbar()));

  connect(TApp::instance()->getCurrentScene(),
          SIGNAL(preferenceChanged(const QString &)), this,
          SLOT(onPreferenceChanged(const QString &)));
}

//-----------------------------------------------------------------------------

void Toolbar::hideEvent(QHideEvent *e) {
  disconnect(TApp::instance()->getCurrentLevel(), 0, this, 0);
  disconnect(TApp::instance()->getCurrentTool(), SIGNAL(toolSwitched()), this,
             SLOT(onToolChanged()));

  disconnect(TApp::instance()->getCurrentColumn(),
             SIGNAL(columnIndexSwitched()), this, SLOT(updateToolbar()));

  disconnect(TApp::instance()->getCurrentFrame(), SIGNAL(frameSwitched()), this,
             SLOT(updateToolbar()));
  disconnect(TApp::instance()->getCurrentFrame(), SIGNAL(frameTypeChanged()),
             this, SLOT(updateToolbar()));

  disconnect(TApp::instance()->getCurrentXsheet(), SIGNAL(xsheetChanged()),
             this, SLOT(updateToolbar()));

  disconnect(TApp::instance()->getCurrentScene(),
             SIGNAL(preferenceChanged(const QString &)), this,
             SLOT(onPreferenceChanged(const QString &)));
}

//-----------------------------------------------------------------------------

void Toolbar::contextMenuEvent(QContextMenuEvent *event) {
  if (m_isViewerToolbar) return;

  QMenu *menu             = new QMenu();

  QAction *toggleOrientation = menu->addAction(tr("Toggle Orientation"));
  connect(toggleOrientation, SIGNAL(triggered(bool)), this,
          SLOT(orientationToggled(bool)));

  toggleOrientation->setEnabled(m_panel->isFloating());

  menu->exec(event->globalPos());
}

//-----------------------------------------------------------------------------

void Toolbar::orientationToggled(bool ignore) {
  if (m_isViewerToolbar) return;

  updateOrientation(!m_isVertical);
}

void Toolbar::updateOrientation(bool isVertical) {
  bool wasVertical = m_isVertical;

  m_isVertical = isVertical;

  const int barWidth   = hasGroups() ? 136 : 34;
  const int panelWidth = barWidth + 10;

  if (!m_isViewerToolbar) {
    // Current dimensions
    int x = wasVertical ? m_panel->height() : m_panel->width();

    m_panel->setOrientation(m_isVertical);
    m_panel->setFixedWidth(m_isVertical ? panelWidth : QWIDGETSIZE_MAX);
    m_panel->setFixedHeight(m_isVertical ? QWIDGETSIZE_MAX : 44);
    m_panel->setMinimumHeight(44);
    if (m_isVertical)
      m_panel->resize(panelWidth, x);
    else
      m_panel->resize(x, 44);
  }

  setFixedWidth(m_isVertical ? barWidth : QWIDGETSIZE_MAX);
  setFixedHeight(m_isVertical ? QWIDGETSIZE_MAX : 34);
  setMinimumHeight(34);
  setOrientation(m_isVertical ? Qt::Vertical : Qt::Horizontal);
  setSizePolicy(QSizePolicy::Policy::Expanding,
                  QSizePolicy::Policy::Expanding);

//  m_moreButton->setIcon(m_isVertical ? m_moreDownIcon : m_moreIcon);
  m_moreButton->setObjectName(m_isVertical
                                  ? "qt_toolbar_ext_button_vertical"
                                  : "qt_toolbar_ext_button_horizontal");
  QStyle *s = m_moreButton->style();
  s->unpolish(m_moreButton);
  s->polish(m_moreButton);

  m_expandButton->setArrowType(m_isVertical ? Qt::DownArrow : Qt::RightArrow);
  updateToolbar();
}

// SaveLoadQSettings
void Toolbar::save(QSettings &settings, bool forPopupIni) const {
  UINT orientation = 0;
  orientation      = m_isVertical ? 1 : 0;
  settings.setValue("vertical", orientation);
}

void Toolbar::load(QSettings &settings) {
  UINT orientation = settings.value("vertical", 1).toUInt();
  m_isVertical     = orientation == 1;
  updateOrientation(m_isVertical);
}

//-----------------------------------------------------------------------------

void Toolbar::onToolChanged() {
  ToolHandle *toolHandle = TApp::instance()->getCurrentTool();
  TTool *tool            = toolHandle->getTool();
  std::string toolName   = tool->getName();
  QAction *act = CommandManager::instance()->getAction(toolName.c_str());
  if (!act || act->isChecked()) return;
  act->setChecked(true);
}

//-----------------------------------------------------------------------------

void Toolbar::onPreferenceChanged(const QString &prefName) {
  if (prefName == "ToolbarDisplay" || prefName.isEmpty()) updateToolbar();
}

//=============================================================================

OpenFloatingPanel openToolbarPane(MI_OpenToolbar, "ToolBar", "");
