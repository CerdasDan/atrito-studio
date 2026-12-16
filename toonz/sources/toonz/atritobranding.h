#pragma once

#ifndef ATRITOBRANDING_INCLUDED
#define ATRITOBRANDING_INCLUDED

#include <QFont>
#include <QFontDatabase>
#include <QIcon>
#include <QPixmap>
#include <QString>
#include <QTranslator>

// Identity of Atrito Studio, a fork of Tahoma2D.
//
// The internal application name (tversion.h) intentionally stays "Tahoma2D":
// it builds system variable names, settings paths and the "generator" tag
// written in scene files. Only what the user reads is renamed here.

namespace Atrito {

inline QString appName() { return QStringLiteral("Atrito Studio"); }
inline QString appVersion() { return QStringLiteral("0.4.1"); }
inline QString fullName() { return appName() + " " + appVersion(); }

// Boldonse for titles, Aleo for running text
inline void loadFonts() {
  QFontDatabase::addApplicationFont(":Resources/atrito/Boldonse-Regular.ttf");
  QFontDatabase::addApplicationFont(":Resources/atrito/Aleo-Regular.ttf");
}
inline QFont font(const QString &family, int pixelSize) {
  QFont f(family);
  f.setPixelSize(pixelSize);
  return f;
}
inline QFont titleFont(int pixelSize) { return font("Boldonse", pixelSize); }
inline QFont textFont(int pixelSize) { return font("Aleo", pixelSize); }

// The logo is only ever black or white. lightTheme: the theme uses dark icons
inline QPixmap logo(const QSize &size, bool lightTheme) {
  return QIcon(lightTheme ? ":Resources/atrito/logo_principal.svg"
                          : ":Resources/atrito/logo_principal_negativo.svg")
      .pixmap(size);
}

// Runs on top of the regular translators and swaps the product name in the
// final text, so that every existing translation keeps working.
class BrandTranslator final : public QTranslator {
  const QList<const QTranslator *> m_inner;

public:
  // inner: in order of priority, highest first
  explicit BrandTranslator(const QList<const QTranslator *> &inner)
      : m_inner(inner) {}

  bool isEmpty() const override { return false; }

  QString translate(const char *context, const char *sourceText,
                    const char *disambiguation = nullptr,
                    int n                      = -1) const override {
    const QString source = QString::fromUtf8(sourceText);
    if (!source.contains("Tahoma2D")) return QString();
    // Credits, licenses and references to the original program stay as they are
    if (qstrcmp(context, "AboutPopup") == 0 ||
        source.contains("import preferences from"))
      return QString();

    QString text;
    for (const QTranslator *translator : m_inner) {
      text = translator->translate(context, sourceText, disambiguation, n);
      if (!text.isEmpty()) break;
    }
    if (text.isEmpty()) text = source;
    return text.replace("Tahoma2D", appName());
  }
};

}  // namespace Atrito

#endif  // ATRITOBRANDING_INCLUDED
