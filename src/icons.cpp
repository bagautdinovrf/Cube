#include "icons.h"

#include <QApplicationStatic>
#include <QHash>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>

namespace {

using IconCache = QHash<quint64, QIcon>;
Q_APPLICATION_STATIC(IconCache, icons)

void drawLogo(QPainter &p)
{
    const QPointF top(12, 0.6), left(1.7, 6.2), right(22.3, 6.2);
    const QPointF mid(12, 11.8), base(12, 23.4);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0x508fff));
    p.drawPolygon(QPolygonF{left, top, right, mid});
    p.setBrush(QColor(0x2563eb));
    p.drawPolygon(QPolygonF{left, mid, base, {1.7, 17.8}});
    p.setBrush(QColor(0x1645bd));
    p.drawPolygon(QPolygonF{right, mid, base, {22.3, 17.8}});
    p.setPen(QPen(Qt::white, 1.15, Qt::SolidLine, Qt::FlatCap));
    p.drawPolyline(QPolygonF{left, mid, right});
    p.drawLine(mid, base);
    p.setBrush(Qt::white);
    p.setPen(Qt::NoPen);
    p.drawEllipse(mid, 1.7, 1.7);
}

void drawSymbol(QPainter &p, Glyph symbol, QColor color)
{
    p.setPen(QPen(color, 1.85, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    const auto stroke = [&](const QPolygonF &points) { p.drawPolyline(points); };
    const auto circle = [&](QPointF center, qreal r) { p.drawEllipse(center, r, r); };

    switch (symbol) {
    case Glyph::Logo:
        drawLogo(p);
        break;
    case Glyph::NewFile:
        p.drawPolygon(QPolygonF{{5, 2}, {14, 2}, {19, 7}, {19, 22}, {5, 22}});
        stroke({{14, 2}, {14, 7}, {19, 7}});
        p.drawLine(9, 14, 15, 14);
        p.drawLine(12, 11, 12, 17);
        break;
    case Glyph::Open:
        stroke({{2, 19}, {2, 5}, {9, 5}, {11, 7}, {19, 7}, {19, 10}});
        p.drawPolygon(QPolygonF{{2, 19}, {5, 10}, {22, 10}, {19, 19}});
        break;
    case Glyph::Save:
    case Glyph::SaveAs:
        stroke({{7, 3}, {7, 9}, {15, 9}, {15, 3}});
        if (symbol == Glyph::Save) {
            p.drawPolygon(QPolygonF{{3, 3}, {16, 3}, {21, 8}, {21, 21}, {3, 21}});
            stroke({{7, 21}, {7, 14}, {17, 14}, {17, 21}});
        } else {
            stroke({{9, 21}, {3, 21}, {3, 3}, {16, 3}, {20, 7}});
            p.drawPolygon(QPolygonF{{12, 22}, {13, 18}, {20, 11}, {23, 14}, {16, 21}});
        }
        break;
    case Glyph::Undo:
    case Glyph::Redo: {
        if (symbol == Glyph::Redo) {
            p.translate(24, 0);
            p.scale(-1, 1);
        }
        stroke({{9, 4}, {3, 10}, {9, 16}});
        QPainterPath turn({3, 10});
        turn.lineTo(13, 10);
        turn.quadTo(21, 10, 21, 19);
        p.drawPath(turn);
        break;
    }
    case Glyph::Pointer:
        p.drawPolygon(QPolygonF{{4, 3}, {20, 11}, {13, 13}, {10, 20}});
        p.drawLine(13, 13, 21, 21);
        break;
    case Glyph::Line:
        p.drawLine(7, 17, 17, 7);
        circle({5, 19}, 2.7);
        circle({19, 5}, 2.7);
        break;
    case Glyph::Circle:
        circle({12, 12}, 8.5);
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        circle({12, 3.5}, 2.35);
        circle({4.64, 16.25}, 2.35);
        circle({19.36, 16.25}, 2.35);
        break;
    case Glyph::Chevron:
        stroke({{6, 9}, {12, 15}, {18, 9}});
        break;
    case Glyph::Plus:
        p.drawLine(12, 5, 12, 19);
        [[fallthrough]];
    case Glyph::Minus:
        p.drawLine(5, 12, 19, 12);
        break;
    case Glyph::Fit:
        stroke({{3, 9}, {3, 3}, {9, 3}});
        stroke({{15, 3}, {21, 3}, {21, 9}});
        stroke({{21, 15}, {21, 21}, {15, 21}});
        stroke({{9, 21}, {3, 21}, {3, 15}});
        break;
    case Glyph::Trash:
        stroke({{6, 6}, {7, 21}, {17, 21}, {18, 6}});
        stroke({{9, 6}, {9, 3}, {15, 3}, {15, 6}});
        p.drawLine(3, 6, 21, 6);
        p.drawLine(10, 10, 10, 17);
        p.drawLine(14, 10, 14, 17);
        break;
    case Glyph::Rotate: {
        QPainterPath orbit;
        orbit.moveTo(6, 10);
        orbit.cubicTo(-1, 13, 2, 18, 12, 18);
        orbit.cubicTo(22, 18, 25, 13, 18, 10);
        p.drawPath(orbit);
        stroke({{9, 15}, {12, 18}, {9, 21}});
        p.drawLine(12, 3, 12, 13);
        break;
    }
    case Glyph::Pan: {
        QPainterPath hand({7, 13});
        hand.lineTo(7, 6);
        hand.cubicTo(7, 3.5, 10.5, 3.5, 10.5, 6);
        hand.lineTo(10.5, 10);
        hand.lineTo(10.5, 3.8);
        hand.cubicTo(10.5, 1.3, 14, 1.3, 14, 3.8);
        hand.lineTo(14, 10);
        hand.lineTo(14, 5);
        hand.cubicTo(14, 2.5, 17.5, 2.5, 17.5, 5);
        hand.lineTo(17.5, 11);
        hand.lineTo(17.5, 8);
        hand.cubicTo(17.5, 5.5, 21, 5.5, 21, 8);
        hand.lineTo(21, 14);
        hand.quadTo(21, 22, 14, 22);
        hand.quadTo(9, 22, 7, 19);
        hand.lineTo(2.5, 13);
        hand.cubicTo(1, 11, 3.5, 9, 5, 11);
        hand.closeSubpath();
        p.drawPath(hand);
        break;
    }
    case Glyph::Zoom:
        circle({10, 10}, 7.5);
        p.drawLine(16, 16, 21, 21);
        break;
    case Glyph::View:
        p.drawPolygon(QPolygonF{{12, 2}, {21, 7}, {21, 17}, {12, 22}, {3, 17}, {3, 7}});
        stroke({{3, 7}, {12, 12}, {21, 7}});
        p.drawLine(12, 12, 12, 22);
        break;
    case Glyph::Node:
        circle({12, 12}, 8.5);
        p.setBrush(color);
        circle({12, 12}, 1.7);
        break;
    case Glyph::Midpoint:
        p.drawLine(2, 12, 7, 12);
        p.drawLine(17, 12, 22, 12);
        p.drawPolygon(QPolygonF{{7, 12}, {12, 7}, {17, 12}, {12, 17}});
        break;
    case Glyph::Check:
        stroke({{4, 12}, {10, 18}, {20, 6}});
        break;
    case Glyph::Reset:
        p.drawArc(QRectF(3, 3, 18, 18), 156 * 16, -297 * 16);
        stroke({{3, 3}, {3, 9}, {9, 9}});
        break;
    }
}

} // namespace

QIcon glyph(Glyph symbol, QColor color)
{
    const auto key = (quint64(symbol) << 32) | color.rgba();
    if (const auto it = icons->constFind(key); it != icons->cend())
        return it.value();

    QIcon result;
    for (const int size : {16, 18, 20, 24, 32, 36, 40, 48, 64, 128}) {
        if (size > 64 && symbol != Glyph::Logo)
            break;
        QPixmap pixmap(size, size);
        pixmap.fill(Qt::transparent);
        QPainter painter(&pixmap);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.scale(size / 24., size / 24.);
        drawSymbol(painter, symbol, color);
        painter.end();
        result.addPixmap(pixmap);
    }
    icons->insert(key, result);
    return result;
}
