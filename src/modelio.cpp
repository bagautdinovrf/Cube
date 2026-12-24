#include "modelio.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>

#include <cmath>
#include <utility>

using namespace Qt::Literals::StringLiterals;

namespace {
constexpr qint64 maxFileBytes = 1024 * 1024;
constexpr double maxCoordinate = 1'000'000.0;
const auto fileLimitError = u"Размер файла модели превышает 1 МиБ."_s;

QJsonArray writePoint(Vec3 p)
{
    return {p.x, p.y, p.z};
}

QJsonObject writeObject(Vec3 a, Vec3 b, Color color)
{
    QJsonObject object{{u"a"_s, writePoint(a)}, {u"b"_s, writePoint(b)}};
    if (color)
        object.insert(u"color"_s, u"#%1"_s.arg(*color, 6, 16, u'0'));
    return object;
}

bool readColor(const QJsonValue &value, int version, Color &color)
{
    if (value.isUndefined()) {
        color.reset();
        return true;
    }
    static const QRegularExpression rgb(u"\\A#[0-9a-fA-F]{6}\\z"_s);
    const auto text = value.toString();
    if (version != 2 || !rgb.match(text).hasMatch())
        return false;
    color = QStringView(text).sliced(1).toUInt(nullptr, 16);
    return true;
}

bool readPoint(const QJsonValue &value, Vec3 &point)
{
    const auto xyz = value.toArray();
    if (xyz.size() != 3 || !xyz.at(0).isDouble() || !xyz.at(1).isDouble() || !xyz.at(2).isDouble())
        return false;
    point = {xyz.at(0).toDouble(), xyz.at(1).toDouble(), xyz.at(2).toDouble()};
    return true;
}

bool validPoint(Vec3 p)
{
    return std::abs(p.x) <= maxCoordinate && std::abs(p.y) <= maxCoordinate
        && std::abs(p.z) <= maxCoordinate;
}

bool appendLine(Model &model, const Segment &line, QString &error)
{
    const auto number = model.lines.size() + 1;
    if (!validPoint(line.a) || !validPoint(line.b)) {
        error = u"Координаты отрезка №%1 выходят за пределы ±1 000 000 мм."_s.arg(number);
        return false;
    }
    if (line.color && *line.color > 0xffffff) {
        error = u"Некорректный цвет отрезка №%1."_s.arg(number);
        return false;
    }
    if (!model.add(line.a, line.b)) {
        error = u"Отрезок №%1 имеет нулевую длину или накладывается на другой отрезок."_s.arg(number);
        return false;
    }
    model.lines.back().frame = line.frame;
    model.lines.back().color = line.color;
    return true;
}

bool appendCircle(Model &model, const Circle &circle, QString &error)
{
    const auto number = model.circles.size() + 1;
    if (!validPoint(circle.a) || !validPoint(circle.b) || !validPoint(circle.c)) {
        error = u"Координаты точек окружности №%1 выходят за пределы ±1 000 000 мм."_s.arg(number);
        return false;
    }
    if (circle.color && *circle.color > 0xffffff) {
        error = u"Некорректный цвет окружности №%1."_s.arg(number);
        return false;
    }
    if (!model.addCircle(circle.a, circle.b, circle.c)) {
        error = u"Окружность №%1 задана некорректно или совпадает с другой окружностью."_s.arg(number);
        return false;
    }
    model.circles.back().color = circle.color;
    return true;
}

QString objectLimitError()
{
    return u"Модель может содержать не более %1 объектов."_s.arg(maxModelObjects);
}
} // namespace

bool saveModel(const QString &path, const Model &model, QString &error)
{
    error.clear();
    if (model.lines.size() + model.circles.size() > maxModelObjects) {
        error = objectLimitError();
        return false;
    }

    Model checked;
    QJsonArray lines;
    bool extended = !model.circles.empty();
    for (const auto &line : model.lines) {
        if (!appendLine(checked, line, error))
            return false;
        auto object = writeObject(line.a, line.b, line.color);
        object.insert(u"frame"_s, line.frame);
        lines.append(object);
        extended = extended || line.color.has_value();
    }
    QJsonArray circles;
    for (const auto &circle : model.circles) {
        if (!appendCircle(checked, circle, error))
            return false;
        auto object = writeObject(circle.a, circle.b, circle.color);
        object.insert(u"c"_s, writePoint(circle.c));
        circles.append(object);
    }

    QJsonObject root{{u"version"_s, extended ? 2 : 1}, {u"lines"_s, lines}};
    if (extended)
        root.insert(u"circles"_s, circles);
    const auto bytes = QJsonDocument(root).toJson();
    if (bytes.size() > maxFileBytes) {
        error = fileLimitError;
        return false;
    }
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit()) {
        error = u"Не удалось сохранить файл «%1». %2"_s.arg(path, file.errorString());
        return false;
    }
    return true;
}

bool loadModel(const QString &path, Model &model, QString &error)
{
    error.clear();
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        error = u"Не удалось открыть файл «%1». %2"_s.arg(path, file.errorString());
        return false;
    }
    const auto bytes = file.read(maxFileBytes + 1);
    if (file.error() != QFileDevice::NoError) {
        error = u"Не удалось прочитать файл «%1». %2"_s.arg(path, file.errorString());
        return false;
    }
    if (bytes.size() > maxFileBytes) {
        error = fileLimitError;
        return false;
    }

    QJsonParseError parseError;
    const auto document = QJsonDocument::fromJson(bytes, &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        error = u"Ошибка формата JSON в позиции %1."_s.arg(parseError.offset);
        return false;
    }
    const auto root = document.object();
    if (!root.value(u"version").isDouble() || !root.value(u"lines").isArray()) {
        error = u"В файле модели должны быть номер версии и список отрезков."_s;
        return false;
    }
    const int version = root.value(u"version").toInt();
    if (version != 1 && version != 2) {
        error = u"Версия файла модели не поддерживается."_s;
        return false;
    }
    if (version == 2 && !root.value(u"circles").isArray()) {
        error = u"В файле модели версии 2 должен быть список окружностей."_s;
        return false;
    }
    if (version == 1 && root.contains(u"circles")) {
        error = u"Формат версии 1 не поддерживает окружности."_s;
        return false;
    }

    const auto lines = root.value(u"lines").toArray();
    const auto circles = root.value(u"circles").toArray();
    if (lines.size() + circles.size() > maxModelObjects) {
        error = objectLimitError();
        return false;
    }
    Model result;
    for (const auto &value : lines) {
        const auto object = value.toObject();
        Segment line;
        if (!readPoint(object.value(u"a"), line.a) || !readPoint(object.value(u"b"), line.b)
            || !object.value(u"frame").isBool()
            || !readColor(object.value(u"color"), version, line.color)) {
            error = u"Некорректная запись отрезка №%1."_s.arg(result.lines.size() + 1);
            return false;
        }
        line.frame = object.value(u"frame").toBool();
        if (!appendLine(result, line, error))
            return false;
    }
    for (const auto &value : circles) {
        const auto object = value.toObject();
        Circle circle;
        if (!readPoint(object.value(u"a"), circle.a) || !readPoint(object.value(u"b"), circle.b)
            || !readPoint(object.value(u"c"), circle.c)
            || !readColor(object.value(u"color"), version, circle.color)) {
            error = u"Некорректная запись окружности №%1."_s.arg(result.circles.size() + 1);
            return false;
        }
        if (!appendCircle(result, circle, error))
            return false;
    }
    model = std::move(result);
    return true;
}
