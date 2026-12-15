#pragma once

#include <QImage>
#include <QPointer>
#include <QTimer>
#include <QWidget>

class Canvas;
class Document;

// Navegador: miniatura do desenho com a área visível destacada. Clicar ou
// arrastar na miniatura leva a visão até aquele ponto.
class NavigatorView final : public QWidget
{
    Q_OBJECT
public:
    NavigatorView(Document *document, Canvas *canvas, QWidget *parent = nullptr);
    // Onde a miniatura é desenhada dentro do widget.
    QRectF imageArea() const;
    QSize sizeHint() const override { return QSize(260, 180); }

protected:
    bool eventFilter(QObject *object, QEvent *event) override;
    void paintEvent(QPaintEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;

private:
    void refresh();
    void goTo(const QPointF &position);

    QPointer<Document> m_document;
    QPointer<Canvas> m_canvas;
    QImage m_thumbnail;
    QSize m_imageSize;
    QTimer m_refreshTimer;
};

// Miniatura com os botões de zoom, giro e espelho.
QWidget *makeNavigatorPanel(Document *document, Canvas *canvas, QWidget *parent = nullptr);
