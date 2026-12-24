#include "mainwindow.h"
#include "colorbar.h"
#include "icons.h"
#include "modelio.h"

#include <QAbstractButton>
#include <QButtonGroup>
#include <QCloseEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QScreen>
#include <QSettings>
#include <QShortcut>
#include <QVBoxLayout>
#include <algorithm>

namespace {
const QColor ink("#182b43");
const QColor blue("#2261e8");
const QColor secondary("#566b85");
const QColor border("#dce4ef");
const QString fileFilter = "Модели Cube (*.cube)";
constexpr auto geometryKey = "MainWindow/geometry";

QFont uiFont(int pixels, QFont::Weight weight = QFont::Normal)
{
    QFont f("Segoe UI");
    f.setPixelSize(pixels);
    f.setWeight(weight);
    return f;
}

QLabel *label(const QString &text, int pixels = 14, QFont::Weight weight = QFont::Normal,
              QColor color = ink)
{
    auto *w = new QLabel(text);
    w->setFont(uiFont(pixels, weight));
    auto pal = w->palette();
    pal.setColor(QPalette::WindowText, color);
    w->setPalette(pal);
    return w;
}

QWidget *surface(QColor color = Qt::white)
{
    auto *w = new QWidget;
    w->setAutoFillBackground(true);
    auto pal = w->palette();
    pal.setColor(QPalette::Window, color);
    w->setPalette(pal);
    return w;
}

QWidget *rule(Qt::Orientation orientation = Qt::Horizontal)
{
    auto *w = surface(border);
    if (orientation == Qt::Vertical)
        w->setFixedWidth(1);
    else
        w->setFixedHeight(1);
    return w;
}

class Button : public QAbstractButton
{
public:
    enum Kind { Flat, Primary, Outline, Menu, ViewMenu, Switch, Danger };
    Button(Glyph symbol, const QString &caption = {}, Kind kind = Flat)
        : m_symbol(symbol), m_kind(kind)
    {
        setText(caption);
        setFont(uiFont(14, kind == Switch ? QFont::Normal : QFont::DemiBold));
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::TabFocus);
        setSizePolicy(kind == Switch ? QSizePolicy::Expanding : QSizePolicy::Fixed, QSizePolicy::Fixed);
        setCheckable(kind == Switch);
        setAttribute(Qt::WA_Hover);
    }

    QSize sizeHint() const override
    {
        if (m_kind == Switch)
            return {fontMetrics().horizontalAdvance(text()) + 58, 34};
        const int iconSpace = m_kind == Menu ? 0 : 26;
        const int arrow = m_kind == Menu || m_kind == ViewMenu ? 23 : 0;
        return {text().isEmpty() ? 36 : 24 + iconSpace + fontMetrics().horizontalAdvance(text()) + arrow, 36};
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const bool hover = underMouse() && isEnabled();
        const bool on = m_kind == Primary;
        const bool toggle = m_kind == Switch;
        const bool active = isChecked() && !toggle;
        const QColor fg = !isEnabled() ? QColor("#aebacd") : on ? QColor(Qt::white)
                          : active ? blue : m_kind == Danger ? QColor("#b9353d") : ink;
        QColor fill = Qt::transparent;
        if (on)
            fill = hover ? QColor("#184ecd") : blue;
        else if (active)
            fill = QColor("#e6efff");
        else if (m_kind == Outline || m_kind == ViewMenu)
            fill = Qt::white;
        if (!on && !toggle && (isDown() || (hover && !active)))
            fill = isDown() ? QColor("#dce7fa") : QColor("#eef3fa");

        p.setBrush(fill);
        p.setPen(hasFocus() ? QPen(blue, 1.5)
            : m_kind == Outline || m_kind == ViewMenu ? QPen(border) : QPen(Qt::NoPen));
        p.drawRoundedRect(QRectF(rect()).adjusted(1, 1, -1, -1), 8, 8);

        int x = 12;
        if (toggle) {
            x = 1;
            p.setPen(Qt::NoPen);
            p.setBrush(isChecked() ? (hover ? blue.darker(110) : blue) : QColor("#bdcbdc"));
            const int right = width() - 3;
            p.drawRoundedRect(QRectF(right - 34, 8, 34, 18), 9, 9);
            p.setBrush(Qt::white);
            p.drawEllipse(QPoint(right - (isChecked() ? 9 : 25), 17), 7, 7);
        } else if (m_kind != Menu) {
            glyph(m_symbol, fg).paint(&p, text().isEmpty() ? (width()-18)/2 : x, 9, 18, 18);
            x += 26;
        }
        if (m_kind == Menu || m_kind == ViewMenu)
            glyph(Glyph::Chevron, secondary).paint(&p, width()-27, 10, 16, 16);
        p.setPen(fg);
        p.drawText(rect().adjusted(x, 0, 0, 0), Qt::AlignVCenter | Qt::AlignLeft, text());
    }

private:
    Glyph m_symbol;
    Kind m_kind;
};

void attachMenu(Button *button, QMenu *menu)
{
    QObject::connect(button, &Button::clicked, menu, [button, menu] {
        menu->popup(button->mapToGlobal(QPoint(0, button->height() + 4)));
    });
}

class Edit : public QUndoCommand
{
public:
    Edit(Viewport *scene, Model next, Viewport::Change change = Viewport::Change::Geometry)
        : m_scene(scene), m_previous(scene->model()), m_next(std::move(next)), m_change(change) {}
    void undo() override { m_scene->setModel(m_previous, m_change); }
    void redo() override { m_scene->setModel(m_next, m_change); }

private:
    Viewport *m_scene;
    Model m_previous, m_next;
    Viewport::Change m_change;
};
} // namespace

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent), m_scene(new Viewport)
{
    setWindowIcon(glyph(Glyph::Logo));
    setFont(uiFont(14));
    setMinimumSize(820, 580);
    if (!restoreGeometry(QSettings().value(geometryKey).toByteArray()))
        resize(QSize(1160, 780).boundedTo(screen()->availableSize() - QSize(30, 52)));
    m_undo.setUndoLimit(200);

    auto *central = surface();
    setCentralWidget(central);
    auto *layout = new QVBoxLayout(central);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(createHeader());
    layout->addWidget(rule());
    auto *body = new QHBoxLayout;
    body->setSpacing(0);
    body->addWidget(m_scene, 1);
    createViewControls();
    body->addWidget(rule(Qt::Vertical));
    body->addWidget(createPanel());
    layout->addLayout(body, 1);

    connect(m_scene, &Viewport::drawLine, this, &MainWindow::addLine);
    connect(m_scene, &Viewport::drawCircle, this, &MainWindow::addCircle);
    connect(&m_undo, &QUndoStack::cleanChanged, this, &MainWindow::updateTitle);
    connect(&m_undo, &QUndoStack::indexChanged, this, &MainWindow::updateCounts);
    new QShortcut(Qt::Key_Escape, this, [this] { m_scene->cancel(); });
    new QShortcut(Qt::Key_Delete, this, [this] { deleteSelected(); });
    new QShortcut(Qt::Key_F, this, [this] { m_scene->fit(); });
    replaceModel(Model::cube(), {});
    m_scene->setFocus();
}

QWidget *MainWindow::createHeader()
{
    auto *bar = surface();
    auto *row = new QHBoxLayout(bar);
    row->setContentsMargins(20, 12, 20, 12);
    row->setSpacing(4);
    auto divider = [&] {
        row->addSpacing(9);
        auto *d = rule(Qt::Vertical);
        d->setFixedHeight(24);
        row->addWidget(d);
        row->addSpacing(9);
    };

    auto *logo = new QLabel;
    logo->setPixmap(glyph(Glyph::Logo).pixmap({32, 32}, devicePixelRatioF()));
    row->addWidget(logo);
    row->addSpacing(2);
    row->addWidget(label("Cube", 21, QFont::Bold));
    divider();
    auto *file = new Button(Glyph::Chevron, "Файл", Button::Menu);
    auto *menu = new QMenu(file);
    attachMenu(file, menu);
    row->addWidget(file);

    auto fileAction = [&](Glyph symbol, const QString &caption, QKeySequence keys, auto callback) {
        auto *action = menu->addAction(glyph(symbol), caption);
        action->setShortcut(keys);
        addAction(action);
        connect(action, &QAction::triggered, this, callback);
    };
    fileAction(Glyph::NewFile, "Новая модель", QKeySequence::New, [this] {
        if (canDiscard())
            replaceModel(Model::cube(), {});
    });
    fileAction(Glyph::Open, "Открыть…", QKeySequence::Open, [this] {
        QString path = QFileDialog::getOpenFileName(this, "Открыть модель", m_path, fileFilter);
        if (!path.isEmpty())
            openFile(path);
    });
    menu->addSeparator();
    fileAction(Glyph::Save, "Сохранить", QKeySequence::Save, [this] { save(); });
    fileAction(Glyph::SaveAs, "Сохранить как…", QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_S),
               [this] { save(true); });
    divider();

    auto history = [&](Glyph symbol, QAction *action, QKeySequence::StandardKey key, const QString &hint) {
        action->setShortcuts(key);
        addAction(action);
        auto *b = new Button(symbol);
        b->setEnabled(action->isEnabled());
        b->setToolTip(hint);
        connect(b, &Button::clicked, action, &QAction::trigger);
        connect(action, &QAction::enabledChanged, b, &QWidget::setEnabled);
        row->addWidget(b);
    };
    history(Glyph::Undo, m_undo.createUndoAction(this), QKeySequence::Undo, "Отменить (Ctrl+Z)");
    history(Glyph::Redo, m_undo.createRedoAction(this), QKeySequence::Redo, "Повторить (Ctrl+Y)");
    divider();

    auto *group = new QButtonGroup(this);
    auto tool = [&](Glyph icon, const QString &text, Viewport::Tool type, Qt::Key key) {
        auto *button = new Button(icon, text);
        button->setObjectName(type == Viewport::Tool::Draw ? "draw" :
                              type == Viewport::Tool::Circle ? "circle" : "select");
        button->setCheckable(true);
        group->addButton(button);
        button->setChecked(type == m_scene->tool());
        row->addWidget(button);
        button->setShortcut(key);
        button->setToolTip(text + " (" + QKeySequence(key).toString() + ")");
        connect(button, &Button::clicked, this, [this, type] { m_scene->setTool(type); });
    };
    tool(Glyph::Pointer, "Выбор", Viewport::Tool::Select, Qt::Key_V);
    tool(Glyph::Line, "Отрезок", Viewport::Tool::Draw, Qt::Key_L);
    tool(Glyph::Circle, "Окружность", Viewport::Tool::Circle, Qt::Key_C);
    row->addStretch();
    auto *saveButton = new Button(Glyph::Save, "Сохранить", Button::Primary);
    saveButton->setToolTip("Сохранить (Ctrl+S)");
    row->addWidget(saveButton);
    connect(saveButton, &Button::clicked, this, [this] { save(); });
    return bar;
}

QWidget *MainWindow::createPanel()
{
    auto *panel = surface();
    panel->setFixedWidth(274);
    auto *column = new QVBoxLayout(panel);
    column->setContentsMargins(22, 16, 22, 16);
    column->setSpacing(0);
    auto divide = [&] {
        column->addSpacing(10);
        column->addWidget(rule());
        column->addSpacing(10);
    };
    auto item = [&](Glyph icon, const QString &name, QLabel *value) {
        auto *row = new QHBoxLayout;
        row->setSpacing(9);
        auto *image = new QLabel;
        image->setPixmap(glyph(icon, secondary).pixmap({18, 18}, devicePixelRatioF()));
        row->addWidget(image);
        row->addWidget(label(name, 14));
        row->addStretch();
        row->addWidget(value);
        column->addSpacing(6);
        column->addLayout(row);
    };

    auto *heading = new QHBoxLayout;
    heading->addWidget(label("Модель", 18, QFont::DemiBold));
    heading->addStretch();
    heading->addWidget(label("мм", 14, QFont::Normal, secondary));
    column->addLayout(heading);
    column->addSpacing(3);
    m_nodeCount = label("", 16, QFont::DemiBold);
    m_lineCount = label("", 16, QFont::DemiBold);
    m_circleCount = label("", 16, QFont::DemiBold);
    item(Glyph::Node, "Узлы", m_nodeCount);
    item(Glyph::Line, "Отрезки", m_lineCount);
    item(Glyph::Circle, "Окружности", m_circleCount);
    divide();

    column->addWidget(label("Построение", 16, QFont::DemiBold));
    column->addSpacing(7);
    auto *mid = new Button(Glyph::Midpoint, "Середины отрезков", Button::Switch);
    mid->setObjectName("midpoints");
    mid->setToolTip("Использовать середины отрезков для построений");
    mid->setChecked(true);
    auto *numbers = new Button(Glyph::Node, "Номера узлов", Button::Switch);
    numbers->setObjectName("numbers");
    column->addWidget(mid);
    column->addWidget(numbers);
    connect(mid, &Button::toggled, m_scene, &Viewport::enableMidpoints);
    connect(numbers, &Button::toggled, m_scene, &Viewport::showLabels);
    divide();

    auto *title = label("Свойства", 16, QFont::DemiBold);
    auto *fields = label("", 14, QFont::Normal, secondary);
    fields->setWordWrap(true);
    fields->setMinimumHeight(22);
    fields->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    column->addWidget(title);
    column->addSpacing(5);
    column->addWidget(fields);
    auto *colors = new ColorBar;
    column->addWidget(colors);
    colors->hide();
    connect(colors, &ColorBar::colorChosen, this, &MainWindow::colorSelection);
    auto *remove = new Button(Glyph::Trash, "Удалить выделение", Button::Danger);
    column->addWidget(remove);
    remove->hide();
    connect(remove, &Button::clicked, this, &MainWindow::deleteSelected);
    connect(m_scene, &Viewport::selectionChanged, this, [this, colors, remove] {
        const auto &objects = m_scene->selection();
        remove->setVisible(!objects.empty());
        colors->setVisible(!objects.empty());
        if (objects.empty())
            return;
        const Model &model = m_scene->model();
        const Color color = objects.begin()->color(model);
        const bool mixed = std::ranges::any_of(objects, [&](auto obj) { return obj.color(model) != color; });
        colors->setColor(color ? QColor::fromRgb(*color) : QColor(), mixed);
    });
    connect(m_scene, &Viewport::inspectionChanged, this, [title, fields](QString name, QString text) {
        title->setText(name);
        fields->setText(text);
    });

    column->addStretch();
    divide();
    column->addWidget(label("Управление", 16, QFont::DemiBold));
    auto key = [](const QString &text) { return label(text, 13, QFont::Normal, secondary); };
    item(Glyph::Rotate, "Вращение", key("Зажать ПКМ"));
    item(Glyph::Pan, "Сдвиг", key("Зажать колесо"));
    item(Glyph::Zoom, "Масштаб", key("Колесо"));
    return panel;
}

void MainWindow::createViewControls()
{
    using View = Viewport::View;
    auto *outer = new QVBoxLayout(m_scene);
    outer->setContentsMargins(18, 18, 18, 18);
    auto *row = new QHBoxLayout;
    row->setSpacing(4);
    outer->addLayout(row);
    outer->addStretch();
    const QStringList views = {"Свободный вид", "Изометрия", "Спереди", "Сверху", "Справа"};
    auto *button = new Button(Glyph::View, views.first(), Button::ViewMenu);
    auto *menu = new QMenu(button);
    for (int i = 0; i < views.size(); ++i)
        menu->addAction(views[i], this, [this, i] { m_scene->setView(View(i)); });
    attachMenu(button, menu);
    connect(m_scene, &Viewport::viewChanged, button, [button, views](View v) {
        button->setText(views[int(v)]);
    });
    row->addWidget(button);
    row->addStretch();

    auto icon = [&](Glyph symbol, const QString &hint, auto callback) {
        auto *b = new Button(symbol, {}, Button::Outline);
        b->setToolTip(hint);
        connect(b, &Button::clicked, this, callback);
        row->addWidget(b);
    };
    icon(Glyph::Minus, "Отдалить", [this] { m_scene->zoom(.8); });
    auto *percent = label("100%", 13, QFont::DemiBold, secondary);
    percent->setAlignment(Qt::AlignCenter);
    percent->setFixedWidth(51);
    connect(m_scene, &Viewport::zoomChanged, percent, [percent](int n) {
        percent->setText(QString::number(n) + "%");
    });
    row->addWidget(percent);
    icon(Glyph::Plus, "Приблизить", [this] { m_scene->zoom(1.25); });
    row->addSpacing(6);
    icon(Glyph::Fit, "Вписать модель (F)", [this] { m_scene->fit(); });
    icon(Glyph::Reset, "Вернуть исходный вид", [this] { m_scene->setView(View::Free); });
}

void MainWindow::updateTitle()
{
    const QString name = m_path.isEmpty() ? "Новая модель" : QFileInfo(m_path).fileName();
    setWindowTitle(name + "[*] — Cube");
    setWindowModified(!m_undo.isClean());
}

void MainWindow::updateCounts()
{
    m_nodeCount->setNum(int(m_scene->nodeCount()));
    m_lineCount->setNum(int(m_scene->model().lines.size()));
    m_circleCount->setNum(int(m_scene->model().circles.size()));
}

void MainWindow::replaceModel(const Model &model, const QString &path)
{
    m_path = path;
    m_undo.clear();
    m_scene->setModel(model);
    m_scene->setView(Viewport::View::Free);
    updateTitle();
    updateCounts();
}

bool MainWindow::canAddObject()
{
    const Model &model = m_scene->model();
    if (model.lines.size() + model.circles.size() < maxModelObjects)
        return true;
    m_scene->warn(QString("Достигнут предел в %1 объектов").arg(maxModelObjects));
    return false;
}

void MainWindow::addLine(Vec3 a, Vec3 b)
{
    if (!canAddObject())
        return;
    Model next = m_scene->model();
    if (!next.add(a, b)) {
        m_scene->warn("Отрезок совпадает с существующим или его частью");
    } else {
        m_undo.push(new Edit(m_scene, std::move(next)));
    }
}

void MainWindow::addCircle(Vec3 a, Vec3 b, Vec3 c)
{
    if (!canAddObject())
        return;
    Model next = m_scene->model();
    if (!circumcircle({a,b,c})) {
        m_scene->warn("Выберите третью точку вне прямой");
    } else if (!next.addCircle(a, b, c)) {
        m_scene->warn("Такая окружность уже есть");
    } else {
        m_undo.push(new Edit(m_scene, std::move(next)));
    }
}

void MainWindow::colorSelection(const QColor &color)
{
    const Color rgb = color.isValid() ? Color(color.rgb() & 0x00ffffff) : std::nullopt;
    Model next = m_scene->model();
    bool changed = false;
    for (auto object : m_scene->selection()) {
        Color &current = object.color(next);
        if (current != rgb) {
            current = rgb;
            changed = true;
        }
    }
    if (changed)
        m_undo.push(new Edit(m_scene, std::move(next), Viewport::Change::Colors));
}

void MainWindow::deleteSelected()
{
    const auto &objects = m_scene->selection();
    if (objects.empty())
        return;
    Model next = m_scene->model();
    for (auto it = objects.rbegin(); it != objects.rend(); ++it) {
        if (it->kind == Viewport::Object::Line)
            next.remove(it->index);
        else
            next.circles.erase(next.circles.begin() + it->index);
    }
    m_undo.push(new Edit(m_scene, std::move(next)));
}

bool MainWindow::canDiscard()
{
    if (m_undo.isClean())
        return true;
    QMessageBox dialog(QMessageBox::Question, "Cube", "Сохранить изменения модели?",
                       QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, this);
    dialog.button(QMessageBox::Save)->setText("Сохранить");
    dialog.button(QMessageBox::Discard)->setText("Не сохранять");
    dialog.button(QMessageBox::Cancel)->setText("Отмена");
    dialog.setDefaultButton(QMessageBox::Save);
    const auto answer = dialog.exec();
    return answer == QMessageBox::Discard || (answer == QMessageBox::Save && save());
}

bool MainWindow::saveFile(const QString &path)
{
    QString error;
    if (!saveModel(path, m_scene->model(), error)) {
        QMessageBox::warning(this, "Сохранение модели", error);
        return false;
    }
    m_path = path;
    m_undo.setClean();
    updateTitle();
    return true;
}

bool MainWindow::save(bool saveAs)
{
    if (!saveAs && !m_path.isEmpty())
        return saveFile(m_path);

    QFileDialog dialog(this, "Сохранить модель", {}, fileFilter);
    dialog.setAcceptMode(QFileDialog::AcceptSave);
    dialog.setDefaultSuffix("cube");
    dialog.selectFile(m_path.isEmpty() ? "Модель.cube" : m_path);
    return dialog.exec() == QDialog::Accepted && saveFile(dialog.selectedFiles().first());
}

bool MainWindow::openFile(const QString &path)
{
    if (!canDiscard())
        return false;
    QString error;
    Model model;
    if (!loadModel(path, model, error)) {
        QMessageBox::warning(this, "Открытие модели", error);
        return false;
    }
    replaceModel(model, path);
    return true;
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (!canDiscard()) {
        event->ignore();
        return;
    }
    QSettings().setValue(geometryKey, saveGeometry());
    event->accept();
}
