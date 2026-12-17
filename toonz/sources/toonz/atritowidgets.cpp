#include "atritowidgets.h"
#include "atritobranding.h"

// Tnz6 includes
#include "menubarcommandids.h"

// TnzQt includes
#include "toonzqt/gutil.h"
#include "toonzqt/menubarcommand.h"

// TnzLib includes
#include "toonz/preferences.h"

// Qt includes
#include <QAction>
#include <QMouseEvent>
#include <QPainter>

//=============================================================================

namespace Atrito {

QColor inkColor() {
  return Preferences::instance()->getIconTheme() ? Qt::black : Qt::white;
}

QColor paperColor() {
  const bool dark = !Preferences::instance()->getIconTheme();
  if (isOneBitTheme()) return dark ? Qt::black : Qt::white;
  return dark ? QColor(56, 56, 56) : QColor(224, 224, 224);
}

QColor hoverColor() {
  return Preferences::instance()->getIconTheme() ? QColor(0xd4, 0xd4, 0xd4)
                                                 : QColor(0x38, 0x38, 0x38);
}

void drawFrame(QPainter &p, const QRect &rect, const QColor &color) {
  const int x = rect.x(), y = rect.y(), w = rect.width(), h = rect.height();
  p.fillRect(x, y - 2, w, 2, color);
  p.fillRect(x, y + h, w, 2, color);
  p.fillRect(x - 2, y, 2, h, color);
  p.fillRect(x + w, y, 2, h, color);
}

}  // namespace Atrito

//=============================================================================
// AtritoButton
//-----------------------------------------------------------------------------

AtritoButton::AtritoButton(const QString &text, QWidget *parent)
    : QAbstractButton(parent), m_filled(false), m_double(false), m_hover(false) {
  setText(text);
  setFont(Atrito::textFont(14));
  setFocusPolicy(Qt::NoFocus);
  setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
}

//-----------------------------------------------------------------------------

AtritoButton *AtritoButton::forCommand(const char *commandId,
                                       const QString &text, QWidget *parent) {
  AtritoButton *button = new AtritoButton(text, parent);
  QAction *action      = CommandManager::instance()->getAction(commandId);
  if (!action) {
    button->setEnabled(false);
    return button;
  }
  auto refresh = [button, action]() {
    button->setCheckable(action->isCheckable());
    if (action->isCheckable()) button->setChecked(action->isChecked());
    button->setEnabled(action->isEnabled());
    QString tip = action->text().remove('&');
    if (!action->shortcut().isEmpty())
      tip += "  (" + action->shortcut().toString(QKeySequence::NativeText) +
             ")";
    if (!button->m_help.isEmpty()) tip += "\n" + button->m_help;
    button->setToolTip(tip);
  };
  refresh();
  connect(action, &QAction::changed, button, refresh);
  connect(action, &QAction::toggled, button, refresh);
  connect(button, &QAbstractButton::clicked, button, [action, refresh]() {
    action->trigger();
    refresh();
  });
  return button;
}

//-----------------------------------------------------------------------------

void AtritoButton::setHelp(const QString &help) {
  m_help = help;
  setToolTip(toolTip() + "\n" + help);
}

void AtritoButton::setIconPath(const QPainterPath &path) {
  m_icon = path;
  update();
}

void AtritoButton::setFilled(bool on) {
  m_filled = on;
  update();
}

void AtritoButton::setDoubleFrame(bool on) {
  m_double = on;
  updateGeometry();
  update();
}

//-----------------------------------------------------------------------------

QSize AtritoButton::sizeHint() const {
  const int frame = m_double ? 12 : 4;
  if (!m_icon.isEmpty()) return QSize(34 + frame, 28 + frame);
  return QSize(fontMetrics().horizontalAdvance(text()) + 24 + frame,
               26 + frame);
}

QSize AtritoButton::minimumSizeHint() const {
  QSize size = sizeHint();
  if (m_icon.isEmpty()) size.setWidth(size.width() - 16);
  return size;
}

//-----------------------------------------------------------------------------

void AtritoButton::paintEvent(QPaintEvent *) {
  QPainter p(this);
  const bool on    = m_filled || isChecked() || isDown();
  const QColor ink = isEnabled() ? Atrito::inkColor() : QColor(0x75, 0x75, 0x75);
  const QColor paper = Atrito::paperColor();
  QRect box          = rect().adjusted(2, 2, -2, -2);
  if (m_double) {
    p.fillRect(rect(), ink);
    p.fillRect(rect().adjusted(2, 2, -2, -2), paper);
    // the corners of the inner frame are joined to the outer one
    for (int i = 0; i < 4; i++)
      p.fillRect(i & 1 ? width() - 6 : 2, i & 2 ? height() - 6 : 2, 4, 4, ink);
    box = rect().adjusted(6, 6, -6, -6);
  }
  p.fillRect(box, on ? ink : (m_hover && isEnabled()) ? Atrito::hoverColor()
                                                      : paper);
  Atrito::drawFrame(p, box, ink);

  const QColor fg = on ? paper : ink;
  if (!m_icon.isEmpty()) {
    p.setRenderHint(QPainter::Antialiasing);
    const QPointF center = QRectF(box).center();
    p.translate(center.x() - 7, center.y() - 7);
    p.scale(14 / 16.0, 14 / 16.0);
    p.fillPath(m_icon, fg);
    return;
  }
  p.setPen(fg);
  p.drawText(box, Qt::AlignCenter | Qt::TextSingleLine, text());
}

void AtritoButton::enterEvent(QEvent *) {
  m_hover = true;
  update();
}

void AtritoButton::leaveEvent(QEvent *) {
  m_hover = false;
  update();
}

//=============================================================================
// AtritoSlider
//-----------------------------------------------------------------------------

AtritoSlider::AtritoSlider(QWidget *parent) : QAbstractSlider(parent) {
  setOrientation(Qt::Horizontal);
  setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

//-----------------------------------------------------------------------------

void AtritoSlider::paintEvent(QPaintEvent *) {
  QPainter p(this);
  const QColor ink = isEnabled() ? Atrito::inkColor() : QColor(0x75, 0x75, 0x75);
  const QColor paper = Atrito::paperColor();
  const int y        = height() / 2;
  p.fillRect(0, y - 4, width(), 8, ink);
  p.fillRect(2, y, width() - 4, 1, paper);

  const double ratio = maximum() > minimum() ? (value() - minimum()) /
                                                   (double)(maximum() - minimum())
                                             : 0;
  const QRect handle((int)(ratio * (width() - 14) + 0.5), y - 11, 14, 22);
  p.fillRect(handle, ink);
  p.fillRect(handle.adjusted(2, 2, -2, -2), paper);
  p.fillRect(handle.x() + 6, y - 5, 2, 10, ink);
}

//-----------------------------------------------------------------------------

void AtritoSlider::follow(int x) {
  const double ratio = qBound(0.0, (x - 7) / (double)qMax(1, width() - 14), 1.0);
  setSliderPosition(minimum() + (int)(ratio * (maximum() - minimum()) + 0.5));
  update();
}

void AtritoSlider::mousePressEvent(QMouseEvent *e) {
  if (e->button() != Qt::LeftButton) return;
  setSliderDown(true);
  follow(e->pos().x());
}

void AtritoSlider::mouseMoveEvent(QMouseEvent *e) {
  if (isSliderDown()) follow(e->pos().x());
}

void AtritoSlider::mouseReleaseEvent(QMouseEvent *) {
  if (isSliderDown()) setSliderDown(false);
}

void AtritoSlider::changeEvent(QEvent *e) {
  QAbstractSlider::changeEvent(e);
  update();
}
