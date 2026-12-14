#include "ui/Icons.h"

#include <QDataStream>
#include <QFile>
#include <QGuiApplication>
#include <QImage>
#include <QPixmap>
#include <QVector>

namespace {

QByteArray bitmapImage(const QImage &source)
{
    const QImage image = source.convertToFormat(QImage::Format_ARGB32);
    const int width = image.width();
    const int height = image.height();
    const int maskStride = ((width + 31) / 32) * 4;
    const quint32 pixelBytes = quint32(width) * quint32(height) * 4;
    const quint32 maskBytes = quint32(maskStride) * quint32(height);

    QByteArray result;
    QDataStream out(&result, QIODevice::WriteOnly);
    out.setByteOrder(QDataStream::LittleEndian);

    // BITMAPINFOHEADER: altura dobrada porque o ICO armazena XOR + AND.
    out << quint32(40) << qint32(width) << qint32(height * 2)
        << quint16(1) << quint16(32) << quint32(0)
        << quint32(pixelBytes + maskBytes)
        << qint32(0) << qint32(0) << quint32(0) << quint32(0);

    // Plano XOR BGRA, de baixo para cima.
    for (int y = height - 1; y >= 0; --y) {
        for (int x = 0; x < width; ++x) {
            const QRgb pixel = image.pixel(x, y);
            out << quint8(qBlue(pixel)) << quint8(qGreen(pixel))
                << quint8(qRed(pixel)) << quint8(qAlpha(pixel));
        }
    }

    // Máscara AND alinhada em DWORD: 1 significa transparência.
    QByteArray mask(maskStride * height, char(0));
    for (int y = 0; y < height; ++y) {
        const int storedRow = height - 1 - y;
        for (int x = 0; x < width; ++x) {
            if (qAlpha(image.pixel(x, y)) >= 128)
                continue;
            const int byteIndex = storedRow * maskStride + x / 8;
            mask[byteIndex] = char(quint8(mask.at(byteIndex))
                                   | quint8(0x80 >> (x % 8)));
        }
    }
    out.writeRawData(mask.constData(), mask.size());
    return result;
}

}

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    if (argc != 2)
        return 2;

    const QIcon icon = Icons::applicationIcon();
    const QVector<int> sizes{16, 24, 32, 48, 64, 128, 256};
    QVector<QByteArray> images;
    images.reserve(sizes.size());

    for (int size : sizes) {
        const QPixmap pixmap = icon.pixmap(QSize(size, size));
        if (pixmap.isNull())
            return 3;
        images.append(bitmapImage(pixmap.toImage()));
    }

    QFile file(QString::fromLocal8Bit(argv[1]));
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return 4;

    QDataStream out(&file);
    out.setByteOrder(QDataStream::LittleEndian);
    out << quint16(0) << quint16(1) << quint16(sizes.size());

    quint32 offset = quint32(6 + 16 * sizes.size());
    for (int i = 0; i < sizes.size(); ++i) {
        const quint8 dimension = sizes.at(i) == 256 ? 0 : quint8(sizes.at(i));
        out << dimension << dimension << quint8(0) << quint8(0)
            << quint16(1) << quint16(32)
            << quint32(images.at(i).size()) << offset;
        offset += quint32(images.at(i).size());
    }

    for (const QByteArray &image : images)
        out.writeRawData(image.constData(), image.size());

    return out.status() == QDataStream::Ok ? 0 : 5;
}