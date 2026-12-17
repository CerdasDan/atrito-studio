#pragma once

#ifndef ATRITOBRANDING_INCLUDED
#define ATRITOBRANDING_INCLUDED

#include <QFont>
#include <QFontDatabase>
#include <QHash>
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
inline QString appVersion() { return QStringLiteral("0.8.2"); }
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

inline QPixmap symbol(const QSize &size, bool lightTheme) {
  return QIcon(lightTheme ? ":Resources/atrito/simbolo.svg"
                          : ":Resources/atrito/simbolo_negativo.svg")
      .pixmap(size);
}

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

  // In Portuguese, plain words instead of the jargon
  static const QHash<QString, QString> &plainNames() {
    static const QHash<QString, QString> names = {
        {"2D", "Desenhar"},
        {"Spacing:", "Distância:"},
        {"Scatter:", "Espalhar:"},
        {"Rotation:", "Rotação:"},
        {"Auto Rotate", "Girar com a caneta"},
        {"Flip Horizontally", "Inverter na horizontal"},
        {"Flip Vertically", "Inverter na vertical"},
        {"Timing", "Animar"},
        {"FX", "Efeitos"},
        {"StopMotion", "Stop motion"},
        {"Browser", "Arquivos"},
        {"Camera", "Câmera"},
        {"Level", "Camada"},
        {"Render", "Renderizar"},
        {"Cells", "Quadro"},
        {"&Style Editor", "Cor"},
        {"Style Editor", "Cor"},
        {"&Level Strip", "Desenhos da camada"},
        {"Level Strip", "Desenhos da camada"},
        {"Level:  ", "Desenhos: "},
        {"Level Palette: ", "Paleta: "},
        {"&Level Palette", "Paleta"},
        {"Level Palette", "Paleta"},
        {"&Tool Option Bar", "Opções da ferramenta"},
        {"&Toolbar", "Ferramentas"},
        {"&Timeline", "Linha do tempo"},
        {"&Xsheet", "Ficha de filmagem"},
        {"Toggle Auto-Creation", "Criar desenho ao riscar em quadro vazio"},
        {"Toggle Creation In Hold Cells",
         "Criar desenho ao riscar em quadro segurado"},
        {"Toggle Auto-Stretch", "Esticar o desenho até o próximo"},
        {"Toggle Implicit Hold", "Segurar o desenho até o próximo"},
        {"Open Existing Scene", "Abrir uma cena"},
        {"Open Project...", "Abrir projeto..."},
        {"Explore Folder", "Abrir a pasta"},
        {"Show Tips Window when Tahoma2D Starts", "Mostrar dicas ao abrir"},
        {"Import Preferences", "Importar preferências"},
        {"Search:", "Procurar:"},
        {"Light Table", "Clarear as outras camadas"},
        {"Unable to replace the current drawing with a blank drawing",
         "Já existe desenho neste quadro e no próximo. Vá para um quadro "
         "vazio ou segurado e tente de novo."},
        {"Preset Name", "Nome do pincel"},
        {"Cancel", "Cancelar"},
        {"Stylus Settings - Size", "Pressão: tamanho"},
        {"Stylus Settings - Opacity", "Pressão: opacidade"},
        {"Tilt", "Inclinação"},
        {"Off", "Desligado"},
        {"Paint Behind", "Pintar por trás"},
        {"Reframe on 1's", "Animar em 1"},
        {"Reframe on 2's", "Animar em 2"},
        {"Reframe on 3's", "Animar em 3"},
    };
    return names;
  }
  bool m_isPortuguese;

public:
  // inner: in order of priority, highest first
  BrandTranslator(const QList<const QTranslator *> &inner, bool isPortuguese)
      : m_inner(inner), m_isPortuguese(isPortuguese) {}

  bool isEmpty() const override { return false; }

  QString translate(const char *context, const char *sourceText,
                    const char *disambiguation = nullptr,
                    int n                      = -1) const override {
    const QString source = QString::fromUtf8(sourceText);
    if (m_isPortuguese) {
      auto it = plainNames().find(source);
      if (it != plainNames().end()) return it.value();
      if (source.contains("Onion Skin", Qt::CaseInsensitive)) {
        for (const QTranslator *translator : m_inner) {
          QString text =
              translator->translate(context, sourceText, disambiguation, n);
          if (!text.isEmpty())
            return text.replace("Onion Skin", "Papel-cebola",
                                Qt::CaseInsensitive);
        }
        return QString(source).replace("Onion Skin", "Papel-cebola",
                                       Qt::CaseInsensitive);
      }
    }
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
