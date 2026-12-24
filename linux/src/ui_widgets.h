#pragma once

#include "ui_theme.h"

#include <QCheckBox>
#include <QComboBox>
#include <QFrame>
#include <QListWidget>
#include <QSpinBox>
#include <QStyledItemDelegate>

class QLabel;
class QPushButton;
class QVBoxLayout;

// Building blocks of the settings window.
namespace Ui {

    QLabel* MutedLabel(const QString& text);
    QLabel* Heading(const QString& text, qreal scale);
    QPushButton* PrimaryButton(const QString& text);
    // A button whose icon is redrawn in the right colour when the theme changes.
    void SetGlyph(QPushButton* button, Glyph glyph);
    void RefreshGlyphs(QWidget* root);

    // An on/off switch. Still a QCheckBox, so signals, keyboard and screen readers work.
    class ToggleSwitch : public QCheckBox {
    public:
        explicit ToggleSwitch(QWidget* parent = nullptr);
        QSize sizeHint() const override;
        QSize minimumSizeHint() const override { return sizeHint(); }

    protected:
        bool hitButton(const QPoint& pos) const override;
        void paintEvent(QPaintEvent* event) override;
    };

    // These two only take the mouse wheel while focused: they sit in a scrolling page, and
    // scrolling past one must not silently change a setting.
    class ComboBox : public QComboBox {
    public:
        explicit ComboBox(QWidget* parent = nullptr);

    protected:
        void paintEvent(QPaintEvent* event) override;
        void wheelEvent(QWheelEvent* event) override;
    };

    class SpinBox : public QSpinBox {
    public:
        explicit SpinBox(QWidget* parent = nullptr);

    protected:
        void paintEvent(QPaintEvent* event) override;
        void wheelEvent(QWheelEvent* event) override;
    };

    // One setting: title and description on the left, its control on the right. Clicking
    // anywhere on the row flips a ToggleSwitch.
    class SettingRow : public QWidget {
    public:
        SettingRow(const QString& title, const QString& description, QWidget* control,
                   QWidget* secondControl = nullptr);
        void SetDescription(const QString& text);

    protected:
        void mouseReleaseEvent(QMouseEvent* event) override;

    private:
        QLabel* m_description = nullptr;
        ToggleSwitch* m_toggle = nullptr;
    };

    // Rounded panel. Draws a divider between the visible widgets added with AddRow().
    class Card : public QFrame {
    public:
        explicit Card(QWidget* parent = nullptr);
        SettingRow* AddRow(const QString& title, const QString& description, QWidget* control,
                           QWidget* secondControl = nullptr);

    protected:
        void paintEvent(QPaintEvent* event) override;

    private:
        QVBoxLayout* m_layout = nullptr;
        QList<QWidget*> m_rows;
    };

    // Thumbnail grid of wallpapers whose columns always fill the width.
    class WallpaperGrid : public QListWidget {
        Q_OBJECT

    public:
        enum Role {
            PathRole = Qt::UserRole,
            ThumbRole,
            CaptionRole, // second line: the media type, or what is wrong with the file
            ActiveRole,  // currently the wallpaper
            MissingRole, // the file is gone
        };
        // Picker: a click ticks the item. Otherwise cards show a "more" button on hover.
        enum class Mode { Browse, Picker };

        explicit WallpaperGrid(Mode mode, QWidget* parent = nullptr);
        Mode mode() const { return m_mode; }
        QListWidgetItem* AddWallpaper(const QString& path, const QString& name, const QString& thumb,
                                      const QString& caption);

    Q_SIGNALS:
        void menuRequested(QListWidgetItem* item, const QPoint& globalPos);

    protected:
        void resizeEvent(QResizeEvent* event) override;
        void mousePressEvent(QMouseEvent* event) override;
        void mouseReleaseEvent(QMouseEvent* event) override;
        void contextMenuEvent(QContextMenuEvent* event) override;

    private:
        void updateGrid();
        QListWidgetItem* itemWithMenuAt(const QPoint& pos) const;

        Mode m_mode;
        bool m_menuPressed = false;
    };

    class WallpaperDelegate : public QStyledItemDelegate {
    public:
        explicit WallpaperDelegate(WallpaperGrid* grid) : QStyledItemDelegate(grid), m_grid(grid) {}
        void paint(QPainter* painter, const QStyleOptionViewItem& option,
                   const QModelIndex& index) const override;
        static QRect MenuRect(const QRect& cell);

    private:
        WallpaperGrid* m_grid;
    };
}
