#include "mainwindow.h"
#include <QAbstractButton>
#include <QScreen>
#include <QSettings>
#include <QSurfaceFormat>
#include <QTemporaryDir>
#include <QTest>
#include <QApplication>
#include <QColorDialog>
#include <QTimer>
#include <cmath>

class EditorTest : public QObject
{
    Q_OBJECT

    QTemporaryDir m_settingsDir;

    static void click(Viewport *scene, Vec3 point, Qt::KeyboardModifiers modifiers = Qt::NoModifier)
    {
        QTest::mouseClick(scene, Qt::LeftButton, modifiers, scene->project(point).toPoint());
    }

    static void preview(MainWindow &w, const QString &name)
    {
        const auto dir = qEnvironmentVariable("CUBE_PREVIEW_DIR");
        if (!dir.isEmpty()) {
            QApplication::processEvents();
            QVERIFY(w.grab().save(dir + "/" + name + ".png"));
        }
    }

private slots:
    void initTestCase()
    {
        QVERIFY(m_settingsDir.isValid());
        QCoreApplication::setOrganizationName("CubeTest");
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settingsDir.path());
    }

    void cleanup()
    {
        QSettings().clear();
    }

    void restoreWindowGeometry()
    {
        MainWindow first;
        first.resize(QSize(900, 620).boundedTo(first.size()));
        first.move(first.screen()->availableGeometry().topLeft() + QPoint(12, 12));
        first.show();
        QVERIFY(QTest::qWaitForWindowExposed(&first));
        const QRect geometry = first.geometry();
        QVERIFY(first.close());

        MainWindow restored;
        restored.show();
        QVERIFY(QTest::qWaitForWindowExposed(&restored));
        QCOMPARE(restored.geometry(), geometry);
        restored.showMaximized();
        QTRY_VERIFY(restored.isMaximized());
        QVERIFY(restored.close());

        MainWindow maximized;
        maximized.show();
        QVERIFY(QTest::qWaitForWindowExposed(&maximized));
        QVERIFY(maximized.isMaximized());
    }

    void chooseColorForSelection()
    {
        MainWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        auto *v = w.findChild<Viewport *>();
        auto *select = w.findChild<QAbstractButton *>("select");
        auto *red = w.findChild<QAbstractButton *>("color_dc3545");
        auto *reset = w.findChild<QAbstractButton *>("color_reset");
        auto *custom = w.findChild<QAbstractButton *>("color_custom");
        QVERIFY(v && select && red && reset && custom);
        QTest::mouseClick(select, Qt::LeftButton);
        click(v, {0,-10,-10});
        click(v, {-10,0,-10}, Qt::ControlModifier);
        QCOMPARE(v->selection().size(), 2u);
        QVERIFY(red->isVisible());
        QVERIFY(reset->isChecked());
        QTest::mouseClick(red, Qt::LeftButton);
        QVERIFY(red->isChecked());
        QVERIFY(v->model().lines[0].color == 0xdc3545u);
        QVERIFY(v->model().lines[1].color == 0xdc3545u);
        QVERIFY(!v->model().lines[2].color);
        QCOMPARE(v->selection().size(), 2u);
        QTest::keyClick(v, Qt::Key_Z, Qt::ControlModifier);
        QVERIFY(!v->model().lines[0].color && !v->model().lines[1].color);
        QVERIFY(!w.isWindowModified());
        QTest::keyClick(v, Qt::Key_Y, Qt::ControlModifier);
        QVERIFY(red->isChecked());
        click(v, {-10,0,-10}, Qt::ControlModifier);
        QCOMPARE(v->selection().size(), 1u);
        QTimer::singleShot(0, &w, [] {
            if (auto *dialog = qobject_cast<QColorDialog *>(QApplication::activeModalWidget())) {
                dialog->setCurrentColor(QColor("#00ac71"));
                dialog->accept();
            }
        });
        QTest::mouseClick(custom, Qt::LeftButton);
        QVERIFY(v->model().lines[0].color == 0x00ac71u);
        QVERIFY(v->model().lines[1].color == 0xdc3545u);
        QTimer::singleShot(0, &w, [] {
            if (auto *dialog = qobject_cast<QColorDialog *>(QApplication::activeModalWidget()))
                dialog->reject();
        });
        QTest::mouseClick(custom, Qt::LeftButton);
        QVERIFY(v->model().lines[0].color == 0x00ac71u);
        click(v, {-10,0,-10}, Qt::ControlModifier);
        QVERIFY(!custom->isChecked() && !red->isChecked() && !reset->isChecked());
        QTest::mouseClick(reset, Qt::LeftButton);
        QVERIFY(!v->model().lines[0].color && !v->model().lines[1].color);
        QTest::keyClick(v, Qt::Key_Delete);
        QCOMPARE(v->model().lines.size(), 10u);
        QTest::keyClick(v, Qt::Key_Z, Qt::ControlModifier);
        QCOMPARE(v->model().lines.size(), 12u);
    }

    void circleThroughThreeNodes()
    {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const auto file = tmp.filePath("Окружность.cube");
        MainWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        auto *v = w.findChild<Viewport *>();
        auto *circle = w.findChild<QAbstractButton *>("circle");
        auto *select = w.findChild<QAbstractButton *>("select");
        auto *red = w.findChild<QAbstractButton *>("color_dc3545");
        auto *teal = w.findChild<QAbstractButton *>("color_079982");
        QVERIFY(v && circle && select && red && teal);
        QTest::mouseClick(circle, Qt::LeftButton);
        const Vec3 a{-10,-10,10}, b{10,-10,10}, c{10,10,10};
        click(v, a);
        click(v, b);
        click(v, {0,-10,10});
        QVERIFY(v->model().circles.empty());
        QVERIFY(!w.isWindowModified());
        click(v, c);
        QCOMPARE(v->model().circles.size(), 1u);
        QCOMPARE(v->nodeCount(), 8);
        QVERIFY(near(circumcircle(v->model().circles[0])->center, {0,0,10}));
        QTest::keyClick(v, Qt::Key_Z, Qt::ControlModifier);
        QVERIFY(v->model().circles.empty());
        QTest::keyClick(v, Qt::Key_Y, Qt::ControlModifier);
        QCOMPARE(v->model().circles.size(), 1u);
        click(v, b);
        click(v, c);
        click(v, {-10,10,10});
        QCOMPARE(v->model().circles.size(), 1u);

        QTest::mouseClick(select, Qt::LeftButton);
        const Vec3 onCircle{0, -std::sqrt(200.), 10};
        click(v, onCircle);
        QVERIFY(v->selection().contains({Viewport::Object::Circle, 0}));
        QTest::mouseClick(teal, Qt::LeftButton);
        QVERIFY(v->model().circles[0].color == 0x079982u);
        click(v, {0,-10,10});
        click(v, {10,0,10}, Qt::ControlModifier);
        click(v, {0,10,10}, Qt::ControlModifier);
        click(v, {-10,0,10}, Qt::ControlModifier);
        QCOMPARE(v->selection().size(), 4u);
        QTest::mouseClick(red, Qt::LeftButton);
        preview(w, "colors");
        w.resize(820, 580);
        preview(w, "colors-small");
        QVERIFY(w.saveFile(file));
        QTest::keyClick(v, Qt::Key_N, Qt::ControlModifier);
        QVERIFY(v->model().circles.empty());
        QVERIFY(w.openFile(file));
        QCOMPARE(v->model().circles.size(), 1u);
        QVERIFY(v->model().circles[0].color == 0x079982u);
        QCOMPARE(std::ranges::count_if(v->model().lines, [](const Segment &line) {
            return line.color == 0xdc3545u;
        }), 4);
        preview(w, "circle");
        click(v, onCircle);
        click(v, {0,-10,10}, Qt::ControlModifier);
        QTest::keyClick(v, Qt::Key_Delete);
        QVERIFY(v->model().circles.empty());
        QCOMPARE(v->model().lines.size(), 11u);
        QTest::keyClick(v, Qt::Key_Z, Qt::ControlModifier);
        QCOMPARE(v->model().circles.size(), 1u);
        QVERIFY(!w.isWindowModified());
    }

    void chooseFrontPointAndRotate()
    {
        MainWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        auto *v = w.findChild<Viewport *>();
        QVERIFY(v && v->isValid());
        v->setView(Viewport::View::Front);
        const Vec3 front{-10,-10,10}, back{-10,10,10};
        QCOMPARE(v->project(front), v->project(back));
        click(v, back);
        const auto center = v->rect().center();
        QTest::mousePress(v, Qt::RightButton, Qt::NoModifier, center);
        QTest::mouseMove(v, center + QPoint(76, 35));
        QTest::mouseRelease(v, Qt::RightButton, Qt::NoModifier, center + QPoint(76, 35));
        QVERIFY(QLineF(v->project(front), v->project(back)).length() > 20);
        click(v, {10,10,-10});
        QCOMPARE(v->model().lines.size(), 13u);
        QVERIFY(near(v->model().lines.back().a, front));
        QVERIFY(near(v->model().lines.back().b, {10,10,-10}));
        const auto before = v->project(back);
        QTest::mousePress(v, Qt::MiddleButton, Qt::NoModifier, center);
        QTest::mouseMove(v, center + QPoint(52, 0));
        QTest::mouseRelease(v, Qt::MiddleButton, Qt::NoModifier, center + QPoint(52, 0));
        QCOMPARE(v->project(back), before + QPointF(52,0));
    }

    void drawSaveAndReopen()
    {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const auto file = tmp.filePath("Куб.cube");
        MainWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        auto *v = w.findChild<Viewport *>();
        QVERIFY(v && v->isValid());
        QCOMPARE(v->nodeCount(), 8);
        QCOMPARE(v->model().lines.size(), 12u);
        preview(w, "cube");
        for (const double z : {10., -10.}) {
            click(v, {-10,-10,z});
            click(v, {10,10,z});
            click(v, {-10,10,z});
            click(v, {10,-10,z});
        }
        QCOMPARE(v->nodeCount(), 10);
        QCOMPARE(v->model().lines.size(), 16u);
        click(v, {0,0,10});
        click(v, {0,0,-10});
        QCOMPARE(v->model().lines.size(), 17u);
        QCOMPARE(length(v->model().lines.back().a - v->model().lines.back().b), 20.);
        QVERIFY(w.isWindowModified());
        QVERIFY(w.saveFile(file));
        QVERIFY(!w.isWindowModified());

        auto *select = w.findChild<QAbstractButton *>("select");
        QVERIFY(select);
        QTest::mouseClick(select, Qt::LeftButton);
        click(v, {0,0,0});
        QCOMPARE(v->selection().size(), 1u);
        QVERIFY(v->selection().contains({Viewport::Object::Line, 16}));
        QTest::keyClick(v, Qt::Key_Delete);
        QCOMPARE(v->model().lines.size(), 16u);
        QTest::keyClick(v, Qt::Key_Z, Qt::ControlModifier);
        QCOMPARE(v->model().lines.size(), 17u);
        QVERIFY(!w.isWindowModified());
        QTest::keyClick(v, Qt::Key_Y, Qt::ControlModifier);
        QCOMPARE(v->model().lines.size(), 16u);
        QTest::keyClick(v, Qt::Key_Z, Qt::ControlModifier);
        QVERIFY(!w.isWindowModified());
        QTest::keyClick(v, Qt::Key_N, Qt::ControlModifier);
        QCOMPARE(v->nodeCount(), 8);
        QVERIFY(w.openFile(file));
        QCOMPARE(v->nodeCount(), 10);
        QCOMPARE(v->model().lines.size(), 17u);
        QTest::keyClick(v, Qt::Key_Z, Qt::ControlModifier);
        QCOMPARE(v->model().lines.size(), 17u);
    }

    void midpointsAndExamples()
    {
        MainWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        auto *v = w.findChild<Viewport *>();
        QVERIFY(v && v->isValid());
        const Vec3 a{0,10,10}, b{10,0,10};
        auto *mid = w.findChild<QAbstractButton *>("midpoints");
        QVERIFY(mid);
        QTest::mouseClick(mid, Qt::LeftButton);
        click(v, a);
        click(v, b);
        QCOMPARE(v->model().lines.size(), 12u);
        QTest::mouseClick(mid, Qt::LeftButton);
        click(v, a);
        QTest::keyClick(v, Qt::Key_Escape);
        click(v, b);
        QCOMPARE(v->model().lines.size(), 12u);
        click(v, a);
        QCOMPARE(v->model().lines.size(), 13u);
        QCOMPARE(v->nodeCount(), 10);

        QTest::keyClick(v, Qt::Key_Z, Qt::ControlModifier);
        QVERIFY(!w.isWindowModified());
        QVERIFY(w.openFile(QFINDTESTDATA("../examples/centers.cube")));
        QCOMPARE(v->nodeCount(), 10);
        QVERIFY(w.openFile(QFINDTESTDATA("../examples/section.cube")));
        QCOMPARE(v->nodeCount(), 14);
        QCOMPARE(v->model().lines.size(), 18u);
        preview(w, "section");
        v->zoom(2);
        v->fit();
        auto *numbers = w.findChild<QAbstractButton *>("numbers");
        QVERIFY(numbers);
        QTest::mouseClick(numbers, Qt::LeftButton);
        w.resize(820, 580);
        preview(w, "compact");
    }
};

int main(int argc, char **argv)
{
    QSurfaceFormat format;
    format.setSamples(4);
    QSurfaceFormat::setDefaultFormat(format);
    QApplication app(argc, argv);
    EditorTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "editor_test.moc"
