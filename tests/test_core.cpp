#include "core/VectorLayer.h"
#include "core/SvgExport.h"
#include <QRegularExpression>
#include "core/Pages.h"
#include <QImageReader>
#include "core/Animation.h"
#include "core/Manga.h"
#include "core/Tile.h"
#include "core/AnimationExport.h"
#include "core/Gif.h"
#include "core/LayerObject.h"
#include "core/Liquify.h"
#include "core/Materials.h"
#include "core/Balloon.h"
#include <QLineF>
#include "core/Comic.h"
#include "core/DrawingRuler.h"
#include "core/AtomicFile.h"
#include "core/AutoSave.h"
#include <QtEndian>
#include "core/ProcessRecorder.h"
#include "core/Psd.h"
#include "core/Brush.h"
#include "core/BrushPreset.h"
#include "core/ColorPalette.h"
#include "core/ColorSampling.h"
#include "core/Document.h"
#include "core/FileIO.h"
#include "core/Filters.h"
#include "core/Smudge.h"
#include "core/SmartShape.h"
#include "core/FloodFill.h"

#include <algorithm>
#include <cmath>
#include <QBuffer>
#include <QDataStream>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <limits>
#include <QSettings>
#include <QProcess>
#include <QTemporaryDir>
#include <QtMath>
#include <QtTest>

class CoreTest : public QObject {
    Q_OBJECT
private slots:
    void filterLibraryHasEightySixWorkingPresets()
    {
        const QVector<Filters::Preset> &presets = Filters::library();
        QCOMPARE(presets.size(), 86);
        QSet<QString> names;
        QImage source(18, 14, QImage::Format_ARGB32_Premultiplied);
        for (int y = 0; y < source.height(); ++y) {
            for (int x = 0; x < source.width(); ++x) {
                source.setPixelColor(x, y, QColor(x * 14, y * 18,
                    (x * 17 + y * 9) % 256, 255));
            }
        }
        for (int id = 0; id < presets.size(); ++id) {
            const Filters::Preset &preset = presets.at(id);
            QCOMPARE(preset.id, id);
            QVERIFY(!QString::fromUtf8(preset.name).isEmpty());
            QVERIFY(!names.contains(QString::fromUtf8(preset.name)));
            names.insert(QString::fromUtf8(preset.name));
            const QImage result = Filters::applyPreset(source, id, 85);
            QVERIFY2(!result.isNull(), preset.name);
            QCOMPARE(result.size(), source.size());
        }
        QCOMPARE(names.size(), 86);
    }

    void extendedFiltersReturnValidImages()
    {
        QImage source(18, 14, QImage::Format_ARGB32_Premultiplied);
        source.fill(QColor(120, 80, 190, 255));
        const int first = int(Filters::Type::GrayLevels) + 1;
        const int last = int(Filters::Type::LensBlur);
        for (int value = first; value <= last; ++value) {
            const QImage result = Filters::apply(source,
                static_cast<Filters::Type>(value), 12, 35);
            QVERIFY2(!result.isNull(), qPrintable(QString::number(value)));
            QCOMPARE(result.size(), source.size());
        }
    }

    void glitchFilterDoesNotDarkenFlatColorAcrossAlphaChanges()
    {
        QImage source(64, 32, QImage::Format_ARGB32_Premultiplied);
        for (int y = 0; y < source.height(); ++y) {
            for (int x = 0; x < source.width(); ++x) {
                const int alpha = 72 + (x * 183 / (source.width() - 1));
                source.setPixelColor(x, y, QColor(180, 120, 210, alpha));
            }
        }

        const QImage result = Filters::apply(source, Filters::Type::Glitch, 24);
        QVERIFY(!result.isNull());
        QCOMPARE(result.size(), source.size());
        for (int y = 0; y < result.height(); ++y) {
            for (int x = 0; x < result.width(); ++x) {
                const QColor pixel = result.pixelColor(x, y);
                if (pixel.alpha() == 0)
                    continue;
                QVERIFY(qAbs(pixel.red() - 180) <= 2);
                QVERIFY(qAbs(pixel.green() - 120) <= 2);
                QVERIFY(qAbs(pixel.blue() - 210) <= 2);
            }
        }
    }

    void filterPresetsKeepPremultipliedAlphaValid()
    {
        QImage source(23, 17, QImage::Format_ARGB32_Premultiplied);
        source.fill(Qt::transparent);
        for (int y = 1; y < source.height() - 1; ++y) {
            for (int x = 1; x < source.width() - 1; ++x) {
                const int alpha = 24 + ((x * 13 + y * 17) % 232);
                source.setPixelColor(x, y, QColor((x * 29) % 256,
                    (y * 37) % 256, (x * 11 + y * 19) % 256, alpha));
            }
        }
        const QImage pristine = source.copy();
        const int strengths[] = {0, 37, 100};
        const QVector<Filters::Preset> &presets = Filters::library();

        for (const Filters::Preset &preset : presets) {
            for (int strength : strengths) {
                const QImage result = Filters::applyPreset(source, preset.id, strength);
                QVERIFY2(!result.isNull(), preset.name);
                QCOMPARE(result.size(), source.size());
                QCOMPARE(result.format(), QImage::Format_ARGB32_Premultiplied);

                for (int y = 0; y < result.height(); ++y) {
                    const QRgb *line = reinterpret_cast<const QRgb *>(result.constScanLine(y));
                    for (int x = 0; x < result.width(); ++x) {
                        const QRgb pixel = line[x];
                        QVERIFY2(qRed(pixel) <= qAlpha(pixel), preset.name);
                        QVERIFY2(qGreen(pixel) <= qAlpha(pixel), preset.name);
                        QVERIFY2(qBlue(pixel) <= qAlpha(pixel), preset.name);
                    }
                }
            }
        }

        for (int y = 0; y < source.height(); ++y) {
            for (int x = 0; x < source.width(); ++x)
                QCOMPARE(source.pixelColor(x, y), pristine.pixelColor(x, y));
        }
    }

    void averageColorSamplingWeightsAlphaAndClipsToImageBounds()
    {
        QImage image(3, 3, QImage::Format_ARGB32);
        image.fill(Qt::transparent);
        image.setPixelColor(1, 1, Qt::red);
        image.setPixelColor(0, 0, QColor(0, 255, 0, 0));
        QCOMPARE(sampleAverageColor(image, QPoint(1, 1), 1), QColor(Qt::red));
        QCOMPARE(sampleAverageColor(image, QPoint(1, 1), 3), QColor(Qt::red));
        QVERIFY(!sampleAverageColor(image, QPoint(-1, 1), 3).isValid());

        image.fill(Qt::black);
        image.setPixelColor(0, 0, Qt::red);
        image.setPixelColor(1, 0, Qt::green);
        image.setPixelColor(0, 1, Qt::blue);
        image.setPixelColor(1, 1, Qt::white);
        QCOMPARE(sampleAverageColor(image, QPoint(0, 0), 3), QColor(127, 127, 127));
        QCOMPARE(sampleAverageColor(image, QPoint(0, 0), 2), QColor(Qt::red));
    }

    void newDocumentHasTwoLayers()
    {
        Document doc;
        doc.reset(QSize(40, 30), Qt::white);
        QCOMPARE(doc.layerCount(), 2);
        QCOMPARE(doc.activeIndex(), 1);
        QCOMPARE(doc.composite().pixelColor(0, 0), QColor(Qt::white));
        QVERIFY(doc.undoStack()->isClean());
    }

    void soloModeIsTemporaryAndFollowsTheActiveLayer()
    {
        Document doc;
        doc.reset(QSize(8, 8), Qt::transparent);

        QImage red(8, 8, QImage::Format_ARGB32_Premultiplied);
        red.fill(Qt::red);
        QImage blue(8, 8, QImage::Format_ARGB32_Premultiplied);
        blue.fill(Qt::blue);
        doc.replacePixels(0, doc.rect(), red, QStringLiteral("Camada vermelha"));
        doc.replacePixels(1, doc.rect(), blue, QStringLiteral("Camada azul"));
        doc.setActiveIndex(0);

        const QImage normalComposite = doc.composite();
        QCOMPARE(normalComposite.pixelColor(3, 3), QColor(Qt::blue));
        const int undoCount = doc.undoStack()->count();
        const bool firstVisibility = doc.layer(0).visible;
        const bool secondVisibility = doc.layer(1).visible;

        doc.setSoloMode(true);
        QVERIFY(doc.soloMode());
        QVERIFY(doc.isLayerShown(0));
        QVERIFY(!doc.isLayerShown(1));
        QCOMPARE(doc.composite().pixelColor(3, 3), QColor(Qt::red));
        QCOMPARE(doc.layer(0).visible, firstVisibility);
        QCOMPARE(doc.layer(1).visible, secondVisibility);
        QCOMPARE(doc.undoStack()->count(), undoCount);

        doc.setActiveIndex(1);
        QCOMPARE(doc.composite().pixelColor(3, 3), QColor(Qt::blue));
        QVERIFY(doc.soloMode());
        QCOMPARE(doc.undoStack()->count(), undoCount);

        doc.setSoloMode(false);
        QVERIFY(!doc.soloMode());
        QCOMPARE(doc.composite(), normalComposite);
        QCOMPARE(doc.layer(0).visible, firstVisibility);
        QCOMPARE(doc.layer(1).visible, secondVisibility);
        QCOMPARE(doc.undoStack()->count(), undoCount);

        doc.setSoloMode(true);
        doc.reset(QSize(4, 4), Qt::white);
        QVERIFY(!doc.soloMode());

        doc.setSoloMode(true);
        doc.setLayerVisible(doc.activeIndex(), false);
        QVERIFY(!doc.soloMode());
    }

    void layerOperationsAreUndoable()
    {
        Document doc;
        doc.addLayer();
        QCOMPARE(doc.layerCount(), 3);
        doc.removeLayer();
        QCOMPARE(doc.layerCount(), 2);
        doc.undoStack()->undo();
        doc.undoStack()->undo();
        QCOMPARE(doc.layerCount(), 2);
        QCOMPARE(doc.activeIndex(), 1);
        QVERIFY(doc.undoStack()->isClean());
    }

    void undoHistoryRetainsRecentLayerMetadataCommands()
    {
        Document document;
        document.reset(QSize(8, 8), Qt::white);
        document.setUndoHistoryBudget(4096);

        document.renameLayer(1, QStringLiteral("Rascunho"));
        document.renameLayer(1, QStringLiteral("Lineart"));
        document.renameLayer(1, QStringLiteral("Final"));

        QCOMPARE(document.layer(1).name, QStringLiteral("Final"));
        QVERIFY(document.undoStack()->count() < 3);
        QVERIFY(document.undoStack()->count() > 0);

        document.undoStack()->undo();
        QCOMPARE(document.layer(1).name, QStringLiteral("Lineart"));
        QVERIFY(!document.undoStack()->isClean());
    }

    void undoHistoryHonorsMemoryBudgetAndKeepsLatestEditUndoable()
    {
        Document document;
        document.reset(QSize(8, 8), Qt::white);
        document.setUndoHistoryBudget(1024);
        QCOMPARE(document.undoHistoryBudget(), quint64(1024));

        QImage red = Document::blankImage(QSize(8, 8));
        red.fill(Qt::red);
        document.replacePixels(1, document.rect(), red, QStringLiteral("Pintura vermelha"));
        QCOMPARE(document.composite().pixelColor(3, 3), QColor(Qt::red));
        QCOMPARE(document.undoStack()->count(), 1);

        QImage blue = Document::blankImage(QSize(8, 8));
        blue.fill(Qt::blue);
        document.replacePixels(1, document.rect(), blue, QStringLiteral("Pintura azul"));
        QCOMPARE(document.composite().pixelColor(3, 3), QColor(Qt::blue));

        // O orçamento conserva a edição mais recente e descarta a mais antiga.
        QCOMPARE(document.undoStack()->count(), 1);
        QVERIFY(!document.undoStack()->isClean());
        document.undoStack()->undo();
        QCOMPARE(document.composite().pixelColor(3, 3), QColor(Qt::red));

        // O estado anterior à edição retida não é o ponto salvo original:
        // desfazer não pode marcar o desenho como salvo depois do corte do histórico.
        QVERIFY(!document.undoStack()->isClean());
        document.undoStack()->redo();
        QCOMPARE(document.composite().pixelColor(3, 3), QColor(Qt::blue));
        QVERIFY(!document.undoStack()->isClean());
    }

    void oversizedCanvasIsRejectedWithoutLosingCurrentDocument()
    {
        Document doc;
        doc.reset(QSize(40, 30), Qt::white);
        doc.reset(QSize(8192, 8192), Qt::black);

        QCOMPARE(doc.size(), QSize(40, 30));
        QCOMPARE(doc.layerCount(), 2);
        QCOMPARE(doc.composite().pixelColor(0, 0), QColor(Qt::white));
    }

    void loadRejectsUnsupportedLayerPixelFormatWithoutReplacingDocument()
    {
        Document document;
        document.reset(QSize(12, 10), Qt::white);
        const QImage original = document.composite();
        const QSize originalSize = document.size();
        const int originalLayers = document.layerCount();

        Layer incompatible;
        incompatible.name = QStringLiteral("Formato 64 bits");
        incompatible.image = QImage(12, 10, QImage::Format_RGBA64_Premultiplied);
        QVERIFY(!incompatible.image.isNull());
        incompatible.image.fill(Qt::green);
        QCOMPARE(incompatible.image.depth(), 64);

        document.load(QSize(12, 10), {incompatible});

        QCOMPARE(document.size(), originalSize);
        QCOMPARE(document.layerCount(), originalLayers);
        QCOMPARE(document.composite(), original);
        QVERIFY(document.undoStack()->isClean());
    }

    void cropResizesAllLayersAndUndoRestoresDocument()
    {
        Document doc;
        doc.reset(QSize(10, 8), Qt::white);
        doc.addLayer();

        QImage pixels = Document::blankImage(QSize(10, 8));
        pixels.setPixelColor(4, 3, Qt::red);
        doc.replacePixels(2, doc.rect(), pixels, QStringLiteral("Pixel vermelho"));
        doc.setLayerOpacity(2, 0.6);
        doc.setActiveIndex(2);

        QVERIFY(doc.cropToRect(QRect(2, 1, 5, 4)));
        QCOMPARE(doc.size(), QSize(5, 4));
        QCOMPARE(doc.layerCount(), 3);
        QCOMPARE(doc.activeIndex(), 2);
        QCOMPARE(doc.layer(2).image.pixelColor(2, 2), QColor(Qt::red));
        QCOMPARE(doc.layer(0).image.pixelColor(0, 0), QColor(Qt::white));
        QCOMPARE(doc.layer(2).opacity, 0.6);

        doc.undoStack()->undo();
        QCOMPARE(doc.size(), QSize(10, 8));
        QCOMPARE(doc.layer(2).image.pixelColor(4, 3), QColor(Qt::red));
        QCOMPARE(doc.layer(2).opacity, 0.6);

        doc.undoStack()->redo();
        QCOMPARE(doc.size(), QSize(5, 4));
        QCOMPARE(doc.layer(2).image.pixelColor(2, 2), QColor(Qt::red));
    }

    void trimCanvasExpandsOutsideOriginalBoundsAndUndoRestoresMasks()
    {
        Document doc;
        const QSize originalSize(6, 4);
        Layer background;
        background.name = QStringLiteral("Fundo");
        background.image = Document::blankImage(originalSize);
        background.image.fill(Qt::transparent);

        Layer foreground;
        foreground.name = QStringLiteral("Arte");
        foreground.image = Document::blankImage(originalSize);
        foreground.image.setPixelColor(2, 1, Qt::red);
        foreground.mask = Document::blankImage(originalSize);
        foreground.mask.fill(Qt::white);
        foreground.mask.setPixelColor(2, 1, QColor(128, 128, 128, 255));
        doc.load(originalSize, {background, foreground});

        const QImage originalImage = doc.layer(1).image;
        const QImage originalMask = doc.layer(1).mask;
        QVERIFY(doc.trimCanvas(QRect(-2, -1, 10, 7), 0.0));
        QCOMPARE(doc.size(), QSize(10, 7));
        QCOMPARE(doc.layer(1).image.pixelColor(4, 2), QColor(Qt::red));
        QCOMPARE(doc.layer(1).image.pixelColor(0, 0).alpha(), 0);
        QCOMPARE(doc.layer(1).mask.pixelColor(4, 2), QColor(128, 128, 128, 255));
        QCOMPARE(doc.layer(1).mask.pixelColor(0, 0).alpha(), 0);

        doc.undoStack()->undo();
        QCOMPARE(doc.size(), originalSize);
        QCOMPARE(doc.layer(1).image, originalImage);
        QCOMPARE(doc.layer(1).mask, originalMask);

        doc.undoStack()->redo();
        QCOMPARE(doc.size(), QSize(10, 7));
        QCOMPARE(doc.layer(1).image.pixelColor(4, 2), QColor(Qt::red));
    }

    void trimCanvasRotatesEveryLayerAndMask()
    {
        Document doc;
        const QSize size(5, 5);
        Layer background;
        background.name = QStringLiteral("Fundo");
        background.image = Document::blankImage(size);
        Layer foreground;
        foreground.name = QStringLiteral("Arte");
        foreground.image = Document::blankImage(size);
        foreground.image.setPixelColor(1, 1, Qt::red);
        foreground.image.setPixelColor(3, 2, Qt::green);
        foreground.mask = Document::blankImage(size);
        foreground.mask.fill(Qt::white);
        foreground.mask.setPixelColor(1, 1, Qt::black);
        doc.load(size, {background, foreground});

        QVERIFY(doc.trimCanvas(QRect(0, 0, 5, 5), 90.0));
        QCOMPARE(doc.size(), size);
        QCOMPARE(doc.layer(1).image.pixelColor(1, 3), QColor(Qt::red));
        QCOMPARE(doc.layer(1).image.pixelColor(2, 1), QColor(Qt::green));
        QCOMPARE(doc.layer(1).mask.pixelColor(1, 3), QColor(Qt::black));

        doc.undoStack()->undo();
        QCOMPARE(doc.layer(1).image.pixelColor(1, 1), QColor(Qt::red));
        QCOMPARE(doc.layer(1).mask.pixelColor(1, 1), QColor(Qt::black));
    }

    void invalidTrimDoesNotChangeDocument()
    {
        Document doc;
        doc.reset(QSize(10, 8), Qt::white);
        const int steps = doc.undoStack()->count();
        QVERIFY(!doc.trimCanvas(QRect(0, 0, 0, 8), 0.0));
        QVERIFY(!doc.trimCanvas(QRect(0, 0, 10, 8),
                                std::numeric_limits<qreal>::quiet_NaN()));
        QVERIFY(!doc.trimCanvas(QRect(0, 0, Document::MaxSide + 1, 8), 0.0));
        QCOMPARE(doc.size(), QSize(10, 8));
        QCOMPARE(doc.undoStack()->count(), steps);
    }

    void invalidCropDoesNotChangeDocument()
    {
        Document doc;
        doc.reset(QSize(10, 8), Qt::white);
        const int steps = doc.undoStack()->count();
        QVERIFY(!doc.cropToRect(QRect(-1, 0, 5, 5)));
        QVERIFY(!doc.cropToRect(doc.rect()));
        QCOMPARE(doc.size(), QSize(10, 8));
        QCOMPARE(doc.undoStack()->count(), steps);
    }

    void opacityDragIsOneUndoStep()
    {
        Document doc;
        doc.setLayerOpacity(1, 0.8);
        doc.setLayerOpacity(1, 0.5);
        QCOMPARE(doc.undoStack()->count(), 1);
        doc.undoStack()->undo();
        QCOMPARE(doc.layer(1).opacity, 1.0);
    }

    void mergeKeepsAppearance()
    {
        Document doc;
        doc.reset(QSize(8, 8), Qt::white);
        QImage red(8, 8, QImage::Format_ARGB32_Premultiplied);
        red.fill(Qt::red);
        doc.replacePixels(1, doc.rect(), red, "vermelho");
        doc.setLayerOpacity(1, 0.5);
        const QImage before = doc.composite();
        doc.mergeDown();
        QCOMPARE(doc.layerCount(), 1);
        QCOMPARE(doc.composite(), before);
    }

    void strokeOpacityDoesNotAccumulate()
    {
        BrushSettings s;
        s.size = 10;
        s.hardness = 1;
        Stroke stroke(QSize(50, 50), s, Qt::black);
        stroke.addPoint(QPointF(10, 25), 1);
        stroke.addPoint(QPointF(40, 25), 1);
        stroke.addPoint(QPointF(10, 25), 1);
        QCOMPARE(stroke.buffer().pixelColor(25, 25).alpha(), 255);
        QCOMPARE(stroke.buffer().pixelColor(25, 45).alpha(), 0);
        QVERIFY(stroke.bounds().contains(QPoint(40, 25)));
    }

    void strokeRejectsNonFiniteCoordinatesAndPreservesLastValidPressure()
    {
        BrushSettings settings;
        settings.size = 8.0;
        settings.hardness = 1.0;
        settings.pressureSize = true;
        settings.pressureSizeMinimum = 10.0;

        const qreal nan = std::numeric_limits<qreal>::quiet_NaN();
        Stroke actual(QSize(64, 48), settings, Qt::black);
        Stroke expected(QSize(64, 48), settings, Qt::black);

        actual.addPoint(QPointF(8.0, 20.0), 0.8);
        expected.addPoint(QPointF(8.0, 20.0), 0.8);
        const QImage beforeInvalidCoordinate = actual.buffer();
        const QRect boundsBeforeInvalidCoordinate = actual.bounds();

        actual.addPoint(QPointF(nan, 24.0), 0.2);
        QCOMPARE(actual.buffer(), beforeInvalidCoordinate);
        QCOMPARE(actual.bounds(), boundsBeforeInvalidCoordinate);

        actual.addPoint(QPointF(24.0, 20.0), nan);
        expected.addPoint(QPointF(24.0, 20.0), 0.8);

        actual.addPoint(QPointF(48.0, 20.0), 0.4);
        expected.addPoint(QPointF(48.0, 20.0), 0.4);

        QCOMPARE(actual.buffer(), expected.buffer());
        QCOMPARE(actual.bounds(), expected.bounds());
    }

    void strokeRejectsExtremeFiniteCoordinatesWithoutCorruptingTheNextSegment()
    {
        BrushSettings settings;
        settings.size = 8.0;
        settings.hardness = 1.0;

        Stroke actual(QSize(64, 48), settings, Qt::black);
        Stroke expected(QSize(64, 48), settings, Qt::black);
        actual.addPoint(QPointF(8.0, 20.0), 0.8);
        expected.addPoint(QPointF(8.0, 20.0), 0.8);

        const QImage beforeRejectedPoints = actual.buffer();
        const qreal extreme = std::numeric_limits<qreal>::max();
        QVERIFY(actual.addPoint(QPointF(extreme, 20.0), 0.2).isEmpty());
        QVERIFY(actual.addPoint(QPointF(20.0, -extreme), 0.2).isEmpty());
        QCOMPARE(actual.buffer(), beforeRejectedPoints);

        actual.addPoint(QPointF(48.0, 20.0), 0.4);
        expected.addPoint(QPointF(48.0, 20.0), 0.4);
        QCOMPARE(actual.buffer(), expected.buffer());
        QCOMPARE(actual.bounds(), expected.bounds());
    }

    void longStrokeKeepsContinuousCoverageWithManySmallStamps()
    {
        BrushSettings settings;
        settings.size = 1.0;
        settings.spacing = 5.0;
        settings.hardness = 1.0;
        settings.pressureSize = false;
        settings.antialias = false;

        // QPainter rasteriza em centros de pixel (n + 0.5). Um carimbo de
        // 1 px centrado em coordenadas inteiras fica sobre a borda da grade.
        Stroke sparse(QSize(4020, 48), settings, Qt::black);
        sparse.addPoint(QPointF(10.5, 24.5), 1.0);
        sparse.addPoint(QPointF(4010.5, 24.5), 1.0);

        Stroke dense(QSize(4020, 48), settings, Qt::black);
        for (int i = 0; i <= 100; ++i) {
            const qreal x = 10.5 + 40.0 * i;
            dense.addPoint(QPointF(x, 24.5), 1.0);
        }

        QCOMPARE(sparse.buffer(), dense.buffer());
        for (int x = 10; x <= 4010; ++x) {
            QVERIFY2(sparse.buffer().pixelColor(x, 24).alpha() > 0,
                     qPrintable(QStringLiteral("Long stroke gap at x=%1").arg(x)));
        }
    }

    void customBrushTipSpacingUsesItsProjectedFootprint()
    {
        BrushSettings settings;
        settings.size = 32.0;
        settings.spacing = 50.0;
        settings.hardness = 1.0;
        settings.pressureSize = false;
        settings.antialias = false;
        settings.customTip = QImage(32, 32, QImage::Format_ARGB32_Premultiplied);
        settings.customTip.fill(Qt::transparent);
        for (int y = 0; y < settings.customTip.height(); ++y) {
            settings.customTip.setPixelColor(15, y, Qt::white);
            settings.customTip.setPixelColor(16, y, Qt::white);
        }

        Stroke horizontal(QSize(144, 48), settings, Qt::black);
        horizontal.addPoint(QPointF(10.0, 24.0), 1.0);
        horizontal.addPoint(QPointF(134.0, 24.0), 1.0);

        for (int x = 14; x <= 130; ++x)
            QVERIFY2(horizontal.buffer().pixelColor(x, 24).alpha() > 0,
                     qPrintable(QStringLiteral("Custom tip gap at x=%1").arg(x)));
    }

    void texturedCustomTipStrokeMatchesAcrossInputEventDensities()
    {
        BrushSettings settings;
        settings.size = 24.0;
        settings.spacing = 20.0;
        settings.hardness = 1.0;
        settings.pressureSize = false;
        settings.antialias = false;
        settings.textureIntensity = 55.0;
        settings.customTip = QImage(24, 24, QImage::Format_ARGB32_Premultiplied);
        settings.customTip.fill(Qt::transparent);
        for (int y = 2; y < 22; ++y) {
            for (int x = 4; x < 20; ++x)
                settings.customTip.setPixelColor(x, y, Qt::white);
        }
        settings.customTexture = QImage(8, 8, QImage::Format_Grayscale8);
        QVERIFY(!settings.customTexture.isNull());
        for (int y = 0; y < settings.customTexture.height(); ++y) {
            uchar *row = settings.customTexture.scanLine(y);
            for (int x = 0; x < settings.customTexture.width(); ++x)
                row[x] = static_cast<uchar>((x * 31 + y * 17) % 256);
        }

        const QSize canvas(520, 64);
        Stroke sparse(canvas, settings, Qt::black);
        sparse.addPoint(QPointF(20.5, 32.5), 1.0);
        sparse.addPoint(QPointF(500.5, 32.5), 1.0);
        sparse.finish();

        Stroke dense(canvas, settings, Qt::black);
        for (int i = 0; i <= 48; ++i)
            dense.addPoint(QPointF(20.5 + 10.0 * i, 32.5), 1.0);
        dense.finish();

        QCOMPARE(sparse.buffer(), dense.buffer());
        QCOMPARE(sparse.bounds(), dense.bounds());
        QVERIFY(!sparse.bounds().isEmpty());
        QVERIFY(sparse.buffer().pixelColor(250, 32).alpha() > 0);
    }

    void pressureSensitiveSpacingPreventsGapsInThinStrokes()
    {
        BrushSettings settings;
        settings.size = 80.0;
        settings.spacing = 20.0;
        settings.hardness = 1.0;
        settings.pressureSize = true;
        settings.pressureSizeMinimum = 5.0;
        settings.pressureCurve = PressureCurve::Linear;
        settings.antialias = false;

        Stroke stroke(QSize(200, 40), settings, Qt::black);
        stroke.addPoint(QPointF(10.0, 20.0), 0.1);
        stroke.addPoint(QPointF(190.0, 20.0), 0.1);

        for (int x = 16; x <= 184; ++x)
            QVERIFY2(stroke.buffer().pixelColor(x, 20).alpha() > 0,
                     qPrintable(QStringLiteral("Gap at x=%1").arg(x)));
    }

    void pressureDrivenSpacingIsIndependentOfInputEventDensity()
    {
        BrushSettings settings;
        settings.size = 80.0;
        settings.spacing = 20.0;
        settings.hardness = 1.0;
        settings.pressureSize = true;
        settings.pressureSizeMinimum = 5.0;
        settings.antialias = false;

        const PressureCurve curves[] = {
            PressureCurve::Linear,
            PressureCurve::Sensitive,
            PressureCurve::Firm,
            PressureCurve::S
        };
        for (const PressureCurve curve : curves) {
            settings.pressureCurve = curve;
            Stroke sparse(QSize(220, 64), settings, Qt::black);
            sparse.addPoint(QPointF(15.0, 32.0), 0.08);
            sparse.addPoint(QPointF(205.0, 32.0), 0.96);

            Stroke dense(QSize(220, 64), settings, Qt::black);
            for (int i = 0; i <= 64; ++i) {
                const qreal progress = i / 64.0;
                dense.addPoint(QPointF(15.0 + 190.0 * progress, 32.0),
                               0.08 + 0.88 * progress);
            }

            QVERIFY2(sparse.buffer() == dense.buffer(),
                     "Pressure-dependent spacing changed with event density.");
            QCOMPARE(sparse.bounds(), dense.bounds());
        }
    }

    void brushPressureSamplingIsIndependentOfInputEventDensity()
    {
        BrushSettings settings;
        settings.size = 28.0;
        settings.spacing = 33.0;
        settings.hardness = 1.0;
        settings.pressureSize = true;
        settings.pressureSizeMinimum = 20.0;
        settings.antialias = false;

        Stroke sparse(QSize(200, 52), settings, Qt::black);
        sparse.addPoint(QPointF(15.0, 26.0), 0.2);
        sparse.addPoint(QPointF(185.0, 26.0), 1.0);

        Stroke dense(QSize(200, 52), settings, Qt::black);
        for (int i = 0; i <= 32; ++i) {
            const qreal progress = i / 32.0;
            dense.addPoint(QPointF(15.0 + 170.0 * progress, 26.0),
                           0.2 + 0.8 * progress);
        }

        QCOMPARE(sparse.buffer(), dense.buffer());
        QCOMPARE(sparse.bounds(), dense.bounds());
    }

    void mirrorPaintsBothSides()
    {
        BrushSettings s;
        s.mirror = true;
        Stroke stroke(QSize(100, 40), s, Qt::black);
        stroke.addPoint(QPointF(20, 20), 1);
        QVERIFY(stroke.buffer().pixelColor(80, 20).alpha() > 0);
    }

    void symmetrySupportsCustomOriginRotatedAxesAnd32Repeats()
    {
        BrushSettings mirror;
        mirror.size = 4;
        mirror.pressureSize = false;
        mirror.mirror = true;
        mirror.symmetryCenter = QPointF(0.25, 0.25);
        mirror.symmetryAngle = 90.0;
        Stroke rotated(QSize(200, 200), mirror, Qt::black);
        rotated.addPoint(QPointF(80, 90), 1.0);
        QVERIFY(rotated.buffer().pixelColor(80, 10).alpha() > 0);
        QCOMPARE(rotated.buffer().pixelColor(20, 90).alpha(), 0);

        BrushSettings radial;
        radial.radial = 32;
        const QVector<QPointF> copies = symmetryPoints(
            QPointF(200, 150), QSize(300, 300), radial);
        QCOMPARE(copies.size(), 32);
        const QPointF center(150, 150);
        for (const QPointF &copy : copies)
            QVERIFY(qAbs(QLineF(center, copy).length() - 50.0) < 0.01);

        // Combina os dois eixos em um ângulo arbitrário e origem fora do centro.
        BrushSettings angled;
        angled.mirror = true;
        angled.mirrorVertical = true;
        angled.symmetryCenter = QPointF(0.3, 0.6);
        angled.symmetryAngle = 37.0;
        const QSize canvas(200, 160);
        const QPointF point(120, 80);
        const QPointF origin(canvas.width() * angled.symmetryCenter.x(),
                             canvas.height() * angled.symmetryCenter.y());
        const auto reflected = [&origin](const QPointF &value, qreal degrees) {
            const qreal radians = qDegreesToRadians(degrees);
            const QPointF axis(std::cos(radians), std::sin(radians));
            const QPointF delta = value - origin;
            return origin + axis * (2.0 * QPointF::dotProduct(delta, axis)) - delta;
        };
        const QVector<QPointF> angledCopies = symmetryPoints(point, canvas, angled);
        QCOMPARE(angledCopies.size(), 4);
        const QPointF acrossHorizontal = reflected(point, 127.0);
        const QPointF acrossVertical = reflected(point, 37.0);
        const auto containsPoint = [&angledCopies](const QPointF &expected) {
            for (const QPointF &actual : angledCopies) {
                if (QLineF(actual, expected).length() < 0.001)
                    return true;
            }
            return false;
        };
        QVERIFY(containsPoint(acrossHorizontal));
        QVERIFY(containsPoint(acrossVertical));
        QVERIFY(containsPoint(reflected(acrossHorizontal, 37.0)));
    }

    void brushTipPathUsesTheSelectedGeometry()
    {
        const QPainterPath round = brushTipPath(BrushTipShape::Round, 12);
        const QPainterPath square = brushTipPath(BrushTipShape::Square, 12);
        const QPainterPath diamond = brushTipPath(BrushTipShape::Diamond, 12);

        QVERIFY(round.contains(QPointF(0, 5)));
        QVERIFY(!round.contains(QPointF(5, 5)));
        QVERIFY(square.contains(QPointF(5, 5)));
        QVERIFY(diamond.contains(QPointF(0, 5)));
        QVERIFY(!diamond.contains(QPointF(5, 5)));
        QCOMPARE(round.boundingRect(), QRectF(-6, -6, 12, 12));
        QCOMPARE(square.boundingRect(), QRectF(-6, -6, 12, 12));
        QCOMPARE(diamond.boundingRect(), QRectF(-6, -6, 12, 12));
    }

    void squareTipFillsItsCorners()
    {
        BrushSettings settings;
        settings.size = 12;
        settings.hardness = 1.0;
        settings.antialias = false;
        settings.tipShape = BrushTipShape::Square;

        Stroke stroke(QSize(40, 40), settings, Qt::black);
        stroke.addPoint(QPointF(20, 20), 1);
        QVERIFY(stroke.buffer().pixelColor(15, 15).alpha() > 0);
        QCOMPARE(stroke.buffer().pixelColor(12, 12).alpha(), 0);
    }

    void diamondTipHasDiamondSilhouette()
    {
        BrushSettings settings;
        settings.size = 12;
        settings.hardness = 1.0;
        settings.antialias = false;
        settings.tipShape = BrushTipShape::Diamond;

        Stroke stroke(QSize(40, 40), settings, Qt::black);
        stroke.addPoint(QPointF(20, 20), 1);
        QVERIFY(stroke.buffer().pixelColor(20, 15).alpha() > 0);
        QCOMPARE(stroke.buffer().pixelColor(15, 15).alpha(), 0);
    }

    void customPngBrushTipUsesItsAlphaMask()
    {
        QImage mask(5, 5, QImage::Format_ARGB32);
        mask.fill(Qt::transparent);
        for (int y = 0; y < 5; ++y) {
            mask.setPixelColor(2, y, QColor(255, 255, 255, 255));
            mask.setPixelColor(y, 2, QColor(255, 255, 255, 255));
        }

        BrushSettings settings;
        settings.size = 20;
        settings.pressureSize = false;
        settings.antialias = false;
        settings.customTip = mask;
        Stroke stroke(QSize(50, 50), settings, Qt::red);
        stroke.addPoint(QPointF(25, 25), 1.0);

        QVERIFY(stroke.buffer().pixelColor(25, 25).alpha() > 0);
        QVERIFY(stroke.buffer().pixelColor(25, 17).alpha() > 0);
        QCOMPARE(stroke.buffer().pixelColor(17, 17).alpha(), 0);
        QCOMPARE(stroke.buffer().pixelColor(25, 25).red(), 255);
        QCOMPARE(stroke.buffer().pixelColor(25, 25).green(), 0);
    }

    void scatteredBrushCreatesDeterministicWiderCoverage()
    {
        BrushSettings normal;
        normal.size = 8;
        normal.hardness = 1.0;
        normal.pressureSize = false;
        normal.antialias = false;

        BrushSettings spread = normal;
        spread.scatterAmount = 100.0;
        spread.scatterCount = 8;

        Stroke normalStroke(QSize(80, 80), normal, Qt::black);
        Stroke firstSpread(QSize(80, 80), spread, Qt::black);
        Stroke secondSpread(QSize(80, 80), spread, Qt::black);
        normalStroke.addPoint(QPointF(40, 40), 1.0);
        firstSpread.addPoint(QPointF(40, 40), 1.0);
        secondSpread.addPoint(QPointF(40, 40), 1.0);
        firstSpread.addPoint(QPointF(56, 42), 1.0);
        secondSpread.addPoint(QPointF(56, 42), 1.0);

        QVERIFY(firstSpread.buffer() == secondSpread.buffer());

        BrushSettings noScatterMany = normal;
        noScatterMany.scatterCount = 12;
        Stroke noScatterStroke(QSize(80, 80), noScatterMany, Qt::black);
        noScatterStroke.addPoint(QPointF(40, 40), 1.0);
        QVERIFY(noScatterStroke.buffer() == normalStroke.buffer());
        QVERIFY(firstSpread.buffer().pixelColor(40, 40).alpha() > 0);

        int normalPixels = 0;
        int spreadPixels = 0;
        for (int y = 0; y < 80; ++y) {
            for (int x = 0; x < 80; ++x) {
                normalPixels += normalStroke.buffer().pixelColor(x, y).alpha() > 0;
                spreadPixels += firstSpread.buffer().pixelColor(x, y).alpha() > 0;
            }
        }
        QVERIFY(spreadPixels > normalPixels * 2);
        QVERIFY(firstSpread.bounds().width() > normalStroke.bounds().width());
    }

    void customBrushMasksCanBeEditedWithoutLosingAlphaOrGrayscale()
    {
        QImage padded(8, 6, QImage::Format_ARGB32);
        padded.fill(Qt::transparent);
        padded.setPixelColor(2, 1, QColor(40, 80, 120, 255));
        padded.setPixelColor(5, 4, QColor(40, 80, 120, 128));

        const QImage cropped = cropBrushTipTransparentMargins(padded);
        QCOMPARE(cropped.size(), QSize(4, 4));
        QCOMPARE(cropped.pixelColor(0, 0).alpha(), 255);
        QCOMPARE(cropped.pixelColor(3, 3).alpha(), 128);
        QVERIFY(cropBrushTipTransparentMargins(QImage()).isNull());

        QImage alphaMask(3, 1, QImage::Format_ARGB32);
        alphaMask.setPixelColor(0, 0, QColor(255, 255, 255, 0));
        alphaMask.setPixelColor(1, 0, QColor(255, 255, 255, 128));
        alphaMask.setPixelColor(2, 0, QColor(255, 255, 255, 255));
        const QImage invertedTip = invertBrushTipAlphaMask(alphaMask);
        QVERIFY(!invertedTip.isNull());
        QCOMPARE(invertedTip.pixelColor(0, 0).alpha(), 255);
        QCOMPARE(invertedTip.pixelColor(1, 0).alpha(), 127);
        QCOMPARE(invertedTip.pixelColor(2, 0).alpha(), 0);
        QVERIFY(invertBrushTipAlphaMask(QImage()).isNull());

        QImage texture(3, 1, QImage::Format_Grayscale8);
        uchar *row = texture.scanLine(0);
        row[0] = 0;
        row[1] = 96;
        row[2] = 255;
        const QImage invertedTexture = invertBrushTextureMask(texture);
        QVERIFY(!invertedTexture.isNull());
        QVERIFY(invertedTexture.format() == QImage::Format_Grayscale8);
        QCOMPARE(int(invertedTexture.constScanLine(0)[0]), 255);
        QCOMPARE(int(invertedTexture.constScanLine(0)[1]), 159);
        QCOMPARE(int(invertedTexture.constScanLine(0)[2]), 0);
        QVERIFY(invertBrushTextureMask(QImage()).isNull());
    }

    void brushTextureMasksAreAvailableForEveryPattern()
    {
        const BrushTexturePattern patterns[] = {
            BrushTexturePattern::Paper,
            BrushTexturePattern::Canvas,
            BrushTexturePattern::Grain,
            BrushTexturePattern::Dots
        };
        for (BrushTexturePattern pattern : patterns) {
            const QImage mask = brushTextureMask(pattern);
            QCOMPARE(mask.size(), QSize(32, 32));
            QVERIFY(mask.format() == QImage::Format_Grayscale8);
            int minValue = 255;
            int maxValue = 0;
            for (int y = 0; y < mask.height(); ++y) {
                const uchar *row = mask.constScanLine(y);
                for (int x = 0; x < mask.width(); ++x) {
                    minValue = qMin(minValue, int(row[x]));
                    maxValue = qMax(maxValue, int(row[x]));
                }
            }
            QVERIFY(minValue < maxValue);
        }
        QVERIFY(brushTextureMask(BrushTexturePattern::None).isNull());
    }

    void brushTextureScaleAdjustsTileDimensionsAndClamps()
    {
        const QImage source = brushTextureMask(BrushTexturePattern::Canvas);
        QCOMPARE(source.size(), QSize(32, 32));
        QCOMPARE(scaleBrushTextureMask(source, 50).size(), QSize(16, 16));
        QCOMPARE(scaleBrushTextureMask(source, 200).size(), QSize(64, 64));
        QCOMPARE(scaleBrushTextureMask(source, 100).size(), source.size());
        QCOMPARE(scaleBrushTextureMask(source, 1000).size(), QSize(128, 128));
        QVERIFY(scaleBrushTextureMask(QImage(), 100).isNull());
    }

    void legacyBrushPresetDefaultsTextureScaleToOneHundred()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QSettings settings(dir.filePath(QStringLiteral("legacy-presets.ini")),
                           QSettings::IniFormat);
        QVariantMap legacy;
        legacy.insert(QStringLiteral("name"), QStringLiteral("Pincel antigo"));
        legacy.insert(QStringLiteral("category"), QStringLiteral("Personalizados"));
        legacy.insert(QStringLiteral("size"), 18.0);
        settings.setValue(QStringLiteral("brushPresets/custom"), QVariantList{legacy});
        settings.sync();

        BrushPresetStore store(settings);
        bool found = false;
        qreal textureScale = 0.0;
        PressureCurve pressureCurve = PressureCurve::S;
        for (const BrushPreset &preset : store.presets()) {
            if (preset.name == QStringLiteral("Pincel antigo")) {
                found = true;
                textureScale = preset.settings.textureScale;
                pressureCurve = preset.settings.pressureCurve;
                break;
            }
        }
        QVERIFY(found);
        QCOMPARE(textureScale, qreal(100));
        QCOMPARE(pressureCurve, PressureCurve::Linear);
        QCOMPARE(store.presets().last().settings.pressureSizeMinimum, qreal(5));
        QCOMPARE(store.presets().last().settings.pressureOpacityMinimum, qreal(0));
        QVERIFY(!store.presets().last().settings.pressureHardness);
        QCOMPARE(store.presets().last().settings.pressureHardnessMinimum, qreal(0));
        QVERIFY(!store.presets().last().settings.tiltAffectsShape);
        QCOMPARE(store.presets().last().settings.tiltShapeMinimum, qreal(35));
        QCOMPARE(store.presets().last().settings.sizeVariation, qreal(0));
        QCOMPARE(store.presets().last().settings.rotationVariation, qreal(0));
        QCOMPARE(store.presets().last().settings.hueVariation, qreal(0));
        QCOMPARE(store.presets().last().settings.saturationVariation, qreal(0));
        QCOMPARE(store.presets().last().settings.valueVariation, qreal(0));
        QCOMPARE(store.presets().last().settings.colorPickup, qreal(0));
        QVERIFY(!store.presets().last().settings.colorPickupVisibleLayers);
        QCOMPARE(store.presets().last().settings.wetMix, qreal(0));
        QCOMPARE(store.presets().last().settings.constantStabilizer, qreal(0));
        QCOMPARE(store.presets().last().settings.fastStabilizer, qreal(0));
        QCOMPARE(store.presets().last().settings.fadeStart, qreal(0));
        QCOMPARE(store.presets().last().settings.fadeEnd, qreal(0));
        QCOMPARE(store.presets().last().settings.stabilizer, qreal(0.2));
        QVERIFY(!store.presets().last().settings.rotationFollowsStylus);
        QVERIFY(!store.presets().last().settings.rotationFollowsTilt);
    }

    void brushPresetPersistsPerBrushPredictionOverride()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QSettings settings(dir.filePath(QStringLiteral("brush-prediction.ini")),
                           QSettings::IniFormat);
        BrushPresetStore store(settings);

        BrushSettings brush;
        brush.disableStrokePrediction = true;
        QVERIFY(store.save(QStringLiteral("Pincel sem previsão"), brush));

        bool found = false;
        for (const BrushPreset &preset : store.presets()) {
            if (preset.name != QStringLiteral("Pincel sem previsão"))
                continue;
            found = true;
            QVERIFY(preset.settings.disableStrokePrediction);
        }
        QVERIFY(found);
    }

    void brushPresetPersistsColorVariationSettings()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QSettings settings(dir.filePath(QStringLiteral("color-variation.ini")),
                           QSettings::IniFormat);
        BrushPresetStore store(settings);
        BrushSettings brush;
        brush.hueVariation = 73.0;
        brush.saturationVariation = 41.0;
        brush.valueVariation = 29.0;
        brush.colorPickup = 65.0;
        brush.colorPickupVisibleLayers = true;
        brush.wetMix = 42.0;
        brush.constantStabilizer = 37.0;
        brush.fastStabilizer = 68.0;
        brush.pressureSizeCurve = {
            QPointF(0.0, 0.0), QPointF(128.0, 72.0), QPointF(255.0, 255.0)
        };
        brush.pressureOpacityCurve = {
            QPointF(0.0, 0.0), QPointF(128.0, 150.0), QPointF(255.0, 255.0)
        };
        QVERIFY(store.save(QStringLiteral("Pincel colorido"), brush,
                           QStringLiteral("Texturas")));

        bool found = false;
        for (const BrushPreset &preset : store.presets()) {
            if (preset.name != QStringLiteral("Pincel colorido"))
                continue;
            found = true;
            QCOMPARE(preset.settings.hueVariation, qreal(73));
            QCOMPARE(preset.settings.saturationVariation, qreal(41));
            QCOMPARE(preset.settings.valueVariation, qreal(29));
            QCOMPARE(preset.settings.colorPickup, qreal(65));
            QVERIFY(preset.settings.colorPickupVisibleLayers);
            QCOMPARE(preset.settings.wetMix, qreal(42));
            QCOMPARE(preset.settings.constantStabilizer, qreal(37));
            QCOMPARE(preset.settings.fastStabilizer, qreal(68));
            QCOMPARE(preset.settings.pressureSizeCurve.size(), 3);
            QVERIFY(qAbs(preset.settings.pressureSizeCurve.at(1).y() - 72.0) < 0.001);
            QCOMPARE(preset.settings.pressureOpacityCurve.size(), 3);
            QVERIFY(qAbs(preset.settings.pressureOpacityCurve.at(1).y() - 150.0) < 0.001);
            QCOMPARE(preset.category, QStringLiteral("Texturas"));
        }
        QVERIFY(found);
    }

    void brushPresetPersistsPressureHardnessSettings()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QSettings settings(dir.filePath(QStringLiteral("pressure-hardness.ini")),
                           QSettings::IniFormat);
        BrushPresetStore store(settings);
        BrushSettings brush;
        brush.pressureHardness = true;
        brush.pressureHardnessMinimum = 27.0;
        brush.tiltAffectsShape = true;
        brush.tiltShapeMinimum = 42.0;
        QVERIFY(store.save(QStringLiteral("Dureza por pressão"), brush));

        bool found = false;
        for (const BrushPreset &preset : store.presets()) {
            if (preset.name != QStringLiteral("Dureza por pressão"))
                continue;
            found = true;
            QVERIFY(preset.settings.pressureHardness);
            QCOMPARE(preset.settings.pressureHardnessMinimum, qreal(27));
            QVERIFY(preset.settings.tiltAffectsShape);
            QCOMPARE(preset.settings.tiltShapeMinimum, qreal(42));
        }
        QVERIFY(found);
    }

    void customTextureImageConvertsLuminanceAndAlphaToMask()
    {
        QImage source(2, 1, QImage::Format_ARGB32);
        source.setPixelColor(0, 0, QColor(0, 0, 0, 255));
        source.setPixelColor(1, 0, QColor(255, 255, 255, 128));

        const QImage mask = normalizeBrushTextureImage(source);
        QCOMPARE(mask.size(), QSize(2, 1));
        QCOMPARE(mask.format(), QImage::Format_Grayscale8);
        QCOMPARE(mask.constScanLine(0)[0], uchar(0));
        QVERIFY(qAbs(int(mask.constScanLine(0)[1]) - 128) <= 1);
        QVERIFY(normalizeBrushTextureImage(QImage(257, 1, QImage::Format_Grayscale8))
                    .isNull());
    }

    void customTextureTileRepeatsAcrossBrushStamp()
    {
        QImage texture(2, 2, QImage::Format_ARGB32);
        texture.fill(Qt::white);
        for (int y = 0; y < 2; ++y)
            texture.setPixelColor(0, y, Qt::black);

        BrushSettings settings;
        settings.size = 20;
        settings.hardness = 1.0;
        settings.pressureSize = false;
        settings.antialias = false;
        settings.textureIntensity = 100.0;
        settings.customTexture = texture;

        Stroke stroke(QSize(48, 48), settings, Qt::black);
        stroke.addPoint(QPointF(20, 20), 1.0);
        QCOMPARE(stroke.buffer().pixelColor(20, 20).alpha(), 0);
        QCOMPARE(stroke.buffer().pixelColor(21, 20).alpha(), 255);
    }

    void texturedBrushUsesDeterministicRepeatingPattern()
    {
        BrushSettings plain;
        plain.size = 32;
        plain.hardness = 1.0;
        plain.pressureSize = false;
        plain.antialias = false;

        BrushSettings textured = plain;
        textured.texturePattern = BrushTexturePattern::Dots;
        textured.textureIntensity = 100.0;

        Stroke baseline(QSize(64, 64), plain, Qt::black);
        Stroke first(QSize(64, 64), textured, Qt::black);
        Stroke second(QSize(64, 64), textured, Qt::black);
        baseline.addPoint(QPointF(20, 20), 1.0);
        first.addPoint(QPointF(20, 20), 1.0);
        second.addPoint(QPointF(20, 20), 1.0);

        QVERIFY(first.buffer() == second.buffer());
        QVERIFY(first.buffer().pixelColor(20, 20).alpha()
                < baseline.buffer().pixelColor(20, 20).alpha());
        QVERIFY(first.buffer().pixelColor(26, 20).alpha()
                > first.buffer().pixelColor(20, 20).alpha());

        BrushSettings disabled = textured;
        disabled.textureIntensity = 0.0;
        Stroke noTexture(QSize(64, 64), disabled, Qt::black);
        noTexture.addPoint(QPointF(20, 20), 1.0);
        QVERIFY(noTexture.buffer() == baseline.buffer());
    }

    void texturedBrushRemainsDeterministicAcrossMultipleDabs()
    {
        BrushSettings settings;
        settings.size = 20;
        settings.hardness = 1.0;
        settings.pressureSize = false;
        settings.antialias = false;
        settings.spacing = 35;
        settings.texturePattern = BrushTexturePattern::Paper;
        settings.textureIntensity = 65.0;

        Stroke first(QSize(80, 48), settings, Qt::black);
        Stroke second(QSize(80, 48), settings, Qt::black);
        first.addPoint(QPointF(10, 24), 1.0);
        second.addPoint(QPointF(10, 24), 1.0);
        first.addPoint(QPointF(58, 24), 1.0);
        second.addPoint(QPointF(58, 24), 1.0);

        QVERIFY(first.buffer() == second.buffer());
        QVERIFY(first.bounds().width() > 0);
        QVERIFY(first.bounds().height() > 0);
    }

    void texturedStrokeIsIndependentOfInputEventDensity()
    {
        QImage texture(5, 4, QImage::Format_ARGB32);
        for (int y = 0; y < texture.height(); ++y) {
            for (int x = 0; x < texture.width(); ++x) {
                const int value = ((x * 73 + y * 41) % 4) * 85;
                texture.setPixelColor(x, y, QColor(value, value, value));
            }
        }

        BrushSettings settings;
        settings.size = 22.0;
        settings.spacing = 37.0;
        settings.hardness = 1.0;
        settings.pressureSize = false;
        settings.textureIntensity = 82.0;
        settings.textureScale = 125.0;
        settings.customTexture = texture;
        settings.antialias = false;

        Stroke sparse(QSize(180, 72), settings, Qt::black);
        sparse.addPoint(QPointF(12.0, 14.0), 1.0);
        sparse.addPoint(QPointF(162.0, 55.0), 1.0);

        Stroke dense(QSize(180, 72), settings, Qt::black);
        for (int i = 0; i <= 60; ++i) {
            const qreal progress = i / 60.0;
            dense.addPoint(QPointF(12.0 + 150.0 * progress,
                                   14.0 + 41.0 * progress), 1.0);
        }

        QVERIFY2(sparse.buffer() == dense.buffer(),
                 "Texture phase or stamp placement changed with event density.");
        QCOMPARE(sparse.bounds(), dense.bounds());
    }

    void paperTextureKeepsAlphaWithinValidRange()
    {
        BrushSettings settings;
        settings.size = 24;
        settings.hardness = 1.0;
        settings.pressureSize = false;
        settings.antialias = false;
        settings.texturePattern = BrushTexturePattern::Paper;
        settings.textureIntensity = 100.0;

        Stroke stroke(QSize(40, 40), settings, Qt::black);
        stroke.addPoint(QPointF(20, 20), 1.0);

        int texturedPixels = 0;
        for (int y = 0; y < 40; ++y) {
            for (int x = 0; x < 40; ++x) {
                const int alpha = stroke.buffer().pixelColor(x, y).alpha();
                if (alpha == 0)
                    continue;
                QVERIFY(alpha >= 190);
                ++texturedPixels;
            }
        }
        QVERIFY(texturedPixels > 0);
    }

    void strokeFinishAlwaysReachesTheFinalInputPoint()
    {
        BrushSettings settings;
        settings.size = 8.0;
        settings.spacing = 200.0;
        settings.hardness = 1.0;
        settings.pressureSize = false;
        settings.antialias = false;

        Stroke stroke(QSize(120, 48), settings, Qt::black);
        stroke.addPoint(QPointF(12.0, 24.0), 1.0);
        stroke.addPoint(QPointF(90.0, 24.0), 1.0);

        QCOMPARE(stroke.buffer().pixelColor(90, 24).alpha(), 0);
        const QRect finishedBounds = stroke.finish();
        QVERIFY(!finishedBounds.isEmpty());
        QVERIFY(stroke.buffer().pixelColor(90, 24).alpha() > 0);
        QVERIFY(stroke.bounds().right() >= 93);
    }

    void strokeFinishDoesNotAddDuplicateWhenSpacingLandsOnEndpoint()
    {
        BrushSettings settings;
        settings.size = 8.0;
        settings.spacing = 100.0;
        settings.hardness = 1.0;
        settings.pressureSize = false;
        settings.antialias = false;

        Stroke stroke(QSize(120, 48), settings, Qt::black);
        stroke.addPoint(QPointF(12.0, 24.0), 1.0);
        stroke.addPoint(QPointF(20.0, 24.0), 1.0);
        const QImage beforeFinish = stroke.buffer();
        QCOMPARE(stroke.finish(), QRect());
        QCOMPARE(stroke.buffer(), beforeFinish);
    }

    void brushSpacingControlsStampDistance()
    {
        BrushSettings settings;
        settings.size = 8;
        settings.hardness = 1.0;
        settings.pressureSize = false;
        settings.antialias = false;
        settings.spacing = 200;

        Stroke stroke(QSize(50, 40), settings, Qt::black);
        stroke.addPoint(QPointF(10, 20), 1);
        stroke.addPoint(QPointF(30, 20), 1);
        QVERIFY(stroke.buffer().pixelColor(10, 20).alpha() > 0);
        QCOMPARE(stroke.buffer().pixelColor(18, 20).alpha(), 0);
        QVERIFY(stroke.buffer().pixelColor(26, 20).alpha() > 0);
    }

    void brushPressureCanControlOpacityWithoutChangingTipSize()
    {
        BrushSettings settings;
        settings.size = 18;
        settings.hardness = 1.0;
        settings.pressureSize = false;
        settings.pressureOpacity = true;
        settings.antialias = false;

        Stroke light(QSize(48, 48), settings, Qt::black);
        Stroke firm(QSize(48, 48), settings, Qt::black);
        light.addPoint(QPointF(24, 24), 0.2);
        firm.addPoint(QPointF(24, 24), 0.8);

        const int lightAlpha = light.buffer().pixelColor(24, 24).alpha();
        const int firmAlpha = firm.buffer().pixelColor(24, 24).alpha();
        QVERIFY(lightAlpha > 0);
        QVERIFY(firmAlpha > lightAlpha);
        QVERIFY(firmAlpha >= 190);
        QVERIFY(firmAlpha <= 210);
    }

    void brushPressureCurvesShapeTheResponse()
    {
        BrushSettings settings;
        settings.size = 32;
        settings.hardness = 1.0;
        settings.pressureSize = false;
        settings.pressureOpacity = true;
        settings.antialias = false;

        auto alphaAtPressure = [&](PressureCurve curve) {
            settings.pressureCurve = curve;
            Stroke stroke(QSize(64, 64), settings, Qt::black);
            stroke.addPoint(QPointF(32, 32), 0.25);
            return stroke.buffer().pixelColor(32, 32).alpha();
        };
        const int sensitiveAlpha = alphaAtPressure(PressureCurve::Sensitive);
        const int linearAlpha = alphaAtPressure(PressureCurve::Linear);
        const int sCurveAlpha = alphaAtPressure(PressureCurve::S);
        const int firmAlpha = alphaAtPressure(PressureCurve::Firm);
        QVERIFY(sensitiveAlpha > linearAlpha);
        QVERIFY(linearAlpha > sCurveAlpha);
        QVERIFY(sCurveAlpha > firmAlpha);

        settings.pressureOpacity = false;
        settings.pressureSize = true;
        auto widthAtPressure = [&](PressureCurve curve) {
            settings.pressureCurve = curve;
            Stroke stroke(QSize(64, 64), settings, Qt::black);
            stroke.addPoint(QPointF(32, 32), 0.25);
            return stroke.bounds().width();
        };
        const int sensitiveWidth = widthAtPressure(PressureCurve::Sensitive);
        const int linearWidth = widthAtPressure(PressureCurve::Linear);
        const int firmWidth = widthAtPressure(PressureCurve::Firm);
        QVERIFY(sensitiveWidth > linearWidth);
        QVERIFY(linearWidth > firmWidth);
    }

    void brushPressureMinimumRangesSetIndependentFloors()
    {
        BrushSettings settings;
        settings.size = 32;
        settings.hardness = 1.0;
        settings.antialias = false;
        settings.pressureSize = true;
        settings.pressureSizeMinimum = 60.0;

        auto widthAtPressure = [&](qreal pressure) {
            Stroke stroke(QSize(80, 80), settings, Qt::black);
            stroke.addPoint(QPointF(40, 40), pressure);
            return stroke.bounds().width();
        };
        const int noPressureWidth = widthAtPressure(0.0);
        const int lightPressureWidth = widthAtPressure(0.3);
        const int fullPressureWidth = widthAtPressure(1.0);
        QCOMPARE(noPressureWidth, lightPressureWidth);
        QVERIFY(fullPressureWidth > noPressureWidth);

        settings.pressureSize = false;
        QCOMPARE(widthAtPressure(0.0), fullPressureWidth);

        settings.pressureOpacity = true;
        settings.pressureOpacityMinimum = 42.0;
        settings.pressureSize = false;
        auto alphaAtPressure = [&](qreal pressure) {
            Stroke stroke(QSize(80, 80), settings, Qt::black);
            stroke.addPoint(QPointF(40, 40), pressure);
            return stroke.buffer().pixelColor(40, 40).alpha();
        };
        const int noPressureAlpha = alphaAtPressure(0.0);
        const int lightPressureAlpha = alphaAtPressure(0.2);
        const int firmPressureAlpha = alphaAtPressure(0.8);
        QVERIFY(noPressureAlpha >= 100 && noPressureAlpha <= 112);
        QCOMPARE(noPressureAlpha, lightPressureAlpha);
        QVERIFY(firmPressureAlpha > noPressureAlpha);
    }

    void brushPressureChangesHardnessWithoutChangingMaximumHardness()
    {
        BrushSettings settings;
        settings.size = 32;
        settings.hardness = 0.95;
        settings.pressureSize = false;
        settings.pressureOpacity = false;
        settings.pressureHardness = true;
        settings.pressureHardnessMinimum = 10.0;

        auto strokeAtPressure = [&](qreal pressure, bool pressureDriven) {
            BrushSettings current = settings;
            current.pressureHardness = pressureDriven;
            Stroke stroke(QSize(80, 80), current, Qt::black);
            stroke.addPoint(QPointF(40, 40), pressure);
            return stroke.buffer();
        };

        const QImage lightPressure = strokeAtPressure(0.0, true);
        const QImage halfPressure = strokeAtPressure(0.5, true);
        const QImage fullPressure = strokeAtPressure(1.0, true);
        const QImage fixedHardness = strokeAtPressure(0.0, false);

        QCOMPARE(lightPressure.pixelColor(40, 40).alpha(), 255);
        QCOMPARE(halfPressure.pixelColor(40, 40).alpha(), 255);
        QCOMPARE(fullPressure.pixelColor(40, 40).alpha(), 255);
        QVERIFY(lightPressure.pixelColor(54, 40).alpha()
                < halfPressure.pixelColor(54, 40).alpha());
        QVERIFY(halfPressure.pixelColor(54, 40).alpha()
                < fullPressure.pixelColor(54, 40).alpha());
        QCOMPARE(fullPressure, fixedHardness);
    }

    void brushTiltFlattensGeometricTipByMagnitudeAndDirection()
    {
        BrushSettings settings;
        settings.size = 32;
        settings.hardness = 1.0;
        settings.pressureSize = false;
        settings.antialias = false;
        settings.tiltAffectsShape = true;
        settings.tiltShapeMinimum = 25.0;

        auto render = [&](qreal angle, qreal magnitude, bool enabled = true) {
            BrushSettings current = settings;
            current.tiltAffectsShape = enabled;
            Stroke stroke(QSize(96, 96), current, Qt::black);
            stroke.addPoint(QPointF(48, 48), 1.0, 0.0, angle, magnitude);
            return stroke.buffer();
        };
        auto opaqueWidthAtCenter = [](const QImage &image) {
            int left = 48;
            int right = 48;
            while (left > 0 && image.pixelColor(left - 1, 48).alpha() > 0)
                --left;
            while (right + 1 < image.width()
                   && image.pixelColor(right + 1, 48).alpha() > 0)
                ++right;
            return right - left + 1;
        };
        auto opaqueHeightAtCenter = [](const QImage &image) {
            int top = 48;
            int bottom = 48;
            while (top > 0 && image.pixelColor(48, top - 1).alpha() > 0)
                --top;
            while (bottom + 1 < image.height()
                   && image.pixelColor(48, bottom + 1).alpha() > 0)
                ++bottom;
            return bottom - top + 1;
        };

        const QImage noTilt = render(0.0, 0.0);
        const QImage halfTilt = render(0.0, 0.5);
        const QImage fullTilt = render(0.0, 1.0);
        const QImage perpendicularTilt = render(90.0, 1.0);
        const QImage disabledTilt = render(0.0, 1.0, false);

        const int regularWidth = opaqueWidthAtCenter(noTilt);
        const int halfWidth = opaqueWidthAtCenter(halfTilt);
        const int flattenedWidth = opaqueWidthAtCenter(fullTilt);
        QVERIFY(halfWidth < regularWidth);
        QVERIFY(halfWidth > flattenedWidth);
        QVERIFY(flattenedWidth < regularWidth);
        QVERIFY(opaqueHeightAtCenter(fullTilt) > flattenedWidth);
        QVERIFY(opaqueWidthAtCenter(perpendicularTilt)
                > opaqueWidthAtCenter(fullTilt));
        QCOMPARE(disabledTilt, noTilt);
    }

    void brushSizeVariationIsDeterministicAndChangesStampWidths()
    {
        BrushSettings uniform;
        uniform.size = 24;
        uniform.spacing = 45;
        uniform.pressureSize = false;
        uniform.hardness = 1.0;
        uniform.antialias = false;

        BrushSettings varied = uniform;
        varied.sizeVariation = 85.0;

        Stroke baseline(QSize(144, 64), uniform, Qt::black);
        Stroke first(QSize(144, 64), varied, Qt::black);
        Stroke second(QSize(144, 64), varied, Qt::black);
        for (Stroke *stroke : {&baseline, &first, &second}) {
            stroke->addPoint(QPointF(12, 32), 1.0);
            stroke->addPoint(QPointF(132, 32), 1.0);
        }

        QCOMPARE(first.buffer(), second.buffer());
        QVERIFY(first.buffer() != baseline.buffer());

        varied.sizeVariation = 0.0;
        Stroke disabled(QSize(144, 64), varied, Qt::black);
        disabled.addPoint(QPointF(12, 32), 1.0);
        disabled.addPoint(QPointF(132, 32), 1.0);
        QCOMPARE(disabled.buffer(), baseline.buffer());
    }

    void brushRotationVariationIsDeterministicAndZeroPreservesTipAngle()
    {
        BrushSettings uniform;
        uniform.size = 24;
        uniform.pressureSize = false;
        uniform.hardness = 1.0;
        uniform.antialias = false;
        uniform.customTip = QImage(20, 8, QImage::Format_ARGB32_Premultiplied);
        uniform.customTip.fill(Qt::white);

        BrushSettings varied = uniform;
        varied.rotationVariation = 90.0;

        Stroke baseline(QSize(64, 64), uniform, Qt::black);
        Stroke first(QSize(64, 64), varied, Qt::black);
        Stroke second(QSize(64, 64), varied, Qt::black);
        for (Stroke *stroke : {&baseline, &first, &second})
            stroke->addPoint(QPointF(32, 32), 1.0);

        QCOMPARE(first.buffer(), second.buffer());
        QVERIFY(first.buffer() != baseline.buffer());

        varied.rotationVariation = 0.0;
        Stroke disabled(QSize(64, 64), varied, Qt::black);
        disabled.addPoint(QPointF(32, 32), 1.0);
        QCOMPARE(disabled.buffer(), baseline.buffer());
    }

    void brushColorVariationIsDeterministicAndZeroPreservesBaseColor()
    {
        BrushSettings uniform;
        uniform.size = 10;
        uniform.spacing = 100;
        uniform.hardness = 1.0;
        uniform.pressureSize = false;
        uniform.antialias = false;

        BrushSettings varied = uniform;
        varied.hueVariation = 180.0;
        varied.saturationVariation = 100.0;
        varied.valueVariation = 35.0;
        const QColor baseColor(220, 80, 40);

        Stroke baseline(QSize(112, 48), uniform, baseColor);
        Stroke first(QSize(112, 48), varied, baseColor);
        Stroke second(QSize(112, 48), varied, baseColor);
        for (Stroke *stroke : {&baseline, &first, &second}) {
            stroke->addPoint(QPointF(10, 24), 1.0);
            stroke->addPoint(QPointF(90, 24), 1.0);
        }

        QCOMPARE(first.buffer(), second.buffer());
        QVERIFY(first.buffer() != baseline.buffer());
        const QColor firstStampColor = first.buffer().pixelColor(10, 24);
        bool foundDifferentStampColor = false;
        for (int x = 20; x <= 90; x += 10) {
            const QColor stampColor = first.buffer().pixelColor(x, 24);
            if (stampColor != firstStampColor)
                foundDifferentStampColor = true;
        }
        QVERIFY(foundDifferentStampColor);

        BrushSettings disabled = varied;
        disabled.hueVariation = 0.0;
        disabled.saturationVariation = 0.0;
        disabled.valueVariation = 0.0;
        Stroke unchanged(QSize(112, 48), disabled, baseColor);
        unchanged.addPoint(QPointF(10, 24), 1.0);
        unchanged.addPoint(QPointF(90, 24), 1.0);
        QCOMPARE(unchanged.buffer(), baseline.buffer());

        BrushSettings customTip = varied;
        customTip.spacing = 100.0;
        customTip.customTip = QImage(8, 4, QImage::Format_ARGB32_Premultiplied);
        customTip.customTip.fill(Qt::white);
        Stroke customStroke(QSize(48, 48), customTip, baseColor);
        customStroke.addPoint(QPointF(24, 24), 1.0);
        const QColor customColor = customStroke.buffer().pixelColor(24, 24);
        QVERIFY(customColor.alpha() > 0);
        QVERIFY(customColor != baseColor);
    }

    void strokePredictionExtrapolatesWithABoundedDistance()
    {
        const QPointF predicted = predictStrokePoint(
            QPointF(10, 20), QPointF(20, 30), 10.0, 20.0, 12.0);
        const QPointF movement = predicted - QPointF(20, 30);
        QVERIFY(qAbs(QLineF(QPointF(), movement).length() - 12.0) < 0.001);
        QVERIFY(movement.x() > 0.0);
        QVERIFY(movement.y() > 0.0);

        QCOMPARE(predictStrokePoint(
            QPointF(10, 20), QPointF(20, 30), 0.0, 20.0, 12.0), QPointF(20, 30));
        QCOMPARE(predictStrokePoint(
            QPointF(20, 30), QPointF(20, 30), 10.0, 20.0, 12.0), QPointF(20, 30));
        QCOMPARE(predictStrokePoint(
            QPointF(10, 20), QPointF(20, 30), 10.0, 20.0, 0.0), QPointF(20, 30));
    }

    void brushPressureCurvesNormalizeAndAffectSizeAndOpacity()
    {
        const QVector<QPointF> curve = normalizeBrushPressureCurve({
            QPointF(0.0, 0.0), QPointF(128.0, 64.0), QPointF(255.0, 255.0)
        });
        QCOMPARE(curve.size(), 3);
        QCOMPARE(curve.first(), QPointF(0.0, 0.0));
        QCOMPARE(curve.last(), QPointF(255.0, 255.0));
        QVERIFY(qAbs(brushPressureResponse(0.5, PressureCurve::Firm, curve)
                     - 64.0 / 255.0) < 0.001);
        QVERIFY(qAbs(brushPressureResponse(0.5, PressureCurve::Firm) - 0.25) < 0.001);
        QVERIFY(normalizeBrushPressureCurve({}).isEmpty());

        BrushSettings baseline;
        baseline.size = 40.0;
        baseline.hardness = 1.0;
        baseline.pressureSize = true;
        baseline.pressureOpacity = true;
        baseline.pressureSizeMinimum = 0.0;
        baseline.pressureOpacityMinimum = 0.0;
        baseline.antialias = false;

        BrushSettings custom = baseline;
        custom.pressureSizeCurve = normalizeBrushPressureCurve({
            QPointF(0.0, 0.0), QPointF(128.0, 40.0), QPointF(255.0, 255.0)
        });
        custom.pressureOpacityCurve = normalizeBrushPressureCurve({
            QPointF(0.0, 0.0), QPointF(128.0, 48.0), QPointF(255.0, 255.0)
        });

        Stroke normalStroke(QSize(80, 60), baseline, Qt::black);
        Stroke customStroke(QSize(80, 60), custom, Qt::black);
        normalStroke.addPoint(QPointF(40.0, 30.0), 0.5);
        customStroke.addPoint(QPointF(40.0, 30.0), 0.5);

        auto opaquePixelsInRow = [](const QImage &image) {
            int count = 0;
            for (int x = 0; x < image.width(); ++x)
                if (image.pixelColor(x, 30).alpha() > 0)
                    ++count;
            return count;
        };
        QVERIFY(opaquePixelsInRow(customStroke.buffer())
                < opaquePixelsInRow(normalStroke.buffer()));
        QVERIFY(customStroke.buffer().pixelColor(40, 30).alpha()
                < normalStroke.buffer().pixelColor(40, 30).alpha());
    }

    void brushStabilizerCombinesLegacyConstantAndFastCorrections()
    {
        const qreal legacy = strokeStabilizerAlpha(0.2, 0.0, 0.0, 0.0);
        const qreal constantSlow = strokeStabilizerAlpha(0.2, 55.0, 0.0, 0.1);
        const qreal constantFast = strokeStabilizerAlpha(0.2, 55.0, 0.0, 2.0);
        const qreal fastSlow = strokeStabilizerAlpha(0.2, 0.0, 80.0, 0.1);
        const qreal fastQuick = strokeStabilizerAlpha(0.2, 0.0, 80.0, 2.0);
        const qreal combined = strokeStabilizerAlpha(0.2, 55.0, 80.0, 2.0);

        QVERIFY(qAbs(legacy - 0.8) < 0.0001);
        QVERIFY(constantSlow < legacy);
        QVERIFY(qAbs(constantSlow - constantFast) < 0.0001);
        QVERIFY(qAbs(fastSlow - legacy) < 0.0001);
        QVERIFY(fastQuick < fastSlow);
        QVERIFY(combined < constantSlow);
        QVERIFY(strokeStabilizerAlpha(
                    0.2, std::numeric_limits<qreal>::quiet_NaN(), 0.0, 0.0)
                <= legacy);
    }

    void strokeStabilizerIsIndependentOfInputEventRate()
    {
        constexpr qreal ReferenceFrameMs = 1000.0 / 60.0;
        const qreal alphaAtSixtyHz = 0.42;
        const qreal expected = timeAdjustedStrokeStabilizerAlpha(
            alphaAtSixtyHz, ReferenceFrameMs);

        for (const int eventsPerFrame : {1, 2, 4, 8, 16, 32}) {
            const qreal eventInterval = ReferenceFrameMs / eventsPerFrame;
            const qreal perEventAlpha = timeAdjustedStrokeStabilizerAlpha(
                alphaAtSixtyHz, eventInterval);
            const qreal remaining = std::pow(1.0 - perEventAlpha, eventsPerFrame);
            const qreal accumulatedResponse = 1.0 - remaining;
            QVERIFY(qAbs(accumulatedResponse - expected) < 0.000001);
        }

        QVERIFY(timeAdjustedStrokeStabilizerAlpha(alphaAtSixtyHz, 1.0)
                < expected);
        QVERIFY(timeAdjustedStrokeStabilizerAlpha(alphaAtSixtyHz, 2.0 * ReferenceFrameMs)
                > expected);
        QCOMPARE(timeAdjustedStrokeStabilizerAlpha(alphaAtSixtyHz, 0.0), qreal(0.0));
        QCOMPARE(timeAdjustedStrokeStabilizerAlpha(
                     alphaAtSixtyHz, std::numeric_limits<qreal>::quiet_NaN()), qreal(0.0));
    }

    void strokePressureSmoothingIsIndependentOfInputEventRate()
    {
        constexpr qreal ReferenceFrameMs = 1000.0 / 60.0;
        constexpr qreal AlphaAtSixtyHz = 0.42;
        constexpr qreal InitialPressure = 0.18;
        constexpr qreal TargetPressure = 0.92;

        const qreal expected = smoothStrokePressure(
            InitialPressure, TargetPressure, AlphaAtSixtyHz, ReferenceFrameMs);
        for (const int eventsPerFrame : {1, 2, 4, 8, 16, 32}) {
            const qreal intervalMs = ReferenceFrameMs / eventsPerFrame;
            qreal pressure = InitialPressure;
            for (int i = 0; i < eventsPerFrame; ++i) {
                pressure = smoothStrokePressure(
                    pressure, TargetPressure, AlphaAtSixtyHz, intervalMs);
            }
            QVERIFY(qAbs(pressure - expected) < 0.000001);
        }

        QCOMPARE(smoothStrokePressure(
                     TargetPressure, std::numeric_limits<qreal>::quiet_NaN(),
                     AlphaAtSixtyHz, ReferenceFrameMs), TargetPressure);
        QCOMPARE(smoothStrokePressure(
                     0.0, 1.0, 1.0, ReferenceFrameMs), qreal(1.0));
        QCOMPARE(smoothStrokePressure(
                     0.0, 1.0, 0.0, ReferenceFrameMs), qreal(0.0));
    }

    void strokeAngleSmoothingUsesShortestPathAcrossZeroDegrees()
    {
        constexpr qreal FrameMs = 1000.0 / 60.0;

        const qreal clockwise = smoothStrokeAngle(359.0, 1.0, 0.5, FrameMs);
        const qreal counterClockwise = smoothStrokeAngle(1.0, 359.0, 0.5, FrameMs);
        QVERIFY(qAbs(clockwise - 360.0) < 0.000001);
        QVERIFY(qAbs(counterClockwise - 0.0) < 0.000001);
        QVERIFY(qAbs(smoothStrokeAngle(45.0, 90.0, 0.5, FrameMs) - 67.5)
                < 0.000001);

        const qreal target = 8.0;
        const qreal expected = smoothStrokeAngle(350.0, target, 0.42, FrameMs);
        for (const int eventsPerFrame : {1, 2, 4, 8, 16, 32}) {
            qreal angle = 350.0;
            const qreal intervalMs = FrameMs / eventsPerFrame;
            for (int i = 0; i < eventsPerFrame; ++i)
                angle = smoothStrokeAngle(angle, target, 0.42, intervalMs);
            QVERIFY(qAbs(angle - expected) < 0.000001);
        }

        QCOMPARE(smoothStrokeAngle(123.0,
                                   std::numeric_limits<qreal>::quiet_NaN(),
                                   0.5, FrameMs), qreal(123.0));
    }

    void smartShapeDetectorRecognizesLinesRectanglesAndEllipses()
    {
        QVector<QPointF> linePoints;
        for (int i = 0; i <= 30; ++i) {
            const qreal x = i * 4.0;
            const qreal y = 22.0 + std::sin(i * 0.35) * 1.1;
            linePoints.append(QPointF(x, y));
        }
        const SmartShapeResult line = detectSmartShape(linePoints);
        QCOMPARE(line.type, SmartShapeType::Line);
        QVERIFY(line.path.elementCount() >= 2);

        QVector<QPointF> rectanglePoints;
        auto appendEdge = [&rectanglePoints](const QPointF &from, const QPointF &to) {
            for (int i = 0; i <= 24; ++i)
                rectanglePoints.append(from + (to - from) * (i / 24.0));
        };
        const QPointF topLeft(20, 18);
        const QPointF topRight(120, 18);
        const QPointF bottomRight(120, 88);
        const QPointF bottomLeft(20, 88);
        appendEdge(topLeft, topRight);
        appendEdge(topRight, bottomRight);
        appendEdge(bottomRight, bottomLeft);
        appendEdge(bottomLeft, topLeft);
        const SmartShapeResult rectangle = detectSmartShape(rectanglePoints);
        QCOMPARE(rectangle.type, SmartShapeType::Rectangle);
        QVERIFY(rectangle.path.boundingRect().width() > 95.0);
        QVERIFY(rectangle.path.boundingRect().height() > 65.0);

        QVector<QPointF> ellipsePoints;
        constexpr qreal TwoPi = 6.28318530717958647692;
        for (int i = 0; i <= 64; ++i) {
            const qreal angle = TwoPi * i / 64.0;
            ellipsePoints.append(QPointF(70.0 + 50.0 * std::cos(angle),
                                         54.0 + 30.0 * std::sin(angle)));
        }
        const SmartShapeResult ellipse = detectSmartShape(ellipsePoints);
        QCOMPARE(ellipse.type, SmartShapeType::Ellipse);
        QVERIFY(ellipse.path.boundingRect().width() > 95.0);
        QVERIFY(ellipse.path.boundingRect().height() > 55.0);

        QVector<QPointF> openZigzag;
        for (int i = 0; i <= 20; ++i)
            openZigzag.append(QPointF(i * 5.0, (i % 2) ? 18.0 : 42.0));
        QCOMPARE(detectSmartShape(openZigzag).type, SmartShapeType::None);
    }

    void smartShapeDetectorRecognizesRegularPolygonsAndStars()
    {
        auto outline = [](int vertices, qreal radius, qreal centerX, qreal centerY,
                          const auto &radiusAt) {
            constexpr qreal TwoPi = 6.28318530717958647692;
            constexpr qreal Pi = 3.14159265358979323846;
            QVector<QPointF> points;
            for (int i = 0; i < vertices; ++i) {
                const qreal a0 = -Pi / 2.0 + TwoPi * i / vertices;
                const qreal a1 = -Pi / 2.0 + TwoPi * (i + 1) / vertices;
                const qreal r0 = radiusAt(i, radius);
                const qreal r1 = radiusAt((i + 1) % vertices, radius);
                const QPointF from(centerX + std::cos(a0) * r0,
                                   centerY + std::sin(a0) * r0);
                const QPointF to(centerX + std::cos(a1) * r1,
                                 centerY + std::sin(a1) * r1);
                for (int step = 0; step < 24; ++step)
                    points.append(from + (to - from) * (step / 24.0));
            }
            points.append(points.first());
            return points;
        };

        const QVector<QPointF> hexagon = outline(
            6, 48.0, 70.0, 60.0,
            [](int, qreal radius) { return radius; });
        const SmartShapeResult polygon = detectSmartShape(hexagon);
        QCOMPARE(polygon.type, SmartShapeType::Polygon);
        QVERIFY(polygon.path.contains(QPointF(70.0, 60.0)));
        QVERIFY(polygon.path.elementCount() >= 6);

        const QVector<QPointF> starPoints = outline(
            10, 46.0, 70.0, 60.0,
            [](int index, qreal radius) {
                return (index % 2 == 0) ? radius : radius * 0.43;
            });
        const SmartShapeResult star = detectSmartShape(starPoints);
        QCOMPARE(star.type, SmartShapeType::Star);
        QVERIFY(star.path.contains(QPointF(70.0, 60.0)));
        QVERIFY(star.path.elementCount() >= 10);
    }

    void wetColorMixingUsesPerceptualInterpolation()
    {
        const QColor red(Qt::red);
        const QColor blue(Qt::blue);

        QCOMPARE(blendWetColorsPerceptually(red, blue, 0.0), red);
        QCOMPARE(blendWetColorsPerceptually(red, blue, 1.0), blue);
        QCOMPARE(blendWetColorsPerceptually(red, blue, -1.0), red);
        QCOMPARE(blendWetColorsPerceptually(
                     red, blue, std::numeric_limits<qreal>::quiet_NaN()), red);

        const QColor midpoint = blendWetColorsPerceptually(red, blue, 0.5);
        const QColor reverseMidpoint = blendWetColorsPerceptually(blue, red, 0.5);
        QCOMPARE(midpoint, reverseMidpoint);
        QVERIFY(qAbs(midpoint.red() - 140) <= 2);
        QVERIFY(qAbs(midpoint.green() - 83) <= 2);
        QVERIFY(qAbs(midpoint.blue() - 162) <= 2);

        const QColor quarter = blendWetColorsPerceptually(red, blue, 0.25);
        const QColor threeQuarter = blendWetColorsPerceptually(red, blue, 0.75);
        QVERIFY(quarter.red() > midpoint.red());
        QVERIFY(threeQuarter.blue() > midpoint.blue());
        QCOMPARE(midpoint.alpha(), 255);
    }

    void brushColorPickupAndWetMixAreDeterministic()
    {
        QImage source(96, 48, QImage::Format_ARGB32_Premultiplied);
        source.fill(Qt::transparent);
        for (int y = 0; y < source.height(); ++y) {
            for (int x = 0; x < 48; ++x)
                source.setPixelColor(x, y, Qt::red);
            for (int x = 48; x < source.width(); ++x)
                source.setPixelColor(x, y, Qt::blue);
        }

        BrushSettings settings;
        settings.size = 16;
        settings.spacing = 50;
        settings.pressureSize = false;
        settings.hardness = 1.0;
        settings.antialias = false;
        settings.colorPickup = 100.0;

        const QColor brushColor(Qt::green);
        Stroke picked(QSize(96, 48), settings, brushColor, source);
        picked.addPoint(QPointF(20, 24), 1.0);
        QCOMPARE(picked.buffer().pixelColor(20, 24), QColor(Qt::red));

        settings.colorPickup = 50.0;
        Stroke halfPicked(QSize(96, 48), settings, brushColor, source);
        halfPicked.addPoint(QPointF(20, 24), 1.0);
        QCOMPARE(halfPicked.buffer().pixelColor(20, 24), QColor(128, 128, 0));

        settings.colorPickup = 100.0;
        settings.wetMix = 60.0;
        settings.fadeStart = 25.0;
        settings.fadeEnd = 25.0;
        Stroke first(QSize(96, 48), settings, brushColor, source);
        Stroke second(QSize(96, 48), settings, brushColor, source);
        for (Stroke *stroke : {&first, &second}) {
            stroke->addPoint(QPointF(20, 24), 1.0);
            stroke->addPoint(QPointF(76, 24), 1.0);
            stroke->finish();
        }

        QCOMPARE(first.buffer(), second.buffer());
        const QColor transition = first.buffer().pixelColor(52, 24);
        QVERIFY(transition.red() > 0);
        QVERIFY(transition.blue() > 0);
        // OKLab interpolation keeps the red/blue transition more perceptually even.
        QVERIFY(transition.green() > 20);
    }

    void brushCustomTipRetintsAcrossColorPickupWithoutChangingPreviousDabs()
    {
        QImage tip(8, 8, QImage::Format_ARGB32_Premultiplied);
        tip.fill(Qt::white);

        QImage source(64, 48, QImage::Format_ARGB32_Premultiplied);
        source.fill(Qt::blue);
        for (int y = 0; y < source.height(); ++y) {
            for (int x = 0; x < 32; ++x)
                source.setPixelColor(x, y, Qt::red);
        }

        BrushSettings settings;
        settings.size = 16.0;
        settings.spacing = 50.0;
        settings.hardness = 1.0;
        settings.pressureSize = false;
        settings.antialias = false;
        settings.colorPickup = 100.0;
        settings.customTip = tip;

        Stroke stroke(QSize(64, 48), settings, Qt::green, source);
        stroke.addPoint(QPointF(16.0, 24.0), 1.0);
        QCOMPARE(stroke.buffer().pixelColor(16, 24), QColor(Qt::red));

        stroke.addPoint(QPointF(48.0, 24.0), 1.0);
        QCOMPARE(stroke.buffer().pixelColor(16, 24), QColor(Qt::red));
        QCOMPARE(stroke.buffer().pixelColor(48, 24), QColor(Qt::blue));
    }

    void brushStartAndEndFadeTaperStrokeDeterministically()
    {
        BrushSettings settings;
        settings.size = 20;
        settings.spacing = 30;
        settings.pressureSize = false;
        settings.hardness = 1.0;
        settings.antialias = false;
        settings.fadeStart = 300.0;
        settings.fadeEnd = 300.0;

        Stroke first(QSize(220, 64), settings, Qt::black);
        Stroke second(QSize(220, 64), settings, Qt::black);
        for (Stroke *stroke : {&first, &second}) {
            stroke->addPoint(QPointF(20, 32), 1.0);
            stroke->addPoint(QPointF(100, 32), 1.0);
            stroke->addPoint(QPointF(180, 32), 1.0);
            stroke->finish();
        }

        QCOMPARE(first.buffer(), second.buffer());

        auto thicknessAt = [](const QImage &image, int x) {
            int thickness = 0;
            for (int y = 4; y < image.height() - 4; ++y) {
                if (image.pixelColor(x, y).alpha() > 0)
                    ++thickness;
            }
            return thickness;
        };

        const int startThickness = thicknessAt(first.buffer(), 20);
        const int middleThickness = thicknessAt(first.buffer(), 104);
        const int endThickness = thicknessAt(first.buffer(), 180);
        QVERIFY(startThickness > 0);
        QVERIFY(endThickness > 0);
        QVERIFY(startThickness < middleThickness);
        QVERIFY(endThickness < middleThickness);
    }

    void brushTipCanFollowStylusRotationAndTilt()
    {
        BrushSettings settings;
        settings.size = 24;
        settings.pressureSize = false;
        settings.antialias = false;
        settings.customTip = QImage(20, 8, QImage::Format_ARGB32_Premultiplied);
        settings.customTip.fill(Qt::white);

        auto render = [&](bool followsStylus, bool followsTilt,
                          qreal stylusRotation, qreal tiltAngle) {
            settings.rotationFollowsStylus = followsStylus;
            settings.rotationFollowsTilt = followsTilt;
            Stroke stroke(QSize(64, 64), settings, Qt::black);
            stroke.addPoint(QPointF(32, 32), 1.0, stylusRotation, tiltAngle);
            return stroke.buffer();
        };

        const QImage neutral = render(false, false, 0.0, 0.0);
        const QImage ignoredDeviceData = render(false, false, 90.0, 90.0);
        const QImage stylusTurn = render(true, false, 90.0, 0.0);
        const QImage tilted = render(false, true, 0.0, 90.0);
        QCOMPARE(ignoredDeviceData, neutral);
        QVERIFY(stylusTurn != neutral);
        QVERIFY(tilted != neutral);
    }

    void brushTipCanFollowStrokeDirection()
    {
        BrushSettings fixed;
        fixed.size = 20;
        fixed.hardness = 1.0;
        fixed.spacing = 100;
        fixed.pressureSize = false;
        fixed.antialias = false;
        fixed.customTip = QImage(16, 8, QImage::Format_ARGB32_Premultiplied);
        fixed.customTip.fill(Qt::white);

        BrushSettings rotating = fixed;
        rotating.rotationFollowsDirection = true;

        Stroke fixedStroke(QSize(64, 64), fixed, Qt::black);
        Stroke rotatingStroke(QSize(64, 64), rotating, Qt::black);
        for (Stroke *stroke : {&fixedStroke, &rotatingStroke}) {
            stroke->addPoint(QPointF(20, 16), 1.0);
            stroke->addPoint(QPointF(20, 36), 1.0);
        }

        QVERIFY(rotatingStroke.buffer() != fixedStroke.buffer());
        QVERIFY(rotatingStroke.buffer().pixelColor(28, 36).alpha()
                < fixedStroke.buffer().pixelColor(28, 36).alpha());
    }

    static BrushPreset presetNamed(const BrushPresetStore &store, const char *name)
    {
        for (const BrushPreset &preset : store.presets())
            if (preset.name == QString::fromUtf8(name))
                return preset;
        return {};
    }

    void brushDynamicsTextRoundTripsAndDrivesStroke()
    {
        const auto dyn = BrushDynamics::fromText(QStringLiteral(
            "ref=20|opaque=0.8|opaque_multiply=1|radius_logarithmic=2.3 pressure:0,-0.5;1,0.2|hardness=0.9"
            "|dabs_per_actual_radius=5|elliptical_dab_ratio=2 random:0,0;1,1"));
        QVERIFY(dyn);
        QCOMPARE(dyn->referenceSize, qreal(20));
        QCOMPARE((*dyn)[BrushParam::Opaque].base, qreal(0.8));
        QCOMPARE((*dyn)[BrushParam::RadiusLog].curves[int(BrushInput::Pressure)].size(), 2);
        const auto again = BrushDynamics::fromText(dyn->toText());
        QVERIFY(again);
        QCOMPARE(again->toText(), dyn->toText());
        QVERIFY(!BrushDynamics::fromText(QStringLiteral("lixo")));

        BrushSettings settings;
        settings.dynamics = dyn;
        settings.size = 20;
        Stroke stroke(QSize(120, 60), settings, QColor(10, 20, 30));
        for (int x = 10; x <= 100; x += 3)
            stroke.addPoint(QPointF(x, 30), 0.2 + x / 130.0);
        stroke.finish();
        QVERIFY(qAlpha(stroke.buffer().pixel(60, 30)) > 100);
        QCOMPARE(qAlpha(stroke.buffer().pixel(60, 3)), 0);
        // Pressão alta gera ponta maior que pressão baixa.
        auto widthAt = [&](qreal pressure) {
            Stroke s(QSize(120, 60), settings, Qt::black);
            for (int x = 10; x <= 100; x += 3)
                s.addPoint(QPointF(x, 30), pressure);
            int rows = 0;
            for (int y = 0; y < 60; ++y)
                rows += qAlpha(s.buffer().pixel(60, y)) > 40 ? 1 : 0;
            return rows;
        };
        QVERIFY(widthAt(1.0) > widthAt(0.1));
    }

    void dynamicLongStrokeSpacingIsIndependentOfInputEventDensity()
    {
        const auto dynamics = BrushDynamics::fromText(QStringLiteral(
            "ref=2|opaque=1|opaque_multiply=1|hardness=1"
            "|radius_logarithmic=0|dabs_per_basic_radius=0.1"
            "|dabs_per_actual_radius=0|dabs_per_second=0"));
        QVERIFY(dynamics);

        BrushSettings settings;
        settings.size = 2.0;
        settings.pressureSize = false;
        settings.antialias = false;
        settings.dynamics = dynamics;

        Stroke sparse(QSize(4020, 32), settings, Qt::black);
        sparse.addPoint(QPointF(10.5, 16.5), 0.7);
        sparse.addPoint(QPointF(4010.5, 16.5), 0.7);

        Stroke dense(QSize(4020, 32), settings, Qt::black);
        dense.addPoint(QPointF(10.5, 16.5), 0.7);
        for (int i = 1; i <= 100; ++i)
            dense.addPoint(QPointF(10.5 + 40.0 * i, 16.5), 0.7);

        QCOMPARE(sparse.buffer(), dense.buffer());
        QCOMPARE(sparse.bounds(), dense.bounds());
        QVERIFY(!sparse.bounds().isEmpty());
    }

    void dynamicSpacingIntegratesNarrowPressureCurvesAcrossEventDensities()
    {
        const auto dynamics = BrushDynamics::fromText(QStringLiteral(
            "ref=20|opaque=1|opaque_multiply=1|hardness=1|radius_logarithmic=0"
            "|dabs_per_basic_radius=0 pressure:0,0;0.3515625,0;0.359375,200;0.3671875,0;1,0"
            "|dabs_per_actual_radius=0|dabs_per_second=0"));
        QVERIFY(dynamics);

        BrushSettings settings;
        settings.size = 20.0;
        settings.pressureSize = false;
        settings.antialias = false;
        settings.dynamics = dynamics;

        Stroke sparse(QSize(160, 64), settings, Qt::black);
        sparse.addPoint(QPointF(10.0, 32.0), 0.0);
        sparse.addPoint(QPointF(138.0, 32.0), 1.0);

        Stroke dense(QSize(160, 64), settings, Qt::black);
        for (int i = 0; i <= 128; ++i) {
            const qreal progress = i / 128.0;
            dense.addPoint(QPointF(10.0 + 128.0 * progress, 32.0), progress);
        }

        QVERIFY2(sparse.buffer() == dense.buffer(),
                 "Narrow pressure curves changed dynamic dab placement with event density.");
        QCOMPARE(sparse.bounds(), dense.bounds());
    }

    void dynamicSpacingDoesNotPlaceDabsInZeroDensityTailOfSparseSegment()
    {
        // Depois do pico estreito (x entre 55 e 57) a densidade volta a zero. O último
        // carimbo do evento esparso pertence ao fim do pico, não ao fim do segmento.
        const auto dynamics = BrushDynamics::fromText(QStringLiteral(
            "ref=20|opaque=1|opaque_multiply=1|hardness=1|radius_logarithmic=0"
            "|dabs_per_basic_radius=0 pressure:0,0;0.3515625,0;0.359375,200;0.3671875,0;1,0"
            "|dabs_per_actual_radius=0|dabs_per_second=0"));
        QVERIFY(dynamics);

        BrushSettings settings;
        settings.size = 20.0;
        settings.pressureSize = false;
        settings.antialias = false;
        settings.dynamics = dynamics;

        Stroke sparse(QSize(160, 64), settings, Qt::black);
        sparse.addPoint(QPointF(10.0, 32.0), 0.0);
        sparse.addPoint(QPointF(138.0, 32.0), 1.0);

        QVERIFY(!sparse.bounds().isEmpty());
        QVERIFY2(sparse.bounds().right() < 70,
                 "A dab was placed after the pressure peak, at the end of the segment.");
        for (int y = 0; y < sparse.buffer().height(); ++y) {
            for (int x = 70; x < sparse.buffer().width(); ++x)
                QCOMPARE(qAlpha(sparse.buffer().pixel(x, y)), 0);
        }
    }

    void dynamicSpacingIntegratesNarrowTiltDeclinationCurvesAcrossEventDensities()
    {
        // O pico de declinação (44,9° a 45,1°, cerca de 0,3 px de largura) é mais estreito
        // que a malha uniforme do segmento esparso e não coincide com nenhum evento denso;
        // só os pontos de quebra da curva o resolvem.
        const auto dynamics = BrushDynamics::fromText(QStringLiteral(
            "ref=20|opaque=1|opaque_multiply=1|hardness=1|radius_logarithmic=0"
            "|dabs_per_basic_radius=0 tilt_declination:0,0;44.9,0;45,200;45.1,0;90,0"
            "|dabs_per_actual_radius=0|dabs_per_second=0"));
        QVERIFY(dynamics);

        BrushSettings settings;
        settings.size = 20.0;
        settings.pressureSize = false;
        settings.antialias = false;
        settings.dynamics = dynamics;

        Stroke sparse(QSize(160, 64), settings, Qt::black);
        sparse.addPoint(QPointF(10.0, 32.0), 1.0, 0.0, 0.0, 0.0);
        sparse.addPoint(QPointF(138.0, 32.0), 1.0, 0.0, 0.0, 1.0);

        Stroke dense(QSize(160, 64), settings, Qt::black);
        for (int i = 0; i <= 128; ++i) {
            const qreal progress = i / 128.0;
            dense.addPoint(QPointF(10.0 + 128.0 * progress, 32.0), 1.0, 0.0, 0.0, progress);
        }

        QVERIFY(!sparse.bounds().isEmpty());
        QVERIFY(sparse.bounds().right() < 100);
        QVERIFY2(sparse.buffer() == dense.buffer(),
                 "Narrow tilt declination curves changed dynamic dab placement with event density.");
        QCOMPARE(sparse.bounds(), dense.bounds());
    }

    void dynamicSpacingIntegratesPressureAndTiltAcrossSparseSegments()
    {
        const auto dynamics = BrushDynamics::fromText(QStringLiteral(
            "ref=20|opaque=1|opaque_multiply=1|hardness=1|radius_logarithmic=0"
            "|dabs_per_basic_radius=0 pressure:0,0;1,1 tilt_ascension:0,0;90,1"
            "|dabs_per_actual_radius=0|dabs_per_second=0"));
        QVERIFY(dynamics);

        BrushSettings settings;
        settings.size = 20.0;
        settings.pressureSize = false;
        settings.antialias = false;
        settings.dynamics = dynamics;

        Stroke sparse(QSize(140, 64), settings, Qt::black);
        sparse.addPoint(QPointF(10.0, 32.0), 0.0, 0.0, 0.0, 0.0);
        sparse.addPoint(QPointF(110.0, 32.0), 1.0, 0.0, 90.0, 0.0);

        Stroke dense(QSize(140, 64), settings, Qt::black);
        for (int i = 0; i <= 64; ++i) {
            const qreal progress = i / 64.0;
            dense.addPoint(QPointF(10.0 + 100.0 * progress, 32.0),
                           progress, 0.0, 90.0 * progress, 0.0);
        }

        QVERIFY2(sparse.buffer() == dense.buffer(),
                 "Dynamic spacing changed with event density.");
        QCOMPARE(sparse.bounds(), dense.bounds());
    }

    // Rasteriza o SVG gerado reconstruindo cada <path> a partir dos próprios dados do
    // arquivo, sem depender de um renderizador SVG externo.
    static QImage rasterizeExportedSvg(const QByteArray &svg, const QSize &size)
    {
        QImage image = Document::blankImage(size);
        QPainter painter(&image);
        painter.setRenderHint(QPainter::Antialiasing);
        const QString text = QString::fromUtf8(svg);
        const QRegularExpression pathPattern(QStringLiteral("<path d=\"([^\"]*)\"([^>]*)/>"));
        const QRegularExpression commandPattern(QStringLiteral("([MLCZ])([^MLCZ]*)"));
        const QRegularExpression attributePattern(QStringLiteral("(\\S+)=\"([^\"]*)\""));
        auto matches = pathPattern.globalMatch(text);
        while (matches.hasNext()) {
            const auto match = matches.next();
            QPainterPath path;
            path.setFillRule(Qt::WindingFill);
            auto commands = commandPattern.globalMatch(match.captured(1));
            while (commands.hasNext()) {
                const auto command = commands.next();
                const QStringList v = command.captured(2).split(' ', Qt::SkipEmptyParts);
                const QChar kind = command.captured(1).at(0);
                if (kind == 'M' && v.size() == 2)
                    path.moveTo(v[0].toDouble(), v[1].toDouble());
                else if (kind == 'L' && v.size() == 2)
                    path.lineTo(v[0].toDouble(), v[1].toDouble());
                else if (kind == 'C' && v.size() == 6)
                    path.cubicTo(v[0].toDouble(), v[1].toDouble(), v[2].toDouble(),
                                 v[3].toDouble(), v[4].toDouble(), v[5].toDouble());
                else if (kind == 'Z')
                    path.closeSubpath();
            }
            QHash<QString, QString> attributes;
            auto found = attributePattern.globalMatch(match.captured(2));
            while (found.hasNext()) {
                const auto a = found.next();
                attributes.insert(a.captured(1), a.captured(2));
            }
            auto colorOf = [&](const QString &name) {
                QColor color(attributes.value(name));
                if (attributes.contains(name + QStringLiteral("-opacity")))
                    color.setAlphaF(attributes.value(name + QStringLiteral("-opacity")).toDouble());
                return color;
            };
            const bool filled = attributes.value(QStringLiteral("fill")) != QLatin1String("none");
            painter.setBrush(filled ? QBrush(colorOf(QStringLiteral("fill"))) : QBrush(Qt::NoBrush));
            if (attributes.contains(QStringLiteral("stroke")))
                painter.setPen(QPen(colorOf(QStringLiteral("stroke")),
                                    attributes.value(QStringLiteral("stroke-width")).toDouble(),
                                    Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            else
                painter.setPen(Qt::NoPen);
            painter.drawPath(path);
        }
        return image;
    }

    void svgExportReproducesTheRenderedVectorStrokes()
    {
        Document doc;
        doc.reset(QSize(120, 90), Qt::white);

        VectorStroke pressure;
        pressure.points = {{8, 20}, {40, 28}, {80, 20}, {112, 30}};
        pressure.width = 14;
        pressure.widths = {2, 14, 9, 3};
        pressure.color = QColor(30, 60, 200, 200);
        VectorStroke box;
        box.points = {{20, 45}, {60, 45}, {60, 80}, {20, 80}};
        box.width = 4;
        box.closed = true;
        box.filled = true;
        box.color = QColor(20, 150, 40, 180);
        VectorStroke outline;
        outline.points = {{70, 50}, {112, 50}, {112, 80}};
        outline.width = 5;
        outline.closed = true;
        outline.color = QColor(200, 30, 30);
        VectorStroke legacy;
        legacy.points = {{66, 62}, {80, 75}, {96, 62}, {108, 74}};
        legacy.width = 3;
        legacy.color = QColor(90, 20, 140);
        VectorStroke dot;
        dot.points = {{10, 60}};
        dot.width = 9;
        dot.color = Qt::black;

        const QVector<VectorStroke> strokes{pressure, box, outline, legacy, dot};
        const QImage image = VectorLayer::render(doc.size(), strokes);
        doc.addImageLayer(image, QPoint(), QStringLiteral("Traços"),
                          LayerObject::pack(strokes, image));

        SvgExport::Result result;
        QString error;
        QVERIFY2(SvgExport::build(doc, &result, &error), qPrintable(error));
        QCOMPARE(result.layers, 1);
        QCOMPARE(result.strokes, 5);
        QVERIFY(result.svg.startsWith("<?xml version=\"1.0\" encoding=\"UTF-8\"?>"));
        QVERIFY(result.svg.contains("viewBox=\"0 0 120 90\""));

        const QImage expected = VectorLayer::render(doc.size(), strokes);
        const QImage exported = rasterizeExportedSvg(result.svg, doc.size());
        int worst = 0;
        for (int y = 0; y < expected.height(); ++y) {
            for (int x = 0; x < expected.width(); ++x) {
                const QRgb a = expected.pixel(x, y);
                const QRgb b = exported.pixel(x, y);
                worst = qMax(worst, qAbs(qRed(a) - qRed(b)));
                worst = qMax(worst, qAbs(qGreen(a) - qGreen(b)));
                worst = qMax(worst, qAbs(qBlue(a) - qBlue(b)));
                worst = qMax(worst, qAbs(qAlpha(a) - qAlpha(b)));
            }
        }
        QVERIFY2(worst <= 24, qPrintable(QStringLiteral("Maior diferença por canal: %1").arg(worst)));
    }

    void svgExportKeepsLayerOrderGroupsOpacityAndBlend()
    {
        Document doc;
        doc.reset(QSize(60, 40), Qt::white);

        auto vectorLayer = [&](const QString &name, const QColor &color) {
            VectorStroke stroke;
            stroke.points = {{5, 5}, {50, 30}};
            stroke.width = 6;
            stroke.color = color;
            const QVector<VectorStroke> strokes{stroke};
            const QImage image = VectorLayer::render(doc.size(), strokes);
            doc.addImageLayer(image, QPoint(), name, LayerObject::pack(strokes, image));
            return doc.layerCount() - 1;
        };
        const int first = vectorLayer(QStringLiteral("Primeira & <um>"), Qt::red);
        const int second = vectorLayer(QStringLiteral("Segunda"), Qt::green);
        const int hidden = vectorLayer(QStringLiteral("Oculta"), Qt::blue);
        doc.setLayerVisible(hidden, false);
        doc.setLayerOpacity(first, 0.5);
        doc.setLayerBlend(second, QPainter::CompositionMode_Multiply);
        doc.setLayerBlend(first, QPainter::CompositionMode_DestinationOver);
        const int third = vectorLayer(QStringLiteral("Agrupada"), Qt::magenta);
        const int fourth = vectorLayer(QStringLiteral("Agrupada 2"), Qt::cyan);
        QVERIFY(doc.createGroup({third, fourth}, QStringLiteral("Pasta")));
        doc.setGroupOpacity(doc.layer(third).groupId, 0.25);

        SvgExport::Result result;
        QString error;
        QVERIFY2(SvgExport::build(doc, &result, &error), qPrintable(error));
        const QString svg = QString::fromUtf8(result.svg);
        QCOMPARE(result.layers, 4);
        QCOMPARE(svg.count(QStringLiteral("<g id=\"grupo-")), 1); // as duas camadas dividem a pasta
        QVERIFY(!svg.contains(QStringLiteral("camada-%1\"").arg(hidden + 1)));
        QVERIFY(svg.contains(QStringLiteral("Primeira &amp; &lt;um&gt;")));
        QVERIFY(svg.indexOf(QStringLiteral("camada-%1\"").arg(first + 1))
                < svg.indexOf(QStringLiteral("camada-%1\"").arg(second + 1)));
        QVERIFY(svg.contains(QStringLiteral("opacity=\"0.5\"")));
        QVERIFY(svg.contains(QStringLiteral("mix-blend-mode:multiply")));
        QVERIFY(svg.contains(QStringLiteral("opacity=\"0.25\" style=\"isolation:isolate\"")));
        // O modo DestinationOver não existe no CSS: a perda é informada.
        QVERIFY(result.notes.join('\n').contains(QStringLiteral("Primeira")));
        // A camada de fundo branca é de pixels e fica fora do SVG.
        QVERIFY(result.notes.join('\n').contains(QStringLiteral("pixels")));
    }

    void svgExportReportsUnsupportedFeaturesAndRefusesEmptyDocuments()
    {
        Document doc;
        doc.reset(QSize(30, 30), Qt::white);
        SvgExport::Result result;
        QString error;
        QVERIFY(!SvgExport::build(doc, &result, &error));
        QVERIFY(!error.isEmpty());

        VectorStroke stroke;
        stroke.points = {{3, 3}, {25, 25}};
        stroke.width = 4;
        const QVector<VectorStroke> strokes{stroke};
        const QImage image = VectorLayer::render(doc.size(), strokes);
        doc.addImageLayer(image, QPoint(), QStringLiteral("Traço"),
                          LayerObject::pack(strokes, image));
        const int index = doc.layerCount() - 1;
        LayerEffects effects;
        effects.shadowEnabled = true;
        doc.setLayerEffects(index, effects);
        QVERIFY(doc.addLayerMask(index));

        QVERIFY2(SvgExport::build(doc, &result, &error), qPrintable(error));
        const QString notes = result.notes.join('\n');
        QVERIFY(notes.contains(QStringLiteral("efeitos")));
        QVERIFY(notes.contains(QStringLiteral("máscara")));
    }

    void svgExportWritesAtomicallyAndExportImageDispatchesBySuffix()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        Document empty;
        empty.reset(QSize(20, 20), Qt::white);
        const QString path = dir.filePath("arte.svg");
        QFile existing(path);
        QVERIFY(existing.open(QIODevice::WriteOnly));
        existing.write("conteudo anterior");
        existing.close();
        QString error;
        QVERIFY(!FileIO::exportImage(empty, path, &error));
        QFile unchanged(path);
        QVERIFY(unchanged.open(QIODevice::ReadOnly));
        QCOMPARE(unchanged.readAll(), QByteArray("conteudo anterior"));
        unchanged.close();

        Document doc;
        doc.reset(QSize(20, 20), Qt::white);
        VectorStroke stroke;
        stroke.points = {{2, 2}, {18, 18}};
        stroke.width = 3;
        const QVector<VectorStroke> strokes{stroke};
        const QImage image = VectorLayer::render(doc.size(), strokes);
        doc.addImageLayer(image, QPoint(), QStringLiteral("Traço"),
                          LayerObject::pack(strokes, image));
        QStringList notes;
        QVERIFY2(SvgExport::save(doc, path, &error, &notes), qPrintable(error));
        QFile written(path);
        QVERIFY(written.open(QIODevice::ReadOnly));
        const QByteArray data = written.readAll();
        QVERIFY(data.contains("<svg"));
        QVERIFY(data.endsWith("</svg>\n"));
        QVERIFY(!notes.isEmpty()); // o fundo de pixels não entra
        QVERIFY2(FileIO::exportImage(doc, dir.filePath("via-export.svg"), &error), qPrintable(error));
        QVERIFY(QFileInfo::exists(dir.filePath("via-export.svg")));
    }

    void dynamicBrushRespondsToPressureWhilePointerIsStationary()
    {
        const auto dynamics = BrushDynamics::fromText(QStringLiteral(
            "ref=20|opaque=1|opaque_multiply=1|hardness=1"
            "|radius_logarithmic=0 pressure:0,0;1,0.8"
            "|dabs_per_basic_radius=0|dabs_per_actual_radius=0"
            "|dabs_per_second=120 pressure:0,0;1,1"));
        QVERIFY(dynamics);

        BrushSettings settings;
        settings.size = 20.0;
        settings.pressureSize = false;
        settings.antialias = false;
        settings.dynamics = dynamics;

        const QPointF stationaryPoint(32.0, 32.0);
        Stroke initial(QSize(64, 64), settings, Qt::black);
        initial.addPoint(stationaryPoint, 0.0);

        Stroke changingPressure(QSize(64, 64), settings, Qt::black);
        changingPressure.addPoint(stationaryPoint, 0.0);
        for (int i = 0; i < 48; ++i)
            changingPressure.addPoint(stationaryPoint, 1.0);

        auto verticalCoverage = [](const QImage &image) {
            int covered = 0;
            for (int y = 0; y < image.height(); ++y)
                covered += image.pixelColor(32, y).alpha() > 0;
            return covered;
        };
        QVERIFY2(verticalCoverage(changingPressure.buffer())
                     > verticalCoverage(initial.buffer()) + 1,
                 "Pressure changes without pointer movement did not update the dynamic brush.");
    }

    void dynamicBrushInterpolatesPressureAcrossSparseSegments()
    {
        const auto dynamics = BrushDynamics::fromText(QStringLiteral(
            "ref=20|opaque=1|opaque_multiply=1|hardness=1"
            "|radius_logarithmic=0 pressure:0,0;1,1.6|dabs_per_basic_radius=1"));
        QVERIFY(dynamics);

        BrushSettings settings;
        settings.size = 20.0;
        settings.pressureSize = false;
        settings.antialias = false;
        settings.dynamics = dynamics;

        Stroke stroke(QSize(140, 64), settings, Qt::black);
        stroke.addPoint(QPointF(10.0, 32.0), 0.0);
        stroke.addPoint(QPointF(110.0, 32.0), 1.0);

        auto thicknessAt = [&stroke](int x) {
            int thickness = 0;
            for (int y = 0; y < 64; ++y)
                thickness += stroke.buffer().pixelColor(x, y).alpha() > 0;
            return thickness;
        };
        QVERIFY(thicknessAt(100) > thicknessAt(20) + 2);
    }

    void dynamicBrushInterpolatesTiltAcrossSparseSegments()
    {
        const auto dynamics = BrushDynamics::fromText(QStringLiteral(
            "ref=20|opaque=1|opaque_multiply=1|hardness=1"
            "|radius_logarithmic=0 tilt_ascension:0,0;90,1.6|dabs_per_basic_radius=1"));
        QVERIFY(dynamics);

        BrushSettings settings;
        settings.size = 20.0;
        settings.pressureSize = false;
        settings.antialias = false;
        settings.dynamics = dynamics;

        Stroke stroke(QSize(140, 64), settings, Qt::black);
        stroke.addPoint(QPointF(10.0, 32.0), 1.0, 0.0, 0.0, 0.0);
        stroke.addPoint(QPointF(110.0, 32.0), 1.0, 0.0, 90.0, 0.0);

        auto thicknessAt = [&stroke](int x) {
            int thickness = 0;
            for (int y = 0; y < 64; ++y)
                thickness += stroke.buffer().pixelColor(x, y).alpha() > 0;
            return thickness;
        };
        QVERIFY(thicknessAt(100) > thicknessAt(20) + 2);
    }

    void dynamicBrushClampsExtremeBaseRadiusWithoutInvalidatingDabPosition()
    {
        const auto dynamics = BrushDynamics::fromText(QStringLiteral(
            "ref=20|opaque=1|opaque_multiply=1|hardness=1"
            "|radius_logarithmic=1e308 pressure:0,-1e308;1,-1e308"));
        QVERIFY(dynamics);

        BrushSettings settings;
        settings.size = 20.0;
        settings.pressureSize = false;
        settings.antialias = false;
        settings.dynamics = dynamics;

        Stroke stroke(QSize(64, 48), settings, Qt::black);
        stroke.addPoint(QPointF(32.0, 24.0), 1.0);

        // The evaluated radius is one pixel, but the unbounded base radius
        // would turn zero offsets into NaN through 0 * infinity.
        QVERIFY2(stroke.buffer().pixelColor(32, 24).alpha() > 0,
                 "An extreme imported base radius invalidated the initial dab position.");
    }

    void dynamicBrushCapsStampCountWithoutDroppingTheEndOfLongSegments()
    {
        const auto dynamics = BrushDynamics::fromText(QStringLiteral(
            "ref=20|opaque=1|opaque_multiply=1|hardness=1|dabs_per_actual_radius=8"));
        QVERIFY(dynamics);

        BrushSettings settings;
        settings.size = 20.0;
        settings.pressureSize = false;
        settings.dynamics = dynamics;

        Stroke stroke(QSize(1100, 48), settings, Qt::black);
        stroke.addPoint(QPointF(10.0, 24.0), 1.0);
        stroke.addPoint(QPointF(1010.0, 24.0), 1.0);

        // A cap of 400 stamps must still cover the entire segment. The old
        // implementation stopped around the first 400 requested dabs.
        QVERIFY2(stroke.buffer().pixelColor(850, 24).alpha() > 0,
                 "A capped dynamic stroke left its final segment unpainted.");
        QVERIFY(stroke.buffer().pixelColor(1008, 24).alpha() > 0);
    }

    void dynamicBrushHandlesExtremeDensityWithoutClumpingAtTheEnd()
    {
        const auto dynamics = BrushDynamics::fromText(QStringLiteral(
            "ref=20|opaque=1|opaque_multiply=1|hardness=1|dabs_per_actual_radius=1e305"));
        QVERIFY(dynamics);

        BrushSettings settings;
        settings.size = 20.0;
        settings.pressureSize = false;
        settings.dynamics = dynamics;

        Stroke stroke(QSize(1100, 48), settings, Qt::black);
        stroke.addPoint(QPointF(10.0, 24.0), 1.0);
        stroke.addPoint(QPointF(1010.0, 24.0), 1.0);

        // Intermediate multiplication must not overflow before division; the
        // 400 permitted stamps still need to cover the whole segment.
        QVERIFY2(stroke.buffer().pixelColor(500, 24).alpha() > 0,
                 "Extreme stamp density caused the dynamic stroke to collapse at its endpoint.");
        QVERIFY(stroke.buffer().pixelColor(850, 24).alpha() > 0);
        QVERIFY(stroke.buffer().pixelColor(1008, 24).alpha() > 0);
    }

    void dynamicBrushSaturatesUnrepresentableStampDensityInsteadOfSkippingSegment()
    {
        const auto dynamics = BrushDynamics::fromText(QStringLiteral(
            "ref=20|opaque=1|opaque_multiply=1|hardness=1|dabs_per_actual_radius=1e308"));
        QVERIFY(dynamics);

        BrushSettings settings;
        settings.size = 20.0;
        settings.pressureSize = false;
        settings.dynamics = dynamics;

        Stroke stroke(QSize(1100, 48), settings, Qt::black);
        stroke.addPoint(QPointF(10.0, 24.0), 1.0);
        stroke.addPoint(QPointF(1010.0, 24.0), 1.0);

        // A finite imported density can overflow when multiplied by distance.
        // It must saturate to the per-event cap, not drop every intermediate dab.
        QVERIFY2(stroke.buffer().pixelColor(500, 24).alpha() > 0,
                 "Overflowing stamp density caused the dynamic stroke to skip the segment.");
        QVERIFY(stroke.buffer().pixelColor(850, 24).alpha() > 0);
        QVERIFY(stroke.buffer().pixelColor(1008, 24).alpha() > 0);
    }

    void openBrushLibraryIsLoadedWithDynamics()
    {
        const auto open = BrushPresetStore::openLicensedPresets();
        QVERIFY(open.size() > 100);
        for (const BrushPreset &preset : open) {
            QVERIFY2(preset.settings.dynamics, qPrintable(preset.name));
            QVERIFY(preset.builtIn);
        }
    }

    void brushPresetsPersistAndCanBeReplacedOrRemoved()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString settingsPath = dir.filePath(QStringLiteral("brush-presets.ini"));

        {
            QSettings settings(settingsPath, QSettings::IniFormat);
            BrushPresetStore store(settings);
            const int builtIn = BrushPresetStore::builtInPresets().size();
            QVERIFY(builtIn >= 10);
            QCOMPARE(store.presets().size(), builtIn);
            QCOMPARE(presetNamed(store, "Textura de papel").name, QStringLiteral("Textura de papel"));
            QCOMPARE(presetNamed(store, "Textura de tela").name, QStringLiteral("Textura de tela"));
            QCOMPARE(presetNamed(store, "Textura de grãos").name, QStringLiteral("Textura de grãos"));
            QCOMPARE(presetNamed(store, "Textura de pontos").name, QStringLiteral("Textura de pontos"));
            QCOMPARE(static_cast<int>(presetNamed(store, "Textura de papel").settings.texturePattern),
                     static_cast<int>(BrushTexturePattern::Paper));
            QCOMPARE(static_cast<int>(presetNamed(store, "Textura de tela").settings.texturePattern),
                     static_cast<int>(BrushTexturePattern::Canvas));
            QCOMPARE(static_cast<int>(presetNamed(store, "Textura de grãos").settings.texturePattern),
                     static_cast<int>(BrushTexturePattern::Grain));
            QCOMPARE(static_cast<int>(presetNamed(store, "Textura de pontos").settings.texturePattern),
                     static_cast<int>(BrushTexturePattern::Dots));
            QCOMPARE(presetNamed(store, "Pincel básico").category, QStringLiteral("Básico"));
            QCOMPARE(presetNamed(store, "Pincel básico").settings.stabilizer, qreal(0.35));
            QCOMPARE(presetNamed(store, "Aerógrafo").category, QStringLiteral("Efeitos"));
            QCOMPARE(presetNamed(store, "Lápis de pixel").category, QStringLiteral("Pixel"));
            QCOMPARE(presetNamed(store, "Pincel quadrado").category, QStringLiteral("Formas"));

            BrushSettings custom;
            custom.size = 36;
            custom.opacity = 0.42;
            custom.hardness = 0.15;
            custom.pressureSize = false;
            custom.pressureOpacity = true;
            custom.pressureSizeMinimum = 63;
            custom.pressureOpacityMinimum = 37;
            custom.pressureCurve = PressureCurve::Sensitive;
            custom.rotationFollowsStylus = true;
            custom.rotationFollowsTilt = true;
            custom.rotationFollowsDirection = true;
            custom.antialias = false;
            custom.mirror = true;
            custom.spacing = 135;
            custom.scatterAmount = 64;
            custom.sizeVariation = 42;
            custom.rotationVariation = 67;
            custom.fadeStart = 125;
            custom.fadeEnd = 225;
            custom.stabilizer = 0.73;
            custom.scatterCount = 7;
            custom.texturePattern = BrushTexturePattern::Canvas;
            custom.textureIntensity = 76;
            custom.textureScale = 175;
            QImage customTexture(3, 2, QImage::Format_ARGB32);
            customTexture.fill(Qt::white);
            customTexture.setPixelColor(0, 0, Qt::black);
            custom.customTexture = customTexture;
            custom.tipRotation = 47;
            custom.tipShape = BrushTipShape::Diamond;
            QImage customTip(4, 4, QImage::Format_ARGB32);
            customTip.fill(Qt::transparent);
            customTip.setPixelColor(1, 1, Qt::white);
            customTip.setPixelColor(2, 1, Qt::white);
            custom.customTip = customTip;

            QVERIFY(store.save(QStringLiteral("Textura azul"), custom,
                               QStringLiteral("Efeitos")));
            QVERIFY(store.addCategory(QStringLiteral("Materiais")));
            QVERIFY(!store.addCategory(QStringLiteral("materiais")));
            QVERIFY(store.categories().contains(QStringLiteral("Materiais")));
            QVERIFY(store.setCategory(QStringLiteral("Textura azul"),
                                      QStringLiteral("Materiais")));
            QCOMPARE(store.presets().size(), BrushPresetStore::builtInPresets().size() + 1);
            QVERIFY(!store.save(QStringLiteral("   "), custom));
            QVERIFY(!store.save(QStringLiteral("Pincel básico"), custom));
            QVERIFY(!store.remove(QStringLiteral("Pincel básico")));

            custom.size = 48;
            QVERIFY(store.save(QStringLiteral("textura azul"), custom,
                               QStringLiteral("Materiais")));
            QVERIFY(!store.setCategory(QStringLiteral("Pincel básico"),
                                       QStringLiteral("Materiais")));
        }

        {
            QSettings settings(settingsPath, QSettings::IniFormat);
            BrushPresetStore store(settings);
            const QList<BrushPreset> presets = store.presets();
            QCOMPARE(presets.size(), BrushPresetStore::builtInPresets().size() + 1);
            QCOMPARE(presets.last().name, QStringLiteral("textura azul"));
            QCOMPARE(presets.last().category, QStringLiteral("Materiais"));
            QCOMPARE(presets.last().settings.size, qreal(48));
            QCOMPARE(presets.last().settings.opacity, qreal(0.42));
            QCOMPARE(presets.last().settings.hardness, qreal(0.15));
            QCOMPARE(presets.last().settings.spacing, qreal(135));
            QCOMPARE(presets.last().settings.scatterAmount, qreal(64));
            QCOMPARE(presets.last().settings.sizeVariation, qreal(42));
            QCOMPARE(presets.last().settings.rotationVariation, qreal(67));
            QCOMPARE(presets.last().settings.fadeStart, qreal(125));
            QCOMPARE(presets.last().settings.fadeEnd, qreal(225));
            QCOMPARE(presets.last().settings.stabilizer, qreal(0.73));
            QCOMPARE(static_cast<int>(presets.last().settings.texturePattern),
                     static_cast<int>(BrushTexturePattern::Canvas));
            QCOMPARE(presets.last().settings.textureIntensity, qreal(76));
            QCOMPARE(presets.last().settings.textureScale, qreal(175));
            QCOMPARE(presets.last().settings.customTexture.size(), QSize(3, 2));
            QCOMPARE(presets.last().settings.customTexture.pixelColor(0, 0),
                     QColor(Qt::black));
            QCOMPARE(presets.last().settings.customTexture.pixelColor(1, 0),
                     QColor(Qt::white));
            QCOMPARE(presets.last().settings.scatterCount, 7);
            QCOMPARE(presets.last().settings.tipRotation, qreal(47));
            QCOMPARE(static_cast<int>(presets.last().settings.tipShape),
                     static_cast<int>(BrushTipShape::Diamond));
            QCOMPARE(presets.last().settings.customTip.size(), QSize(4, 4));
            QVERIFY(presets.last().settings.customTip.pixelColor(1, 1).alpha() > 0);
            QCOMPARE(presets.last().settings.customTip.pixelColor(0, 0).alpha(), 0);
            QVERIFY(!presets.last().settings.pressureSize);
            QVERIFY(presets.last().settings.pressureOpacity);
            QCOMPARE(presets.last().settings.pressureSizeMinimum, qreal(63));
            QCOMPARE(presets.last().settings.pressureOpacityMinimum, qreal(37));
            QCOMPARE(presets.last().settings.pressureCurve, PressureCurve::Sensitive);
            QVERIFY(presets.last().settings.rotationFollowsStylus);
            QVERIFY(presets.last().settings.rotationFollowsTilt);
            QVERIFY(presets.last().settings.rotationFollowsDirection);
            QVERIFY(!presets.last().settings.antialias);
            QVERIFY(presets.last().settings.mirror);

            QVERIFY(store.remove(QStringLiteral("TEXTURA AZUL")));
            QVERIFY(!store.remove(QStringLiteral("Textura azul")));
            QCOMPARE(store.presets().size(), BrushPresetStore::builtInPresets().size());
        }
    }

    void fillStopsAtBorders()
    {
        QImage image = Document::blankImage(QSize(20, 20));
        QPainter p(&image);
        p.fillRect(10, 0, 1, 20, Qt::black);
        p.end();
        const FillResult r = floodFill(image, image, QPoint(2, 2), Qt::red, 0);
        QCOMPARE(r.area, QRect(0, 0, 12, 20));
        QCOMPARE(r.pixels.pixelColor(11, 5).alpha(), 0); // não atravessa a linha
        QCOMPARE(r.pixels.pixelColor(9, 19), QColor(Qt::red));
        QVERIFY(floodFill(image, image, QPoint(50, 50), Qt::red, 0).area.isEmpty());
    }

    void fillGapClosureSealsSmallOpenContours()
    {
        QImage image = Document::blankImage(QSize(11, 11));
        image.fill(Qt::white);
        QPainter painter(&image);
        painter.fillRect(2, 2, 3, 1, Qt::black);
        painter.fillRect(6, 2, 3, 1, Qt::black); // abertura de um pixel no topo
        painter.fillRect(2, 3, 1, 6, Qt::black);
        painter.fillRect(8, 3, 1, 6, Qt::black);
        painter.fillRect(2, 8, 7, 1, Qt::black);
        painter.end();

        const FillResult leaked = floodFill(image, image, QPoint(5, 5), Qt::red, 0);
        QVERIFY(leaked.area.contains(QPoint(0, 0)));
        const FillResult sealed = floodFill(image, image, QPoint(5, 5), Qt::red, 0, 1);
        QVERIFY(!sealed.area.isEmpty());
        QVERIFY(!sealed.area.contains(QPoint(0, 0)));
        QCOMPARE(sealed.pixels.pixelColor(QPoint(5 - sealed.area.x(), 5 - sealed.area.y())),
                 QColor(Qt::red));
        QCOMPARE(sealed.pixels.pixelColor(QPoint(0, 0)), QColor(Qt::white));

        const QPainterPath outline = regionOutline(image, QPoint(5, 5), 0, 1);
        QVERIFY(!outline.isEmpty());
        QVERIFY(outline.contains(QPointF(5.5, 5.5)));
    }

    void fillLeavesNoHaloOnSoftEdges()
    {
        QImage image = Document::blankImage(QSize(60, 60));
        QPainter p(&image);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(Qt::black, 4));
        p.drawEllipse(QPointF(30, 30), 20, 20);
        p.end();
        const FillResult r = floodFill(image, image, QPoint(30, 30), Qt::red, 24);
        QVERIFY(!r.area.isEmpty());
        QVERIFY(r.area.contains(QPoint(30, 30)));
        QCOMPARE(r.pixels.size(), r.area.size());

        // Verifica do centro até o limite recortado sem acessar fora da imagem.
        const int rightEdge = qMin(50, r.area.right());
        for (int x = 30; x <= rightEdge; ++x) {
            const QPoint local(x - r.area.x(), 30 - r.area.y());
            QVERIFY(r.pixels.rect().contains(local));
            QCOMPARE(r.pixels.pixelColor(local).alpha(), 255);
        }
    }

    void clippingShowsOnlyOverBaseAndSurvivesSaving()
    {
        Document doc;
        doc.reset(QSize(20, 10), Qt::transparent);
        QImage blue(10, 10, QImage::Format_ARGB32_Premultiplied);
        blue.fill(Qt::blue);
        doc.replacePixels(0, QRect(0, 0, 10, 10), blue, "base");
        QImage red(20, 10, QImage::Format_ARGB32_Premultiplied);
        red.fill(Qt::red);
        doc.replacePixels(1, doc.rect(), red, "tinta");
        doc.setLayerClipping(1, true);
        QVERIFY(doc.layer(0).id != 0);
        QCOMPARE(doc.layer(1).clippingBaseId, doc.layer(0).id);
        QCOMPARE(doc.composite().pixelColor(5, 5), QColor(Qt::red));
        QCOMPARE(doc.composite().pixelColor(15, 5).alpha(), 0);

        QTemporaryDir dir;
        QString error;
        QVERIFY(FileIO::saveProject(doc, dir.filePath("r.aris"), &error));
        Document loaded;
        QVERIFY(FileIO::loadProject(loaded, dir.filePath("r.aris"), &error));
        QVERIFY(loaded.layer(1).clipping);
        QCOMPARE(loaded.layer(0).id, doc.layer(0).id);
        QCOMPARE(loaded.layer(1).id, doc.layer(1).id);
        QCOMPARE(loaded.layer(1).clippingBaseId, loaded.layer(0).id);

        const QImage before = doc.composite();
        doc.mergeDown();
        QCOMPARE(doc.composite(), before);
    }

    void severalClippedLayersReuseTheSameBaseWithoutChangingComposition()
    {
        const QSize size(10, 8);
        Layer base;
        base.name = QStringLiteral("Base");
        base.image = Document::blankImage(size);
        base.image.fill(Qt::transparent);
        base.image.setPixelColor(2, 2, QColor(35, 80, 210, 128));
        base.image.setPixelColor(3, 2, QColor(35, 80, 210, 255));
        base.opacity = 0.7;

        Layer red;
        red.name = QStringLiteral("Vermelho recortado");
        red.image = Document::blankImage(size);
        red.image.fill(QColor(220, 35, 45, 210));
        red.opacity = 0.85;
        red.clipping = true;

        Layer green;
        green.name = QStringLiteral("Verde recortado");
        green.image = Document::blankImage(size);
        green.image.fill(QColor(30, 190, 90, 175));
        green.opacity = 0.55;
        green.clipping = true;

        Layer yellow;
        yellow.name = QStringLiteral("Amarelo recortado");
        yellow.image = Document::blankImage(size);
        yellow.image.fill(QColor(245, 205, 35, 130));
        yellow.opacity = 0.35;
        yellow.clipping = true;

        const QVector<Layer> layers{base, red, green, yellow};
        Document doc;
        doc.load(size, layers);

        QImage expected = Document::blankImage(size);
        {
            QPainter painter(&expected);
            painter.setOpacity(base.opacity);
            painter.drawImage(0, 0, base.image);
        }
        for (const Layer &layer : {red, green, yellow}) {
            QImage clipped = layer.image.copy();
            {
                QPainter mask(&clipped);
                mask.setCompositionMode(QPainter::CompositionMode_DestinationIn);
                mask.drawImage(0, 0, base.image);
            }
            QPainter painter(&expected);
            painter.setOpacity(layer.opacity * base.opacity);
            painter.setCompositionMode(layer.blend);
            painter.drawImage(0, 0, clipped);
        }

        const QImage actual = doc.composite();
        QCOMPARE(actual, expected);
        QCOMPARE(actual.pixelColor(2, 2), expected.pixelColor(2, 2));
        QCOMPARE(actual.pixelColor(3, 2), expected.pixelColor(3, 2));
        QCOMPARE(actual.pixelColor(8, 5).alpha(), 0);
    }

    void adjustmentLayersCannotReceiveClippingMasks()
    {
        const QSize size(5, 3);
        Layer base;
        base.name = QStringLiteral("Base raster");
        base.image = Document::blankImage(size);
        base.image.fill(Qt::white);

        Layer adjustment;
        adjustment.name = QStringLiteral("Ajuste");
        adjustment.image = Document::blankImage(size);
        adjustment.adjustmentLayer = true;
        adjustment.clipping = true;

        Document doc;
        doc.load(size, {base, adjustment});
        QVERIFY(!doc.layer(1).clipping);
        QCOMPARE(doc.layer(1).clippingBaseId, quint64(0));
        QVERIFY(!doc.setLayerClippingBase(1, doc.layer(0).id));
        doc.setLayerClipping(1, true);
        QVERIFY(!doc.layer(1).clipping);
    }

    void clippedChainsSkipAdjustmentLayersAndKeepTheirOwnBases()
    {
        const QSize size(4, 2);
        QVector<Layer> layers;

        Layer firstBase;
        firstBase.name = QStringLiteral("Base esquerda");
        firstBase.image = Document::blankImage(size);
        firstBase.image.fill(Qt::transparent);
        for (int y = 0; y < size.height(); ++y) {
            for (int x = 0; x < 2; ++x)
                firstBase.image.setPixelColor(x, y, Qt::white);
        }
        layers.append(firstBase);

        Layer adjustment;
        adjustment.name = QStringLiteral("Ajuste intermediário");
        adjustment.image = Document::blankImage(size);
        adjustment.image.fill(Qt::transparent);
        adjustment.adjustmentLayer = true;
        adjustment.adjustments.enabled = false;
        layers.append(adjustment);

        Layer blue;
        blue.name = QStringLiteral("Azul recortado");
        blue.image = Document::blankImage(size);
        blue.image.fill(Qt::blue);
        blue.clipping = true;
        layers.append(blue);

        Layer red;
        red.name = QStringLiteral("Vermelho recortado");
        red.image = Document::blankImage(size);
        red.image.fill(Qt::red);
        red.clipping = true;
        layers.append(red);

        Layer secondBase;
        secondBase.name = QStringLiteral("Base direita");
        secondBase.image = Document::blankImage(size);
        secondBase.image.fill(Qt::transparent);
        for (int y = 0; y < size.height(); ++y) {
            for (int x = 2; x < size.width(); ++x)
                secondBase.image.setPixelColor(x, y, Qt::green);
        }
        layers.append(secondBase);

        Layer yellow;
        yellow.name = QStringLiteral("Amarelo recortado");
        yellow.image = Document::blankImage(size);
        yellow.image.fill(Qt::yellow);
        yellow.clipping = true;
        layers.append(yellow);

        Document doc;
        doc.load(size, layers);

        const QImage composed = doc.composite();
        QCOMPARE(composed.pixelColor(0, 0), QColor(Qt::red));
        QCOMPARE(composed.pixelColor(1, 1), QColor(Qt::red));
        QCOMPARE(composed.pixelColor(2, 0), QColor(Qt::yellow));
        QCOMPARE(composed.pixelColor(3, 1), QColor(Qt::yellow));
        QCOMPARE(composed.pixelColor(1, 0).alpha(), 255);
        QCOMPARE(composed.pixelColor(2, 0).alpha(), 255);
    }

    void independentClippingBaseSurvivesReorderingAndProjectRoundTrip()
    {
        const QSize size(8, 4);
        Layer leftBase;
        leftBase.name = QStringLiteral("Base esquerda");
        leftBase.image = Document::blankImage(size);
        for (int y = 0; y < size.height(); ++y) {
            for (int x = 0; x < 4; ++x)
                leftBase.image.setPixelColor(x, y, Qt::white);
        }

        Layer rightBase;
        rightBase.name = QStringLiteral("Base direita");
        rightBase.image = Document::blankImage(size);
        for (int y = 0; y < size.height(); ++y) {
            for (int x = 4; x < size.width(); ++x)
                rightBase.image.setPixelColor(x, y, Qt::green);
        }

        Layer ink;
        ink.name = QStringLiteral("Tinta vinculada à base esquerda");
        ink.image = Document::blankImage(size);
        ink.image.fill(Qt::blue);

        Document doc;
        doc.load(size, {leftBase, rightBase, ink});
        const quint64 leftBaseId = doc.layer(0).id;
        const quint64 rightBaseId = doc.layer(1).id;
        const quint64 inkId = doc.layer(2).id;
        QVERIFY(leftBaseId != 0);
        QVERIFY(rightBaseId != 0);
        QVERIFY(inkId != 0);
        QVERIFY(leftBaseId != rightBaseId);
        QVERIFY(leftBaseId != inkId);
        QVERIFY(rightBaseId != inkId);

        QVERIFY(doc.setLayerClippingBase(2, rightBaseId));
        QCOMPARE(doc.layer(2).clippingBaseId, rightBaseId);
        QCOMPARE(clippingBase(doc.layers(), 2), 1);
        QCOMPARE(doc.composite().pixelColor(1, 1), QColor(Qt::white));
        QCOMPARE(doc.composite().pixelColor(6, 1), QColor(Qt::blue));

        QVERIFY(doc.setLayerClippingBase(2, leftBaseId));
        QCOMPARE(doc.layer(2).clippingBaseId, leftBaseId);
        QCOMPARE(clippingBase(doc.layers(), 2), 0);
        QCOMPARE(doc.composite().pixelColor(1, 1), QColor(Qt::blue));
        QCOMPARE(doc.composite().pixelColor(6, 1), QColor(Qt::green));

        doc.undoStack()->undo();
        QCOMPARE(doc.layer(2).clippingBaseId, rightBaseId);
        QCOMPARE(doc.composite().pixelColor(1, 1), QColor(Qt::white));
        QCOMPARE(doc.composite().pixelColor(6, 1), QColor(Qt::blue));
        doc.undoStack()->redo();
        QCOMPARE(doc.layer(2).clippingBaseId, leftBaseId);

        // A base vizinha muda de posição, mas o vínculo continua apontando
        // para a mesma camada identificada, não para o novo vizinho.
        QVERIFY(doc.moveLayerTo(1, 2, true));
        QCOMPARE(doc.layer(1).id, inkId);
        QCOMPARE(doc.layer(1).clippingBaseId, leftBaseId);
        QCOMPARE(clippingBase(doc.layers(), 1), 0);
        const QImage expected = doc.composite();
        QCOMPARE(expected.pixelColor(1, 1), QColor(Qt::blue));
        QCOMPARE(expected.pixelColor(6, 1), QColor(Qt::green));

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("recorte-independente.aris"));
        QString error;
        QVERIFY2(FileIO::saveProject(doc, path, &error), qPrintable(error));

        Document loaded;
        QVERIFY2(FileIO::loadProject(loaded, path, &error), qPrintable(error));
        QCOMPARE(loaded.layer(0).id, leftBaseId);
        QCOMPARE(loaded.layer(1).id, inkId);
        QCOMPARE(loaded.layer(1).clippingBaseId, leftBaseId);
        QCOMPARE(clippingBase(loaded.layers(), 1), 0);
        QCOMPARE(loaded.composite(), expected);
    }

    void deletingIndependentClippingBaseRebindsToNearestValidBase()
    {
        const QSize size(8, 4);
        Layer fallbackBase;
        fallbackBase.name = QStringLiteral("Base de segurança");
        fallbackBase.image = Document::blankImage(size);
        fallbackBase.image.fill(Qt::transparent);
        for (int y = 0; y < size.height(); ++y) {
            for (int x = 0; x < 4; ++x)
                fallbackBase.image.setPixelColor(x, y, Qt::white);
        }

        Layer explicitBase;
        explicitBase.name = QStringLiteral("Base escolhida");
        explicitBase.image = Document::blankImage(size);
        explicitBase.image.fill(Qt::transparent);
        for (int y = 0; y < size.height(); ++y) {
            for (int x = 4; x < size.width(); ++x)
                explicitBase.image.setPixelColor(x, y, Qt::green);
        }

        Layer ink;
        ink.name = QStringLiteral("Tinta dependente");
        ink.image = Document::blankImage(size);
        ink.image.fill(Qt::red);

        Document doc;
        doc.load(size, {fallbackBase, explicitBase, ink});
        const quint64 fallbackId = doc.layer(0).id;
        const quint64 explicitId = doc.layer(1).id;
        const quint64 inkId = doc.layer(2).id;
        QVERIFY(doc.setLayerClippingBase(2, explicitId));
        QCOMPARE(doc.layer(2).clippingBaseId, explicitId);
        QCOMPARE(doc.composite().pixelColor(1, 1), QColor(Qt::white));
        QCOMPARE(doc.composite().pixelColor(6, 1), QColor(Qt::red));

        // Excluir a base escolhida não pode deixar a tinta sem máscara nem
        // apontando para um ID inexistente: o vínculo migra para a base
        // raster válida mais próxima abaixo.
        doc.setActiveIndex(1);
        doc.removeLayer();
        QCOMPARE(doc.layerCount(), 2);
        QCOMPARE(doc.layer(1).id, inkId);
        QVERIFY(doc.layer(1).clipping);
        QCOMPARE(doc.layer(1).clippingBaseId, fallbackId);
        QCOMPARE(clippingBase(doc.layers(), 1), 0);
        QCOMPARE(doc.composite().pixelColor(1, 1), QColor(Qt::red));
        QCOMPARE(doc.composite().pixelColor(6, 1).alpha(), 0);

        doc.undoStack()->undo();
        QCOMPARE(doc.layerCount(), 3);
        QCOMPARE(doc.layer(1).id, explicitId);
        QCOMPARE(doc.layer(2).id, inkId);
        QCOMPARE(doc.layer(2).clippingBaseId, explicitId);
        QCOMPARE(clippingBase(doc.layers(), 2), 1);
        QCOMPARE(doc.composite().pixelColor(1, 1), QColor(Qt::white));
        QCOMPARE(doc.composite().pixelColor(6, 1), QColor(Qt::red));

        doc.undoStack()->redo();
        QCOMPARE(doc.layerCount(), 2);
        QCOMPARE(doc.layer(1).clippingBaseId, fallbackId);
        QCOMPARE(clippingBase(doc.layers(), 1), 0);
        QCOMPARE(doc.composite().pixelColor(1, 1), QColor(Qt::red));
        QCOMPARE(doc.composite().pixelColor(6, 1).alpha(), 0);

        // A referência alternativa precisa sobreviver também ao formato nativo,
        // não apenas às operações de histórico em memória.
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("base-alternativa.aris"));
        QString error;
        QVERIFY2(FileIO::saveProject(doc, path, &error), qPrintable(error));
        Document loaded;
        QVERIFY2(FileIO::loadProject(loaded, path, &error), qPrintable(error));
        QCOMPARE(loaded.layerCount(), 2);
        QCOMPARE(loaded.layer(0).id, fallbackId);
        QCOMPARE(loaded.layer(1).id, inkId);
        QCOMPARE(loaded.layer(1).clippingBaseId, fallbackId);
        QCOMPARE(clippingBase(loaded.layers(), 1), 0);
        QCOMPARE(loaded.composite(), doc.composite());
    }

    void mergeDownPreservesIndependentClippingBaseAndOpacity()
    {
        const QSize size(8, 4);
        Layer leftBase;
        leftBase.name = QStringLiteral("Base de referência");
        leftBase.image = Document::blankImage(size);
        for (int y = 0; y < size.height(); ++y) {
            for (int x = 0; x < 4; ++x)
                leftBase.image.setPixelColor(x, y, Qt::white);
        }
        leftBase.opacity = 0.6;

        Layer adjacentBase;
        adjacentBase.name = QStringLiteral("Camada imediatamente abaixo");
        adjacentBase.image = Document::blankImage(size);
        for (int y = 0; y < size.height(); ++y) {
            for (int x = 4; x < size.width(); ++x)
                adjacentBase.image.setPixelColor(x, y, Qt::green);
        }
        adjacentBase.opacity = 0.9;

        Layer ink;
        ink.name = QStringLiteral("Tinta recortada");
        ink.image = Document::blankImage(size);
        ink.image.fill(Qt::blue);
        ink.opacity = 0.75;

        Document doc;
        doc.load(size, {leftBase, adjacentBase, ink});
        QVERIFY(doc.setLayerClippingBase(2, doc.layer(0).id));
        const QImage before = doc.composite();

        doc.mergeDown();
        QCOMPARE(doc.composite(), before);
        QVERIFY(!doc.layer(1).clipping);
        QCOMPARE(doc.layer(1).clippingBaseId, quint64(0));
    }

    void mergeDownKeepsClippedContentHiddenWhenItsBaseIsHidden()
    {
        const QSize size(6, 3);
        Layer base;
        base.name = QStringLiteral("Base oculta");
        base.image = Document::blankImage(size);
        base.image.fill(Qt::white);
        base.visible = false;

        Layer ink;
        ink.name = QStringLiteral("Tinta recortada");
        ink.image = Document::blankImage(size);
        ink.image.fill(Qt::blue);
        ink.clipping = true;

        Document doc;
        doc.load(size, {base, ink});
        const QImage before = doc.composite();
        QCOMPARE(before.pixelColor(2, 1).alpha(), 0);
        doc.mergeDown();
        QCOMPARE(doc.composite(), before);
        QCOMPARE(doc.composite().pixelColor(2, 1).alpha(), 0);
    }

    void legacyClippingGetsStableBaseIdentityWhenLoaded()
    {
        const QSize size(6, 3);
        Layer base;
        base.name = QStringLiteral("Base antiga");
        base.image = Document::blankImage(size);
        base.image.fill(Qt::white);

        Layer clipped;
        clipped.name = QStringLiteral("Tinta antiga");
        clipped.image = Document::blankImage(size);
        clipped.image.fill(Qt::red);
        clipped.clipping = true;

        Document doc;
        doc.load(size, {base, clipped});
        QVERIFY(doc.layer(0).id != 0);
        QVERIFY(doc.layer(1).id != 0);
        QCOMPARE(doc.layer(1).clippingBaseId, doc.layer(0).id);
        QCOMPARE(clippingBase(doc.layers(), 1), 0);
        QCOMPARE(doc.composite().pixelColor(2, 1), QColor(Qt::red));
    }

    void layerMaskCanBeInitializedFromGrayscaleCoverageInOneUndoStep()
    {
        Document doc;
        doc.reset(QSize(5, 4), Qt::white);
        const int historyBefore = doc.undoStack()->count();

        QImage initialMask(5, 4, QImage::Format_ARGB32_Premultiplied);
        initialMask.fill(Qt::black);
        initialMask.setPixelColor(2, 1, QColor(128, 128, 128));
        initialMask.setPixelColor(3, 2, Qt::white);

        QImage invalidSize(2, 2, QImage::Format_ARGB32_Premultiplied);
        invalidSize.fill(Qt::white);
        QVERIFY(!doc.addLayerMask(1, invalidSize));
        QCOMPARE(doc.undoStack()->count(), historyBefore);

        QVERIFY(doc.addLayerMask(1, initialMask));
        // Máscaras de seleção já nativas compartilham o buffer até que uma
        // das imagens seja modificada (copy-on-write do QImage).
        QCOMPARE(doc.layer(1).mask.cacheKey(), initialMask.cacheKey());
        QCOMPARE(doc.undoStack()->count(), historyBefore + 1);
        QCOMPARE(qRed(doc.layer(1).mask.pixel(0, 0)), 0);
        QVERIFY(qAbs(qRed(doc.layer(1).mask.pixel(2, 1)) - 128) <= 1);
        QCOMPARE(qRed(doc.layer(1).mask.pixel(3, 2)), 255);

        doc.undoStack()->undo();
        QVERIFY(doc.layer(1).mask.isNull());
        doc.undoStack()->redo();
        QVERIFY(!doc.layer(1).mask.isNull());
        QCOMPARE(qRed(doc.layer(1).mask.pixel(2, 1)), 128);
    }

    void partialCompositionCropsFullLayerReplacementBeforeApplyingMask()
    {
        const QSize size(8, 6);
        const QRect area(2, 1, 4, 3);

        Layer background;
        background.name = QStringLiteral("Fundo");
        background.image = Document::blankImage(size);
        background.image.fill(QColor(25, 55, 110));

        Layer artwork;
        artwork.name = QStringLiteral("Arte");
        artwork.image = Document::blankImage(size);
        artwork.image.fill(Qt::red);
        artwork.mask = Document::blankImage(size);
        artwork.mask.fill(Qt::white);
        artwork.mask.setPixelColor(2, 1, Qt::black);
        artwork.mask.setPixelColor(3, 2, QColor(128, 128, 128));

        QImage replacement = Document::blankImage(size);
        replacement.fill(Qt::green);

        QImage actual = Document::blankImage(area.size());
        {
            QPainter painter(&actual);
            composeLayers(painter, {background, artwork}, {}, area, 1, &replacement);
        }

        QImage expected = background.image.copy(area);
        QImage maskedReplacement = replacement.copy(area);
        for (int y = 0; y < maskedReplacement.height(); ++y) {
            for (int x = 0; x < maskedReplacement.width(); ++x) {
                QColor pixel = maskedReplacement.pixelColor(x, y);
                pixel.setAlpha(artwork.mask.pixelColor(area.topLeft() + QPoint(x, y)).red());
                maskedReplacement.setPixelColor(x, y, pixel);
            }
        }
        {
            QPainter painter(&expected);
            painter.drawImage(0, 0, maskedReplacement);
        }

        QCOMPARE(actual, expected);
    }

    void layerMasksModifyCompositeAndSupportUndoRedo()
    {
        Document doc;
        doc.reset(QSize(4, 4), Qt::white);
        QImage red(4, 4, QImage::Format_ARGB32_Premultiplied);
        red.fill(Qt::red);
        doc.replacePixels(1, doc.rect(), red, QStringLiteral("Camada vermelha"));
        const QImage fullyVisible = doc.composite();

        QVERIFY(doc.addLayerMask(1));
        QVERIFY(!doc.layer(1).mask.isNull());
        QCOMPARE(doc.layer(1).mask.size(), doc.size());
        QCOMPARE(doc.composite(), fullyVisible);

        QImage mask = doc.layer(1).mask.copy();
        mask.fill(Qt::black);
        mask.setPixelColor(1, 1, QColor(128, 128, 128));
        mask.setPixelColor(2, 2, Qt::white);
        doc.replaceMaskPixels(1, doc.rect(), mask, QStringLiteral("Pintar máscara"));

        QCOMPARE(doc.composite().pixelColor(0, 0), QColor(Qt::white));
        QVERIFY(doc.composite().pixelColor(1, 1).red() > 250);
        QVERIFY(doc.composite().pixelColor(1, 1).green() > 100);
        QCOMPARE(doc.composite().pixelColor(2, 2), QColor(Qt::red));

        doc.undoStack()->undo();
        QCOMPARE(doc.composite(), fullyVisible);
        doc.undoStack()->redo();
        QCOMPARE(doc.composite().pixelColor(0, 0), QColor(Qt::white));

        QVERIFY(doc.invertLayerMask(1));
        QCOMPARE(doc.composite().pixelColor(0, 0), QColor(Qt::red));
        QCOMPARE(doc.composite().pixelColor(2, 2), QColor(Qt::white));
        doc.setLayerMaskEnabled(1, false);
        QCOMPARE(doc.composite(), fullyVisible);
        doc.undoStack()->undo();
        QCOMPARE(doc.composite().pixelColor(0, 0), QColor(Qt::red));

        QVERIFY(doc.removeLayerMask(1));
        QVERIFY(doc.layer(1).mask.isNull());
        QCOMPARE(doc.composite(), fullyVisible);
        doc.undoStack()->undo();
        QVERIFY(!doc.layer(1).mask.isNull());
        QCOMPARE(doc.composite().pixelColor(0, 0), QColor(Qt::red));
    }

    void applyingLayerMaskBakesIntoRasterPixelsAndSupportsUndoRedo()
    {
        Document doc;
        doc.reset(QSize(5, 4), Qt::white);
        QImage art(5, 4, QImage::Format_ARGB32_Premultiplied);
        art.fill(QColor(180, 60, 25, 255));
        art.setPixelColor(0, 0, QColor(180, 60, 25, 128));
        doc.replacePixels(1, doc.rect(), art, QStringLiteral("Pintura base"));
        QVERIFY(doc.addLayerMask(1));

        QImage mask = doc.layer(1).mask.copy();
        mask.fill(Qt::white);
        mask.setPixelColor(0, 0, QColor(128, 128, 128));
        mask.setPixelColor(1, 1, Qt::black);
        mask.setPixelColor(2, 2, QColor(128, 128, 128));
        doc.replaceMaskPixels(1, doc.rect(), mask, QStringLiteral("Máscara gradual"));

        const QImage beforeComposite = doc.composite();
        const QImage beforePixels = doc.layer(1).image;
        const QImage beforeMask = doc.layer(1).mask;

        QVERIFY(doc.applyLayerMask(1));
        QVERIFY(doc.layer(1).mask.isNull());
        QCOMPARE(doc.composite(), beforeComposite);
        QVERIFY(doc.layer(1).image != beforePixels);
        QCOMPARE(qAlpha(doc.layer(1).image.pixel(1, 1)), 0);
        QCOMPARE(qAlpha(doc.layer(1).image.pixel(0, 0)), 64);

        doc.undoStack()->undo();
        QCOMPARE(doc.layer(1).image, beforePixels);
        QCOMPARE(doc.layer(1).mask, beforeMask);
        QCOMPARE(doc.composite(), beforeComposite);

        doc.undoStack()->redo();
        QVERIFY(doc.layer(1).mask.isNull());
        QCOMPARE(doc.composite(), beforeComposite);
    }

    void applyingLayerMaskRejectsInactiveOrNonRasterTargets()
    {
        Document doc;
        doc.reset(QSize(5, 4), Qt::white);
        QVERIFY(doc.addLayerMask(1));
        doc.setLayerMaskEnabled(1, false);
        QVERIFY(!doc.applyLayerMask(1));
        QVERIFY(!doc.layer(1).mask.isNull());

        doc.setLayerMaskEnabled(1, true);
        doc.addAdjustmentLayer();
        const int adjustment = doc.activeIndex();
        QVERIFY(doc.layer(adjustment).adjustmentLayer);
        QVERIFY(doc.addLayerMask(adjustment));
        QVERIFY(!doc.applyLayerMask(adjustment));
        QVERIFY(!doc.layer(adjustment).mask.isNull());

        doc.setLayerLocked(1, true);
        QVERIFY(!doc.applyLayerMask(1));
        QVERIFY(!doc.layer(1).mask.isNull());
    }

    void mergingLayerMasksBakesThemIntoPixels()
    {
        Document doc;
        doc.reset(QSize(6, 4), Qt::white);
        QImage red(6, 4, QImage::Format_ARGB32_Premultiplied);
        red.fill(Qt::red);
        doc.replacePixels(1, doc.rect(), red, QStringLiteral("Camada vermelha"));
        QVERIFY(doc.addLayerMask(1));
        QImage mask = doc.layer(1).mask.copy();
        mask.fill(Qt::black);
        for (int y = 0; y < mask.height(); ++y) {
            for (int x = 3; x < mask.width(); ++x)
                mask.setPixelColor(x, y, Qt::white);
        }
        doc.replaceMaskPixels(1, doc.rect(), mask, QStringLiteral("Metade oculta"));
        const QImage before = doc.composite();

        doc.mergeDown();
        QCOMPARE(doc.layerCount(), 1);
        QVERIFY(doc.layer(0).mask.isNull());
        QCOMPARE(doc.composite(), before);

        doc.undoStack()->undo();
        QCOMPARE(doc.layerCount(), 2);
        QVERIFY(!doc.layer(1).mask.isNull());
        QCOMPARE(doc.composite(), before);
        doc.undoStack()->redo();
        QCOMPARE(doc.composite(), before);
    }

    void croppedDocumentsKeepTheirLayerMasks()
    {
        Document doc;
        doc.reset(QSize(8, 6), Qt::white);
        QVERIFY(doc.addLayerMask(1));
        QImage mask = doc.layer(1).mask.copy();
        mask.fill(Qt::black);
        mask.setPixelColor(4, 3, Qt::white);
        doc.replaceMaskPixels(1, doc.rect(), mask, QStringLiteral("Máscara pontual"));
        const QImage before = doc.layer(1).mask;
        QVERIFY(doc.cropToRect(QRect(2, 1, 4, 4)));
        QCOMPARE(doc.layer(1).mask.size(), QSize(4, 4));
        QCOMPARE(doc.layer(1).mask.pixelColor(2, 2), QColor(Qt::white));
        doc.undoStack()->undo();
        QCOMPARE(doc.layer(1).mask, before);
    }

    void duplicatingLayerKeepsItsIndependentMask()
    {
        Document doc;
        doc.reset(QSize(5, 5), Qt::white);
        QVERIFY(doc.addLayerMask(1));
        QImage mask = doc.layer(1).mask.copy();
        mask.fill(Qt::black);
        mask.setPixelColor(2, 2, Qt::white);
        doc.replaceMaskPixels(1, doc.rect(), mask, QStringLiteral("Máscara original"));
        doc.setLayerMaskEnabled(1, false);

        doc.duplicateLayer();
        QCOMPARE(doc.layerCount(), 3);
        QVERIFY(!doc.layer(2).mask.isNull());
        QCOMPARE(doc.layer(2).mask, doc.layer(1).mask);
        QVERIFY(!doc.layer(2).maskEnabled);
        QVERIFY(doc.layer(2).mask.cacheKey() == doc.layer(1).mask.cacheKey());

        QImage independent = doc.layer(2).mask.copy();
        independent.fill(Qt::white);
        doc.replaceMaskPixels(2, doc.rect(), independent, QStringLiteral("Editar cópia"));
        QCOMPARE(qRed(doc.layer(1).mask.pixel(0, 0)), 0);
        QCOMPARE(qRed(doc.layer(2).mask.pixel(0, 0)), 255);
        doc.undoStack()->undo();
        QCOMPARE(doc.layer(2).mask, doc.layer(1).mask);
    }

    void layerMasksPersistInVersionFiveProjects()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        Document doc;
        doc.reset(QSize(6, 5), Qt::white);
        QImage red(6, 5, QImage::Format_ARGB32_Premultiplied);
        red.fill(Qt::red);
        doc.replacePixels(1, doc.rect(), red, QStringLiteral("Pintura"));
        QVERIFY(doc.addLayerMask(1));

        QImage mask = doc.layer(1).mask.copy();
        mask.fill(QColor(128, 128, 128));
        doc.replaceMaskPixels(1, doc.rect(), mask, QStringLiteral("Meia máscara"));
        doc.setLayerMaskEnabled(1, false);

        QString error;
        const QString path = dir.filePath(QStringLiteral("mascara.aris"));
        QVERIFY2(FileIO::saveProject(doc, path, &error), qPrintable(error));
        Document loaded;
        QVERIFY2(FileIO::loadProject(loaded, path, &error), qPrintable(error));
        QVERIFY(!loaded.layer(1).mask.isNull());
        QVERIFY(!loaded.layer(1).maskEnabled);
        QCOMPARE(loaded.layer(1).mask.pixelColor(0, 0), QColor(128, 128, 128));
        QCOMPARE(loaded.composite(), doc.composite());

        loaded.setLayerMaskEnabled(1, true);
        QCOMPARE(loaded.composite().pixelColor(2, 2), QColor(255, 127, 127));
    }

    void maskedClippingAndLayerOpacityPersistTogether()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        const QSize size(8, 6);
        Document doc;
        doc.reset(size, QColor(245, 245, 245));

        QImage basePixels = Document::blankImage(size);
        basePixels.fill(Qt::transparent);
        for (int y = 1; y <= 4; ++y) {
            for (int x = 1; x <= 5; ++x)
                basePixels.setPixelColor(x, y, QColor(35, 95, 215, 220));
        }
        basePixels.setPixelColor(2, 2, QColor(35, 95, 215, 128));
        doc.replacePixels(1, doc.rect(), basePixels, QStringLiteral("Base azul"));
        QVERIFY(doc.addLayerMask(1));

        QImage baseMask = doc.layer(1).mask.copy();
        baseMask.fill(Qt::white);
        baseMask.setPixelColor(2, 2, QColor(128, 128, 128));
        baseMask.setPixelColor(3, 2, Qt::black);
        doc.replaceMaskPixels(1, doc.rect(), baseMask, QStringLiteral("Máscara da base"));
        doc.setLayerOpacity(1, 0.68);

        doc.addLayer();
        QCOMPARE(doc.layerCount(), 3);
        QImage clippedPixels = Document::blankImage(size);
        clippedPixels.fill(QColor(225, 45, 35, 210));
        doc.replacePixels(2, doc.rect(), clippedPixels, QStringLiteral("Pintura recortada"));
        QVERIFY(doc.addLayerMask(2));

        QImage clippedMask = doc.layer(2).mask.copy();
        clippedMask.fill(Qt::white);
        clippedMask.setPixelColor(1, 1, QColor(128, 128, 128));
        clippedMask.setPixelColor(4, 3, Qt::black);
        doc.replaceMaskPixels(2, doc.rect(), clippedMask, QStringLiteral("Máscara do recorte"));
        doc.setLayerOpacity(2, 0.73);
        doc.setLayerClipping(2, true);

        QVERIFY(doc.layer(2).clipping);
        QCOMPARE(clippingBase(doc.layers(), 2), 1);
        const quint64 baseId = doc.layer(1).id;
        const quint64 clippedId = doc.layer(2).id;
        const QImage expectedComposite = doc.composite();

        const QString path = dir.filePath(QStringLiteral("mascaras-recorte-opacidade.aris"));
        QString error;
        QVERIFY2(FileIO::saveProject(doc, path, &error), qPrintable(error));

        Document loaded;
        QVERIFY2(FileIO::loadProject(loaded, path, &error), qPrintable(error));
        QCOMPARE(loaded.layerCount(), 3);
        QCOMPARE(loaded.layer(1).id, baseId);
        QCOMPARE(loaded.layer(2).id, clippedId);
        QCOMPARE(loaded.layer(2).clippingBaseId, baseId);
        QCOMPARE(clippingBase(loaded.layers(), 2), 1);
        QVERIFY(loaded.layer(1).maskEnabled);
        QVERIFY(loaded.layer(2).maskEnabled);
        QVERIFY(!loaded.layer(1).mask.isNull());
        QVERIFY(!loaded.layer(2).mask.isNull());
        QCOMPARE(loaded.layer(1).mask, doc.layer(1).mask);
        QCOMPARE(loaded.layer(2).mask, doc.layer(2).mask);
        QVERIFY(qAbs(loaded.layer(1).opacity - 0.68) < 0.0001);
        QVERIFY(qAbs(loaded.layer(2).opacity - 0.73) < 0.0001);
        QCOMPARE(loaded.composite(), expectedComposite);
    }

    void layerContentLockBlocksPixelAndMaskWritesAndSupportsUndo()
    {
        Document doc;
        doc.reset(QSize(5, 4), Qt::white);
        QVERIFY(doc.addLayerMask(1));

        const QImage originalPixels = doc.layer(1).image;
        const QImage originalMask = doc.layer(1).mask;
        doc.setLayerLocked(1, true);
        QVERIFY(doc.layer(1).locked);
        const int historyAfterLock = doc.undoStack()->count();

        QImage red = Document::blankImage(doc.size());
        red.fill(Qt::red);
        doc.replacePixels(1, doc.rect(), red, QStringLiteral("Tentativa de pintura"));
        QCOMPARE(doc.layer(1).image, originalPixels);
        QCOMPARE(doc.undoStack()->count(), historyAfterLock);

        QImage black = Document::blankImage(doc.size());
        black.fill(Qt::black);
        doc.replaceMaskPixels(1, doc.rect(), black, QStringLiteral("Tentativa de máscara"));
        QCOMPARE(doc.layer(1).mask, originalMask);
        QCOMPARE(doc.undoStack()->count(), historyAfterLock);

        doc.setLayerOpacity(1, 0.5);
        QCOMPARE(doc.layer(1).opacity, 0.5);
        QVERIFY(doc.layer(1).locked);
        doc.undoStack()->undo();
        QCOMPARE(doc.layer(1).opacity, 1.0);
        QVERIFY(doc.layer(1).locked);
        doc.undoStack()->undo();
        QVERIFY(!doc.layer(1).locked);

        doc.replacePixels(1, doc.rect(), red, QStringLiteral("Pintura permitida"));
        QCOMPARE(doc.layer(1).image, red);
        doc.undoStack()->undo();
        QCOMPARE(doc.layer(1).image, originalPixels);
    }

    void levelsAdjustBlackWhiteAndGammaPreservingAlpha()
    {
        QImage image(4, 1, QImage::Format_ARGB32_Premultiplied);
        image.setPixelColor(0, 0, QColor(0, 0, 0, 255));
        image.setPixelColor(1, 0, QColor(32, 64, 96, 255));
        image.setPixelColor(2, 0, QColor(128, 128, 128, 255));
        image.setPixelColor(3, 0, QColor(255, 255, 255, 0));

        const QImage adjusted = Filters::apply(image, Filters::Type::Levels, 32, 224, 2.0);
        QCOMPARE(adjusted.pixelColor(0, 0), QColor(0, 0, 0, 255));
        QCOMPARE(adjusted.pixelColor(1, 0).red(), 0);
        QVERIFY(adjusted.pixelColor(2, 0).red() > 175);
        QVERIFY(adjusted.pixelColor(2, 0).red() < 185);
        QCOMPARE(adjusted.pixelColor(3, 0).alpha(), 0);
        QCOMPARE(adjusted.pixelColor(3, 0).red(), 0);
    }

    void curvesAdjustRgbAndIndividualChannelsPreservingAlpha()
    {
        QImage image(4, 1, QImage::Format_ARGB32_Premultiplied);
        image.setPixelColor(0, 0, QColor(0, 40, 80, 255));
        image.setPixelColor(1, 0, QColor(128, 64, 32, 255));
        image.setPixelColor(2, 0, QColor(200, 120, 80, 128));
        image.setPixelColor(3, 0, QColor(255, 255, 255, 0));
        const QVector<QPointF> curve{{255.0, 255.0}, {128.0, 220.0}, {0.0, 0.0}};

        const QImage redOnly = Filters::applyCurves(image, Filters::CurveChannel::Red, curve);
        QVERIFY(redOnly.pixelColor(1, 0).red() > image.pixelColor(1, 0).red());
        QCOMPARE(redOnly.pixelColor(1, 0).green(), image.pixelColor(1, 0).green());
        QCOMPARE(redOnly.pixelColor(1, 0).blue(), image.pixelColor(1, 0).blue());
        QCOMPARE(redOnly.pixelColor(2, 0).alpha(), 128);
        QCOMPARE(redOnly.pixelColor(3, 0).alpha(), 0);

        const QImage allChannels = Filters::applyCurves(image, Filters::CurveChannel::RGB, curve);
        QVERIFY(allChannels.pixelColor(1, 0).red() > image.pixelColor(1, 0).red());
        QVERIFY(allChannels.pixelColor(1, 0).green() > image.pixelColor(1, 0).green());
        QVERIFY(allChannels.pixelColor(1, 0).blue() > image.pixelColor(1, 0).blue());

        const QVector<QPointF> identity{{0.0, 0.0}, {128.0, 128.0}, {255.0, 255.0}};
        const QImage unchanged = Filters::applyCurves(image, Filters::CurveChannel::RGB, identity);
        QCOMPARE(unchanged, image);
    }

    void colorPaletteStorePersistsNamedPalettesAndProtectsBuiltIns()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("palettes.ini"));
        const QString name = QStringLiteral("Personagem - teste");

        {
            QSettings settings(path, QSettings::IniFormat);
            ColorPaletteStore store(settings);
            const QList<ColorPalette> initial = store.palettes();
            QVERIFY(initial.size() >= 2);
            QVERIFY(initial.first().builtIn);
            QVERIFY(!store.remove(QStringLiteral("Básica")));
            QVERIFY(!store.create(QStringLiteral("básica")));
            QVERIFY(store.create(name));
            QVERIFY(!store.create(name.toUpper()));

            QVERIFY(store.addColor(name, QColor("#ff00cc")));
            QVERIFY(!store.addColor(name, QColor("#ff00cc")));
            QVERIFY(store.addColor(name, QColor("#123456")));
            QVERIFY(!store.addColor(name, QColor()));
            QVERIFY(store.removeColor(name, 0));
        }

        {
            QSettings settings(path, QSettings::IniFormat);
            ColorPaletteStore store(settings);
            const QList<ColorPalette> saved = store.palettes();
            const auto it = std::find_if(saved.cbegin(), saved.cend(),
                [&name](const ColorPalette &palette) { return palette.name == name; });
            QVERIFY(it != saved.cend());
            QVERIFY(!it->builtIn);
            QCOMPARE(it->colors.size(), 1);
            QCOMPARE(it->colors.first(), QColor("#123456"));
            QVERIFY(store.remove(name));
            QVERIFY(!store.remove(name));
        }
    }

    void colorHarmonyGeneratorProducesExpectedColorSets()
    {
        const QColor base("#ff0000");
        const auto complementary = generateColorHarmony(base, ColorHarmony::Complementary);
        QCOMPARE(complementary.size(), 2);
        QCOMPARE(complementary.first(), base);
        QVERIFY(qAbs(complementary.at(1).hsvHueF() - 0.5) < 0.01);

        const auto triadic = generateColorHarmony(base, ColorHarmony::Triadic);
        QCOMPARE(triadic.size(), 3);
        QVERIFY(qAbs(triadic.at(1).hsvHueF() - 1.0 / 3.0) < 0.01);
        QVERIFY(qAbs(triadic.at(2).hsvHueF() - 2.0 / 3.0) < 0.01);
        QCOMPARE(generateColorHarmony(base, ColorHarmony::Analogous).size(), 5);
        QCOMPARE(generateColorHarmony(base, ColorHarmony::Tetradic).size(), 4);
        QCOMPARE(generateColorHarmony(base, ColorHarmony::Monochromatic).size(), 5);
        QVERIFY(generateColorHarmony(QColor(), ColorHarmony::Triadic).isEmpty());
    }

    void colorPaletteStoreAddsGeneratedColorsAtomically()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QSettings settings(dir.filePath(QStringLiteral("harmonies.ini")), QSettings::IniFormat);
        ColorPaletteStore store(settings);
        QVERIFY(store.create(QStringLiteral("Harmonia")));
        const QList<QColor> colors =
            generateColorHarmony(QColor("#00ff00"), ColorHarmony::Triadic);
        QVERIFY(store.addColors(QStringLiteral("Harmonia"), colors));
        QVERIFY(!store.addColors(QStringLiteral("Harmonia"), colors));
        const auto palettes = store.palettes();
        const auto found = std::find_if(palettes.cbegin(), palettes.cend(),
            [](const ColorPalette &palette) { return palette.name == QStringLiteral("Harmonia"); });
        QVERIFY(found != palettes.cend());
        QCOMPARE(found->colors.size(), 3);
        QVERIFY(!store.addColors(QStringLiteral("Básica"), colors));
    }

    void colorPaletteStoreImportsAndExportsGplFiles()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString sourceSettingsPath = dir.filePath(QStringLiteral("source.ini"));
        const QString importedSettingsPath = dir.filePath(QStringLiteral("imported.ini"));
        const QString palettePath = dir.filePath(QStringLiteral("palette.gpl"));

        QSettings sourceSettings(sourceSettingsPath, QSettings::IniFormat);
        ColorPaletteStore source(sourceSettings);
        QVERIFY(source.create(QStringLiteral("Cores de estudo")));
        QVERIFY(source.addColor(QStringLiteral("Cores de estudo"), QColor("#ff0000")));
        QVERIFY(source.addColor(QStringLiteral("Cores de estudo"), QColor("#00aa55")));
        QVERIFY(source.exportGpl(QStringLiteral("Cores de estudo"), palettePath));

        QSettings importedSettings(importedSettingsPath, QSettings::IniFormat);
        ColorPaletteStore imported(importedSettings);
        QString importedName;
        QVERIFY(imported.importGpl(palettePath, &importedName));
        QCOMPARE(importedName, QStringLiteral("Cores de estudo"));
        const auto palettes = imported.palettes();
        const auto found = std::find_if(palettes.cbegin(), palettes.cend(),
            [&importedName](const ColorPalette &palette) { return palette.name == importedName; });
        QVERIFY(found != palettes.cend());
        QCOMPARE(found->colors.size(), 2);
        QCOMPARE(found->colors.at(0), QColor("#ff0000"));
        QCOMPARE(found->colors.at(1), QColor("#00aa55"));
        QVERIFY(!imported.importGpl(palettePath));

        const QString invalidPath = dir.filePath(QStringLiteral("invalid.gpl"));
        QFile invalid(invalidPath);
        QVERIFY(invalid.open(QIODevice::WriteOnly | QIODevice::Text));
        invalid.write("This is not a palette\n");
        invalid.close();
        QVERIFY(!imported.importGpl(invalidPath));
    }

    void filtersKeepTransparency()
    {
        QImage image = Document::blankImage(QSize(4, 1));
        image.setPixelColor(0, 0, QColor(255, 0, 0));
        const QImage inverted = Filters::apply(image, Filters::Type::Invert);
        QCOMPARE(inverted.pixelColor(0, 0), QColor(0, 255, 255));
        QCOMPARE(inverted.pixelColor(2, 0).alpha(), 0);
        const QImage gray = Filters::apply(image, Filters::Type::Grayscale);
        QCOMPARE(gray.pixelColor(0, 0).red(), gray.pixelColor(0, 0).blue());
        QVERIFY(Filters::apply(image, Filters::Type::Blur, 1).pixelColor(1, 0).alpha() > 0);
    }

    void zeroStrengthFiltersReuseSourceImageStorage()
    {
        QImage source(24, 16, QImage::Format_ARGB32_Premultiplied);
        source.fill(QColor(90, 120, 150, 180));
        source.setPixelColor(3, 4, Qt::transparent);
        const quint64 sourceKey = source.cacheKey();

        const auto verifySharedNoOp = [&](const QImage &result) {
            QCOMPARE(result, source);
            QCOMPARE(result.cacheKey(), sourceKey);
        };

        verifySharedNoOp(Filters::apply(source, Filters::Type::Sharpen, 0));
        verifySharedNoOp(Filters::apply(source, Filters::Type::Pixelate, 1));
        verifySharedNoOp(Filters::apply(source, Filters::Type::BrightnessContrast, 0, 0));
        verifySharedNoOp(Filters::apply(source, Filters::Type::HueSaturation, 0, 0));
        verifySharedNoOp(Filters::apply(source, Filters::Type::GradientMap, 0));
        verifySharedNoOp(Filters::apply(source, Filters::Type::Noise, 0));
        verifySharedNoOp(Filters::apply(source, Filters::Type::ChromaticAberration, 0));
        verifySharedNoOp(Filters::apply(source, Filters::Type::Outline, 8, 0, 1.0,
                                        QColor(255, 0, 0, 0)));
        verifySharedNoOp(Filters::apply(source, Filters::Type::Glow, 8, 0));
    }

    void colorBalanceAdjustsTonalRangesAndKeepsAlpha()
    {
        QImage source = Document::blankImage(QSize(4, 1));
        source.setPixelColor(0, 0, QColor(20, 30, 40, 255));
        source.setPixelColor(1, 0, QColor(120, 130, 140, 210));
        source.setPixelColor(2, 0, QColor(235, 225, 215, 180));
        source.setPixelColor(3, 0, QColor(10, 20, 30, 0));

        Filters::ColorBalanceSettings settings;
        QCOMPARE(Filters::applyColorBalance(source, settings), source);

        settings.shadowsCyanRed = 80;
        settings.midtonesMagentaGreen = 80;
        settings.highlightsYellowBlue = -80;
        settings.preserveLuminosity = false;
        const QImage adjusted = Filters::applyColorBalance(source, settings);

        QVERIFY(adjusted.pixelColor(0, 0).red() > source.pixelColor(0, 0).red());
        QVERIFY(adjusted.pixelColor(1, 0).green() > source.pixelColor(1, 0).green());
        QVERIFY(adjusted.pixelColor(2, 0).blue() < source.pixelColor(2, 0).blue());
        QCOMPARE(adjusted.pixelColor(0, 0).alpha(), 255);
        QCOMPARE(adjusted.pixelColor(1, 0).alpha(), 210);
        QCOMPARE(adjusted.pixelColor(2, 0).alpha(), 180);
        QCOMPARE(adjusted.pixelColor(3, 0).alpha(), 0);
    }

    void smudgeDragsPaint()
    {
        QImage image = Document::blankImage(QSize(100, 40));
        QPainter p(&image);
        p.fillRect(0, 0, 40, 40, Qt::black);
        p.end();
        Smudge smudge(image, 20, 0.9, QPointF(30, 20));
        const QRect dirty = smudge.moveTo(QPointF(60, 20));
        QVERIFY(dirty.contains(QPoint(45, 20)));
        QVERIFY(smudge.image().pixelColor(45, 20).alpha() > 40);
        QCOMPARE(smudge.image().pixelColor(90, 20).alpha(), 0);
    }

    void smudgeSamplingIsIndependentOfInputEventDensityAlongCurves()
    {
        QImage image = Document::blankImage(QSize(100, 80));
        QPainter painter(&image);
        painter.fillRect(QRect(0, 0, 40, 80), Qt::black);
        painter.end();

        const QPointF start(39.0, 30.0);
        Smudge sparse(image, 40.0, 0.9, start);
        sparse.moveTo(QPointF(41.0, 30.0));
        sparse.moveTo(QPointF(41.0, 32.0));
        sparse.moveTo(QPointF(43.0, 32.0));

        Smudge dense(image, 40.0, 0.9, start);
        dense.moveTo(QPointF(40.0, 30.0));
        dense.moveTo(QPointF(41.0, 30.0));
        dense.moveTo(QPointF(41.0, 31.0));
        dense.moveTo(QPointF(41.0, 32.0));
        dense.moveTo(QPointF(42.0, 32.0));
        dense.moveTo(QPointF(43.0, 32.0));

        QVERIFY(!sparse.bounds().isEmpty());
        QVERIFY(!dense.bounds().isEmpty());
        QCOMPARE(sparse.image(), dense.image());
    }

    void smudgeKeepsItsSamplingBufferValidAtCanvasEdges()
    {
        QImage image = Document::blankImage(QSize(24, 24));
        QPainter painter(&image);
        painter.fillRect(QRect(0, 0, 8, 24), Qt::black);
        painter.end();

        Smudge smudge(image, 40.0, 0.75, QPointF(0.0, 0.0));
        smudge.moveTo(QPointF(8.0, 0.0));
        smudge.moveTo(QPointF(8.0, 8.0));

        QCOMPARE(smudge.image().size(), image.size());
        QVERIFY(!smudge.bounds().isEmpty());
    }

    void regionOutlineFollowsTheShape()
    {
        QImage image = Document::blankImage(QSize(30, 30));
        QPainter p(&image);
        p.fillRect(5, 5, 20, 20, Qt::black);
        p.fillRect(10, 10, 10, 10, Qt::white); // buraco
        p.end();
        const QPainterPath path = regionOutline(image, QPoint(6, 6), 0);
        QCOMPARE(path.boundingRect(), QRectF(5, 5, 20, 20));
        QVERIFY(path.contains(QPointF(7, 7)));
        QVERIFY(!path.contains(QPointF(15, 15)));
    }

    void layerContentLockPersistsInVersionEightProjects()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        Document doc;
        doc.reset(QSize(5, 4), Qt::white);
        doc.setLayerLocked(1, true);

        QString error;
        const QString path = dir.filePath(QStringLiteral("locked-layer.aris"));
        QVERIFY2(FileIO::saveProject(doc, path, &error), qPrintable(error));

        Document loaded;
        QVERIFY2(FileIO::loadProject(loaded, path, &error), qPrintable(error));
        QVERIFY(loaded.layer(1).locked);
        QVERIFY(!loaded.layer(0).locked);

        loaded.setLayerLocked(1, false);
        QVERIFY(!loaded.layer(1).locked);
        loaded.undoStack()->undo();
        QVERIFY(loaded.layer(1).locked);
    }

    void vectorObjectOnlyChangesRemainUndoable()
    {
        Document document;
        document.reset(QSize(32, 24), Qt::white);
        const QImage unchanged = document.layer(1).image;
        const QByteArray firstObject("vector-v1");
        const QByteArray secondObject("vector-v2");

        document.updateVectorLayer(1, document.rect(), unchanged, firstObject,
                                   QStringLiteral("Criar objeto vetorial"));
        QCOMPARE(document.layer(1).object, firstObject);

        document.updateVectorLayer(1, document.rect(), unchanged, secondObject,
                                   QStringLiteral("Editar dados vetoriais"));
        QCOMPARE(document.layer(1).object, secondObject);

        document.undoStack()->undo();
        QCOMPARE(document.layer(1).object, firstObject);
        document.undoStack()->redo();
        QCOMPARE(document.layer(1).object, secondObject);
    }

    void sparsePixelEditUndoAndRedoPreserveUntouchedRegions()
    {
        Document document;
        const QSize size(2048, 2048);
        document.reset(size, Qt::white);
        const QImage before = document.composite();

        QImage after = document.layer(1).image.copy();
        QVERIFY(!after.isNull());
        {
            QPainter painter(&after);
            painter.setPen(QPen(Qt::red, 4));
            painter.drawLine(QPoint(8, 8), QPoint(2038, 2038));
        }

        document.replacePixels(1, document.rect(), after,
                               QStringLiteral("Linha diagonal extensa"));
        const QImage changed = document.composite();
        QVERIFY(changed != before);
        QCOMPARE(changed.pixelColor(8, 8), QColor(Qt::red));
        QCOMPARE(changed.pixelColor(1024, 1024), QColor(Qt::red));
        QCOMPARE(changed.pixelColor(2038, 2038), QColor(Qt::red));

        document.undoStack()->undo();
        QCOMPARE(document.composite(), before);

        document.undoStack()->redo();
        QCOMPARE(document.composite(), changed);
    }

    void partialCompositionMatchesFullComposite()
    {
        Document document;
        document.reset(QSize(96, 72), Qt::white);

        QImage lower(96, 72, QImage::Format_ARGB32_Premultiplied);
        lower.fill(Qt::transparent);
        {
            QPainter painter(&lower);
            painter.fillRect(QRect(8, 10, 52, 40), QColor(220, 40, 60, 220));
        }
        document.replacePixels(1, document.rect(), lower, QStringLiteral("Base"));

        document.addLayer();
        QImage upper(96, 72, QImage::Format_ARGB32_Premultiplied);
        upper.fill(Qt::transparent);
        {
            QPainter painter(&upper);
            painter.fillRect(QRect(28, 18, 52, 44), QColor(35, 100, 225, 190));
        }
        document.replacePixels(2, document.rect(), upper, QStringLiteral("Superior"));
        QVERIFY(document.addLayerMask(2));

        QImage mask(96, 72, QImage::Format_ARGB32_Premultiplied);
        mask.fill(Qt::white);
        {
            QPainter painter(&mask);
            painter.fillRect(QRect(45, 0, 24, 72), QColor(128, 128, 128));
        }
        document.replaceMaskPixels(2, document.rect(), mask, QStringLiteral("Máscara"));
        document.setLayerOpacity(2, 0.72);
        document.setLayerBlend(2, QPainter::CompositionMode_Multiply);

        const QImage full = document.composite();
        QVERIFY(!full.isNull());
        const QRect area(19, 13, 51, 39);
        QImage partial = Document::blankImage(area.size());
        QVERIFY(!partial.isNull());
        {
            QPainter painter(&partial);
            composeLayers(painter, document.layers(), document.groups(), area);
        }
        QCOMPARE(partial, full.copy(area));
        QCOMPARE(document.layer(2).image, upper);
        QCOMPARE(document.layer(2).mask, mask);
    }

    void animationExportPreservesGroupedLayersMasksAdjustmentsAndHolds()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());

        Document document;
        document.reset(QSize(32, 24), Qt::white);
        document.addLayer();
        QVERIFY(document.createGroup({1, 2}, QStringLiteral("Quadro composto")));
        document.setActiveIndex(1);
        document.addAdjustmentLayer();
        QVERIFY(document.layer(document.activeIndex()).adjustmentLayer);

        // A camada solta forma um quadro; a pasta com duas pinturas, máscara
        // e ajuste interno forma o seguinte.
        document.setActiveIndex(0);
        document.addLayer();

        // A camada solta deve permanecer intacta; o ajuste abaixo pertence
        // apenas à pasta e não pode ser marcado para este quadro.
        QImage green = Document::blankImage(document.size());
        {
            QPainter painter(&green);
            painter.fillRect(QRect(2, 2, 10, 10), Qt::green);
        }
        document.replacePixels(1, document.rect(), green, QStringLiteral("Quadro verde"));

        QImage red = Document::blankImage(document.size());
        QImage blue = Document::blankImage(document.size());
        {
            QPainter painter(&red);
            painter.fillRect(QRect(2, 2, 10, 10), Qt::red);
        }
        {
            QPainter painter(&blue);
            painter.fillRect(QRect(20, 2, 10, 10), Qt::blue);
        }
        document.replacePixels(2, document.rect(), red, QStringLiteral("Pintura vermelha"));
        document.replacePixels(4, document.rect(), blue, QStringLiteral("Pintura azul"));

        QVERIFY(document.addLayerMask(2));
        QImage mask = document.layer(2).mask.copy();
        mask.fill(Qt::black);
        {
            QPainter painter(&mask);
            painter.fillRect(QRect(2, 2, 5, 10), Qt::white);
        }
        document.replaceMaskPixels(2, document.rect(), mask, QStringLiteral("Máscara do quadro"));

        LayerAdjustments adjustment;
        adjustment.enabled = true;
        adjustment.saturation = -100;
        document.setLayerAdjustments(3, adjustment);
        document.setLayerFrameHold(4, 3);

        AnimationSettings animation = document.animation();
        animation.enabled = true;
        animation.background = true;
        document.setAnimation(animation);

        const QVector<QImage> frames = Animation::frames(document);
        const QVector<int> holds = Animation::holds(document);
        QCOMPARE(frames.size(), 2);
        QCOMPARE(holds, QVector<int>({1, 3}));
        QVERIFY(!Animation::shownLayers(document, 1, true).at(3));
        QVERIFY(Animation::shownLayers(document, 2, true).at(3));
        QCOMPARE(Animation::tickMap(holds), QVector<int>({0, 1, 1, 1}));
        QCOMPARE(Animation::durationMs(holds, 8), 500);

        const QVector<QImage> expanded = Animation::expand(frames, holds);
        QCOMPARE(expanded.size(), 4);
        QCOMPARE(expanded.at(1), expanded.at(2));
        QCOMPARE(expanded.at(2), expanded.at(3));

        const QString stalePath = directory.filePath(QStringLiteral("animacao_005.png"));
        QFile stale(stalePath);
        QVERIFY(stale.open(QIODevice::WriteOnly));
        QCOMPARE(stale.write("quadro antigo"), qint64(13));
        stale.close();

        const QString unrelatedPath = directory.filePath(QStringLiteral("animacao_notas.png"));
        QFile unrelated(unrelatedPath);
        QVERIFY(unrelated.open(QIODevice::WriteOnly));
        QCOMPARE(unrelated.write("manter"), qint64(6));
        unrelated.close();

        QString error;
        const QString outputPath = directory.filePath(QStringLiteral("animacao.png"));
        QVERIFY2(AnimationExport::save(expanded, 8, {}, AnimationExport::Format::PngSequence,
                                       outputPath, &error), qPrintable(error));

        const QImage firstFrame(directory.filePath(QStringLiteral("animacao_001.png")));
        const QImage secondFrame(directory.filePath(QStringLiteral("animacao_002.png")));
        const QImage thirdFrame(directory.filePath(QStringLiteral("animacao_003.png")));
        const QImage fourthFrame(directory.filePath(QStringLiteral("animacao_004.png")));
        QVERIFY(!firstFrame.isNull());
        QVERIFY(!secondFrame.isNull());
        QVERIFY(!thirdFrame.isNull());
        QVERIFY(!fourthFrame.isNull());
        QCOMPARE(firstFrame.pixelColor(5, 5), QColor(Qt::green));

        const QColor maskedAdjustedRed = secondFrame.pixelColor(3, 5);
        QVERIFY(maskedAdjustedRed.alpha() > 0);
        QCOMPARE(maskedAdjustedRed.red(), maskedAdjustedRed.green());
        QCOMPARE(maskedAdjustedRed.green(), maskedAdjustedRed.blue());
        QCOMPARE(secondFrame.pixelColor(10, 5), QColor(Qt::white));
        QCOMPARE(secondFrame.pixelColor(24, 5), QColor(Qt::blue));
        QCOMPARE(secondFrame, thirdFrame);
        QCOMPARE(thirdFrame, fourthFrame);
        QVERIFY(!QFile::exists(stalePath));
        QVERIFY(QFile::exists(unrelatedPath));
    }


    void animationFramesTreatFolderAndAdjustmentLayersAsOneFrame()
    {
        Document document;
        document.reset(QSize(32, 24), Qt::white);
        document.addLayer();

        QVERIFY(document.createGroup({1, 2}, QStringLiteral("Quadro composto")));
        const quint32 groupId = document.layer(1).groupId;
        QVERIFY(groupId != 0);

        document.setActiveIndex(1);
        document.addAdjustmentLayer();
        const int adjustmentIndex = document.activeIndex();
        QVERIFY(document.layer(adjustmentIndex).adjustmentLayer);
        QCOMPARE(document.layer(adjustmentIndex).groupId, groupId);

        // A new ungrouped layer becomes a separate animation frame.
        document.setActiveIndex(0);
        document.addLayer();
        QCOMPARE(document.layer(1).groupId, quint32(0));

        QImage red = Document::blankImage(document.size());
        QImage blue = Document::blankImage(document.size());
        {
            QPainter painter(&red);
            painter.fillRect(QRect(2, 2, 10, 10), Qt::red);
        }
        {
            QPainter painter(&blue);
            painter.fillRect(QRect(20, 2, 10, 10), Qt::blue);
        }
        document.replacePixels(2, document.rect(), red, QStringLiteral("Quadro vermelho"));
        document.replacePixels(4, document.rect(), blue, QStringLiteral("Quadro azul"));

        AnimationSettings settings = document.animation();
        settings.enabled = true;
        settings.background = true;
        document.setAnimation(settings);

        const QVector<Animation::Unit> units = Animation::units(document.layers());
        QCOMPARE(units.size(), 3); // fundo, camada solta, pasta com ajuste interno
        QCOMPARE(Animation::firstFrame(document), 1);
        const QVector<QImage> frames = Animation::frames(document);
        QCOMPARE(frames.size(), 2);
        QCOMPARE(frames.at(0).pixelColor(5, 5), QColor(Qt::white));
        QCOMPARE(frames.at(0).pixelColor(24, 5), QColor(Qt::white));
        QCOMPARE(frames.at(1).pixelColor(5, 5), QColor(Qt::red));
        QCOMPARE(frames.at(1).pixelColor(24, 5), QColor(Qt::blue));
    }

    void projectRoundTrip()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("desenho.aris");
        Document doc;
        doc.reset(QSize(32, 16), Qt::white);
        doc.addLayer();
        doc.renameLayer(2, "Traços");
        doc.setLayerLabelColor(2, QColor("#55b9c4"));
        doc.setLayerBlend(2, QPainter::CompositionMode_Multiply);
        doc.setLayerVisible(1, false);
        QString error;
        QVERIFY2(FileIO::saveProject(doc, path, &error), qPrintable(error));

        Document loaded;
        QVERIFY2(FileIO::loadProject(loaded, path, &error), qPrintable(error));
        QCOMPARE(loaded.size(), QSize(32, 16));
        QCOMPARE(loaded.layerCount(), 3);
        QCOMPARE(loaded.layer(2).name, QString("Traços"));
        QCOMPARE(loaded.layer(2).labelColor, QColor("#55b9c4"));
        QCOMPARE(loaded.layer(2).blend, QPainter::CompositionMode_Multiply);
        QVERIFY(!loaded.layer(1).visible);
        QCOMPARE(loaded.composite(), doc.composite());

    }

    void rulerColorsAreUndoableAndPersistWithTheProject()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        Document doc;
        doc.reset(QSize(24, 18), Qt::white);
        const QImage pixelsBefore = doc.composite();
        const int undoCount = doc.undoStack()->count();
        const QColor rulerColor(QStringLiteral("#e36a79"));
        const QColor symmetryColor(QStringLiteral("#37a8c8"));

        QVERIFY(doc.setRulerColors(rulerColor, symmetryColor));
        QCOMPARE(doc.undoStack()->count(), undoCount + 1);
        QCOMPARE(doc.rulerColor(), rulerColor);
        QCOMPARE(doc.symmetryRulerColor(), symmetryColor);
        QCOMPARE(doc.composite(), pixelsBefore);

        doc.undoStack()->undo();
        QCOMPARE(doc.rulerColor(), QColor(150, 90, 230));
        QCOMPARE(doc.symmetryRulerColor(), QColor(0, 150, 255));
        doc.undoStack()->redo();
        QCOMPARE(doc.rulerColor(), rulerColor);
        QCOMPARE(doc.symmetryRulerColor(), symmetryColor);

        const QString path = dir.filePath(QStringLiteral("cores-das-reguas.aris"));
        QString error;
        QVERIFY2(FileIO::saveProject(doc, path, &error), qPrintable(error));
        Document loaded;
        QVERIFY2(FileIO::loadProject(loaded, path, &error), qPrintable(error));
        QCOMPARE(loaded.rulerColor(), rulerColor);
        QCOMPARE(loaded.symmetryRulerColor(), symmetryColor);
        QCOMPARE(loaded.composite(), pixelsBefore);
    }

    void autoActionsPreserveExplicitClippingBaseIdentity()
    {
        const QSize size(4, 2);
        Layer base;
        base.name = QStringLiteral("Base automática");
        base.image = Document::blankImage(size);
        base.image.fill(Qt::white);
        base.id = 0x123456789ULL;

        Layer ink;
        ink.name = QStringLiteral("Tinta automática");
        ink.image = Document::blankImage(size);
        ink.image.fill(Qt::red);
        ink.id = 2;

        Document doc;
        doc.load(size, {base, ink});

        AutoAction::Step step{AutoAction::Op::ClippingBase};
        step.clippingBaseId = base.id;
        const AutoAction::Action action{QStringLiteral("Base independente"), {step}};
        const QVector<AutoAction::Action> decoded = AutoAction::fromJson(
            AutoAction::toJson({action}));
        QCOMPARE(decoded.size(), 1);
        QCOMPARE(decoded.first().steps.size(), 1);
        QCOMPARE(decoded.first().steps.first().op, AutoAction::Op::ClippingBase);
        QCOMPARE(decoded.first().steps.first().clippingBaseId, quint64(0x123456789ULL));

        AutoAction::play(doc, decoded.first().steps);
        QVERIFY(doc.layer(1).clipping);
        QCOMPARE(doc.layer(1).clippingBaseId, base.id);
        QCOMPARE(clippingBase(doc.layers(), 1), 0);
        doc.undoStack()->undo();
        QVERIFY(!doc.layer(1).clipping);
        QCOMPARE(doc.layer(1).clippingBaseId, quint64(0));
    }

    void projectVersionFiveLoadsWithoutColorLabels()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("antigo.aris"));
        const QSize size(2, 2);
        QImage image = Document::blankImage(size);
        image.fill(Qt::red);
        QByteArray png;
        QBuffer buffer(&png);
        QVERIFY(buffer.open(QIODevice::WriteOnly));
        QVERIFY(image.save(&buffer, "PNG"));
        buffer.close();

        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QDataStream out(&file);
        out.setVersion(QDataStream::Qt_6_4);
        out << quint32(0x41524953) << quint32(5) << size << qint32(1);
        out << QStringLiteral("Camada antiga") << true << double(1.0)
            << qint32(QPainter::CompositionMode_SourceOver) << png
            << false << false << quint32(0) << false << true;
        out << qint32(0); // sem pastas
        file.close();
        QCOMPARE(out.status(), QDataStream::Ok);

        Document loaded;
        QString error;
        QVERIFY2(FileIO::loadProject(loaded, path, &error), qPrintable(error));
        QCOMPARE(loaded.layerCount(), 1);
        QCOMPARE(loaded.layer(0).name, QStringLiteral("Camada antiga"));
        QVERIFY(!loaded.layer(0).labelColor.isValid());
        QCOMPARE(loaded.rulerColor(), QColor(150, 90, 230));
        QCOMPARE(loaded.symmetryRulerColor(), QColor(0, 150, 255));
        QCOMPARE(loaded.composite().pixelColor(0, 0), QColor(Qt::red));
    }

    void projectVersionSixLoadsWithDefaultRulerColors()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("versao-6.aris"));
        const QSize size(2, 2);
        QImage image = Document::blankImage(size);
        image.fill(Qt::red);
        QByteArray png;
        QBuffer buffer(&png);
        QVERIFY(buffer.open(QIODevice::WriteOnly));
        QVERIFY(image.save(&buffer, "PNG"));
        buffer.close();

        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QDataStream out(&file);
        out.setVersion(QDataStream::Qt_6_4);
        out << quint32(0x41524953) << quint32(6) << size << qint32(1);
        out << QStringLiteral("Camada versão 6") << true << double(1.0)
            << qint32(QPainter::CompositionMode_SourceOver) << png
            << false << false << quint32(0) // clipping, alpha lock, group
            << false << true << QColor(); // sem máscara, máscara ativa, sem etiqueta
        out << qint32(0); // sem pastas
        file.close();
        QCOMPARE(out.status(), QDataStream::Ok);

        Document loaded;
        QString error;
        QVERIFY2(FileIO::loadProject(loaded, path, &error), qPrintable(error));
        QCOMPARE(loaded.rulerColor(), QColor(150, 90, 230));
        QCOMPARE(loaded.symmetryRulerColor(), QColor(0, 150, 255));
        QCOMPARE(loaded.composite().pixelColor(0, 0), QColor(Qt::red));
    }

    void projectVersionFourteenExpandedEffectsAlsoLoad()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("version-14-expanded.aris"));
        const QSize size(4, 4);
        QImage image = Document::blankImage(size);
        image.fill(QColor(80, 110, 150, 255));
        QByteArray png;
        QBuffer buffer(&png);
        QVERIFY(buffer.open(QIODevice::WriteOnly));
        QVERIFY(image.save(&buffer, "PNG"));
        buffer.close();

        Document defaults;
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QDataStream out(&file);
        out.setVersion(QDataStream::Qt_6_4);
        out << quint32(0x41524953) << quint32(14) << size << qint32(1);
        out << QStringLiteral("Camada v14 expandida") << true << double(1.0)
            << qint32(QPainter::CompositionMode_SourceOver) << png
            << false << false << quint32(0)
            << false << true << QColor() << false << QByteArray() << false;
        out << false << qint32(0) << qint32(0) << qint32(0) << qint32(0);
        for (int i = 0; i < 9; ++i)
            out << qint32(0);
        out << true;
        // Layout transitório publicado na v14: contorno, sombra e brilho.
        out << true << QColor(210, 45, 55, 255) << qint32(8)
            << true << QColor(25, 35, 45, 210)
            << qint32(5) << qint32(-6) << qint32(7) << qint32(80)
            << true << QColor(90, 120, 240, 190) << qint32(12) << qint32(55);
        out << qint32(0);
        out << defaults.rulerColor() << defaults.symmetryRulerColor();
        const AnimationSettings animation = defaults.animation();
        out << animation.enabled << qint32(animation.fps) << animation.background;
        file.close();
        QCOMPARE(out.status(), QDataStream::Ok);

        Document loaded;
        QString error;
        QVERIFY2(FileIO::loadProject(loaded, path, &error), qPrintable(error));
        const LayerEffects effects = loaded.layer(0).effects;
        QVERIFY(effects.outlineEnabled);
        QCOMPARE(effects.outlineSize, 8);
        QVERIFY(effects.shadowEnabled);
        QCOMPARE(effects.shadowOffsetX, 5);
        QCOMPARE(effects.shadowOffsetY, -6);
        QVERIFY(effects.glowEnabled);
        QCOMPARE(effects.glowSize, 12);
        QCOMPARE(effects.glowOpacity, 55);
    }

    void projectVersionFourteenLoadsLegacyLayerEffects()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("version-14.aris"));
        const QSize size(4, 4);
        QImage image = Document::blankImage(size);
        image.fill(QColor(80, 110, 150, 255));
        QByteArray png;
        QBuffer buffer(&png);
        QVERIFY(buffer.open(QIODevice::WriteOnly));
        QVERIFY(image.save(&buffer, "PNG"));
        buffer.close();

        Document defaults;
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QDataStream out(&file);
        out.setVersion(QDataStream::Qt_6_4);
        out << quint32(0x41524953) << quint32(14) << size << qint32(1);
        out << QStringLiteral("Camada v14") << true << double(1.0)
            << qint32(QPainter::CompositionMode_SourceOver) << png
            << false << false << quint32(0) // clipping, alpha lock, group
            << false << true // sem máscara, máscara ativa
            << QColor() << false << QByteArray() << false; // etiqueta, bloqueio, objeto, ajuste
        out << false << qint32(0) << qint32(0) << qint32(0) << qint32(0);
        for (int i = 0; i < 9; ++i)
            out << qint32(0);
        out << true; // preservar luminosidade
        // Layout legado da versão 14: sombra primeiro, depois contorno.
        out << true << QColor(25, 35, 45, 210)
            << qint32(5) << qint32(-6) << qint32(7) << qint32(80)
            << true << QColor(210, 45, 55, 255) << qint32(0);
        out << qint32(0); // sem pastas
        out << defaults.rulerColor() << defaults.symmetryRulerColor();
        const AnimationSettings animation = defaults.animation();
        out << animation.enabled << qint32(animation.fps) << animation.background;
        file.close();
        QCOMPARE(out.status(), QDataStream::Ok);

        Document loaded;
        QString error;
        QVERIFY2(FileIO::loadProject(loaded, path, &error), qPrintable(error));
        const LayerEffects effects = loaded.layer(0).effects;
        QVERIFY(effects.shadowEnabled);
        QCOMPARE(effects.shadowColor, QColor(25, 35, 45, 210));
        QCOMPARE(effects.shadowOffsetX, 5);
        QCOMPARE(effects.shadowOffsetY, -6);
        QCOMPARE(effects.shadowBlur, 7);
        QCOMPARE(effects.shadowOpacity, 80);
        QVERIFY(effects.outlineEnabled);
        QCOMPARE(effects.outlineColor, QColor(210, 45, 55, 255));
        QCOMPARE(effects.outlineSize, 0);
        QVERIFY(!effects.glowEnabled);

        const QString upgradedPath = dir.filePath(QStringLiteral("upgraded-v15.aris"));
        QVERIFY2(FileIO::saveProject(loaded, upgradedPath, &error), qPrintable(error));
        Document upgraded;
        QVERIFY2(FileIO::loadProject(upgraded, upgradedPath, &error), qPrintable(error));
        QVERIFY(upgraded.layer(0).effects == effects);
    }

    void layerLabelColorsAreUndoableAndDoNotChangePixels()
    {
        Document doc;
        doc.reset(QSize(8, 8), Qt::white);
        const QImage before = doc.composite();
        const int undoCount = doc.undoStack()->count();

        doc.setLayerLabelColor(1, QColor("#e66b72"));
        QCOMPARE(doc.undoStack()->count(), undoCount + 1);
        QCOMPARE(doc.layer(1).labelColor, QColor("#e66b72"));
        QCOMPARE(doc.composite(), before);

        doc.undoStack()->undo();
        QCOMPARE(doc.layer(1).labelColor, QColor());
        doc.undoStack()->redo();
        QCOMPARE(doc.layer(1).labelColor, QColor("#e66b72"));

        const int afterRedo = doc.undoStack()->count();
        doc.setLayerLabelColor(1, QColor("#e66b72"));
        doc.setLayerLabelColor(-1, QColor("#6795df"));
        doc.setLayerLabelColor(1, QColor());
        QCOMPARE(doc.layer(1).labelColor, QColor());
        QCOMPARE(doc.undoStack()->count(), afterRedo + 1);
    }

    void batchLayerLabelColorsApplyToFoldersAndLayersInOneUndoStep()
    {
        Document doc;
        doc.reset(QSize(8, 8), Qt::white);
        doc.addLayer();
        doc.addLayer();
        doc.addLayer();
        QVERIFY(doc.createGroup({1, 2}, QStringLiteral("Pasta colorida")));
        const quint32 groupId = doc.layer(1).groupId;
        const QImage before = doc.composite();
        const QColor blue("#6795df");

        const int beforeApply = doc.undoStack()->index();
        QVERIFY(doc.setItemsLabelColor({3, 1}, {groupId}, blue));
        QCOMPARE(doc.undoStack()->index(), beforeApply + 1);
        QCOMPARE(doc.layer(1).labelColor, blue);
        QCOMPARE(doc.layer(2).labelColor, blue);
        QCOMPARE(doc.layer(3).labelColor, blue);
        QCOMPARE(doc.composite(), before);

        // Um segundo pedido idêntico não cria uma entrada redundante no histórico.
        const int afterApply = doc.undoStack()->index();
        QVERIFY(!doc.setItemsLabelColor({1, 2, 3}, {groupId}, blue));
        QCOMPARE(doc.undoStack()->index(), afterApply);

        doc.undoStack()->undo();
        QVERIFY(!doc.layer(1).labelColor.isValid());
        QVERIFY(!doc.layer(2).labelColor.isValid());
        QVERIFY(!doc.layer(3).labelColor.isValid());
        doc.undoStack()->redo();
        QCOMPARE(doc.layer(1).labelColor, blue);
        QCOMPARE(doc.layer(2).labelColor, blue);
        QCOMPARE(doc.layer(3).labelColor, blue);

        // Limpar a etiqueta da pasta não altera a camada solta.
        QVERIFY(doc.setItemsLabelColor({}, {groupId}, QColor()));
        QVERIFY(!doc.layer(1).labelColor.isValid());
        QVERIFY(!doc.layer(2).labelColor.isValid());
        QCOMPARE(doc.layer(3).labelColor, blue);
    }

    void batchLayerBlendModesApplyToFoldersAndLayersInOneUndoStep()
    {
        Document doc;
        doc.reset(QSize(8, 8), Qt::white);
        doc.addLayer();
        doc.addLayer();
        doc.addLayer();
        QVERIFY(doc.createGroup({1, 2}, QStringLiteral("Pasta em lote")));
        const quint32 groupId = doc.layer(1).groupId;
        doc.addAdjustmentLayer();
        const int adjustmentIndex = doc.activeIndex();
        QVERIFY(doc.layer(adjustmentIndex).adjustmentLayer);

        const auto normal = QPainter::CompositionMode_SourceOver;
        const auto multiply = QPainter::CompositionMode_Multiply;
        const int beforeApply = doc.undoStack()->index();
        QVERIFY(doc.setItemsBlend({3, 1, adjustmentIndex}, {groupId}, multiply));
        QCOMPARE(doc.undoStack()->index(), beforeApply + 1);
        QCOMPARE(doc.layer(1).blend, multiply);
        QCOMPARE(doc.layer(2).blend, multiply);
        QCOMPARE(doc.layer(3).blend, multiply);
        QCOMPARE(doc.layer(adjustmentIndex).blend, normal);

        const int afterApply = doc.undoStack()->index();
        QVERIFY(!doc.setItemsBlend({1, 2, 3}, {groupId}, multiply));
        QCOMPARE(doc.undoStack()->index(), afterApply);

        doc.undoStack()->undo();
        QCOMPARE(doc.layer(1).blend, normal);
        QCOMPARE(doc.layer(2).blend, normal);
        QCOMPARE(doc.layer(3).blend, normal);
        doc.undoStack()->redo();
        QCOMPARE(doc.layer(1).blend, multiply);
        QCOMPARE(doc.layer(2).blend, multiply);
        QCOMPARE(doc.layer(3).blend, multiply);
        QCOMPARE(doc.layer(adjustmentIndex).blend, normal);
    }

    void layerGroupsAreUndoableAndControlVisibility()
    {
        Document doc;
        doc.reset(QSize(8, 8), Qt::white);
        doc.addLayer();

        QImage red(8, 8, QImage::Format_ARGB32_Premultiplied);
        red.fill(Qt::red);
        QImage blue(8, 8, QImage::Format_ARGB32_Premultiplied);
        blue.fill(Qt::blue);
        doc.replacePixels(1, doc.rect(), red, QStringLiteral("Base vermelha"));
        doc.replacePixels(2, doc.rect(), blue, QStringLiteral("Detalhes azuis"));
        const QImage before = doc.composite();

        QVERIFY(doc.createGroup({1, 2}, QStringLiteral("Personagem")));
        QCOMPARE(int(doc.groups().size()), 1);
        const quint32 groupId = doc.layer(1).groupId;
        QVERIFY(groupId != 0);
        QCOMPARE(doc.layer(2).groupId, groupId);
        QCOMPARE(doc.group(groupId)->name, QStringLiteral("Personagem"));

        doc.setGroupOpacity(groupId, 0.5);
        QCOMPARE(qRound(doc.groups().first().opacity * 100), 50);
        const QColor translucentBlue = doc.composite().pixelColor(3, 3);
        QVERIFY(translucentBlue.red() > 100 && translucentBlue.green() > 100
                && translucentBlue.blue() > 240);
        QCOMPARE(doc.layer(1).opacity, qreal(1.0));
        QCOMPARE(doc.layer(2).opacity, qreal(1.0));
        doc.undoStack()->undo();
        QCOMPARE(doc.groups().first().opacity, qreal(1.0));
        QCOMPARE(doc.composite(), before);

        doc.setGroupVisible(groupId, false);
        QCOMPARE(doc.composite().pixelColor(3, 3), QColor(Qt::white));
        doc.undoStack()->undo();
        QCOMPARE(doc.composite(), before);

        doc.renameGroup(groupId, QStringLiteral("Cores"));
        QCOMPARE(doc.group(groupId)->name, QStringLiteral("Cores"));
        QVERIFY(doc.ungroup(groupId));
        QVERIFY(doc.groups().isEmpty());
        QCOMPARE(doc.layer(1).groupId, quint32(0));
        QCOMPARE(doc.layer(2).groupId, quint32(0));

        doc.undoStack()->undo();
        QCOMPARE(int(doc.groups().size()), 1);
        QCOMPARE(doc.layer(1).groupId, groupId);
        QCOMPARE(doc.composite(), before);
    }

    void bulkVisibilityChangesLayersAndFoldersInOneUndoStep()
    {
        Document doc;
        doc.reset(QSize(8, 8), Qt::white);
        doc.addLayer();
        doc.addLayer();
        QVERIFY(doc.createGroup({1, 2}, QStringLiteral("Pasta")));
        const quint32 groupId = doc.layer(1).groupId;
        QCOMPARE(doc.layerCount(), 4);
        QCOMPARE(doc.layer(3).groupId, quint32(0));

        const int undoCount = doc.undoStack()->count();
        QVERIFY(doc.setItemsVisible({0, 3}, {groupId}, false));
        QCOMPARE(doc.undoStack()->count(), undoCount + 1);
        QVERIFY(!doc.layer(0).visible);
        QVERIFY(!doc.layer(3).visible);
        QVERIFY(!doc.group(groupId)->visible);
        QVERIFY(doc.layer(1).visible);
        QVERIFY(doc.layer(2).visible);

        doc.undoStack()->undo();
        QVERIFY(doc.layer(0).visible);
        QVERIFY(doc.layer(3).visible);
        QVERIFY(doc.group(groupId)->visible);

        doc.undoStack()->redo();
        QVERIFY(!doc.layer(0).visible);
        QVERIFY(!doc.layer(3).visible);
        QVERIFY(!doc.group(groupId)->visible);

        QVERIFY(!doc.setItemsVisible({-1, 99}, {0, 123456}, false));
        QCOMPARE(doc.undoStack()->count(), undoCount + 1);
    }


    void bulkOpacityChangesLayersAndFoldersInOneUndoStep()
    {
        Document doc;
        doc.reset(QSize(8, 8), Qt::white);
        doc.addLayer();
        doc.addLayer();
        QVERIFY(doc.createGroup({1, 2}, QStringLiteral("Pasta")));
        const quint32 groupId = doc.layer(1).groupId;
        doc.setLayerOpacity(1, 0.65);
        doc.setLayerOpacity(2, 0.35);
        doc.setGroupOpacity(groupId, 0.8);
        doc.setLayerOpacity(3, 0.9);

        const int undoCount = doc.undoStack()->count();
        QVERIFY(doc.setItemsOpacity({0, 1, 3}, {groupId}, 0.4));
        QCOMPARE(doc.undoStack()->count(), undoCount + 1);
        QCOMPARE(doc.layer(0).opacity, qreal(0.4));
        QCOMPARE(doc.layer(3).opacity, qreal(0.4));
        QCOMPARE(doc.group(groupId)->opacity, qreal(0.4));
        // Selecionar o cabeçalho não altera a opacidade individual dos membros.
        QCOMPARE(doc.layer(1).opacity, qreal(0.65));
        QCOMPARE(doc.layer(2).opacity, qreal(0.35));

        doc.undoStack()->undo();
        QCOMPARE(doc.layer(0).opacity, qreal(1.0));
        QCOMPARE(doc.layer(3).opacity, qreal(0.9));
        QCOMPARE(doc.group(groupId)->opacity, qreal(0.8));
        QCOMPARE(doc.layer(1).opacity, qreal(0.65));
        QCOMPARE(doc.layer(2).opacity, qreal(0.35));

        doc.undoStack()->redo();
        QCOMPARE(doc.layer(0).opacity, qreal(0.4));
        QCOMPARE(doc.layer(3).opacity, qreal(0.4));
        QCOMPARE(doc.group(groupId)->opacity, qreal(0.4));

        const int afterRedo = doc.undoStack()->count();
        QVERIFY(!doc.setItemsOpacity({-1, 99}, {0, 123456}, 0.4));
        QVERIFY(!doc.setItemsOpacity({0}, {}, std::numeric_limits<qreal>::quiet_NaN()));
        QCOMPARE(doc.undoStack()->count(), afterRedo);
    }

    void bulkClippingAndAlphaLockRespectSelectedFolders()
    {
        Document doc;
        doc.reset(QSize(8, 8), Qt::white);
        doc.addLayer();
        doc.addLayer();
        doc.addLayer();
        QVERIFY(doc.createGroup({1, 2}, QStringLiteral("Pasta de pintura")));
        const quint32 groupId = doc.layer(1).groupId;
        doc.addAdjustmentLayer();
        const int adjustmentIndex = doc.activeIndex();
        QVERIFY(doc.layer(adjustmentIndex).adjustmentLayer);

        const int undoCount = doc.undoStack()->count();
        QVERIFY(doc.setItemsClipping({0, 3, adjustmentIndex}, {groupId}, true));
        QCOMPARE(doc.undoStack()->count(), undoCount + 1);
        QVERIFY(!doc.layer(0).clipping);
        QVERIFY(doc.layer(1).clipping);
        QVERIFY(doc.layer(2).clipping);
        QVERIFY(doc.layer(3).clipping);
        QVERIFY(!doc.layer(adjustmentIndex).clipping);

        doc.undoStack()->undo();
        QVERIFY(!doc.layer(1).clipping);
        QVERIFY(!doc.layer(2).clipping);
        QVERIFY(!doc.layer(3).clipping);

        const int beforeAlphaLock = doc.undoStack()->index();
        QVERIFY(doc.setItemsAlphaLock({0, 3, adjustmentIndex}, {groupId}, true));
        QCOMPARE(doc.undoStack()->index(), beforeAlphaLock + 1);
        QVERIFY(doc.layer(0).alphaLock);
        QVERIFY(doc.layer(1).alphaLock);
        QVERIFY(doc.layer(2).alphaLock);
        QVERIFY(doc.layer(3).alphaLock);
        QVERIFY(!doc.layer(adjustmentIndex).alphaLock);

        doc.undoStack()->undo();
        QVERIFY(!doc.layer(0).alphaLock);
        QVERIFY(!doc.layer(1).alphaLock);
        QVERIFY(!doc.layer(2).alphaLock);
        QVERIFY(!doc.layer(3).alphaLock);

        const int afterUndo = doc.undoStack()->count();
        QVERIFY(!doc.setItemsClipping({-1, 99}, {0, 123456}, true));
        QVERIFY(!doc.setItemsAlphaLock({-1, 99}, {0, 123456}, true));
        QCOMPARE(doc.undoStack()->count(), afterUndo);
    }

    void bulkMaskVisibilityChangesOnlyExistingMasks()
    {
        Document doc;
        doc.reset(QSize(8, 8), Qt::white);
        doc.addLayer();
        doc.addLayer();
        doc.addLayer();
        QVERIFY(doc.createGroup({1, 2}, QStringLiteral("Pasta com máscaras")));
        const quint32 groupId = doc.layer(1).groupId;
        QVERIFY(doc.addLayerMask(1));
        QVERIFY(doc.addLayerMask(2));
        QVERIFY(doc.addLayerMask(3));
        doc.setLayerMaskEnabled(2, false);

        const int undoCount = doc.undoStack()->count();
        QVERIFY(doc.setItemsMaskEnabled({0, 3}, {groupId}, false));
        QCOMPARE(doc.undoStack()->count(), undoCount + 1);
        QVERIFY(!doc.layer(1).maskEnabled);
        QVERIFY(!doc.layer(2).maskEnabled);
        QVERIFY(!doc.layer(3).maskEnabled);
        QVERIFY(doc.layer(0).mask.isNull());

        doc.undoStack()->undo();
        QVERIFY(doc.layer(1).maskEnabled);
        QVERIFY(!doc.layer(2).maskEnabled);
        QVERIFY(doc.layer(3).maskEnabled);

        const int beforeEnable = doc.undoStack()->index();
        QVERIFY(doc.setItemsMaskEnabled({3}, {groupId}, true));
        QCOMPARE(doc.undoStack()->index(), beforeEnable + 1);
        QVERIFY(doc.layer(1).maskEnabled);
        QVERIFY(doc.layer(2).maskEnabled);
        QVERIFY(doc.layer(3).maskEnabled);

        doc.undoStack()->undo();
        QVERIFY(doc.layer(1).maskEnabled);
        QVERIFY(!doc.layer(2).maskEnabled);
        QVERIFY(doc.layer(3).maskEnabled);

        const int afterUndo = doc.undoStack()->count();
        QVERIFY(!doc.setItemsMaskEnabled({-1, 99}, {0, 123456}, false));
        QCOMPARE(doc.undoStack()->count(), afterUndo);
    }

    void bulkDuplicatePreservesFolderStructureInOneUndoStep()
    {
        Document doc;
        doc.reset(QSize(8, 8), Qt::white);
        doc.addLayer();
        doc.addLayer();
        QVERIFY(doc.createGroup({1, 2}, QStringLiteral("Pasta")));
        const quint32 groupId = doc.layer(1).groupId;
        const quint64 baseId = doc.layer(1).id;
        QVERIFY(doc.setLayerClippingBase(2, baseId));
        QVERIFY(doc.layer(2).clipping);
        QCOMPARE(doc.layer(2).clippingBaseId, baseId);
        doc.setLayerOpacity(1, 0.65);
        QVERIFY(doc.layer(2).clipping);
        doc.setLayerVisible(2, false);
        QVERIFY(doc.layer(2).clipping);
        doc.setGroupOpacity(groupId, 0.4);
        QVERIFY(doc.layer(2).clipping);

        const int undoCount = doc.undoStack()->count();
        QVERIFY(doc.duplicateItems({0, 3}, {groupId}));
        QCOMPARE(doc.undoStack()->count(), undoCount + 1);
        QCOMPARE(doc.layerCount(), 8);
        QCOMPARE(doc.activeIndex(), 7);

        // A camada solta duplicada fica imediatamente acima da original.
        QCOMPARE(doc.layer(0).name, QStringLiteral("Fundo"));
        QCOMPARE(doc.layer(1).name, QStringLiteral("Fundo (cópia)"));
        // A pasta copiada continua sendo um bloco contíguo e independente.
        QCOMPARE(doc.layer(2).groupId, groupId);
        QCOMPARE(doc.layer(3).groupId, groupId);
        QCOMPARE(doc.layer(2).id, baseId);
        QVERIFY(doc.layer(3).clipping);
        QCOMPARE(doc.layer(3).clippingBaseId, baseId);
        const quint32 copiedGroupId = doc.layer(4).groupId;
        QVERIFY(copiedGroupId != 0);
        QVERIFY(copiedGroupId != groupId);
        QCOMPARE(doc.layer(5).groupId, copiedGroupId);
        QVERIFY(!doc.layer(2).clipping);
        QVERIFY(doc.layer(5).clipping);
        QCOMPARE(doc.layer(5).clippingBaseId, doc.layer(4).id);
        QVERIFY(doc.layer(4).id != doc.layer(1).id);
        QCOMPARE(doc.group(copiedGroupId)->name, QStringLiteral("Pasta (cópia)"));
        QCOMPARE(doc.group(copiedGroupId)->opacity, qreal(0.4));
        QCOMPARE(doc.layer(4).name, QStringLiteral("Camada 1 (cópia)"));
        QCOMPARE(doc.layer(5).name, QStringLiteral("Camada 2 (cópia)"));
        QCOMPARE(doc.layer(4).opacity, qreal(0.65));
        QVERIFY(!doc.layer(5).visible);
        QCOMPARE(doc.layer(6).name, QStringLiteral("Camada 3"));
        QCOMPARE(doc.layer(7).name, QStringLiteral("Camada 3 (cópia)"));

        doc.undoStack()->undo();
        QCOMPARE(doc.layerCount(), 4);
        QCOMPARE(doc.activeIndex(), 3);
        QCOMPARE(doc.groups().size(), 1);
        QCOMPARE(doc.group(groupId)->opacity, qreal(0.4));

        doc.undoStack()->redo();
        QCOMPARE(doc.layerCount(), 8);
        QCOMPARE(doc.layer(4).groupId, copiedGroupId);

        const int redoCount = doc.undoStack()->count();
        QVERIFY(!doc.duplicateItems({2}, {})); // não duplica membro isolado de pasta
        QVERIFY(!doc.duplicateItems({}, {}));
        QCOMPARE(doc.undoStack()->count(), redoCount);
    }

    void duplicateAnimationRangeRemapsInternalClippingBases()
    {
        const QSize size(6, 3);
        Layer background;
        background.name = QStringLiteral("Fundo");
        background.image = Document::blankImage(size);
        background.image.fill(Qt::white);

        Layer base;
        base.name = QStringLiteral("Base do quadro");
        base.image = Document::blankImage(size);
        base.image.fill(Qt::green);
        base.groupId = 9;
        base.id = 91;

        Layer ink;
        ink.name = QStringLiteral("Tinta do quadro");
        ink.image = Document::blankImage(size);
        ink.image.fill(Qt::blue);
        ink.groupId = 9;
        ink.id = 92;
        ink.clipping = true;
        ink.clippingBaseId = 91;

        const LayerGroup group{9, QStringLiteral("Quadro"), true, 1.0, false};
        Document doc;
        doc.load(size, {background, base, ink}, {group});

        QVERIFY(doc.duplicateRange(1, 2));
        QCOMPARE(doc.layerCount(), 5);
        const quint64 copiedBaseId = doc.layer(3).id;
        const quint64 copiedInkId = doc.layer(4).id;
        QVERIFY(copiedBaseId != base.id);
        QVERIFY(copiedInkId != ink.id);
        QCOMPARE(doc.layer(4).clippingBaseId, copiedBaseId);
        QCOMPARE(clippingBase(doc.layers(), 4), 3);
        QCOMPARE(doc.composite().pixelColor(2, 1), QColor(Qt::blue));

        const quint64 originalBaseId = doc.layer(1).id;
        doc.undoStack()->undo();
        QCOMPARE(doc.layerCount(), 3);
        doc.undoStack()->redo();
        QCOMPARE(doc.layer(3).id, copiedBaseId);
        QCOMPARE(doc.layer(4).clippingBaseId, copiedBaseId);
        QCOMPARE(doc.layer(1).id, originalBaseId);
    }

    void movingStandaloneLayerMovesOnlyOneStep()
    {
        Document doc;
        doc.reset(QSize(8, 8), Qt::white);
        doc.addLayer();
        doc.addLayer();
        QCOMPARE(doc.layer(3).name, QStringLiteral("Camada 3"));
        doc.moveLayer(-1);
        QCOMPARE(doc.activeIndex(), 2);
        QCOMPARE(doc.layer(2).name, QStringLiteral("Camada 3"));
        QCOMPARE(doc.layer(3).name, QStringLiteral("Camada 2"));
    }

    void dragReorderingKeepsFoldersContiguousAndUndoable()
    {
        Document doc;
        doc.reset(QSize(8, 8), Qt::white);
        doc.removeLayer(); // mantém apenas a camada de fundo
        doc.addLayer();
        doc.addLayer();
        doc.addLayer();
        doc.addLayer();
        doc.renameLayer(0, QStringLiteral("Fundo"));
        doc.renameLayer(1, QStringLiteral("Grupo inferior"));
        doc.renameLayer(2, QStringLiteral("Grupo superior"));
        doc.renameLayer(3, QStringLiteral("Camada do meio"));
        doc.renameLayer(4, QStringLiteral("Camada do topo"));
        QVERIFY(doc.createGroup({1, 2}, QStringLiteral("Pasta")));

        const quint32 groupId = doc.layer(1).groupId;
        QVERIFY(doc.moveLayerTo(4, 1, false));
        QCOMPARE(doc.layer(0).name, QStringLiteral("Fundo"));
        QCOMPARE(doc.layer(1).name, QStringLiteral("Camada do topo"));
        QCOMPARE(doc.layer(2).groupId, groupId);
        QCOMPARE(doc.layer(3).groupId, groupId);
        QCOMPARE(doc.layer(4).name, QStringLiteral("Camada do meio"));
        QCOMPARE(doc.activeIndex(), 1);

        doc.undoStack()->undo();
        QCOMPARE(doc.layer(4).name, QStringLiteral("Camada do topo"));
        QCOMPARE(doc.layer(1).groupId, groupId);
        QCOMPARE(doc.layer(2).groupId, groupId);
        doc.undoStack()->redo();
        QCOMPARE(doc.layer(1).name, QStringLiteral("Camada do topo"));
        QCOMPARE(doc.layer(2).groupId, groupId);
        QCOMPARE(doc.layer(3).groupId, groupId);

        // Mover pelo índice de um membro representa a pasta inteira.
        QVERIFY(doc.moveLayerTo(3, 0, true));
        QCOMPARE(doc.layer(0).name, QStringLiteral("Fundo"));
        QCOMPARE(doc.layer(1).groupId, groupId);
        QCOMPARE(doc.layer(2).groupId, groupId);
        QCOMPARE(doc.layer(3).name, QStringLiteral("Camada do topo"));
        QVERIFY(!doc.moveLayerTo(1, 2, true));
        QVERIFY(!doc.moveLayerTo(-1, 0, true));
        QVERIFY(!doc.moveLayerTo(0, 99, true));

        doc.undoStack()->undo();
        QCOMPARE(doc.layer(1).name, QStringLiteral("Camada do topo"));
        QCOMPARE(doc.layer(2).groupId, groupId);
        QCOMPARE(doc.layer(3).groupId, groupId);
    }

    void newFiltersTransformPixelsAndKeepTransparency()
    {
        QImage image(4, 1, QImage::Format_ARGB32_Premultiplied);
        image.setPixelColor(0, 0, QColor(0, 0, 0));
        image.setPixelColor(1, 0, QColor(100, 100, 100));
        image.setPixelColor(2, 0, QColor(200, 200, 200));
        image.setPixelColor(3, 0, Qt::transparent);

        const QImage sepia = Filters::apply(image, Filters::Type::Sepia);
        QVERIFY(sepia.pixelColor(1, 0).red() > sepia.pixelColor(1, 0).blue());
        QCOMPARE(sepia.pixelColor(3, 0).alpha(), 0);

        const QImage posterized = Filters::apply(image, Filters::Type::Posterize, 2);
        QCOMPARE(posterized.pixelColor(1, 0), QColor(0, 0, 0));
        QCOMPARE(posterized.pixelColor(2, 0), QColor(255, 255, 255));

        const QImage blocks = Filters::apply(image, Filters::Type::Pixelate, 2);
        QCOMPARE(blocks.pixelColor(0, 0), blocks.pixelColor(1, 0));
        QCOMPARE(blocks.pixelColor(0, 0).red(), 50);

        const QImage sharp = Filters::apply(image, Filters::Type::Sharpen, 100);
        QVERIFY(sharp.pixelColor(2, 0).red() > 200);
        QCOMPARE(sharp.pixelColor(3, 0).alpha(), 0);
    }

    void oilPaintFilterIsDeterministicAndPreservesTransparency()
    {
        QImage source(9, 9, QImage::Format_ARGB32_Premultiplied);
        source.fill(Qt::blue);
        source.setPixelColor(4, 4, Qt::red);
        source.setPixelColor(8, 8, Qt::transparent);

        const QImage oil = Filters::apply(source, Filters::Type::OilPaint, 1, 8);
        const QImage repeated = Filters::apply(source, Filters::Type::OilPaint, 1, 8);
        QCOMPARE(oil, repeated);
        QCOMPARE(oil.size(), source.size());
        QCOMPARE(oil.pixelColor(4, 4), QColor(Qt::blue));
        QCOMPARE(oil.pixelColor(0, 0), QColor(Qt::blue));
        QCOMPARE(oil.pixelColor(8, 8).alpha(), 0);

        const QImage smallerRadius = Filters::apply(source, Filters::Type::OilPaint, 0, 1);
        QCOMPARE(smallerRadius.size(), source.size());
        QCOMPARE(smallerRadius.pixelColor(8, 8).alpha(), 0);
    }

    void recoveryCopySurvivesUndoHistoryTrimmingWhileDocumentIsUnsaved()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        Document document;
        document.reset(QSize(12, 12), Qt::white);
        AutoSave autoSave(&document, directory.path());

        document.addLayer();
        QVERIFY(autoSave.saveNow());
        const QString recoveryPath = autoSave.path();
        QVERIFY(QFile::exists(recoveryPath));

        // Descarta os comandos anteriores, mas a obra continua alterada e precisa
        // manter a cópia de recuperação disponível.
        document.setUndoHistoryBudget(0);
        QVERIFY(document.undoStack()->count() == 0);
        QVERIFY(!document.undoStack()->isClean());
        QVERIFY(QFile::exists(recoveryPath));

        // O salvamento confirmado pelo documento ainda remove a recuperação na hora.
        document.undoStack()->setClean();
        QVERIFY(!QFile::exists(recoveryPath));
    }

    void recoveryCopyFollowsUnsavedChangesAndDetectsAbandonedFiles()
    {
        QTemporaryDir dir;
        Document doc;
        doc.reset(QSize(16, 16), Qt::white);
        QString abandoned;
        {
            AutoSave autoSave(&doc, dir.path());
            QVERIFY(!autoSave.saveNow()); // nada mudou
            doc.addLayer();
            QVERIFY(autoSave.saveNow());
            QVERIFY(QFile::exists(autoSave.path()));
            QVERIFY(!autoSave.saveNow()); // já está atualizada
            QVERIFY(AutoSave::orphans(dir.path()).isEmpty()); // o dono está vivo

            doc.undoStack()->undo(); // voltou ao estado salvo
            QVERIFY(!QFile::exists(autoSave.path()));
            doc.addLayer();
            QVERIFY(autoSave.saveNow());
            abandoned = autoSave.path();
        }
        // A trava é solta com o objeto, como acontece quando o processo morre.
        QCOMPARE(AutoSave::orphans(dir.path()), QStringList{abandoned});
        AutoSave::discard(abandoned);
        QVERIFY(AutoSave::orphans(dir.path()).isEmpty());
    }

    void recoveryDiscardDoesNotDeleteLiveRecoveryFile()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());

        Document document;
        document.reset(QSize(16, 16), Qt::white);

        AutoSave autoSave(&document, directory.path());
        document.addLayer();
        QVERIFY(autoSave.saveNow());

        const QString recoveryPath = autoSave.path();
        QVERIFY(QFile::exists(recoveryPath));
        QVERIFY(AutoSave::orphans(directory.path()).isEmpty());

        // Uma decisão de descarte antiga não pode remover uma cópia ainda
        // protegida por uma sessão ativa.
        AutoSave::discard(recoveryPath);
        QVERIFY(QFile::exists(recoveryPath));
        QVERIFY(AutoSave::orphans(directory.path()).isEmpty());

        autoSave.remove();
        QVERIFY(!QFile::exists(recoveryPath));
    }

    void recoveryReportsLockAcquisitionFailure()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());

        const QString blockedFolder = directory.filePath(QStringLiteral("not-a-folder"));
        QFile blocker(blockedFolder);
        QVERIFY(blocker.open(QIODevice::WriteOnly));
        QCOMPARE(blocker.write("file"), qint64(4));
        blocker.close();

        Document document;
        document.reset(QSize(16, 16), Qt::white);
        AutoSave autoSave(&document, blockedFolder);
        document.addLayer();

        QString error;
        QVERIFY(!autoSave.saveNow(&error));
        QVERIFY2(!error.isEmpty(), "A falha para obter a trava precisa ser informada.");
        QVERIFY(!QFile::exists(autoSave.path()));
    }

    void atomicFileReplacementRejectsMissingOrEmptyPreparedFile()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString destination = directory.filePath(QStringLiteral("recording.speedpaint"));
        const QString prepared = directory.filePath(QStringLiteral("recording.pending"));

        QFile oldFile(destination);
        QVERIFY(oldFile.open(QIODevice::WriteOnly));
        QCOMPARE(oldFile.write("previous archive"), qint64(16));
        oldFile.close();

        QString error;
        QVERIFY(!AtomicFile::replaceFromFile(
            directory.filePath(QStringLiteral("missing.pending")), destination, &error));
        QVERIFY(!error.isEmpty());

        QFile emptyFile(prepared);
        QVERIFY(emptyFile.open(QIODevice::WriteOnly));
        emptyFile.close();
        error.clear();
        QVERIFY(!AtomicFile::replaceFromFile(prepared, destination, &error));
        QVERIFY(!error.isEmpty());
        QVERIFY(QFileInfo::exists(prepared)); // preserva o arquivo para diagnóstico ou nova tentativa

        QFile preserved(destination);
        QVERIFY(preserved.open(QIODevice::ReadOnly));
        QCOMPARE(preserved.readAll(), QByteArray("previous archive"));
        preserved.close();

        QVERIFY(QFile::remove(prepared));
        QFile newFile(prepared);
        QVERIFY(newFile.open(QIODevice::WriteOnly));
        QCOMPARE(newFile.write("replacement archive"), qint64(19));
        newFile.close();

        // A origem e o destino idênticos não podem substituir e depois apagar
        // o próprio arquivo preparado.
        error.clear();
        QVERIFY(!AtomicFile::replaceFromFile(prepared, prepared, &error));
        QVERIFY(!error.isEmpty());
        QFile samePath(prepared);
        QVERIFY(samePath.open(QIODevice::ReadOnly));
        QCOMPARE(samePath.readAll(), QByteArray("replacement archive"));
        samePath.close();

        QVERIFY2(AtomicFile::replaceFromFile(prepared, destination, &error),
                 qPrintable(error));
        QVERIFY(!QFile::exists(prepared));
        QFile replaced(destination);
        QVERIFY(replaced.open(QIODevice::ReadOnly));
        QCOMPARE(replaced.readAll(), QByteArray("replacement archive"));
    }

    void recoverySnapshotKeepsSpeedpaintWhenDocumentBecomesClean()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());

        Document document;
        document.reset(QSize(40, 30), Qt::white);
        ProcessRecorder recorder;
        AutoSave autoSave(&document, directory.path(), nullptr, &recorder);

        document.addLayer();
        QImage frame(40, 30, QImage::Format_RGB32);
        frame.fill(Qt::red);
        recorder.addFrame(frame);
        frame.fill(Qt::green);
        recorder.addFrame(frame);
        autoSave.markRecordingChanged();
        QVERIFY(autoSave.saveNow());

        const QString recoveryPath = autoSave.path();
        const QString archivePath = recoveryPath + QStringLiteral(".speedpaint");
        QVERIFY(QFile::exists(recoveryPath));
        QVERIFY(QFile::exists(archivePath));

        // O documento pode voltar ao estado limpo por undo enquanto a gravação
        // continua contendo uma operação que precisa ser preservada.
        frame.fill(Qt::blue);
        recorder.addFrame(frame);
        autoSave.markRecordingChanged();
        document.undoStack()->setClean();
        QVERIFY(QFile::exists(recoveryPath));
        QVERIFY(QFile::exists(archivePath));
        QVERIFY(autoSave.saveNow());

        Document restoredDocument;
        QString error;
        QVERIFY2(FileIO::loadProject(restoredDocument, recoveryPath, &error),
                 qPrintable(error));
        QVERIFY(restoredDocument.undoStack()->isClean());

        ProcessRecorder restoredRecorder;
        QVERIFY2(restoredRecorder.loadArchive(archivePath, &error), qPrintable(error));
        QCOMPARE(restoredRecorder.frameCount(), 3);
        QVERIFY(restoredRecorder.frameAt(2).pixelColor(20, 15).blue()
                > restoredRecorder.frameAt(2).pixelColor(20, 15).red());

        autoSave.remove();
        QVERIFY(!QFile::exists(recoveryPath));
        QVERIFY(!QFile::exists(archivePath));
        QVERIFY(!QFile::exists(archivePath + QStringLiteral(".pending")));
    }

    void recoveryKeepsPreparedSpeedpaintWhenArchiveCommitFails()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());

        Document document;
        document.reset(QSize(64, 48), Qt::white);
        ProcessRecorder recorder;
        AutoSave autoSave(&document, directory.path(), nullptr, &recorder);

        document.addLayer();
        QImage frame(64, 48, QImage::Format_RGB32);
        frame.fill(Qt::red);
        recorder.addFrame(frame);
        frame.fill(Qt::blue);
        recorder.addFrame(frame);
        autoSave.markRecordingChanged();
        autoSave.markRecoveryChanged();

        const QString archivePath = autoSave.path() + QStringLiteral(".speedpaint");
        const QString pendingPath = archivePath + QStringLiteral(".pending");
        QVERIFY(QDir().mkpath(archivePath));

        QString error;
        QVERIFY(!autoSave.saveNow(&error));
        QVERIFY(!error.isEmpty());
        QVERIFY(QFileInfo(pendingPath).isFile());

        ProcessRecorder staged;
        QVERIFY2(staged.loadArchive(pendingPath, &error), qPrintable(error));
        QCOMPARE(staged.frameCount(), 2);
        const QColor stagedLatest = staged.frameAt(1).pixelColor(32, 24);
        QVERIFY(stagedLatest.blue() > stagedLatest.red());

        QDir blockedArchiveDirectory(archivePath);
        QVERIFY(blockedArchiveDirectory.removeRecursively());
        QVERIFY2(autoSave.saveNow(&error), qPrintable(error));
        QVERIFY(QFileInfo(archivePath).isFile());
        QVERIFY(!QFileInfo::exists(pendingPath));

        ProcessRecorder committed;
        QVERIFY2(committed.loadArchive(archivePath, &error), qPrintable(error));
        QCOMPARE(committed.frameCount(), 2);
        const QColor committedLatest = committed.frameAt(1).pixelColor(32, 24);
        QVERIFY(committedLatest.blue() > committedLatest.red());

        autoSave.remove();
    }

    void recoveryKeepsPreparedSpeedpaintWhenProjectSnapshotFails()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());

        Document document;
        document.reset(QSize(64, 48), Qt::white);
        ProcessRecorder recorder;
        AutoSave autoSave(&document, directory.path(), nullptr, &recorder);

        document.addLayer();
        QImage frame(64, 48, QImage::Format_RGB32);
        frame.fill(Qt::red);
        recorder.addFrame(frame);
        frame.fill(Qt::blue);
        recorder.addFrame(frame);
        autoSave.markRecordingChanged();
        autoSave.markRecoveryChanged();

        const QString recoveryPath = autoSave.path();
        const QString archivePath = recoveryPath + QStringLiteral(".speedpaint");
        const QString pendingPath = archivePath + QStringLiteral(".pending");
        QVERIFY(QDir().mkpath(recoveryPath));

        QString error;
        QVERIFY(!autoSave.saveNow(&error));
        QVERIFY(!error.isEmpty());
        QVERIFY(QFileInfo(pendingPath).isFile());

        ProcessRecorder staged;
        QVERIFY2(staged.loadArchive(pendingPath, &error), qPrintable(error));
        QCOMPARE(staged.frameCount(), 2);

        QDir blockedProjectDirectory(recoveryPath);
        QVERIFY(blockedProjectDirectory.removeRecursively());
        QVERIFY2(autoSave.saveNow(&error), qPrintable(error));
        QVERIFY(QFileInfo(recoveryPath).isFile());
        QVERIFY(QFileInfo(archivePath).isFile());
        QVERIFY(!QFileInfo::exists(pendingPath));

        ProcessRecorder committed;
        QVERIFY2(committed.loadArchive(archivePath, &error), qPrintable(error));
        QCOMPARE(committed.frameCount(), 2);

        autoSave.remove();
    }

    void drawingRulersKeepPointsOnTheirShape()
    {
        DrawingRuler ruler;
        ruler.center = QPointF(100, 100);

        ruler.type = DrawingRuler::Type::Parallel;
        ruler.angle = 0;
        QCOMPARE(ruler.constrain({10, 20}, {60, 55}), QPointF(60, 20));

        ruler.type = DrawingRuler::Type::Radial;
        const QPointF radial = ruler.constrain({150, 100}, {180, 130});
        QCOMPARE(radial, QPointF(180, 100));

        ruler.type = DrawingRuler::Type::Ellipse;
        ruler.ratio = 0.5;
        const QPointF start(150, 100); // raio horizontal 50, vertical 25
        const QPointF top = ruler.constrain(start, {100, 0});
        QVERIFY(QLineF(top, QPointF(100, 75)).length() < 0.01);
        const QVector<QPointF> arc = ruler.path(start, start, top);
        QVERIFY(arc.size() > 5);
        for (const QPointF &point : arc) {
            const QPointF d = point - ruler.center;
            QVERIFY(std::abs(d.x() * d.x() / 2500.0 + d.y() * d.y() / 625.0 - 1.0) < 0.001);
        }

        ruler.type = DrawingRuler::Type::Curved;
        ruler.curveStart = QPointF(0, 0);
        ruler.curveControl1 = QPointF(0, 100);
        ruler.curveControl2 = QPointF(100, 100);
        ruler.curveEnd = QPointF(100, 0);
        const QPointF crown = ruler.curvePoint(0.5);
        QCOMPARE(crown, QPointF(50, 75));
        const QPointF projected = ruler.constrain({0, 0}, crown + QPointF(0, 6));
        QVERIFY(QLineF(projected, crown).length() < 0.1);

        const QVector<QPointF> curvedPath = ruler.path(
            {0, 0}, ruler.curveStart, ruler.curveEnd);
        QVERIFY(curvedPath.size() > 20);
        QVERIFY(QLineF(curvedPath.constLast(), ruler.curveEnd).length() < 0.1);
        for (const QPointF &point : curvedPath)
            QVERIFY(QLineF(ruler.constrain(point, point), point).length() < 0.1);
    }

    void speechBalloonDrawsOutlineTailAndFittedText()
    {
        Comic::Balloon b;
        b.body = QRectF(50, 50, 200, 120);
        b.tail = Comic::Balloon::Tail::Down;
        b.tailLength = 60;
        const QImage empty = Comic::balloonLayer(QSize(300, 300), b);
        QCOMPARE(empty.pixelColor(150, 110), QColor(Qt::white)); // miolo
        QCOMPARE(empty.pixelColor(50, 110), QColor(Qt::black));  // contorno
        QCOMPARE(empty.pixelColor(10, 10).alpha(), 0);           // fora
        QVERIFY(empty.pixelColor(150, 200).alpha() > 0);         // rabicho

        b.tail = Comic::Balloon::Tail::None;
        QCOMPARE(Comic::balloonLayer(QSize(300, 300), b).pixelColor(150, 200).alpha(), 0);

        b.text = QStringLiteral("Oi");
        const int shortSize = Comic::fittedFontSize(b);
        b.text = QStringLiteral("Uma fala bem mais comprida, que precisa de várias linhas para caber");
        QVERIFY(Comic::fittedFontSize(b) < shortSize);
        QVERIFY(Comic::balloonLayer(QSize(300, 300), b) != empty);

        for (const auto shape : {Comic::Balloon::Shape::Rounded, Comic::Balloon::Shape::Thought,
                                 Comic::Balloon::Shape::Shout, Comic::Balloon::Shape::Caption}) {
            b.shape = shape;
            QCOMPARE(Comic::balloonLayer(QSize(300, 300), b).pixelColor(150, 55).alpha(), 255);
        }
    }

    void effectFiltersProduceTheExpectedPixels()
    {
        QImage source(60, 60, QImage::Format_ARGB32_Premultiplied);
        source.fill(Qt::transparent);
        {
            QPainter p(&source);
            p.fillRect(20, 20, 20, 20, Qt::white);
        }
        const QImage ring = Filters::apply(source, Filters::Type::Outline, 4, 0, 1.0, Qt::red);
        QCOMPARE(ring.pixelColor(30, 30), QColor(Qt::white));
        QCOMPARE(ring.pixelColor(17, 30), QColor(Qt::red));
        QCOMPARE(ring.pixelColor(10, 30).alpha(), 0);
        QCOMPARE(ring.pixelColor(15, 15).alpha(), 0); // o canto é arredondado

        const QImage mapped = Filters::apply(source, Filters::Type::GradientMap, 100, 0, 1.0,
                                             Qt::red, Qt::blue);
        QCOMPARE(mapped.pixelColor(30, 30), QColor(Qt::blue));
        QCOMPARE(mapped.pixelColor(5, 5).alpha(), 0);

        const QImage split = Filters::apply(source, Filters::Type::ChromaticAberration, 3);
        QCOMPARE(split.pixelColor(18, 30), QColor(0, 0, 255));
        QCOMPARE(split.pixelColor(41, 30), QColor(255, 0, 0));

        const QImage grain = Filters::apply(source, Filters::Type::Noise, 50);
        QVERIFY(grain != source);
        QCOMPARE(grain, Filters::apply(source, Filters::Type::Noise, 50));
        QCOMPARE(grain.pixelColor(5, 5).alpha(), 0);

        const QImage glow = Filters::apply(source, Filters::Type::Glow, 6, 100);
        QVERIFY(glow.pixelColor(17, 30).alpha() > 0);
    }

    void toneAndTintEffectsKeepThePixels()
    {
        Document doc;
        doc.reset(QSize(60, 40), Qt::white);
        QImage gray(20, 20, QImage::Format_ARGB32_Premultiplied);
        gray.fill(QColor(128, 128, 128));
        doc.addImageLayer(gray, {20, 10}, QStringLiteral("a"));
        const int art = doc.activeIndex();
        const QImage original = doc.layer(art).image;

        LayerEffects effects;
        effects.toneEnabled = true;
        effects.tintEnabled = true;
        effects.tintColor = Qt::blue;
        doc.setLayerEffects(art, effects);
        const QImage result = doc.composite();
        int blue = 0, white = 0;
        for (int y = 10; y < 30; ++y)
            for (int x = 20; x < 40; ++x) {
                blue += result.pixelColor(x, y) == QColor(Qt::blue);
                white += result.pixelColor(x, y) == QColor(Qt::white);
            }
        QVERIFY(blue > 80 && white > 80); // cinza médio: pontos e vãos
        QCOMPARE(doc.layer(art).image, original);

        QTemporaryDir dir;
        QString error;
        const QString project = dir.filePath(QStringLiteral("t.aris"));
        QVERIFY2(FileIO::saveProject(doc, project, &error), qPrintable(error));
        Document loaded;
        QVERIFY2(FileIO::loadProject(loaded, project, &error), qPrintable(error));
        QVERIFY(loaded.layer(art).effects == doc.layer(art).effects);
        QCOMPARE(loaded.composite(), result);
    }

    void toneAdjustmentLayersChangeOnlyTheComposite()
    {
        Document doc;
        doc.reset(QSize(20, 20), QColor(100, 100, 100));
        doc.addAdjustmentLayer();
        const int node = doc.activeIndex();
        LayerAdjustments levels;
        levels.enabled = true;
        levels.levelsWhite = 100;
        doc.setLayerAdjustments(node, levels);
        QCOMPARE(doc.composite().pixelColor(5, 5), QColor(Qt::white));

        LayerAdjustments tones;
        tones.enabled = true;
        tones.posterize = 2;
        tones.gradientStrength = 100;
        tones.gradientFrom = Qt::red;
        tones.gradientTo = Qt::blue;
        doc.setLayerAdjustments(node, tones);
        const QColor result = doc.composite().pixelColor(5, 5);
        QCOMPARE(result, QColor(Qt::red));
        QCOMPARE(doc.layer(0).image.pixelColor(5, 5), QColor(100, 100, 100));

        QTemporaryDir dir;
        QString error;
        const QString project = dir.filePath(QStringLiteral("n.aris"));
        QVERIFY2(FileIO::saveProject(doc, project, &error), qPrintable(error));
        Document loaded;
        QVERIFY2(FileIO::loadProject(loaded, project, &error), qPrintable(error));
        QVERIFY(loaded.layer(node).adjustments == doc.layer(node).adjustments);
        QCOMPARE(loaded.composite().pixelColor(5, 5), result);
    }

    void documentUndoMacrosAreOneBudgetedCommand()
    {
        Document document;
        document.reset(QSize(8, 8), Qt::white);
        document.setUndoHistoryBudget(16 * 1024);

        document.beginUndoMacro(QStringLiteral("Ação composta"));
        document.addLayer();
        document.setLayerOpacity(document.activeIndex(), 0.4);
        document.endUndoMacro();

        QCOMPARE(document.layerCount(), 3);
        QCOMPARE(document.activeLayer().opacity, 0.4);
        QCOMPARE(document.undoStack()->count(), 1);

        document.undoStack()->undo();
        QCOMPARE(document.layerCount(), 2);
        QCOMPARE(document.layer(1).opacity, 1.0);

        document.undoStack()->redo();
        QCOMPARE(document.layerCount(), 3);
        QCOMPARE(document.activeLayer().opacity, 0.4);
    }

    void autoActionReplaysStepsAsOneUndo()
    {
        QImage red(20, 20, QImage::Format_ARGB32_Premultiplied);
        red.fill(Qt::red);
        Document doc;
        doc.reset(QSize(20, 20), Qt::white);
        QVector<AutoAction::Step> steps;
        connect(&doc, &Document::stepDone, this,
                [&steps](const AutoAction::Step &s) { AutoAction::append(steps, s); });
        doc.duplicateLayer();
        doc.setLayerOpacity(doc.activeIndex(), 0.8);
        doc.setLayerOpacity(doc.activeIndex(), 0.5);
        doc.setLayerBlend(doc.activeIndex(), QPainter::CompositionMode_Multiply);
        steps.append({AutoAction::Op::Filter, int(Filters::Type::Invert)});
        QCOMPARE(steps.size(), 4);
        disconnect(&doc, &Document::stepDone, this, nullptr);

        const QVector<AutoAction::Action> saved =
            AutoAction::fromJson(AutoAction::toJson({{QStringLiteral("x"), steps}}));
        QCOMPARE(saved.size(), 1);
        Document other;
        other.reset(QSize(20, 20), Qt::white);
        const int before = other.undoStack()->index();
        AutoAction::play(other, saved.first().steps);
        QCOMPARE(other.layerCount(), 3);
        QCOMPARE(other.activeLayer().opacity, 0.5);
        QCOMPARE(other.activeLayer().blend, QPainter::CompositionMode_Multiply);
        QCOMPARE(other.undoStack()->index(), before + 1);
        other.undoStack()->undo();
        QCOMPARE(other.layerCount(), 2);
    }

    void pagesKeepTheirOwnArtThroughSaveAndReorder()
    {
        Document doc;
        doc.reset(QSize(30, 30), Qt::red);
        QString error;
        QVERIFY2(Pages::add(doc, false, &error), qPrintable(error));
        QCOMPARE(doc.pageCount(), 2);
        QCOMPARE(doc.currentPage(), 1);
        QVERIFY(!doc.undoStack()->isClean());
        QCOMPARE(doc.composite().pixelColor(5, 5), QColor(Qt::white));
        QVERIFY(Pages::add(doc, true));
        QVERIFY(Pages::goTo(doc, 0));
        QCOMPARE(doc.composite().pixelColor(5, 5), QColor(Qt::red));
        QVERIFY(Pages::move(doc, 2));
        QCOMPARE(doc.currentPage(), 2);

        QTemporaryDir dir;
        const QString project = dir.filePath(QStringLiteral("p.aris"));
        QVERIFY2(FileIO::saveProject(doc, project, &error), qPrintable(error));
        Document loaded;
        QVERIFY2(FileIO::loadProject(loaded, project, &error), qPrintable(error));
        QCOMPARE(loaded.pageCount(), 3);
        QCOMPARE(loaded.currentPage(), 2);
        QCOMPARE(Pages::render(loaded, 0).pixelColor(5, 5), QColor(Qt::white));
        QCOMPARE(Pages::render(loaded, 2).pixelColor(5, 5), QColor(Qt::red));
        QVERIFY(Pages::remove(loaded));
        QCOMPARE(loaded.pageCount(), 2);
        QCOMPARE(loaded.composite().pixelColor(5, 5), QColor(Qt::white));
        loaded.reset(QSize(10, 10), Qt::white);
        QCOMPARE(loaded.pageCount(), 1);
    }

    void vectorStrokesStayEditableAndCanBeErased()
    {
        VectorStroke profile;
        profile.points = {{5, 20}, {10, 20}, {20, 20.4}, {35, 20}};
        profile.width = 10;
        profile.widths = {2, 30, 8, 10};
        const VectorStroke simplified = VectorLayer::simplify(profile);
        QCOMPARE(simplified.points.size(), 4);
        const QVector<qreal> expectedWidths{2, 30, 8, 10};
        QCOMPARE(simplified.widths, expectedWidths);

        VectorStroke line;
        line.points = VectorLayer::simplify({{5, 20}, {10, 20}, {20, 20.4}, {35, 20}});
        line.width = 6;
        line.widths = {2, 10};
        line.color = Qt::red;
        QCOMPARE(line.points.size(), 2);
        VectorStroke other = line;
        other.points = {{5, 35}, {35, 35}};
        const QVector<VectorStroke> strokes{line, other};
        const QImage image = VectorLayer::render(QSize(40, 40), strokes);
        QCOMPARE(image.pixelColor(20, 20), QColor(Qt::red));
        VectorStroke translucent = line;
        translucent.color = QColor(255, 0, 0, 128);
        const QImage translucentImage = VectorLayer::render(QSize(40, 40), {translucent});
        QCOMPARE(translucentImage.pixelColor(20, 20).alpha(), 128);
        QVERIFY(image.pixelColor(35, 23).alpha() > 0); // extremidade larga
        QCOMPARE(image.pixelColor(5, 23).alpha(), 0); // extremidade fina
        const LayerObject::Object object =
            LayerObject::unpack(LayerObject::pack(strokes, image), image);
        QCOMPARE(object.kind, LayerObject::Kind::Vector);
        QVERIFY(object.strokes == strokes);
        QCOMPARE(object.strokes.first().widths, line.widths);

        // Sem a extensão final, o leitor trata o vetor como um traço legado uniforme.
        VectorStroke legacyStroke = line;
        legacyStroke.widths.clear();
        QByteArray legacyObject = LayerObject::pack({legacyStroke}, VectorLayer::render(
            QSize(40, 40), {legacyStroke}));
        legacyObject.chop(12); // marcador, quantidade e vetor de larguras vazio
        const QImage legacyImage = VectorLayer::render(QSize(40, 40), {legacyStroke});
        const LayerObject::Object legacyDecoded = LayerObject::unpack(legacyObject, legacyImage);
        QCOMPARE(legacyDecoded.kind, LayerObject::Kind::Vector);
        QVERIFY(legacyDecoded.strokes.first().widths.isEmpty());

        const QImage blank = Document::blankImage(QSize(40, 40));
        QCOMPARE(LayerObject::unpack(LayerObject::pack(QVector<VectorStroke>(), blank), blank).kind,
                 LayerObject::Kind::Vector);

        const auto left = VectorLayer::erase(strokes, {{20, 10}, {20, 24}}, 2);
        QCOMPARE(left.size(), 1);
        QVERIFY(left.first() == other);

        // A borracha não deve usar a largura máxima na parte fina do mesmo traço.
        const auto missesThinEnd = VectorLayer::erase(strokes, {{6, 22}}, 0.2);
        QCOMPARE(missesThinEnd.size(), 2);
        const auto touchesWideEnd = VectorLayer::erase(strokes, {{34, 23}}, 0.2);
        QCOMPARE(touchesWideEnd.size(), 1);
        QVERIFY(touchesWideEnd.first() == other);

        VectorStroke rectangle;
        rectangle.points = {{8, 8}, {32, 8}, {32, 32}, {8, 32}};
        rectangle.width = 4;
        rectangle.closed = true;
        rectangle.filled = true;
        rectangle.color = Qt::blue;
        const QImage filledImage = VectorLayer::render(QSize(40, 40), {rectangle});
        QCOMPARE(filledImage.pixelColor(20, 20), QColor(Qt::blue));
        QVERIFY(VectorLayer::distance(rectangle, {20, 20}) < 0.0);
        const LayerObject::Object filledObject = LayerObject::unpack(
            LayerObject::pack({rectangle}, filledImage), filledImage);
        QCOMPARE(filledObject.kind, LayerObject::Kind::Vector);
        QCOMPARE(filledObject.strokes.first().closed, true);
        QCOMPARE(filledObject.strokes.first().filled, true);
        QCOMPARE(filledObject.strokes.first(), rectangle);
        QVERIFY(VectorLayer::erase({rectangle}, {{20, 20}}, 1).isEmpty());
    }

    void vectorPressureProfileSurvivesProjectRoundTrip()
    {
        Document doc;
        doc.reset(QSize(40, 40), Qt::white);

        VectorStroke stroke;
        stroke.points = {{4, 20}, {36, 20}};
        stroke.width = 12;
        stroke.widths = {3, 12};
        stroke.color = Qt::blue;
        VectorStroke rectangle;
        rectangle.points = {{10, 10}, {30, 10}, {30, 30}, {10, 30}};
        rectangle.width = 4;
        rectangle.closed = true;
        rectangle.filled = true;
        rectangle.color = Qt::green;
        const QVector<VectorStroke> sourceStrokes{stroke, rectangle};
        const QImage image = VectorLayer::render(doc.size(), sourceStrokes);
        doc.addImageLayer(image, QPoint(), QStringLiteral("Vetor com pressão e forma"),
                          LayerObject::pack(sourceStrokes, image));

        QString error;
        const QByteArray data = FileIO::projectData(doc, false, &error);
        QVERIFY2(!data.isEmpty(), qPrintable(error));

        Document loaded;
        QVERIFY2(FileIO::loadData(loaded, data, &error), qPrintable(error));
        int vectorIndex = -1;
        for (int i = 0; i < loaded.layerCount(); ++i) {
            const Layer &layer = loaded.layer(i);
            if (LayerObject::unpack(layer.object, layer.image).kind == LayerObject::Kind::Vector)
                vectorIndex = i;
        }
        QVERIFY(vectorIndex >= 0);
        const LayerObject::Object decoded = LayerObject::unpack(
            loaded.layer(vectorIndex).object, loaded.layer(vectorIndex).image);
        QCOMPARE(decoded.strokes.size(), 2);
        QCOMPARE(decoded.strokes.first().widths, stroke.widths);
        QVERIFY(decoded.strokes.last().closed);
        QVERIFY(decoded.strokes.last().filled);
        QCOMPARE(decoded.strokes.last().points, rectangle.points);
    }

    void vectorSymmetryCopiesUseIndependentReflectionsAndRadialRepeats()
    {
        VectorStroke stroke;
        stroke.points = {{25, 10}, {30, 10}};
        stroke.width = 6;
        stroke.widths = {2, 6};
        stroke.color = Qt::red;

        const auto mirrored = VectorLayer::symmetryCopies(
            stroke, QSize(40, 40), true, true, 1, QPointF(0.5, 0.5), 0.0);
        QCOMPARE(mirrored.size(), 4);
        QCOMPARE(mirrored.at(0).points, stroke.points);
        QCOMPARE(mirrored.at(1).points.first(), QPointF(15, 10));
        QCOMPARE(mirrored.at(2).points.first(), QPointF(25, 30));
        QCOMPARE(mirrored.at(3).points.first(), QPointF(15, 30));
        QCOMPARE(mirrored.at(3).widths, stroke.widths);

        const auto radial = VectorLayer::symmetryCopies(
            stroke, QSize(40, 40), false, false, 4, QPointF(0.5, 0.5), 0.0);
        QCOMPARE(radial.size(), 4);

        VectorStroke diameter;
        diameter.points = {{10, 20}, {30, 20}};
        diameter.width = 4;
        const auto sameFootprint = VectorLayer::symmetryCopies(
            diameter, QSize(40, 40), false, false, 2, QPointF(0.5, 0.5), 0.0);
        QCOMPARE(sameFootprint.size(), 1); // rotação de 180° só inverte a ordem dos nós

        diameter.widths = {2, 6};
        const auto differentPressure = VectorLayer::symmetryCopies(
            diameter, QSize(40, 40), false, false, 2, QPointF(0.5, 0.5), 0.0);
        QCOMPARE(differentPressure.size(), 2); // o perfil assimétrico continua distinto

        VectorStroke onAxis;
        onAxis.points = {{20, 8}, {20, 14}};
        const auto deduplicated = VectorLayer::symmetryCopies(
            onAxis, QSize(40, 40), true, false, 1, QPointF(0.5, 0.5), 0.0);
        QCOMPARE(deduplicated.size(), 1);
    }

    void animationFramesFollowLayersAndExportAsGif()
    {
        Document doc;
        doc.reset(QSize(40, 30), Qt::white); // fundo + camada vazia
        QImage dot(10, 10, QImage::Format_ARGB32_Premultiplied);
        dot.fill(Qt::red);
        doc.addImageLayer(dot, {2, 2}, QStringLiteral("a"));
        dot.fill(Qt::blue);
        doc.addImageLayer(dot, {20, 12}, QStringLiteral("b"));
        doc.removeRange(1, 1); // tira a camada vazia
        AnimationSettings settings;
        settings.enabled = true;
        settings.fps = 10;
        doc.setAnimation(settings);
        QCOMPARE(Animation::units(doc.layers()).size(), 3);
        QVector<QImage> frames = Animation::frames(doc);
        QCOMPARE(frames.size(), 2);
        QCOMPARE(frames.at(0).pixelColor(5, 5), QColor(Qt::red));
        QCOMPARE(frames.at(0).pixelColor(25, 15), QColor(Qt::white));
        QCOMPARE(frames.at(1).pixelColor(25, 15), QColor(Qt::blue));

        doc.swapRanges(1, 1, 2);
        QCOMPARE(doc.layer(1).name, QStringLiteral("b"));
        QVERIFY(doc.duplicateRange(1, 1));
        QCOMPARE(Animation::frames(doc).size(), 3);
        doc.undoStack()->undo();
        doc.undoStack()->undo();

        QTemporaryDir dir;
        QString error;
        const QString project = dir.filePath(QStringLiteral("a.aris"));
        QVERIFY2(FileIO::saveProject(doc, project, &error), qPrintable(error));
        Document loaded;
        QVERIFY2(FileIO::loadProject(loaded, project, &error), qPrintable(error));
        QVERIFY(loaded.animation() == settings);

        const QString gif = dir.filePath(QStringLiteral("a.gif"));
        QVERIFY2(Gif::save(frames, 10, gif, &error), qPrintable(error));
        QImageReader reader(gif);
        if (!reader.canRead())
            QSKIP("Sem leitor de GIF neste Qt.");
        const QImage first = reader.read().convertToFormat(QImage::Format_RGB32);
        QCOMPARE(first.pixelColor(5, 5), QColor(Qt::red));
        QCOMPARE(reader.nextImageDelay(), 100);
        const QImage second = reader.read().convertToFormat(QImage::Format_RGB32);
        QCOMPARE(second.pixelColor(25, 15), QColor(Qt::blue));
    }

    void animationHoldsOnionAudioPersistAndExpand()
    {
        Document doc;
        doc.reset(QSize(40, 30), Qt::white);
        QImage dot(10, 10, QImage::Format_ARGB32_Premultiplied);
        dot.fill(Qt::red);
        doc.addImageLayer(dot, {2, 2}, QStringLiteral("a"));
        dot.fill(Qt::blue);
        doc.addImageLayer(dot, {20, 12}, QStringLiteral("b"));
        doc.removeRange(1, 1);
        AnimationSettings settings;
        settings.enabled = true;
        settings.fps = 12;
        settings.loop = false;
        settings.masterVolume = 65;
        settings.snapClips = false;
        settings.onionBefore = 3;
        settings.onionAfter = 0;
        AudioTrack track;
        track.path = QStringLiteral("/tmp/som.wav");
        track.offsetMs = 500;
        track.volume = 150;
        track.fadeInMs = 350;
        track.fadeOutMs = 600;
        track.trimStartMs = 1200;
        track.trimEndMs = 4200;
        track.muted = true;
        track.trackId = 77;
        track.trackVolume = 80;
        track.trackMuted = true;
        settings.audio.append(track);
        AudioTrack secondClip = track;
        secondClip.path = QStringLiteral("/tmp/efeito.wav");
        secondClip.offsetMs = 1800;
        secondClip.volume = 60;
        secondClip.muted = false;
        settings.audio.append(secondClip);
        doc.setAnimation(settings);
        doc.setLayerFrameHold(1, 3);
        doc.setLayerFrameHold(2, 99); // limitado a MaxHold
        QCOMPARE(Animation::holds(doc), (QVector<int>{3, AnimationSettings::MaxHold}));
        const QVector<int> map = Animation::tickMap(Animation::holds(doc));
        QCOMPARE(map.size(), 3 + AnimationSettings::MaxHold);
        QCOMPARE(map.at(2), 0);
        QCOMPARE(map.at(3), 1);
        QCOMPARE(Animation::expand(Animation::frames(doc), Animation::holds(doc)).size(), map.size());
        QCOMPARE(Animation::durationMs({6, 6}, 12), 1000);

        doc.undoStack()->undo(); // desfaz a duração do quadro 2
        QCOMPARE(Animation::holds(doc).value(1), 1);
        doc.undoStack()->redo();

        QTemporaryDir dir;
        QString error;
        const QString project = dir.filePath(QStringLiteral("h.aris"));
        QVERIFY2(FileIO::saveProject(doc, project, &error), qPrintable(error));
        Document loaded;
        QVERIFY2(FileIO::loadProject(loaded, project, &error), qPrintable(error));
        QVERIFY(loaded.animation() == doc.animation());
        QVERIFY(!loaded.animation().loop);
        QCOMPARE(loaded.animation().audio.size(), 2);
        QCOMPARE(loaded.animation().audio.at(0).volume, 150);
        QCOMPARE(loaded.animation().audio.at(0).fadeInMs, 350);
        QCOMPARE(loaded.animation().audio.at(0).fadeOutMs, 600);
        QCOMPARE(loaded.animation().audio.at(0).trimStartMs, 1200);
        QCOMPARE(loaded.animation().audio.at(0).trimEndMs, 4200);
        QVERIFY(loaded.animation().audio.at(0).muted);
        QCOMPARE(loaded.animation().audio.at(0).trackId, quint32(77));
        QCOMPARE(loaded.animation().audio.at(1).trackId, quint32(77));
        QCOMPARE(loaded.animation().audio.at(0).trackVolume, 80);
        QVERIFY(loaded.animation().audio.at(0).trackMuted);
        QCOMPARE(loaded.animation().audio.at(1).trackVolume, 80);
        QVERIFY(loaded.animation().audio.at(1).trackMuted);
        QCOMPARE(loaded.animation().masterVolume, 65);
        QVERIFY(!loaded.animation().snapClips);
        QCOMPARE(Animation::holds(loaded), Animation::holds(doc));

        Document normalized;
        AnimationSettings invalidTrim;
        AudioTrack invalidTrack;
        invalidTrack.trimStartMs = 3600001;
        invalidTrack.trimEndMs = 500;
        invalidTrim.audio.append(invalidTrack);
        normalized.setAnimation(invalidTrim);
        QCOMPARE(normalized.animation().audio.at(0).trimStartMs, 3600000);
        QCOMPARE(normalized.animation().audio.at(0).trimEndMs, 0);
        invalidTrim.masterVolume = 999;
        normalized.setAnimation(invalidTrim);
        QCOMPARE(normalized.animation().masterVolume, 200);
    }

    void animationProjectRoundTripsMoreThanEightClipsOnOneTrack()
    {
        Document doc;
        doc.reset(QSize(24, 16), Qt::white);

        AnimationSettings settings;
        settings.enabled = true;
        settings.fps = 12;
        settings.masterVolume = 90;
        for (int i = 0; i < 12; ++i) {
            AudioTrack clip;
            clip.path = QStringLiteral("track-a-clip-%1.wav").arg(i);
            clip.trackId = 42;
            clip.offsetMs = i * 250;
            clip.volume = 100 - i * 3;
            clip.trackVolume = 80;
            // O mute pertence à faixa e é compartilhado por seus clipes.
            clip.trackMuted = true;
            clip.muted = (i == 5);
            settings.audio.append(clip);
        }

        doc.setAnimation(settings);
        QCOMPARE(doc.animation().audio.size(), 12);
        for (const AudioTrack &clip : doc.animation().audio)
            QCOMPARE(clip.trackId, quint32(42));

        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(QStringLiteral("many-audio-clips.aris"));
        QString error;
        QVERIFY2(FileIO::saveProject(doc, path, &error), qPrintable(error));

        Document loaded;
        QVERIFY2(FileIO::loadProject(loaded, path, &error), qPrintable(error));
        QCOMPARE(loaded.animation().audio.size(), 12);
        for (int i = 0; i < 12; ++i) {
            const AudioTrack &clip = loaded.animation().audio.at(i);
            QCOMPARE(clip.trackId, quint32(42));
            QCOMPARE(clip.offsetMs, i * 250);
            QCOMPARE(clip.trackVolume, 80);
            QVERIFY(clip.trackMuted);
            QCOMPARE(clip.muted, i == 5);
        }
    }

    void animationPlaybackMapSupportsPingPongWithoutDuplicatingEdges()
    {
        QCOMPARE(Animation::playbackMap({1, 1, 1}, false), (QVector<int>{0, 1, 2}));
        QCOMPARE(Animation::playbackMap({1, 1, 1}, true), (QVector<int>{0, 1, 2, 1}));
        QCOMPARE(Animation::playbackMap({2, 1, 3}, true),
                 (QVector<int>{0, 0, 1, 2, 2, 2, 1}));
        QCOMPARE(Animation::playbackMap({2, 2}, true), (QVector<int>{0, 0, 1, 1}));
        QCOMPARE(Animation::playbackMap({3}, true), (QVector<int>{0, 0, 0}));
    }

    void animationOnionSkinAppearancePersistsInNativeProject()
    {
        Document doc;
        doc.reset(QSize(20, 16), Qt::white);
        doc.addLayer();
        doc.addLayer();

        AnimationSettings settings;
        settings.enabled = true;
        settings.onionBeforeColor = QColor(120, 35, 210);
        settings.onionAfterColor = QColor(25, 160, 210);
        settings.onionBeforeOpacity = 75;
        settings.onionAfterOpacity = 14;
        settings.onionEnabled = false;
        doc.setAnimation(settings);

        QTemporaryDir dir;
        QString error;
        const QString project = dir.filePath(QStringLiteral("onion-style.aris"));
        QVERIFY2(FileIO::saveProject(doc, project, &error), qPrintable(error));

        Document loaded;
        QVERIFY2(FileIO::loadProject(loaded, project, &error), qPrintable(error));
        QCOMPARE(loaded.animation().onionBeforeColor, QColor(120, 35, 210));
        QCOMPARE(loaded.animation().onionAfterColor, QColor(25, 160, 210));
        QCOMPARE(loaded.animation().onionBeforeOpacity, 75);
        QCOMPARE(loaded.animation().onionAfterOpacity, 14);
        QVERIFY(!loaded.animation().onionEnabled);
    }

    void animationPingPongModePersistsInNativeProject()
    {
        Document doc;
        doc.reset(QSize(20, 16), Qt::white);
        doc.addLayer();
        doc.addLayer();

        AnimationSettings settings;
        settings.enabled = true;
        settings.pingPong = true;
        settings.loop = false; // Ida e volta é sempre uma reprodução cíclica.
        doc.setAnimation(settings);
        QVERIFY(doc.animation().pingPong);
        QVERIFY(doc.animation().loop);

        QTemporaryDir dir;
        QString error;
        const QString project = dir.filePath(QStringLiteral("ping-pong.aris"));
        QVERIFY2(FileIO::saveProject(doc, project, &error), qPrintable(error));

        Document loaded;
        QVERIFY2(FileIO::loadProject(loaded, project, &error), qPrintable(error));
        QVERIFY(loaded.animation().pingPong);
        QVERIFY(loaded.animation().loop);
    }

    void pngSequenceExportPreparesEveryFrameBeforeReplacingOutputs()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        const QString basePath = dir.filePath(QStringLiteral("frames.png"));
        const QString firstPath = dir.filePath(QStringLiteral("frames_001.png"));
        const QString secondPath = dir.filePath(QStringLiteral("frames_002.png"));
        const QString thirdPath = dir.filePath(QStringLiteral("frames_003.png"));
        const QByteArray previousFrame = QByteArrayLiteral("quadro anterior preservado");
        const QByteArray staleFrame = QByteArrayLiteral("quadro excedente antigo");

        QFile existing(firstPath);
        QVERIFY(existing.open(QIODevice::WriteOnly));
        QCOMPARE(existing.write(previousFrame), qint64(previousFrame.size()));
        existing.close();

        QFile stale(thirdPath);
        QVERIFY(stale.open(QIODevice::WriteOnly));
        QCOMPARE(stale.write(staleFrame), qint64(staleFrame.size()));
        stale.close();

        QImage first(12, 10, QImage::Format_ARGB32_Premultiplied);
        first.fill(Qt::red);
        const QImage invalidFrame;
        QString error;

        // If any frame cannot be encoded, no previous output is replaced and
        // no early frame from the new sequence becomes visible.
        QVERIFY(!AnimationExport::save({first, invalidFrame}, 12, {},
                                       AnimationExport::Format::PngSequence,
                                       basePath, &error));
        QVERIFY(!error.isEmpty());

        QFile preserved(firstPath);
        QVERIFY(preserved.open(QIODevice::ReadOnly));
        QCOMPARE(preserved.readAll(), previousFrame);
        preserved.close(); // Windows cannot replace a file while this test still holds it open.
        QVERIFY(!QFileInfo::exists(secondPath));
        QFile staleAfterFailure(thirdPath);
        QVERIFY(staleAfterFailure.open(QIODevice::ReadOnly));
        QCOMPARE(staleAfterFailure.readAll(), staleFrame);
        staleAfterFailure.close();

        QImage second(12, 10, QImage::Format_ARGB32_Premultiplied);
        second.fill(Qt::blue);
        QVERIFY2(AnimationExport::save({first, second}, 12, {},
                                       AnimationExport::Format::PngSequence,
                                       basePath, &error), qPrintable(error));

        const QImage savedFirst(firstPath);
        const QImage savedSecond(secondPath);
        QVERIFY(!savedFirst.isNull());
        QVERIFY(!savedSecond.isNull());
        QCOMPARE(savedFirst.pixelColor(4, 4), QColor(Qt::red));
        QCOMPARE(savedSecond.pixelColor(4, 4), QColor(Qt::blue));
        QVERIFY(!QFileInfo::exists(thirdPath)); // stale trailing frame is removed after success.
    }

    void animationExportsVideoWithAudioWhenFfmpegExists()
    {
        bool known = false;
        QCOMPARE(AnimationExport::formatForSuffix(QStringLiteral("MP4"), &known),
                 AnimationExport::Format::Mp4);
        QVERIFY(known);
        AnimationExport::formatForSuffix(QStringLiteral("xyz"), &known);
        QVERIFY(!known);
        AudioTrack track;
        track.path = QStringLiteral("a.wav");
        track.offsetMs = 250;
        track.volume = 50;
        track.fadeInMs = 200;
        track.fadeOutMs = 300;
        track.trimStartMs = 1200;
        track.trimEndMs = 4200;
        const QStringList args = AnimationExport::ffmpegArguments(
            AnimationExport::Format::Mp4, QStringLiteral("f%06d.png"), 8, {track}, 10000,
            QStringLiteral("o.mp4"));
        const QString filterGraph = args.join(' ');
        QVERIFY(filterGraph.contains("atrim=start=1.200:end=4.200"));
        QVERIFY(filterGraph.contains("asetpts=PTS-STARTPTS"));
        QVERIFY(filterGraph.contains("adelay=250"));
        QVERIFY(filterGraph.contains("volume=0.50"));
        QVERIFY(filterGraph.contains("afade=t=in:st=0:d=0.200"));
        QVERIFY(filterGraph.contains("afade=t=out:st=2.700:d=0.300"));
        QVERIFY(args.contains(QStringLiteral("aac")));
        const QStringList quietArgs = AnimationExport::ffmpegArguments(
            AnimationExport::Format::Mp4, QStringLiteral("f%06d.png"), 8, {track}, 10000,
            QStringLiteral("quiet.mp4"), 50);
        QVERIFY(quietArgs.join(' ').contains("volume=0.25"));
        track.muted = true;
        const QStringList mutedArgs = AnimationExport::ffmpegArguments(
            AnimationExport::Format::Mp4, QStringLiteral("f%06d.png"), 8, {track}, 10000,
            QStringLiteral("muted.mp4"), 100);
        QVERIFY(mutedArgs.join(' ').contains("volume=0.00"));
        track.muted = false;
        track.trackMuted = true;
        const QStringList trackMutedArgs = AnimationExport::ffmpegArguments(
            AnimationExport::Format::Mp4, QStringLiteral("f%06d.png"), 8, {track}, 10000,
            QStringLiteral("track-muted.mp4"), 100);
        QVERIFY(trackMutedArgs.join(' ').contains("volume=0.00"));

        const QString ffmpeg = ProcessRecorder::ffmpegExecutable();
        if (ffmpeg.isEmpty() || !ProcessRecorder::supportsH264Export())
            QSKIP("Sem FFmpeg com libx264 neste ambiente.");
        QTemporaryDir dir;
        const QString wav = dir.filePath(QStringLiteral("t.wav"));
        QProcess make;
        make.start(ffmpeg, {QStringLiteral("-y"), QStringLiteral("-loglevel"), QStringLiteral("error"),
                            QStringLiteral("-f"), QStringLiteral("lavfi"), QStringLiteral("-i"),
                            QStringLiteral("sine=frequency=440:duration=1"), wav});
        QVERIFY(make.waitForFinished(20000));
        QVERIFY(QFileInfo::exists(wav));
        QVector<QImage> frames;
        for (int i = 0; i < 6; ++i) {
            QImage image(33, 21, QImage::Format_ARGB32_Premultiplied); // tamanho ímpar
            image.fill(i % 2 ? Qt::red : Qt::blue);
            frames.append(image);
        }
        track.path = wav;
        track.trimStartMs = 0;
        track.trimEndMs = 0;
        QString error;
        const QString out = dir.filePath(QStringLiteral("o.mp4"));
        QVERIFY2(AnimationExport::save(frames, 6, {track}, AnimationExport::Format::Mp4, out, &error),
                 qPrintable(error));
        QVERIFY(QFileInfo(out).size() > 500);
        QProcess probe;
        probe.start(ffmpeg, {QStringLiteral("-hide_banner"), QStringLiteral("-i"), out});
        QVERIFY(probe.waitForFinished(20000));
        const QByteArray info = probe.readAllStandardError();
        QVERIFY2(info.contains("Audio:"), info.constData());
        QVERIFY2(info.contains("Video:"), info.constData());

        // Uma falha do FFmpeg não pode remover um vídeo válido que já esteja
        // no caminho de destino escolhido pelo usuário.
        const QString invalidAudioPath = dir.filePath(QStringLiteral("audio-invalido.wav"));
        QFile invalidAudio(invalidAudioPath);
        QVERIFY(invalidAudio.open(QIODevice::WriteOnly));
        const QByteArray invalidAudioData = QByteArrayLiteral("isto nao e um arquivo de audio");
        QCOMPARE(invalidAudio.write(invalidAudioData), qint64(invalidAudioData.size()));
        invalidAudio.close();

        const QString preservedOutput = dir.filePath(QStringLiteral("video-anterior.mp4"));
        const QByteArray previousVideo = QByteArrayLiteral("video anterior preservado");
        QFile previousFile(preservedOutput);
        QVERIFY(previousFile.open(QIODevice::WriteOnly));
        QCOMPARE(previousFile.write(previousVideo), qint64(previousVideo.size()));
        previousFile.close();

        track.path = invalidAudioPath;
        QVERIFY(!AnimationExport::save(frames, 6, {track}, AnimationExport::Format::Mp4,
                                       preservedOutput, &error));
        QFile preservedFile(preservedOutput);
        QVERIFY(preservedFile.open(QIODevice::ReadOnly));
        QCOMPARE(preservedFile.readAll(), previousVideo);

        track.path = dir.filePath(QStringLiteral("naoexiste.wav"));
        QVERIFY(!AnimationExport::save(frames, 6, {track}, AnimationExport::Format::Mp4,
                                       dir.filePath(QStringLiteral("x.mp4")), &error));
    }

    void lineExtractionColorToAlphaAndReplaceColor()
    {
        QImage art(3, 1, QImage::Format_ARGB32_Premultiplied);
        art.setPixelColor(0, 0, Qt::white);
        art.setPixelColor(1, 0, QColor(120, 120, 120));
        art.setPixelColor(2, 0, Qt::black);
        const QImage lines = Filters::apply(art, Filters::Type::ExtractLines, 235, 0);
        QCOMPARE(lines.pixelColor(0, 0).alpha(), 0);
        const int mid = lines.pixelColor(1, 0).alpha();
        QVERIFY(mid > 100 && mid < 160);
        QCOMPARE(lines.pixelColor(2, 0), QColor(0, 0, 0, 255));
        const QImage tinted = Filters::apply(art, Filters::Type::ExtractLines, 235, 1);
        QVERIFY(tinted.pixelColor(1, 0).red() > 0); // manteve a cor original

        const QImage clear = Filters::apply(art, Filters::Type::ColorToAlpha, 10, 0, 1.0, Qt::white);
        QCOMPARE(clear.pixelColor(0, 0).alpha(), 0);
        QCOMPARE(clear.pixelColor(2, 0).alpha(), 255);
        const QImage swapped = Filters::apply(art, Filters::Type::ReplaceColor, 10, 0, 1.0,
                                              Qt::black, QColor(200, 30, 30));
        QCOMPARE(swapped.pixelColor(2, 0), QColor(200, 30, 30));
        QCOMPARE(swapped.pixelColor(0, 0), QColor(Qt::white));
    }

    void mergeVisibleKeepsHiddenLayersAndUndoRestores()
    {
        Document doc;
        doc.reset(QSize(20, 20), Qt::white);
        QImage red(20, 20, QImage::Format_ARGB32_Premultiplied);
        red.fill(Qt::transparent);
        red.setPixelColor(5, 5, Qt::red);
        doc.addImageLayer(red, {0, 0}, QStringLiteral("a"));
        QImage blue(20, 20, QImage::Format_ARGB32_Premultiplied);
        blue.fill(Qt::transparent);
        blue.setPixelColor(8, 8, Qt::blue);
        doc.addImageLayer(blue, {0, 0}, QStringLiteral("hidden"));
        doc.setLayerVisible(doc.layerCount() - 1, false);
        const int count = doc.layerCount();
        const QImage before = doc.composite();
        doc.mergeVisible();
        QCOMPARE(doc.layerCount(), 2); // mesclada + a oculta
        QVERIFY(doc.composite() == before);
        QCOMPARE(doc.layer(1).name, QStringLiteral("hidden"));
        QVERIFY(!doc.layer(1).visible);
        doc.undoStack()->undo();
        QCOMPARE(doc.layerCount(), count);
    }

    void tilingBrushRepeatsStrokesAcrossTheEdges()
    {
        BrushSettings settings;
        settings.size = 10;
        const QSize canvas(100, 80);
        QCOMPARE(symmetryPoints(QPointF(98, 40), canvas, settings).size(), 1);
        settings.tileX = true;
        const QVector<QPointF> near = symmetryPoints(QPointF(98, 40), canvas, settings);
        QCOMPARE(near.size(), 2);
        QVERIFY(near.contains(QPointF(-2, 40))); // reaparece do outro lado
        QCOMPARE(symmetryPoints(QPointF(50, 40), canvas, settings).size(), 1); // longe da borda
        settings.tileY = true;
        QCOMPARE(symmetryPoints(QPointF(98, 78), canvas, settings).size(), 4); // canto: 4 cópias

        // O traço realmente pinta do lado oposto.
        Stroke stroke(canvas, settings, Qt::black);
        stroke.addPoint(QPointF(99, 40), 1.0);
        stroke.addPoint(QPointF(99.5, 40), 1.0);
        QVERIFY(qAlpha(stroke.buffer().pixel(1, 40)) > 0);
    }

    void tileOffsetWrapsAndMeasuresTheSeam()
    {
        QImage image(4, 2, QImage::Format_ARGB32_Premultiplied);
        for (int x = 0; x < 4; ++x)
            for (int y = 0; y < 2; ++y)
                image.setPixelColor(x, y, QColor(x * 50, y * 100, 0));
        const QImage moved = Tile::offset(image, 1, 1);
        QCOMPARE(moved.pixelColor(1, 1), image.pixelColor(0, 0));
        QCOMPARE(moved.pixelColor(0, 0), image.pixelColor(3, 1)); // voltou pelo outro lado
        QCOMPARE(Tile::offset(Tile::offset(image, 3, 1), -3, -1), image);
        QCOMPARE(Tile::offset(image, 4, 2), image);
        QCOMPARE(Tile::repeat(image, 3, 2).size(), QSize(12, 4));
        QImage flat(8, 8, QImage::Format_ARGB32);
        flat.fill(Qt::red);
        QCOMPARE(Tile::seamError(flat), 0.0);
        QVERIFY(Tile::seamError(image) > 10); // gradiente tem emenda
    }

    void mangaManuscriptComputesBleedMarginsAndGuides()
    {
        Manga::Manuscript m;
        m.trimWidthMm = 25.4; // 1 polegada
        m.trimHeightMm = 50.8;
        m.dpi = 100;
        m.bleedMm = 2.54;
        m.safeMarginMm = 5.08;
        QCOMPARE(Manga::mmToPx(25.4, 100), 100);
        QCOMPARE(Manga::canvasSize(m), QSize(100 + 20, 200 + 20));
        QCOMPARE(Manga::trimRect(m), QRect(10, 10, 100, 200));
        QCOMPARE(Manga::safeRect(m), QRect(30, 30, 60, 160));
        const QImage guides = Manga::guides(m);
        QCOMPARE(guides.size(), Manga::canvasSize(m));
        QVERIFY(qAlpha(guides.pixel(2, 2)) > 0);      // sangria tingida
        QCOMPARE(qAlpha(guides.pixel(60, 100)), 0);   // dentro do papel, livre
        QVERIFY(qAlpha(guides.pixel(60, 10)) > 0);    // linha de corte
        QVERIFY(Manga::papers().size() >= 5);
    }

    void mangaTonesAndSpeedLinesDrawInk()
    {
        auto coverage = [](const QImage &image) {
            qint64 ink = 0;
            for (int y = 0; y < image.height(); ++y)
                for (int x = 0; x < image.width(); ++x)
                    ink += qAlpha(image.pixel(x, y)) > 127;
            return double(ink) / (image.width() * image.height());
        };
        Manga::Tone tone;
        tone.dpi = 300;
        tone.lpi = 50;
        tone.density = 30;
        const QSize size(300, 300);
        const double dots = coverage(Manga::tone(size, tone));
        QVERIFY2(dots > 0.2 && dots < 0.4, qPrintable(QString::number(dots)));
        tone.shape = Manga::ToneShape::Lines;
        tone.density = 50;
        const double lines = coverage(Manga::tone(size, tone));
        QVERIFY2(lines > 0.4 && lines < 0.6, qPrintable(QString::number(lines)));
        tone.density = 70;
        QVERIFY(coverage(Manga::tone(size, tone)) > lines);

        Manga::SpeedLines focus;
        focus.clearRadius = 40;
        const QImage rays = Manga::speedLines(QSize(400, 400), focus);
        QVERIFY(coverage(rays) > 0.02);
        QCOMPARE(qAlpha(rays.pixel(200, 200)), 0); // miolo livre
        focus.kind = Manga::SpeedLineKind::Motion;
        QVERIFY(coverage(Manga::speedLines(QSize(400, 400), focus)) > 0.01);
        focus.kind = Manga::SpeedLineKind::Impact;
        QVERIFY(coverage(Manga::speedLines(QSize(400, 400), focus)) > 0.01);
        QCOMPARE(Manga::speedLines(QSize(400, 400), focus), Manga::speedLines(QSize(400, 400), focus));
    }

    void mangaDividePanelsCutsOnlyTheChosenPanel()
    {
        // Dois quadros lado a lado e uma faixa branca no meio.
        QImage frames(200, 100, QImage::Format_ARGB32_Premultiplied);
        frames.fill(Qt::transparent);
        for (int y = 0; y < 100; ++y)
            for (int x = 95; x < 105; ++x)
                frames.setPixel(x, y, qRgba(255, 255, 255, 255));
        Manga::Divide cut;
        cut.point = {0.25, 0.5};
        cut.angle = 0;
        cut.gutter = 10;
        cut.border = 2;
        cut.onlyPanelAtPoint = true;
        const QImage one = Manga::dividePanels(frames, cut);
        QVERIFY(!one.isNull());
        QCOMPARE(QColor(one.pixel(20, 50)), QColor(Qt::white));   // calha no quadro da esquerda
        QCOMPARE(QColor(one.pixel(20, 42)), QColor(Qt::black));   // borda
        QCOMPARE(qAlpha(one.pixel(20, 20)), 0);                    // resto do quadro intacto
        QCOMPARE(qAlpha(one.pixel(150, 50)), 0);                   // outro quadro intocado
        cut.onlyPanelAtPoint = false;
        const QImage both = Manga::dividePanels(frames, cut);
        QCOMPARE(QColor(both.pixel(150, 50)), QColor(Qt::white));
        cut.onlyPanelAtPoint = true;
        cut.point = {0.5, 0.5}; // ponto sobre a faixa branca: nenhum quadro
        QVERIFY(Manga::dividePanels(frames, cut).isNull());
        cut.point = {0.25, 0.5};
        cut.angle = 90; // corte vertical
        QCOMPARE(QColor(Manga::dividePanels(frames, cut).pixel(50, 20)), QColor(Qt::white));
    }

    void mangaBlackAndWhiteAndGrayLevelsFilters()
    {
        QImage image(4, 1, QImage::Format_ARGB32_Premultiplied);
        image.setPixelColor(0, 0, QColor(10, 10, 10));
        image.setPixelColor(1, 0, QColor(100, 100, 100));
        image.setPixelColor(2, 0, QColor(160, 160, 160));
        image.setPixelColor(3, 0, QColor(250, 250, 250));
        const QImage bw = Filters::apply(image, Filters::Type::Threshold, 128);
        QCOMPARE(bw.pixelColor(1, 0), QColor(Qt::black));
        QCOMPARE(bw.pixelColor(2, 0), QColor(Qt::white));
        const QImage levels = Filters::apply(image, Filters::Type::GrayLevels, 3);
        QCOMPARE(levels.pixelColor(0, 0), QColor(Qt::black));
        QCOMPARE(levels.pixelColor(1, 0).red(), 128);
        QCOMPARE(levels.pixelColor(3, 0), QColor(Qt::white));

        Document doc;
        doc.reset(QSize(20, 20), Qt::white);
        QString error;
        QVERIFY2(Pages::addBlank(doc, QSize(64, 90), &error), qPrintable(error));
        QCOMPARE(doc.size(), QSize(64, 90));
        QCOMPARE(doc.pageCount(), 2);
        QVERIFY(Pages::goTo(doc, 0));
        QCOMPARE(doc.size(), QSize(20, 20));
    }

    void textAndBalloonsStayEditableUntilThePixelsChange()
    {
        const QSize page(300, 200);
        LayerObject::Text text;
        text.text = QStringLiteral("Olá mundo");
        text.font.setPixelSize(32);
        text.color = QColor(200, 30, 40, 180); // semitransparente
        text.position = {40, 50};
        text.boxWidth = 220;
        const QImage image = LayerObject::renderText(page, text);
        Document doc;
        doc.reset(page, Qt::white);
        doc.addImageLayer(image, {}, QStringLiteral("Texto"), LayerObject::pack(text, image));
        const int at = doc.activeIndex();
        LayerObject::Object found = LayerObject::unpack(doc.layer(at).object, doc.layer(at).image);
        QCOMPARE(found.kind, LayerObject::Kind::Text);
        QCOMPARE(found.text.text, text.text);
        QCOMPARE(found.text.position, text.position);

        // Sobrevive a salvar e abrir.
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("t.aris"));
        QString error;
        QVERIFY2(FileIO::saveProject(doc, path, &error), qPrintable(error));
        Document loaded;
        QVERIFY2(FileIO::loadProject(loaded, path, &error), qPrintable(error));
        QCOMPARE(LayerObject::unpack(loaded.layer(at).object, loaded.layer(at).image).kind,
                 LayerObject::Kind::Text);

        // Mover mantém editável, na posição nova.
        QImage moved = Document::blankImage(page);
        QPainter(&moved).drawImage(15, -5, image);
        found = LayerObject::unpack(doc.layer(at).object, moved);
        QCOMPARE(found.kind, LayerObject::Kind::Text);
        QCOMPARE(found.text.position, QPoint(55, 45));

        // Pintar por cima transforma em desenho comum.
        QImage painted = image;
        QPainter(&painted).fillRect(45, 55, 40, 30, Qt::black);
        QCOMPARE(LayerObject::unpack(doc.layer(at).object, painted).kind,
                 LayerObject::Kind::None);

        Comic::Balloon balloon;
        balloon.body = QRectF(50, 40, 160, 100);
        balloon.text = QStringLiteral("Oi!");
        const QImage drawn = Comic::balloonLayer(page, balloon);
        found = LayerObject::unpack(LayerObject::pack(balloon, drawn), drawn);
        QCOMPARE(found.kind, LayerObject::Kind::Balloon);
        QCOMPARE(found.balloon.body, balloon.body);
        QCOMPARE(found.balloon.text, balloon.text);
        QCOMPARE(LayerObject::unpack(QByteArray("lixo"), drawn).kind, LayerObject::Kind::None);
    }

    void layerColorBalanceParametersAreBounded()
    {
        Document doc;
        doc.reset(QSize(2, 2), Qt::transparent);
        LayerAdjustments settings;
        settings.enabled = true;
        settings.shadowsCyanRed = 140;
        settings.shadowsMagentaGreen = -140;
        settings.shadowsYellowBlue = 120;
        settings.midtonesCyanRed = -120;
        settings.midtonesMagentaGreen = 101;
        settings.midtonesYellowBlue = -101;
        settings.highlightsCyanRed = 200;
        settings.highlightsMagentaGreen = -200;
        settings.highlightsYellowBlue = 150;
        doc.setLayerAdjustments(1, settings);
        const LayerAdjustments stored = doc.layer(1).adjustments;
        QCOMPARE(stored.shadowsCyanRed, 100);
        QCOMPARE(stored.shadowsMagentaGreen, -100);
        QCOMPARE(stored.shadowsYellowBlue, 100);
        QCOMPARE(stored.midtonesCyanRed, -100);
        QCOMPARE(stored.midtonesMagentaGreen, 100);
        QCOMPARE(stored.midtonesYellowBlue, -100);
        QCOMPARE(stored.highlightsCyanRed, 100);
        QCOMPARE(stored.highlightsMagentaGreen, -100);
        QCOMPARE(stored.highlightsYellowBlue, 100);
    }

    void adjustmentLayerAffectsOnlyLayersBelowAndPersists()
    {
        Document doc;
        doc.reset(QSize(4, 1), Qt::transparent);
        QImage lower(doc.size(), QImage::Format_ARGB32_Premultiplied);
        lower.fill(QColor(40, 60, 80, 255));
        doc.replacePixels(1, doc.rect(), lower, QStringLiteral("Base"));
        const QImage lowerOriginal = doc.layer(1).image.copy();

        doc.addAdjustmentLayer();
        const int adjustmentIndex = doc.activeIndex();
        QVERIFY(doc.layer(adjustmentIndex).adjustmentLayer);
        LayerAdjustments settings = doc.layer(adjustmentIndex).adjustments;
        settings.enabled = true;
        settings.brightness = 30;
        settings.shadowsYellowBlue = -24;
        settings.midtonesCyanRed = 36;
        settings.highlightsMagentaGreen = 18;
        settings.preserveLuminosity = false;
        doc.setLayerAdjustments(adjustmentIndex, settings);

        QImage upper(doc.size(), QImage::Format_ARGB32_Premultiplied);
        upper.fill(Qt::transparent);
        upper.setPixelColor(0, 0, Qt::white);
        doc.addImageLayer(upper, {0, 0}, QStringLiteral("Topo"));
        const int upperIndex = doc.activeIndex();
        const QImage upperOriginal = doc.layer(upperIndex).image.copy();

        const QImage composite = doc.composite();
        QCOMPARE(composite.pixelColor(0, 0), QColor(Qt::white));
        QVERIFY(composite.pixelColor(1, 0) != QColor(40, 60, 80, 255));
        QCOMPARE(doc.layer(1).image, lowerOriginal);
        QCOMPARE(doc.layer(upperIndex).image, upperOriginal);

        const QVector<Animation::Unit> frames = Animation::units(doc.layers());
        QCOMPARE(frames.size(), 3);
        const QVector<bool> lowerFrame = Animation::shownLayers(doc, 1, false);
        QVERIFY(lowerFrame.at(adjustmentIndex));
        const QImage renderedLower = Animation::render(doc, lowerFrame);
        QVERIFY(renderedLower.pixelColor(1, 0) != QColor(40, 60, 80, 255));
        const QVector<bool> upperFrame = Animation::shownLayers(doc, 2, false);
        QVERIFY(!upperFrame.at(adjustmentIndex));
        QCOMPARE(Animation::render(doc, upperFrame).pixelColor(0, 0), QColor(Qt::white));

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("adjustment-layer.aris"));
        QString error;
        QVERIFY2(FileIO::saveProject(doc, path, &error), qPrintable(error));
        Document loaded;
        QVERIFY2(FileIO::loadProject(loaded, path, &error), qPrintable(error));
        QVERIFY(loaded.layer(adjustmentIndex).adjustmentLayer);
        QVERIFY(loaded.layer(adjustmentIndex).adjustments == settings);
        QCOMPARE(loaded.composite(), composite);
    }

    void adjustmentLayerMaskAndOpacityControlEffectStrength()
    {
        Document doc;
        doc.reset(QSize(2, 1), Qt::transparent);
        QImage base(doc.size(), QImage::Format_ARGB32_Premultiplied);
        base.fill(QColor(30, 50, 70, 255));
        doc.replacePixels(1, doc.rect(), base, QStringLiteral("Base"));
        doc.addAdjustmentLayer();
        const int index = doc.activeIndex();
        LayerAdjustments settings = doc.layer(index).adjustments;
        settings.enabled = true;
        settings.brightness = 35;
        doc.setLayerAdjustments(index, settings);
        QVERIFY(doc.addLayerMask(index));
        QImage mask(doc.size(), QImage::Format_ARGB32_Premultiplied);
        mask.setPixelColor(0, 0, Qt::black);
        mask.setPixelColor(1, 0, Qt::white);
        doc.replaceMaskPixels(index, doc.rect(), mask, QStringLiteral("Máscara"));
        doc.setLayerOpacity(index, 0.5);

        const QImage result = doc.composite();
        QCOMPARE(result.pixelColor(0, 0), QColor(30, 50, 70, 255));
        QVERIFY(result.pixelColor(1, 0) != QColor(30, 50, 70, 255));
        QVERIFY(result.pixelColor(1, 0).red() < 255);

        settings.enabled = false;
        doc.setLayerAdjustments(index, settings);
        QCOMPARE(doc.composite().pixelColor(0, 0), QColor(30, 50, 70, 255));
        QCOMPARE(doc.composite().pixelColor(1, 0), QColor(30, 50, 70, 255));
        doc.undoStack()->undo();
        QVERIFY(doc.composite().pixelColor(1, 0) != QColor(30, 50, 70, 255));
    }

    void psdExportFlattensIndependentAdjustmentLayers()
    {
        Document doc;
        doc.reset(QSize(10, 8), Qt::transparent);
        QImage pixels(doc.size(), QImage::Format_ARGB32_Premultiplied);
        pixels.fill(QColor(45, 65, 85, 255));
        doc.replacePixels(1, doc.rect(), pixels, QStringLiteral("Base"));
        doc.addAdjustmentLayer();
        LayerAdjustments settings = doc.activeLayer().adjustments;
        settings.brightness = 24;
        settings.saturation = 30;
        doc.setLayerAdjustments(doc.activeIndex(), settings);
        const QImage expected = doc.composite();

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("adjustment-layer.psd"));
        QString error;
        QVERIFY2(Psd::save(doc, path, &error), qPrintable(error));
        Document loaded;
        QVERIFY2(Psd::load(loaded, path, &error), qPrintable(error));
        QCOMPARE(loaded.layerCount(), 1);
        QVERIFY(!loaded.layer(0).adjustmentLayer);
        QCOMPARE(loaded.composite(), expected);
    }

    void psdExportFlattensIndependentClippingBases()
    {
        Document doc;
        doc.reset(QSize(12, 8), Qt::transparent);

        QImage left(doc.size(), QImage::Format_ARGB32_Premultiplied);
        left.fill(Qt::transparent);
        for (int y = 0; y < left.height(); ++y) {
            for (int x = 0; x < 4; ++x)
                left.setPixelColor(x, y, Qt::white);
        }
        doc.replacePixels(0, doc.rect(), left, QStringLiteral("Base esquerda"));

        QImage right(doc.size(), QImage::Format_ARGB32_Premultiplied);
        right.fill(Qt::transparent);
        for (int y = 0; y < right.height(); ++y) {
            for (int x = 4; x < right.width(); ++x)
                right.setPixelColor(x, y, Qt::green);
        }
        doc.addImageLayer(right, QPoint(0, 0), QStringLiteral("Base direita"));

        QImage ink(doc.size(), QImage::Format_ARGB32_Premultiplied);
        ink.fill(Qt::red);
        doc.addImageLayer(ink, QPoint(0, 0), QStringLiteral("Tinta"));
        QVERIFY(doc.setLayerClippingBase(3, doc.layer(0).id));
        QCOMPARE(clippingBase(doc.layers(), 3), 0);
        const QImage expected = doc.composite();

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("independent-clipping.psd"));
        QString error;
        QVERIFY2(Psd::save(doc, path, &error), qPrintable(error));

        Document loaded;
        QVERIFY2(Psd::load(loaded, path, &error), qPrintable(error));
        QCOMPARE(loaded.layerCount(), 1);
        QVERIFY(!loaded.layer(0).clipping);
        QCOMPARE(loaded.composite(), expected);
    }

    void layerEffectsRenderWithoutChangingSourceAndPersist()
    {
        Document doc;
        doc.reset(QSize(28, 24), Qt::transparent);
        QImage pixels(doc.size(), QImage::Format_ARGB32_Premultiplied);
        pixels.fill(Qt::transparent);
        {
            QPainter painter(&pixels);
            painter.fillRect(QRect(10, 7, 8, 10), QColor(220, 45, 55, 255));
        }
        doc.replacePixels(1, doc.rect(), pixels, QStringLiteral("Desenho"));
        const QImage original = doc.layer(1).image.copy();
        const QImage before = doc.composite();

        LayerEffects effects;
        effects.outlineEnabled = true;
        effects.outlineColor = QColor(35, 90, 230);
        effects.outlineSize = 3;
        effects.shadowEnabled = true;
        effects.shadowColor = QColor(10, 15, 25, 210);
        effects.shadowOffsetX = 4;
        effects.shadowOffsetY = 5;
        effects.shadowBlur = 2;
        effects.shadowOpacity = 78;
        effects.glowEnabled = true;
        effects.glowColor = QColor(255, 220, 90, 190);
        effects.glowSize = 5;
        effects.glowOpacity = 52;
        doc.setLayerEffects(1, effects);

        const QImage composite = doc.composite();
        QVERIFY(composite != before);
        QCOMPARE(doc.layer(1).image, original);
        QVERIFY(composite.pixelColor(8, 11).alpha() > 0);

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString projectPath = dir.filePath(QStringLiteral("layer-effects.aris"));
        QString error;
        QVERIFY2(FileIO::saveProject(doc, projectPath, &error), qPrintable(error));
        Document loaded;
        QVERIFY2(FileIO::loadProject(loaded, projectPath, &error), qPrintable(error));
        QVERIFY(loaded.layer(1).effects == effects);
        QCOMPARE(loaded.composite(), composite);
        QCOMPARE(loaded.layer(1).image, original);

        const QString psdPath = dir.filePath(QStringLiteral("layer-effects.psd"));
        QVERIFY2(Psd::save(doc, psdPath, &error), qPrintable(error));
        Document psdLoaded;
        QVERIFY2(Psd::load(psdLoaded, psdPath, &error), qPrintable(error));
        QCOMPARE(psdLoaded.layerCount(), 1);
        QCOMPARE(psdLoaded.composite(), composite);
        QVERIFY(!psdLoaded.layer(0).effects.hasEffects());

        doc.mergeDown();
        QCOMPARE(doc.layerCount(), 1);
        QVERIFY(!doc.layer(0).effects.hasEffects());
        QCOMPARE(doc.composite(), composite);
        doc.undoStack()->undo();
        QVERIFY(doc.layer(1).effects == effects);
        QCOMPARE(doc.composite(), composite);
        doc.undoStack()->undo();
        QVERIFY(!doc.layer(1).effects.hasEffects());
        QCOMPARE(doc.composite(), before);
    }

    void layerEffectsRespectTheLayerMask()
    {
        Document doc;
        doc.reset(QSize(24, 24), Qt::transparent);
        QImage pixels(doc.size(), QImage::Format_ARGB32_Premultiplied);
        pixels.fill(Qt::transparent);
        pixels.setPixelColor(9, 9, Qt::white);
        doc.replacePixels(1, doc.rect(), pixels, QStringLiteral("Arte mascarada"));
        QVERIFY(doc.addLayerMask(1));

        QImage hiddenMask(doc.size(), QImage::Format_ARGB32_Premultiplied);
        hiddenMask.fill(Qt::black);
        doc.replaceMaskPixels(1, doc.rect(), hiddenMask, QStringLiteral("Ocultar toda a arte"));

        LayerEffects effects;
        effects.outlineEnabled = true;
        effects.shadowEnabled = true;
        effects.glowEnabled = true;
        doc.setLayerEffects(1, effects);

        const QImage composite = doc.composite();
        for (int y = 0; y < composite.height(); ++y) {
            for (int x = 0; x < composite.width(); ++x)
                QCOMPARE(composite.pixelColor(x, y).alpha(), 0);
        }
        doc.undoStack()->undo();
        QVERIFY(!doc.layer(1).effects.hasEffects());
    }

    void mergingAdjustedLayerPreservesItsCompositeAppearance()
    {
        Document doc;
        doc.reset(QSize(8, 6), Qt::transparent);
        QImage paint(doc.size(), QImage::Format_ARGB32_Premultiplied);
        paint.fill(QColor(72, 118, 164, 255));
        doc.replacePixels(1, doc.rect(), paint, QStringLiteral("Desenho"));

        LayerAdjustments settings;
        settings.enabled = true;
        settings.brightness = 26;
        settings.contrast = 14;
        settings.hue = -32;
        settings.saturation = 42;
        settings.shadowsCyanRed = 22;
        settings.midtonesYellowBlue = -31;
        settings.highlightsMagentaGreen = 14;
        settings.preserveLuminosity = false;
        doc.setLayerAdjustments(1, settings);
        const QImage before = doc.composite();

        doc.mergeDown();
        QCOMPARE(doc.layerCount(), 1);
        QVERIFY(!doc.layer(0).adjustments.enabled);
        QCOMPARE(doc.composite(), before);
        doc.undoStack()->undo();
        QVERIFY(doc.layer(1).adjustments == settings);
        QCOMPARE(doc.composite(), before);
    }

    void psdExportAppliesNondestructiveLayerAdjustments()
    {
        Document doc;
        doc.reset(QSize(12, 10), Qt::transparent);
        QImage paint(QSize(12, 10), QImage::Format_ARGB32_Premultiplied);
        paint.fill(QColor(90, 130, 170, 255));
        doc.addImageLayer(paint, {0, 0}, QStringLiteral("Camada ajustada"));

        LayerAdjustments settings;
        settings.enabled = true;
        settings.brightness = 18;
        settings.contrast = 10;
        settings.hue = -24;
        settings.saturation = 35;
        settings.shadowsMagentaGreen = 27;
        settings.midtonesCyanRed = -19;
        settings.highlightsYellowBlue = 33;
        const int layer = doc.activeIndex();
        doc.setLayerAdjustments(layer, settings);
        const QImage expected = doc.composite();
        const QImage original = doc.layer(layer).image.copy();

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("adjusted.psd"));
        QString error;
        QVERIFY2(Psd::save(doc, path, &error), qPrintable(error));

        Document loaded;
        QVERIFY2(Psd::load(loaded, path, &error), qPrintable(error));
        QCOMPARE(loaded.composite(), expected);
        QVERIFY(loaded.layer(layer).image != original);
        QVERIFY(!loaded.layer(layer).adjustments.enabled);
    }

    void psdRejectsLayerAndMaskMemoryAboveDocumentBudget()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(QStringLiteral("over-budget.psd"));

        const auto append16 = [](QByteArray &out, quint16 value) {
            out.append(char(value >> 8));
            out.append(char(value));
        };
        const auto append32 = [&](QByteArray &out, quint32 value) {
            append16(out, quint16(value >> 16));
            append16(out, quint16(value));
        };

        constexpr quint32 width = 8192;
        constexpr quint32 height = 4096;
        QByteArray layerInfo;
        append16(layerInfo, quint16(-4));
        for (int i = 0; i < 4; ++i) {
            QByteArray record;
            append32(record, 0); // top
            append32(record, 0); // left
            append32(record, 1); // bottom
            append32(record, 1); // right

            const bool withMask = i == 0;
            append16(record, withMask ? 1 : 0);
            if (withMask) {
                append16(record, 0xfffe); // máscara
                append32(record, 2);      // apenas o cabeçalho de compressão
            }

            record += "8BIMnorm";
            record.append(char(255)); // opacidade
            record.append(char(0));   // clipping
            record.append(char(0));   // flags
            record.append(char(0));   // reservado

            QByteArray extra;
            append32(extra, withMask ? 20 : 0); // tamanho da máscara
            if (withMask) {
                append32(extra, 0);      // top
                append32(extra, 0);      // left
                append32(extra, height); // bottom
                append32(extra, width);  // right
                extra.append(char(255)); // máscara padrão
                extra.append(char(0));   // máscara habilitada
                extra.append(char(0));
                extra.append(char(0));   // bytes reservados da máscara
            }
            append32(extra, 0); // faixas de mesclagem
            extra.append(char(1));
            extra.append('L');
            extra.append(char(0));
            extra.append(char(0)); // alinhamento do nome Pascal

            append32(record, quint32(extra.size()));
            record += extra;
            layerInfo += record;
        }

        // A camada com máscara declara os bytes de compressão, mas não o plano
        // completo. O orçamento deve rejeitar o PSD antes de tentar decodificá-lo.
        append16(layerInfo, 0);
        QByteArray layerSection;
        append32(layerSection, quint32(layerInfo.size()));
        layerSection += layerInfo;
        append32(layerSection, 0); // máscara global

        QByteArray psd("8BPS");
        append16(psd, 1);
        psd += QByteArray(6, char(0));
        append16(psd, 4);
        append32(psd, height);
        append32(psd, width);
        append16(psd, 8);
        append16(psd, 3);
        append32(psd, 0); // dados de cor
        append32(psd, 0); // recursos
        append32(psd, quint32(layerSection.size()));
        psd += layerSection;

        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write(psd), qint64(psd.size()));
        file.close();

        Document document;
        document.reset(QSize(8, 6), Qt::yellow);
        const QImage original = document.composite();
        const QSize originalSize = document.size();
        QString error;

        QVERIFY(!Psd::load(document, path, &error));
        QVERIFY2(error.contains(QStringLiteral("512 MiB")), qPrintable(error));
        QCOMPARE(document.size(), originalSize);
        QCOMPARE(document.composite(), original);
    }

    void psdRejectsLayerDecodeScratchAboveDocumentBudget()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(QStringLiteral("decode-scratch.psd"));

        const auto append16 = [](QByteArray &out, quint16 value) {
            out.append(char(value >> 8));
            out.append(char(value));
        };
        const auto append32 = [&](QByteArray &out, quint32 value) {
            append16(out, quint16(value >> 16));
            append16(out, quint16(value));
        };

        constexpr quint32 canvasWidth = 8192;
        constexpr quint32 canvasHeight = 4096;
        constexpr quint32 layerWidth = 8192;
        constexpr quint32 layerHeight = 8192;
        QByteArray layerInfo;
        append16(layerInfo, quint16(-4));
        for (int i = 0; i < 4; ++i) {
            QByteArray record;
            append32(record, 0);           // top
            append32(record, 0);           // left
            append32(record, layerHeight); // bottom
            append32(record, layerWidth);  // right

            append16(record, 4);
            for (const int channelId : {-1, 0, 1, 2}) {
                append16(record, quint16(channelId));
                append32(record, 2); // cabeçalho de compressão, sem pixels
            }

            record += "8BIMnorm";
            record.append(char(255)); // opacidade
            record.append(char(0));   // clipping
            record.append(char(0));   // flags
            record.append(char(0));   // reservado

            QByteArray extra;
            append32(extra, 0); // máscara
            append32(extra, 0); // faixas de mesclagem
            extra.append(char(1));
            extra.append('L');
            extra.append(char(0));
            extra.append(char(0)); // alinhamento do nome Pascal

            append32(record, quint32(extra.size()));
            record += extra;
            layerInfo += record;
        }

        // Quatro imagens finais caberiam exatamente no orçamento, mas um único
        // conjunto de planos decodificados ultrapassaria o limite de 512 MiB.
        QByteArray layerSection;
        append32(layerSection, quint32(layerInfo.size()));
        layerSection += layerInfo;
        append32(layerSection, 0); // máscara global

        QByteArray psd("8BPS");
        append16(psd, 1);
        psd += QByteArray(6, char(0));
        append16(psd, 4);
        append32(psd, canvasHeight);
        append32(psd, canvasWidth);
        append16(psd, 8);
        append16(psd, 3);
        append32(psd, 0); // dados de cor
        append32(psd, 0); // recursos
        append32(psd, quint32(layerSection.size()));
        psd += layerSection;

        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write(psd), qint64(psd.size()));
        file.close();

        Document document;
        document.reset(QSize(8, 6), Qt::yellow);
        const QImage original = document.composite();
        const QSize originalSize = document.size();
        QString error;

        QVERIFY(!Psd::load(document, path, &error));
        QVERIFY2(error.contains(QStringLiteral("512 MiB")), qPrintable(error));
        QCOMPARE(document.size(), originalSize);
        QCOMPARE(document.composite(), original);
    }

    void psdKeepsLayersGroupsAndMasks()
    {
        Document doc;
        doc.reset(QSize(70, 50), Qt::white);
        QImage a(20, 10, QImage::Format_ARGB32_Premultiplied);
        a.fill(Qt::red);
        doc.addImageLayer(a, {5, 6}, QStringLiteral("Traço ção"));
        doc.addImageLayer(a, {30, 20}, QStringLiteral("Sombra"));
        QVERIFY(doc.createGroup({1, 2}, QStringLiteral("Pasta 1")));
        doc.setGroupOpacity(doc.layer(1).groupId, 0.6);
        doc.setLayerBlend(2, QPainter::CompositionMode_Multiply);
        doc.setLayerClipping(2, true);
        doc.setLayerVisible(1, false);
        QVERIFY(doc.addLayerMask(2));
        doc.setActiveIndex(2);
        doc.addLayer(); // camada vazia

        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("a.psd"));
        QString error;
        QVERIFY2(FileIO::exportImage(doc, path, &error), qPrintable(error));
        Document loaded;
        QVERIFY2(FileIO::importImage(loaded, path, &error), qPrintable(error));
        QCOMPARE(loaded.size(), doc.size());
        QCOMPARE(loaded.layerCount(), doc.layerCount());
        for (int i = 0; i < doc.layerCount(); ++i) {
            const Layer &in = doc.layer(i), &out = loaded.layer(i);
            QCOMPARE(out.name, in.name);
            QCOMPARE(out.image, in.image);
            QCOMPARE(out.visible, in.visible);
            QCOMPARE(out.blend, in.blend);
            QCOMPARE(out.clipping, in.clipping);
            QCOMPARE(out.mask, in.mask);
            QCOMPARE(out.groupId != 0, in.groupId != 0);
        }
        QCOMPARE(loaded.groups().size(), 1);
        QCOMPARE(loaded.groups().first().name, QStringLiteral("Pasta 1"));
        QVERIFY(qAbs(loaded.groups().first().opacity - 0.6) < 0.01);

        // Arquivos cortados ou trocados são recusados sem travar.
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QByteArray whole = file.readAll();
        file.close();
        for (const int length : {0, 3, 30, 60, int(whole.size() / 2)}) {
            QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
            file.write(whole.left(length));
            file.close();
            Document broken;
            QVERIFY(!FileIO::importImage(broken, path, &error));
        }
        for (int at = 26; at < whole.size(); at += 7) {
            QByteArray damaged = whole;
            damaged[at] = char(0xff);
            QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
            file.write(damaged);
            file.close();
            Document any;
            FileIO::importImage(any, path, &error); // só não pode travar
        }
    }

    void perspectiveRulerFollowsVanishingPoints()
    {
        DrawingRuler ruler;
        ruler.type = DrawingRuler::Type::Perspective2;
        ruler.placeVanishingPoints({1000, 1000});
        QCOMPARE(ruler.vanishingCount(), 2);
        ruler.vanishing[0] = {0, 500};
        ruler.vanishing[1] = {1000, 500};
        const QPointF start(500, 700);
        // Perto da direção do primeiro ponto de fuga: o traço cai na linha até ele.
        const QPointF left = ruler.constrain(start, {400, 665});
        QVERIFY(std::abs(QLineF(start, left).angleTo(QLineF(start, ruler.vanishing[0]))) < 0.01
                || std::abs(QLineF(start, left).angleTo(QLineF(start, ruler.vanishing[0])) - 360) < 0.01);
        // Quase vertical: fica vertical.
        QCOMPARE(ruler.constrain(start, {505, 600}), QPointF(500, 600));
        // Eixo travado não muda mesmo que o movimento desvie.
        QCOMPARE(ruler.constrain(start, {520, 600}, 2), QPointF(500, 600));

        ruler.type = DrawingRuler::Type::Perspective1;
        ruler.vanishing[0] = {500, 100};
        QCOMPARE(ruler.constrain(start, {600, 705}), QPointF(600, 700));
        ruler.type = DrawingRuler::Type::Perspective3;
        ruler.placeVanishingPoints({1000, 1000});
        QCOMPARE(ruler.axisFor(start, {500, 800}), 2);
    }

    void liquifyMovesPixelsAndCanRestoreThem()
    {
        QImage source(100, 100, QImage::Format_ARGB32_Premultiplied);
        source.fill(Qt::transparent);
        {
            QPainter p(&source);
            p.fillRect(40, 40, 10, 20, Qt::red);
        }
        Liquify liquify(source);
        QCOMPARE(liquify.result(), source);
        QVERIFY(!liquify.isChanged());
        const QRect dirty = liquify.apply(Liquify::Mode::Push, {45, 50}, {65, 50}, 30, 1.0);
        QVERIFY(liquify.isChanged());
        QVERIFY(dirty.contains(65, 50));
        QVERIFY(liquify.result().pixelColor(60, 50).alpha() > 200);
        QCOMPARE(liquify.result().pixelColor(5, 5).alpha(), 0);
        QCOMPARE(liquify.source(), source);
        liquify.reset();
        QCOMPARE(liquify.result(), source);

        liquify.apply(Liquify::Mode::Bloat, {45, 50}, {45, 50}, 30, 1.0);
        QVERIFY(liquify.result().pixelColor(39, 50).alpha() > 0);
        for (int i = 0; i < 60; ++i)
            liquify.apply(Liquify::Mode::Restore, {45, 50}, {45, 50}, 60, 1.0);
        QVERIFY(liquify.result().pixelColor(38, 50).alpha() < 20);
    }

    void materialsStayInsideTheAreaAndUseTheChosenColor()
    {
        const QSize page(120, 120);
        const QRect area(20, 20, 80, 80);
        for (int kind = 0; kind < int(Materials::Kind::Image); ++kind) {
            Materials::Spec spec;
            spec.kind = Materials::Kind(kind);
            spec.color = Qt::red;
            const QImage layer = Materials::render(page, area, spec);
            QVERIFY(!layer.isNull());
            int painted = 0;
            for (int y = 0; y < 120; ++y) {
                for (int x = 0; x < 120; ++x) {
                    const QColor pixel = layer.pixelColor(x, y);
                    if (pixel.alpha() == 0)
                        continue;
                    QVERIFY(area.contains(x, y));
                    if (pixel.alpha() == 255) {
                        QCOMPARE(pixel, QColor(Qt::red));
                        ++painted;
                    }
                }
            }
            QVERIFY2(painted > 0, qPrintable(QString::number(kind)));
            QCOMPARE(Materials::render(page, area, spec), layer); // sempre igual
        }

        Materials::Spec custom;
        custom.kind = Materials::Kind::Image;
        QVERIFY(Materials::render(page, area, custom).isNull());
        custom.image = QImage(4, 4, QImage::Format_ARGB32_Premultiplied);
        custom.image.fill(Qt::blue);
        QCOMPARE(Materials::render(page, area, custom).pixelColor(60, 60), QColor(Qt::blue));
    }

    void comicFramesLeaveHolesForTheArt()
    {
        const QImage frames = Comic::frames(QSize(220, 120), {1, 2, 10, 20, 4});
        QVERIFY(!frames.isNull());
        QCOMPARE(frames.pixelColor(2, 2), QColor(Qt::white));   // margem
        QCOMPARE(frames.pixelColor(11, 60), QColor(Qt::black)); // contorno
        QCOMPARE(frames.pixelColor(50, 60).alpha(), 0);         // dentro do quadro
        QCOMPARE(frames.pixelColor(110, 60), QColor(Qt::white)); // espaço entre quadros
        QCOMPARE(frames.pixelColor(170, 60).alpha(), 0);
        QVERIFY(Comic::frames(QSize(50, 50), {12, 12, 10, 5, 4}).isNull());
    }

    void halftoneDotCoverageFollowsDarkness()
    {
        auto coverage = [](int gray) {
            QImage image(100, 100, QImage::Format_ARGB32_Premultiplied);
            image.fill(QColor(gray, gray, gray));
            const QImage dots = Filters::apply(image, Filters::Type::Halftone, 10, 45);
            qint64 total = 0;
            for (int y = 0; y < dots.height(); ++y)
                for (int x = 0; x < dots.width(); ++x)
                    total += qAlpha(dots.pixel(x, y));
            return total / (255.0 * 10000);
        };
        QCOMPARE(coverage(255), 0.0);
        QCOMPARE(coverage(0), 1.0);
        QVERIFY(coverage(192) > 0.12 && coverage(192) < 0.38);
        QVERIFY(coverage(128) > 0.38 && coverage(128) < 0.62);
        QVERIFY(coverage(64) > coverage(128));
    }

    void processRecordingEnforcesConfiguredMemoryBudget()
    {
        QImage detailed(320, 240, QImage::Format_RGB32);
        quint32 state = 0x12345678;
        for (int y = 0; y < detailed.height(); ++y) {
            for (int x = 0; x < detailed.width(); ++x) {
                state = state * 1664525U + 1013904223U;
                detailed.setPixel(x, y, qRgb((state >> 24) & 0xff,
                                             (state >> 16) & 0xff,
                                             (state >> 8) & 0xff));
            }
        }

        ProcessRecorder source;
        source.addFrame(detailed);
        QVERIFY(source.recordedBytes() > 1024);

        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString archivePath = directory.filePath(
            QStringLiteral("large.speedpaint"));
        QString error;
        QVERIFY2(source.saveArchive(archivePath, &error), qPrintable(error));

        ProcessRecorder bounded(1200, 1024);
        bounded.addFrame(detailed);
        QVERIFY(!bounded.hasFrames());
        QCOMPARE(bounded.recordedBytes(), qint64(0));

        QImage retainedFrame(8, 8, QImage::Format_RGB32);
        retainedFrame.fill(Qt::red);
        bounded.addFrame(retainedFrame);
        QCOMPARE(bounded.frameCount(), 1);
        QVERIFY(bounded.recordedBytes() <= 1024);

        QVERIFY(!bounded.loadArchive(archivePath, &error));
        QVERIFY(!error.isEmpty());
        QCOMPARE(bounded.frameCount(), 1);
        QVERIFY(bounded.frameAt(0).pixelColor(4, 4).red() > 200);
        QVERIFY(bounded.recordedBytes() <= 1024);

        QImage secondDetailed(320, 240, QImage::Format_RGB32);
        state = 0x87654321;
        for (int y = 0; y < secondDetailed.height(); ++y) {
            for (int x = 0; x < secondDetailed.width(); ++x) {
                state = state * 1664525U + 1013904223U;
                secondDetailed.setPixel(x, y, qRgb((state >> 24) & 0xff,
                                                   (state >> 16) & 0xff,
                                                   (state >> 8) & 0xff));
            }
        }
        const auto jpegSize = [](const QImage &candidate) {
            QByteArray data;
            QBuffer buffer(&data);
            if (!buffer.open(QIODevice::WriteOnly)
                || !candidate.save(&buffer, "JPG", 88))
                return qint64(0);
            return qint64(data.size());
        };
        const qint64 pairBudget = jpegSize(detailed) + jpegSize(secondDetailed) - 1;
        QVERIFY(pairBudget > 1024);

        // Quando os dois quadros não cabem juntos, o mais recente é mantido
        // e sua linha do tempo é normalizada para continuar exportável.
        ProcessRecorder compacted(1200, pairBudget);
        compacted.addFrame(detailed, 1000);
        compacted.addFrame(secondDetailed, 1100);
        QCOMPARE(compacted.frameCount(), 1);
        QCOMPARE(compacted.timestampAt(0), qint64(0));
        QVERIFY(compacted.recordedBytes() <= pairBudget);

        // A origem do relógio também precisa acompanhar a compactação.
        QImage nextStep(320, 240, QImage::Format_RGB32);
        nextStep.fill(Qt::white);
        for (int y = 100; y < 120; ++y) {
            for (int x = 150; x < 170; ++x)
                nextStep.setPixel(x, y, qRgb(0, 80, 255));
        }
        compacted.addFrame(nextStep, 1200); // descartado pela nova cadência
        compacted.addFrame(nextStep, 1300);
        QCOMPARE(compacted.frameCount(), 2);
        QCOMPARE(compacted.timestampAt(0), qint64(0));
        QCOMPARE(compacted.timestampAt(1), qint64(200));
        QVERIFY(compacted.recordedBytes() <= pairBudget);

        const QString compactedArchivePath = directory.filePath(
            QStringLiteral("compacted.speedpaint"));
        QVERIFY2(compacted.saveArchive(compactedArchivePath, &error), qPrintable(error));
        ProcessRecorder restoredCompacted;
        QVERIFY2(restoredCompacted.loadArchive(compactedArchivePath, &error),
                 qPrintable(error));
        QCOMPARE(restoredCompacted.timestampAt(0), qint64(0));
        QCOMPARE(restoredCompacted.timestampAt(1), qint64(200));
    }

    void processRecordingSamplesFramesAcrossElapsedTime()
    {
        ProcessRecorder recorder;
        QImage frame(16, 16, QImage::Format_RGB32);
        const QVector<qint64> timestamps {0, 10, 20, 30, 100, 1000};
        for (int i = 0; i < timestamps.size(); ++i) {
            frame.fill(QColor::fromHsv(i * 50, 255, 255));
            recorder.addFrame(frame, timestamps.at(i), true);
        }

        // A amostra central deve acompanhar 500 ms, não o índice central.
        const QVector<int> sampledFrames {0, 4, 5};
        QCOMPARE(recorder.frameIndicesForTimeRange(3), sampledFrames);
        const QVector<int> allFrames {0, 1, 2, 3, 4, 5};
        QCOMPARE(recorder.frameIndicesForTimeRange(10), allFrames);
        const QVector<int> firstFrame {0};
        QCOMPARE(recorder.frameIndicesForTimeRange(1), firstFrame);
        QVERIFY(recorder.frameIndicesForTimeRange(0).isEmpty());
    }

    void processRecordingTimeSamplingDoesNotOverflowForLongTimelines()
    {
        ProcessRecorder recorder;
        QImage frame(16, 16, QImage::Format_RGB32);
        frame.fill(Qt::red);
        recorder.addFrame(frame, 0, true);
        frame.fill(Qt::green);
        recorder.addFrame(frame, std::numeric_limits<qint64>::max() - 1, true);
        frame.fill(Qt::blue);
        recorder.addFrame(frame, std::numeric_limits<qint64>::max(), true);

        const QVector<int> endpoints {0, 2};
        QCOMPARE(recorder.frameIndicesForTimeRange(2), endpoints);
    }

    void processRecordingCompactionKeepsTimelineMarkersAligned()
    {
        const QSize size(96, 64);
        QImage detailed(size, QImage::Format_RGB32);
        for (int y = 0; y < size.height(); ++y) {
            for (int x = 0; x < size.width(); ++x) {
                quint32 value = quint32(x + 1) * 0x45d9f3bU
                    ^ quint32(y + 7) * 0x119de1f3U;
                value ^= value >> 13;
                value *= 0x85ebca6bU;
                value ^= value >> 16;
                detailed.setPixel(x, y, qRgb(
                    int(value & 0xffU),
                    int((value >> 8) & 0xffU),
                    int((value >> 16) & 0xffU)));
            }
        }
        QImage simple(size, QImage::Format_RGB32);
        simple.fill(QColor(40, 110, 175));

        const auto encodedFrameBytes = [](const QImage &source) -> qint64 {
            QSize frameSize = source.size();
            frameSize = QSize(qMax(2, frameSize.width() & ~1),
                              qMax(2, frameSize.height() & ~1));
            QImage frame(frameSize, QImage::Format_RGB32);
            if (frame.isNull())
                return -1;
            frame.fill(Qt::white);
            const QImage scaled = source.scaled(
                frameSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
            QPainter painter(&frame);
            painter.drawImage((frameSize.width() - scaled.width()) / 2,
                              (frameSize.height() - scaled.height()) / 2, scaled);
            painter.end();

            QByteArray jpeg;
            QBuffer buffer(&jpeg);
            if (!buffer.open(QIODevice::WriteOnly) || !frame.save(&buffer, "JPG", 88))
                return -1;
            return jpeg.size();
        };

        const qint64 detailedBytes = encodedFrameBytes(detailed);
        const qint64 simpleBytes = encodedFrameBytes(simple);
        QVERIFY(detailedBytes > simpleBytes);
        const qint64 budget = detailedBytes + simpleBytes;
        QVERIFY(budget > 1024);

        ProcessRecorder recorder(1200, budget);
        recorder.addFrame(detailed, 1000);
        recorder.addFrame(simple, 1100);
        QCOMPARE(recorder.frameCount(), 2);
        QVERIFY(recorder.addTimelineMarker(100, QStringLiteral("Capítulo antigo")));
        const QByteArray oldSnapshot("estado-anterior");
        QVERIFY(recorder.addProjectSnapshot(oldSnapshot, 1100));
        QCOMPARE(recorder.projectSnapshotAtTime(100), oldSnapshot);

        // O terceiro quadro torna a soma do primeiro e do atual maior que o
        // orçamento. A gravação preserva somente o atual e rebasa o tempo para zero.
        recorder.addFrame(detailed, 1200);
        QCOMPARE(recorder.frameCount(), 1);
        QCOMPARE(recorder.timestampAt(0), qint64(0));
        QVERIFY(recorder.timelineMarkers().isEmpty());
        QCOMPARE(recorder.projectSnapshotCount(), 0);
        QVERIFY(recorder.projectSnapshotAtTime(0).isEmpty());

        // A nova origem do relógio continua recebendo capturas normalmente.
        recorder.addFrame(simple, 1300); // amostra intermediária descartada
        recorder.addFrame(simple, 1400);
        QCOMPARE(recorder.frameCount(), 2);
        QCOMPARE(recorder.timestampAt(1), qint64(200));
        QVERIFY(recorder.addTimelineMarker(200, QStringLiteral("Capítulo atual")));
        QVERIFY(recorder.setTimelineMarkerGroup(200, QStringLiteral("Final")));
        QVERIFY(recorder.setTimelineMarkerShortcut(200, QStringLiteral("Alt+F")));
        const QByteArray currentSnapshot("estado-atual");
        QVERIFY(recorder.addProjectSnapshot(currentSnapshot, 1400));
        QCOMPARE(recorder.projectSnapshotAtTime(200), currentSnapshot);
        QCOMPARE(recorder.projectSnapshotFrameIndices(), QVector<int>{1});

        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(
            QStringLiteral("chapters-after-compaction.speedpaint"));
        QString error;
        QVERIFY2(recorder.saveArchive(path, &error), qPrintable(error));

        ProcessRecorder restored;
        QVERIFY2(restored.loadArchive(path, &error), qPrintable(error));
        const QVector<ProcessTimelineMarker> markers = restored.timelineMarkers();
        QCOMPARE(markers.size(), 1);
        QCOMPARE(markers.constFirst().timestampMs, qint64(200));
        QCOMPARE(markers.constFirst().label, QStringLiteral("Capítulo atual"));
        QCOMPARE(markers.constFirst().group, QStringLiteral("Final"));
        QCOMPARE(markers.constFirst().shortcut, QStringLiteral("Alt+F"));
        QCOMPARE(restored.projectSnapshotCount(), 1);
        QCOMPARE(restored.projectSnapshotAtTime(200), currentSnapshot);
        QCOMPARE(restored.projectSnapshotFrameIndices(), QVector<int>{1});
    }

    void processRecordingPreservesExplicitDuplicateOperationFrames()
    {
        ProcessRecorder recorder;
        QImage frame(40, 30, QImage::Format_RGB32);
        frame.fill(QColor(70, 120, 190));
        recorder.addFrame(frame, 1000);
        QCOMPARE(recorder.frameCount(), 1);
        QCOMPARE(recorder.timestampAt(0), qint64(0));

        // O modo periódico continua eliminando duplicatas visuais.
        recorder.addFrame(frame, 1050);
        QCOMPARE(recorder.frameCount(), 1);

        // Um limite explícito de operação precisa ser preservado, mesmo com
        // os mesmos pixels, para manter separado o estado editável da etapa.
        recorder.addFrame(frame, 1100, true);
        QCOMPARE(recorder.frameCount(), 2);
        QCOMPARE(recorder.timestampAt(1), qint64(100));

        const QByteArray initialState("camada-base");
        const QByteArray operationState("camada-base-com-grupo-vazio");
        QVERIFY(recorder.addProjectSnapshot(initialState, 1000));
        QVERIFY(recorder.addProjectSnapshot(operationState, 1100));
        QCOMPARE(recorder.projectSnapshotCount(), 2);
        QCOMPARE(recorder.projectSnapshotAtTime(0), initialState);
        QCOMPARE(recorder.projectSnapshotAtTime(100), operationState);
        QCOMPARE(recorder.projectSnapshotFrameIndices(), QVector<int>({0, 1}));

        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(
            QStringLiteral("explicit-duplicate-operation.speedpaint"));
        QString error;
        QVERIFY2(recorder.saveArchive(path, &error), qPrintable(error));

        ProcessRecorder restored;
        QVERIFY2(restored.loadArchive(path, &error), qPrintable(error));
        QCOMPARE(restored.frameCount(), 2);
        QCOMPARE(restored.timestampAt(1), qint64(100));
        QCOMPARE(restored.projectSnapshotCount(), 2);
        QCOMPARE(restored.projectSnapshotAtTime(0), initialState);
        QCOMPARE(restored.projectSnapshotAtTime(100), operationState);
        QCOMPARE(restored.projectSnapshotFrameIndices(), QVector<int>({0, 1}));
    }

    void processRecordingCompactionKeepsEditableSnapshotsOnTheirFrames()
    {
        ProcessRecorder recorder(5, 1024 * 1024);
        QImage frame(32, 24, QImage::Format_RGB32);

        frame.fill(Qt::red);
        recorder.addFrame(frame, 0);
        frame.fill(Qt::green);
        recorder.addFrame(frame, 100);

        const QByteArray editableState("estado-editavel-no-quadro-verde");
        QVERIFY(recorder.addProjectSnapshot(editableState, 100));

        frame.fill(Qt::blue);
        recorder.addFrame(frame, 200);
        frame.fill(Qt::yellow);
        recorder.addFrame(frame, 300);
        frame.fill(Qt::cyan);
        recorder.addFrame(frame, 400); // aciona a compactação de cinco quadros

        // A amostra normal de 300 ms pode ser removida, mas a captura que
        // ancora o estado editável de 100 ms precisa continuar presente.
        QCOMPARE(recorder.frameCount(), 4);
        QCOMPARE(recorder.timestampAt(0), qint64(0));
        QCOMPARE(recorder.timestampAt(1), qint64(100));
        QCOMPARE(recorder.timestampAt(2), qint64(200));
        QCOMPARE(recorder.timestampAt(3), qint64(400));
        QCOMPARE(recorder.projectSnapshotAtTime(100), editableState);
        QCOMPARE(recorder.projectSnapshotFrameIndices(), QVector<int>{1});
        QVERIFY(recorder.frameAt(1).pixelColor(16, 12).green() > 150);

        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(
            QStringLiteral("snapshot-frame-alignment.speedpaint"));
        QString error;
        QVERIFY2(recorder.saveArchive(path, &error), qPrintable(error));

        ProcessRecorder restored;
        QVERIFY2(restored.loadArchive(path, &error), qPrintable(error));
        QCOMPARE(restored.timestampAt(1), qint64(100));
        QCOMPARE(restored.projectSnapshotAtTime(100), editableState);
        QCOMPARE(restored.projectSnapshotFrameIndices(), QVector<int>{1});
    }

    void processRecordingCompactionRetainsMultipleEditableSnapshots()
    {
        ProcessRecorder recorder(5, 1024 * 1024);
        QImage frame(32, 24, QImage::Format_RGB32);

        frame.fill(Qt::red);
        recorder.addFrame(frame, 0);
        frame.fill(Qt::green);
        recorder.addFrame(frame, 100);
        const QByteArray firstState("primeiro-estado-editavel");
        QVERIFY(recorder.addProjectSnapshot(firstState, 100));

        frame.fill(Qt::blue);
        recorder.addFrame(frame, 200);
        frame.fill(Qt::yellow);
        recorder.addFrame(frame, 300);
        const QByteArray secondState("segundo-estado-editavel");
        QVERIFY(recorder.addProjectSnapshot(secondState, 300));

        frame.fill(Qt::cyan);
        recorder.addFrame(frame, 400); // os dois snapshots conflitam com a amostragem par

        // Os dois quadros editáveis continuam presentes. Entre os demais,
        // a compactação mantém as extremidades e reduz a amostragem comum.
        QCOMPARE(recorder.frameCount(), 4);
        QCOMPARE(recorder.timestampAt(0), qint64(0));
        QCOMPARE(recorder.timestampAt(1), qint64(100));
        QCOMPARE(recorder.timestampAt(2), qint64(300));
        QCOMPARE(recorder.timestampAt(3), qint64(400));
        QCOMPARE(recorder.projectSnapshotAtTime(100), firstState);
        QCOMPARE(recorder.projectSnapshotAtTime(300), secondState);
        QCOMPARE(recorder.projectSnapshotFrameIndices(), QVector<int>({1, 2}));
        QVERIFY(recorder.frameAt(1).pixelColor(16, 12).green() > 150);
        QVERIFY(recorder.frameAt(2).pixelColor(16, 12).red() > 150);
        QVERIFY(recorder.frameAt(2).pixelColor(16, 12).green() > 150);

        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(
            QStringLiteral("multiple-snapshot-frames.speedpaint"));
        QString error;
        QVERIFY2(recorder.saveArchive(path, &error), qPrintable(error));

        ProcessRecorder restored;
        QVERIFY2(restored.loadArchive(path, &error), qPrintable(error));
        QCOMPARE(restored.timestampAt(1), qint64(100));
        QCOMPARE(restored.timestampAt(2), qint64(300));
        QCOMPARE(restored.projectSnapshotAtTime(100), firstState);
        QCOMPARE(restored.projectSnapshotAtTime(300), secondState);
        QCOMPARE(restored.projectSnapshotFrameIndices(), QVector<int>({1, 2}));
    }

    void processRecordingCompactionKeepsChapterFramesAligned()
    {
        ProcessRecorder recorder(5, 1024 * 1024);
        QImage frame(32, 24, QImage::Format_RGB32);

        frame.fill(Qt::red);
        recorder.addFrame(frame, 0);
        frame.fill(Qt::green);
        recorder.addFrame(frame, 100);
        QVERIFY(recorder.addTimelineMarker(100, QStringLiteral("Primeiro capítulo")));

        frame.fill(Qt::blue);
        recorder.addFrame(frame, 200);
        frame.fill(Qt::yellow);
        recorder.addFrame(frame, 300);
        QVERIFY(recorder.addTimelineMarker(300, QStringLiteral("Segundo capítulo")));

        frame.fill(Qt::cyan);
        recorder.addFrame(frame, 400); // força a compactação

        QCOMPARE(recorder.frameCount(), 4);
        QCOMPARE(recorder.timestampAt(0), qint64(0));
        QCOMPARE(recorder.timestampAt(1), qint64(100));
        QCOMPARE(recorder.timestampAt(2), qint64(300));
        QCOMPARE(recorder.timestampAt(3), qint64(400));
        QVERIFY(recorder.frameAt(1).pixelColor(16, 12).green() > 150);
        const QColor secondChapterFrame = recorder.frameAt(2).pixelColor(16, 12);
        QVERIFY(secondChapterFrame.red() > 150);
        QVERIFY(secondChapterFrame.green() > 150);

        const QVector<ProcessTimelineMarker> markers = recorder.timelineMarkers();
        QCOMPARE(markers.size(), 2);
        QCOMPARE(markers.at(0).timestampMs, qint64(100));
        QCOMPARE(markers.at(1).timestampMs, qint64(300));
        QCOMPARE(recorder.frameIndexAtTime(markers.at(0).timestampMs), 1);
        QCOMPARE(recorder.frameIndexAtTime(markers.at(1).timestampMs), 2);

        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(
            QStringLiteral("chapter-frame-alignment.speedpaint"));
        QString error;
        QVERIFY2(recorder.saveArchive(path, &error), qPrintable(error));

        ProcessRecorder restored;
        QVERIFY2(restored.loadArchive(path, &error), qPrintable(error));
        const QVector<ProcessTimelineMarker> restoredMarkers = restored.timelineMarkers();
        QCOMPARE(restoredMarkers.size(), 2);
        QCOMPARE(restoredMarkers.at(0).label, QStringLiteral("Primeiro capítulo"));
        QCOMPARE(restoredMarkers.at(1).label, QStringLiteral("Segundo capítulo"));
        QCOMPARE(restored.frameIndexAtTime(restoredMarkers.at(0).timestampMs), 1);
        QCOMPARE(restored.frameIndexAtTime(restoredMarkers.at(1).timestampMs), 2);
    }

    void processRecordingPreservesUserActionBoundaryAfterCompaction()
    {
        ProcessRecorder recorder(5, 1024 * 1024);
        QImage frame(32, 24, QImage::Format_RGB32);

        frame.fill(Qt::red);
        recorder.addFrame(frame, 0);
        frame.fill(Qt::green);
        recorder.addFrame(frame, 100);
        frame.fill(Qt::blue);
        recorder.addFrame(frame, 200);
        frame.fill(Qt::yellow);
        recorder.addFrame(frame, 300);
        frame.fill(Qt::cyan);
        recorder.addFrame(frame, 400);

        // A quinta captura aciona a compactação e aumenta o intervalo adaptativo.
        QCOMPARE(recorder.frameCount(), 3);

        frame.fill(QColor(230, 80, 30));
        recorder.addFrame(frame, 500); // amostra intermediária descartada
        frame.fill(QColor(20, 210, 80));
        recorder.addFrame(frame, 600); // próxima amostra periódica preservada
        QCOMPARE(recorder.timestampAt(recorder.frameCount() - 1), qint64(600));

        frame.fill(Qt::magenta);
        recorder.addFrame(frame, 700, true); // limite da operação: nunca descartar
        QCOMPARE(recorder.timestampAt(recorder.frameCount() - 1), qint64(700));

        const QColor latest = recorder.frameAt(recorder.frameCount() - 1)
                                  .pixelColor(16, 12);
        QVERIFY(latest.red() > 180);
        QVERIFY(latest.blue() > 180);
        QVERIFY(latest.green() < 100);
    }

    void processRecordingRejectsFramesAfterTimestampLimit()
    {
        ProcessRecorder recorder;
        QImage frame(32, 24, QImage::Format_RGB32);
        frame.fill(Qt::red);
        recorder.addFrame(frame, 0);
        frame.fill(Qt::green);
        recorder.addFrame(frame, std::numeric_limits<qint64>::max());
        QCOMPARE(recorder.frameCount(), 2);
        QCOMPARE(recorder.timestampAt(1), std::numeric_limits<qint64>::max());

        // Uma captura adicional não pode duplicar o timestamp máximo nem
        // tornar o arquivo incompatível com a validação de leitura.
        frame.fill(Qt::blue);
        recorder.addFrame(frame);
        QCOMPARE(recorder.frameCount(), 2);
        QCOMPARE(recorder.timestampAt(1), std::numeric_limits<qint64>::max());

        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(
            QStringLiteral("timestamp-limit.speedpaint"));
        QString error;
        QVERIFY2(recorder.saveArchive(path, &error), qPrintable(error));

        ProcessRecorder restored;
        QVERIFY2(restored.loadArchive(path, &error), qPrintable(error));
        QCOMPARE(restored.frameCount(), 2);
        QCOMPARE(restored.timestampAt(1), std::numeric_limits<qint64>::max());
    }

    void processRecordingExportHandlesVeryLongTimestampsWithoutOverflow()
    {
        ProcessRecorder recorder;
        QImage frame(24, 16, QImage::Format_RGB32);
        frame.fill(Qt::red);
        recorder.addFrame(frame, 0);
        frame.fill(Qt::green);
        recorder.addFrame(frame, std::numeric_limits<qint64>::max() / 2);
        frame.fill(Qt::blue);
        recorder.addFrame(frame, std::numeric_limits<qint64>::max());
        QCOMPARE(recorder.durationMs(), std::numeric_limits<qint64>::max());

        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(QStringLiteral("long-timeline.avi"));
        QString error;
        QVERIFY2(recorder.saveAvi(path, 2, &error, 0, 5), qPrintable(error));

        QFile video(path);
        QVERIFY(video.open(QIODevice::ReadOnly));
        const QByteArray data = video.readAll();
        QCOMPARE(qFromLittleEndian<quint32>(data.constData() + 48), quint32(10));

        const int movi = data.indexOf(QByteArray("movi"));
        QVERIFY(movi >= 0);
        int offset = movi + 4;
        QVector<QColor> colors;
        while (offset + 8 <= data.size()
               && data.mid(offset, 4) == QByteArray("00dc")) {
            const quint32 size = qFromLittleEndian<quint32>(
                data.constData() + offset + 4);
            QVERIFY(offset + 8 + int(size) <= data.size());
            const QImage decoded = QImage::fromData(
                data.mid(offset + 8, int(size)), "JPG");
            QVERIFY(!decoded.isNull());
            colors.append(decoded.pixelColor(decoded.width() / 2,
                                             decoded.height() / 2));
            offset += 8 + int(size) + int(size & 1U);
        }
        QCOMPARE(colors.size(), 10);
        for (int i = 0; i < colors.size(); ++i) {
            if (i < 5) {
                QVERIFY2(colors.at(i).red() > colors.at(i).green()
                             && colors.at(i).red() > colors.at(i).blue(),
                         qPrintable(QStringLiteral("Quadro %1 deveria ser vermelho").arg(i)));
            } else if (i < 9) {
                QVERIFY2(colors.at(i).green() > colors.at(i).red()
                             && colors.at(i).green() > colors.at(i).blue(),
                         qPrintable(QStringLiteral("Quadro %1 deveria ser verde").arg(i)));
            } else {
                QVERIFY2(colors.at(i).blue() > colors.at(i).red()
                             && colors.at(i).blue() > colors.at(i).green(),
                         qPrintable(QStringLiteral("Quadro %1 deveria ser azul").arg(i)));
            }
        }
    }

    void processRecordingExportsAviVideo()
    {
        ProcessRecorder recorder;
        QString error;
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("processo.avi"));
        QVERIFY(!recorder.saveAvi(path, 12, &error));
        QVERIFY(!error.isEmpty());

        QImage frame(1999, 1001, QImage::Format_ARGB32_Premultiplied);
        for (const Qt::GlobalColor color : {Qt::red, Qt::green, Qt::blue}) {
            frame.fill(color);
            recorder.addFrame(frame);
        }
        QCOMPARE(recorder.frameCount(), 3);
        QCOMPARE(recorder.frameSize(), QSize(1280, 640));
        QVERIFY(recorder.saveAvi(path, 10, &error, 1));

        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QByteArray data = file.readAll();
        QCOMPARE(data.left(4), QByteArray("RIFF"));
        QCOMPARE(data.mid(8, 4), QByteArray("AVI "));
        QCOMPARE(data.mid(212, 4), QByteArray("LIST"));
        QCOMPARE(data.mid(220, 4), QByteArray("movi"));
        auto number = [&data](int at) { return qFromLittleEndian<quint32>(data.constData() + at); };
        QCOMPARE(number(4), quint32(data.size() - 8));
        QCOMPARE(number(48), quint32(13)); // 3 quadros + 1 s do último

        const QString completeProcessPath = dir.filePath(QStringLiteral("processo-completo.avi"));
        QVERIFY2(recorder.saveVideo(completeProcessPath, 10, &error), qPrintable(error));
        QFile completeProcessFile(completeProcessPath);
        QVERIFY(completeProcessFile.open(QIODevice::ReadOnly));
        const QByteArray completeProcessData = completeProcessFile.readAll();
        QCOMPARE(qFromLittleEndian<quint32>(completeProcessData.constData() + 48), quint32(3));

        const QString timedPath = dir.filePath(QStringLiteral("processo-30s.avi"));
        QVERIFY2(recorder.saveVideo(timedPath, 10, &error, 3), qPrintable(error));
        QFile timedFile(timedPath);
        QVERIFY(timedFile.open(QIODevice::ReadOnly));
        const QByteArray timedData = timedFile.readAll();
        QCOMPARE(qFromLittleEndian<quint32>(timedData.constData() + 48), quint32(30));
    }

    void processRecordingPreservesTimingAcrossArchiveAndVideoExport()
    {
        ProcessRecorder recorder;
        QImage frame(64, 48, QImage::Format_RGB32);
        frame.fill(Qt::red);
        recorder.addFrame(frame, 0);
        frame.fill(Qt::green);
        recorder.addFrame(frame, 100);
        frame.fill(Qt::blue);
        recorder.addFrame(frame, 1900);

        QCOMPARE(recorder.durationMs(), qint64(1900));
        QCOMPARE(recorder.timestampAt(0), qint64(0));
        QCOMPARE(recorder.timestampAt(1), qint64(100));
        QCOMPARE(recorder.timestampAt(2), qint64(1900));
        QCOMPARE(recorder.frameIndexAtTime(99), 0);
        QCOMPARE(recorder.frameIndexAtTime(100), 1);
        QCOMPARE(recorder.frameIndexAtTime(1899), 1);
        QCOMPARE(recorder.frameIndexAtTime(1900), 2);
        QCOMPARE(recorder.frameIndexAtTime(5000), 2);

        ProcessRecorder offsetRecording;
        frame.fill(Qt::cyan);
        offsetRecording.addFrame(frame, 800);
        frame.fill(Qt::magenta);
        offsetRecording.addFrame(frame, 1100);
        QCOMPARE(offsetRecording.timestampAt(0), qint64(0));
        QCOMPARE(offsetRecording.timestampAt(1), qint64(300));
        QCOMPARE(offsetRecording.durationMs(), qint64(300));

        // Reiniciar a gravação precisa zerar também a origem do relógio.
        offsetRecording.clear();
        frame.fill(Qt::yellow);
        offsetRecording.addFrame(frame, 5000);
        frame.fill(Qt::black);
        offsetRecording.addFrame(frame, 5250);
        QCOMPARE(offsetRecording.timestampAt(0), qint64(0));
        QCOMPARE(offsetRecording.timestampAt(1), qint64(250));
        QCOMPARE(offsetRecording.durationMs(), qint64(250));

        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString archivePath = directory.filePath(QStringLiteral("timed.speedpaint"));
        QString error;
        QVERIFY2(recorder.saveArchive(archivePath, &error), qPrintable(error));
        ProcessRecorder restored;
        QVERIFY2(restored.loadArchive(archivePath, &error), qPrintable(error));
        QCOMPARE(restored.durationMs(), qint64(1900));
        QCOMPARE(restored.timestampAt(1), qint64(100));

        const QString videoPath = directory.filePath(QStringLiteral("timed.avi"));
        QVERIFY2(restored.saveAvi(videoPath, 2, &error, 0, 2), qPrintable(error));
        QFile video(videoPath);
        QVERIFY(video.open(QIODevice::ReadOnly));
        const QByteArray data = video.readAll();
        QCOMPARE(qFromLittleEndian<quint32>(data.constData() + 48), quint32(4));
        const int movi = data.indexOf(QByteArray("movi"));
        QVERIFY(movi >= 0);
        int offset = movi + 4;
        QVector<QColor> colors;
        while (offset + 8 <= data.size() && data.mid(offset, 4) == QByteArray("00dc")) {
            const quint32 size = qFromLittleEndian<quint32>(data.constData() + offset + 4);
            QVERIFY(offset + 8 + int(size) <= data.size());
            const QImage decoded = QImage::fromData(data.mid(offset + 8, int(size)), "JPG");
            QVERIFY(!decoded.isNull());
            colors.append(decoded.pixelColor(decoded.width() / 2, decoded.height() / 2));
            offset += 8 + int(size) + int(size & 1U);
        }
        QCOMPARE(colors.size(), 4);
        QVERIFY(colors.at(0).red() > colors.at(0).green());
        QVERIFY(colors.at(1).green() > colors.at(1).red());
        QVERIFY(colors.at(2).green() > colors.at(2).blue());
        QVERIFY(colors.at(3).blue() > colors.at(3).green());
    }

    void processRecordingLoadsTimestampedArchiveWithoutEditableSnapshots()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(QStringLiteral("timestamped-v2.speedpaint"));

        QImage frame(32, 24, QImage::Format_RGB32);
        frame.fill(Qt::red);
        QByteArray jpeg;
        QBuffer jpegBuffer(&jpeg);
        QVERIFY(jpegBuffer.open(QIODevice::WriteOnly));
        QVERIFY(frame.save(&jpegBuffer, "JPG", 88));

        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QDataStream out(&file);
        out.setVersion(QDataStream::Qt_6_4);
        out << quint32(0x53504452) << quint32(2) << frame.size() << qint32(2)
            << jpeg << qint64(0) << jpeg << qint64(275);
        file.close();

        ProcessRecorder restored;
        QString error;
        QVERIFY2(restored.loadArchive(path, &error), qPrintable(error));
        QCOMPARE(restored.frameCount(), 2);
        QCOMPARE(restored.timestampAt(0), qint64(0));
        QCOMPARE(restored.timestampAt(1), qint64(275));
        QCOMPARE(restored.projectSnapshotCount(), 0);
        QVERIFY(restored.projectSnapshotAtTime(275).isEmpty());
    }

    void processRecordingLoadsLegacyArchiveWithSyntheticTiming()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(QStringLiteral("legacy.speedpaint"));
        QImage frame(32, 24, QImage::Format_RGB32);
        frame.fill(Qt::red);
        QByteArray jpeg;
        QBuffer jpegBuffer(&jpeg);
        QVERIFY(jpegBuffer.open(QIODevice::WriteOnly));
        QVERIFY(frame.save(&jpegBuffer, "JPG", 88));

        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QDataStream out(&file);
        out.setVersion(QDataStream::Qt_6_4);
        out << quint32(0x53504452) << quint32(1) << frame.size() << qint32(2)
            << jpeg << jpeg;
        file.close();

        ProcessRecorder restored;
        QString error;
        QVERIFY2(restored.loadArchive(path, &error), qPrintable(error));
        QCOMPARE(restored.frameCount(), 2);
        QCOMPARE(restored.timestampAt(0), qint64(0));
        QCOMPARE(restored.timestampAt(1), qint64(125));
    }

    void processRecordingExportOptionsSetFpsAndResolution()
    {
        ProcessRecorder recorder;
        QImage frame(200, 100, QImage::Format_RGB32);
        frame.fill(Qt::red);
        recorder.addFrame(frame);
        frame.fill(Qt::blue);
        recorder.addFrame(frame);

        VideoExportOptions options;
        options.fps = 24;
        options.targetDurationSeconds = 2;
        options.maxDimension = 60;
        options.quality = 60;

        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(QStringLiteral("configured-speedpaint.avi"));
        QString error;
        QVERIFY2(recorder.saveVideo(path, options, &error), qPrintable(error));

        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QByteArray data = file.readAll();
        auto number = [&data](int at) {
            return qFromLittleEndian<quint32>(data.constData() + at);
        };
        QCOMPARE(number(32), quint32(1000000 / 24));
        QCOMPARE(number(48), quint32(48));
        QCOMPARE(number(64), quint32(60));
        QCOMPARE(number(68), quint32(30));
    }

    void processRecordingExportCanBeCancelledWithoutLeavingPartialFile()
    {
        ProcessRecorder recorder;
        QImage frame(64, 48, QImage::Format_RGB32);
        for (const Qt::GlobalColor color : {Qt::red, Qt::green, Qt::blue}) {
            frame.fill(color);
            recorder.addFrame(frame);
        }

        VideoExportOptions options;
        options.fps = 30;
        options.targetDurationSeconds = 5;

        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(QStringLiteral("cancelled-speedpaint.avi"));
        const QByteArray previousVideo("previous complete video");
        QFile previous(path);
        QVERIFY(previous.open(QIODevice::WriteOnly));
        QCOMPARE(previous.write(previousVideo), qint64(previousVideo.size()));
        previous.close();

        QString error;
        QVector<int> progressValues;
        const bool saved = recorder.saveVideo(
            path, options, &error, [&progressValues](int value) {
                progressValues.append(value);
                return value < 70;
            });

        QVERIFY(!saved);
        QCOMPARE(error, QStringLiteral("Exportação cancelada pelo usuário."));
        QVERIFY(!progressValues.isEmpty());
        QVERIFY(progressValues.last() >= 70);
        for (int i = 1; i < progressValues.size(); ++i)
            QVERIFY(progressValues.at(i) >= progressValues.at(i - 1));

        QFile preserved(path);
        QVERIFY(preserved.open(QIODevice::ReadOnly));
        QCOMPARE(preserved.readAll(), previousVideo);
    }

    void processRecordingMp4CancellationPreservesExistingDestination()
    {
        if (!ProcessRecorder::supportsH264Export())
            QSKIP("FFmpeg com suporte a libx264 não está disponível neste ambiente.");

        ProcessRecorder recorder;
        QImage frame(128, 96, QImage::Format_RGB32);
        for (const Qt::GlobalColor color : {Qt::red, Qt::green, Qt::blue}) {
            frame.fill(color);
            recorder.addFrame(frame);
        }

        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(QStringLiteral("existing-speedpaint.mp4"));
        const QByteArray previousVideo("previous complete H264 video");
        QFile previous(path);
        QVERIFY(previous.open(QIODevice::WriteOnly));
        QCOMPARE(previous.write(previousVideo), qint64(previousVideo.size()));
        previous.close();

        VideoExportOptions options;
        options.fps = 24;
        options.targetDurationSeconds = 2;
        QVector<int> progressValues;
        QString error;
        const bool saved = recorder.saveVideo(
            path, options, &error, [&progressValues](int value) {
                progressValues.append(value);
                return value < 99;
            });

        QVERIFY(!saved);
        QCOMPARE(error, QStringLiteral("Exportação cancelada pelo usuário."));
        QVERIFY(!progressValues.isEmpty());
        QVERIFY(progressValues.last() >= 99);
        for (int i = 1; i < progressValues.size(); ++i)
            QVERIFY(progressValues.at(i) >= progressValues.at(i - 1));

        QFile preserved(path);
        QVERIFY(preserved.open(QIODevice::ReadOnly));
        QCOMPARE(preserved.readAll(), previousVideo);
    }

    void processRecordingRejectsBackgroundMusicForAvi()
    {
        ProcessRecorder recorder;
        QImage frame(64, 48, QImage::Format_RGB32);
        frame.fill(Qt::red);
        recorder.addFrame(frame);
        frame.fill(Qt::blue);
        recorder.addFrame(frame);

        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        VideoExportOptions options;
        options.targetDurationSeconds = 1;
        options.backgroundAudioPath = directory.filePath(QStringLiteral("music.wav"));

        const QString outputPath = directory.filePath(QStringLiteral("speedpaint-with-music.avi"));
        QString error;
        QVERIFY(!recorder.saveVideo(outputPath, options, &error));
        QVERIFY(error.contains(QStringLiteral("MP4 e MOV")));
        QVERIFY(!QFileInfo::exists(outputPath));
    }

    void processRecordingExportsMp4WithBackgroundMusicWhenH264IsAvailable()
    {
        const QString ffmpeg = ProcessRecorder::ffmpegExecutable();
        if (ffmpeg.isEmpty() || !ProcessRecorder::supportsH264Export())
            QSKIP("FFmpeg com suporte a libx264 não está disponível neste ambiente.");

        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString audioPath = directory.filePath(QStringLiteral("background.wav"));
        QProcess makeAudio;
        makeAudio.start(ffmpeg, {
            QStringLiteral("-hide_banner"), QStringLiteral("-loglevel"),
            QStringLiteral("error"), QStringLiteral("-y"),
            QStringLiteral("-f"), QStringLiteral("lavfi"),
            QStringLiteral("-i"), QStringLiteral("sine=frequency=440:duration=1"),
            audioPath
        });
        QVERIFY2(makeAudio.waitForFinished(20000), qPrintable(makeAudio.errorString()));
        QCOMPARE(makeAudio.exitStatus(), QProcess::NormalExit);
        QCOMPARE(makeAudio.exitCode(), 0);
        QVERIFY(QFileInfo(audioPath).size() > 100);

        ProcessRecorder recorder;
        QImage frame(96, 64, QImage::Format_RGB32);
        for (const Qt::GlobalColor color : {Qt::red, Qt::green, Qt::blue}) {
            frame.fill(color);
            recorder.addFrame(frame);
        }

        VideoExportOptions options;
        options.fps = 24;
        options.targetDurationSeconds = 2;
        options.backgroundAudioPath = audioPath;
        options.backgroundAudioVolume = 65;
        const QString outputPath = directory.filePath(QStringLiteral("speedpaint-with-music.mp4"));
        QString error;
        QVERIFY2(recorder.saveVideo(outputPath, options, &error), qPrintable(error));
        QVERIFY(QFileInfo(outputPath).size() > 500);

        QProcess probe;
        probe.start(ffmpeg, {
            QStringLiteral("-hide_banner"), QStringLiteral("-i"), outputPath
        });
        QVERIFY(probe.waitForFinished(20000));
        const QByteArray info = probe.readAllStandardError();
        QVERIFY2(info.contains("Audio:"), info.constData());
        QVERIFY2(info.contains("Video:"), info.constData());
    }

    void processRecordingExportsMp4WhenH264EncoderIsAvailable()
    {
        if (!ProcessRecorder::supportsH264Export())
            QSKIP("FFmpeg com suporte a libx264 não está disponível neste ambiente.");

        ProcessRecorder recorder;
        QImage frame(64, 48, QImage::Format_RGB32);
        frame.fill(Qt::red);
        recorder.addFrame(frame);
        frame.fill(Qt::blue);
        recorder.addFrame(frame);

        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(QStringLiteral("speedpaint.mp4"));
        QString error;
        QVERIFY2(recorder.saveVideo(path, 5, &error, 1), qPrintable(error));

        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QVERIFY(file.size() > 32);
        QVERIFY(file.seek(4));
        QCOMPARE(file.read(4), QByteArray("ftyp"));

        const QString movPath = directory.filePath(QStringLiteral("speedpaint.mov"));
        QVERIFY2(recorder.saveVideo(movPath, 5, &error, 1), qPrintable(error));
        QFile movFile(movPath);
        QVERIFY(movFile.open(QIODevice::ReadOnly));
        QVERIFY(movFile.size() > 32);
        QVERIFY(movFile.seek(4));
        QCOMPARE(movFile.read(4), QByteArray("ftyp"));
    }

    void processRecordingPreservesEditableProjectSnapshots()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());

        Document document;
        document.reset(QSize(48, 32), Qt::white);
        QString error;
        const QByteArray initialState = FileIO::projectData(document, true, &error);
        QVERIFY2(!initialState.isEmpty(), qPrintable(error));

        ProcessRecorder recorder;
        QImage frame(48, 32, QImage::Format_RGB32);
        frame.fill(Qt::white);
        recorder.addFrame(frame, 1000);
        QVERIFY(recorder.addProjectSnapshot(initialState, 1000));

        document.addLayer();
        const QByteArray laterState = FileIO::projectData(document, true, &error);
        QVERIFY2(!laterState.isEmpty(), qPrintable(error));
        frame.fill(Qt::red);
        recorder.addFrame(frame, 1500);
        QVERIFY(recorder.addProjectSnapshot(laterState, 1500));

        QCOMPARE(recorder.projectSnapshotCount(), 2);
        QCOMPARE(recorder.projectSnapshotFrameIndices(), QVector<int>({0, 1}));
        QVERIFY(recorder.hasProjectSnapshotAtTime(0));
        QVERIFY(recorder.hasProjectSnapshotAtTime(499));
        QVERIFY(recorder.hasProjectSnapshotAtTime(500));
        QVERIFY(recorder.hasProjectSnapshotAtTime(10000));
        QVERIFY(!recorder.hasProjectSnapshotAtTime(-1));
        QCOMPARE(recorder.projectSnapshotAtTime(0), initialState);
        QCOMPARE(recorder.projectSnapshotAtTime(499), initialState);
        QCOMPARE(recorder.projectSnapshotAtTime(500), laterState);

        ProcessRecorder withoutSnapshots;
        QVERIFY(!withoutSnapshots.hasProjectSnapshotAtTime(0));

        const QString archivePath = directory.filePath(QStringLiteral("editable.speedpaint"));
        QVERIFY2(recorder.saveArchive(archivePath, &error), qPrintable(error));

        ProcessRecorder restored;
        QVERIFY2(restored.loadArchive(archivePath, &error), qPrintable(error));
        QCOMPARE(restored.projectSnapshotCount(), 2);
        QVERIFY(restored.hasProjectSnapshotAtTime(0));
        QVERIFY(restored.hasProjectSnapshotAtTime(500));
        QVERIFY(!restored.hasProjectSnapshotAtTime(-1));
        QCOMPARE(restored.projectSnapshotAtTime(0), initialState);
        QCOMPARE(restored.projectSnapshotAtTime(500), laterState);

        Document recovered;
        QVERIFY2(FileIO::loadData(
            recovered, restored.projectSnapshotAtTime(500), &error), qPrintable(error));
        QCOMPARE(recovered.layerCount(), 3);
    }

    void processRecordingCompactsEditableSnapshotsWithinStorageBudget()
    {
        ProcessRecorder recorder;
        QImage frame(24, 16, QImage::Format_RGB32);
        const QByteArray checkpoint(3 * 1024 * 1024, 'x');

        for (int index = 0; index < 6; ++index) {
            frame.fill(QColor::fromHsv(index * 45, 220, 230));
            recorder.addFrame(frame, qint64(index) * 1000);
            QVERIFY(recorder.addProjectSnapshot(checkpoint, qint64(index) * 1000));
        }

        // Seis estados de 3 MiB ultrapassam o teto de 16 MiB. A compactação
        // reduz o histórico, mas mantém o estado mais recente disponível.
        QVERIFY(recorder.projectSnapshotCount() < 6);
        QVERIFY(recorder.projectSnapshotCount() >= 1);
        QCOMPARE(recorder.projectSnapshotAtTime(5000), checkpoint);

        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString archivePath = directory.filePath(
            QStringLiteral("bounded-editable-history.speedpaint"));
        QString error;
        QVERIFY2(recorder.saveArchive(archivePath, &error), qPrintable(error));

        ProcessRecorder restored;
        QVERIFY2(restored.loadArchive(archivePath, &error), qPrintable(error));
        QVERIFY(restored.projectSnapshotCount() >= 1);
        QCOMPARE(restored.projectSnapshotAtTime(5000), checkpoint);
    }

    void processRecordingNamedChaptersRoundTripAndValidate()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());

        ProcessRecorder original;
        QImage frame(64, 48, QImage::Format_RGB32);
        frame.fill(Qt::red);
        original.addFrame(frame, 0);
        frame.fill(Qt::green);
        original.addFrame(frame, 250);
        frame.fill(Qt::blue);
        original.addFrame(frame, 500);
        frame.fill(Qt::yellow);
        original.addFrame(frame, 750);

        QVERIFY(!original.addTimelineMarker(-1, QStringLiteral("Inválido")));
        QVERIFY(!original.addTimelineMarker(751, QStringLiteral("Fora do tempo")));
        QVERIFY(!original.addTimelineMarker(250, QString()));
        QVERIFY(original.addTimelineMarker(
            250, QStringLiteral("Esboço"), 0xFF34C759));
        QVERIFY(!original.addTimelineMarker(250, QStringLiteral("Duplicado")));
        QVERIFY(original.addTimelineMarker(500, QStringLiteral("Cores finais")));
        QVERIFY(original.renameTimelineMarker(500, QStringLiteral("Acabamento")));
        QVERIFY(original.addTimelineMarker(750, QStringLiteral("Exportação")));
        QVERIFY(original.setTimelineMarkerColor(500, 0xFFFF9500));
        QVERIFY(!original.setTimelineMarkerColor(123, 0xFFFFFFFF));
        QVERIFY(original.setTimelineMarkerGroup(250, QStringLiteral("Processo")));
        QVERIFY(original.setTimelineMarkerGroup(500, QStringLiteral("Processo")));
        QVERIFY(original.setTimelineMarkerGroup(750, QStringLiteral("Acabamento")));
        QVERIFY(original.setTimelineMarkerShortcut(250, QStringLiteral("Ctrl+Alt+1")));
        QVERIFY(original.setTimelineMarkerShortcut(500, QStringLiteral("Ctrl+Alt+2")));
        QVERIFY(!original.setTimelineMarkerShortcut(750, QStringLiteral("Ctrl+Alt+1")));
        QVERIFY(!original.setTimelineMarkerShortcut(123, QStringLiteral("Ctrl+Alt+3")));
        QVERIFY(!original.setTimelineMarkerShortcut(750, QString(65, QLatin1Char('X'))));
        QVERIFY(!original.setTimelineMarkerGroup(
            250, QString(49, QLatin1Char('X'))));
        QVERIFY(original.renameTimelineGroup(
            QStringLiteral("Processo"), QStringLiteral("Desenho")));
        const QVector<ProcessTimelineMarker> renamedMarkers = original.timelineMarkers();
        QCOMPARE(renamedMarkers.at(0).group, QStringLiteral("Desenho"));
        QCOMPARE(renamedMarkers.at(1).group, QStringLiteral("Desenho"));
        QVERIFY(!original.renameTimelineGroup(
            QStringLiteral("Desenho"), QStringLiteral("Acabamento")));
        QVERIFY(original.ungroupTimelineGroup(QStringLiteral("Acabamento")));
        QVERIFY(!original.ungroupTimelineGroup(QStringLiteral("Inexistente")));
        QVERIFY(!original.setTimelineMarkerGroup(123, QStringLiteral("Inexistente")));
        QVERIFY(!original.renameTimelineMarker(123, QStringLiteral("Inexistente")));

        const QString path = directory.filePath(QStringLiteral("chapters.speedpaint"));
        QString error;
        QVERIFY2(original.saveArchive(path, &error), qPrintable(error));

        ProcessRecorder restored;
        QVERIFY2(restored.loadArchive(path, &error), qPrintable(error));
        const QVector<ProcessTimelineMarker> markers = restored.timelineMarkers();
        QCOMPARE(markers.size(), 3);
        QCOMPARE(markers.at(0).timestampMs, qint64(250));
        QCOMPARE(markers.at(0).label, QStringLiteral("Esboço"));
        QCOMPARE(markers.at(0).colorRgba, quint32(0xFF34C759));
        QCOMPARE(markers.at(0).group, QStringLiteral("Desenho"));
        QCOMPARE(markers.at(0).shortcut, QStringLiteral("Ctrl+Alt+1"));
        QCOMPARE(markers.at(1).timestampMs, qint64(500));
        QCOMPARE(markers.at(1).label, QStringLiteral("Acabamento"));
        QCOMPARE(markers.at(1).colorRgba, quint32(0xFFFF9500));
        QCOMPARE(markers.at(1).group, QStringLiteral("Desenho"));
        QCOMPARE(markers.at(1).shortcut, QStringLiteral("Ctrl+Alt+2"));
        QCOMPARE(markers.at(2).timestampMs, qint64(750));
        QCOMPARE(markers.at(2).label, QStringLiteral("Exportação"));
        QVERIFY(markers.at(2).group.isEmpty());
        QVERIFY(markers.at(2).shortcut.isEmpty());
        QVERIFY(restored.setTimelineMarkerShortcut(750, QString()));
        QVERIFY(restored.timelineMarkers().last().shortcut.isEmpty());

        QVERIFY(restored.removeTimelineMarker(250));
        QVERIFY(!restored.removeTimelineMarker(250));
        QCOMPARE(restored.timelineMarkers().size(), 2);
        restored.clear();
        QVERIFY(restored.timelineMarkers().isEmpty());
    }

    void processRecordingLoadsVersionFourAndFiveChaptersWithDefaultMetadata()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());

        ProcessRecorder source;
        QImage frame(48, 32, QImage::Format_RGB32);
        frame.fill(Qt::red);
        source.addFrame(frame, 0);
        frame.fill(Qt::blue);
        source.addFrame(frame, 250);
        QVERIFY(source.addTimelineMarker(
            250, QStringLiteral("Etapa antiga"), 0xFF34C759));
        QVERIFY(source.setTimelineMarkerGroup(250, QStringLiteral("Grupo antigo")));
        QVERIFY(source.setTimelineMarkerShortcut(250, QStringLiteral("Ctrl+Alt+8")));

        const QString v7Path = directory.filePath(QStringLiteral("source-v7.speedpaint"));
        QString error;
        QVERIFY2(source.saveArchive(v7Path, &error), qPrintable(error));

        QFile sourceFile(v7Path);
        QVERIFY(sourceFile.open(QIODevice::ReadOnly));
        QDataStream in(&sourceFile);
        in.setVersion(QDataStream::Qt_6_4);

        quint32 magic = 0;
        quint32 version = 0;
        QSize size;
        qint32 frameCount = 0;
        in >> magic >> version >> size >> frameCount;
        QCOMPARE(version, quint32(8));

        QVector<QByteArray> frames;
        QVector<qint64> timestamps;
        for (int i = 0; i < frameCount; ++i) {
            QByteArray jpeg;
            qint64 timestamp = -1;
            in >> jpeg >> timestamp;
            char checksum[32];
            QCOMPARE(in.readRawData(checksum, sizeof(checksum)), int(sizeof(checksum)));
            frames.append(jpeg);
            timestamps.append(timestamp);
        }

        qint32 snapshotCount = 0;
        in >> snapshotCount;
        QVector<QByteArray> snapshots;
        QVector<qint64> snapshotTimes;
        for (int i = 0; i < snapshotCount; ++i) {
            QByteArray snapshot;
            qint64 timestamp = -1;
            in >> snapshot >> timestamp;
            char checksum[32];
            QCOMPARE(in.readRawData(checksum, sizeof(checksum)), int(sizeof(checksum)));
            snapshots.append(snapshot);
            snapshotTimes.append(timestamp);
        }

        struct MarkerFields {
            qint64 timestamp = 0;
            quint32 color = 0;
            QByteArray label;
            QByteArray group;
        };
        qint32 markerCount = 0;
        in >> markerCount;
        QVector<MarkerFields> markers;
        for (int i = 0; i < markerCount; ++i) {
            MarkerFields marker;
            qint32 labelLength = 0;
            qint32 groupLength = -1;
            qint32 shortcutLength = -1;
            in >> marker.timestamp >> marker.color >> labelLength;
            QVERIFY(labelLength > 0);
            marker.label.resize(labelLength);
            QCOMPARE(in.readRawData(marker.label.data(), labelLength), labelLength);
            in >> groupLength;
            QVERIFY(groupLength >= 0);
            marker.group.resize(groupLength);
            if (groupLength > 0)
                QCOMPARE(in.readRawData(marker.group.data(), groupLength), groupLength);
            in >> shortcutLength;
            QCOMPARE(shortcutLength, 10);
            QByteArray shortcut;
            shortcut.resize(shortcutLength);
            QCOMPARE(in.readRawData(shortcut.data(), shortcutLength), shortcutLength);
            QCOMPARE(QString::fromUtf8(shortcut), QStringLiteral("Ctrl+Alt+8"));
            markers.append(marker);
        }
        QVERIFY(in.status() == QDataStream::Ok);
        QVERIFY(sourceFile.atEnd());
        sourceFile.close();

        auto makeLegacyArchive = [&](quint32 legacyVersion) {
            QByteArray bytes;
            QDataStream out(&bytes, QIODevice::WriteOnly);
            out.setVersion(QDataStream::Qt_6_4);
            out << magic << legacyVersion << size << frameCount;
            for (int i = 0; i < frameCount; ++i)
                out << frames.at(i) << timestamps.at(i);
            out << snapshotCount;
            for (int i = 0; i < snapshotCount; ++i)
                out << snapshots.at(i) << snapshotTimes.at(i);
            out << markerCount;
            for (const MarkerFields &marker : std::as_const(markers)) {
                if (legacyVersion >= 5)
                    out << marker.timestamp << marker.color;
                else
                    out << marker.timestamp;
                out << qint32(marker.label.size());
                if (out.writeRawData(
                        marker.label.constData(), int(marker.label.size()))
                    != marker.label.size()) {
                    return QByteArray{};
                }
                if (legacyVersion >= 6) {
                    out << qint32(marker.group.size());
                    if (!marker.group.isEmpty()
                        && out.writeRawData(
                            marker.group.constData(), int(marker.group.size()))
                            != marker.group.size()) {
                        return QByteArray{};
                    }
                }
            }
            return out.status() == QDataStream::Ok ? bytes : QByteArray{};
        };

        const QString v5Path = directory.filePath(QStringLiteral("legacy-v5.speedpaint"));
        const QByteArray v5Bytes = makeLegacyArchive(5);
        QVERIFY(!v5Bytes.isEmpty());
        QFile v5File(v5Path);
        QVERIFY(v5File.open(QIODevice::WriteOnly));
        QCOMPARE(v5File.write(v5Bytes), qint64(v5Bytes.size()));
        v5File.close();
        ProcessRecorder restoredV5;
        QVERIFY2(restoredV5.loadArchive(v5Path, &error), qPrintable(error));
        QCOMPARE(restoredV5.timelineMarkers().size(), 1);
        QCOMPARE(restoredV5.timelineMarkers().first().label, QStringLiteral("Etapa antiga"));
        QCOMPARE(restoredV5.timelineMarkers().first().colorRgba, quint32(0xFF34C759));
        QVERIFY(restoredV5.timelineMarkers().first().group.isEmpty());
        QVERIFY(restoredV5.timelineMarkers().first().shortcut.isEmpty());

        const QString v6Path = directory.filePath(QStringLiteral("legacy-v6.speedpaint"));
        const QByteArray v6Bytes = makeLegacyArchive(6);
        QVERIFY(!v6Bytes.isEmpty());
        QFile v6File(v6Path);
        QVERIFY(v6File.open(QIODevice::WriteOnly));
        QCOMPARE(v6File.write(v6Bytes), qint64(v6Bytes.size()));
        v6File.close();
        ProcessRecorder restoredV6;
        QVERIFY2(restoredV6.loadArchive(v6Path, &error), qPrintable(error));
        QCOMPARE(restoredV6.timelineMarkers().size(), 1);
        QCOMPARE(restoredV6.timelineMarkers().first().label, QStringLiteral("Etapa antiga"));
        QCOMPARE(restoredV6.timelineMarkers().first().colorRgba, quint32(0xFF34C759));
        QCOMPARE(restoredV6.timelineMarkers().first().group, QStringLiteral("Grupo antigo"));
        QVERIFY(restoredV6.timelineMarkers().first().shortcut.isEmpty());

        const QString v4Path = directory.filePath(QStringLiteral("legacy-v4.speedpaint"));
        const QByteArray v4Bytes = makeLegacyArchive(4);
        QVERIFY(!v4Bytes.isEmpty());
        QFile v4File(v4Path);
        QVERIFY(v4File.open(QIODevice::WriteOnly));
        QCOMPARE(v4File.write(v4Bytes), qint64(v4Bytes.size()));
        v4File.close();
        ProcessRecorder restoredV4;
        QVERIFY2(restoredV4.loadArchive(v4Path, &error), qPrintable(error));
        QCOMPARE(restoredV4.timelineMarkers().size(), 1);
        QCOMPARE(restoredV4.timelineMarkers().first().label, QStringLiteral("Etapa antiga"));
        QCOMPARE(restoredV4.timelineMarkers().first().colorRgba, quint32(0xFF5B9CFF));
        QVERIFY(restoredV4.timelineMarkers().first().group.isEmpty());
        QVERIFY(restoredV4.timelineMarkers().first().shortcut.isEmpty());
    }

    void processRecordingArchiveCanBeSavedAndReopened()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(QStringLiteral("drawing.speedpaint"));

        ProcessRecorder original;
        QImage frame(64, 48, QImage::Format_RGB32);
        frame.fill(Qt::red);
        original.addFrame(frame);
        frame.fill(Qt::blue);
        original.addFrame(frame);

        QString error;
        QVERIFY(original.recordedBytes() > 0);
        QVERIFY2(original.saveArchive(path, &error), qPrintable(error));

        ProcessRecorder restored;
        QVERIFY2(restored.loadArchive(path, &error), qPrintable(error));
        QCOMPARE(restored.frameCount(), 2);
        QCOMPARE(restored.frameSize(), QSize(64, 48));
        QCOMPARE(restored.recordedBytes(), original.recordedBytes());

        const QImage first = restored.frameAt(0);
        const QImage second = restored.frameAt(1);
        QVERIFY(!first.isNull());
        QVERIFY(!second.isNull());
        QVERIFY(first.pixelColor(20, 20).red() > first.pixelColor(20, 20).blue());
        QVERIFY(second.pixelColor(20, 20).blue() > second.pixelColor(20, 20).red());
        QVERIFY(restored.frameAt(-1).isNull());
        QVERIFY(restored.frameAt(2).isNull());
        restored.clear();
        QCOMPARE(restored.recordedBytes(), qint64(0));
    }

    void processRecordingRejectsInvalidArchivesWithoutLosingCurrentFrames()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(QStringLiteral("invalid.speedpaint"));
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("not a speedpaint archive");
        file.close();

        ProcessRecorder recorder;
        QImage frame(32, 32, QImage::Format_RGB32);
        frame.fill(Qt::green);
        recorder.addFrame(frame);

        QString error;
        QVERIFY(!recorder.loadArchive(path, &error));
        QVERIFY(!error.isEmpty());
        QCOMPARE(recorder.frameCount(), 1);
        QVERIFY(!recorder.frameAt(0).isNull());
    }

    void processRecordingArchiveDetectsCorruptedFramePayload()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(
            QStringLiteral("corrupted-frame.speedpaint"));

        ProcessRecorder source;
        QImage frame(48, 32, QImage::Format_RGB32);
        frame.fill(Qt::red);
        source.addFrame(frame, 0, true);
        frame.fill(Qt::blue);
        source.addFrame(frame, 500, true);

        QString error;
        QVERIFY2(source.saveArchive(path, &error), qPrintable(error));

        QFile archive(path);
        QVERIFY(archive.open(QIODevice::ReadWrite));
        QDataStream in(&archive);
        in.setVersion(QDataStream::Qt_6_4);
        quint32 magic = 0;
        quint32 version = 0;
        QSize size;
        qint32 frameCount = 0;
        in >> magic >> version >> size >> frameCount;
        QCOMPARE(magic, quint32(0x53504452));
        QCOMPARE(version, quint32(8));
        QVERIFY(frameCount >= 2);

        quint32 frameLength = 0;
        in >> frameLength;
        QVERIFY(frameLength > 8);
        const qint64 frameOffset = archive.pos();
        QVERIFY(frameOffset >= 0);
        QVERIFY(archive.seek(frameOffset + frameLength / 2));
        char originalByte = 0;
        QVERIFY(archive.getChar(&originalByte));
        QVERIFY(archive.seek(frameOffset + frameLength / 2));
        const char corruptedByte = char(uchar(originalByte) ^ 0x01U);
        QVERIFY(archive.putChar(corruptedByte));
        QVERIFY(archive.flush());
        archive.close();

        ProcessRecorder current;
        frame.fill(Qt::green);
        current.addFrame(frame);
        const QImage before = current.frameAt(0);
        QVERIFY(!before.isNull());

        error.clear();
        QVERIFY(!current.loadArchive(path, &error));
        QVERIFY(error.contains(QStringLiteral("integridade"), Qt::CaseInsensitive));
        QCOMPARE(current.frameCount(), 1);
        QCOMPARE(current.frameSize(), before.size());
        QCOMPARE(current.frameAt(0), before);
        QVERIFY(current.frameAt(0).pixelColor(24, 16).green()
                > current.frameAt(0).pixelColor(24, 16).red());
    }

    void processRecordingArchiveDetectsCorruptedEditableSnapshot()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(
            QStringLiteral("corrupted-snapshot.speedpaint"));

        ProcessRecorder source;
        QImage frame(32, 32, QImage::Format_RGB32);
        frame.fill(Qt::red);
        source.addFrame(frame, 0, true);
        frame.fill(Qt::blue);
        source.addFrame(frame, 500, true);
        const QByteArray snapshot("editable project state payload");
        QVERIFY(source.addProjectSnapshot(snapshot, 500));

        QString error;
        QVERIFY2(source.saveArchive(path, &error), qPrintable(error));

        QFile archive(path);
        QVERIFY(archive.open(QIODevice::ReadWrite));
        QDataStream in(&archive);
        in.setVersion(QDataStream::Qt_6_4);
        quint32 magic = 0;
        quint32 version = 0;
        QSize size;
        qint32 frameCount = 0;
        in >> magic >> version >> size >> frameCount;
        QCOMPARE(magic, quint32(0x53504452));
        QCOMPARE(version, quint32(8));
        QVERIFY(frameCount >= 2);

        for (int i = 0; i < frameCount; ++i) {
            quint32 frameLength = 0;
            in >> frameLength;
            QVERIFY(frameLength > 0);
            QVERIFY(in.skipRawData(int(frameLength)) == int(frameLength));
            qint64 timestamp = -1;
            in >> timestamp;
            char checksum[32];
            QCOMPARE(in.readRawData(checksum, sizeof(checksum)), int(sizeof(checksum)));
        }

        qint32 snapshotCount = 0;
        in >> snapshotCount;
        QCOMPARE(snapshotCount, 1);
        quint32 snapshotLength = 0;
        in >> snapshotLength;
        QCOMPARE(snapshotLength, quint32(snapshot.size()));
        const qint64 snapshotOffset = archive.pos();
        QVERIFY(snapshotOffset >= 0);
        QVERIFY(archive.seek(snapshotOffset + snapshotLength / 2));
        char originalByte = 0;
        QVERIFY(archive.getChar(&originalByte));
        QVERIFY(archive.seek(snapshotOffset + snapshotLength / 2));
        const char corruptedByte = char(uchar(originalByte) ^ 0x01U);
        QVERIFY(archive.putChar(corruptedByte));
        QVERIFY(archive.flush());
        archive.close();

        ProcessRecorder current;
        frame.fill(Qt::green);
        current.addFrame(frame);
        const QImage before = current.frameAt(0);
        QVERIFY(!before.isNull());

        error.clear();
        QVERIFY(!current.loadArchive(path, &error));
        QVERIFY(error.contains(QStringLiteral("integridade"), Qt::CaseInsensitive));
        QCOMPARE(current.frameCount(), 1);
        QCOMPARE(current.frameSize(), before.size());
        QCOMPARE(current.frameAt(0), before);
        QVERIFY(current.frameAt(0).pixelColor(16, 16).green()
                > current.frameAt(0).pixelColor(16, 16).red());
    }

    void processRecordingTruncatedMidArchiveKeepsExistingRecording()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(QStringLiteral("truncated.speedpaint"));

        ProcessRecorder source;
        QImage frame(32, 32, QImage::Format_RGB32);
        frame.fill(Qt::red);
        source.addFrame(frame);
        frame.fill(Qt::blue);
        source.addFrame(frame);

        QString error;
        QVERIFY2(source.saveArchive(path, &error), qPrintable(error));

        QFile archiveFile(path);
        QVERIFY(archiveFile.open(QIODevice::ReadOnly));
        QByteArray archive = archiveFile.readAll();
        archiveFile.close();
        QVERIFY(archive.size() > 30);
        // Remove bytes from the final frame payload/timestamp. The first frame
        // remains valid, so the loader fails only after it has parsed data.
        archive.chop(10);
        QVERIFY(archiveFile.open(QIODevice::WriteOnly | QIODevice::Truncate));
        QCOMPARE(archiveFile.write(archive), qint64(archive.size()));
        archiveFile.close();

        ProcessRecorder recorder;
        frame.fill(Qt::green);
        recorder.addFrame(frame);
        const QImage before = recorder.frameAt(0);
        QVERIFY(!before.isNull());

        error.clear();
        QVERIFY(!recorder.loadArchive(path, &error));
        QVERIFY(!error.isEmpty());
        QCOMPARE(recorder.frameCount(), 1);
        QCOMPARE(recorder.frameSize(), before.size());
        QCOMPARE(recorder.frameAt(0), before);
        QVERIFY(recorder.frameAt(0).pixelColor(16, 16).green()
                > recorder.frameAt(0).pixelColor(16, 16).red());
    }

    void processRecordingRejectsOversizedDeclaredFrameBeforeAllocating()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(QStringLiteral("oversized.speedpaint"));

        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QDataStream out(&file);
        out.setVersion(QDataStream::Qt_6_4);
        out << quint32(0x53504452) << quint32(2) << QSize(32, 32) << qint32(1)
            << quint32(8 * 1024 * 1024 + 1);
        file.close();

        ProcessRecorder recorder;
        QImage frame(32, 32, QImage::Format_RGB32);
        frame.fill(Qt::green);
        recorder.addFrame(frame);

        QString error;
        QVERIFY(!recorder.loadArchive(path, &error));
        QVERIFY(!error.isEmpty());
        QCOMPARE(recorder.frameCount(), 1);
        QVERIFY(!recorder.frameAt(0).isNull());
    }

    void processRecordingCompactsToStayWithinMemoryBudget()
    {
        constexpr qint64 Budget = 512LL * 1024;
        ProcessRecorder recorder(400, Budget);
        QImage noisyFrame(256, 256, QImage::Format_RGB32);

        for (int frameIndex = 0; frameIndex < 120; ++frameIndex) {
            for (int y = 0; y < noisyFrame.height(); ++y) {
                for (int x = 0; x < noisyFrame.width(); ++x) {
                    quint32 value = quint32(x)
                        + 0x9e3779b9U * quint32(y + 1)
                        + 0x85ebca6bU * quint32(frameIndex + 1);
                    value ^= value >> 16;
                    value *= 0x7feb352dU;
                    value ^= value >> 15;
                    value *= 0x846ca68bU;
                    value ^= value >> 16;
                    noisyFrame.setPixel(x, y, qRgb(
                        int(value & 0xffU),
                        int((value >> 8) & 0xffU),
                        int((value >> 16) & 0xffU)));
                }
            }
            recorder.addFrame(noisyFrame);
        }

        QVERIFY(recorder.frameCount() > 1);
        QVERIFY(recorder.frameCount() < 120);
        QVERIFY(recorder.recordedBytes() <= Budget);

        // O quadro mais recente continua visível mesmo depois de várias compactações.
        QImage finalFrame(256, 256, QImage::Format_RGB32);
        finalFrame.fill(QColor(255, 0, 255));
        for (int i = 0; i < 256; ++i)
            recorder.addFrame(finalFrame);
        const QImage latest = recorder.frameAt(recorder.frameCount() - 1);
        QVERIFY(!latest.isNull());
        const QColor latestColor = latest.pixelColor(128, 128);
        QVERIFY(latestColor.red() > 200);
        QVERIFY(latestColor.green() < 50);
        QVERIFY(latestColor.blue() > 200);

        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        QString error;
        const QString archivePath = directory.filePath(
            QStringLiteral("bounded-speedpaint.speedpaint"));
        QVERIFY2(recorder.saveArchive(archivePath, &error), qPrintable(error));
    }

    void longRecordingIsThinnedInsteadOfGrowingForever()
    {
        ProcessRecorder recorder(8);
        QImage frame(16, 16, QImage::Format_RGB32);
        frame.fill(Qt::black);
        for (int i = 0; i < 200; ++i) {
            frame.fill(QColor::fromHsv(i % 360, 255, 255));
            recorder.addFrame(frame);
        }
        QVERIFY(recorder.frameCount() >= 4);
        QVERIFY(recorder.frameCount() < 8);
        recorder.clear();
        QCOMPARE(recorder.frameCount(), 0);
    }

    void looseLayerMovesPastWholeFolder()
    {
        Document doc;
        doc.reset(QSize(8, 8), Qt::white);
        doc.addLayer();
        QVERIFY(doc.createGroup({0, 1}, QStringLiteral("Pasta")));
        doc.setActiveIndex(2);
        doc.moveLayer(-1);
        QCOMPARE(doc.activeIndex(), 0);
        QCOMPARE(doc.layer(0).groupId, 0u);
        QCOMPARE(doc.layer(1).groupId, doc.layer(2).groupId);
        doc.moveLayer(1);
        QCOMPARE(doc.activeIndex(), 2);
    }

    void ungroupingHiddenFolderKeepsLayersHidden()
    {
        Document doc;
        doc.reset(QSize(8, 8), Qt::white);
        doc.addLayer();
        QImage red(8, 8, QImage::Format_ARGB32_Premultiplied);
        red.fill(Qt::red);
        doc.replacePixels(1, doc.rect(), red, QStringLiteral("Cor"));
        doc.replacePixels(2, doc.rect(), red, QStringLiteral("Cor superior"));
        QVERIFY(doc.createGroup({1, 2}, QStringLiteral("Oculto")));
        const quint32 id = doc.layer(1).groupId;
        const QImage before = doc.composite();
        doc.setGroupVisible(id, false);
        const QImage hidden = doc.composite();
        QVERIFY(doc.ungroup(id));
        QCOMPARE(doc.composite(), hidden);
        QVERIFY(!doc.layer(1).visible);
        QVERIFY(!doc.layer(2).visible);
        QVERIFY(doc.composite() != before);
    }

    void mergingAWholeGroupPreservesItsOpacity()
    {
        Document doc;
        doc.reset(QSize(8, 8), Qt::white);
        doc.addLayer();

        QImage red(8, 8, QImage::Format_ARGB32_Premultiplied);
        red.fill(Qt::red);
        QImage blue(8, 8, QImage::Format_ARGB32_Premultiplied);
        blue.fill(Qt::blue);
        doc.replacePixels(1, doc.rect(), red, QStringLiteral("Vermelho"));
        doc.replacePixels(2, doc.rect(), blue, QStringLiteral("Azul"));
        QVERIFY(doc.createGroup({1, 2}, QStringLiteral("Grupo")));
        doc.setGroupOpacity(doc.layer(1).groupId, 0.5);
        const QImage before = doc.composite();

        doc.mergeDown();
        QCOMPARE(int(doc.groups().size()), 0);
        QCOMPARE(doc.layerCount(), 2);
        QCOMPARE(doc.layer(1).opacity, qreal(0.5));
        QCOMPARE(doc.composite(), before);
    }

    void lockedFoldersProtectChildPixelsMasksAndStructure()
    {
        Document doc;
        doc.reset(QSize(8, 8), Qt::white);
        doc.addLayer();
        doc.addLayer();
        QVERIFY(doc.addLayerMask(1));
        QVERIFY(doc.createGroup({1, 2}, QStringLiteral("Protegida")));
        const quint32 groupId = doc.layer(1).groupId;

        QImage red(8, 8, QImage::Format_ARGB32_Premultiplied);
        red.fill(Qt::red);
        doc.replacePixels(1, doc.rect(), red, QStringLiteral("Preparar camada"));
        const QImage pixelsBefore = doc.layer(1).image;
        const QImage maskBefore = doc.layer(1).mask;

        doc.setGroupLocked(groupId, true);
        QVERIFY(doc.groups().first().locked);
        QVERIFY(doc.isLayerLocked(1));
        QVERIFY(doc.isLayerLocked(2));

        QImage blue(8, 8, QImage::Format_ARGB32_Premultiplied);
        blue.fill(Qt::blue);
        doc.replacePixels(1, doc.rect(), blue, QStringLiteral("Não deve pintar"));
        QCOMPARE(doc.layer(1).image, pixelsBefore);

        QImage changedMask = maskBefore.copy();
        changedMask.fill(Qt::black);
        doc.replaceMaskPixels(1, doc.rect(), changedMask,
                              QStringLiteral("Não deve pintar máscara"));
        QCOMPARE(doc.layer(1).mask, maskBefore);
        QVERIFY(!doc.addLayerMask(2));
        QVERIFY(!doc.removeLayerMask(1));
        QVERIFY(!doc.invertLayerMask(1));

        const int originalLayerCount = doc.layerCount();
        QVERIFY(!doc.removeItems({}, {groupId}));
        QVERIFY(!doc.moveLayersTo({1}, 0, true));
        QVERIFY(!doc.moveLayerTo(1, 0, true));
        doc.setActiveIndex(2);
        doc.moveLayer(1);
        doc.addLayer();
        doc.addAdjustmentLayer();
        doc.duplicateLayer();
        QVERIFY(!doc.ungroup(groupId));
        doc.mergeDown();
        doc.removeLayer();
        QCOMPARE(doc.layerCount(), originalLayerCount);

        doc.undoStack()->undo();
        QVERIFY(!doc.groups().first().locked);
        QVERIFY(!doc.isLayerLocked(1));
        doc.undoStack()->redo();
        QVERIFY(doc.groups().first().locked);
        QVERIFY(doc.isLayerLocked(2));
    }

    void batchEditingLocksFoldersAndLayersInOneUndoStep()
    {
        Document doc;
        doc.reset(QSize(8, 8), Qt::white);
        doc.addLayer();
        doc.addLayer();
        QVERIFY(doc.createGroup({1, 2}, QStringLiteral("Pasta")));
        const quint32 groupId = doc.layer(1).groupId;

        const int beforeBatch = doc.undoStack()->index();
        QVERIFY(doc.setItemsLocked({1, 2, 3}, {groupId}, true));
        QCOMPARE(doc.undoStack()->index(), beforeBatch + 1);
        QVERIFY(doc.group(groupId)->locked);
        QVERIFY(!doc.layer(1).locked);
        QVERIFY(!doc.layer(2).locked);
        QVERIFY(doc.layer(3).locked);
        QVERIFY(doc.isLayerLocked(1));
        QVERIFY(doc.isLayerLocked(2));
        QVERIFY(doc.isLayerLocked(3));

        // Repetir a operação com a pasta selecionada não altera os bloqueios
        // individuais dos filhos, mesmo que a pasta já esteja bloqueada.
        QVERIFY(!doc.setItemsLocked({1, 2}, {groupId}, true));
        QVERIFY(!doc.layer(1).locked);
        QVERIFY(!doc.layer(2).locked);

        doc.undoStack()->undo();
        QVERIFY(!doc.group(groupId)->locked);
        QVERIFY(!doc.layer(1).locked);
        QVERIFY(!doc.layer(3).locked);
        doc.undoStack()->redo();
        QVERIFY(doc.group(groupId)->locked);
        QVERIFY(doc.layer(3).locked);

        // O filho de uma pasta bloqueada não pode remover o bloqueio herdado.
        const int beforeBlockedChild = doc.undoStack()->index();
        QVERIFY(!doc.setItemsLocked({1, 2}, {}, false));
        QCOMPARE(doc.undoStack()->index(), beforeBlockedChild);
        QVERIFY(doc.group(groupId)->locked);
        QVERIFY(!doc.layer(1).locked);

        // Desbloquear a pasta preserva o bloqueio individual de seus membros.
        QVERIFY(doc.setItemsLocked({}, {groupId}, false));
        QVERIFY(!doc.group(groupId)->locked);
        QVERIFY(doc.setItemsLocked({1}, {}, true));
        QVERIFY(doc.setItemsLocked({}, {groupId}, true));
        QVERIFY(doc.setItemsLocked({}, {groupId}, false));
        QVERIFY(!doc.group(groupId)->locked);
        QVERIFY(doc.layer(1).locked);
        QVERIFY(!doc.layer(2).locked);
    }

    void removingFolderSiblingCannotDetachLockedMember()
    {
        Document doc;
        doc.reset(QSize(8, 8), Qt::white);
        doc.addLayer();
        doc.addLayer();
        QVERIFY(doc.createGroup({1, 2}, QStringLiteral("Pasta protegida")));
        const quint32 groupId = doc.layer(1).groupId;
        doc.setLayerLocked(1, true);
        doc.setActiveIndex(2);

        const int originalLayerCount = doc.layerCount();
        doc.removeLayer();

        QCOMPARE(doc.layerCount(), originalLayerCount);
        QCOMPARE(doc.layer(1).groupId, groupId);
        QCOMPARE(doc.layer(2).groupId, groupId);
        QVERIFY(doc.isLayerLocked(1));
    }

    void groupedLayerBlockMovesTogetherAndUndoRestoresOrder()
    {
        Document doc;
        doc.reset(QSize(8, 8), Qt::white);
        doc.addLayer();
        doc.addLayer();
        QVERIFY(doc.createGroup({1, 2}, QStringLiteral("Pasta")));
        const quint32 groupId = doc.layer(1).groupId;

        doc.setActiveIndex(1);
        doc.moveLayer(1);
        QCOMPARE(doc.layer(2).groupId, groupId);
        QCOMPARE(doc.layer(3).groupId, groupId);
        QCOMPARE(doc.activeIndex(), 2);

        doc.undoStack()->undo();
        QCOMPARE(doc.layer(1).groupId, groupId);
        QCOMPARE(doc.layer(2).groupId, groupId);
        QCOMPARE(doc.layer(3).groupId, quint32(0));
    }

    void multipleSelectedLayerBlocksMoveTogetherAndUndoAsOneStep()
    {
        Document doc;
        doc.reset(QSize(8, 8), Qt::white);
        doc.addLayer();
        doc.addLayer();
        doc.addLayer();
        QVERIFY(doc.createGroup({1, 2}, QStringLiteral("Pasta")));
        const quint32 groupId = doc.layer(1).groupId;
        const QString originalTargetName = doc.layer(3).name;
        const QString originalTopName = doc.layer(4).name;
        const int originalUndoCount = doc.undoStack()->count();

        // O índice 1 identifica a pasta inteira; o índice 4 é uma camada solta.
        QVERIFY(doc.moveLayersTo({1, 4}, 3, true));
        QCOMPARE(doc.undoStack()->count(), originalUndoCount + 1);
        QCOMPARE(doc.layer(1).name, originalTargetName);
        QCOMPARE(doc.layer(2).groupId, groupId);
        QCOMPARE(doc.layer(3).groupId, groupId);
        QCOMPARE(doc.layer(4).name, originalTopName);
        QCOMPARE(doc.activeIndex(), 4);

        doc.undoStack()->undo();
        QCOMPARE(doc.layer(1).groupId, groupId);
        QCOMPARE(doc.layer(2).groupId, groupId);
        QCOMPARE(doc.layer(3).name, originalTargetName);
        QCOMPARE(doc.layer(4).name, originalTopName);
        QCOMPARE(doc.activeIndex(), 4);

        doc.undoStack()->redo();
        QCOMPARE(doc.layer(1).name, originalTargetName);
        QCOMPARE(doc.layer(2).groupId, groupId);
        QCOMPARE(doc.layer(3).groupId, groupId);
        QCOMPARE(doc.layer(4).name, originalTopName);

        const int afterMoveUndoCount = doc.undoStack()->count();
        QVERIFY(!doc.moveLayersTo({2}, 3, true)); // destino pertence ao mesmo grupo
        QVERIFY(!doc.moveLayersTo({-1}, 0, true));
        QCOMPARE(doc.undoStack()->count(), afterMoveUndoCount);
    }

    void selectedLayersAndFoldersMoveToStackEdgesInOneUndoStep()
    {
        Document doc;
        doc.reset(QSize(8, 8), Qt::white);
        // reset() já cria o fundo e a camada de desenho "Camada 1".
        doc.addLayer();
        doc.addLayer();
        doc.addLayer();
        QVERIFY(doc.createGroup({1, 2}, QStringLiteral("Pasta")));
        const quint32 groupId = doc.layer(1).groupId;
        const QString backgroundName = doc.layer(0).name;
        const QString thirdName = doc.layer(3).name;
        const QString fourthName = doc.layer(4).name;
        doc.setActiveIndex(2);

        const int originalUndoCount = doc.undoStack()->count();
        QVector<int> oldToNew;
        QVERIFY(doc.moveItemsToEdge({1, 3}, true, &oldToNew));
        QCOMPARE(doc.undoStack()->count(), originalUndoCount + 1);
        QCOMPARE(doc.layer(0).name, backgroundName);
        QCOMPARE(doc.layer(1).name, fourthName);
        QCOMPARE(doc.layer(2).groupId, groupId);
        QCOMPARE(doc.layer(3).groupId, groupId);
        QCOMPARE(doc.layer(4).name, thirdName);
        QCOMPARE(oldToNew, QVector<int>({0, 2, 3, 4, 1}));
        QCOMPARE(doc.activeIndex(), 3);

        doc.undoStack()->undo();
        QCOMPARE(doc.layer(0).name, backgroundName);
        QCOMPARE(doc.layer(1).groupId, groupId);
        QCOMPARE(doc.layer(2).groupId, groupId);
        QCOMPARE(doc.layer(3).name, thirdName);
        QCOMPARE(doc.layer(4).name, fourthName);
        QCOMPARE(doc.activeIndex(), 2);

        doc.undoStack()->redo();
        QCOMPARE(doc.layer(1).name, fourthName);
        QCOMPARE(doc.layer(4).name, thirdName);
        doc.undoStack()->undo();

        const int beforeBottomMove = doc.undoStack()->index();
        QVERIFY(doc.moveItemsToEdge({1, 4}, false, &oldToNew));
        QCOMPARE(doc.undoStack()->index(), beforeBottomMove + 1);
        QCOMPARE(doc.layer(0).name, backgroundName);
        QCOMPARE(doc.layer(1).groupId, groupId);
        QCOMPARE(doc.layer(2).groupId, groupId);
        QCOMPARE(doc.layer(3).name, fourthName);
        QCOMPARE(doc.layer(4).name, thirdName);
        QCOMPARE(oldToNew, QVector<int>({0, 1, 2, 4, 3}));

        doc.undoStack()->undo();
        QCOMPARE(doc.layer(1).groupId, groupId);
        QCOMPARE(doc.layer(2).groupId, groupId);
        QCOMPARE(doc.layer(3).name, thirdName);
        QCOMPARE(doc.layer(4).name, fourthName);

        const int beforeNoOps = doc.undoStack()->count();
        QVERIFY(!doc.moveItemsToEdge({0}, true));
        QVERIFY(!doc.moveItemsToEdge({-1}, false));
        QVERIFY(!doc.moveItemsToEdge({3, 4}, true)); // já estão no topo
        QVERIFY(!doc.moveItemsToEdge({1}, false)); // pasta já está na base
        QCOMPARE(doc.undoStack()->count(), beforeNoOps);

        doc.setGroupLocked(groupId, true);
        const int whileLocked = doc.undoStack()->count();
        QVERIFY(!doc.moveItemsToEdge({1}, true));
        QCOMPARE(doc.undoStack()->count(), whileLocked);
        QCOMPARE(doc.layer(0).name, backgroundName);
    }

    void movingSelectionOneStepTreatsFoldersAsAtomicBlocks()
    {
        Document doc;
        doc.reset(QSize(8, 8), Qt::white);
        // Inclui a camada de desenho criada por reset(): são cinco adições.
        for (int i = 0; i < 5; ++i)
            doc.addLayer();
        QVERIFY(doc.createGroup({1, 2}, QStringLiteral("Pasta inferior")));
        const quint32 lowerGroup = doc.layer(1).groupId;
        QVERIFY(doc.createGroup({4, 5}, QStringLiteral("Pasta superior")));
        const quint32 upperGroup = doc.layer(4).groupId;
        const QString layerThree = doc.layer(3).name;
        const QString layerSix = doc.layer(6).name;
        doc.setActiveIndex(3);

        const int beforeUp = doc.undoStack()->index();
        QVector<int> oldToNew;
        QVERIFY(doc.moveItemsByStep({3}, 1, &oldToNew));
        QCOMPARE(doc.undoStack()->index(), beforeUp + 1);
        QCOMPARE(doc.layer(0).name, QStringLiteral("Fundo"));
        QCOMPARE(doc.layer(1).groupId, lowerGroup);
        QCOMPARE(doc.layer(2).groupId, lowerGroup);
        QCOMPARE(doc.layer(3).groupId, upperGroup);
        QCOMPARE(doc.layer(4).groupId, upperGroup);
        QCOMPARE(doc.layer(5).name, layerThree);
        QCOMPARE(doc.layer(6).name, layerSix);
        QCOMPARE(oldToNew.at(3), 5);
        QCOMPARE(oldToNew.at(4), 3);
        QCOMPARE(oldToNew.at(5), 4);
        QCOMPARE(doc.activeIndex(), 5);

        const int beforeDown = doc.undoStack()->index();
        QVERIFY(doc.moveItemsByStep({5}, -1, &oldToNew));
        QCOMPARE(doc.undoStack()->index(), beforeDown + 1);
        QCOMPARE(doc.layer(0).name, QStringLiteral("Fundo"));
        QCOMPARE(doc.layer(1).groupId, lowerGroup);
        QCOMPARE(doc.layer(2).groupId, lowerGroup);
        QCOMPARE(doc.layer(3).name, layerThree);
        QCOMPARE(doc.layer(4).groupId, upperGroup);
        QCOMPARE(doc.layer(5).groupId, upperGroup);
        QCOMPARE(doc.activeIndex(), 3);

        doc.undoStack()->undo();
        QCOMPARE(doc.layer(3).groupId, upperGroup);
        doc.undoStack()->undo();
        QCOMPARE(doc.layer(3).name, layerThree);
        QCOMPARE(doc.layer(4).groupId, upperGroup);
        QCOMPARE(doc.layer(5).groupId, upperGroup);

        const int beforeNoOps = doc.undoStack()->index();
        QVERIFY(!doc.moveItemsByStep({1}, -1));
        QVERIFY(!doc.moveItemsByStep({6}, 1));
        QVERIFY(!doc.moveItemsByStep({0}, 1));
        QVERIFY(!doc.moveItemsByStep({3}, 0));
        QCOMPARE(doc.undoStack()->index(), beforeNoOps);

        doc.setGroupLocked(upperGroup, true);
        const int whileLocked = doc.undoStack()->index();
        QVERIFY(!doc.moveItemsByStep({4}, 1));
        QCOMPARE(doc.undoStack()->index(), whileLocked);
    }

    void deletingSelectedLayersAndFoldersUsesOneUndoStep()
    {
        Document doc;
        doc.reset(QSize(8, 8), Qt::white);
        doc.addLayer();
        doc.addLayer();
        QVERIFY(doc.createGroup({1, 2}, QStringLiteral("Pasta")));
        const quint32 groupId = doc.layer(1).groupId;
        const int originalUndoCount = doc.undoStack()->count();

        // Não se pode remover um membro isolado nem apagar o documento inteiro.
        QVERIFY(!doc.removeItems({1}, {}));
        QVERIFY(!doc.removeItems({0, 1, 2, 3}, {groupId}));
        QCOMPARE(doc.undoStack()->count(), originalUndoCount);

        // Exclui a pasta completa e uma camada solta, preservando o fundo.
        QVERIFY(doc.removeItems({3}, {groupId}));
        QCOMPARE(doc.undoStack()->count(), originalUndoCount + 1);
        QCOMPARE(doc.layerCount(), 1);
        QCOMPARE(doc.groups().size(), 0);
        QCOMPARE(doc.layer(0).name, QStringLiteral("Fundo"));
        QCOMPARE(doc.activeIndex(), 0);

        doc.undoStack()->undo();
        QCOMPARE(doc.layerCount(), 4);
        QCOMPARE(doc.groups().size(), 1);
        QCOMPARE(doc.layer(1).groupId, groupId);
        QCOMPARE(doc.layer(2).groupId, groupId);
        QCOMPARE(doc.layer(3).name, QStringLiteral("Camada 3"));

        doc.undoStack()->redo();
        QCOMPARE(doc.layerCount(), 1);
        QCOMPARE(doc.groups().size(), 0);

        // A última camada nunca pode ser removida.
        const int afterDeleteUndoCount = doc.undoStack()->count();
        QVERIFY(!doc.removeItems({0}, {}));
        QCOMPARE(doc.undoStack()->count(), afterDeleteUndoCount);
    }

    void groupedProjectRoundTripAndLegacyVersionTwoCompatibility()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("pastas.aris"));
        Document doc;
        doc.reset(QSize(12, 8), Qt::white);
        doc.addLayer();
        QVERIFY(doc.createGroup({1, 2}, QStringLiteral("Rascunhos")));
        const quint32 groupId = doc.layer(1).groupId;
        doc.setGroupVisible(groupId, false);
        doc.setGroupOpacity(groupId, 0.35);
        doc.setGroupLocked(groupId, true);

        QString error;
        QVERIFY2(FileIO::saveProject(doc, path, &error), qPrintable(error));
        Document loaded;
        QVERIFY2(FileIO::loadProject(loaded, path, &error), qPrintable(error));
        QCOMPARE(int(loaded.groups().size()), 1);
        QCOMPARE(loaded.groups().first().name, QStringLiteral("Rascunhos"));
        QVERIFY(!loaded.groups().first().visible);
        QCOMPARE(qRound(loaded.groups().first().opacity * 100), 35);
        QVERIFY(loaded.groups().first().locked);
        QVERIFY(loaded.isLayerLocked(1));
        QCOMPARE(loaded.layer(1).groupId, loaded.layer(2).groupId);
        QCOMPARE(loaded.composite(), doc.composite());

        // Um arquivo V2 não possui metadados de pastas e continua abrindo.
        const QString legacyPath = dir.filePath(QStringLiteral("antigo-v2.aris"));
        QImage legacyImage(3, 2, QImage::Format_ARGB32_Premultiplied);
        legacyImage.fill(Qt::green);
        QByteArray png;
        QBuffer buffer(&png);
        QVERIFY(buffer.open(QIODevice::WriteOnly));
        QVERIFY(legacyImage.save(&buffer, "PNG"));
        buffer.close();

        QFile legacyFile(legacyPath);
        QVERIFY(legacyFile.open(QIODevice::WriteOnly));
        QDataStream out(&legacyFile);
        out.setVersion(QDataStream::Qt_6_4);
        out << quint32(0x41524953) << quint32(2) << QSize(3, 2) << qint32(1);
        out << QStringLiteral("Camada legada") << true << double(1.0)
            << qint32(QPainter::CompositionMode_SourceOver) << png << false << false;
        legacyFile.close();

        Document legacyLoaded;
        QVERIFY2(FileIO::loadProject(legacyLoaded, legacyPath, &error), qPrintable(error));
        QCOMPARE(legacyLoaded.size(), QSize(3, 2));
        QCOMPARE(legacyLoaded.layerCount(), 1);
        QCOMPARE(legacyLoaded.layer(0).name, QStringLiteral("Camada legada"));
        QCOMPARE(int(legacyLoaded.groups().size()), 0);
        QCOMPARE(legacyLoaded.layer(0).groupId, quint32(0));

        // Projetos V3 já possuem pastas, mas ainda não armazenam sua opacidade.
        const QString versionThreePath = dir.filePath(QStringLiteral("pastas-v3.aris"));
        QFile versionThreeFile(versionThreePath);
        QVERIFY(versionThreeFile.open(QIODevice::WriteOnly));
        QDataStream versionThreeOut(&versionThreeFile);
        versionThreeOut.setVersion(QDataStream::Qt_6_4);
        versionThreeOut << quint32(0x41524953) << quint32(3) << QSize(3, 2) << qint32(3);
        for (int i = 0; i < 3; ++i) {
            const quint32 groupId = i == 0 ? quint32(0) : quint32(11);
            versionThreeOut << QStringLiteral("Camada %1").arg(i) << true << double(1.0)
                            << qint32(QPainter::CompositionMode_SourceOver)
                            << png << false << false << groupId;
        }
        versionThreeOut << qint32(1) << quint32(11)
                        << QStringLiteral("Pasta V3") << true;
        versionThreeFile.close();

        Document versionThreeLoaded;
        QVERIFY2(FileIO::loadProject(versionThreeLoaded, versionThreePath, &error),
                 qPrintable(error));
        QCOMPARE(int(versionThreeLoaded.groups().size()), 1);
        QCOMPARE(versionThreeLoaded.groups().first().name, QStringLiteral("Pasta V3"));
        QCOMPARE(versionThreeLoaded.groups().first().opacity, qreal(1.0));
        QCOMPARE(versionThreeLoaded.layer(1).groupId, quint32(11));
        QCOMPARE(versionThreeLoaded.layer(2).groupId, quint32(11));
    }

    void projectRejectsOversizedAndTruncatedLayerPayloadsWithoutChangingDocument()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());

        Document document;
        document.reset(QSize(12, 10), Qt::white);
        QImage existingLayer(12, 10, QImage::Format_ARGB32_Premultiplied);
        existingLayer.fill(Qt::magenta);
        document.replacePixels(0, document.rect(), existingLayer,
                               QStringLiteral("Conteúdo existente"));
        document.undoStack()->setClean();
        const QSize originalSize = document.size();
        const QImage originalComposite = document.composite();
        const int originalLayerCount = document.layerCount();

        const auto writeMalformedProject = [&directory](const QString &name,
                                                        quint32 declaredLength) {
            const QString path = directory.filePath(name);
            QFile file(path);
            if (!file.open(QIODevice::WriteOnly))
                return QString();
            QDataStream out(&file);
            out.setVersion(QDataStream::Qt_6_4);
            out << quint32(0x41524953) << quint32(18) << QSize(32, 32) << qint32(1)
                << QStringLiteral("Camada") << true << 1.0 << qint32(0)
                << declaredLength;
            if (out.status() != QDataStream::Ok)
                return QString();
            file.close();
            return path;
        };

        const QString oversizedPath = writeMalformedProject(
            QStringLiteral("payload-excessivo.aris"),
            quint32(Document::MaxDocumentBytes + 1));
        QVERIFY(!oversizedPath.isEmpty());

        const QString truncatedPath = writeMalformedProject(
            QStringLiteral("payload-truncado.aris"), quint32(1024 * 1024));
        QVERIFY(!truncatedPath.isEmpty());

        QString error;
        QVERIFY(!FileIO::loadProject(document, oversizedPath, &error));
        QVERIFY(!error.isEmpty());
        QCOMPARE(document.size(), originalSize);
        QCOMPARE(document.layerCount(), originalLayerCount);
        QCOMPARE(document.composite(), originalComposite);
        QVERIFY(document.undoStack()->isClean());

        error.clear();
        QVERIFY(!FileIO::loadProject(document, truncatedPath, &error));
        QVERIFY(!error.isEmpty());
        QCOMPARE(document.size(), originalSize);
        QCOMPARE(document.layerCount(), originalLayerCount);
        QCOMPARE(document.composite(), originalComposite);
        QVERIFY(document.undoStack()->isClean());
    }

    void projectRejectsOversizedAndTruncatedLayerNamesWithoutChangingDocument()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());

        Document document;
        document.reset(QSize(12, 10), Qt::white);
        QImage existingLayer(12, 10, QImage::Format_ARGB32_Premultiplied);
        existingLayer.fill(Qt::cyan);
        document.replacePixels(0, document.rect(), existingLayer,
                               QStringLiteral("Camada preservada"));
        document.undoStack()->setClean();
        const QSize originalSize = document.size();
        const QImage originalComposite = document.composite();

        const auto writeMalformedProject = [&directory](const QString &name,
                                                        quint32 declaredBytes) {
            const QString path = directory.filePath(name);
            QFile file(path);
            if (!file.open(QIODevice::WriteOnly))
                return QString();
            QDataStream out(&file);
            out.setVersion(QDataStream::Qt_6_4);
            out << quint32(0x41524953) << quint32(18) << QSize(32, 32) << qint32(1)
                << declaredBytes;
            if (out.status() != QDataStream::Ok)
                return QString();
            file.close();
            return path;
        };

        const QString oversizedPath = writeMalformedProject(
            QStringLiteral("nome-excessivo.aris"), quint32(64U * 1024U + 2U));
        QVERIFY(!oversizedPath.isEmpty());
        const QString truncatedPath = writeMalformedProject(
            QStringLiteral("nome-truncado.aris"), quint32(1024));
        QVERIFY(!truncatedPath.isEmpty());

        QString error;
        QVERIFY(!FileIO::loadProject(document, oversizedPath, &error));
        QVERIFY(!error.isEmpty());
        QCOMPARE(document.size(), originalSize);
        QCOMPARE(document.composite(), originalComposite);
        QVERIFY(document.undoStack()->isClean());

        error.clear();
        QVERIFY(!FileIO::loadProject(document, truncatedPath, &error));
        QVERIFY(!error.isEmpty());
        QCOMPARE(document.size(), originalSize);
        QCOMPARE(document.composite(), originalComposite);
        QVERIFY(document.undoStack()->isClean());
    }

    void projectWithTrailingDataIsRejectedWithoutChangingDocument()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(QStringLiteral("dados-extras.aris"));

        Document validProject;
        validProject.reset(QSize(40, 30), Qt::white);
        QString error;
        QVERIFY2(FileIO::saveProject(validProject, path, &error), qPrintable(error));

        QFile file(path);
        QVERIFY(file.open(QIODevice::Append));
        QCOMPARE(file.write(QByteArray("dados extras")), qint64(12));
        file.close();

        Document current;
        current.reset(QSize(12, 10), Qt::white);
        QImage preserved(12, 10, QImage::Format_ARGB32_Premultiplied);
        preserved.fill(Qt::yellow);
        current.replacePixels(0, current.rect(), preserved,
                              QStringLiteral("Não substituir"));
        current.undoStack()->setClean();
        const QImage original = current.composite();
        const QSize originalSize = current.size();

        error.clear();
        QVERIFY(!FileIO::loadProject(current, path, &error));
        QVERIFY(!error.isEmpty());
        QCOMPARE(current.size(), originalSize);
        QCOMPARE(current.composite(), original);
        QVERIFY(current.undoStack()->isClean());
    }

    void projectRejectsInvalidLayerOpacityWithoutChangingDocument()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());

        const QSize size(2, 2);
        QImage image = Document::blankImage(size);
        image.fill(Qt::red);
        QByteArray png;
        QBuffer buffer(&png);
        QVERIFY(buffer.open(QIODevice::WriteOnly));
        QVERIFY(image.save(&buffer, "PNG"));
        buffer.close();

        const QVector<double> invalidOpacities{
            std::numeric_limits<double>::quiet_NaN(),
            std::numeric_limits<double>::infinity(),
            -0.1,
            1.1
        };

        for (int i = 0; i < invalidOpacities.size(); ++i) {
            const QString path = directory.filePath(
                QStringLiteral("invalid-opacity-%1.aris").arg(i));
            QFile file(path);
            QVERIFY(file.open(QIODevice::WriteOnly));
            QDataStream out(&file);
            out.setVersion(QDataStream::Qt_6_4);
            out << quint32(0x41524953) << quint32(1) << size << qint32(1)
                << QStringLiteral("Camada com opacidade inválida") << true
                << invalidOpacities.at(i)
                << qint32(QPainter::CompositionMode_SourceOver) << png;
            QCOMPARE(out.status(), QDataStream::Ok);
            file.close();

            Document document;
            document.reset(QSize(8, 6), Qt::yellow);
            document.undoStack()->setClean();
            const QSize originalSize = document.size();
            const QImage original = document.composite();
            QString error;

            QVERIFY2(!FileIO::loadProject(document, path, &error), qPrintable(error));
            QVERIFY(!error.isEmpty());
            QCOMPARE(document.size(), originalSize);
            QCOMPARE(document.composite(), original);
            QVERIFY(document.undoStack()->isClean());
        }
    }

    void documentLoadRejectsInvalidLayerOpacityWithoutReplacingCurrentState()
    {
        Document source;
        source.reset(QSize(2, 2), Qt::red);
        QVector<Layer> layers = source.layers();
        QVERIFY(layers.size() >= 2);

        const QVector<double> invalidOpacities{
            std::numeric_limits<double>::quiet_NaN(),
            std::numeric_limits<double>::infinity(),
            -0.1,
            1.1
        };

        for (const double opacity : invalidOpacities) {
            layers[1].opacity = opacity;

            Document current;
            current.reset(QSize(8, 6), Qt::yellow);
            current.undoStack()->setClean();
            const QSize originalSize = current.size();
            const QImage original = current.composite();

            current.load(source.size(), layers);
            QCOMPARE(current.size(), originalSize);
            QCOMPARE(current.composite(), original);
            QVERIFY(current.undoStack()->isClean());
        }
    }

    void corruptedProjectIsRejected()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("ruim.aris");
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("isto nao e um projeto");
        file.close();
        Document doc;
        doc.reset(QSize(5, 5), Qt::white);
        QString error;
        QVERIFY(!FileIO::loadProject(doc, path, &error));
        QVERIFY(!error.isEmpty());
        QCOMPARE(doc.size(), QSize(5, 5));
    }

    void importAndExport()
    {
        QTemporaryDir dir;
        Document doc;
        doc.reset(QSize(12, 9), Qt::transparent);
        QString error;
        QVERIFY(FileIO::exportImage(doc, dir.filePath("a.png"), &error));
        QVERIFY(FileIO::exportImage(doc, dir.filePath("a.jpg"), &error));
        QCOMPARE(QImage(dir.filePath("a.png")).pixelColor(0, 0).alpha(), 0);
        QVERIFY(QImage(dir.filePath("a.jpg")).pixelColor(0, 0).lightness() > 250);
        QVERIFY(FileIO::importImage(doc, dir.filePath("a.png"), &error));
        QCOMPARE(doc.size(), QSize(12, 9));
        QCOMPARE(doc.layerCount(), 1);
    }
};

QTEST_MAIN(CoreTest)
#include "test_core.moc"
