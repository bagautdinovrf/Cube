#pragma once

#include <cstdint>
#include <optional>
#include <vector>

#ifdef near
#  undef near
#endif

struct Vec3 {
    double x = 0, y = 0, z = 0;
};

constexpr Vec3 operator+(Vec3 a, Vec3 b)
{
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}

constexpr Vec3 operator-(Vec3 a, Vec3 b)
{
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}

constexpr Vec3 operator*(Vec3 a, double s)
{
    return {a.x * s, a.y * s, a.z * s};
}

constexpr double dot(Vec3 a, Vec3 b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

constexpr Vec3 cross(Vec3 a, Vec3 b)
{
    return {a.y * b.z - a.z * b.y,
            a.z * b.x - a.x * b.z,
            a.x * b.y - a.y * b.x};
}

double length(Vec3 v);
bool near(Vec3 a, Vec3 b);

using Color = std::optional<std::uint32_t>; // 0xRRGGBB, nullopt uses the default color

struct Segment {
    Vec3 a, b;
    bool frame = false;
    Color color{};
};

struct Circle {
    Vec3 a, b, c;
    Color color{};
};

struct CircleGeometry {
    Vec3 center, normal;
    double radius;
};

std::optional<CircleGeometry> circumcircle(const Circle &circle);

struct Model {
    std::vector<Segment> lines;
    std::vector<Circle> circles;

    static Model cube();
    bool add(Vec3 a, Vec3 b);
    bool addCircle(Vec3 a, Vec3 b, Vec3 c);
    void remove(int index);
    std::vector<Vec3> nodes() const;
};
