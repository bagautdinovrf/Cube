#pragma once

#include <QColor>
#include <QList>
#include <QWidget>

class ColorBar : public QWidget
{
    Q_OBJECT

public:
    explicit ColorBar(QWidget *parent = nullptr);
    void setColor(const QColor &color, bool mixed = false);

signals:
    void colorChosen(const QColor &color);

private:
    class Swatch;
    QList<Swatch *> m_presets;
    Swatch *m_custom;
    Swatch *m_reset;
    QColor m_current;
};
