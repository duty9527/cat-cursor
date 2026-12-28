#pragma once

#include "Model.hpp"
#include "Style.hpp"

#include <QDialog>
#include <QElapsedTimer>
#include <QImage>
#include <QPushButton>
#include <QTimer>
#include <QWidget>
#include <functional>

namespace cat {

enum class Bit : int {
    Coat, EyeSize, PupilSize, Body, Head, Ears, Tail, Fluff,
    Extras, Edge, Size, Opacity, Volume
};

void drawBit(QPainter& p, Bit bit, qreal side, qreal f, const Style& s);
void drawCatFace(QPainter& p, qreal cx, qreal cy, qreal z, const Style& s);
void drawYarnIcon(QPainter& p, QPointF at, qreal r, const QColor& color, qreal turnDeg);
QPixmap renderBitPixmap(Bit bit, int side, qreal f, const Style& s);
QPixmap renderYarnPixmap(int side, const QColor& color);
QPixmap renderPowerSymbol(Power pw, int side, const QColor& tint);

class PillButton : public QPushButton {
    Q_OBJECT
public:
    explicit PillButton(const QString& text, QWidget* parent = nullptr);
    void setLookStyle(Look look, bool active, const QColor& customFill = QColor());
};

class PlaySlider : public QWidget {
    Q_OBJECT
public:
    PlaySlider(const QString& label, Bit part, double minVal, double maxVal, double val, QWidget* parent = nullptr);

    void setVisuals(Look look, const Style& style);
    void setValue(double v);
    double value() const { return val; }
    void setLabel(const QString& l) { labelText = l; update(); }

Q_SIGNALS:
    void valueChanged(double v);
    void editingFinished();

protected:
    QSize sizeHint() const override { return {260, 58}; }
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;
    void keyPressEvent(QKeyEvent* e) override;

private:
    double fracVal() const;
    void setFromX(double x);

    QString labelText;
    Bit part;
    Look look = Look::Yarn;
    Style style;
    double minV = 0.0, maxV = 1.0, val = 0.5;
    bool dragging = false;
    double grabOffset = 0.0;

    // Yarn wobble animation
    QTimer wobbleTimer;
    QElapsedTimer wobbleClock;
    double wobblePush = 0.0;
    bool wobbleLive = false;
};

class PlayToggle : public QWidget {
    Q_OBJECT
public:
    PlayToggle(const QString& label, bool checked, bool plain = false, QWidget* parent = nullptr);

    void setVisuals(Look look, const Style& style);
    void setChecked(bool on);
    bool isChecked() const { return checked; }
    void setLabel(const QString& l) { labelText = l; updateGeometry(); update(); }

Q_SIGNALS:
    void toggled(bool on);

protected:
    QSize sizeHint() const override;
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent* e) override;

private:
    QString labelText;
    bool checked = false;
    bool plain = false;
    Look look = Look::Yarn;
    Style style;
    double animPos = 0.0;
    QTimer animTimer;
};

class Swatches : public QWidget {
    Q_OBJECT
public:
    Swatches(const QString& label, const QString& hex, QWidget* parent = nullptr);
    void setVisuals(Look look, const QString& hex);

Q_SIGNALS:
    void colorPicked(const QString& hex);

protected:
    QSize sizeHint() const override { return {280, 54}; }
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent* e) override;

private:
    QString labelText;
    Look look = Look::Yarn;
    QString hex = "050505";
};

struct TileItem {
    QString id;
    QString label;
    QPixmap pixmap;
    bool active = false;
    std::function<void()> onPick;
};

class TilesGrid : public QWidget {
    Q_OBJECT
public:
    TilesGrid(const QString& label, int columns, QWidget* parent = nullptr);
    void setItems(Look look, const QVector<TileItem>& items);

private:
    QString labelText;
    int cols = 4;
};

class LanguageDialog : public QDialog {
    Q_OBJECT
public:
    LanguageDialog(Model* model, QWidget* parent = nullptr);

private:
    void rebuild();
    Model* model = nullptr;
};

} // namespace cat
