#pragma once

#include <QColor>
#include <QIcon>
#include <QString>

class QPainter;
class QRectF;

// Colours, icons and the stylesheet of the settings window. Everything is drawn in code:
// icon themes differ between desktops (and may be missing altogether outside KDE/GNOME),
// so relying on them would make the window look different - or empty - per system.
namespace Ui {

    struct Palette {
        bool dark;
        QColor window;     // page background
        QColor sidebar;
        QColor card;
        QColor cardHover;
        QColor field;      // inputs and secondary buttons
        QColor fieldHover;
        QColor border;
        QColor text;
        QColor textMuted;
        QColor accent;     // filled controls, always with white on top
        QColor accentHover;
        QColor accentText; // accent-coloured text and outlines on `window`/`card`
        QColor accentSoft; // selection background
        QColor danger;
    };

    // The palette for the desktop's current light/dark preference.
    const Palette& Colors();

    enum class Glyph {
        Library,
        Add,
        Playlist,
        Settings,
        Info,
        File,
        Download,
        More,
        Check,
        Image,
        Trash,
    };

    void DrawGlyph(QPainter& painter, Glyph glyph, const QRectF& rect, const QColor& color);
    // `checked` is used for the On state of checkable buttons.
    QIcon GlyphIcon(Glyph glyph, const QColor& color, const QColor& checked = QColor());

    QString StyleSheet();
}
