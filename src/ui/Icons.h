#pragma once

#include <QIcon>

// Ícones próprios, desenhados em código (grade 24x24), sem arquivos externos.
namespace Icons {
enum class Id {
    Menu, Undo, Redo, Save, Export, Mirror, Fit,
    Brush, Eraser, Fill, Picker, Line, Rectangle, Ellipse, Select, Transform, Hand, Layers, Tools,
    Pencil, Lasso, Wand, Smudge, Text, Move, Rotate, Gradient, Reference,
    Add, Duplicate, Delete, Up, Down, Merge, FlipH, FlipV, Check, Close, Folder
};
QIcon icon(Id id);
}
