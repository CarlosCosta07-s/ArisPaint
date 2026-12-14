#pragma once

#include <QIcon>
#include <QImage>

// Ícones próprios, desenhados em código (grade 24x24), sem arquivos externos.
namespace Icons {
enum class Id {
    Menu, Undo, Redo, Save, Export, Mirror, Fit,
    Brush, Eraser, Fill, Picker, Line, Rectangle, Ellipse, Polygon, Star, Select, Transform, Hand, Layers, Tools,
    Pencil, Lasso, Wand, Smudge, Text, Move, Rotate, Gradient, Reference,
    Add, Duplicate, Delete, Up, Down, Merge, FlipH, FlipV, Check, Close, Folder,
    Grid, Ungroup, DuplicateAll, DeleteAll, Eye, EyeOff, Opacity, Record, Ruler, Frames, Balloon,
    Bezier, RotatedRectangle
};
QIcon icon(Id id);
// Ícone principal do aplicativo: arte vetorial montada em QPainterPath.
QIcon applicationIcon();
QImage applicationIconImage(int size);
}
