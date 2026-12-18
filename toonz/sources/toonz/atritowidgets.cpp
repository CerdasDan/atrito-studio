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
#include <QHash>
#include <QImage>
#include <QMouseEvent>
#include <QPainter>
#include <QApplication>
#include <QLabel>
#include <QScrollArea>
#include <QScrollBar>

//=============================================================================

namespace Atrito {

QColor inkColor() { return atritoLook().ink; }

QColor paperColor() {
  if (isOneBitTheme()) return atritoLook().body;
  return Preferences::instance()->getIconTheme() ? QColor(224, 224, 224)
                                                 : QColor(56, 56, 56);
}

QColor hoverColor() {
  return Preferences::instance()->getIconTheme() ? QColor(0xe2, 0xe2, 0xe2)
                                                 : QColor(0x45, 0x45, 0x45);
}

QColor activeColor() { return atritoLook().active; }

void drawFrame(QPainter &p, const QRect &rect, const QColor &color) {
  const int x = rect.x(), y = rect.y(), w = rect.width(), h = rect.height();
  p.fillRect(x - 2, y - 2, w + 4, 2, color);
  p.fillRect(x - 2, y + h, w + 4, 2, color);
  p.fillRect(x - 2, y, 2, h, color);
  p.fillRect(x + w, y, 2, h, color);
}

void drawRaised(QPainter &p, const QRect &r, const QColor &color) {
  const AtritoLook &look = atritoLook();
  const bool dark        = color == look.title;
  p.fillRect(r, dark ? QColor(Qt::black) : look.outline);
  p.fillRect(r.adjusted(1, 1, -1, -1), dark ? look.titleShade : look.shade);
  // the corners are cut in steps, as the light comes from the top left
  for (int i = 0; i < 2; i++) {
    const QRect a = r.adjusted(1 + i, 1 + i, -2 - i, -2 - i);
    p.fillRect(a.left(), a.top(), a.width(), 1,
               dark ? look.titleLight : look.light);
    p.fillRect(a.left(), a.top(), 1, a.height(),
               dark ? look.titleLight : look.light);
  }
  p.fillRect(r.adjusted(3, 3, -3, -3), color);
}

void drawRaised(QPainter &p, const QRect &r) {
  drawRaised(p, r, atritoLook().body);
}

void drawPressed(QPainter &p, const QRect &r) {
  p.fillRect(r, Qt::black);
  p.fillRect(r.adjusted(1, 1, -1, -1), atritoLook().active);
}

void drawWell(QPainter &p, const QRect &r) {
  const AtritoLook &look = atritoLook();
  p.fillRect(r, look.light);
  p.fillRect(r.adjusted(0, 0, -1, -1), look.shade);
  p.fillRect(r.adjusted(1, 1, -1, -1), Qt::black);
  p.fillRect(r.adjusted(2, 2, -1, -1), look.well);
}

void drawLamp(QPainter &p, const QPoint &center) {
  p.fillRect(center.x() - 3, center.y() - 3, 7, 7, Yellow);
}

void drawArrow(QPainter &p, const QPoint &c, bool down, const QColor &color) {
  for (int i = 0; i < 5; i++)
    if (down)
      p.fillRect(c.x() - 4 + i, c.y() - 2 + i, 9 - 2 * i, 1, color);
    else
      p.fillRect(c.x() - 2 + i, c.y() - 4 + i, 1, 9 - 2 * i, color);
}

QPixmap pixelIcon(const QString &name, const QColor &color, int pixel) {
  static QHash<QString, QPixmap> cache;
  const QString key = name + color.name() + QString::number(pixel);
  auto it           = cache.find(key);
  if (it != cache.end()) return it.value();
  QImage grid(20, 20, QImage::Format_ARGB32_Premultiplied);
  grid.fill(Qt::transparent);
  if (name == "camera") {
    QPainter p(&grid);
    p.fillRect(2, 8, 11, 9, color);
    p.fillRect(14, 11, 1, 3, color);
    p.fillRect(15, 10, 1, 5, color);
    p.fillRect(16, 9, 2, 7, color);
    for (int x : {3, 9}) {
      p.fillRect(x, 3, 3, 5, color);
      p.fillRect(x - 1, 4, 5, 3, color);
    }
  } else {
    const QImage image =
        generateIconImage(name, 1.0, QSize(20, 20))
            .scaled(20, 20, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
            .convertToFormat(QImage::Format_ARGB32);
    for (int y = 0; y < image.height(); y++)
      for (int x = 0; x < image.width(); x++)
        if (qAlpha(image.pixel(x, y)) > 115) grid.setPixelColor(x, y, color);
  }
  const QPixmap result = QPixmap::fromImage(grid.scaled(
      20 * pixel, 20 * pixel, Qt::IgnoreAspectRatio, Qt::FastTransformation));
  cache.insert(key, result);
  return result;
}

}  // namespace Atrito

//=============================================================================
// AtritoButton
//-----------------------------------------------------------------------------

AtritoButton::AtritoButton(const QString &text, QWidget *parent)
    : QAbstractButton(parent), m_filled(false), m_hover(false) {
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

//-----------------------------------------------------------------------------

QSize AtritoButton::sizeHint() const {
  if (!m_icon.isEmpty()) return QSize(36, 30);
  // room for the lamp, even when it is off
  return QSize(fontMetrics().horizontalAdvance(text()) +
                   (isCheckable() ? 42 : 26),
               30);
}

QSize AtritoButton::minimumSizeHint() const {
  QSize size = sizeHint();
  if (m_icon.isEmpty()) size.setWidth(size.width() - 16);
  return size;
}

//-----------------------------------------------------------------------------

void AtritoButton::paintEvent(QPaintEvent *) {
  QPainter p(this);
  const AtritoLook &look = atritoLook();
  const bool on          = isChecked() || isDown();
  if (on)
    Atrito::drawPressed(p, rect());
  else
    Atrito::drawRaised(p, rect(),
                       m_filled                   ? look.title
                       : (m_hover && isEnabled()) ? Atrito::hoverColor()
                                                  : look.body);

  const QColor fg = !isEnabled()     ? look.off
                    : on || m_filled ? QColor(Qt::white)
                                     : look.ink;
  if (!m_icon.isEmpty()) {
    p.setRenderHint(QPainter::Antialiasing);
    const QPointF center = QRectF(rect()).center();
    p.translate(center.x() - 7, center.y() - 7);
    p.scale(14 / 16.0, 14 / 16.0);
    p.fillPath(m_icon, fg);
    return;
  }
  p.setPen(fg);
  QRect area = rect();
  if (isChecked() && isEnabled()) {
    const int textWidth = fontMetrics().horizontalAdvance(text());
    const int left      = (width() - textWidth - 15) / 2;
    if (left >= 4) {
      Atrito::drawLamp(p, QPoint(left + 3, height() / 2));
      area.setLeft(left + 15);
      area.setWidth(textWidth + 2);
    }
  }
  p.drawText(area, Qt::AlignCenter | Qt::TextSingleLine, text());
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
  const AtritoLook &look = atritoLook();
  const QRect well       = rect().adjusted(0, (height() - 18) / 2, 0, 0)
                         .intersected(QRect(0, (height() - 18) / 2, width(), 18));
  Atrito::drawWell(p, well);
  // a bar of blocks, as many as fit
  const QRect area  = well.adjusted(4, 4, -3, -3);
  const int count   = std::max(1, (area.width() + 2) / 12);
  const double step = (area.width() + 2) / double(count);
  const double ratio =
      maximum() > minimum()
          ? (value() - minimum()) / (double)(maximum() - minimum())
          : 0;
  const int full = value() > minimum()
                       ? std::max(1, (int)(ratio * count + 0.5))
                       : 0;
  for (int i = 0; i < full; i++) {
    const int x0 = area.x() + (int)(i * step + 0.5);
    const int x1 = area.x() + (int)((i + 1) * step + 0.5) - 2;
    const bool last = i == full - 1 && !Preferences::instance()->getIconTheme();
    p.fillRect(x0, area.y(), x1 - x0, area.height(),
               !isEnabled() ? look.off
               : last       ? Atrito::Yellow
                            : look.ink);
  }
}

//-----------------------------------------------------------------------------

void AtritoSlider::follow(int x) {
  const double ratio = qBound(0.0, (x - 4) / (double)qMax(1, width() - 8), 1.0);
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

//=============================================================================
// AtritoChoice
//-----------------------------------------------------------------------------

AtritoChoice::AtritoChoice(const QString &text, QWidget *parent)
    : QAbstractButton(parent), m_down(true), m_hover(false) {
  setText(text);
  setFont(Atrito::textFont(14));
  setFocusPolicy(Qt::NoFocus);
  setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

void AtritoChoice::setArrowDown(bool on) {
  m_down = on;
  update();
}

void AtritoChoice::paintEvent(QPaintEvent *) {
  QPainter p(this);
  const AtritoLook &look = atritoLook();
  Atrito::drawRaised(p, rect(),
                     m_hover && isEnabled() ? Atrito::hoverColor() : look.body);
  const QColor fg = isEnabled() ? look.ink : look.off;
  p.setPen(fg);
  const QRect area = rect().adjusted(11, 0, -26, 0);
  p.drawText(area, Qt::AlignVCenter | Qt::AlignLeft | Qt::TextSingleLine,
             fontMetrics().elidedText(text(), Qt::ElideRight, area.width()));
  Atrito::drawArrow(p, QPoint(width() - 16, height() / 2), m_down, fg);
}

void AtritoChoice::enterEvent(QEvent *) {
  m_hover = true;
  update();
}

void AtritoChoice::leaveEvent(QEvent *) {
  m_hover = false;
  update();
}

//=============================================================================
// AtritoCheck
//-----------------------------------------------------------------------------

AtritoCheck::AtritoCheck(const QString &text, QWidget *parent)
    : QAbstractButton(parent) {
  setText(text);
  setCheckable(true);
  setFont(Atrito::textFont(14));
  setFocusPolicy(Qt::NoFocus);
  QSizePolicy policy(QSizePolicy::Expanding, QSizePolicy::Minimum);
  policy.setHeightForWidth(true);
  setSizePolicy(policy);
}

QSize AtritoCheck::sizeHint() const {
  return QSize(fontMetrics().horizontalAdvance(text()) + 28, 24);
}

int AtritoCheck::heightForWidth(int width) const {
  return std::max(24, fontMetrics()
                              .boundingRect(0, 0, std::max(20, width - 26), 400,
                                            Qt::TextWordWrap, text())
                              .height() +
                          6);
}

void AtritoCheck::paintEvent(QPaintEvent *) {
  QPainter p(this);
  const AtritoLook &look = atritoLook();
  const QRect box(0, 4, 16, 16);
  if (isChecked()) {
    p.fillRect(box, look.outline);
    p.fillRect(box.adjusted(1, 1, -1, -1), look.active);
    if (isEnabled()) Atrito::drawLamp(p, QPoint(box.x() + 8, box.y() + 8));
    if (!Preferences::instance()->getIconTheme()) {
      p.setPen(look.off);
      p.drawRect(box.adjusted(0, 0, -1, -1));
    }
  } else
    Atrito::drawWell(p, box);
  p.setPen(isEnabled() ? look.ink : look.off);
  p.drawText(rect().adjusted(25, 2, 0, 0),
             Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap, text());
}

//=============================================================================
// PenScroller
//-----------------------------------------------------------------------------

void PenScroller::install() {
  static PenScroller *scroller = nullptr;
  if (scroller) return;
  scroller = new PenScroller;
  qApp->installEventFilter(scroller);
}

// Only what does nothing when clicked: the background, the texts, the frames
static bool isEmptyPart(QWidget *widget) {
  if (widget->objectName() == "qt_scrollarea_viewport") return true;
  static const QStringList plain = {"QWidget", "QFrame", "QLabel"};
  if (!plain.contains(widget->metaObject()->className())) return false;
  if (QLabel *label = qobject_cast<QLabel *>(widget))
    return !label->text().contains("<a ") &&
           !(label->textInteractionFlags() & Qt::TextSelectableByMouse);
  return true;
}

bool PenScroller::eventFilter(QObject *object, QEvent *e) {
  const QEvent::Type type = e->type();
  if (type != QEvent::MouseButtonPress && type != QEvent::MouseMove &&
      type != QEvent::MouseButtonRelease)
    return false;
  QMouseEvent *me = static_cast<QMouseEvent *>(e);

  if (type == QEvent::MouseButtonPress) {
    // the press goes up to the parents too: only the one under the pen counts
    QWidget *widget = qobject_cast<QWidget *>(object);
    if (!widget || widget != QApplication::widgetAt(me->globalPos()))
      return false;
    m_bar       = nullptr;
    m_scrolling = false;
    if (!widget || me->button() != Qt::LeftButton || !isEmptyPart(widget))
      return false;
    for (QWidget *w = widget; w; w = w->parentWidget()) {
      if (QScrollArea *area = qobject_cast<QScrollArea *>(w)) {
        QScrollBar *bar = area->verticalScrollBar();
        if (bar->maximum() <= 0) return false;
        m_bar        = bar;
        m_startY     = me->globalPos().y();
        m_startValue = bar->value();
        return false;
      }
      if (w->isWindow()) break;
    }
    return false;
  }

  if (!m_bar) return false;
  if (type == QEvent::MouseMove) {
    if (!(me->buttons() & Qt::LeftButton)) {
      m_bar = nullptr;
      return false;
    }
    const int dy = me->globalPos().y() - m_startY;
    if (!m_scrolling && std::abs(dy) < 6) return false;
    m_scrolling = true;
    m_bar->setValue(m_startValue - dy);
    return true;
  }
  // the release
  const bool scrolled = m_scrolling;
  m_bar               = nullptr;
  m_scrolling         = false;
  return scrolled;
}
