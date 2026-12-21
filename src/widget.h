#pragma once
#include "codex.h"
#include "desktop.h"
#include "settings.h"
#include "updates.h"
#include <QElapsedTimer>
#include <QLabel>
#include <QTimer>

class Widget : public QWidget {
    Q_OBJECT
  public:
    explicit Widget(const QString &initialScreen);
    void restorePosition(const QString &initialScreen = {});
  public slots:
    Q_SCRIPTABLE void reveal();

  protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void moveEvent(QMoveEvent *) override;
    void leaveEvent(QEvent *) override;
    void contextMenuEvent(QContextMenuEvent *) override;
    bool event(QEvent *) override;

  private:
    void refresh();
    void received(Reading r, const QString &failure);
    void tick();
    void settings();
    void togglePin();
    void savePosition();
    void watchScreen(QScreen *screen);
    void setDialGeometry(QRect bounds);
    void updateCursor(QPoint pt);
    void showPaceTip();
    void dragTo(QPoint global);
    int hit(QPoint pt) const;
    QString status() const;
    QSettings store;
    Preferences prefs;
    Updates updates{store};
    Desktop desktop;
    Codex codex;
    Reading reading;
    QLabel paceTip{this, Qt::ToolTip | Qt::WindowTransparentForInput | Qt::WindowDoesNotAcceptFocus};
    QString problem, requestedPath;
    QTimer clock, watch, animation, moved, rearranged;
    QElapsedTimer motion, spin, fade;
    qint64 checked = 0, attempt = 0, expired = 0;
    bool conserve = false, prevented = false;
    int hovered = -1, pressed = -1;
    QPoint pressPoint;
    QRect startBounds;
    Qt::Edges resizeCorner;
    bool dragging = false;
};
