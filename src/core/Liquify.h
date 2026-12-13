#pragma once

#include <QImage>
#include <QPointF>
#include <QVector>

// Deforma uma imagem com pinceladas. Guarda o quanto cada ponto foi deslocado
// e sempre amostra a imagem original, para não borrar a cada passada.
class Liquify {
public:
    enum class Mode { Push, Bloat, Pinch, TwirlRight, TwirlLeft, Restore };

    explicit Liquify(const QImage &source);

    // Aplica o pincel em "to". Em Push, o arraste vai de "from" até "to".
    // "strength" vai de 0 a 1. Devolve a área da imagem que mudou.
    QRect apply(Mode mode, const QPointF &from, const QPointF &to, qreal radius, qreal strength);
    void reset();

    bool isChanged() const { return m_changed; }
    const QImage &source() const { return m_source; }
    const QImage &result() const { return m_result; }

private:
    static constexpr int Cell = 4; // um deslocamento a cada 4 px

    QPointF offsetAt(qreal x, qreal y) const;
    QRect dab(Mode mode, const QPointF &center, const QPointF &motion, qreal radius,
              qreal strength);
    void render(const QRect &area);

    QImage m_source;
    QImage m_result;
    int m_columns = 0;
    int m_rows = 0;
    QVector<QPointF> m_offsets;
    bool m_changed = false;
};
