#include "viewport.h"

#include <QMouseEvent>
#include <QPainter>
#include <QTimer>
#include <algorithm>
#include <cmath>
#include <numbers>

namespace {
constexpr double pi = std::numbers::pi;
const QColor accent("#2261e8");
const QColor violet("#7845cf");
const QColor ink("#2b405b");
const QColor amber("#db6708");

QString mm(double x)
{
    if (std::abs(x) < 1e-8)
        x = 0;
    return QString::number(x, 'g', 6).replace('.', ',');
}

QPen stroke(QColor color, double width)
{
    return QPen(color, width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
}

// Only screen drawing and picking use chords. The model stores exact circles.
std::vector<Vec3> outline(const CircleGeometry &circle, double pixelsPerUnit)
{
    const auto [center, normal, radius] = circle;
    const Vec3 axis = std::abs(normal.z) < .9 ? Vec3{0,0,1} : Vec3{1,0,0};
    const Vec3 tangent = cross(normal, axis);
    const Vec3 u = tangent * (radius / length(tangent)), v = cross(normal, u);
    const double pixels = radius * pixelsPerUnit;
    const int steps = int(std::clamp(std::ceil(6 * std::sqrt(pixels)), 48., 2048.));
    const double c = std::cos(2 * pi / steps), s = std::sin(2 * pi / steps);
    std::vector<Vec3> points;
    points.reserve(steps + 1);
    double x = 1, y = 0;
    for (int i = 0; i < steps; ++i) {
        points.push_back(center + u * x + v * y);
        const double nx = c * x - s * y;
        y = s * x + c * y;
        x = nx;
    }
    points.push_back(points.front());
    return points;
}
}

Color &Viewport::Object::color(Model &model) const
{
    return kind == Line ? model.lines[index].color : model.circles[index].color;
}

Color Viewport::Object::color(const Model &model) const
{
    return kind == Line ? model.lines[index].color : model.circles[index].color;
}

Viewport::Viewport(QWidget *parent) : QOpenGLWidget(parent), m_timer(new QTimer(this))
{
    setObjectName("viewport");
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    setCursor(Qt::CrossCursor);
    m_timer->setSingleShot(true);
    connect(m_timer, &QTimer::timeout, this, [this] { m_warning.clear(); update(); });
    setAngles(0.59, 0.41);
}

void Viewport::setModel(const Model &model, Change change)
{
    m_model = model;
    if (change == Change::Colors) {
        emit selectionChanged();
        update();
        return;
    }
    m_nodes = model.nodes();
    m_circles.clear();
    for (const auto &circle : model.circles)
        m_circles.push_back(circumcircle(circle).value());
    m_midpoints.clear();
    for (const auto &line : m_model.lines)
        m_midpoints.push_back((line.a + line.b) * 0.5);
    cancel();
}

void Viewport::setAngles(double yaw, double pitch)
{
    m_yaw = yaw;
    m_pitch = pitch;
    const auto c = std::cos(yaw), s = std::sin(yaw);
    const auto cp = std::cos(pitch), sp = std::sin(pitch);
    m_right = {c, s, 0};
    m_up = {-s * sp, c * sp, cp};
    m_eye = {s * cp, -c * cp, sp};
}

void Viewport::setView(View view)
{
    switch (view) {
    case View::Free:  setAngles(0.59, 0.41); break;
    case View::Iso:   setAngles(pi / 4, std::asin(1.0 / std::sqrt(3.0))); break;
    case View::Front: setAngles(0, 0); break;
    case View::Top:   setAngles(0, pi / 2); break;
    case View::Right: setAngles(pi / 2, 0); break;
    }
    emit viewChanged(view);
    fit();
}

void Viewport::fit()
{
    m_center = {};
    m_radius = 10;
    if (!m_nodes.empty()) {
        Vec3 lo = m_nodes.front(), hi = lo;
        const auto include = [&](Vec3 v) {
            lo = {std::min(lo.x, v.x), std::min(lo.y, v.y), std::min(lo.z, v.z)};
            hi = {std::max(hi.x, v.x), std::max(hi.y, v.y), std::max(hi.z, v.z)};
        };
        for (auto v : m_nodes)
            include(v);
        for (auto [center, normal, radius] : m_circles) {
            const auto extent = [radius](double n) {
                return radius * std::sqrt(std::max(0., 1 - n * n));
            };
            const Vec3 half{extent(normal.x), extent(normal.y), extent(normal.z)};
            include(center - half);
            include(center + half);
        }
        m_center = (lo + hi) * 0.5;
        auto d = hi - lo;
        m_radius = std::max({d.x, d.y, d.z, 1.e-6}) * 0.5;
    }
    m_pan = {};
    m_zoom = 1;
    emit zoomChanged(100);
    refresh();
}

double Viewport::scale() const
{
    return m_zoom * std::min(width() * 0.265, (height() - 88) * 0.255) / m_radius;
}

QPointF Viewport::project(Vec3 p) const
{
    const auto d = p - m_center;
    return QPointF(width() * .5, height() * .5) + m_pan
           + scale() * QPointF(dot(d, m_right), -dot(d, m_up));
}

void Viewport::zoomAt(double factor, QPointF pos)
{
    const double next = std::clamp(m_zoom * factor, .15, 50.0);
    const auto offset = pos - QPointF(width() * .5, height() * .5);
    m_pan = offset - (offset - m_pan) * (next / m_zoom);
    m_zoom = next;
    emit zoomChanged(qRound(m_zoom * 100));
    refresh();
}

void Viewport::zoom(double factor)
{
    zoomAt(factor, QPointF(width() * .5, height() * .5));
}

std::optional<Viewport::Snap> Viewport::snapAt(QPointF pos) const
{
    std::optional<Snap> best;
    double bestDistance = 12.0, depth = 0;
    const auto consider = [&](Vec3 point, int index) {
        const double distance = QLineF(pos, project(point)).length();
        const double z = dot(point, m_eye);
        if (distance < bestDistance - .01
            || (std::abs(distance - bestDistance) < .01 && z > depth + 1e-8)) {
            best = Snap{point, index};
            bestDistance = distance;
            depth = z;
        }
    };
    for (int i = 0; i < int(m_nodes.size()); ++i)
        consider(m_nodes[i], i);
    if (m_tool != Tool::Select && m_midSnap)
        for (auto v : m_midpoints)
            consider(v, -1);
    return best;
}

std::optional<Viewport::Object> Viewport::objectAt(QPointF pos) const
{
    std::optional<Object> best;
    double bestDistance = 7.0, depth = 0;
    const auto consider = [&](Object object, Vec3 from, Vec3 to) {
        const QPointF a = project(from), v = project(to) - a;
        const double size2 = QPointF::dotProduct(v, v);
        if (size2 < 1e-6)
            return;
        const double t = std::clamp(QPointF::dotProduct(pos - a, v) / size2, 0., 1.);
        const double distance = QLineF(pos, a + t * v).length();
        const double z = dot(from + (to - from) * t, m_eye);
        if (distance < bestDistance - .01
            || (std::abs(distance - bestDistance) < .01 && z > depth)) {
            best = object;
            bestDistance = distance;
            depth = z;
        }
    };
    for (int i = 0; i < int(m_model.lines.size()); ++i) {
        const auto &s = m_model.lines[i];
        consider({Object::Line, i}, s.a, s.b);
    }
    for (int i = 0; i < int(m_circles.size()); ++i) {
        const auto &circle = m_circles[i];
        if (QLineF(pos, project(circle.center)).length() > circle.radius * scale() + bestDistance)
            continue;
        const auto points = outline(circle, scale());
        for (size_t j = 1; j < points.size(); ++j)
            consider({Object::Circle, i}, points[j - 1], points[j]);
    }
    return best;
}

std::optional<CircleGeometry> Viewport::circlePreview() const
{
    if (!m_second || !m_hover)
        return std::nullopt;
    return circumcircle({m_start->point, m_second->point, m_hover->point});
}

void Viewport::setTool(Tool tool)
{
    m_tool = tool;
    cancel();
}

void Viewport::enableMidpoints(bool enabled)
{
    m_midSnap = enabled;
    refresh();
}

void Viewport::showLabels(bool enabled)
{
    m_labels = enabled;
    update();
}

void Viewport::cancel()
{
    m_start.reset();
    m_second.reset();
    m_selectedPoint.reset();
    m_selection.clear();
    m_warning.clear();
    emit selectionChanged();
    refresh();
}

void Viewport::warn(const QString &message)
{
    m_warning = message;
    m_timer->start(2600);
    update();
}

void Viewport::refresh()
{
    bool picking = m_inside && !m_drag;
    m_hover = picking ? snapAt(m_mouse) : std::nullopt;
    m_hoverObject = picking && !m_hover && m_tool == Tool::Select ? objectAt(m_mouse) : std::nullopt;
    if (m_drag)
        setCursor(Qt::ClosedHandCursor);
    else if (m_hover || m_hoverObject)
        setCursor(Qt::PointingHandCursor);
    else
        setCursor(m_tool == Tool::Select ? Qt::ArrowCursor : Qt::CrossCursor);
    inspect();
    update();
}

void Viewport::inspect()
{
    if (m_selection.size() > 1) {
        const auto lines = std::ranges::count_if(m_selection, [](Object o) { return o.kind == Object::Line; });
        emit inspectionChanged(QString("Выбрано объектов: %1").arg(m_selection.size()),
                               QString("Отрезки  %1    Окружности  %2").arg(lines).arg(m_selection.size() - lines));
        return;
    }
    if (m_tool == Tool::Circle) {
        const auto preview = circlePreview();
        const QString details = preview ? QString("Радиус   %1 мм").arg(mm(preview->radius))
            : m_second ? "Наведите на третий узел для предпросмотра."
            : "Выберите три узла, которые не лежат на одной прямой.";
        emit inspectionChanged(QString("Окружность   %1 / 3").arg(m_second ? 2 : m_start ? 1 : 0), details);
        return;
    }
    const auto point = m_selectedPoint ? m_selectedPoint : (m_hover ? m_hover : m_start);
    const auto obj = !m_selection.empty() ? std::optional(*m_selection.begin())
                                          : (m_selectedPoint ? std::nullopt : m_hoverObject);
    if (obj && obj->kind == Object::Circle) {
        const double radius = m_circles[obj->index].radius;
        emit inspectionChanged(QString("Окружность %1").arg(obj->index + 1),
                               QString("Радиус   %1 мм").arg(mm(radius)));
    } else if (obj) {
        const auto &s = m_model.lines[obj->index];
        QString title = s.frame ? "Ребро %1" : "Отрезок %1";
        emit inspectionChanged(title.arg(obj->index + 1), QString("Длина   %1 мм").arg(mm(length(s.b - s.a))));
    } else if (point) {
        auto [p, i] = *point;
        QString info = QString("X  %1    Y  %2    Z  %3").arg(mm(p.x), mm(p.y), mm(p.z));
        if (m_start && !near(m_start->point, p))
            info += QString("\nДлина   %1 мм").arg(mm(length(p - m_start->point)));
        emit inspectionChanged(i < 0 ? "Середина отрезка" : QString("Узел %1").arg(i + 1), info);
    } else {
        emit inspectionChanged("Свойства", m_tool == Tool::Draw
            ? "Наведите на узел, чтобы увидеть его координаты."
            : "Для выбора нескольких объектов удерживайте Ctrl.");
    }
}

void Viewport::click(Qt::KeyboardModifiers modifiers)
{
    m_warning.clear();
    if (m_tool == Tool::Select) {
        const bool multi = modifiers.testFlag(Qt::ControlModifier) || modifiers.testFlag(Qt::ShiftModifier);
        if (multi && !m_hoverObject)
            return;
        if (!multi)
            m_selection.clear();
        m_selectedPoint = m_hover;
        if (m_hoverObject && !m_selection.insert(*m_hoverObject).second)
            m_selection.erase(*m_hoverObject);
        emit selectionChanged();
    } else if (m_hover) {
        if (!m_start)
            m_start = m_hover;
        else if (near(m_start->point, m_hover->point)) {
            m_start = m_second;
            m_second.reset();
        } else if (m_tool == Tool::Circle) {
            if (!m_second)
                m_second = m_hover;
            else if (near(m_second->point, m_hover->point))
                m_second.reset();
            else
                emit drawCircle(m_start->point, m_second->point, m_hover->point);
        } else
            emit drawLine(m_start->point, m_hover->point);
    }
    refresh();
}

void Viewport::mousePressEvent(QMouseEvent *e)
{
    if (m_drag)
        return;
    m_mouse = e->position();
    m_inside = true;
    if (e->button() == Qt::RightButton || e->button() == Qt::MiddleButton)
        m_drag = e->button();
    refresh();
    if (e->button() == Qt::LeftButton)
        click(e->modifiers());
}

void Viewport::mouseReleaseEvent(QMouseEvent *e)
{
    if (e->button() == m_drag) {
        m_drag = Qt::NoButton;
        m_mouse = e->position();
        m_inside = rect().contains(e->pos());
        refresh();
    }
}

void Viewport::mouseMoveEvent(QMouseEvent *e)
{
    const QPointF delta = e->position() - m_mouse;
    m_mouse = e->position();
    m_inside = true;
    if (!(e->buttons() & m_drag))
        m_drag = Qt::NoButton;
    if (m_drag == Qt::RightButton) {
        setAngles(m_yaw - delta.x() * .008,
                  std::clamp(m_pitch + delta.y() * .008, -pi / 2, pi / 2));
        emit viewChanged(View::Free);
    } else if (m_drag == Qt::MiddleButton) {
        m_pan += delta;
    }
    refresh();
}

void Viewport::leaveEvent(QEvent *e)
{
    m_inside = false;
    refresh();
    QOpenGLWidget::leaveEvent(e);
}

void Viewport::wheelEvent(QWheelEvent *e)
{
    m_mouse = e->position();
    m_inside = true;
    zoomAt(std::pow(1.15, e->angleDelta().y() / 120.), m_mouse);
    e->accept();
}

void Viewport::resizeEvent(QResizeEvent *e)
{
    QOpenGLWidget::resizeEvent(e);
    refresh();
}

bool Viewport::hiddenEdge(const Segment &line) const
{
    // An edge of the starting cube is behind both of its adjacent faces.
    auto back = [](double a, double b, double view) {
        return a == b && std::abs(a) == 10 && a * view < -1e-8;
    };
    return back(line.a.x, line.b.x, m_eye.x)
         + back(line.a.y, line.b.y, m_eye.y)
         + back(line.a.z, line.b.z, m_eye.z) == 2;
}

void Viewport::drawAxes(QPainter &p) const
{
    p.save();
    p.translate(66, height() - 69);
    QFont f = font();
    f.setBold(true);
    f.setPixelSize(12);
    p.setFont(f);
    const auto axis = [&](Vec3 dir, const QColor &color, const QString &name) {
        QPointF delta(dot(dir, m_right), -dot(dir, m_up));
        if (QPointF::dotProduct(delta, delta) < .02)
            return;
        p.setPen(stroke(color, 2));
        p.drawLine(QPointF(), delta * 32);
        p.setBrush(color);
        p.drawEllipse(delta * 32, 2., 2.);
        p.drawText(QRectF(-8, -9, 16, 18).translated(delta * 45), Qt::AlignCenter, name);
    };
    axis({1, 0, 0}, QColor("#dc515b"), "X");
    axis({0, 1, 0}, QColor("#03966f"), "Y");
    axis({0, 0, 1}, accent, "Z");
    p.setPen(stroke(Qt::white, 1.5));
    p.setBrush(ink);
    p.drawEllipse(QPointF(), 4., 4.);
    p.restore();
}

void Viewport::drawHint(QPainter &p, const QString &message) const
{
    p.save();
    QFont f = font();
    f.setPixelSize(14);
    f.setWeight(QFont::Medium);
    p.setFont(f);
    const auto text = QFontMetrics(f).elidedText(message, Qt::ElideRight, width() - 226);
    const int w = QFontMetrics(f).horizontalAdvance(text) + 38;
    QRectF box((width() - w) / 2., height() - 62, w, 38);
    p.setPen(Qt::NoPen);
    p.setBrush(m_warning.isEmpty() ? QColor("#233750") : QColor("#a94912"));
    p.drawRoundedRect(box, 19, 19);
    p.setPen(Qt::white);
    p.drawText(box, Qt::AlignCenter, text);
    p.restore();
}

void Viewport::paintGL()
{
    QPainter p(this);
    p.fillRect(rect(), QColor("#f5f8fc"));
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(stroke(QColor("#dbe3ee"), 1.55));
    for (int x = width() / 2 % 24; x < width(); x += 24)
        for (int y = height() / 2 % 24; y < height(); y += 24)
            p.drawPoint(QPointF(x, y));

    const auto highlight = [&](Object object, const auto &draw) {
        const bool selected = m_selection.contains(object);
        if (!selected && m_hoverObject != object)
            return;
        p.setPen(stroke(selected ? QColor("#ffcf85") : QColor("#92e1d3"), 9));
        draw();
        p.setPen(stroke(Qt::white, 5));
        draw();
    };
    const auto circlePath = [&](const CircleGeometry &geometry) {
        QPolygonF path;
        for (auto v : outline(geometry, scale()))
            path << project(v);
        return path;
    };
    for (int layer = 0; layer < 3; ++layer) {
        for (int i = 0; i < int(m_model.lines.size()); ++i) {
            const auto &s = m_model.lines[i];
            if (layer != (!s.frame ? 2 : hiddenEdge(s) ? 0 : 1))
                continue;
            const auto draw = [&] { p.drawLine(project(s.a), project(s.b)); };
            highlight({Object::Line, i}, draw);
            const auto base = layer == 0 ? QColor("#95a8c1") : layer == 1 ? ink : accent;
            QPen pen = stroke(s.color ? QColor::fromRgb(*s.color) : base, layer == 0 ? 2.2 : 2.8);
            if (layer == 0)
                pen.setDashPattern({4, 4});
            p.setPen(pen);
            draw();
        }
    }

    for (int i = 0; i < int(m_circles.size()); ++i) {
        const auto path = circlePath(m_circles[i]);
        const auto draw = [&] { p.drawPolyline(path); };
        highlight({Object::Circle, i}, draw);
        const auto &color = m_model.circles[i].color;
        p.setPen(stroke(color ? QColor::fromRgb(*color) : violet, 2.8));
        draw();
    }

    if (m_start && !m_drag && m_inside) {
        QPen preview = stroke(m_tool == Tool::Draw ? accent : violet, 2.2);
        preview.setDashPattern({3, 3});
        p.setPen(preview);
        if (m_tool == Tool::Draw)
            p.drawLine(project(m_start->point), m_hover ? project(m_hover->point) : m_mouse);
        else if (auto circle = circlePreview())
            p.drawPolyline(circlePath(*circle));
    }

    QFont labelFont = font();
    labelFont.setPixelSize(13);
    labelFont.setWeight(QFont::DemiBold);
    p.setFont(labelFont);
    for (int i = 0; i < int(m_nodes.size()); ++i) {
        const auto pos = project(m_nodes[i]);
        if (!rect().adjusted(-30, -30, 30, 30).contains(pos.toPoint()))
            continue;
        p.setPen(stroke(accent, 2.4));
        p.setBrush(Qt::white);
        p.drawEllipse(pos, 5.5, 5.5);
        if (m_labels) {
            const QString text = QString::number(i + 1);
            QRectF box(pos + QPointF(7, -25), QSizeF(p.fontMetrics().horizontalAdvance(text) + 8, 20));
            p.setPen(Qt::NoPen);
            p.drawRoundedRect(box, 4, 4);
            p.setPen(ink);
            p.drawText(box, Qt::AlignCenter, text);
        }
    }

    auto marker = [&](Snap snap, QColor color) {
        const auto pos = project(snap.point);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(color.red(), color.green(), color.blue(), 40));
        p.drawEllipse(pos, 14., 14.);
        p.setPen(stroke(Qt::white, 2));
        p.setBrush(color);
        if (snap.index == -1) {
            QPolygonF diamond{pos + QPointF(0, -9), pos + QPointF(9, 0),
                              pos + QPointF(0, 9), pos + QPointF(-9, 0)};
            p.drawPolygon(diamond);
        } else {
            p.drawEllipse(pos, 7., 7.);
        }
    };
    if (m_hover)
        marker(*m_hover, QColor("#049b86"));
    if (m_start)
        marker(*m_start, m_tool == Tool::Circle ? violet : accent);
    if (m_second)
        marker(*m_second, violet);
    if (m_selectedPoint)
        marker(*m_selectedPoint, amber);

    drawAxes(p);
    if (!m_warning.isEmpty())
        drawHint(p, m_warning);
    else if (m_nodes.empty())
        drawHint(p, "Нет узлов. Отмените удаление или создайте модель");
    else if (m_tool == Tool::Circle)
        drawHint(p, m_second ? "Выберите третий узел    ·    Esc для отмены" :
                    m_start ? "Выберите второй узел    ·    Esc для отмены" : "Выберите первый из трёх узлов");
    else if (m_tool == Tool::Draw)
        drawHint(p, m_start ? "Выберите второй узел    ·    Esc для отмены" : "Выберите первый узел");
    else
        drawHint(p, m_selection.empty() ? "Выберите узел, отрезок или окружность"
                                        : "Ctrl + щелчок для выбора нескольких");
}
