#include "modelio.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTest>

namespace {
QJsonObject readJson(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QJsonDocument::fromJson(file.readAll()).object();
}

void compareModels(const Model &actual, const Model &expected)
{
    QCOMPARE(actual.lines.size(), expected.lines.size());
    for (size_t i = 0; i < actual.lines.size(); ++i) {
        const auto &a = actual.lines[i];
        const auto &b = expected.lines[i];
        QCOMPARE(a.frame, b.frame);
        QVERIFY(a.color == b.color);
        QCOMPARE(length(a.a - b.a), 0.);
        QCOMPARE(length(a.b - b.b), 0.);
    }
    QCOMPARE(actual.circles.size(), expected.circles.size());
    for (size_t i = 0; i < actual.circles.size(); ++i) {
        const auto &a = actual.circles[i];
        const auto &b = expected.circles[i];
        QVERIFY(a.color == b.color);
        QCOMPARE(length(a.a - b.a), 0.);
        QCOMPARE(length(a.b - b.b), 0.);
        QCOMPARE(length(a.c - b.c), 0.);
    }
}
} // namespace

class ModelIoTest : public QObject {
    Q_OBJECT

private slots:
    void roundTrip()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto path = directory.filePath(QStringLiteral("Мой куб.cube"));
        Model source = Model::cube();
        QVERIFY(source.add({-10, 10, 10}, {10, -10, -10}));
        QVERIFY(source.add({-10, -10, -10}, {10, 10, 10}));
        QString error;
        QVERIFY2(saveModel(path, source, error), qPrintable(error));
        const auto json = readJson(path);
        QCOMPARE(json.value(u"version").toInt(), 1);
        QVERIFY(!json.contains(u"circles"));
        QVERIFY(!json.value(u"lines").toArray().at(0).toObject().contains(u"color"));
        Model loaded;
        QVERIFY2(loadModel(path, loaded, error), qPrintable(error));
        compareModels(loaded, source);
        QCOMPARE(loaded.nodes().size(), 9u);

        QVERIFY2(saveModel(path, Model{}, error), qPrintable(error));
        QVERIFY2(loadModel(path, loaded, error), qPrintable(error));
        QVERIFY(loaded.lines.empty());
    }

    void coloredLines()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto path = directory.filePath(QStringLiteral("colors.cube"));
        Model source = Model::cube();
        source.lines.front().color = 0;
        QVERIFY(source.add({10, 10, 10}, {-10, -10, -10}));
        source.lines.back().color = 0x00a3ff;
        QString error;
        QVERIFY2(saveModel(path, source, error), qPrintable(error));
        const auto json = readJson(path);
        QCOMPARE(json.value(u"version").toInt(), 2);
        QVERIFY(json.value(u"circles").isArray());
        QVERIFY(json.value(u"circles").toArray().isEmpty());
        const auto lines = json.value(u"lines").toArray();
        QCOMPARE(lines.at(0).toObject().value(u"color").toString(), QStringLiteral("#000000"));
        QCOMPARE(lines.last().toObject().value(u"color").toString(), QStringLiteral("#00a3ff"));
        QVERIFY(!lines.at(1).toObject().contains(u"color"));
        Model loaded;
        QVERIFY2(loadModel(path, loaded, error), qPrintable(error));
        compareModels(loaded, source);
    }

    void circles()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto path = directory.filePath(QStringLiteral("circles.cube"));
        Model source;
        QVERIFY(source.addCircle({1, 0, 0}, {0, 1, 0}, {-1, 0, 0}));
        QString error;
        QVERIFY2(saveModel(path, source, error), qPrintable(error));
        const auto json = readJson(path);
        QCOMPARE(json.value(u"version").toInt(), 2);
        QVERIFY(!json.value(u"circles").toArray().at(0).toObject().contains(u"color"));
        Model loaded = Model::cube();
        QVERIFY2(loadModel(path, loaded, error), qPrintable(error));
        compareModels(loaded, source);

        QVERIFY(source.add({1, 0, 0}, {0, 1, 0}));
        source.lines.back().color = 0x0161ff;
        QVERIFY(source.addCircle({1, 0, 0}, {0, 0, 1}, {-1, 0, 0}));
        source.circles.back().color = 0xf0a103;
        QVERIFY2(saveModel(path, source, error), qPrintable(error));
        const auto circles = readJson(path).value(u"circles").toArray();
        QCOMPARE(circles.last().toObject().value(u"color").toString(), QStringLiteral("#f0a103"));
        QVERIFY2(loadModel(path, loaded, error), qPrintable(error));
        compareModels(loaded, source);
    }

    void invalidFile_data()
    {
        QTest::addColumn<QByteArray>("bytes");
        QTest::newRow("broken JSON") << QByteArray("{");
        QTest::newRow("unsupported version") << QByteArray(R"({"version":3,"lines":[],"circles":[]})");
        QTest::newRow("missing circles") << QByteArray(R"({"version":2,"lines":[]})");
        QTest::newRow("wrong circles type") << QByteArray(R"({"version":2,"lines":[],"circles":{}})");
        QTest::newRow("v1 circles") << QByteArray(R"({"version":1,"lines":[],"circles":[]})");
        QTest::newRow("v1 color") << QByteArray("{\"version\":1,\"lines\":["
            "{\"a\":[0,0,0],\"b\":[0,0,1],\"frame\":true,\"color\":\"#000000\"}]}");
        QTest::newRow("bad line color") << QByteArray("{\"version\":2,\"circles\":[],\"lines\":["
            "{\"a\":[0,0,0],\"b\":[0,0,1],\"frame\":true,\"color\":\"#ff0\"}]}");
        QTest::newRow("circle color null") << QByteArray(R"({"version":2,"lines":[],"circles":[
            {"a":[1,0,0],"b":[0,1,0],"c":[-1,0,0],"color":null}]})");
        QTest::newRow("circle color invalid hex") << QByteArray("{\"version\":2,\"lines\":[],\"circles\":["
            "{\"a\":[1,0,0],\"b\":[0,1,0],\"c\":[-1,0,0],\"color\":\"#12345g\"}]}");
        QTest::newRow("circle missing point") << QByteArray(R"({"version":2,"lines":[],"circles":[
            {"a":[1,0,0],"b":[0,1,0]}]})");
        QTest::newRow("collinear points") << QByteArray(R"({"version":2,"lines":[],"circles":[
            {"a":[1,0,0],"b":[0,0,0],"c":[-1,0,0]}]})");
        QTest::newRow("circle out of range") << QByteArray(R"({"version":2,"lines":[],"circles":[
            {"a":[1,0,0],"b":[0,0,0],"c":[0,1000001,0]}]})");
        QTest::newRow("duplicate circle") << QByteArray(R"({"version":2,"lines":[],"circles":[
            {"a":[1,0,0],"b":[0,1,0],"c":[-1,0,0]},
            {"a":[0,1,0],"b":[1,0,0],"c":[-1,0,0]}]})");
        QTest::newRow("wrong type") << QByteArray(R"({"version":1,"lines":true})");
        QTest::newRow("bad point") << QByteArray(R"({"version":1,"lines":[
            {"a":[0,0,"0"],"b":[0,0,1],"frame":true}]})");
        QTest::newRow("missing flag") << QByteArray(R"({"version":1,"lines":[
            {"a":[0,0,0],"b":[0,0,1]}]})");
        QTest::newRow("out of range") << QByteArray(R"({"version":1,"lines":[
            {"a":[0,0,0],"b":[0,0,1e100],"frame":false}]})");
        QTest::newRow("duplicate") << QByteArray(R"({"version":1,"lines":[
            {"a":[0,0,0],"b":[0,0,1],"frame":true},
            {"a":[0,0,1],"b":[0,0,0],"frame":false}]})");
        QTest::newRow("oversized file")
            << (QByteArray(R"({"version":1,"lines":[]})") + QByteArray(1024 * 1024, ' '));
    }

    void invalidFile()
    {
        QFETCH(QByteArray, bytes);
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        QFile file(directory.filePath(QStringLiteral("invalid.cube")));
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write(bytes), bytes.size());
        file.close();
        Model model = Model::cube();
        model.lines.front().color = 0x003456;
        QVERIFY(model.addCircle({1, 0, 0}, {0, 1, 0}, {-1, 0, 0}));
        const auto before = model;
        QString error;
        QVERIFY(!loadModel(file.fileName(), model, error));
        QVERIFY(!error.isEmpty());
        compareModels(model, before);
    }

    void combinedObjectLimit()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto path = directory.filePath(QStringLiteral("limit.cube"));
        Model model;
        for (int i = 1; i < maxModelObjects; ++i) {
            const auto y = double(i);
            model.lines.push_back({{0, y, 0}, {1, y, 0}});
        }
        QVERIFY(model.addCircle({1, 0, 0}, {0, 1, 0}, {-1, 0, 0}));
        QString error;
        QVERIFY2(saveModel(path, model, error), qPrintable(error));
        Model loaded;
        QVERIFY2(loadModel(path, loaded, error), qPrintable(error));
        compareModels(loaded, model);

        model.lines.push_back({{0, 0, 0}, {1, 0, 0}});
        QVERIFY(!saveModel(path, model, error));
        auto json = readJson(path);
        auto lines = json.value(u"lines").toArray();
        lines.append(QJsonObject{{QStringLiteral("a"), QJsonArray{0, 0, 0}},
                                 {QStringLiteral("b"), QJsonArray{1, 0, 0}},
                                 {QStringLiteral("frame"), false}});
        json.insert(QStringLiteral("lines"), lines);
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        const auto bytes = QJsonDocument(json).toJson();
        QCOMPARE(file.write(bytes), bytes.size());
        file.close();
        QVERIFY(!loadModel(path, loaded, error));
        QCOMPARE(loaded.lines.size() + loaded.circles.size(), size_t(maxModelObjects));
    }

    void failedSavePreservesFile()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto path = directory.filePath(QStringLiteral("saved.cube"));
        QString error;
        QVERIFY2(saveModel(path, Model::cube(), error), qPrintable(error));
        Model badColor = Model::cube();
        badColor.lines.front().color = 0x1000000;
        QVERIFY(!saveModel(path, badColor, error));
        QVERIFY(!error.isEmpty());
        Model loaded;
        QVERIFY2(loadModel(path, loaded, error), qPrintable(error));
        QVERIFY(error.isEmpty());
        compareModels(loaded, Model::cube());
    }
};

QTEST_APPLESS_MAIN(ModelIoTest)
#include "modelio_test.moc"
