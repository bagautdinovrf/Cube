#include "colorbar.h"
#include "icons.h"

#include <QAbstractButton>
#include <QColorDialog>
#include <QHBoxLayout>
#include <QPainter>

class ColorBar::Swatch : public QAbstractButton
{
public:
    enum Kind { Preset, Custom, Reset };

    Swatch(Kind kind, const QString &name, const QString &hint, QColor value = {})
        : color(value), m_kind(kind)
    {
        setObjectName("color_" + name);
        setToolTip(hint);
        setAccessibleName(hint);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::TabFocus);
        setAttribute(Qt::WA_Hover);
        setCheckable(true);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    }

    QSize sizeHint() const override { return {28, 34}; }
    QColor color;

protected:
    // Состоянием всех кнопок управляет setColor после подтверждения выбора.
    void nextCheckState() override {}

    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        if (!isEnabled())
            p.setOpacity(.4);
        const QPointF center(width() / 2., height() / 2.);
        const QColor accent("#2261e8");
        const QColor ink("#334155");
        if (hasFocus() || isChecked() || (isEnabled() && underMouse())) {
            p.setPen(QPen(hasFocus() || isChecked() ? accent : QColor("#bdcbdc"), 1.5));
            p.drawEllipse(center, 12.5, 12.5);
        }
        const QRect mark((width() - 16) / 2, (height() - 16) / 2, 16, 16);
        if (m_kind == Reset) {
            glyph(Glyph::Reset, isChecked() ? accent : ink).paint(&p, mark);
        } else if (m_kind == Custom && !isChecked()) {
            QConicalGradient rainbow(center, 0);
            for (int i = 0; i <= 6; ++i)
                rainbow.setColorAt(i / 6., QColor::fromHsv(i * 60 % 360, 190, 225));
            p.setPen(QPen(QBrush(rainbow), 3));
            p.drawEllipse(center, 8.5, 8.5);
            glyph(Glyph::Plus, ink).paint(&p, mark.adjusted(2, 2, -2, -2));
        } else {
            p.setPen(QPen(QColor(0, 0, 0, 30), 1));
            p.setBrush(color);
            const qreal radius = isDown() ? 9 : 10;
            p.drawEllipse(center, radius, radius);
            if (isChecked())
                glyph(Glyph::Check, qGray(color.rgb()) > 150 ? Qt::black : Qt::white).paint(&p, mark);
        }
    }

private:
    Kind m_kind;
};

ColorBar::ColorBar(QWidget *parent) : QWidget(parent)
{
    setFixedHeight(34);
    auto pal = palette();
    pal.setColor(QPalette::Window, Qt::white);
    setPalette(pal);
    setAutoFillBackground(true);
    auto *row = new QHBoxLayout(this);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(0);

    const auto choose = [this](QColor color) {
        setColor(color);
        emit colorChosen(color);
    };
    const auto preset = [&](const QColor &color, const QString &name) {
        auto *button = new Swatch(Swatch::Preset, color.name().mid(1),
                                  name + " (" + color.name().toUpper() + ")", color);
        m_presets.append(button);
        row->addWidget(button);
        connect(button, &Swatch::clicked, this, [choose, color] { choose(color); });
    };
    preset(QColor("#2261e8"), "Синий");
    preset(QColor("#dc3545"), "Красный");
    preset(QColor("#079982"), "Бирюзовый");
    preset(QColor("#ed781e"), "Оранжевый");
    preset(QColor("#8253ce"), "Фиолетовый");
    preset(QColor("#182b43"), "Тёмный");

    m_custom = new Swatch(Swatch::Custom, "custom", "Выбрать другой цвет…");
    m_reset = new Swatch(Swatch::Reset, "reset", "Вернуть исходный цвет");
    row->addWidget(m_custom);
    row->addWidget(m_reset);
    connect(m_custom, &Swatch::clicked, this, [this, choose] {
        const QColor initial = m_current.isValid() ? m_current : m_presets.first()->color;
        const auto color = QColorDialog::getColor(initial, this, "Цвет выделения",
                                                  QColorDialog::DontUseNativeDialog);
        if (color.isValid())
            choose(color.toRgb());
    });
    connect(m_reset, &Swatch::clicked, this, [choose] { choose({}); });
    setColor({});
}

void ColorBar::setColor(const QColor &color, bool mixed)
{
    m_current = !mixed && color.isValid() ? color.toRgb() : QColor();
    bool preset = false;
    for (auto *button : m_presets) {
        button->setChecked(button->color == m_current);
        preset |= button->isChecked();
    }
    m_reset->setChecked(!mixed && !color.isValid());
    const bool custom = m_current.isValid() && !preset;
    if (custom && m_custom->color != m_current) {
        m_custom->color = m_current;
        m_custom->update();
    }
    m_custom->setChecked(custom);
    m_custom->setToolTip(custom ? "Изменить цвет " + color.name().toUpper() + "…"
                                : QString("Выбрать другой цвет…"));
}
