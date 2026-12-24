#include "geometry.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <map>
#include <utility>

namespace {

constexpr double tolerance = 1e-8; // mm
constexpr double maxRadius = 2'000'000.0; // mm

bool onCircle(const CircleGeometry &circle, Vec3 p)
{
    const Vec3 delta = p - circle.center;
    return std::abs(dot(delta, circle.normal)) <= tolerance
        && std::abs(length(delta) - circle.radius) <= tolerance;
}

bool sameCircle(const CircleGeometry &a, const CircleGeometry &b)
{
    return near(a.center, b.center) && std::abs(a.radius - b.radius) <= tolerance
        && length(cross(a.normal, b.normal)) * std::max(a.radius, b.radius) <= tolerance;
}

bool overlaps(Segment first, Segment second)
{
    const Vec3 u = first.b - first.a;
    const Vec3 v = second.b - second.a;
    if (dot(u, u) < dot(v, v))
        std::swap(first, second);

    const double extent = length(first.b - first.a);
    const Vec3 axis = (first.b - first.a) * (1.0 / extent);
    const Vec3 a = second.a - first.a;
    const Vec3 b = second.b - first.a;
    if (length(cross(a, axis)) > tolerance || length(cross(b, axis)) > tolerance)
        return false;

    const auto [low, high] = std::minmax({dot(a, axis), dot(b, axis)});
    return std::min(extent, high) - std::max(0.0, low) > tolerance;
}

// Endpoints, including T junctions, are already in the node list.
std::optional<Vec3> interiorIntersection(const Segment &first, const Segment &second)
{
    const Vec3 u = first.b - first.a;
    const Vec3 v = second.b - second.a;
    const Vec3 normal = cross(u, v);
    const double denominator = dot(normal, normal);
    if (denominator <= 1e-30 * dot(u, u) * dot(v, v))
        return std::nullopt;

    const Vec3 offset = second.a - first.a;
    const double t = dot(cross(offset, v), normal) / denominator;
    const double s = dot(cross(offset, u), normal) / denominator;
    if (t <= 0 || t >= 1 || s <= 0 || s >= 1)
        return std::nullopt;

    // The projected lines may meet even when the 3D lines are skew.
    const Vec3 p = first.a + u * t;
    const Vec3 q = second.a + v * s;
    if (!near(p, q))
        return std::nullopt;
    return (p + q) * 0.5;
}

// Only inspect cells touching the tolerance box. A single cell can contain
// several distinct points, and nearly equal points can straddle a boundary.
class NodeIndex {
    using Cell = std::array<long long, 3>;
    std::multimap<Cell, std::size_t> cells;

    static Cell cell(Vec3 p)
    {
        constexpr double size = tolerance * 8;
        return {static_cast<long long>(std::floor(p.x / size)),
                static_cast<long long>(std::floor(p.y / size)),
                static_cast<long long>(std::floor(p.z / size))};
    }

public:
    std::vector<Vec3> points;

    void insert(Vec3 p)
    {
        constexpr Vec3 margin{tolerance, tolerance, tolerance};
        const auto low = cell(p - margin);
        const auto high = cell(p + margin);
        for (auto x = low[0]; x <= high[0]; ++x) {
            for (auto y = low[1]; y <= high[1]; ++y) {
                for (auto z = low[2]; z <= high[2]; ++z) {
                    const auto [begin, end] = cells.equal_range({x, y, z});
                    for (auto it = begin; it != end; ++it) {
                        if (near(points[it->second], p))
                            return;
                    }
                }
            }
        }
        cells.emplace(cell(p), points.size());
        points.push_back(p);
    }
};

// The foot is the point on the chord line closest to the circle center.
// At tangency, roundoff in the squared half-length can create two false nodes.
void chord(const CircleGeometry &circle, Vec3 foot, Vec3 direction, auto visit)
{
    const double d = length(foot - circle.center);
    if (d > circle.radius + tolerance)
        return;
    const double scale = std::max(circle.radius, length(circle.center));
    const double roundoff = std::min(tolerance, 16 * std::numeric_limits<double>::epsilon() * scale);
    if (circle.radius - d <= roundoff) {
        visit(foot);
        return;
    }
    const Vec3 offset = direction * std::sqrt((circle.radius - d) * (circle.radius + d));
    visit(foot - offset);
    visit(foot + offset);
}

void intersect(NodeIndex &index, const CircleGeometry &circle, const Segment &line)
{
    const Vec3 delta = line.b - line.a;
    const double a = dot(line.a - circle.center, circle.normal);
    const double b = dot(line.b - circle.center, circle.normal);
    if (std::abs(a) > tolerance || std::abs(b) > tolerance) {
        // A segment outside the circle plane can pierce it at most once.
        if ((a < 0) == (b < 0))
            return;
        const Vec3 p = line.a + delta * (a / (a - b));
        if (onCircle(circle, p))
            index.insert(p);
        return;
    }

    const double extent = length(delta);
    const Vec3 direction = delta * (1.0 / extent);
    const Vec3 foot = line.a + direction * dot(circle.center - line.a, direction);
    chord(circle, foot, direction, [&](Vec3 p) {
        const double t = dot(p - line.a, direction);
        if (t > 0 && t < extent && onCircle(circle, p))
            index.insert(p);
    });
}

void intersect(NodeIndex &index, const CircleGeometry &first, const CircleGeometry &second)
{
    const Vec3 delta = second.center - first.center;
    const double distance = length(delta);
    if (distance > first.radius + second.radius + tolerance
        || distance < std::abs(first.radius - second.radius) - tolerance)
        return;

    // A common point lies in the second plane and on the radical plane
    // obtained by subtracting the two sphere equations. Intersect the first
    // plane with the better conditioned of these, then check both equations.
    const Vec3 planes = cross(first.normal, second.normal);
    const Vec3 radical = cross(first.normal, delta);
    const bool usePlanes = length(planes) * first.radius > length(radical);
    const Vec3 axis = usePlanes ? planes : radical;
    const double norm = length(axis);
    if (norm == 0)
        return; // Parallel planes with coaxial circles.
    const double rhs = usePlanes ? dot(delta, second.normal)
        : 0.5 * (dot(delta, delta) + (first.radius - second.radius) * (first.radius + second.radius));
    const Vec3 direction = axis * (1.0 / norm);
    const Vec3 foot = first.center + cross(direction, first.normal) * (rhs / norm);
    chord(first, foot, direction, [&](Vec3 p) {
        if (onCircle(second, p))
            index.insert(p);
    });
}

} // namespace

double length(Vec3 v)
{
    return std::sqrt(dot(v, v));
}

bool near(Vec3 a, Vec3 b)
{
    const Vec3 delta = a - b;
    return dot(delta, delta) <= tolerance * tolerance;
}

std::optional<CircleGeometry> circumcircle(const Circle &circle)
{
    // Use the two shorter edges to avoid subtracting nearly equal long vectors.
    const std::array points{circle.a, circle.b, circle.c};
    const std::array opposite{length(circle.c - circle.b), length(circle.a - circle.c),
                              length(circle.b - circle.a)};
    const auto i = std::max_element(opposite.begin(), opposite.end()) - opposite.begin();
    const double longest = opposite[i];
    const Vec3 origin = points[i];
    const Vec3 u = points[(i + 1) % 3] - origin;
    const Vec3 v = points[(i + 2) % 3] - origin;
    const Vec3 area = cross(u, v);
    const double twiceArea = length(area);
    if (!std::isfinite(twiceArea) || twiceArea <= longest * std::max(tolerance, 1e-8 * longest))
        return std::nullopt;

    const Vec3 normal = area * (1.0 / twiceArea);
    const Vec3 offset = (cross(v, normal) * dot(u, u) + cross(normal, u) * dot(v, v))
                      * (0.5 / twiceArea);
    const CircleGeometry result{origin + offset, normal, length(offset)};
    if (result.radius > maxRadius || !onCircle(result, circle.a)
        || !onCircle(result, circle.b) || !onCircle(result, circle.c))
        return std::nullopt;
    return result;
}

Model Model::cube()
{
    const auto corner = [](int bits) -> Vec3 {
        return {bits & 1 ? 10.0 : -10.0,
                bits & 2 ? 10.0 : -10.0,
                bits & 4 ? 10.0 : -10.0};
    };

    Model model;
    for (int i = 0; i < 8; ++i) {
        for (const int axis : {1, 2, 4}) {
            if (!(i & axis))
                model.lines.push_back({corner(i), corner(i | axis), true});
        }
    }
    return model;
}

bool Model::add(Vec3 a, Vec3 b)
{
    if (near(a, b) || !std::isfinite(length(b - a)))
        return false;

    const Segment candidate{a, b};
    for (const Segment &line : lines) {
        if (overlaps(line, candidate))
            return false;
    }
    lines.push_back(candidate);
    return true;
}

bool Model::addCircle(Vec3 a, Vec3 b, Vec3 c)
{
    const Circle candidate{a, b, c};
    const auto geometry = circumcircle(candidate);
    if (!geometry)
        return false;
    for (const Circle &circle : circles) {
        if (const auto other = circumcircle(circle); other && sameCircle(*geometry, *other))
            return false;
    }
    circles.push_back(candidate);
    return true;
}

void Model::remove(int index)
{
    if (index >= 0 && static_cast<std::size_t>(index) < lines.size())
        lines.erase(lines.begin() + index);
}

std::vector<Vec3> Model::nodes() const
{
    NodeIndex index;
    for (const Segment &line : lines) {
        index.insert(line.a);
        index.insert(line.b);
    }
    for (const Circle &circle : circles) {
        index.insert(circle.a);
        index.insert(circle.b);
        index.insert(circle.c);
    }
    for (auto first = lines.begin(); first != lines.end(); ++first) {
        for (auto second = lines.begin(); second != first; ++second) {
            if (const auto p = interiorIntersection(*first, *second))
                index.insert(*p);
        }
    }
    std::vector<CircleGeometry> previous;
    previous.reserve(circles.size());
    for (const Circle &circle : circles) {
        const auto geometry = circumcircle(circle);
        if (!geometry)
            continue;
        for (const Segment &line : lines)
            intersect(index, *geometry, line);
        for (const auto &other : previous)
            intersect(index, *geometry, other);
        previous.push_back(*geometry);
    }
    return std::move(index.points);
}
