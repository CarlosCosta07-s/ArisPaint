#include "core/Filters.h"

#include <QPainter>
#include <QPolygonF>
#include <QtMath>

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <random>

namespace {

QImage normal(const QImage &image)
{
    return image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
}

QRgb at(const QImage &image, int x, int y)
{
    return reinterpret_cast<const QRgb *>(image.constScanLine(qBound(0, y, image.height() - 1)))
        [qBound(0, x, image.width() - 1)];
}

QRgb sample(const QImage &image, qreal x, qreal y)
{
    x = qBound(qreal(0), x, qreal(image.width() - 1));
    y = qBound(qreal(0), y, qreal(image.height() - 1));
    const int x0 = int(x), y0 = int(y);
    const int x1 = qMin(x0 + 1, image.width() - 1);
    const int y1 = qMin(y0 + 1, image.height() - 1);
    const qreal fx = x - x0, fy = y - y0;
    const QRgb p00 = at(image, x0, y0), p10 = at(image, x1, y0);
    const QRgb p01 = at(image, x0, y1), p11 = at(image, x1, y1);
    auto channel = [&](int shift) {
        const qreal top = qreal((p00 >> shift) & 255) * (1 - fx)
            + qreal((p10 >> shift) & 255) * fx;
        const qreal bottom = qreal((p01 >> shift) & 255) * (1 - fx)
            + qreal((p11 >> shift) & 255) * fx;
        return qBound(0, qRound(top * (1 - fy) + bottom * fy), 255);
    };
    return qRgba(channel(16), channel(8), channel(0), channel(24));
}

void blurPass(QImage &image, int radius, bool horizontal)
{
    if (image.isNull() || radius <= 0)
        return;
    const int length = horizontal ? image.width() : image.height();
    const int lines = horizontal ? image.height() : image.width();
    const qsizetype stride = image.bytesPerLine() / 4;
    QRgb *bits = reinterpret_cast<QRgb *>(image.bits());
    QVector<QRgb> row(length);
    const int window = radius * 2 + 1;
    for (int n = 0; n < lines; ++n) {
        QRgb *first = bits + (horizontal ? n * stride : n);
        const qsizetype step = horizontal ? 1 : stride;
        for (int i = 0; i < length; ++i)
            row[i] = first[i * step];
        qint64 r = 0, g = 0, b = 0, a = 0;
        auto add = [&](int index, int sign) {
            const QRgb px = row[qBound(0, index, length - 1)];
            r += sign * qRed(px); g += sign * qGreen(px);
            b += sign * qBlue(px); a += sign * qAlpha(px);
        };
        for (int i = -radius; i <= radius; ++i)
            add(i, 1);
        for (int i = 0; i < length; ++i) {
            first[i * step] = qRgba(int(r / window), int(g / window),
                                    int(b / window), int(a / window));
            add(i + radius + 1, 1);
            add(i - radius, -1);
        }
    }
}

QImage blur(const QImage &source, int radius, int passes = 2)
{
    QImage result = normal(source);
    for (int i = 0; i < passes; ++i) {
        blurPass(result, radius, true);
        blurPass(result, radius, false);
    }
    return result;
}

template <typename Mapper>
QImage remap(const QImage &source, Mapper mapper)
{
    const QImage input = normal(source);
    QImage output(input.size(), QImage::Format_ARGB32_Premultiplied);
    for (int y = 0; y < input.height(); ++y) {
        QRgb *line = reinterpret_cast<QRgb *>(output.scanLine(y));
        for (int x = 0; x < input.width(); ++x) {
            const QPointF p = mapper(QPointF(x, y));
            line[x] = sample(input, p.x(), p.y());
        }
    }
    return output;
}

QImage pixelCells(const QImage &source, int size, int shape)
{
    const QImage input = normal(source);
    size = qBound(3, size, 72);
    QImage output(input.size(), QImage::Format_ARGB32_Premultiplied);
    for (int y = 0; y < input.height(); ++y) {
        QRgb *line = reinterpret_cast<QRgb *>(output.scanLine(y));
        for (int x = 0; x < input.width(); ++x) {
            const int cx = x / size, cy = y / size;
            qreal px = (cx + 0.5) * size, py = (cy + 0.5) * size;
            if (shape == 1) {
                py = (std::floor(y / (size * 0.8660254)) + 0.5) * size * 0.8660254;
                if (cy & 1) px += size * 0.5;
            } else if (shape == 2) {
                if ((cx + cy) & 1) px -= size * 0.22;
                if ((x % size) + (y % size) > size) py += size * 0.12;
            } else if (shape == 3) {
                px += ((cx * 17 + cy * 31) % 7 - 3) * size * 0.04;
                py += ((cx * 13 + cy * 19) % 7 - 3) * size * 0.04;
            }
            line[x] = sample(input, px, py);
        }
    }
    return output;
}

QImage grain(const QImage &source, int amount, quint32 seed = 90210)
{
    QImage image = normal(source);
    const int range = qBound(0, amount, 100) * 72 / 100;
    std::mt19937 random(seed);
    std::uniform_int_distribution<int> noise(-range, range);
    for (int y = 0; y < image.height(); ++y) {
        QRgb *line = reinterpret_cast<QRgb *>(image.scanLine(y));
        for (int x = 0; x < image.width(); ++x) {
            if (!qAlpha(line[x])) continue;
            const QRgb px = qUnpremultiply(line[x]);
            const int common = noise(random);
            line[x] = qPremultiply(qRgba(
                qBound(0, qRed(px) + common + noise(random) / 3, 255),
                qBound(0, qGreen(px) + common + noise(random) / 3, 255),
                qBound(0, qBlue(px) + common + noise(random) / 3, 255), qAlpha(px)));
        }
    }
    return image;
}

QImage vignette(const QImage &source, int amount)
{
    QImage image = normal(source);
    const qreal strength = qBound(0, amount, 100) / 100.0 * 0.85;
    const qreal cx = (image.width() - 1) / 2.0, cy = (image.height() - 1) / 2.0;
    const qreal maxDistance = qMax(qreal(1), std::sqrt(cx * cx + cy * cy));
    for (int y = 0; y < image.height(); ++y) {
        QRgb *line = reinterpret_cast<QRgb *>(image.scanLine(y));
        for (int x = 0; x < image.width(); ++x) {
            if (!qAlpha(line[x])) continue;
            const qreal d = std::sqrt((x-cx)*(x-cx)+(y-cy)*(y-cy))/maxDistance;
            const qreal fade = qBound(qreal(0), (d - 0.24) / 0.76, qreal(1));
            const qreal factor = 1.0 - strength * fade * fade;
            const QRgb px = qUnpremultiply(line[x]);
            line[x] = qPremultiply(qRgba(qRound(qRed(px)*factor), qRound(qGreen(px)*factor),
                                         qRound(qBlue(px)*factor), qAlpha(px)));
        }
    }
    return image;
}

QImage edgeEffect(const QImage &source, int amount, int style)
{
    const QImage input = normal(source);
    QImage output(input.size(), QImage::Format_ARGB32_Premultiplied);
    amount = qBound(1, amount, 100);
    for (int y = 0; y < input.height(); ++y) {
        QRgb *out = reinterpret_cast<QRgb *>(output.scanLine(y));
        for (int x = 0; x < input.width(); ++x) {
            const QRgb center = qUnpremultiply(at(input, x, y));
            const int dx = qGray(qUnpremultiply(at(input,x+1,y)))
                         - qGray(qUnpremultiply(at(input,x-1,y)));
            const int dy = qGray(qUnpremultiply(at(input,x,y+1)))
                         - qGray(qUnpremultiply(at(input,x,y-1)));
            int r = 0, g = 0, b = 0;
            if (style) {
                const int relief = qBound(0, 128 + (dx + dy) * amount / 16, 255);
                r = g = b = relief;
                if (style == 2) {
                    r = qBound(0, relief + (qRed(center)-128)/4, 255);
                    g = qBound(0, relief + (qGreen(center)-128)/4, 255);
                    b = qBound(0, relief + (qBlue(center)-128)/4, 255);
                }
            } else {
                const int edge = qBound(0, int(std::sqrt(double(dx*dx+dy*dy))*amount/65), 255);
                r = g = b = 255 - edge;
            }
            out[x] = qPremultiply(qRgba(r,g,b,qAlpha(at(input,x,y))));
        }
    }
    return output;
}

QImage pointillize(const QImage &source, int spacing)
{
    const QImage input = normal(source);
    QImage output(input.size(), QImage::Format_ARGB32_Premultiplied);
    output.fill(Qt::transparent);
    spacing = qBound(4, spacing, 44);
    QPainter painter(&output);
    painter.setRenderHint(QPainter::Antialiasing);
    for (int y = spacing/2; y < input.height(); y += spacing) {
        for (int x = spacing/2; x < input.width(); x += spacing) {
            const QRgb px = qUnpremultiply(sample(input,x,y));
            if (qAlpha(px) < 8) continue;
            const qreal radius = spacing * (0.12 + (1.0-qGray(px)/255.0)*0.36);
            painter.setPen(Qt::NoPen);
            painter.setBrush(QColor(qRed(px),qGreen(px),qBlue(px),qAlpha(px)));
            painter.drawEllipse(QPointF(x,y),radius,radius);
        }
    }
    return output;
}

QImage oilSketch(const QImage &source, int strength, bool watercolor)
{
    QImage result = Filters::apply(source, Filters::Type::OilPaint,
                                   qBound(1, strength/12, 8), watercolor ? 18 : 10);
    if (watercolor)
        return blur(result, 1, 1);
    QImage gray = Filters::apply(source, Filters::Type::Grayscale);
    QImage inverted = gray.copy();
    for (int y=0;y<inverted.height();++y) {
        QRgb *line=reinterpret_cast<QRgb *>(inverted.scanLine(y));
        for(int x=0;x<inverted.width();++x) {
            const QRgb px=qUnpremultiply(line[x]);
            line[x]=qPremultiply(qRgba(255-qRed(px),255-qGreen(px),255-qBlue(px),qAlpha(px)));
        }
    }
    inverted=blur(inverted,qBound(1,strength/8,16),2);
    for(int y=0;y<gray.height();++y) {
        QRgb *base=reinterpret_cast<QRgb *>(gray.scanLine(y));
        const QRgb *dark=reinterpret_cast<const QRgb *>(inverted.constScanLine(y));
        for(int x=0;x<gray.width();++x) {
            const QRgb a=qUnpremultiply(base[x]),b=qUnpremultiply(dark[x]);
            const int denominator=255-qRed(b);
            const int value=denominator<=0?255:qMin(255,qRed(a)*255/qMax(1,denominator));
            base[x]=qPremultiply(qRgba(value,value,value,qAlpha(a)));
        }
    }
    return gray;
}

QImage colorEffect(const QImage &source, int type, int amount)
{
    QImage image = normal(source);
    const qreal strength = qBound(0,amount,100)/100.0;
    for(int y=0;y<image.height();++y) {
        QRgb *line=reinterpret_cast<QRgb *>(image.scanLine(y));
        for(int x=0;x<image.width();++x) {
            if(!qAlpha(line[x])) continue;
            const QRgb px=qUnpremultiply(line[x]);
            int r=qRed(px),g=qGreen(px),b=qBlue(px),a=qAlpha(px);
            if(type==0) { // solarization
                const int t=qBound(1,amount,254);
                if(r>t)r=255-r;if(g>t)g=255-g;if(b>t)b=255-b;
            } else if(type==1) { // cross process
                r=qBound(0,qRound(r+(r-128)*0.12+18*strength),255);
                g=qBound(0,qRound(g+(g-128)*0.03),255);
                b=qBound(0,qRound(b+(128-b)*0.10+22*strength),255);
            } else if(type==2) { // scanlines
                if(y&1) { r=r*(255-qRound(strength*90))/255;
                    g=g*(255-qRound(strength*90))/255;
                    b=b*(255-qRound(strength*90))/255; }
            }
            line[x]=qPremultiply(qRgba(r,g,b,a));
        }
    }
    return image;
}


QImage motionBlur(const QImage &source, int amount, int angleDegrees)
{
    const QImage input = normal(source);
    if (input.isNull())
        return {};
    const int radius = qBound(1, amount, 36);
    const qreal angle = qDegreesToRadians(qreal(angleDegrees));
    const qreal dx = std::cos(angle);
    const qreal dy = std::sin(angle);
    const int step = qMax(1, radius / 12);
    QImage output(input.size(), QImage::Format_ARGB32_Premultiplied);
    for (int y = 0; y < input.height(); ++y) {
        QRgb *line = reinterpret_cast<QRgb *>(output.scanLine(y));
        for (int x = 0; x < input.width(); ++x) {
            qint64 red = 0, green = 0, blue = 0, alpha = 0;
            int count = 0;
            for (int offset = -radius; offset <= radius; offset += step) {
                const QRgb px = sample(input, x + dx * offset, y + dy * offset);
                red += qRed(px);
                green += qGreen(px);
                blue += qBlue(px);
                alpha += qAlpha(px);
                ++count;
            }
            line[x] = qRgba(int(red / count), int(green / count),
                            int(blue / count), int(alpha / count));
        }
    }
    return output;
}

QImage motionEffect(const QImage &source, int amount, int mode)
{
    const QImage input=normal(source);
    const QPointF center((input.width()-1)/2.0,(input.height()-1)/2.0);
    QImage output(input.size(),QImage::Format_ARGB32_Premultiplied);
    const int count=qBound(5,amount/3+5,24);
    const qreal strength=qBound(1,amount,100)/100.0;
    for(int y=0;y<input.height();++y) {
        QRgb *out=reinterpret_cast<QRgb *>(output.scanLine(y));
        for(int x=0;x<input.width();++x) {
            qint64 r=0,g=0,b=0,a=0;
            for(int i=0;i<count;++i) {
                const qreal t=qreal(i)/qMax(1,count-1)-0.5;
                QPointF point(x,y);
                if(mode==0) point=QPointF(x+2*amount*t,y);
                else if(mode==1) {
                    const qreal scale=1.0-0.34*strength*(t+0.5);
                    point=QPointF(center.x()+(x-center.x())*scale,
                                  center.y()+(y-center.y())*scale);
                } else {
                    const qreal angle=t*strength*0.75;
                    const qreal dx=x-center.x(),dy=y-center.y();
                    point=QPointF(center.x()+dx*std::cos(angle)-dy*std::sin(angle),
                                  center.y()+dx*std::sin(angle)+dy*std::cos(angle));
                }
                const QRgb px=sample(input,point.x(),point.y());
                r+=qRed(px);g+=qGreen(px);b+=qBlue(px);a+=qAlpha(px);
            }
            out[x]=qRgba(int(r/count),int(g/count),int(b/count),int(a/count));
        }
    }
    return output;
}


QImage godRays(const QImage &source, int amount)
{
    QImage base = normal(source);
    if (base.isNull())
        return {};
    QImage highlights = base.copy();
    for (int y = 0; y < highlights.height(); ++y) {
        QRgb *line = reinterpret_cast<QRgb *>(highlights.scanLine(y));
        for (int x = 0; x < highlights.width(); ++x) {
            const QRgb px = qUnpremultiply(line[x]);
            const int luminance = qGray(px);
            const int coverage = qBound(0, (luminance - 165) * 255 / 90, 255);
            line[x] = qPremultiply(qRgba(qRed(px), qGreen(px), qBlue(px),
                                         qAlpha(px) * coverage / 255));
        }
    }

    const QPointF origin(base.width() * 0.5, base.height() * 0.22);
    const int samples = qBound(6, amount / 8 + 6, 18);
    QImage rays(highlights.size(), QImage::Format_ARGB32_Premultiplied);
    for (int y = 0; y < rays.height(); ++y) {
        QRgb *out = reinterpret_cast<QRgb *>(rays.scanLine(y));
        for (int x = 0; x < rays.width(); ++x) {
            qint64 red = 0, green = 0, blue = 0, alpha = 0;
            for (int i = 0; i < samples; ++i) {
                const qreal t = qreal(i) / qMax(1, samples - 1) * 0.42;
                const qreal sx = x + (origin.x() - x) * t;
                const qreal sy = y + (origin.y() - y) * t;
                const QRgb px = sample(highlights, sx, sy);
                red += qRed(px);
                green += qGreen(px);
                blue += qBlue(px);
                alpha += qAlpha(px);
            }
            out[x] = qRgba(int(red / samples), int(green / samples),
                           int(blue / samples), int(alpha / samples));
        }
    }
    const int radius = qBound(1, amount / 32, 4);
    rays = blur(rays, radius, 1);
    QPainter painter(&base);
    painter.setCompositionMode(QPainter::CompositionMode_Plus);
    painter.setOpacity(qBound(0, amount, 100) / 100.0);
    painter.drawImage(0, 0, rays);
    return base;
}

QImage lightEffect(const QImage &source, int amount, int mode)
{
    QImage base=normal(source);
    if(mode==0) return vignette(base,amount);
    if(mode==1) {
        QImage highlights=base.copy();
        for(int y=0;y<highlights.height();++y) {
            QRgb *line=reinterpret_cast<QRgb *>(highlights.scanLine(y));
            for(int x=0;x<highlights.width();++x) {
                const QRgb px=qUnpremultiply(line[x]);
                const int denominator=qMax(1,qRound(amount*1.65));
                const int mask=qBound(0,qRound((qGray(px)-(255-amount*1.65))*255.0/denominator),255);
                line[x]=qPremultiply(qRgba(qRed(px),qGreen(px),qBlue(px),qAlpha(px)*mask/255));
            }
        }
        highlights=blur(highlights,qBound(2,amount/5,20),2);
        QPainter painter(&base);painter.setCompositionMode(QPainter::CompositionMode_Plus);
        painter.setOpacity(amount/100.0);painter.drawImage(0,0,highlights);
        return base;
    }
    QPainter painter(&base);
    painter.setRenderHint(QPainter::Antialiasing);
    if(mode==2) {
        const QPointF center(base.width()*0.68,base.height()*0.32);
        const qreal radius=qBound(10,amount*2,240);
        QRadialGradient glow(center,radius);
        glow.setColorAt(0,QColor(255,250,220,110));
        glow.setColorAt(0.35,QColor(150,210,255,45));
        glow.setColorAt(1,QColor(120,170,255,0));
        painter.setCompositionMode(QPainter::CompositionMode_Screen);
        painter.setPen(Qt::NoPen);painter.setBrush(glow);painter.drawEllipse(center,radius,radius);
    } else {
        const int reach=qBound(4,amount*2,qMax(4,qMax(base.width(),base.height())/2));
        painter.setPen(QPen(QColor(255,250,230,115),1.2));
        const QPointF center(base.width()*0.5,base.height()*0.5);
        for(int y=2;y<base.height();y+=5) for(int x=2;x<base.width();x+=5)
            if(qGray(base.pixel(x,y))>220) {
                painter.drawLine(QPointF(x-reach,y),QPointF(x+reach,y));
                painter.drawLine(QPointF(x,y-reach),QPointF(x,y+reach));
            }
    }
    return base;
}

} // namespace

namespace Filters {

QImage applyExtended(const QImage &source, Type type, int a, int b, qreal,
                     const QColor &, const QColor &)
{
    const QImage input=normal(source);
    if(input.isNull()) return {};
    switch(type) {
    case Type::MotionBlur: return motionBlur(input,a,b);
    case Type::ZoomBlur: return motionEffect(input,a,1);
    case Type::SpinBlur: return motionEffect(input,a,2);
    case Type::FrostedGlass: {
        QImage out=input.copy();
        std::mt19937 random(7361);
        const int radius=qBound(1,a,24);
        for(int y=0;y<input.height();++y) {
            QRgb *line=reinterpret_cast<QRgb *>(out.scanLine(y));
            for(int x=0;x<input.width();++x) {
                const int dx=int(random()%quint32(radius*2+1))-radius;
                const int dy=int(random()%quint32(radius*2+1))-radius;
                line[x]=sample(input,x+dx,y+dy);
            }
        }
        return out;
    }
    case Type::Mosaic: return pixelCells(input,a,0);
    case Type::Crystalize: return pixelCells(input,a,3);
    case Type::HexPixelate: return pixelCells(input,a,1);
    case Type::TrianglePixelate: return pixelCells(input,a,2);
    case Type::Pointillize: return pointillize(input,a);
    case Type::Vignette: return vignette(input,a);
    case Type::FilmGrain: return grain(input,a);
    case Type::Bloom: return lightEffect(input,a,1);
    case Type::Glitch: {
        QImage out=input.copy();std::mt19937 random(1977);
        const int shiftLimit=qBound(1,a,100)/4+1;
        const int bands=qMax(2,input.height()/14);
        for(int n=0;n<bands;++n) {
            const int top=int(random()%quint32(input.height()));
            const int bottom=qMin(input.height(),top+int(random()%5)+1);
            const int shift=int(random()%quint32(shiftLimit*2+1))-shiftLimit;
            for(int y=top;y<bottom;++y) {
                QRgb *dst=reinterpret_cast<QRgb *>(out.scanLine(y));
                const QRgb *src=reinterpret_cast<const QRgb *>(input.constScanLine(y));
                for (int x = 0; x < input.width(); ++x) {
                    const QRgb leftPremultiplied =
                        src[qBound(0, x - shift, input.width() - 1)];
                    const QRgb centerPremultiplied = src[x];
                    const QRgb rightPremultiplied =
                        src[qBound(0, x + shift, input.width() - 1)];
                    const int alpha = qMax(qAlpha(leftPremultiplied),
                        qMax(qAlpha(centerPremultiplied), qAlpha(rightPremultiplied)));
                    const QRgb left = qUnpremultiply(leftPremultiplied);
                    const QRgb center = qUnpremultiply(centerPremultiplied);
                    const QRgb right = qUnpremultiply(rightPremultiplied);
                    dst[x] = qPremultiply(qRgba(qRed(left), qGreen(center),
                                                qBlue(right), alpha));
                }
            }
        }
        return out;
    }
    case Type::EdgeDetect: return edgeEffect(input,a,0);
    case Type::Emboss: return edgeEffect(input,a,1);
    case Type::Relief: return edgeEffect(input,a,2);
    case Type::Solarize: return colorEffect(input,0,a);
    case Type::CrossProcess: return colorEffect(input,1,a);
    case Type::Scanlines: return colorEffect(input,2,a);
    case Type::Wave: {
        const qreal amplitude=qBound(1,a,100)*0.45,frequency=qBound(2,b,80);
        return remap(input,[=](const QPointF &p){
            return QPointF(p.x()+std::sin(p.y()/frequency*2.0*M_PI)*amplitude,p.y());
        });
    }
    case Type::Ripple: {
        const QPointF center((input.width()-1)/2.0,(input.height()-1)/2.0);
        const qreal wavelength=qBound(4,b,100),amplitude=qBound(1,a,100)*0.25;
        return remap(input,[=](const QPointF &p){
            const qreal dx=p.x()-center.x(),dy=p.y()-center.y();
            const qreal radius=std::sqrt(dx*dx+dy*dy);
            if(radius<1.0) return p;
            const qreal scale=(radius+std::sin(radius/wavelength*2*M_PI)*amplitude)/radius;
            return QPointF(center.x()+dx*scale,center.y()+dy*scale);
        });
    }
    case Type::Twirl: {
        const QPointF center((input.width()-1)/2.0,(input.height()-1)/2.0);
        const qreal maximum=qBound(1,a,100)*0.045;
        const qreal limit=qMax(1.0,qreal(qMin(input.width(),input.height())*0.5));
        return remap(input,[=](const QPointF &p){
            const qreal dx=p.x()-center.x(),dy=p.y()-center.y();
            const qreal radius=std::sqrt(dx*dx+dy*dy);
            const qreal falloff=qBound(0.0,1.0-radius/limit,1.0);
            const qreal angle=maximum*falloff*falloff,cs=std::cos(angle),sn=std::sin(angle);
            return QPointF(center.x()+dx*cs-dy*sn,center.y()+dx*sn+dy*cs);
        });
    }
    case Type::Fisheye: {
        const QPointF center((input.width()-1)/2.0,(input.height()-1)/2.0);
        const qreal limit=qMax(1.0,qreal(qMin(input.width(),input.height())*0.5));
        const qreal strength=qBound(1,a,100)/100.0*0.75;
        return remap(input,[=](const QPointF &p){
            const qreal dx=p.x()-center.x(),dy=p.y()-center.y();
            const qreal radius=qBound(0.0,std::sqrt(dx*dx+dy*dy)/limit,1.0);
            const qreal scale=1.0-strength*radius*radius;
            return QPointF(center.x()+dx*scale,center.y()+dy*scale);
        });
    }
    case Type::Perspective: {
        const qreal strength=qBound(-100,a,100)/100.0*0.45;
        const qreal cx=(input.width()-1)/2.0,cy=(input.height()-1)/2.0;
        const bool vertical=b!=0;
        return remap(input,[=](const QPointF &p){
            const qreal nx=(p.x()-cx)/qMax(1.0,cx),ny=(p.y()-cy)/qMax(1.0,cy);
            return vertical ? QPointF(cx+nx*cx*(1.0+strength*ny),cy+ny*cy)
                            : QPointF(cx+nx*cx,cy+ny*cy*(1.0+strength*nx));
        });
    }
    case Type::PencilSketch: return oilSketch(input,a,false);
    case Type::Watercolor: return oilSketch(input,a,true);
    case Type::PaperTexture: return grain(input,qBound(0,a,100)/3+2,4421);
    case Type::CrossFilter: return lightEffect(input,a,3);
    case Type::GodRays: return godRays(input,a);
    case Type::LensFlare: return lightEffect(input,a,2);
    case Type::StainedGlass: {
        QImage result=pixelCells(input,a,1);
        QImage edges=edgeEffect(input,100,0);
        QPainter painter(&result);
        painter.setCompositionMode(QPainter::CompositionMode_Multiply);
        painter.setOpacity(0.55);
        painter.drawImage(0,0,edges);
        return result;
    }
    case Type::WetEdges: {
        QImage result=input.copy();const int radius=qBound(1,a,8);
        for(int y=0;y<input.height();++y) {
            QRgb *out=reinterpret_cast<QRgb *>(result.scanLine(y));
            for(int x=0;x<input.width();++x) {
                if(!qAlpha(out[x])) continue;
                int minimum=255;
                for(int dy : {-radius,0,radius}) for(int dx : {-radius,0,radius})
                    minimum=qMin(minimum,qAlpha(sample(input,x+dx,y+dy)));
                const qreal darken=0.72+0.28*(minimum/255.0);
                const QRgb px=qUnpremultiply(out[x]);
                out[x]=qPremultiply(qRgba(qRound(qRed(px)*darken),qRound(qGreen(px)*darken),
                                          qRound(qBlue(px)*darken),qAlpha(px)));
            }
        }
        return result;
    }
    case Type::LensBlur: return blur(input,qBound(1,a,22),2);
    default: return input;
    }
}

const QVector<Preset> &library()
{
    static const QVector<Preset> presets=[] {
        QVector<Preset> list;
        auto step=[](Type t,int a=0,int b=0,qreal c=1.0,
                     QColor from=Qt::black,QColor to=Qt::white) {
            return Step{t,a,b,c,from,to};
        };
        auto add=[&](const char *name,Category category,const char *description,
                     bool nonDestructive,std::initializer_list<Step> steps) {
            Preset item;
            item.id=list.size();item.name=name;item.category=category;
            item.description=description;
            for(const Step &entry:steps)item.steps.append(entry);
            item.supportsAdjustmentLayer=nonDestructive;
            list.append(item);
        };
        using C=Category;
        // 01–18: cor e tonalidade
        add("Luz natural",C::Color,"Eleva a exposição com contraste moderado.",true,{step(Type::BrightnessContrast,12,-4)});
        add("Contraste profundo",C::Color,"Aprofunda sombras e separa os planos.",true,{step(Type::BrightnessContrast,0,32)});
        add("Contraste suave",C::Color,"Reduz o contraste e abre os tons escuros.",true,{step(Type::BrightnessContrast,8,-30)});
        add("Temperatura quente",C::Color,"Desloca os médios para vermelho e amarelo.",true,{step(Type::ColorBalance,18,7,-16)});
        add("Temperatura fria",C::Color,"Puxa a imagem para ciano e azul.",true,{step(Type::ColorBalance,-17,-2,22)});
        add("Saturação viva",C::Color,"Intensifica as cores sem trocar a matiz.",true,{step(Type::HueSaturation,0,28)});
        add("Cor desbotada",C::Color,"Atenua a saturação e levanta a luminosidade.",true,{step(Type::HueSaturation,0,-36),step(Type::BrightnessContrast,7,-14)});
        add("Monocromático",C::Color,"Converte a imagem em tons neutros de cinza.",false,{step(Type::Grayscale)});
        add("Preto e branco definido",C::Color,"Converte a imagem usando um limiar de luminosidade.",false,{step(Type::Threshold,128)});
        add("Negativo",C::Color,"Inverte os canais de cor.",false,{step(Type::Invert)});
        add("Sépia clássica",C::Color,"Cria uma tonalidade quente de fotografia antiga.",false,{step(Type::Sepia)});
        add("Solarização",C::Color,"Inverte parcialmente os valores acima do limiar.",false,{step(Type::Solarize,138)});
        add("Posterização",C::Color,"Reduz a quantidade de cores por canal.",false,{step(Type::Posterize,5)});
        add("Duo azul e dourado",C::Color,"Mapeia sombras azuladas e luzes douradas.",true,{step(Type::GradientMap,100,0,1.0,QColor("#142b50"),QColor("#f2c56b"))});
        add("Duo rosa e azul",C::Color,"Combina sombras frias com realces rosados.",true,{step(Type::GradientMap,100,0,1.0,QColor("#183b65"),QColor("#f0a1c8"))});
        add("Níveis claros",C::Color,"Comprime os realces e abre os meios-tons.",true,{step(Type::Levels,8,246,0.88)});
        add("Níveis sombrios",C::Color,"Aprofunda os meios-tons para uma imagem dramática.",true,{step(Type::Levels,2,232,1.34)});
        add("Verde cinematográfico",C::Color,"Adiciona um viés verde-azulado de cinema.",true,{step(Type::ColorBalance,-10,15,12),step(Type::BrightnessContrast,-2,12)});
        // 19–28: desfoque e foco
        add("Desfoque gaussiano",C::Blur,"Suaviza detalhes com desfoque uniforme.",false,{step(Type::Blur,3)});
        add("Desfoque intenso",C::Blur,"Aplica uma suavização mais ampla.",false,{step(Type::Blur,9)});
        add("Movimento horizontal",C::Blur,"Simula arrasto horizontal da imagem.",false,{step(Type::MotionBlur,16,0)});
        add("Movimento diagonal",C::Blur,"Simula arrasto em diagonal.",false,{step(Type::MotionBlur,18,45)});
        add("Zoom radial",C::Blur,"Cria linhas de movimento em direção ao centro.",false,{step(Type::ZoomBlur,35)});
        add("Giro radial",C::Blur,"Cria um rastro circular em torno do centro.",false,{step(Type::SpinBlur,34)});
        add("Vidro fosco",C::Blur,"Desloca pequenos fragmentos para difundir a imagem.",false,{step(Type::FrostedGlass,5)});
        add("Mosaico suave",C::Blur,"Agrupa pixels em blocos de cor.",false,{step(Type::Mosaic,10)});
        add("Desfoque de lente",C::Blur,"Simula uma profundidade de campo mais ampla.",false,{step(Type::LensBlur,5)});
        add("Nitidez local",C::Blur,"Realça as transições de borda.",false,{step(Type::Sharpen,42)});
        // 29–40: artísticos
        add("Pintura a óleo",C::Artistic,"Agrupa cores em marcas de pincel.",false,{step(Type::OilPaint,2,10)});
        add("Aquarela digital",C::Artistic,"Suaviza e agrupa as cores como pigmento diluído.",false,{step(Type::Watercolor,3,10)});
        add("Esboço a lápis",C::Artistic,"Converte a imagem em traços claros de grafite.",false,{step(Type::PencilSketch,28)});
        add("Carvão",C::Artistic,"Produz um desenho monocromático de alto contraste.",false,{step(Type::Grayscale),step(Type::EdgeDetect,46),step(Type::Noise,8)});
        add("Contorno de tinta",C::Artistic,"Destaca as bordas com linhas escuras.",false,{step(Type::EdgeDetect,58)});
        add("Relevo",C::Artistic,"Cria um relevo discreto em tons neutros.",false,{step(Type::Emboss,5)});
        add("Alto-relevo",C::Artistic,"Aumenta a profundidade e o contraste do relevo.",false,{step(Type::Relief,10)});
        add("Vitral",C::Artistic,"Divide a imagem em células com bordas.",false,{step(Type::StainedGlass,13)});
        add("Pontilhismo",C::Artistic,"Reconstrói as áreas usando pontos coloridos.",false,{step(Type::Pointillize,11)});
        add("Retícula clássica",C::Artistic,"Aplica uma trama de pontos com ângulo ajustável.",false,{step(Type::Halftone,10,45)});
        add("Bordas úmidas",C::Artistic,"Escurece delicadamente os limites dos traços.",false,{step(Type::WetEdges,4)});
        add("Brilho neon",C::Artistic,"Adiciona um halo luminoso colorido.",false,{step(Type::Glow,10,72,1.0,QColor("#48baff"))});
        // 41–50: retrô
        add("Filme granulado",C::Retro,"Adiciona grão de película com distribuição estável.",false,{step(Type::FilmGrain,18)});
        add("VHS",C::Retro,"Desloca faixas e canais para simular fita analógica.",false,{step(Type::Glitch,11),step(Type::ChromaticAberration,3)});
        add("Arcade 8-bit",C::Retro,"Reduz a resolução e a paleta de cores.",false,{step(Type::Pixelate,5),step(Type::Posterize,6)});
        add("Tela CRT",C::Retro,"Adiciona linhas de varredura à imagem.",false,{step(Type::Scanlines,48)});
        add("Filme sépia",C::Retro,"Combina sépia e grão suave.",false,{step(Type::Sepia),step(Type::FilmGrain,9)});
        add("Polaroid suave",C::Retro,"Aplica calor, desbotamento e vinheta.",false,{step(Type::Sepia),step(Type::BrightnessContrast,8,-18),step(Type::Vignette,34)});
        add("Revelação cruzada",C::Retro,"Adiciona um desvio cromático de laboratório.",false,{step(Type::CrossProcess,65)});
        add("Lomografia",C::Retro,"Aumenta a saturação e escurece as bordas.",false,{step(Type::HueSaturation,0,24),step(Type::Vignette,58)});
        add("Noite digital",C::Retro,"Combina cores frias com pequenos deslocamentos digitais.",false,{step(Type::GradientMap,58,0,1.0,QColor("#092c58"),QColor("#a6d5ef")),step(Type::Glitch,5)});
        add("Fotografia antiga",C::Retro,"Combina sépia, granulação e escurecimento periférico.",false,{step(Type::Sepia),step(Type::FilmGrain,24),step(Type::Vignette,46)});
        // 51–58: pintura
        add("Guache",C::Painting,"Simplifica áreas de cor com acabamento opaco.",false,{step(Type::OilPaint,4,8),step(Type::Posterize,7)});
        add("Aquarela leve",C::Painting,"Suaviza pigmentos sem perder a estrutura principal.",false,{step(Type::Watercolor,2,7)});
        add("Aquarela densa",C::Painting,"Aumenta a mistura de pigmentos e a suavidade.",false,{step(Type::Watercolor,6,16)});
        add("Tinta lavada",C::Painting,"Reduz detalhes e aplica uma tonalidade suave.",false,{step(Type::Blur,2),step(Type::GradientMap,28,0,1.0,QColor("#29465c"),QColor("#e4d6bb"))});
        add("Pastel",C::Painting,"Suaviza contornos e aumenta a luminosidade.",false,{step(Type::OilPaint,3,14),step(Type::BrightnessContrast,9,-8)});
        add("Tinta chapada",C::Painting,"Reduz os níveis de cor e reforça as formas.",false,{step(Type::Posterize,4),step(Type::EdgeDetect,25)});
        add("Pincelada marcada",C::Painting,"Agrupa áreas e reforça as transições.",false,{step(Type::OilPaint,3,12),step(Type::Sharpen,24)});
        add("Pigmento texturizado",C::Painting,"Combina aquarela e uma granulação fina.",false,{step(Type::Watercolor,3,9),step(Type::FilmGrain,8)});
        // 59–66: textura
        add("Papel fino",C::Texture,"Adiciona pequenas fibras de papel.",false,{step(Type::PaperTexture,18)});
        add("Papel áspero",C::Texture,"Adiciona fibras mais aparentes.",false,{step(Type::PaperTexture,48)});
        add("Tela de pintura",C::Texture,"Simula a trama de uma tela.",false,{step(Type::PaperTexture,35),step(Type::FilmGrain,8)});
        add("Grão fino",C::Texture,"Adiciona ruído de baixa amplitude.",false,{step(Type::FilmGrain,8)});
        add("Grão grosso",C::Texture,"Adiciona ruído de maior amplitude.",false,{step(Type::FilmGrain,38)});
        add("Cristalização",C::Texture,"Forma regiões poligonais irregulares.",false,{step(Type::Crystalize,12)});
        add("Pixel hexagonal",C::Texture,"Organiza a imagem em células hexagonais.",false,{step(Type::HexPixelate,12)});
        add("Pixel triangular",C::Texture,"Organiza a imagem em células triangulares.",false,{step(Type::TrianglePixelate,12)});
        // 67–74: iluminação
        add("Bloom suave",C::Lighting,"Espalha a luz dos realces.",false,{step(Type::Bloom,30)});
        add("Bloom intenso",C::Lighting,"Amplia o halo em regiões claras.",false,{step(Type::Bloom,72)});
        add("Vinheta suave",C::Lighting,"Escurece discretamente as bordas.",false,{step(Type::Vignette,35)});
        add("Vinheta dramática",C::Lighting,"Concentra a atenção na região central.",false,{step(Type::Vignette,78)});
        add("Raios de luz",C::Lighting,"Espalha os realces em direção ao centro.",false,{step(Type::GodRays,56)});
        add("Reflexo de lente",C::Lighting,"Adiciona um reflexo suave e uma fonte luminosa.",false,{step(Type::LensFlare,58)});
        add("Filtro cruzado",C::Lighting,"Cria pequenos brilhos em forma de cruz nos realces.",false,{step(Type::CrossFilter,52)});
        add("Luz difusa",C::Lighting,"Adiciona brilho difuso às áreas iluminadas.",false,{step(Type::Glow,16,44)});
        // 75–80: distorção
        add("Aberração cromática",C::Distortion,"Separa ligeiramente os canais de cor.",false,{step(Type::ChromaticAberration,7)});
        add("Falha digital",C::Distortion,"Desloca faixas horizontais de forma controlada.",false,{step(Type::Glitch,24)});
        add("Ondas",C::Distortion,"Aplica um deslocamento senoidal horizontal.",false,{step(Type::Wave,14,28)});
        add("Ondulação",C::Distortion,"Cria ondas concêntricas a partir do centro.",false,{step(Type::Ripple,22,26)});
        add("Redemoinho",C::Distortion,"Torciona a imagem ao redor do centro.",false,{step(Type::Twirl,52)});
        add("Olho de peixe",C::Distortion,"Aplica uma distorção radial de lente.",false,{step(Type::Fisheye,68)});
        // 81–86: perspectiva
        add("Perspectiva convergente",C::Perspective,"Afina a imagem em direção à parte superior.",false,{step(Type::Perspective,42,1)});
        add("Perspectiva divergente",C::Perspective,"Afina a imagem em direção à parte inferior.",false,{step(Type::Perspective,-42,1)});
        add("Inclinação vertical",C::Perspective,"Ajusta a projeção vertical da imagem.",false,{step(Type::Perspective,62,1)});
        add("Inclinação horizontal",C::Perspective,"Ajusta a projeção horizontal da imagem.",false,{step(Type::Perspective,62,0)});
        add("Perspectiva suave",C::Perspective,"Aplica uma correção leve de perspectiva.",false,{step(Type::Perspective,-22,0)});
        add("Projeção esférica",C::Perspective,"Dobra as bordas para simular uma superfície esférica.",false,{step(Type::Fisheye,94)});
        Q_ASSERT(list.size() == 86);
        return list;
    }();
    return presets;
}

const Preset *preset(int id)
{
    const QVector<Preset> &items = library();
    return id >= 0 && id < items.size() ? &items.at(id) : nullptr;
}

const char *categoryName(Category category)
{
    switch (category) {
    case Category::Color: return "Cor e tonalidade";
    case Category::Blur: return "Desfoque e foco";
    case Category::Artistic: return "Artísticos";
    case Category::Retro: return "Retrô";
    case Category::Painting: return "Pintura";
    case Category::Texture: return "Textura";
    case Category::Lighting: return "Iluminação";
    case Category::Distortion: return "Distorção";
    case Category::Perspective: return "Perspectiva";
    }
    return "Outros";
}

QImage applyPreset(const QImage &source, int id, int strength)
{
    const Preset *item = preset(id);
    if (!item || source.isNull())
        return source;
    const QImage original = normal(source);
    QImage filtered = original;
    for (const Step &entry : item->steps) {
        if (entry.type == Type::ColorBalance) {
            ColorBalanceSettings balance;
            balance.midtonesCyanRed = entry.a;
            balance.midtonesMagentaGreen = entry.b;
            balance.midtonesYellowBlue = qBound(-100, qRound(entry.c), 100);
            filtered = applyColorBalance(filtered, balance);
        } else {
            filtered = apply(filtered, entry.type, entry.a, entry.b,
                             entry.c, entry.from, entry.to);
        }
        if (filtered.isNull())
            return {};
    }
    const int amount = qBound(0, strength, 100);
    if (amount >= 100)
        return filtered;
    if (amount <= 0)
        return original;
    QImage blended = original.copy();
    for (int y = 0; y < blended.height(); ++y) {
        QRgb *out = reinterpret_cast<QRgb *>(blended.scanLine(y));
        const QRgb *effect = reinterpret_cast<const QRgb *>(filtered.constScanLine(y));
        for (int x = 0; x < blended.width(); ++x) {
            const QRgb base = out[x], changed = effect[x];
            auto mix = [amount](int a, int b) { return (a * (100 - amount) + b * amount + 50) / 100; };
            out[x] = qRgba(mix(qRed(base), qRed(changed)), mix(qGreen(base), qGreen(changed)),
                           mix(qBlue(base), qBlue(changed)), mix(qAlpha(base), qAlpha(changed)));
        }
    }
    return blended;
}

} // namespace Filters
