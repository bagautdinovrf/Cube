#pragma once

#include <QColor>
#include <QIcon>

enum class Glyph {
    Logo, NewFile, Open, Save, SaveAs, Undo, Redo, Pointer, Line, Circle, Chevron,
    Plus, Minus, Fit, Trash, Rotate, Pan, Zoom, View, Node, Midpoint, Check, Reset
};

QIcon glyph(Glyph symbol, QColor color = QColor(0x334155));
