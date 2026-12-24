#include "ui_widgets.h"

#include <QContextMenuEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPixmapCache>
#include <QPushButton>
#include <QStyleOptionSpinBox>
#include <QVBoxLayout>

#include <cmath>

namespace Ui {

namespace {

constexpr int kCardGap = 14;       // between cards; half of it on each side of a cell
constexpr int kMinCardWidth = 210;
constexpr int kCardTextHeight = 52;
constexpr const char* kGlyphProperty = "wpaGlyph";

QRect cardRect(const QRect& cell)
{
    return cell.adjusted(0, 0, -kCardGap, -kCardGap);
}

QRect thumbRect(const QRect& card)
{
    return QRect(card.topLeft(), QSize(card.width(), card.width() * 9 / 16));
}

void drawChevron(QPainter& painter, const QPointF& center, bool up, const QColor& color)
{
    const qreal dy = up ? 1.75 : -1.75;
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(color, 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.drawPolyline(QPolygonF({center + QPointF(-3.5, dy), center + QPointF(0, -dy),
                                    center + QPointF(3.5, dy)}));
}

// Scaled and cropped to `size`. Loaded on first paint and cached at the size it is shown:
// keeping a full-size copy per library entry adds up to a lot of memory.
QPixmap thumbnail(const QString& path, const QSize& size, qreal dpr)
{
    if (path.isEmpty()) return {};
    const QSize pixels = (QSizeF(size) * dpr).toSize();
    const QString key = QStringLiteral("wpa-thumb:%1:%2x%3").arg(path).arg(pixels.width()).arg(pixels.height());
    QPixmap result;
    if (QPixmapCache::find(key, &result)) return result;

    const QPixmap source(path);
    if (source.isNull()) return {};
    result = source.scaled(pixels, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    result = result.copy(QRect(QPoint((result.width() - pixels.width()) / 2,
                                      (result.height() - pixels.height()) / 2), pixels));
    result.setDevicePixelRatio(dpr);
    QPixmapCache::insert(key, result);
    return result;
}

} // namespace

QLabel* MutedLabel(const QString& text)
{
    auto* label = new QLabel(text);
    label->setWordWrap(true);
    label->setProperty("muted", true);
    return label;
}

QLabel* Heading(const QString& text, qreal scale)
{
    auto* label = new QLabel(text);
    QFont font = label->font();
    if (font.pointSizeF() > 0) font.setPointSizeF(font.pointSizeF() * scale);
    font.setWeight(QFont::DemiBold);
    label->setFont(font);
    return label;
}

QPushButton* PrimaryButton(const QString& text)
{
    auto* button = new QPushButton(text);
    button->setProperty("primary", true);
    return button;
}

void SetGlyph(QPushButton* button, Glyph glyph)
{
    button->setProperty(kGlyphProperty, static_cast<int>(glyph));
    const Palette& c = Colors();
    if (button->property("primary").toBool()) {
        button->setIcon(GlyphIcon(glyph, Qt::white));
    } else {
        button->setIcon(GlyphIcon(glyph, button->isCheckable() ? c.textMuted : c.text, c.accentText));
    }
    button->setIconSize(QSize(18, 18));
}

void RefreshGlyphs(QWidget* root)
{
    const auto buttons = root->findChildren<QPushButton*>();
    for (QPushButton* button : buttons) {
        const QVariant glyph = button->property(kGlyphProperty);
        if (glyph.isValid()) SetGlyph(button, static_cast<Glyph>(glyph.toInt()));
    }
}

// ---------------------------------------------------------------- Inputs

ToggleSwitch::ToggleSwitch(QWidget* parent) : QCheckBox(parent)
{
    setCursor(Qt::PointingHandCursor);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
}

QSize ToggleSwitch::sizeHint() const { return QSize(44, 26); }

bool ToggleSwitch::hitButton(const QPoint& pos) const { return rect().contains(pos); }

void ToggleSwitch::paintEvent(QPaintEvent*)
{
    const Palette& c = Colors();
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    if (!isEnabled()) painter.setOpacity(0.45);

    const QRectF track = QRectF(rect()).adjusted(3, 3, -3, -3);
    const qreal radius = track.height() / 2;
    if (hasFocus()) {
        painter.setPen(QPen(c.accentText, 1.5));
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(QRectF(rect()).adjusted(1, 1, -1, -1), radius + 2, radius + 2);
    }
    if (isChecked()) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(underMouse() ? c.accentHover : c.accent);
    } else {
        painter.setPen(QPen(c.textMuted, 1.2));
        painter.setBrush(underMouse() ? c.fieldHover : c.field);
    }
    painter.drawRoundedRect(track, radius, radius);

    painter.setPen(Qt::NoPen);
    painter.setBrush(isChecked() ? QColor(Qt::white) : c.textMuted);
    const qreal x = isChecked() ? track.right() - radius : track.left() + radius;
    painter.drawEllipse(QPointF(x, track.center().y()), radius - 4, radius - 4);
}

ComboBox::ComboBox(QWidget* parent) : QComboBox(parent)
{
    setFocusPolicy(Qt::StrongFocus);
    // Without a delegate of its own the popup ignores the stylesheet's item colours.
    setItemDelegate(new QStyledItemDelegate(this));
}

void ComboBox::paintEvent(QPaintEvent* event)
{
    QComboBox::paintEvent(event);
    QPainter painter(this);
    drawChevron(painter, QPointF(width() - 15, height() / 2.0), false, Colors().textMuted);
}

void ComboBox::wheelEvent(QWheelEvent* event)
{
    if (hasFocus()) QComboBox::wheelEvent(event);
    else event->ignore();
}

SpinBox::SpinBox(QWidget* parent) : QSpinBox(parent)
{
    setFocusPolicy(Qt::StrongFocus);
}

void SpinBox::paintEvent(QPaintEvent* event)
{
    QSpinBox::paintEvent(event);
    QStyleOptionSpinBox option;
    initStyleOption(&option);
    QPainter painter(this);
    for (const auto part : {QStyle::SC_SpinBoxUp, QStyle::SC_SpinBoxDown}) {
        const QRectF button = style()->subControlRect(QStyle::CC_SpinBox, &option, part, this);
        const bool up = part == QStyle::SC_SpinBoxUp;
        drawChevron(painter, button.center() + QPointF(0, up ? 1 : -1), up, Colors().textMuted);
    }
}

void SpinBox::wheelEvent(QWheelEvent* event)
{
    if (hasFocus()) QSpinBox::wheelEvent(event);
    else event->ignore();
}

// ---------------------------------------------------------------- Cards

SettingRow::SettingRow(const QString& title, const QString& description, QWidget* control,
                       QWidget* secondControl)
{
    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(18, 13, 18, 13);
    layout->setSpacing(10);

    auto* texts = new QVBoxLayout();
    texts->setSpacing(3);
    auto* titleLabel = new QLabel(title);
    titleLabel->setWordWrap(true);
    texts->addWidget(titleLabel);
    m_description = MutedLabel(QString());
    texts->addWidget(m_description);
    SetDescription(description);
    layout->addLayout(texts, 1);
    layout->addSpacing(14);

    m_toggle = dynamic_cast<ToggleSwitch*>(control);
    for (QWidget* widget : {control, secondControl}) {
        if (!widget) continue;
        widget->setAccessibleName(title);
        layout->addWidget(widget, 0, Qt::AlignVCenter);
    }
}

void SettingRow::SetDescription(const QString& text)
{
    m_description->setText(text);
    m_description->setVisible(!text.isEmpty());
}

void SettingRow::mouseReleaseEvent(QMouseEvent* event)
{
    if (m_toggle && m_toggle->isEnabled() && event->button() == Qt::LeftButton
        && rect().contains(event->position().toPoint())) {
        m_toggle->toggle();
    }
}

Card::Card(QWidget* parent) : QFrame(parent)
{
    setFrameShape(QFrame::NoFrame);
}

SettingRow* Card::AddRow(const QString& title, const QString& description, QWidget* control,
                         QWidget* secondControl)
{
    if (!m_layout) {
        m_layout = new QVBoxLayout(this);
        m_layout->setContentsMargins(0, 0, 0, 0);
        m_layout->setSpacing(0);
    }
    auto* row = new SettingRow(title, description, control, secondControl);
    m_layout->addWidget(row);
    m_rows << row;
    return row;
}

void Card::paintEvent(QPaintEvent*)
{
    const Palette& c = Colors();
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(c.border);
    painter.setBrush(c.card);
    painter.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 10, 10);

    painter.setRenderHint(QPainter::Antialiasing, false);
    bool first = true;
    for (const QWidget* row : std::as_const(m_rows)) {
        if (row->isHidden()) continue;
        if (!first) painter.drawLine(1, row->y(), width() - 2, row->y());
        first = false;
    }
}

// ---------------------------------------------------------------- Wallpaper grid

WallpaperGrid::WallpaperGrid(Mode mode, QWidget* parent) : QListWidget(parent), m_mode(mode)
{
    setViewMode(QListView::IconMode);
    setResizeMode(QListView::Adjust);
    setMovement(QListView::Static);
    setUniformItemSizes(true);
    setSelectionMode(mode == Mode::Picker ? QAbstractItemView::MultiSelection
                                          : QAbstractItemView::ExtendedSelection);
    setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    // Always reserved: a bar that comes and goes changes the width, and with it the grid.
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    setMouseTracking(true);
    viewport()->setCursor(Qt::PointingHandCursor);
    setItemDelegate(new WallpaperDelegate(this));
    updateGrid();
}

QListWidgetItem* WallpaperGrid::AddWallpaper(const QString& path, const QString& name, const QString& thumb,
                                             const QString& caption)
{
    auto* item = new QListWidgetItem(name);
    item->setData(PathRole, path);
    item->setData(ThumbRole, thumb);
    item->setData(CaptionRole, caption);
    item->setToolTip(QStringLiteral("%1\n%2").arg(name, path));
    item->setSizeHint(gridSize());
    addItem(item);
    return item;
}

void WallpaperGrid::updateGrid()
{
    const int available = viewport()->width() - 1;
    const int columns = qMax(1, available / (kMinCardWidth + kCardGap));
    const int cellWidth = qMax(kMinCardWidth / 2, available / columns);
    const int cellHeight = (cellWidth - kCardGap) * 9 / 16 + kCardTextHeight + kCardGap;
    const QSize cell(cellWidth, cellHeight);
    if (cell == gridSize()) return;
    setGridSize(cell);
    for (int i = 0; i < count(); ++i) item(i)->setSizeHint(cell);
}

void WallpaperGrid::resizeEvent(QResizeEvent* event)
{
    updateGrid();
    QListWidget::resizeEvent(event);
}

QListWidgetItem* WallpaperGrid::itemWithMenuAt(const QPoint& pos) const
{
    if (m_mode != Mode::Browse) return nullptr;
    QListWidgetItem* hit = itemAt(pos);
    return hit && WallpaperDelegate::MenuRect(visualItemRect(hit)).contains(pos) ? hit : nullptr;
}

void WallpaperGrid::mousePressEvent(QMouseEvent* event)
{
    // The "more" button is painted, not a widget, so keep its clicks from the list: they
    // would count as clicks on the card.
    m_menuPressed = event->button() == Qt::LeftButton && itemWithMenuAt(event->position().toPoint());
    if (!m_menuPressed) QListWidget::mousePressEvent(event);
}

void WallpaperGrid::mouseReleaseEvent(QMouseEvent* event)
{
    if (!m_menuPressed) {
        QListWidget::mouseReleaseEvent(event);
        return;
    }
    m_menuPressed = false;
    if (QListWidgetItem* hit = itemWithMenuAt(event->position().toPoint())) {
        Q_EMIT menuRequested(hit, event->globalPosition().toPoint());
    }
}

void WallpaperGrid::contextMenuEvent(QContextMenuEvent* event)
{
    if (m_mode != Mode::Browse) return;
    if (event->reason() == QContextMenuEvent::Keyboard) {
        if (QListWidgetItem* current = currentItem()) {
            Q_EMIT menuRequested(current, viewport()->mapToGlobal(visualItemRect(current).center()));
        }
    } else if (QListWidgetItem* hit = itemAt(event->pos())) {
        Q_EMIT menuRequested(hit, event->globalPos());
    }
}

QRect WallpaperDelegate::MenuRect(const QRect& cell)
{
    const QRect card = cardRect(cell);
    return QRect(card.right() - 37, card.top() + 8, 30, 30);
}

void WallpaperDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option,
                              const QModelIndex& index) const
{
    const Palette& c = Colors();
    const bool hovered = option.state & QStyle::State_MouseOver;
    const bool selected = option.state & QStyle::State_Selected;
    const bool focused = (option.state & QStyle::State_HasFocus) && m_grid->hasFocus();
    const bool active = index.data(WallpaperGrid::ActiveRole).toBool();
    const bool missing = index.data(WallpaperGrid::MissingRole).toBool();
    const bool picker = m_grid->mode() == WallpaperGrid::Mode::Picker;

    const QRect card = cardRect(option.rect);
    const QRect thumb = thumbRect(card);
    constexpr qreal radius = 10;

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);

    QPainterPath outline;
    outline.addRoundedRect(QRectF(card).adjusted(0.5, 0.5, -0.5, -0.5), radius, radius);
    painter->fillPath(outline, selected ? c.accentSoft : hovered ? c.cardHover : c.card);

    painter->save();
    painter->setClipPath(outline);
    const QPixmap pixmap = thumbnail(index.data(WallpaperGrid::ThumbRole).toString(), thumb.size(),
                                     painter->device()->devicePixelRatioF());
    if (!pixmap.isNull()) {
        painter->setOpacity(missing ? 0.4 : 1.0);
        painter->drawPixmap(thumb.topLeft(), pixmap);
        painter->setOpacity(1.0);
    } else {
        painter->fillRect(thumb, c.field);
        QRectF glyph(0, 0, 36, 36);
        glyph.moveCenter(QRectF(thumb).center());
        DrawGlyph(*painter, Glyph::Image, glyph, c.textMuted);
    }
    painter->restore();

    // Keyboard focus is neutral, so it cannot be mistaken for "in use".
    const bool highlighted = active || selected;
    painter->setPen(QPen(highlighted ? c.accentText : focused ? c.textMuted : c.border,
                         highlighted || focused ? 2 : 1));
    painter->setBrush(Qt::NoBrush);
    painter->drawPath(outline);

    // Name and caption.
    const QRect text(card.left() + 12, thumb.bottom() + 1, card.width() - 24, card.bottom() - thumb.bottom());
    QFont captionFont = option.font;
    if (captionFont.pointSizeF() > 0) captionFont.setPointSizeF(captionFont.pointSizeF() * 0.88);
    const QFontMetrics nameMetrics(option.font);
    const QFontMetrics captionMetrics(captionFont);
    const int top = text.top() + (text.height() - nameMetrics.height() - captionMetrics.height() - 1) / 2;

    painter->setFont(option.font);
    painter->setPen(c.text);
    painter->drawText(QRect(text.left(), top, text.width(), nameMetrics.height()), Qt::AlignLeft | Qt::AlignVCenter,
                      nameMetrics.elidedText(index.data(Qt::DisplayRole).toString(), Qt::ElideRight, text.width()));
    painter->setFont(captionFont);
    painter->setPen(missing ? c.danger : active ? c.accentText : c.textMuted);
    painter->drawText(QRect(text.left(), top + nameMetrics.height() + 1, text.width(), captionMetrics.height()),
                      Qt::AlignLeft | Qt::AlignVCenter,
                      captionMetrics.elidedText(index.data(WallpaperGrid::CaptionRole).toString(), Qt::ElideRight,
                                                text.width()));

    // Tick for what is in use (library) or picked (picker).
    if (active || (picker && selected)) {
        const QRectF badge(card.left() + 10, card.top() + 10, 24, 24);
        painter->setPen(QPen(Qt::white, 1.5));
        painter->setBrush(c.accent);
        painter->drawEllipse(badge);
        DrawGlyph(*painter, Glyph::Check, badge.adjusted(4, 4, -4, -4), Qt::white);
    }

    if (!picker && (hovered || focused)) {
        const QRectF menu = MenuRect(option.rect);
        painter->setPen(Qt::NoPen);
        painter->setBrush(QColor(0, 0, 0, 165));
        painter->drawRoundedRect(menu, 8, 8);
        DrawGlyph(*painter, Glyph::More, menu.adjusted(6, 6, -6, -6), Qt::white);
    }
    painter->restore();
}

} // namespace Ui
