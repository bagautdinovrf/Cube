#include <QtTest/QTest>

#include "geometry.h"

#include <algorithm>
#include <limits>

namespace {

bool hasNode(const Model &model, Vec3 point)
{
    return std::ranges::any_of(model.nodes(), [point](Vec3 p) { return near(point, p); });
}

// Radius 5. None of the defining points lie on either axis.
bool horizontalCircle(Model &model, double x = 0, double z = 0)
{
    return model.addCircle({x + 4, 3, z}, {x + 4, -3, z}, {x - 4, 3, z});
}

bool verticalCircle(Model &model, double x = 0, double z = 0)
{
    return model.addCircle({x + 4, 0, z + 3}, {x + 4, 0, z - 3}, {x - 4, 0, z + 3});
}

} // namespace

class GeometryTest : public QObject {
    Q_OBJECT

private slots:
    void startingCube()
    {
        const Model model = Model::cube();
        QCOMPARE(model.lines.size(), 12u);
        QCOMPARE(model.nodes().size(), 8u);
        for (const Segment &line : model.lines) {
            QVERIFY(line.frame);
            QCOMPARE(length(line.b - line.a), 20.0);
        }
    }

    void connectFaceCenters()
    {
        Model model = Model::cube();
        for (double z : {-10.0, 10.0}) {
            QVERIFY(model.add({-10, -10, z}, {10, 10, z}));
            QVERIFY(model.add({-10, 10, z}, {10, -10, z}));
            QVERIFY(hasNode(model, {0, 0, z}));
        }
        QCOMPARE(model.nodes().size(), 10u);
        QVERIFY(model.add({0, 0, -10}, {0, 0, 10}));
        QVERIFY(!model.lines.back().frame);
        QCOMPARE(model.nodes().size(), 10u);
        QVERIFY(model.add({-10, -10, -10}, {10, 10, 10}));
        QVERIFY(model.add({10, -10, -10}, {-10, 10, 10}));
        QVERIFY(hasNode(model, {}));
        QCOMPARE(model.nodes().size(), 11u);
    }

    void skewAndOutsideSegments()
    {
        Model model;
        QVERIFY(model.add({-1, 0, 0}, {1, 0, 0}));
        QVERIFY(model.add({0, -1, 1}, {0, 1, 1}));
        QVERIFY(model.add({2, -1, 0}, {2, 1, 0}));
        QVERIFY(model.add({-0.5, 1, 0}, {-0.5, 2, 0}));
        QCOMPARE(model.nodes().size(), 8u);
    }

    void multipleIntersectionsOnNewLine()
    {
        Model model;
        QVERIFY(model.add({1, 1, 0}, {1, 1, 5}));
        QVERIFY(model.add({2, 5, 2}, {2, 0, 2}));
        QVERIFY(model.add({0, 0, 0}, {3, 3, 3}));
        QVERIFY(hasNode(model, {1, 1, 1}));
        QVERIFY(hasNode(model, {2, 2, 2}));
        QCOMPARE(model.nodes().size(), 8u);
    }

    void collinearAndInvalidSegments()
    {
        Model model;
        QVERIFY(!model.add({}, {}));
        QVERIFY(!model.add({}, {0, 1e-10, 0}));
        QVERIFY(!model.add({}, {std::numeric_limits<double>::infinity(), 0, 0}));
        QVERIFY(!model.add({}, {0, std::numeric_limits<double>::quiet_NaN(), 0}));
        QVERIFY(model.add({}, {2, 2, 2}));
        QVERIFY(!model.add({2, 2, 2}, {}));
        QVERIFY(!model.add({}, {1, 1, 1}));
        QVERIFY(!model.add({3, 3, 3}, {1, 1, 1}));
        QVERIFY(!model.add({-1, -1, -1}, {4, 4, 4}));
        QVERIFY(model.add({3, 3, 3}, {2, 2, 2}));
        QVERIFY(model.add({8, 8, 8}, {6, 6, 6}));
        QCOMPARE(model.lines.size(), 3u);
        QCOMPARE(model.nodes().size(), 5u);
    }

    void endpointAndNearbyCrossingAreOneNode()
    {
        Model model;
        QVERIFY(model.add({-1, 0, 0}, {1, 0, 0}));
        QVERIFY(model.add({1e-10, -1, 0}, {1e-10, 1, 0}));
        QVERIFY(model.add({-1e-10, 0, 0}, {0, 0, 1}));
        QCOMPARE(model.nodes().size(), 6u);
        QVERIFY(hasNode(model, {}));
    }

    void removalPreservesDependentEndpoints()
    {
        Model model;
        QVERIFY(model.add({-1, 0, 0}, {1, 0, 0}));
        QVERIFY(model.add({0, -1, 0}, {0, 1, 0}));
        QVERIFY(model.add({}, {0, 0, 1}));
        model.remove(1);
        QVERIFY(hasNode(model, {}));
        QCOMPARE(model.nodes().size(), 4u);
        model.remove(1);
        QVERIFY(!hasNode(model, {}));
        QCOMPARE(model.nodes().size(), 2u);
        model.remove(-1);
        model.remove(1);
        QCOMPARE(model.lines.size(), 1u);
    }

    void obliqueCircumcircle()
    {
        const Vec3 center{999990, -700000, 100000};
        const Vec3 u{3, 4, 0}, v{0, 0, 5};
        Model model;
        QVERIFY(model.addCircle(center + u, center + v, center - u));
        const auto circle = circumcircle(model.circles.front());
        QVERIFY(circle);
        QVERIFY(near(circle->center, center));
        QVERIFY(near(circle->normal, {0.8, -0.6, 0}));
        QCOMPARE(circle->radius, 5.0);
        QCOMPARE(model.nodes().size(), 3u);
        QVERIFY(!hasNode(model, center));
        QVERIFY(!model.addCircle(center - u, center + v, center + u));
        QVERIFY(!model.addCircle(center + u, center - v, center - u));
        QCOMPARE(model.circles.size(), 1u);
    }

    void invalidCircles()
    {
        Model model;
        QVERIFY(!model.addCircle({}, {}, {1, 1, 1}));
        QVERIFY(!model.addCircle({}, {1, 1, 1}, {-1, -1, -1}));
        QVERIFY(!model.addCircle({-10, 0, 0}, {0, 1e-9, 0}, {10, 0, 0}));
        QVERIFY(!model.addCircle({-10, 0, 0}, {0, 1e-5, 0}, {10, 0, 0}));
        QVERIFY(!model.addCircle({}, {1, 0, 0}, {0, std::numeric_limits<double>::quiet_NaN(), 0}));
        QVERIFY(model.circles.empty());
    }

    void segmentCircleSecantAndTangent()
    {
        Model model;
        QVERIFY(horizontalCircle(model));
        QVERIFY(model.add({-6, 0, 0}, {6, 0, 0}));
        QCOMPARE(model.nodes().size(), 7u);
        QVERIFY(hasNode(model, {-5, 0, 0}));
        QVERIFY(hasNode(model, {5, 0, 0}));
        QVERIFY(model.add({-6, 5, 0}, {6, 5, 0}));
        QCOMPARE(model.nodes().size(), 10u);
        QVERIFY(hasNode(model, {0, 5, 0}));
        model.remove(0);
        QVERIFY(model.add({2, 0, 0}, {6, 0, 0}));
        QVERIFY(!hasNode(model, {-5, 0, 0}));
        QVERIFY(hasNode(model, {5, 0, 0}));
    }

    void segmentPiercingCirclePlane()
    {
        Model model;
        QVERIFY(horizontalCircle(model));
        QVERIFY(model.add({0, -5, -2}, {0, -5, 2}));
        QVERIFY(hasNode(model, {0, -5, 0}));
        QVERIFY(model.add({0, 0, -2}, {0, 0, 2}));
        QVERIFY(!hasNode(model, {}));
        QVERIFY(model.add({-6, 0, 3}, {6, 0, 3}));
        QCOMPARE(model.nodes().size(), 10u);
    }

    void coplanarCircles()
    {
        Model model;
        QVERIFY(horizontalCircle(model));
        QVERIFY(horizontalCircle(model, 6));
        QCOMPARE(model.nodes().size(), 8u);
        QVERIFY(hasNode(model, {3, 4, 0}));
        QVERIFY(hasNode(model, {3, -4, 0}));

        model.circles.pop_back();
        QVERIFY(horizontalCircle(model, 10));
        QCOMPARE(model.nodes().size(), 7u);
        QVERIFY(hasNode(model, {5, 0, 0}));

        model.circles.pop_back();
        QVERIFY(model.addCircle({3, 2, 0}, {1, 0, 0}, {3, -2, 0}));
        QCOMPARE(model.nodes().size(), 7u);
        QVERIFY(hasNode(model, {5, 0, 0}));
    }

    void circlesInDifferentPlanes()
    {
        Model model;
        QVERIFY(horizontalCircle(model));
        QVERIFY(verticalCircle(model));
        QCOMPARE(model.nodes().size(), 8u);
        QVERIFY(hasNode(model, {5, 0, 0}));
        QVERIFY(hasNode(model, {-5, 0, 0}));
        QVERIFY(!hasNode(model, {}));

        model.circles.pop_back();
        QVERIFY(verticalCircle(model, 2, 4));
        QCOMPARE(model.nodes().size(), 7u);
        QVERIFY(hasNode(model, {5, 0, 0}));
        QVERIFY(!hasNode(model, {-1, 0, 0}));

        model.circles.pop_back();
        QVERIFY(verticalCircle(model, 2, 3));
        QCOMPARE(model.nodes().size(), 6u);

        model.circles.pop_back();
        QVERIFY(horizontalCircle(model, 6, 1));
        QCOMPARE(model.nodes().size(), 6u);
    }

    void circleIntersectionBecomesReusableNode()
    {
        Model model;
        QVERIFY(horizontalCircle(model));
        QVERIFY(verticalCircle(model));
        QVERIFY(model.add({5, 0, 0}, {5, 5, 0}));
        QVERIFY(!model.lines.front().color);
        QVERIFY(!model.circles.front().color);
        model.lines.front().color = 0x11aaff;
        model.circles.front().color = 0x990000;
        QCOMPARE(model.nodes().size(), 9u);
        model.circles.pop_back();
        QVERIFY(hasNode(model, {5, 0, 0}));
        QVERIFY(!hasNode(model, {-5, 0, 0}));
    }
};

QTEST_APPLESS_MAIN(GeometryTest)
#include "geometry_test.moc"
