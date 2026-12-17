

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
  const char *m_id, *m_icon, *m_name, *m_text;
};
struct ToolGroup {
  const char *m_name;
  std::vector<ToolInfo> m_tools;
};

const std::vector<ToolGroup> &toolGroups() {
  static const std::vector<ToolGroup> groups = {
      {QT_TRANSLATE_NOOP("Toolbar", "Desenhar"),
       {{T_Brush, "brush", "Pincel", "Desenha à mão livre, com a pressão da caneta."},
        {T_Geometric, "geometric", "Formas", "Retângulo, círculo, reta, curva e polígono."},
        {T_Type, "type", "Texto", "Escreve com as fontes do computador."},
        {T_Eraser, "eraser", "Borracha", "Apaga linhas e áreas."},
        {T_Selection, "selection", "Seleção",
         "Escolhe uma parte do desenho para mover, girar ou aumentar."}}},
      {QT_TRANSLATE_NOOP("Toolbar", "Pintar"),
       {{T_Fill, "fill", "Balde", "Preenche uma área fechada com a cor atual."},
        {T_PaintBrush, "paintbrush", "Pincel de pintura",
         "Pinta sem cobrir a linha. Só em camadas de pixel."},
        {T_Tape, "tape", "Fita",
         "Fecha os buracos da linha, para o balde não vazar."},
        {T_StylePicker, "stylepicker", "Pegar cor do desenho",
         "Clique num traço ou numa área para usar a cor dela."},
        {T_RGBPicker, "rgbpicker", "Conta-gotas",
         "Pega qualquer cor da tela e põe na cor atual."}}},
      {QT_TRANSLATE_NOOP("Toolbar", "Linha em vetor"),
       {{T_ControlPointEditor, "controlpointeditor", "Pontos",
         "Ajusta a linha pelos pontos dela. Só em vetor."},
        {T_Pump, "pump", "Engrossar",
         "Engrossa ou afina um trecho da linha. Só em vetor."},
        {T_Pinch, "pinch", "Puxar", "Puxa um trecho da linha. Só em vetor."},
        {T_Magnet, "magnet", "Ímã",
         "Empurra e puxa várias linhas de uma vez. Só em vetor."},
        {T_Bender, "bender", "Dobrar", "Curva as linhas em volta de um ponto. Só em "
                             "vetor."},
        {T_Iron, "iron", "Alisar", "Tira os tremidos da linha. Só em vetor."},
        {T_Cutter, "cutter", "Cortar", "Corta a linha em duas. Só em vetor."}}},
      {QT_TRANSLATE_NOOP("Toolbar", "Mover"),
       {{T_Move, "animate", "Mover camada",
         "Move, gira e aumenta a camada ou a pasta inteira. Cada mudança vira "
         "um quadro-chave."},
        {T_Camera, "camera", "Câmera",
         "Move, gira e aproxima a câmera. Só muda o que aparece no vídeo."}}},
      {QT_TRANSLATE_NOOP("Toolbar", "Guias"),
       {{T_Perspective, "perspective_grid", "Perspectiva",
         "Guias de 1, 2 ou 3 pontos de fuga. O traço segue as guias sozinho."},
        {T_Symmetry, "symmetry", "Simetria", "Repete o traço do outro lado do eixo."},
        {T_Ruler, "ruler", "Régua", "Mede distâncias e ângulos no desenho."}}},
      {QT_TRANSLATE_NOOP("Toolbar", "Ver"),
       {{T_Zoom, "zoom", "Zoom", "Aproxima e afasta a tela."},
        {T_Rotate, "rotate", "Girar a tela", "Gira a tela, sem mexer no desenho."},
        {T_Hand, "hand", "Mão", "Arrasta a tela."}}}};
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
    const bool on = isChecked() || isDown();
    if (on)
      Atrito::drawPressed(p, rect());
    else
      Atrito::drawRaised(p, rect(),
                         underMouse() && isEnabled() ? Atrito::hoverColor()
                                                     : atritoLook().body);
    const QColor color = !isEnabled() ? atritoLook().off
                         : on         ? Atrito::Yellow
                                      : atritoLook().ink;
    p.drawPixmap((width() - 40) / 2, (height() - 40) / 2,
                 Atrito::pixelIcon(m_info.m_icon, color, 2));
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
  if (m_panel) m_panel->resize(hasGroups() ? 148 : 44, 780);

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
  const bool isVector = m_toolbarLevel == PLI_XSHLEVEL;
  if (m_grid && tools == m_gridTools && isVector == m_gridIsVector) return;
  m_gridTools    = tools;
  m_gridIsVector = isVector;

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
  layout->setContentsMargins(8, 7, 4, 6);
  layout->setHorizontalSpacing(0);
  layout->setVerticalSpacing(0);
  layout->setAlignment(Qt::AlignLeft | Qt::AlignTop);

  int row = 0;
  const bool vector = m_toolbarLevel == PLI_XSHLEVEL;
  for (const ToolGroup &group : toolGroups()) {
    // only where there are vectors to correct
    if (!vector && group.m_tools[0].m_id == std::string(T_ControlPointEditor))
      continue;
    int count = 0;
    for (const ToolInfo &info : group.m_tools) {
      QAction *action = CommandManager::instance()->getAction(info.m_id);
      if (!action || !tools.contains(action)) continue;
      if (count == 0) {
        QLabel *label = new QLabel(tr(group.m_name), content);
        label->setObjectName("toolGroupLabel");
        label->setFont(Atrito::textFont(13));
        label->setFixedHeight(row > 0 ? 28 : 21);
        label->setAlignment(Qt::AlignLeft | Qt::AlignBottom);
        label->setContentsMargins(1, 0, 0, 4);
        layout->addWidget(label, row++, 0, 1, 3);
      }
      ToolGridButton *button = new ToolGridButton(content, info);
      button->setObjectName("toolGridButton");
      button->setDefaultAction(action);
      button->setToolButtonStyle(Qt::ToolButtonIconOnly);
      button->setIconSize(QSize(20, 20));
      button->setFixedSize(44, 44);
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

  const int barWidth   = hasGroups() ? 144 : 34;
  // the panel loses 10 when it is docked, and gains the relief
  const int panelWidth = barWidth + (hasGroups() ? 14 : 10);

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
