#include "ui_theme.h"

#include <QGuiApplication>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QPixmap>
#include <QStyleHints>

namespace Ui {

namespace {

const Palette kLight = {
    .dark = false,
    .window = QColor(0xf7f8fa),
    .sidebar = QColor(0xeef0f3),
    .card = QColor(0xffffff),
    .cardHover = QColor(0xf0f2f5),
    .field = QColor(0xffffff),
    .fieldHover = QColor(0xf0f2f5),
    .border = QColor(0xdfe2e7),
    .text = QColor(0x1b1d21),
    .textMuted = QColor(0x5d636e),
    .accent = QColor(0x2563eb),
    .accentHover = QColor(0x1d4fd0),
    .accentText = QColor(0x2563eb),
    .accentSoft = QColor(0xdfe9fd),
    .danger = QColor(0xc42b1c),
};

const Palette kDark = {
    .dark = true,
    .window = QColor(0x1c1d20),
    .sidebar = QColor(0x17181a),
    .card = QColor(0x25262a),
    .cardHover = QColor(0x2d2f34),
    .field = QColor(0x2f3136),
    .fieldHover = QColor(0x383a40),
    .border = QColor(0x393b41),
    .text = QColor(0xf1f2f4),
    .textMuted = QColor(0xa3a8b1),
    .accent = QColor(0x2f6fed),
    .accentHover = QColor(0x4580f2),
    .accentText = QColor(0x7eadff),
    .accentSoft = QColor(0x25375c),
    .danger = QColor(0xff8a80),
};

bool isDark()
{
    const Qt::ColorScheme scheme = QGuiApplication::styleHints()->colorScheme();
    if (scheme != Qt::ColorScheme::Unknown) return scheme == Qt::ColorScheme::Dark;
    // Platform themes that do not report a scheme still hand out a matching palette.
    return QGuiApplication::palette().color(QPalette::Window).lightness() < 128;
}

} // namespace

const Palette& Colors() { return isDark() ? kDark : kLight; }

// Outline icons on a 24x24 grid.
void DrawGlyph(QPainter& painter, Glyph glyph, const QRectF& rect, const QColor& color)
{
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    painter.translate(rect.topLeft());
    painter.scale(rect.width() / 24.0, rect.height() / 24.0);
    painter.setPen(QPen(color, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.setBrush(Qt::NoBrush);

    const auto dot = [&](qreal x, qreal y, qreal r) {
        painter.save();
        painter.setPen(Qt::NoPen);
        painter.setBrush(color);
        painter.drawEllipse(QPointF(x, y), r, r);
        painter.restore();
    };
    const auto line = [&](qreal x1, qreal y1, qreal x2, qreal y2) {
        painter.drawLine(QPointF(x1, y1), QPointF(x2, y2));
    };

    switch (glyph) {
    case Glyph::Library:
        for (const QPointF& corner : {QPointF(4, 4), QPointF(13.5, 4), QPointF(4, 13.5), QPointF(13.5, 13.5)}) {
            painter.drawRoundedRect(QRectF(corner, QSizeF(6.5, 6.5)), 1.5, 1.5);
        }
        break;
    case Glyph::Add:
        line(12, 5, 12, 19);
        line(5, 12, 19, 12);
        break;
    case Glyph::Playlist:
        line(4, 6.5, 20, 6.5);
        line(4, 12, 12, 12);
        line(4, 17.5, 12, 17.5);
        painter.drawPolygon(QPolygonF({QPointF(16, 11.5), QPointF(21, 14.75), QPointF(16, 18)}));
        break;
    case Glyph::Settings: // sliders: reads as "settings" at 18 px, unlike a small gear
        line(4, 7, 13, 7);
        line(18, 7, 20, 7);
        painter.drawEllipse(QPointF(15.5, 7), 2.4, 2.4);
        line(4, 17, 6, 17);
        line(11, 17, 20, 17);
        painter.drawEllipse(QPointF(8.5, 17), 2.4, 2.4);
        break;
    case Glyph::Info:
        painter.drawEllipse(QPointF(12, 12), 8.5, 8.5);
        line(12, 11.5, 12, 16);
        dot(12, 8, 1.2);
        break;
    case Glyph::File: {
        QPainterPath path(QPointF(3.5, 18));
        path.lineTo(3.5, 6);
        path.lineTo(9.5, 6);
        path.lineTo(11.5, 8.5);
        path.lineTo(20.5, 8.5);
        path.lineTo(20.5, 18.5);
        path.lineTo(3.5, 18.5);
        path.closeSubpath();
        painter.drawPath(path);
        break;
    }
    case Glyph::Download:
        line(12, 4, 12, 14.5);
        painter.drawPolyline(QPolygonF({QPointF(7.5, 10.5), QPointF(12, 15), QPointF(16.5, 10.5)}));
        line(5, 19.5, 19, 19.5);
        break;
    case Glyph::More:
        dot(5.5, 12, 1.9);
        dot(12, 12, 1.9);
        dot(18.5, 12, 1.9);
        break;
    case Glyph::Check:
        painter.drawPolyline(QPolygonF({QPointF(5.5, 12.5), QPointF(10, 17), QPointF(18.5, 7.5)}));
        break;
    case Glyph::Image:
        painter.drawRoundedRect(QRectF(3.5, 5, 17, 14), 2, 2);
        painter.drawPolyline(QPolygonF({QPointF(4, 16.5), QPointF(9, 11.5), QPointF(13, 15.5), QPointF(15.5, 13),
                                        QPointF(20, 17)}));
        dot(15.5, 9, 1.4);
        break;
    case Glyph::Trash:
        line(5, 7, 19, 7);
        line(10, 4, 14, 4);
        painter.drawPolyline(QPolygonF({QPointF(6.5, 7), QPointF(7.5, 20), QPointF(16.5, 20), QPointF(17.5, 7)}));
        break;
    }
    painter.restore();
}

QIcon GlyphIcon(Glyph glyph, const QColor& color, const QColor& checked)
{
    constexpr int size = 20;
    QIcon icon;
    const auto add = [&](const QColor& tint, QIcon::Mode mode, QIcon::State state) {
        for (int scale : {1, 2, 3}) {
            QPixmap pixmap(QSize(size, size) * scale);
            pixmap.setDevicePixelRatio(scale);
            pixmap.fill(Qt::transparent);
            QPainter painter(&pixmap);
            DrawGlyph(painter, glyph, QRectF(0, 0, size, size), tint);
            painter.end();
            icon.addPixmap(pixmap, mode, state);
        }
    };
    QColor disabled = color;
    disabled.setAlphaF(0.45f);
    add(color, QIcon::Normal, QIcon::Off);
    add(disabled, QIcon::Disabled, QIcon::Off);
    if (checked.isValid()) add(checked, QIcon::Normal, QIcon::On);
    return icon;
}

QString StyleSheet()
{
    QString sheet = QStringLiteral(R"(
SettingsWindow, QDialog { background: @window; color: @text; }
QLabel { color: @text; background: transparent; }
QLabel[muted="true"] { color: @muted; }
QLabel[error="true"] { color: @danger; }
QLabel:disabled { color: @muted; }

#sidebar { background: @sidebar; border: none; border-right: 1px solid @border; }
#sidebar QPushButton {
    background: transparent; border: none; border-radius: 8px;
    padding: 9px 12px; text-align: left; color: @muted;
}
#sidebar QPushButton:hover { background: @cardHover; color: @text; }
#sidebar QPushButton:checked { background: @accentSoft; color: @accentText; }
#sidebar QPushButton:focus { border: none; }
#sidebar QPushButton:focus:!checked { background: @cardHover; color: @text; }

QScrollArea, #scrollPage { background: transparent; border: none; }

QPushButton {
    background: @field; color: @text; border: 1px solid @border;
    border-radius: 7px; padding: 7px 14px;
}
QPushButton:hover { background: @fieldHover; }
QPushButton:focus { border-color: @accentText; }
QPushButton:disabled { color: @muted; background: transparent; }
QPushButton[primary="true"], QMessageBox QPushButton:default {
    background: @accent; border-color: @accent; color: white;
}
QPushButton[primary="true"]:hover, QMessageBox QPushButton:default:hover {
    background: @accentHover; border-color: @accentHover;
}
QPushButton[primary="true"]:focus { border-color: @text; }
QPushButton[primary="true"]:disabled { background: @field; border-color: @border; color: @muted; }

QLineEdit, QComboBox, QSpinBox {
    background: @field; color: @text; border: 1px solid @border; border-radius: 7px;
    padding: 6px 10px; selection-background-color: @accent; selection-color: white;
}
QComboBox:hover, QSpinBox:hover { background: @fieldHover; }
QLineEdit:focus, QComboBox:focus, QSpinBox:focus { border-color: @accentText; }
QComboBox:disabled, QSpinBox:disabled, QLineEdit:disabled { color: @muted; background: transparent; }
QComboBox { padding-right: 26px; }
QSpinBox { padding-right: 24px; }
QComboBox::drop-down { border: none; width: 26px; }
QComboBox::down-arrow { image: none; }
QSpinBox::up-button, QSpinBox::down-button { background: transparent; border: none; width: 22px; }
QSpinBox::up-arrow, QSpinBox::down-arrow { image: none; }
QComboBox QAbstractItemView {
    background: @card; color: @text; border: 1px solid @border; outline: none; padding: 4px;
    selection-background-color: @accentSoft; selection-color: @text;
}

QListWidget { background: transparent; color: @text; border: none; outline: none; }
QListWidget[plain="true"]::item { border-radius: 6px; padding: 7px 10px; margin: 1px 0; }
QListWidget[plain="true"]::item:hover { background: @cardHover; }
QListWidget[plain="true"]::item:selected { background: @accentSoft; color: @text; }

QProgressBar { background: @field; border: none; border-radius: 3px; min-height: 6px; max-height: 6px; }
QProgressBar::chunk { background: @accent; border-radius: 3px; }

QMenu { background: @card; color: @text; border: 1px solid @border; padding: 4px; }
QMenu::item { padding: 7px 24px 7px 12px; border-radius: 5px; }
QMenu::item:selected { background: @cardHover; }
QMenu::item:disabled { color: @muted; }
QMenu::separator { height: 1px; background: @border; margin: 4px 6px; }

QToolTip { background: @card; color: @text; border: 1px solid @border; padding: 4px; }

QScrollBar:vertical { background: transparent; width: 10px; margin: 0; }
QScrollBar::handle:vertical { background: @border; border-radius: 3px; min-height: 32px; margin: 2px; }
QScrollBar::handle:vertical:hover { background: @muted; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }
)");

    const Palette& c = Colors();
    // Longer names first: "@accent" is a prefix of the other accent keys.
    const std::pair<const char*, QColor> values[] = {
        {"@accentHover", c.accentHover}, {"@accentText", c.accentText}, {"@accentSoft", c.accentSoft},
        {"@accent", c.accent},           {"@cardHover", c.cardHover},   {"@card", c.card},
        {"@fieldHover", c.fieldHover},   {"@field", c.field},           {"@window", c.window},
        {"@sidebar", c.sidebar},         {"@border", c.border},         {"@text", c.text},
        {"@muted", c.textMuted},         {"@danger", c.danger},
    };
    for (const auto& [key, color] : values) sheet.replace(QLatin1String(key), color.name());
    return sheet;
}

} // namespace Ui
