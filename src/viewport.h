#pragma once

#include <QOpenGLWidget>
#include <optional>
#include <set>
#include "geometry.h"

class QTimer;

class Viewport : public QOpenGLWidget
{
    Q_OBJECT
public:
    enum class Tool { Select, Draw, Circle };
    enum class Change { Geometry, Colors };
    enum class View { Free, Iso, Front, Top, Right };
    struct Object {
        enum Kind { Line, Circle };
        Kind kind;
        int index;
        auto operator<=>(const Object &) const = default;
        Color &color(Model &model) const;
        Color color(const Model &model) const;
    };

    explicit Viewport(QWidget *parent = nullptr);
    void setModel(const Model &model, Change change = Change::Geometry);
    const Model &model() const { return m_model; }
    qsizetype nodeCount() const { return m_nodes.size(); }
    const std::set<Object> &selection() const { return m_selection; }
    Tool tool() const { return m_tool; }
    void setTool(Tool tool);
    void setView(View view);
    void fit();
    void zoom(double factor);
    void enableMidpoints(bool enabled);
    void showLabels(bool enabled);
    void cancel();
    void warn(const QString &message);
    QPointF project(Vec3 p) const;

signals:
    void drawLine(Vec3 a, Vec3 b);
    void drawCircle(Vec3 a, Vec3 b, Vec3 c);
    void inspectionChanged(const QString &title, const QString &text);
    void selectionChanged();
    void viewChanged(View view);
    void zoomChanged(int percent);

protected:
    void paintGL() override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void leaveEvent(QEvent *e) override;
    void wheelEvent(QWheelEvent *e) override;
    void resizeEvent(QResizeEvent *e) override;

private:
    struct Snap {
        Vec3 point;
        int index; // -1 for a suggested midpoint
    };

    double scale() const;
    void setAngles(double yaw, double pitch);
    void zoomAt(double factor, QPointF pos);
    std::optional<Object> objectAt(QPointF pos) const;
    std::optional<CircleGeometry> circlePreview() const;
    std::optional<Snap> snapAt(QPointF pos) const;
    bool hiddenEdge(const Segment &line) const;
    void refresh();
    void click(Qt::KeyboardModifiers modifiers);
    void inspect();
    void drawAxes(QPainter &p) const;
    void drawHint(QPainter &p, const QString &message) const;

    Model m_model;
    std::vector<Vec3> m_nodes;
    std::vector<Vec3> m_midpoints;
    Tool m_tool = Tool::Draw;
    std::set<Object> m_selection;
    std::optional<Object> m_hoverObject;
    std::vector<CircleGeometry> m_circles;
    bool m_midSnap = true;
    bool m_labels = false;
    bool m_inside = false;
    std::optional<Snap> m_hover, m_start, m_second, m_selectedPoint;

    Vec3 m_right, m_up, m_eye;
    double m_yaw = 0, m_pitch = 0, m_zoom = 1, m_radius = 10;
    Vec3 m_center;
    QPointF m_pan, m_mouse;
    Qt::MouseButton m_drag = Qt::NoButton;
    QString m_warning;
    QTimer *m_timer;
};
