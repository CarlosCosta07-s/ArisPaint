#include <QPlainTextEdit>
#include "ui/ReferencePanel.h"
#include "core/FileIO.h"
#include "core/Document.h"
#include "core/Filters.h"
#include <QFormLayout>
#include "core/LayerObject.h"
#include "ui/VectorDialog.h"
#include "ui/UiKit.h"
#include "ui/Theme.h"
#include "ui/LiquifyDialog.h"
#include "ui/MainWindow.h"
#include "ui/Timeline.h"
#include "ui/LibraryWindow.h"
#include "ui/NewCanvasDialog.h"
#include "ui/Navigator.h"
#include <QMenuBar>
#include "ui/CurveEditor.h"
#include "ui/LayerPanel.h"
#include "ui/QuickToolWheel.h"
#include "ui/SpeedpaintDialog.h"
#include "ui/VideoExportDialog.h"
#include "ui/ArtworkViewerDialog.h"
#include "ui/AnimatedToolButton.h"

#include <QApplication>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QUrl>
#include <QCryptographicHash>
#include <QDir>
#include <QAction>
#include <QMenu>
#include <QMouseEvent>
#include <QClipboard>
#include <QComboBox>
#include <QItemSelectionModel>
#include "core/Animation.h"
#include "core/Manga.h"
#include <QCheckBox>
#include <QDialog>
#include <QKeySequenceEdit>
#include <QDateTime>
#include <QDataStream>
#include <QTimeZone>
#include <QTemporaryDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QFile>
#include <QFileInfo>
#include <QFileDialog>
#include <QDialogButtonBox>
#include <QDockWidget>
#include <QUndoView>
#include <QMessageBox>
#include <QAbstractButton>
#include <QDoubleSpinBox>
#include <QFrame>
#include <QInputDialog>
#include <QLineEdit>
#include <QLabel>
#include <QMenu>
#include <QSettings>
#include <QTemporaryDir>
#include <QListWidget>
#include <QPushButton>
#include <QSlider>
#include <QScrollBar>
#include <QStatusBar>
#include <QSplitter>
#include <limits>
#include <memory>
#include <QShortcut>
#include <QSpinBox>
#include <QTextEdit>
#include <QToolButton>
#include <QToolBar>
#include <QTabWidget>
#include <QTimer>
#include <QUuid>
#include <QtTest>

class UiTest : public QObject {
    Q_OBJECT

    template <typename View>
    static void drag(View *c, const QPointF &from, const QPointF &to)
    {
        const QPoint a = c->toWidget(from).toPoint(), b = c->toWidget(to).toPoint();
        QTest::mousePress(c, Qt::LeftButton, {}, a);
        QMouseEvent move(QEvent::MouseMove, b, c->mapToGlobal(b), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(c, &move);
        QTest::mouseRelease(c, Qt::LeftButton, {}, b);
    }

    static void lasso(Canvas *c, const QVector<QPointF> &points)
    {
        if (points.size() < 3)
            return;
        const QPoint start = c->toWidget(points.first()).toPoint();
        QTest::mousePress(c, Qt::LeftButton, {}, start);
        for (int i = 1; i < points.size(); ++i) {
            const QPoint position = c->toWidget(points.at(i)).toPoint();
            QMouseEvent move(QEvent::MouseMove, position, c->mapToGlobal(position),
                             Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(c, &move);
        }
        const QPoint end = c->toWidget(points.last()).toPoint();
        QTest::mouseRelease(c, Qt::LeftButton, {}, end);
    }

    static QColor pixel(MainWindow &w, int x, int y) { return w.document()->composite().pixelColor(x, y); }

    QTemporaryDir m_settingsDir;

private slots:
    // Os testes não podem ler nem alterar as preferências reais do usuário.
    void initTestCase()
    {
        QVERIFY(m_settingsDir.isValid());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settingsDir.path());
    }

    void sharedThemeCoversEditorLibraryPanelsAndDialogs()
    {
        const QString style = arisStyleSheet();
        QCOMPARE(QString::fromLatin1(ArisColors::Base), QStringLiteral("#151d29"));
        QCOMPARE(QString::fromLatin1(ArisColors::Chrome), QStringLiteral("#1c2836"));
        QCOMPARE(QString::fromLatin1(ArisColors::Card), QStringLiteral("#253649"));
        QVERIFY(style.contains(QStringLiteral("#68c6ec")));
        QVERIFY(!style.contains(QStringLiteral("#4c9fff")));
        QVERIFY(!style.contains(QStringLiteral("#73b8ff")));
        const QStringList requiredSelectors = {
            QStringLiteral("#editorTopBar"),
            QStringLiteral("QDockWidget::title"),
            QStringLiteral("QTabBar::tab:selected"),
            QStringLiteral("QTreeView"),
            QStringLiteral("QProgressBar"),
            QStringLiteral("#libraryHeader"),
            QStringLiteral("QFrame#layerSelectionRow"),
            QStringLiteral("QWidget#layerPanel QListWidget#layerList::item:selected"),
            QStringLiteral("QWidget#colorSliders QToolButton#colorModeRgb:checked"),
            QStringLiteral("#colorPanelContent"),
            QStringLiteral("QLabel#colorSectionHeading"),
            QStringLiteral("QToolButton#colorWheelToggle:checked"),
            QStringLiteral("QDialog#artworkViewerDialog"),
            QStringLiteral("QDialog#videoExportDialog"),
            QStringLiteral("#videoExportSummary"),
            QStringLiteral("QPushButton#artworkViewerEditButton"),
            QStringLiteral("QDialog#speedpaintDialog"),
            QStringLiteral("QDialog#speedpaintDialog QToolButton"),
            QStringLiteral("#libraryActionBar QToolButton"),
            QStringLiteral("QDialog#commandPalette"),
            QStringLiteral("QDockWidget#panelDock_1 QListWidget#brushCategoryList::item:selected"),
            QStringLiteral("QDockWidget#panelDock_1 QListView#brushPresetList::item:selected"),
            QStringLiteral("QDockWidget#panelDock_1 QPushButton#saveBrushPresetButton")
        };
        for (const QString &selector : requiredSelectors)
            QVERIFY2(style.contains(selector), qPrintable(QStringLiteral("Seletor ausente: %1").arg(selector)));
    }

    void init()
    {
        QSettings(QSettings::IniFormat, QSettings::UserScope,
                  QStringLiteral("ArisPaint"), QStringLiteral("ArisPaint")).clear();
    }

    void historyPanelJumpsDirectlyToSelectedUndoState()
    {
        MainWindow window;
        Document *doc = window.document();
        doc->reset(QSize(80, 60), Qt::white);
        doc->undoStack()->clear();
        const int initialLayerCount = doc->layerCount();

        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));

        auto *dock = window.findChild<QDockWidget *>(QStringLiteral("historyDock"));
        auto *history = window.findChild<QUndoView *>(QStringLiteral("historyView"));
        auto *toggle = window.findChild<QAction *>(QStringLiteral("historyDockAction"));
        QVERIFY(dock);
        QVERIFY(history);
        QVERIFY(toggle);
        QVERIFY(dock->isHidden());

        toggle->trigger();
        QVERIFY(!dock->isHidden());

        doc->addLayer();
        const int editedLayer = doc->activeIndex();
        doc->setLayerOpacity(editedLayer, 0.4);
        QCOMPARE(doc->undoStack()->count(), 2);
        QTRY_COMPARE(history->model()->rowCount(), 3); // estado inicial + duas operações

        const QModelIndex afterFirstOperation = history->model()->index(1, 0);
        QVERIFY(afterFirstOperation.isValid());
        history->setCurrentIndex(afterFirstOperation);
        QCOMPARE(doc->undoStack()->index(), 1);
        QCOMPARE(doc->layerCount(), initialLayerCount + 1);
        QCOMPARE(doc->layer(editedLayer).opacity, 1.0);

        const QModelIndex afterSecondOperation = history->model()->index(2, 0);
        QVERIFY(afterSecondOperation.isValid());
        history->setCurrentIndex(afterSecondOperation);
        QCOMPARE(doc->undoStack()->index(), 2);
        QCOMPARE(doc->layer(editedLayer).opacity, 0.4);
    }

    void studioLayoutHasMenuBarOptionsRowAndNavigator()
    {
        MainWindow w;
        w.resize(1400, 850);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        auto *bar = w.findChild<QMenuBar *>(QStringLiteral("editorMenuBar"));
        QVERIFY(bar);
        QCOMPARE(bar->actions().first()->text(), QStringLiteral("Arquivo"));

        auto *navigator = w.findChild<QDockWidget *>(QStringLiteral("panelDock_5"));
        auto *layers = w.findChild<QDockWidget *>(QStringLiteral("panelDock_3"));
        QVERIFY(navigator && layers);
        // O espaço Básico mantém Camadas acessível desde a abertura.
        QVERIFY(!layers->isHidden());
        QVERIFY(layers->features().testFlag(QDockWidget::DockWidgetFloatable));
        QVERIFY(w.findChild<QAction *>(QStringLiteral("floatingLayerWindowAction")));
        w.openStudioColumn();
        QVERIFY(!layers->isHidden());
        QVERIFY(!navigator->isHidden());
        auto *color = w.findChild<QDockWidget *>(QStringLiteral("panelDock_2"));
        QVERIFY(!w.tabifiedDockWidgets(color).contains(layers));

        auto *hardness = w.findChild<QSlider *>(QStringLiteral("optionsHardness"));
        QVERIFY(hardness);
        hardness->setValue(35);
        QCOMPARE(w.canvas()->settings().hardness, 0.35);
        w.canvas()->setTool(Canvas::Tool::Fill);
        QVERIFY(w.findChild<QWidget *>(QStringLiteral("brushOptions"))->isHidden());

        // Clicar na miniatura leva aquele ponto ao centro da tela.
        navigator->raise();
        auto *view = w.findChild<NavigatorView *>(QStringLiteral("navigatorView"));
        QVERIFY(view);
        QTRY_VERIFY(view->isVisible() && !view->imageArea().isEmpty());
        QTest::mouseClick(view, Qt::LeftButton, Qt::NoModifier,
                          view->imageArea().topLeft().toPoint() + QPoint(1, 1));
        const QPointF centre = QRectF(w.canvas()->rect()).center();
        QVERIFY(QLineF(w.canvas()->toWidget(QPointF(0, 0)), centre).length() < 40);
    }

    void responsiveStudioCollapsesSecondaryPanelsAndRestoresVisibility()
    {
        MainWindow w;
        w.resize(1400, 850);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.openStudioColumn();

        auto *navigator = w.findChild<QDockWidget *>(QStringLiteral("panelDock_5"));
        auto *brush = w.findChild<QDockWidget *>(QStringLiteral("panelDock_1"));
        auto *color = w.findChild<QDockWidget *>(QStringLiteral("panelDock_2"));
        auto *layers = w.findChild<QDockWidget *>(QStringLiteral("panelDock_3"));
        QVERIFY(navigator && brush && color && layers);
        QVERIFY(!navigator->isHidden());
        QVERIFY(!brush->isHidden());

        w.resize(1080, 760);
        QTRY_VERIFY(navigator->isHidden());
        QTRY_VERIFY(brush->isHidden());
        QVERIFY(!color->isHidden());
        QVERIFY(!layers->isHidden());

        // Reabrir manualmente o navegador no modo compacto preserva essa escolha.
        w.togglePanel(MainWindow::Panel::Navigator);
        QVERIFY(!navigator->isHidden());
        w.resize(1400, 850);
        QTRY_VERIFY(!navigator->isHidden());
        QTRY_VERIFY(!brush->isHidden());

        // Ocultar manualmente durante o modo compacto também deve ser respeitado.
        w.resize(1080, 760);
        QTRY_VERIFY(navigator->isHidden());
        w.togglePanel(MainWindow::Panel::Navigator);
        QVERIFY(!navigator->isHidden());
        w.togglePanel(MainWindow::Panel::Navigator);
        QVERIFY(navigator->isHidden());
        w.resize(1400, 850);
        QTRY_VERIFY(navigator->isHidden());
        QVERIFY(!brush->isHidden());
        QVERIFY(!color->isHidden());
        QVERIFY(!layers->isHidden());
    }

    void workspacesOrganizeQuickActionsAndPersistSelection()
    {
        {
            MainWindow w;
            auto *selector = w.findChild<QComboBox *>(QStringLiteral("workspaceSelector"));
            auto *advanced = w.findChild<QWidget *>(QStringLiteral("advancedWorkspaceTools"));
            auto *comic = w.findChild<QWidget *>(QStringLiteral("comicWorkspaceTools"));
            auto *toolRail = w.findChild<QToolBar *>(QStringLiteral("primaryToolRail"));
            auto *colorDock = w.findChild<QDockWidget *>(QStringLiteral("panelDock_2"));
            auto *brushDock = w.findChild<QDockWidget *>(QStringLiteral("panelDock_1"));
            auto *layerDock = w.findChild<QDockWidget *>(QStringLiteral("panelDock_3"));
            QVERIFY(selector);
            QVERIFY(advanced);
            QVERIFY(comic);
            QVERIFY(toolRail);
            QVERIFY(colorDock);
            QVERIFY(brushDock);
            QVERIFY(layerDock);
            QCOMPARE(selector->count(), 3);
            QCOMPARE(selector->itemText(0), QStringLiteral("Básico"));
            QCOMPARE(selector->itemText(1), QStringLiteral("Ilustração"));
            QCOMPARE(selector->itemText(2), QStringLiteral("Quadrinhos"));

            selector->setCurrentIndex(0);
            QCOMPARE(toolRail->toolButtonStyle(), Qt::ToolButtonTextBesideIcon);
            QCOMPARE(toolRail->maximumWidth(), 188);
            QVERIFY(advanced->isHidden());
            QVERIFY(comic->isHidden());
            QVERIFY(!colorDock->isHidden());
            QVERIFY(!layerDock->isHidden());
            QVERIFY(brushDock->isHidden());
            int basicVisible = 0;
            int basicHidden = 0;
            for (QAction *action : toolRail->actions()) {
                if (!action->property("workspaceEssential").isValid())
                    continue;
                if (action->isVisible())
                    ++basicVisible;
                else
                    ++basicHidden;
            }
            QVERIFY(basicVisible >= 8);
            QVERIFY(basicHidden >= 1);

            selector->setCurrentIndex(1);
            QCOMPARE(toolRail->toolButtonStyle(), Qt::ToolButtonIconOnly);
            QCOMPARE(toolRail->maximumWidth(), 54);
            QVERIFY(!colorDock->isHidden());
            QVERIFY(!layerDock->isHidden());
            QVERIFY(!brushDock->isHidden());
            for (QAction *action : toolRail->actions()) {
                if (action->property("workspaceEssential").isValid())
                    QVERIFY(action->isVisible());
            }

            selector->setCurrentIndex(1);
            QVERIFY(!advanced->isHidden());
            QVERIFY(comic->isHidden());

            selector->setCurrentIndex(2);
            QVERIFY(!advanced->isHidden());
            QVERIFY(!comic->isHidden());
            QVERIFY(w.findChild<QToolButton *>(QStringLiteral("comicFramesButton")));
            QVERIFY(w.findChild<QToolButton *>(QStringLiteral("comicBalloonButton")));
        }

        MainWindow restored;
        auto *selector = restored.findChild<QComboBox *>(QStringLiteral("workspaceSelector"));
        QVERIFY(selector);
        QCOMPARE(selector->currentIndex(), 2);
    }

    void toolLibrarySearchFiltersByNameAndCategory()
    {
        MainWindow w;
        auto *search = w.findChild<QLineEdit *>(QStringLiteral("toolSearchField"));
        auto *tabs = w.findChild<QTabWidget *>(QStringLiteral("toolCategoryTabs"));
        auto *empty = w.findChild<QLabel *>(QStringLiteral("toolSearchEmptyState"));
        QAction *bezier = w.findChild<QAction *>(QStringLiteral("bezierToolAction"));
        QAction *brush = w.findChild<QAction *>(QStringLiteral("brushToolAction"));
        QAction *balloon = w.findChild<QAction *>(QStringLiteral("balloonToolAction"));
        QVERIFY(search);
        QVERIFY(tabs);
        QVERIFY(empty);
        QVERIFY(bezier);
        QVERIFY(brush);
        QVERIFY(balloon);
        QCOMPARE(tabs->count(), 4);

        // As favoritas repetem a ação; o teste olha os botões da biblioteca.
        auto buttonFor = [&w](QAction *action) {
            return w.findChild<QToolButton *>(
                QStringLiteral("toolButton_%1").arg(action->data().toInt()));
        };
        QToolButton *bezierButton = buttonFor(bezier);
        QToolButton *brushButton = buttonFor(brush);
        QToolButton *balloonButton = buttonFor(balloon);
        QVERIFY(bezierButton);
        QVERIFY(brushButton);
        QVERIFY(balloonButton);

        search->setText(QStringLiteral("BEZIER"));
        QVERIFY(!bezierButton->isHidden());
        QVERIFY(brushButton->isHidden());
        QCOMPARE(tabs->tabText(tabs->currentIndex()), QStringLiteral("Formas"));
        QVERIFY(bezier->isEnabled());

        search->setText(QStringLiteral("desenho"));
        QVERIFY(!brushButton->isHidden());
        QVERIFY(bezierButton->isHidden());
        QCOMPARE(tabs->tabText(tabs->currentIndex()), QStringLiteral("Desenho"));

        search->setText(QStringLiteral("shift+b"));
        QVERIFY(!balloonButton->isHidden());
        QVERIFY(brushButton->isHidden());
        QCOMPARE(tabs->tabText(tabs->currentIndex()), QStringLiteral("Outros"));

        search->setText(QStringLiteral("ferramenta inexistente"));
        QVERIFY(!empty->isHidden());
        QVERIFY(tabs->isHidden());
        QVERIFY(bezier->isEnabled());

        search->clear();
        QVERIFY(empty->isHidden());
        QVERIFY(!tabs->isHidden());
        QVERIFY(!bezierButton->isHidden());
        QVERIFY(!brushButton->isHidden());
    }

    void favoriteToolsCanBeAddedRemovedAndPersisted()
    {
        const QString toolId = QString::number(int(Canvas::Tool::Bezier));
        const QString favoriteActionName =
            QStringLiteral("favoriteToolAction_%1").arg(toolId);
        const QString favoriteButtonName =
            QStringLiteral("favoriteToolButton_%1").arg(toolId);

        {
            MainWindow w;
            auto *area = w.findChild<QWidget *>(QStringLiteral("favoriteToolsArea"));
            auto *toggle = w.findChild<QAction *>(favoriteActionName);
            auto *favoriteButton = w.findChild<QToolButton *>(favoriteButtonName);
            QVERIFY(area);
            QVERIFY(toggle);
            QVERIFY(favoriteButton);
            QVERIFY(area->isHidden());
            QVERIFY(favoriteButton->isHidden());
            QVERIFY(!toggle->isChecked());

            toggle->setChecked(true);
            QVERIFY(toggle->isChecked());
            QVERIFY(!area->isHidden());
            QVERIFY(!favoriteButton->isHidden());
        }

        {
            MainWindow restored;
            auto *area = restored.findChild<QWidget *>(QStringLiteral("favoriteToolsArea"));
            auto *toggle = restored.findChild<QAction *>(favoriteActionName);
            auto *favoriteButton = restored.findChild<QToolButton *>(favoriteButtonName);
            QVERIFY(area);
            QVERIFY(toggle);
            QVERIFY(favoriteButton);
            QVERIFY(toggle->isChecked());
            QVERIFY(!area->isHidden());
            QVERIFY(!favoriteButton->isHidden());
            favoriteButton->click();
            QCOMPARE(restored.canvas()->tool(), Canvas::Tool::Bezier);

            toggle->setChecked(false);
            QVERIFY(!toggle->isChecked());
            QVERIFY(area->isHidden());
            QVERIFY(favoriteButton->isHidden());
        }
    }

    void toolsDrawAndUndo_data()
    {
        QTest::addColumn<int>("tool");
        QTest::addColumn<QPoint>("probe");
        QTest::newRow("pincel") << int(Canvas::Tool::Brush) << QPoint(100, 50);
        QTest::newRow("lapis") << int(Canvas::Tool::Pencil) << QPoint(100, 50);
        QTest::newRow("linha") << int(Canvas::Tool::Line) << QPoint(100, 50);
        QTest::newRow("retangulo") << int(Canvas::Tool::Rectangle) << QPoint(100, 50);
        QTest::newRow("balde") << int(Canvas::Tool::Fill) << QPoint(10, 10);
    }

    void toolsDrawAndUndo()
    {
        QFETCH(int, tool);
        QFETCH(QPoint, probe);
        MainWindow w;
        w.document()->reset(QSize(200, 150), Qt::white);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.canvas()->fitToWindow();
        w.canvas()->setTool(Canvas::Tool(tool));
        drag(w.canvas(), {20, 50}, {180, 50});
        QVERIFY(pixel(w, probe.x(), probe.y()).lightness() < 100);
        w.document()->undoStack()->undo();
        QCOMPARE(pixel(w, probe.x(), probe.y()), QColor(Qt::white));
    }

    void builtInBrushPresetUpdatesCanvasSettings()
    {
        MainWindow w;
        auto *presets = w.findChild<QComboBox *>(QStringLiteral("brushPresetCombo"));
        QVERIFY(presets);
        const int airbrushIndex = presets->findText(QStringLiteral("Aerógrafo"));
        QVERIFY(airbrushIndex >= 0);

        presets->setCurrentIndex(airbrushIndex);
        QCOMPARE(w.canvas()->settings().size, qreal(80));
        QCOMPARE(w.canvas()->settings().opacity, qreal(0.35));
        QCOMPARE(w.canvas()->settings().hardness, qreal(0.1));
        QVERIFY(w.canvas()->settings().pressureSize);
        QVERIFY(w.canvas()->settings().antialias);
        QVERIFY(!w.canvas()->settings().mirror);
    }

    void builtInDiamondBrushPresetUpdatesTip()
    {
        MainWindow w;
        auto *presets = w.findChild<QComboBox *>(QStringLiteral("brushPresetCombo"));
        QVERIFY(presets);
        const int diamondIndex = presets->findText(QStringLiteral("Pincel diamante"));
        QVERIFY(diamondIndex >= 0);

        presets->setCurrentIndex(diamondIndex);
        QCOMPARE(static_cast<int>(w.canvas()->settings().tipShape),
                 static_cast<int>(BrushTipShape::Diamond));
        QCOMPARE(w.canvas()->settings().size, qreal(18));
        QCOMPARE(w.canvas()->settings().spacing, qreal(95));
    }

    void brushPanelAndQuickBarSlidersHaveStepButtons()
    {
        MainWindow w;
        auto *sections = w.findChild<QTabWidget *>(QStringLiteral("brushSettingsSections"));
        QVERIFY(sections);
        const auto sliders = sections->findChildren<QSlider *>();
        QVERIFY(sliders.size() > 3);
        for (QSlider *slider : sliders) {
            QVERIFY2(slider->parentWidget()->findChild<QToolButton *>(
                         QStringLiteral("sliderMinus"))
                         || slider->parentWidget()->findChild<QToolButton *>(
                             QStringLiteral("brushSliderMinus")),
                     qPrintable(slider->objectName()));
        }
        auto *bar = w.findChild<QWidget *>(QStringLiteral("brushSliders"));
        QVERIFY(bar);
        QCOMPARE(bar->findChildren<QToolButton *>(QStringLiteral("quickSliderPlus")).size(), 2);
        auto *plus = bar->findChildren<QToolButton *>(QStringLiteral("quickSliderPlus")).first();
        auto *size = bar->findChildren<QSlider *>().first();
        const int before = size->value();
        plus->click();
        QCOMPARE(size->value(), before + 1);
    }

    void presetListShowsBrushSize()
    {
        MainWindow w;
        auto *presets = w.findChild<QComboBox *>(QStringLiteral("brushPresetCombo"));
        QVERIFY(presets);
        const int row = presets->findText(QStringLiteral("Lápis HB"));
        QVERIFY(row >= 0);
        QCOMPARE(presets->itemData(row, Qt::UserRole + 11).toInt(), 5);
    }

    void colorPanelHasPaletteTabAndWheel()
    {
        MainWindow w;
        auto *palette = w.findChild<QToolButton *>(QStringLiteral("colorModePalette"));
        auto *page = w.findChild<QWidget *>(QStringLiteral("colorPalettePage"));
        auto *wheel = w.findChild<QToolButton *>(QStringLiteral("colorWheelToggle"));
        QVERIFY(palette);
        QVERIFY(page);
        QVERIFY(wheel);
        QVERIFY(wheel->isChecked());
        palette->click();
        QVERIFY(!page->isHidden());
        auto *swatch = page->findChild<QToolButton *>(QStringLiteral("paletteSwatch12"));
        QVERIFY(swatch);
        swatch->click();
        QVERIFY(w.canvas()->color() != QColor(Qt::black));
        wheel->click();
        QVERIFY(!wheel->isChecked());
    }

    void layerPanelHasBlendAndToneTabs()
    {
        MainWindow w;
        auto *tabs = w.findChild<QTabWidget *>(QStringLiteral("layerBlendTabs"));
        QVERIFY(tabs);
        QCOMPARE(tabs->count(), 2);
        QCOMPARE(tabs->tabText(1), QStringLiteral("Trama"));
        QVERIFY(tabs->widget(1)->findChild<QPushButton *>(
            QStringLiteral("mangaToneActionButton")));
    }

    void commandPaletteFindsMenuCommandsWithoutAccents()
    {
        MainWindow w;
        w.show();
        auto *action = w.findChild<QAction *>(QStringLiteral("commandPaletteAction"));
        QVERIFY(action);
        action->trigger();
        auto *palette = w.findChild<QDialog *>(QStringLiteral("commandPalette"));
        QVERIFY(palette);
        auto *search = palette->findChild<QLineEdit *>(QStringLiteral("commandPaletteSearch"));
        auto *list = palette->findChild<QListWidget *>(QStringLiteral("commandPaletteList"));
        QVERIFY(search);
        QVERIFY(list);
        search->setText(QStringLiteral("retícula"));
        QVERIFY(list->count() >= 1);
        QVERIFY(list->item(0)->text().contains(QStringLiteral("etícula"), Qt::CaseInsensitive));
        search->setText(QStringLiteral("reticula"));
        QVERIFY(list->item(0)->text().contains(QStringLiteral("etícula"), Qt::CaseInsensitive));
        search->setText(QStringLiteral("zzzzzzzz"));
        QVERIFY(!(list->item(0)->flags() & Qt::ItemIsEnabled));
        palette->close();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    }

    void layerSelectionRowSelectsLayerPixels()
    {
        MainWindow w;
        QImage painted = w.document()->layer(1).image;
        painted.fill(Qt::transparent);
        for (int y = 10; y < 30; ++y)
            for (int x = 20; x < 50; ++x)
                painted.setPixelColor(x, y, QColor(200, 30, 30));
        w.document()->replacePixels(1, painted.rect(), painted, QStringLiteral("teste"));
        w.document()->setActiveIndex(1);
        auto *status = w.findChild<QLabel *>(QStringLiteral("layerSelectionStatus"));
        QVERIFY(status);
        QCOMPARE(status->text(), QStringLiteral("Sem seleção"));

        w.findChild<QToolButton *>(QStringLiteral("layerSelectionReplace"))->click();
        QVERIFY(w.canvas()->hasSelection());
        QCOMPARE(w.canvas()->selectionArea(), QRect(20, 10, 30, 20));
        QVERIFY(status->text().contains(QStringLiteral("30 × 20")));

        w.findChild<QToolButton *>(QStringLiteral("layerSelectionInvert"))->click();
        QVERIFY(w.canvas()->hasSelection());
        QCOMPARE(w.canvas()->selectionArea(), w.document()->rect());
        w.findChild<QToolButton *>(QStringLiteral("layerSelectionSubtract"))->click();
        QVERIFY(w.canvas()->currentSelectionPath().contains(QPointF(5, 5)));
        QVERIFY(!w.canvas()->currentSelectionPath().contains(QPointF(30, 20)));
        w.findChild<QToolButton *>(QStringLiteral("layerSelectionClear"))->click();
        QVERIFY(!w.canvas()->hasSelection());
        QCOMPARE(status->text(), QStringLiteral("Sem seleção"));
    }

    void layerBackgroundRowSwitchesPaper()
    {
        MainWindow w;
        auto *white = w.findChild<QToolButton *>(QStringLiteral("layerBackgroundWhite"));
        auto *clear = w.findChild<QToolButton *>(QStringLiteral("layerBackgroundTransparent"));
        auto *dark = w.findChild<QToolButton *>(QStringLiteral("layerBackgroundDark"));
        QVERIFY(white);
        QVERIFY(clear);
        QVERIFY(dark);
        QVERIFY(white->isChecked());
        QVERIFY(w.document()->layer(0).visible);
        dark->click();
        QVERIFY(!w.document()->layer(0).visible);
        QCOMPARE(w.canvas()->checkerStyle(), 1);
        QVERIFY(dark->isChecked());
        clear->click();
        QCOMPARE(w.canvas()->checkerStyle(), 0);
        white->click();
        QVERIFY(w.document()->layer(0).visible);
        QCOMPARE(QColor::fromRgba(w.document()->layer(0).image.pixel(3, 3)), QColor(Qt::white));
        w.document()->undoStack()->undo();
        QVERIFY(!w.document()->layer(0).visible);
    }

    void layerRowsShowOpacityAndBlendInfo()
    {
        MainWindow w;
        w.document()->setLayerOpacity(1, 0.4);
        auto *list = w.findChild<QListWidget *>(QStringLiteral("layerList"));
        QVERIFY(list);
        QVERIFY(list->item(0)->data(Qt::UserRole + 31).toString().contains(QStringLiteral("40%")));
    }

    void panelSlidersHaveStepButtons()
    {
        MainWindow w;
        auto *slider = w.findChild<QSlider *>(QStringLiteral("groupOpacitySlider"));
        QVERIFY(slider);
        QWidget *holder = slider->parentWidget();
        auto *minus = holder->findChild<QToolButton *>(QStringLiteral("sliderMinus"));
        auto *plus = holder->findChild<QToolButton *>(QStringLiteral("sliderPlus"));
        QVERIFY(minus);
        QVERIFY(plus);
        slider->setValue(50);
        plus->click();
        QCOMPARE(slider->value(), 51);
        minus->click();
        minus->click();
        QCOMPARE(slider->value(), 49);
    }

    void layerBlendListHasCategoryHeaders()
    {
        MainWindow w;
        QComboBox *blend = nullptr;
        for (auto *c : w.findChildren<QComboBox *>())
            if (c->findText(QStringLiteral("Contraste")) >= 0 && c->findText(QStringLiteral("Comparação")) >= 0)
                blend = c;
        QVERIFY(blend);
        const int h = blend->findText(QStringLiteral("Contraste"));
        QVERIFY(!(blend->model()->flags(blend->model()->index(h, 0)) & Qt::ItemIsEnabled));
        QVERIFY(blend->findData(int(QPainter::CompositionMode_SourceOver)) >= 0);
    }

    void brushCategoryColumnDrivesPresetFilter()
    {
        MainWindow w;
        auto *list = w.findChild<QListWidget *>(QStringLiteral("brushCategoryList"));
        auto *categories = w.findChild<QComboBox *>(QStringLiteral("brushPresetCategoryCombo"));
        QVERIFY(list);
        QVERIFY(categories);
        QCOMPARE(list->count(), categories->count());
        QVERIFY(list->count() > 2);
        list->setCurrentRow(2);
        QCOMPARE(categories->currentIndex(), 2);
        categories->setCurrentIndex(1);
        QCOMPARE(list->currentRow(), 1);
    }

    void brushPresetLibraryShowsThumbnailsAndFiltersCategories()
    {
        MainWindow w;
        auto *tabs = w.findChild<QTabWidget *>(QStringLiteral("brushPanelTabs"));
        auto *presetView = w.findChild<QWidget *>(QStringLiteral("brushPresetList"));
        auto *categoryView = w.findChild<QWidget *>(QStringLiteral("brushCategoryList"));
        auto *savePreset = w.findChild<QPushButton *>(QStringLiteral("saveBrushPresetButton"));
        QVERIFY(tabs);
        QVERIFY(presetView);
        QVERIFY(categoryView);
        QVERIFY(savePreset);
        QCOMPARE(tabs->count(), 2);
        auto *presets = w.findChild<QComboBox *>(QStringLiteral("brushPresetCombo"));
        auto *categories = w.findChild<QComboBox *>(QStringLiteral("brushPresetCategoryCombo"));
        QVERIFY(presets);
        QVERIFY(categories);
        QVERIFY(presets->count() >= 6);

        for (int i = 0; i < presets->count(); ++i)
            QVERIFY(!presets->itemIcon(i).isNull());

        const int pixelCategory = categories->findData(QStringLiteral("Pixel"));
        QVERIFY(pixelCategory >= 0);
        categories->setCurrentIndex(pixelCategory);
        QVERIFY(presets->findText(QStringLiteral("Lápis de pixel")) >= 0);
        QVERIFY(presets->count() >= 1);

        categories->setCurrentIndex(categories->findData(QString()));
        QVERIFY(presets->count() >= 6);
    }

    void brushPreviewTracksLiveSettingsAndPrimaryColor()
    {
        MainWindow w;
        auto *preview = w.findChild<QWidget *>(QStringLiteral("brushPreviewWidget"));
        auto *texture = w.findChild<QSlider *>(
            QStringLiteral("brushTextureIntensitySlider"));
        auto *pressureSize = w.findChild<QCheckBox *>(
            QStringLiteral("brushPressureSizeCheck"));
        auto *pressureOpacity = w.findChild<QCheckBox *>(
            QStringLiteral("brushPressureOpacityCheck"));
        auto *pressureCurve = w.findChild<QComboBox *>(
            QStringLiteral("brushPressureCurveCombo"));
        auto *pressureHardness = w.findChild<QCheckBox *>(
            QStringLiteral("brushPressureHardnessCheck"));
        auto *pressureHardnessMinimum = w.findChild<QSlider *>(
            QStringLiteral("brushPressureHardnessMinimumSlider"));
        auto *tiltAffectsShape = w.findChild<QCheckBox *>(
            QStringLiteral("brushTiltAffectsShapeCheck"));
        auto *tiltShapeMinimum = w.findChild<QSlider *>(
            QStringLiteral("brushTiltShapeMinimumSlider"));
        QVERIFY(preview);
        QVERIFY(texture);
        QVERIFY(pressureSize);
        QVERIFY(pressureOpacity);
        QVERIFY(pressureCurve);
        QVERIFY(pressureHardness);
        QVERIFY(pressureHardnessMinimum);
        QVERIFY(tiltAffectsShape);
        QVERIFY(tiltShapeMinimum);
        QCOMPARE(preview->property("previewColor").toString(),
                 QColor(Qt::black).name());
        QCOMPARE(preview->property("previewBrushSize").toDouble(),
                 w.canvas()->settings().size);

        texture->setValue(73);
        QCOMPARE(w.canvas()->settings().textureIntensity, qreal(73));
        QCOMPARE(preview->property("previewTextureIntensity").toDouble(), 73.0);

        pressureSize->setChecked(false);
        pressureOpacity->setChecked(true);
        pressureCurve->setCurrentIndex(
            pressureCurve->findData(int(PressureCurve::Firm)));
        QVERIFY(!preview->property("previewPressureSizeEnabled").toBool());
        QVERIFY(preview->property("previewPressureOpacityEnabled").toBool());
        QCOMPARE(preview->property("previewPressureCurve").toInt(),
                 int(PressureCurve::Firm));

        pressureHardness->setChecked(true);
        pressureHardnessMinimum->setValue(24);
        tiltAffectsShape->setChecked(true);
        tiltShapeMinimum->setValue(46);
        QVERIFY(preview->property("previewPressureHardnessEnabled").toBool());
        QCOMPARE(preview->property("previewPressureHardnessMinimum").toDouble(), 24.0);
        QVERIFY(preview->property("previewTiltAffectsShape").toBool());
        QCOMPARE(preview->property("previewTiltShapeMinimum").toDouble(), 46.0);
        QVERIFY(preview->property("previewSimulatesTilt").toBool());

        auto *rotateStylus = w.findChild<QCheckBox *>(
            QStringLiteral("brushRotateWithStylusCheck"));
        auto *rotateTilt = w.findChild<QCheckBox *>(
            QStringLiteral("brushRotateWithTiltCheck"));
        QVERIFY(rotateStylus);
        QVERIFY(rotateTilt);
        rotateStylus->setChecked(true);
        rotateTilt->setChecked(true);
        QVERIFY(preview->property("previewRotationFollowsStylus").toBool());
        QVERIFY(preview->property("previewRotationFollowsTilt").toBool());

        const QColor selectedColor(QStringLiteral("#c04080"));
        Q_EMIT w.canvas()->colorPicked(selectedColor);
        QCOMPARE(w.canvas()->color(), selectedColor);
        QCOMPARE(preview->property("previewColor").toString(), selectedColor.name());
    }

    void brushPresetSearchFindsByNameWithoutChangingActiveSettings()
    {
        MainWindow w;
        auto *presets = w.findChild<QComboBox *>(QStringLiteral("brushPresetCombo"));
        auto *search = w.findChild<QLineEdit *>(QStringLiteral("brushPresetSearch"));
        QVERIFY(presets);
        QVERIFY(search);

        w.canvas()->settings().size = 37;
        search->setText(QStringLiteral("Aerógrafo"));
        QCOMPARE(presets->count(), 1);
        QCOMPARE(presets->findText(QStringLiteral("Aerógrafo")) >= 0, true);
        QCOMPARE(presets->currentIndex(), -1);
        QCOMPARE(w.canvas()->settings().size, qreal(37));

        search->clear();
        QVERIFY(presets->count() >= 6);
        QCOMPARE(w.canvas()->settings().size, qreal(37));
    }

    void customPresetCanBeUpdatedAndMovedToNewCategory()
    {
        MainWindow w;
        auto *presets = w.findChild<QComboBox *>(QStringLiteral("brushPresetCombo"));
        auto *duplicate = w.findChild<QPushButton *>(
            QStringLiteral("duplicateBrushPresetButton"));
        auto *update = w.findChild<QPushButton *>(
            QStringLiteral("updateBrushPresetButton"));
        auto *move = w.findChild<QPushButton *>(
            QStringLiteral("moveBrushPresetCategoryButton"));
        auto *addCategory = w.findChild<QPushButton *>(
            QStringLiteral("addBrushPresetCategoryButton"));
        auto *assignment = w.findChild<QComboBox *>(
            QStringLiteral("brushPresetAssignmentCategoryCombo"));
        auto *filter = w.findChild<QComboBox *>(
            QStringLiteral("brushPresetCategoryCombo"));
        QVERIFY(presets);
        QVERIFY(duplicate);
        QVERIFY(update);
        QVERIFY(move);
        QVERIFY(addCategory);
        QVERIFY(assignment);
        QVERIFY(filter);

        const QString unique = QStringLiteral("Edit-%1").arg(
            QUuid::createUuid().toString(QUuid::Id128).left(8));
        QTimer::singleShot(0, [unique] {
            for (QWidget *widget : QApplication::topLevelWidgets()) {
                auto *dialog = qobject_cast<QInputDialog *>(widget);
                if (!dialog
                    || dialog->windowTitle() != QStringLiteral("Duplicar predefinição de pincel"))
                    continue;
                dialog->setTextValue(unique);
                dialog->accept();
                return;
            }
        });
        duplicate->click();
        QVERIFY(presets->findText(unique) >= 0);
        QVERIFY(update->isEnabled());

        w.canvas()->settings().size = 73;
        update->click();
        presets->setCurrentIndex(presets->findText(QStringLiteral("Pincel duro")));
        presets->setCurrentIndex(presets->findText(unique));
        QCOMPARE(w.canvas()->settings().size, qreal(73));

        const QString categoryName = QStringLiteral("Grupo-%1").arg(
            QUuid::createUuid().toString(QUuid::Id128).left(6));
        QTimer::singleShot(0, [categoryName] {
            for (QWidget *widget : QApplication::topLevelWidgets()) {
                auto *dialog = qobject_cast<QInputDialog *>(widget);
                if (!dialog || dialog->windowTitle() != QStringLiteral("Criar categoria"))
                    continue;
                dialog->setTextValue(categoryName);
                dialog->accept();
                return;
            }
        });
        addCategory->click();
        const int categoryIndex = assignment->findText(categoryName);
        QVERIFY(categoryIndex >= 0);
        assignment->setCurrentIndex(categoryIndex);
        move->click();

        const int filterIndex = filter->findData(categoryName);
        QVERIFY(filterIndex >= 0);
        filter->setCurrentIndex(filterIndex);
        QCOMPARE(presets->count(), 1);
        QCOMPARE(presets->currentText(), unique);
        QCOMPARE(w.canvas()->settings().size, qreal(73));
    }

    void selectedBrushPresetCanBeDuplicated()
    {
        MainWindow w;
        auto *presets = w.findChild<QComboBox *>(QStringLiteral("brushPresetCombo"));
        auto *duplicate = w.findChild<QPushButton *>(
            QStringLiteral("duplicateBrushPresetButton"));
        auto *categories = w.findChild<QComboBox *>(
            QStringLiteral("brushPresetCategoryCombo"));
        auto *search = w.findChild<QLineEdit *>(
            QStringLiteral("brushPresetSearch"));
        QVERIFY(presets);
        QVERIFY(duplicate);
        QVERIFY(categories);
        QVERIFY(search);
        QVERIFY(duplicate->isEnabled());

        presets->setCurrentIndex(presets->findText(QStringLiteral("Pincel duro")));
        w.canvas()->settings().size = 111;
        search->setText(QStringLiteral("Aerógrafo"));
        QCOMPARE(presets->findText(QStringLiteral("Aerógrafo")) >= 0, true);
        QCOMPARE(presets->currentIndex(), -1);
        presets->setCurrentIndex(presets->findText(QStringLiteral("Aerógrafo")));
        QCOMPARE(w.canvas()->settings().size, qreal(80));
        w.canvas()->settings().size = 111;

        const QString copyName = QStringLiteral("Copia-%1").arg(
            QUuid::createUuid().toString(QUuid::Id128).left(8));
        QTimer::singleShot(0, [copyName] {
            for (QWidget *widget : QApplication::topLevelWidgets()) {
                auto *dialog = qobject_cast<QInputDialog *>(widget);
                if (!dialog
                    || dialog->windowTitle() != QStringLiteral("Duplicar predefinição de pincel"))
                    continue;
                dialog->setTextValue(copyName);
                dialog->accept();
                return;
            }
        });
        duplicate->click();

        const int copyIndex = presets->findText(copyName);
        QVERIFY(copyIndex >= 0);
        QVERIFY(presets->itemData(copyIndex).toBool());
        QCOMPARE(categories->currentData().toString(), QStringLiteral("Efeitos"));
        QCOMPARE(w.canvas()->settings().size, qreal(80));
    }

    void builtInTexturePresetUpdatesCanvasSettings()
    {
        MainWindow w;
        auto *presets = w.findChild<QComboBox *>(
            QStringLiteral("brushPresetCombo"));
        QVERIFY(presets);

        const int textureIndex = presets->findText(QStringLiteral("Textura de tela"));
        QVERIFY(textureIndex >= 0);
        presets->setCurrentIndex(textureIndex);

        QCOMPARE(static_cast<int>(w.canvas()->settings().texturePattern),
                 static_cast<int>(BrushTexturePattern::Canvas));
        QVERIFY(w.canvas()->settings().textureIntensity > 0.0);
        QCOMPARE(w.canvas()->settings().textureScale, qreal(150));
        QCOMPARE(w.canvas()->settings().size, qreal(46));
    }

    void brushScatterControlsUpdateSettings()
    {
        MainWindow w;
        auto *amount = w.findChild<QSlider *>(
            QStringLiteral("brushScatterAmountSlider"));
        auto *count = w.findChild<QSlider *>(
            QStringLiteral("brushScatterCountSlider"));
        QVERIFY(amount);
        QVERIFY(count);
        QCOMPARE(amount->minimum(), 0);
        QCOMPARE(amount->maximum(), 100);
        QCOMPARE(count->minimum(), 1);
        QCOMPARE(count->maximum(), 16);
        QCOMPARE(w.canvas()->settings().scatterAmount, qreal(0));
        QCOMPARE(w.canvas()->settings().scatterCount, 1);

        amount->setValue(72);
        count->setValue(9);
        QCOMPARE(w.canvas()->settings().scatterAmount, qreal(72));
        QCOMPARE(w.canvas()->settings().scatterCount, 9);
    }

    void brushTextureControlsUpdateSettings()
    {
        MainWindow w;
        auto *pattern = w.findChild<QComboBox *>(
            QStringLiteral("brushTexturePatternCombo"));
        auto *intensity = w.findChild<QSlider *>(
            QStringLiteral("brushTextureIntensitySlider"));
        QVERIFY(pattern);
        QVERIFY(intensity);
        QCOMPARE(pattern->currentData().toInt(), int(BrushTexturePattern::None));
        QCOMPARE(intensity->minimum(), 0);
        QCOMPARE(intensity->maximum(), 100);
        QCOMPARE(w.canvas()->settings().textureIntensity, qreal(0));

        pattern->setCurrentIndex(
            pattern->findData(int(BrushTexturePattern::Canvas)));
        intensity->setValue(68);
        QCOMPARE(static_cast<int>(w.canvas()->settings().texturePattern),
                 static_cast<int>(BrushTexturePattern::Canvas));
        QCOMPARE(w.canvas()->settings().textureIntensity, qreal(68));
    }

    void brushTextureScaleControlUpdatesSettings()
    {
        MainWindow w;
        auto *scale = w.findChild<QSlider *>(
            QStringLiteral("brushTextureScaleSlider"));
        QVERIFY(scale);
        QCOMPARE(scale->minimum(), 25);
        QCOMPARE(scale->maximum(), 400);
        QCOMPARE(w.canvas()->settings().textureScale, qreal(100));

        scale->setValue(225);
        QCOMPARE(w.canvas()->settings().textureScale, qreal(225));
    }

    void customBrushTipEditorActionsModifyTheActiveMask()
    {
        MainWindow w;
        auto *editor = w.findChild<QToolButton *>(
            QStringLiteral("editCustomBrushTipButton"));
        QVERIFY(editor);
        QVERIFY(!editor->isEnabled());

        QImage padded(8, 6, QImage::Format_ARGB32);
        padded.fill(Qt::transparent);
        padded.setPixelColor(2, 1, QColor(Qt::white));
        padded.setPixelColor(5, 4, QColor(255, 255, 255, 128));
        w.canvas()->settings().customTip = padded;
        editor->setEnabled(true);

        QAction *crop = editor->menu()->findChild<QAction *>(
            QStringLiteral("cropCustomBrushTipAction"));
        QAction *invert = editor->menu()->findChild<QAction *>(
            QStringLiteral("invertCustomBrushTipAction"));
        QAction *flip = editor->menu()->findChild<QAction *>(
            QStringLiteral("flipHorizontalCustomBrushTipAction"));
        QAction *rotate = editor->menu()->findChild<QAction *>(
            QStringLiteral("rotateCustomBrushTipAction"));
        QVERIFY(crop);
        QVERIFY(invert);
        QVERIFY(flip);
        QVERIFY(rotate);

        crop->trigger();
        QCOMPARE(w.canvas()->settings().customTip.size(), QSize(4, 4));
        QCOMPARE(w.canvas()->settings().customTip.pixelColor(0, 0).alpha(), 255);

        invert->trigger();
        QCOMPARE(w.canvas()->settings().customTip.pixelColor(0, 0).alpha(), 0);
        QCOMPARE(w.canvas()->settings().customTip.pixelColor(3, 3).alpha(), 127);

        const QSize beforeFlip = w.canvas()->settings().customTip.size();
        flip->trigger();
        QCOMPARE(w.canvas()->settings().customTip.size(), beforeFlip);
        rotate->trigger();
        QCOMPARE(w.canvas()->settings().customTip.size(), QSize(4, 4));
    }

    void customBrushTextureControlsAreAvailable()
    {
        MainWindow w;
        auto *load = w.findChild<QPushButton *>(
            QStringLiteral("loadCustomBrushTextureButton"));
        auto *clear = w.findChild<QPushButton *>(
            QStringLiteral("clearCustomBrushTextureButton"));
        auto *pattern = w.findChild<QComboBox *>(
            QStringLiteral("brushTexturePatternCombo"));
        auto *invert = w.findChild<QPushButton *>(
            QStringLiteral("invertCustomBrushTextureButton"));
        QVERIFY(load);
        QVERIFY(clear);
        QVERIFY(pattern);
        QVERIFY(invert);
        QVERIFY(!clear->isEnabled());
        QVERIFY(!invert->isEnabled());
        QVERIFY(pattern->isEnabled());

        QImage texture(2, 1, QImage::Format_Grayscale8);
        texture.scanLine(0)[0] = 0;
        texture.scanLine(0)[1] = 255;
        w.canvas()->settings().customTexture = texture;
        invert->setEnabled(true);
        invert->click();
        QCOMPARE(int(w.canvas()->settings().customTexture.constScanLine(0)[0]), 255);
        QCOMPARE(int(w.canvas()->settings().customTexture.constScanLine(0)[1]), 0);
    }

    void brushDynamicsControlsAreAvailable()
    {
        MainWindow w;
        auto *pressureOpacity = w.findChild<QCheckBox *>(
            QStringLiteral("brushPressureOpacityCheck"));
        auto *followDirection = w.findChild<QCheckBox *>(
            QStringLiteral("brushFollowDirectionCheck"));
        auto *pressureCurve = w.findChild<QComboBox *>(
            QStringLiteral("brushPressureCurveCombo"));
        auto *minimumSize = w.findChild<QSlider *>(
            QStringLiteral("brushPressureSizeMinimumSlider"));
        auto *minimumOpacity = w.findChild<QSlider *>(
            QStringLiteral("brushPressureOpacityMinimumSlider"));
        auto *pressureHardness = w.findChild<QCheckBox *>(
            QStringLiteral("brushPressureHardnessCheck"));
        auto *minimumHardness = w.findChild<QSlider *>(
            QStringLiteral("brushPressureHardnessMinimumSlider"));
        auto *tiltAffectsShape = w.findChild<QCheckBox *>(
            QStringLiteral("brushTiltAffectsShapeCheck"));
        auto *tiltShapeMinimum = w.findChild<QSlider *>(
            QStringLiteral("brushTiltShapeMinimumSlider"));
        auto *rotateStylus = w.findChild<QCheckBox *>(
            QStringLiteral("brushRotateWithStylusCheck"));
        auto *rotateTilt = w.findChild<QCheckBox *>(
            QStringLiteral("brushRotateWithTiltCheck"));
        auto *presets = w.findChild<QComboBox *>(QStringLiteral("brushPresetCombo"));
        QVERIFY(pressureOpacity);
        QVERIFY(followDirection);
        QVERIFY(pressureCurve);
        QVERIFY(minimumSize);
        QVERIFY(minimumOpacity);
        QVERIFY(pressureHardness);
        QVERIFY(minimumHardness);
        QVERIFY(tiltAffectsShape);
        QVERIFY(tiltShapeMinimum);
        QVERIFY(rotateStylus);
        QVERIFY(rotateTilt);
        QVERIFY(presets);
        QVERIFY(!pressureOpacity->isChecked());
        QCOMPARE(minimumSize->value(), 5);
        QCOMPARE(minimumOpacity->value(), 0);
        QVERIFY(!pressureHardness->isChecked());
        QCOMPARE(minimumHardness->value(), 0);
        QVERIFY(!minimumHardness->isEnabled());
        QVERIFY(!tiltAffectsShape->isChecked());
        QCOMPARE(tiltShapeMinimum->value(), 35);
        QVERIFY(!tiltShapeMinimum->isEnabled());
        QVERIFY(minimumSize->isEnabled());
        QVERIFY(!minimumOpacity->isEnabled());
        QVERIFY(!followDirection->isChecked());
        QVERIFY(!rotateStylus->isChecked());
        QVERIFY(!rotateTilt->isChecked());

        pressureOpacity->setChecked(true);
        minimumSize->setValue(61);
        minimumOpacity->setValue(38);
        pressureHardness->setChecked(true);
        minimumHardness->setValue(32);
        tiltAffectsShape->setChecked(true);
        tiltShapeMinimum->setValue(44);
        followDirection->setChecked(true);
        rotateStylus->setChecked(true);
        rotateTilt->setChecked(true);
        pressureCurve->setCurrentIndex(
            pressureCurve->findData(int(PressureCurve::Firm)));
        QVERIFY(w.canvas()->settings().pressureOpacity);
        QCOMPARE(w.canvas()->settings().pressureSizeMinimum, qreal(61));
        QCOMPARE(w.canvas()->settings().pressureOpacityMinimum, qreal(38));
        QVERIFY(w.canvas()->settings().pressureHardness);
        QCOMPARE(w.canvas()->settings().pressureHardnessMinimum, qreal(32));
        QVERIFY(w.canvas()->settings().tiltAffectsShape);
        QCOMPARE(w.canvas()->settings().tiltShapeMinimum, qreal(44));
        QVERIFY(tiltShapeMinimum->isEnabled());
        QVERIFY(minimumOpacity->isEnabled());
        QVERIFY(minimumHardness->isEnabled());
        QVERIFY(w.canvas()->settings().rotationFollowsDirection);
        QVERIFY(w.canvas()->settings().rotationFollowsStylus);
        QVERIFY(w.canvas()->settings().rotationFollowsTilt);
        QCOMPARE(w.canvas()->settings().pressureCurve, PressureCurve::Firm);

        const int hardPreset = presets->findText(QStringLiteral("Pincel duro"));
        QVERIFY(hardPreset >= 0);
        presets->setCurrentIndex(hardPreset);
        QCOMPARE(w.canvas()->settings().pressureCurve, PressureCurve::Linear);
        QCOMPARE(minimumSize->value(), 5);
        QCOMPARE(minimumOpacity->value(), 0);
        QVERIFY(!minimumOpacity->isEnabled());
        QVERIFY(!w.canvas()->settings().pressureHardness);
        QCOMPARE(minimumHardness->value(), 0);
        QVERIFY(!minimumHardness->isEnabled());
        QVERIFY(!w.canvas()->settings().tiltAffectsShape);
        QCOMPARE(tiltShapeMinimum->value(), 35);
        QVERIFY(!tiltShapeMinimum->isEnabled());
        QVERIFY(!w.canvas()->settings().rotationFollowsStylus);
        QVERIFY(!w.canvas()->settings().rotationFollowsTilt);
        QVERIFY(!rotateStylus->isChecked());
        QVERIFY(!rotateTilt->isChecked());
        QCOMPARE(pressureCurve->currentData().toInt(), int(PressureCurve::Linear));
    }

    void bottomDockUsesClearBrushLabelAndAccessibleNames()
    {
        MainWindow window;
        auto *brush = window.findChild<QToolButton *>(
            QStringLiteral("activeBrushButton"));
        auto *eraser = window.findChild<QToolButton *>(
            QStringLiteral("activeEraserButton"));
        auto *size = window.findChild<QSlider *>(
            QStringLiteral("brushSizeSlider"));
        QVERIFY(brush);
        QVERIFY(eraser);
        QVERIFY(size);
        QCOMPARE(brush->text(), QStringLiteral("Pincel"));
        QCOMPARE(brush->accessibleName(), QStringLiteral("Pincel"));
        QCOMPARE(eraser->text(), QStringLiteral("Borracha"));
        QCOMPARE(eraser->accessibleName(), QStringLiteral("Borracha"));

        size->setValue(qMin(size->maximum(), size->value() + 7));
        QCOMPARE(brush->text(), QStringLiteral("Pincel"));
        QVERIFY(size->value() >= 1);
    }

    void brushSizeVariationControlUpdatesAndResetsWithPresets()
    {
        MainWindow w;
        auto *variation = w.findChild<QSlider *>(
            QStringLiteral("brushSizeVariationSlider"));
        auto *presets = w.findChild<QComboBox *>(QStringLiteral("brushPresetCombo"));
        QVERIFY(variation);
        QVERIFY(presets);
        QCOMPARE(variation->value(), 0);
        variation->setValue(65);
        QCOMPARE(w.canvas()->settings().sizeVariation, qreal(65));

        const int hardPreset = presets->findText(QStringLiteral("Pincel duro"));
        QVERIFY(hardPreset >= 0);
        presets->setCurrentIndex(hardPreset);
        QCOMPARE(w.canvas()->settings().sizeVariation, qreal(0));
        QCOMPARE(variation->value(), 0);
    }

    void brushRotationVariationControlUpdatesAndResetsWithPresets()
    {
        MainWindow w;
        auto *variation = w.findChild<QSlider *>(
            QStringLiteral("brushRotationVariationSlider"));
        auto *presets = w.findChild<QComboBox *>(QStringLiteral("brushPresetCombo"));
        QVERIFY(variation);
        QVERIFY(presets);
        QCOMPARE(variation->value(), 0);
        variation->setValue(75);
        QCOMPARE(w.canvas()->settings().rotationVariation, qreal(75));

        const int hardPreset = presets->findText(QStringLiteral("Pincel duro"));
        QVERIFY(hardPreset >= 0);
        presets->setCurrentIndex(hardPreset);
        QCOMPARE(w.canvas()->settings().rotationVariation, qreal(0));
        QCOMPARE(variation->value(), 0);
    }

    void brushTaperControlsUpdateAndResetWithPresets()
    {
        MainWindow w;
        auto *start = w.findChild<QSlider *>(QStringLiteral("brushFadeStartSlider"));
        auto *end = w.findChild<QSlider *>(QStringLiteral("brushFadeEndSlider"));
        auto *presets = w.findChild<QComboBox *>(QStringLiteral("brushPresetCombo"));
        QVERIFY(start);
        QVERIFY(end);
        QVERIFY(presets);
        QCOMPARE(start->value(), 0);
        QCOMPARE(end->value(), 0);

        start->setValue(125);
        end->setValue(225);
        QCOMPARE(w.canvas()->settings().fadeStart, qreal(125));
        QCOMPARE(w.canvas()->settings().fadeEnd, qreal(225));

        const int hardPreset = presets->findText(QStringLiteral("Pincel duro"));
        QVERIFY(hardPreset >= 0);
        presets->setCurrentIndex(hardPreset);
        QCOMPARE(w.canvas()->settings().fadeStart, qreal(0));
        QCOMPARE(w.canvas()->settings().fadeEnd, qreal(0));
        QCOMPARE(start->value(), 0);
        QCOMPARE(end->value(), 0);
    }

    void brushPressureCurvesCanBeEditedAndResetPerPreset()
    {
        MainWindow window;
        auto *sizeCurve = window.findChild<QPushButton *>(
            QStringLiteral("brushPressureSizeCurveButton"));
        auto *opacityCurve = window.findChild<QPushButton *>(
            QStringLiteral("brushPressureOpacityCurveButton"));
        auto *resetSize = window.findChild<QPushButton *>(
            QStringLiteral("brushPressureSizeCurveResetButton"));
        auto *resetOpacity = window.findChild<QPushButton *>(
            QStringLiteral("brushPressureOpacityCurveResetButton"));
        QVERIFY(sizeCurve && opacityCurve && resetSize && resetOpacity);

        QTimer::singleShot(0, &window, [&window] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            QVERIFY(dialog);
            auto *editor = dialog->findChild<CurveEditor *>(
                QStringLiteral("brushPressureSizeCurveEditor"));
            auto *buttons = dialog->findChild<QDialogButtonBox *>();
            QVERIFY(editor && buttons);
            editor->setPoints({QPointF(0, 0), QPointF(128, 48), QPointF(255, 255)});
            buttons->button(QDialogButtonBox::Ok)->click();
        });
        sizeCurve->click();
        QCOMPARE(window.canvas()->brushSettings().pressureSizeCurve.size(), 3);
        QVERIFY(qAbs(window.canvas()->brushSettings().pressureSizeCurve.at(1).y()
                     - 48.0) < 0.001);
        QVERIFY(resetSize->isEnabled());

        QTimer::singleShot(0, &window, [&window] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            QVERIFY(dialog);
            auto *editor = dialog->findChild<CurveEditor *>(
                QStringLiteral("brushPressureOpacityCurveEditor"));
            auto *buttons = dialog->findChild<QDialogButtonBox *>();
            QVERIFY(editor && buttons);
            editor->setPoints({QPointF(0, 0), QPointF(128, 176), QPointF(255, 255)});
            buttons->button(QDialogButtonBox::Ok)->click();
        });
        opacityCurve->click();
        QCOMPARE(window.canvas()->brushSettings().pressureOpacityCurve.size(), 3);
        QVERIFY(qAbs(window.canvas()->brushSettings().pressureOpacityCurve.at(1).y()
                     - 176.0) < 0.001);
        QVERIFY(resetOpacity->isEnabled());

        resetSize->click();
        resetOpacity->click();
        QVERIFY(window.canvas()->brushSettings().pressureSizeCurve.isEmpty());
        QVERIFY(window.canvas()->brushSettings().pressureOpacityCurve.isEmpty());
        QVERIFY(!resetSize->isEnabled());
        QVERIFY(!resetOpacity->isEnabled());
    }

    void colorPanelExposesSwapAndResetControls()
    {
        MainWindow w;
        auto *primary = w.findChild<QPushButton *>(
            QStringLiteral("primaryColorButton"));
        auto *secondary = w.findChild<QPushButton *>(
            QStringLiteral("secondaryColorButton"));
        auto *swap = w.findChild<QToolButton *>(
            QStringLiteral("swapColorsButton"));
        auto *reset = w.findChild<QToolButton *>(
            QStringLiteral("resetColorsButton"));
        QVERIFY(primary);
        QVERIFY(secondary);
        QVERIFY(swap);
        QVERIFY(reset);
        QVERIFY(!swap->toolTip().isEmpty());
        QVERIFY(!reset->toolTip().isEmpty());

        w.canvas()->setColor(QColor("#d02040"));
        w.canvas()->setSecondaryColor(QColor("#2050d0"));
        swap->click();
        QCOMPARE(w.canvas()->color(), QColor("#2050d0"));
        QCOMPARE(w.canvas()->secondaryColor(), QColor("#d02040"));

        w.canvas()->setColor(QColor("#30a060"));
        w.canvas()->setSecondaryColor(QColor("#f0c020"));
        reset->click();
        QCOMPARE(w.canvas()->color(), QColor(Qt::black));
        QCOMPARE(w.canvas()->secondaryColor(), QColor(Qt::white));
    }

    void brushSettingsAreOrganizedIntoScrollableSections()
    {
        MainWindow w;
        auto *sections = w.findChild<QTabWidget *>(
            QStringLiteral("brushSettingsSections"));
        auto *search = w.findChild<QLineEdit *>(
            QStringLiteral("brushPresetSearch"));
        auto *count = w.findChild<QLabel *>(
            QStringLiteral("brushPresetCountLabel"));
        auto *active = w.findChild<QLabel *>(
            QStringLiteral("activeBrushPresetLabel"));
        QVERIFY(sections);
        QVERIFY(search);
        QVERIFY(count);
        QVERIFY(active);
        QCOMPARE(sections->count(), 5);
        QCOMPARE(sections->tabText(0), QStringLiteral("Ponta"));
        QCOMPARE(sections->tabText(1), QStringLiteral("Dinâmica"));
        QCOMPARE(sections->tabText(2), QStringLiteral("Fluxo e tinta"));
        QCOMPARE(sections->tabText(3), QStringLiteral("Textura"));
        QCOMPARE(sections->tabText(4), QStringLiteral("Pressão e estabilização"));
        QVERIFY(search->isClearButtonEnabled());
        QVERIFY(count->text().contains(QStringLiteral("predefinição")));
        QVERIFY(active->text().contains(QStringLiteral("Pincel básico")));

        auto *texture = w.findChild<QSlider *>(
            QStringLiteral("brushTextureIntensitySlider"));
        auto *stabilizer = w.findChild<QSlider *>(
            QStringLiteral("brushStabilizerSlider"));
        QVERIFY(texture);
        QVERIFY(stabilizer);
        sections->setCurrentIndex(3);
        QCOMPARE(texture->value(), qRound(w.canvas()->settings().textureIntensity));
        sections->setCurrentIndex(4);
        QCOMPARE(stabilizer->value(), qRound(w.canvas()->settings().stabilizer * 100.0));

        search->setText(QStringLiteral("este pincel não existe"));
        QCOMPARE(count->text(), QStringLiteral("Nenhum resultado"));
        search->clear();
        QVERIFY(count->text().contains(QStringLiteral("predefinição")));
    }

    void strokeStabilizationExplainsResponseTradeoff()
    {
        MainWindow window;
        auto *quick = window.findChild<QSlider *>(
            QStringLiteral("optionsStabilizer"));
        auto *advanced = window.findChild<QSlider *>(
            QStringLiteral("brushStabilizerSlider"));
        QVERIFY(quick);
        QVERIFY(advanced);
        QVERIFY(quick->toolTip().contains(QStringLiteral("Valores menores")));
        QCOMPARE(quick->toolTip(), advanced->toolTip());

        quick->setValue(5);
        QVERIFY(qFuzzyCompare(window.canvas()->settings().stabilizer, 0.05));
        quick->setValue(65);
        QVERIFY(qFuzzyCompare(window.canvas()->settings().stabilizer, 0.65));
    }

    void brushColorVariationControlsUpdateAndResetWithPresets()
    {
        MainWindow w;
        auto *hue = w.findChild<QSlider *>(
            QStringLiteral("brushHueVariationSlider"));
        auto *saturation = w.findChild<QSlider *>(
            QStringLiteral("brushSaturationVariationSlider"));
        auto *value = w.findChild<QSlider *>(
            QStringLiteral("brushValueVariationSlider"));
        auto *presets = w.findChild<QComboBox *>(
            QStringLiteral("brushPresetCombo"));
        QVERIFY(hue);
        QVERIFY(saturation);
        QVERIFY(value);
        QVERIFY(presets);
        QCOMPARE(hue->value(), 0);
        QCOMPARE(saturation->value(), 0);
        QCOMPARE(value->value(), 0);

        hue->setValue(120);
        saturation->setValue(45);
        value->setValue(30);
        QCOMPARE(w.canvas()->settings().hueVariation, qreal(120));
        QCOMPARE(w.canvas()->settings().saturationVariation, qreal(45));
        QCOMPARE(w.canvas()->settings().valueVariation, qreal(30));

        const int hardPreset = presets->findText(QStringLiteral("Pincel duro"));
        QVERIFY(hardPreset >= 0);
        presets->setCurrentIndex(hardPreset);
        QCOMPARE(hue->value(), 0);
        QCOMPARE(saturation->value(), 0);
        QCOMPARE(value->value(), 0);
        QCOMPARE(w.canvas()->settings().hueVariation, qreal(0));
        QCOMPARE(w.canvas()->settings().saturationVariation, qreal(0));
        QCOMPARE(w.canvas()->settings().valueVariation, qreal(0));
    }

    void brushColorPickupCanSampleVisibleCompositionOnEmptyLayer()
    {
        MainWindow w;
        w.document()->reset(QSize(80, 60), Qt::transparent);
        QImage underlay(80, 60, QImage::Format_ARGB32_Premultiplied);
        underlay.fill(Qt::red);
        w.document()->replacePixels(0, w.document()->rect(), underlay,
                                    QStringLiteral("Cor de baixo"));
        w.document()->setActiveIndex(1);
        auto *pickup = w.findChild<QSlider *>(
            QStringLiteral("brushColorPickupSlider"));
        auto *visibleLayers = w.findChild<QCheckBox *>(
            QStringLiteral("brushColorPickupVisibleLayersCheck"));
        QVERIFY(pickup);
        QVERIFY(visibleLayers);

        BrushSettings &settings = w.canvas()->settings();
        settings.size = 14.0;
        settings.hardness = 1.0;
        settings.opacity = 1.0;
        settings.spacing = 50.0;
        settings.pressureSize = false;
        settings.stabilizer = 0.0;
        settings.colorPickup = 100.0;
        settings.colorPickupVisibleLayers = false;
        w.canvas()->setColor(Qt::green);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.canvas()->fitToWindow();
        visibleLayers->setChecked(true);
        drag(w.canvas(), QPointF(22, 30), QPointF(58, 30));
        const QColor painted = w.document()->layer(1).image.pixelColor(40, 30);
        QVERIFY(painted.red() > 240);
        QVERIFY(painted.green() < 15);
        QVERIFY(painted.blue() < 15);
        QVERIFY(!w.document()->layer(0).image.isNull());
        QCOMPARE(w.document()->layer(0).image.pixelColor(40, 30), QColor(Qt::red));
    }

    void brushColorPickupAndWetMixControlsUpdateAndResetWithPresets()
    {
        MainWindow w;
        auto *pickup = w.findChild<QSlider *>(
            QStringLiteral("brushColorPickupSlider"));
        auto *mix = w.findChild<QSlider *>(
            QStringLiteral("brushWetMixSlider"));
        auto *visibleLayers = w.findChild<QCheckBox *>(
            QStringLiteral("brushColorPickupVisibleLayersCheck"));
        auto *presets = w.findChild<QComboBox *>(
            QStringLiteral("brushPresetCombo"));
        QVERIFY(pickup);
        QVERIFY(mix);
        QVERIFY(visibleLayers);
        QVERIFY(presets);
        QCOMPARE(pickup->value(), 0);
        QCOMPARE(mix->value(), 0);
        QVERIFY(!visibleLayers->isChecked());

        pickup->setValue(65);
        visibleLayers->setChecked(true);
        mix->setValue(42);
        QCOMPARE(w.canvas()->settings().colorPickup, qreal(65));
        QCOMPARE(w.canvas()->settings().wetMix, qreal(42));
        QVERIFY(w.canvas()->settings().colorPickupVisibleLayers);

        const int hardPreset = presets->findText(QStringLiteral("Pincel duro"));
        QVERIFY(hardPreset >= 0);
        presets->setCurrentIndex(hardPreset);
        QCOMPARE(pickup->value(), 0);
        QCOMPARE(mix->value(), 0);
        QCOMPARE(w.canvas()->settings().colorPickup, qreal(0));
        QCOMPARE(w.canvas()->settings().wetMix, qreal(0));
        QVERIFY(!visibleLayers->isChecked());
        QVERIFY(!w.canvas()->settings().colorPickupVisibleLayers);
    }

    void smartShapeToggleControlsCanvasAndPersists()
    {
        MainWindow w;
        auto *smartShapes = w.findChild<QCheckBox *>(
            QStringLiteral("smartShapeEnableCheck"));
        QVERIFY(smartShapes);

        smartShapes->setChecked(false);
        QVERIFY(!w.canvas()->smartShapesEnabled());
        smartShapes->setChecked(true);
        QVERIFY(w.canvas()->smartShapesEnabled());
        smartShapes->setChecked(false);
        QVERIFY(!w.canvas()->smartShapesEnabled());
    }

    void smartShapeCorrectionIsAppliedByTheBrushEngine()
    {
        auto drawStroke = [](bool smartEnabled) {
            MainWindow w;
            w.resize(900, 700);
            w.document()->reset(QSize(160, 100), Qt::transparent);
            auto *toggle = w.findChild<QCheckBox *>(
                QStringLiteral("smartShapeEnableCheck"));
            if (toggle)
                toggle->setChecked(smartEnabled);

            BrushSettings &settings = w.canvas()->settings();
            settings.size = 6.0;
            settings.opacity = 1.0;
            settings.hardness = 1.0;
            settings.spacing = 20.0;
            settings.pressureSize = false;
            settings.antialias = false;
            settings.stabilizer = 0.0;

            w.show();
            (void)QTest::qWaitForWindowExposed(&w);
            w.canvas()->fitToWindow();

            QVector<QPointF> points;
            const int offsets[] = {0, 2, -2, 1, -1, 2, -2, 1, -1, 0,
                                   2, -2, 1, -1, 2, -2, 1, -1, 0, 2,
                                   -2, 1, -1, 2, 0};
            for (int i = 0; i < 25; ++i)
                points.append(QPointF(18.0 + i * 5.0, 50.0 + offsets[i]));

            const QPoint start = w.canvas()->toWidget(points.first()).toPoint();
            QTest::mousePress(w.canvas(), Qt::LeftButton, {}, start);
            for (int i = 1; i < points.size(); ++i) {
                const QPoint position = w.canvas()->toWidget(points.at(i)).toPoint();
                QMouseEvent move(QEvent::MouseMove, position, w.canvas()->mapToGlobal(position),
                                 Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
                QApplication::sendEvent(w.canvas(), &move);
            }
            const QPoint end = w.canvas()->toWidget(points.last()).toPoint();
            QTest::mouseRelease(w.canvas(), Qt::LeftButton, {}, end);
            return w.document()->composite();
        };

        const QImage freehand = drawStroke(false);
        const QImage corrected = drawStroke(true);
        QVERIFY(!freehand.isNull());
        QVERIFY(!corrected.isNull());
        QVERIFY(freehand != corrected);
    }

    void brushStabilizerCorrectionSlidersUpdateAndResetWithPresets()
    {
        MainWindow w;
        auto *constant = w.findChild<QSlider *>(
            QStringLiteral("brushConstantStabilizerSlider"));
        auto *fast = w.findChild<QSlider *>(
            QStringLiteral("brushFastStabilizerSlider"));
        auto *presets = w.findChild<QComboBox *>(
            QStringLiteral("brushPresetCombo"));
        QVERIFY(constant);
        QVERIFY(fast);
        QVERIFY(presets);
        QCOMPARE(constant->value(), 0);
        QCOMPARE(fast->value(), 0);

        constant->setValue(55);
        fast->setValue(80);
        QCOMPARE(w.canvas()->brushSettings().constantStabilizer, qreal(55));
        QCOMPARE(w.canvas()->brushSettings().fastStabilizer, qreal(80));

        const int hardPreset = presets->findText(QStringLiteral("Pincel duro"));
        QVERIFY(hardPreset >= 0);
        presets->setCurrentIndex(hardPreset);
        QCOMPARE(constant->value(), 0);
        QCOMPARE(fast->value(), 0);
        QCOMPARE(w.canvas()->brushSettings().constantStabilizer, qreal(0));
        QCOMPARE(w.canvas()->brushSettings().fastStabilizer, qreal(0));
    }

    void brushPredictionCanBeDisabledForIndividualPresets()
    {
        MainWindow window;
        auto *global = window.findChild<QCheckBox *>(
            QStringLiteral("strokePredictionCheckBox"));
        auto *perBrush = window.findChild<QCheckBox *>(
            QStringLiteral("brushDisableStrokePredictionCheck"));
        auto *presets = window.findChild<QComboBox *>(
            QStringLiteral("brushPresetCombo"));
        QVERIFY(global);
        QVERIFY(perBrush);
        QVERIFY(presets);

        const bool previousGlobalSetting = global->isChecked();
        global->setChecked(true);
        QVERIFY(window.canvas()->strokePredictionEnabledForCurrentBrush());
        QVERIFY(!window.canvas()->brushSettings().disableStrokePrediction);

        perBrush->setChecked(true);
        QVERIFY(window.canvas()->brushSettings().disableStrokePrediction);
        QVERIFY(!window.canvas()->strokePredictionEnabledForCurrentBrush());

        const int hardPreset = presets->findText(QStringLiteral("Pincel duro"));
        QVERIFY(hardPreset >= 0);
        presets->setCurrentIndex(hardPreset);
        QVERIFY(!perBrush->isChecked());
        QVERIFY(window.canvas()->strokePredictionEnabledForCurrentBrush());

        perBrush->setChecked(true);
        QVERIFY(!window.canvas()->strokePredictionEnabledForCurrentBrush());
        global->setChecked(false);
        QVERIFY(!window.canvas()->strokePredictionEnabledForCurrentBrush());
        global->setChecked(true);
        QVERIFY(!window.canvas()->strokePredictionEnabledForCurrentBrush());

        const int basicPreset = presets->findText(QStringLiteral("Pincel básico"));
        QVERIFY(basicPreset >= 0);
        presets->setCurrentIndex(basicPreset);
        QVERIFY(!perBrush->isChecked());
        QVERIFY(window.canvas()->strokePredictionEnabledForCurrentBrush());

        global->setChecked(previousGlobalSetting);
    }

    void selectionCanExpandAndContractFromEditMenu()
    {
        MainWindow w;
        w.resize(900, 700);
        w.document()->reset(QSize(100, 100), Qt::transparent);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.canvas()->fitToWindow();

        w.canvas()->setTool(Canvas::Tool::SelectRect);
        drag(w.canvas(), QPointF(30, 30), QPointF(60, 60));
        QVERIFY(w.canvas()->hasSelection());

        auto *expand = w.findChild<QAction *>(
            QStringLiteral("expandSelection5Action"));
        auto *contract = w.findChild<QAction *>(
            QStringLiteral("contractSelection5Action"));
        QVERIFY(expand);
        QVERIFY(contract);
        const int historyBefore = w.document()->undoStack()->count();
        expand->trigger();
        QCOMPARE(w.document()->undoStack()->count(), historyBefore);

        BrushSettings &settings = w.canvas()->settings();
        settings.size = 2.0;
        settings.opacity = 1.0;
        settings.hardness = 1.0;
        settings.pressureSize = false;
        settings.antialias = false;
        settings.stabilizer = 0.0;
        w.canvas()->setColor(Qt::red);
        w.canvas()->setTool(Canvas::Tool::Brush);
        drag(w.canvas(), QPointF(26, 45), QPointF(26, 45));
        QVERIFY(w.document()->layer(1).image.pixelColor(26, 45).alpha() > 0);
        const int historyAfterPaint = w.document()->undoStack()->count();
        QCOMPARE(historyAfterPaint, historyBefore + 1);

        contract->trigger();
        QCOMPARE(w.document()->undoStack()->count(), historyAfterPaint);
        drag(w.canvas(), QPointF(27, 50), QPointF(27, 50));
        QCOMPARE(w.document()->layer(1).image.pixelColor(27, 50).alpha(), 0);
    }

    void polygonSelectionUsesClickVerticesAndClipsPainting()
    {
        MainWindow w;
        w.resize(900, 700);
        w.document()->reset(QSize(100, 100), Qt::transparent);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.canvas()->fitToWindow();

        auto *polygonSelect = w.findChild<QAction *>(
            QStringLiteral("polygonSelectionToolAction"));
        QVERIFY(polygonSelect);
        polygonSelect->trigger();
        QCOMPARE(w.canvas()->tool(), Canvas::Tool::SelectPolygon);

        for (const QPointF &point : {QPointF(20, 20), QPointF(80, 20), QPointF(50, 80)})
            QTest::mouseClick(w.canvas(), Qt::LeftButton, {},
                              w.canvas()->toWidget(point).toPoint());
        QVERIFY(!w.canvas()->hasSelection());
        QTest::mouseClick(w.canvas(), Qt::RightButton, {},
                          w.canvas()->toWidget(QPointF(50, 80)).toPoint());
        QVERIFY(w.canvas()->hasSelection());

        BrushSettings &settings = w.canvas()->settings();
        settings.size = 2.0;
        settings.opacity = 1.0;
        settings.hardness = 1.0;
        settings.pressureSize = false;
        settings.antialias = false;
        settings.stabilizer = 0.0;
        w.canvas()->setColor(Qt::red);
        w.canvas()->setTool(Canvas::Tool::Brush);
        drag(w.canvas(), QPointF(50, 30), QPointF(50, 30));
        drag(w.canvas(), QPointF(25, 70), QPointF(25, 70));
        QVERIFY(w.document()->activeLayer().image.pixelColor(50, 30).alpha() > 0);
        QCOMPARE(w.document()->activeLayer().image.pixelColor(25, 70).alpha(), 0);
    }

    void magneticLassoSnapsToVisibleEdgesAndClipsPainting()
    {
        MainWindow w;
        w.resize(900, 700);
        w.document()->reset(QSize(100, 100), Qt::transparent);

        QImage art(100, 100, QImage::Format_ARGB32_Premultiplied);
        art.fill(Qt::transparent);
        for (int y = 25; y < 75; ++y) {
            for (int x = 25; x < 75; ++x)
                art.setPixelColor(x, y, Qt::black);
        }
        w.document()->replacePixels(w.document()->activeIndex(), w.document()->rect(),
                                    art, QStringLiteral("Imagem de teste"));

        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.canvas()->fitToWindow();

        auto *magneticSelect = w.findChild<QAction *>(
            QStringLiteral("magneticSelectionToolAction"));
        QVERIFY(magneticSelect);
        magneticSelect->trigger();
        QCOMPARE(w.canvas()->tool(), Canvas::Tool::SelectMagnetic);

        lasso(w.canvas(), {
            QPointF(24, 40), QPointF(24, 30), QPointF(30, 24),
            QPointF(45, 24), QPointF(60, 24), QPointF(75, 24),
            QPointF(75, 40), QPointF(75, 60), QPointF(75, 75),
            QPointF(60, 75), QPointF(45, 75), QPointF(30, 75),
            QPointF(24, 60), QPointF(24, 45)
        });
        QVERIFY(w.canvas()->hasSelection());

        BrushSettings &settings = w.canvas()->settings();
        settings.size = 2.0;
        settings.opacity = 1.0;
        settings.hardness = 1.0;
        settings.pressureSize = false;
        settings.antialias = false;
        settings.stabilizer = 0.0;
        w.canvas()->setTool(Canvas::Tool::Brush);
        w.canvas()->setColor(Qt::red);
        drag(w.canvas(), QPointF(50, 50), QPointF(50, 50));
        drag(w.canvas(), QPointF(10, 10), QPointF(10, 10));

        QVERIFY(pixel(w, 50, 50).red() > 200);
        QCOMPARE(pixel(w, 10, 10), QColor(Qt::transparent));
    }

    void colorSelectionFindsDisconnectedMatchingAreas()
    {
        MainWindow w;
        w.resize(900, 700);
        w.document()->reset(QSize(120, 100), Qt::transparent);

        QImage art(120, 100, QImage::Format_ARGB32_Premultiplied);
        art.fill(Qt::transparent);
        for (int y = 20; y < 40; ++y) {
            for (int x = 10; x < 30; ++x)
                art.setPixelColor(x, y, QColor(220, 30, 30));
            for (int x = 75; x < 95; ++x)
                art.setPixelColor(x, y, QColor(220, 30, 30));
            for (int x = 45; x < 65; ++x)
                art.setPixelColor(x, y, QColor(30, 40, 220));
        }
        w.document()->replacePixels(w.document()->activeIndex(), w.document()->rect(),
                                    art, QStringLiteral("Arte de teste"));

        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.canvas()->fitToWindow();
        w.canvas()->setFillTolerance(0);

        auto *colorSelect = w.findChild<QAction *>(
            QStringLiteral("colorSelectionToolAction"));
        QVERIFY(colorSelect);
        colorSelect->trigger();
        QCOMPARE(w.canvas()->tool(), Canvas::Tool::SelectColor);
        QTest::mouseClick(w.canvas(), Qt::LeftButton, {},
                          w.canvas()->toWidget(QPointF(20, 30)).toPoint());
        QVERIFY(w.canvas()->hasSelection());

        BrushSettings &settings = w.canvas()->settings();
        settings.size = 3.0;
        settings.opacity = 1.0;
        settings.hardness = 1.0;
        settings.pressureSize = false;
        settings.antialias = false;
        settings.stabilizer = 0.0;
        w.canvas()->setTool(Canvas::Tool::Brush);
        w.canvas()->setColor(Qt::green);
        drag(w.canvas(), QPointF(85, 30), QPointF(85, 30));
        drag(w.canvas(), QPointF(55, 30), QPointF(55, 30));

        QVERIFY(pixel(w, 85, 30).green() > 180);
        QCOMPARE(pixel(w, 55, 30), QColor(30, 40, 220));
    }

    void featherSelectionSoftensBrushEdgesAndCanBeReset()
    {
        MainWindow w;
        w.resize(900, 700);
        w.document()->reset(QSize(100, 100), Qt::transparent);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.canvas()->fitToWindow();

        w.canvas()->setTool(Canvas::Tool::SelectRect);
        drag(w.canvas(), QPointF(30, 30), QPointF(60, 60));
        QVERIFY(w.canvas()->hasSelection());

        auto *feather = w.findChild<QAction *>(
            QStringLiteral("featherSelection4Action"));
        auto *removeFeather = w.findChild<QAction *>(
            QStringLiteral("removeSelectionFeatherAction"));
        QVERIFY(feather);
        QVERIFY(removeFeather);
        feather->trigger();

        BrushSettings &settings = w.canvas()->settings();
        settings.size = 2.0;
        settings.opacity = 1.0;
        settings.hardness = 1.0;
        settings.pressureSize = false;
        settings.antialias = false;
        settings.stabilizer = 0.0;
        w.canvas()->setTool(Canvas::Tool::Brush);
        w.canvas()->setColor(Qt::red);
        drag(w.canvas(), QPointF(15, 45), QPointF(65, 45));

        const int insideAlpha = w.document()->activeLayer().image.pixelColor(32, 45).alpha();
        const int featherAlpha = w.document()->activeLayer().image.pixelColor(28, 45).alpha();
        const int outsideAlpha = w.document()->activeLayer().image.pixelColor(17, 45).alpha();
        QVERIFY(insideAlpha > featherAlpha);
        QVERIFY(featherAlpha > 0);
        QCOMPARE(outsideAlpha, 0);

        removeFeather->trigger();
        drag(w.canvas(), QPointF(15, 50), QPointF(65, 50));
        QCOMPARE(w.document()->activeLayer().image.pixelColor(28, 50).alpha(), 0);
        QVERIFY(w.document()->activeLayer().image.pixelColor(32, 50).alpha() > 0);
    }

    void featherSelectionIsAppliedToFiltersAndSurvivesTransform()
    {
        MainWindow w;
        w.resize(900, 700);
        w.document()->reset(QSize(100, 100), Qt::transparent);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.canvas()->fitToWindow();

        w.canvas()->setTool(Canvas::Tool::SelectRect);
        drag(w.canvas(), QPointF(30, 30), QPointF(50, 50));
        QVERIFY(w.canvas()->featherSelection(4));

        QImage filtered(100, 100, QImage::Format_ARGB32_Premultiplied);
        filtered.fill(Qt::green);
        w.canvas()->previewLayer(filtered);
        w.canvas()->applyPreview(QStringLiteral("Filtro com seleção suave"));

        const QColor inside = pixel(w, 40, 40);
        const QColor edge = pixel(w, 28, 40);
        const QColor outside = pixel(w, 17, 40);
        QVERIFY(inside.alpha() > edge.alpha());
        QVERIFY(edge.alpha() > 0);
        QCOMPARE(outside.alpha(), 0);

        w.canvas()->scaleSelection(1.5);
        QVERIFY(w.canvas()->hasSelection());
        BrushSettings &settings = w.canvas()->settings();
        settings.size = 2.0;
        settings.opacity = 1.0;
        settings.hardness = 1.0;
        settings.pressureSize = false;
        settings.antialias = false;
        settings.stabilizer = 0.0;
        w.canvas()->setTool(Canvas::Tool::Brush);
        w.canvas()->setColor(Qt::red);
        drag(w.canvas(), QPointF(15, 40), QPointF(65, 40));

        const int transformedInside = w.document()->activeLayer().image.pixelColor(28, 40).alpha();
        const int transformedEdge = w.document()->activeLayer().image.pixelColor(23, 40).alpha();
        QVERIFY(transformedInside > transformedEdge);
        QVERIFY(transformedEdge > 0);
    }

    void meshTransformDeformsImageAndUndoRestoresPixels()
    {
        MainWindow w;
        w.resize(900, 700);
        w.document()->reset(QSize(100, 100), Qt::transparent);
        QImage source(100, 100, QImage::Format_ARGB32_Premultiplied);
        source.fill(Qt::transparent);
        {
            QPainter painter(&source);
            painter.fillRect(QRect(20, 20, 30, 60), Qt::red);
            painter.fillRect(QRect(50, 20, 30, 60), Qt::blue);
            painter.fillRect(QRect(20, 45, 60, 12), Qt::green);
            painter.fillRect(QRect(45, 20, 10, 60), Qt::yellow);
        }
        w.document()->replacePixels(1, w.document()->rect(), source,
                                    QStringLiteral("Base da malha"));
        const QImage before = w.document()->activeLayer().image;

        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.canvas()->fitToWindow();
        w.canvas()->setTool(Canvas::Tool::Transform);
        QVERIFY(w.canvas()->transforming());

        auto *mesh = w.findChild<QToolButton *>(QStringLiteral("meshTransformButton"));
        QVERIFY(mesh);
        mesh->click();
        QVERIFY(w.canvas()->meshTransformEnabled());

        const QVector<QPointF> pointsBefore = w.canvas()->meshControlPoints();
        QCOMPARE(pointsBefore.size(), 9);
        const QPointF center = pointsBefore.at(4);
        drag(w.canvas(), center, center + QPointF(0, 15));
        const QVector<QPointF> pointsAfter = w.canvas()->meshControlPoints();
        QCOMPARE(pointsAfter.size(), 9);
        QVERIFY(QLineF(pointsBefore.at(4), pointsAfter.at(4)).length() > 5.0);

        QVERIFY(w.canvas()->undoTransform());
        QCOMPARE(w.canvas()->meshControlPoints(), pointsBefore);
        QVERIFY(w.canvas()->redoTransform());
        QCOMPARE(w.canvas()->meshControlPoints(), pointsAfter);

        w.canvas()->commitTransform();
        const QImage after = w.document()->activeLayer().image;
        QVERIFY(after != before);

        w.document()->undoStack()->undo();
        QCOMPARE(w.document()->activeLayer().image, before);
    }

    void transformToolUndoRedoKeepsEachAdjustment()
    {
        MainWindow w;
        w.document()->reset(QSize(100, 100), Qt::transparent);
        QImage source = Document::blankImage(QSize(100, 100));
        {
            QPainter painter(&source);
            painter.fillRect(QRect(15, 30, 40, 20), Qt::black);
            painter.fillRect(QRect(60, 20, 10, 60), Qt::red);
        }
        const int active = w.document()->activeIndex();
        w.document()->replacePixels(active, w.document()->rect(), source,
                                    QStringLiteral("Base da transformação"));
        w.canvas()->setTool(Canvas::Tool::Transform);
        QVERIFY(w.canvas()->transforming());

        w.canvas()->turnTransform(30);
        w.canvas()->turnTransform(30);
        w.canvas()->flipTransform(true);

        auto *undo = w.findChild<QToolButton *>(QStringLiteral("undoTransformButton"));
        auto *redo = w.findChild<QToolButton *>(QStringLiteral("redoTransformButton"));
        QVERIFY(undo);
        QVERIFY(redo);

        undo->click(); // desfaz apenas o espelhamento
        QVERIFY(w.canvas()->transforming());
        undo->click(); // desfaz apenas a segunda rotação
        QVERIFY(w.canvas()->transforming());
        redo->click(); // refaz a segunda rotação
        QVERIFY(w.canvas()->transforming());
        undo->click(); // volta a uma única rotação
        QVERIFY(w.canvas()->transforming());

        w.canvas()->commitTransform();
        const QImage actual = w.document()->activeLayer().image;

        MainWindow expected;
        expected.document()->reset(QSize(100, 100), Qt::transparent);
        const int expectedActive = expected.document()->activeIndex();
        expected.document()->replacePixels(expectedActive, expected.document()->rect(), source,
                                           QStringLiteral("Base esperada"));
        expected.canvas()->setTool(Canvas::Tool::Transform);
        expected.canvas()->turnTransform(30);
        expected.canvas()->commitTransform();
        QCOMPARE(actual, expected.document()->activeLayer().image);
    }

    void transformCursorChangesForMoveRotateScaleAndMesh()
    {
        MainWindow w;
        const QSize pageSize(120, 100);
        w.document()->reset(pageSize, Qt::transparent);
        QImage pixels = Document::blankImage(pageSize);
        {
            QPainter painter(&pixels);
            painter.fillRect(QRect(30, 25, 50, 40), Qt::blue);
        }
        w.document()->replacePixels(w.document()->activeIndex(), w.document()->rect(),
                                    pixels, QStringLiteral("Preparar cursor de transformação"));

        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        Canvas *canvas = w.canvas();
        canvas->fitToWindow();
        canvas->setTool(Canvas::Tool::Transform);
        QVERIFY(canvas->transforming());

        auto hoverImagePoint = [canvas](const QPointF &imagePoint) {
            const QPoint position = canvas->toWidget(imagePoint).toPoint();
            QMouseEvent event(QEvent::MouseMove, position, canvas->mapToGlobal(position),
                              Qt::NoButton, Qt::NoButton, Qt::NoModifier);
            QApplication::sendEvent(canvas, &event);
        };

        hoverImagePoint(QPointF(50, 45));
        QCOMPARE(canvas->cursor().shape(), Qt::SizeAllCursor);

        hoverImagePoint(QPointF(30, 25));
        QCOMPARE(canvas->cursor().shape(), Qt::SizeFDiagCursor);

        hoverImagePoint(QPointF(5, 5));
        QVERIFY(!canvas->cursor().pixmap().isNull());

        canvas->turnTransform(45.0);
        QTransform rotatedTransform;
        rotatedTransform.translate(55.0, 45.0);
        rotatedTransform.rotate(45.0);
        rotatedTransform.translate(-25.0, -20.0);
        hoverImagePoint(rotatedTransform.map(QPointF(0.0, 0.0)));
        QCOMPARE(canvas->cursor().shape(), Qt::SizeVerCursor);

        QVERIFY(canvas->enableMeshTransform());
        const QVector<QPointF> meshPoints = canvas->meshControlPoints();
        QCOMPARE(meshPoints.size(), 9);
        hoverImagePoint(meshPoints.at(4));
        QCOMPARE(canvas->cursor().shape(), Qt::SizeAllCursor);

        hoverImagePoint(QPointF(5, 5));
        QCOMPARE(canvas->cursor().shape(), Qt::CrossCursor);
    }

    void polygonAndStarToolsRenderWithAdjustableSidesAndUndo()
    {
        MainWindow w;
        w.resize(900, 700);
        w.document()->reset(QSize(100, 100), Qt::transparent);
        w.canvas()->settings().size = 2.0;
        w.canvas()->settings().opacity = 1.0;
        w.canvas()->setColor(Qt::blue);
        w.canvas()->setFillShapes(true);

        auto *polygonAction = w.findChild<QAction *>(
            QStringLiteral("polygonToolAction"));
        auto *starAction = w.findChild<QAction *>(
            QStringLiteral("starToolAction"));
        auto *sides = w.findChild<QSlider *>(
            QStringLiteral("shapeSidesSlider"));
        QVERIFY(polygonAction);
        QVERIFY(starAction);
        QVERIFY(sides);
        QCOMPARE(sides->minimum(), 3);
        QCOMPARE(sides->maximum(), 12);
        QCOMPARE(sides->value(), 5);
        QCOMPARE(w.canvas()->shapeSides(), 5);

        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.canvas()->fitToWindow();

        const int initialUndoCount = w.document()->undoStack()->count();
        polygonAction->trigger();
        QCOMPARE(w.canvas()->tool(), Canvas::Tool::Polygon);
        drag(w.canvas(), QPointF(20, 20), QPointF(80, 80));
        const QImage polygon = w.document()->layer(1).image;
        QVERIFY(polygon != QImage());
        int polygonPixels = 0;
        for (int y = 0; y < polygon.height(); ++y) {
            for (int x = 0; x < polygon.width(); ++x)
                polygonPixels += polygon.pixelColor(x, y).alpha() > 0;
        }
        QVERIFY(polygonPixels > 1200);
        QCOMPARE(w.document()->undoStack()->count(), initialUndoCount + 1);

        w.document()->undoStack()->undo();
        starAction->trigger();
        QCOMPARE(w.canvas()->tool(), Canvas::Tool::Star);
        drag(w.canvas(), QPointF(20, 20), QPointF(80, 80));
        const QImage star = w.document()->layer(1).image;
        QVERIFY(star != QImage());
        QVERIFY(star != polygon);
        int starPixels = 0;
        for (int y = 0; y < star.height(); ++y) {
            for (int x = 0; x < star.width(); ++x)
                starPixels += star.pixelColor(x, y).alpha() > 0;
        }
        QVERIFY(starPixels > 500);

        sides->setValue(7);
        QCOMPARE(w.canvas()->shapeSides(), 7);
    }

    void rotatedRectangleUsesThreePointsAndOneUndoOperation()
    {
        MainWindow w;
        w.resize(900, 700);
        w.document()->reset(QSize(120, 120), Qt::transparent);
        w.canvas()->settings().size = 2.0;
        w.canvas()->settings().opacity = 1.0;
        w.canvas()->setColor(Qt::blue);
        w.canvas()->setFillShapes(true);

        QAction *action = w.findChild<QAction *>(
            QStringLiteral("rotatedRectangleToolAction"));
        QVERIFY(action);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.canvas()->fitToWindow();
        action->trigger();
        QCOMPARE(w.canvas()->tool(), Canvas::Tool::RotatedRectangle);

        const QImage before = w.document()->composite();
        const int undoBefore = w.document()->undoStack()->count();
        drag(w.canvas(), QPointF(20, 20), QPointF(80, 50));
        QVERIFY(w.canvas()->busy());
        QCOMPARE(w.document()->composite(), before);
        QCOMPARE(w.document()->undoStack()->count(), undoBefore);

        const QPoint thirdPoint = w.canvas()->toWidget(QPointF(35, 70)).toPoint();
        QTest::mouseClick(w.canvas(), Qt::LeftButton, Qt::NoModifier, thirdPoint);
        QVERIFY(!w.canvas()->busy());
        QCOMPARE(w.document()->undoStack()->count(), undoBefore + 1);
        QVERIFY(w.document()->composite().pixelColor(42, 52).blue() > 100);

        w.document()->undoStack()->undo();
        QCOMPARE(w.document()->composite(), before);
    }

    void rotatedRectangleEscapeCancelsTheIncompleteShape()
    {
        MainWindow w;
        w.resize(900, 700);
        w.document()->reset(QSize(120, 120), Qt::transparent);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.canvas()->fitToWindow();
        w.canvas()->setTool(Canvas::Tool::RotatedRectangle);

        const QImage before = w.document()->composite();
        const int undoBefore = w.document()->undoStack()->count();
        drag(w.canvas(), QPointF(20, 20), QPointF(80, 50));
        QVERIFY(w.canvas()->busy());
        QTest::keyClick(w.canvas(), Qt::Key_Escape);
        QVERIFY(!w.canvas()->busy());
        QCOMPARE(w.document()->composite(), before);
        QCOMPARE(w.document()->undoStack()->count(), undoBefore);
    }

    void bezierToolDrawsWithBrushSettingsAndUndoesAsOneOperation()
    {
        MainWindow w;
        w.resize(900, 700);
        w.document()->reset(QSize(180, 120), Qt::transparent);
        BrushSettings &brush = w.canvas()->settings();
        brush.size = 8.0;
        brush.opacity = 1.0;
        brush.hardness = 1.0;
        brush.stabilizer = 0.0;
        brush.pressureSize = false;
        brush.pressureOpacity = false;
        w.canvas()->setColor(Qt::blue);

        QAction *action = w.findChild<QAction *>(QStringLiteral("bezierToolAction"));
        QVERIFY(action);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.canvas()->fitToWindow();
        action->trigger();
        QCOMPARE(w.canvas()->tool(), Canvas::Tool::Bezier);

        const QImage before = w.document()->composite();
        const int undoBefore = w.document()->undoStack()->count();
        auto addNode = [&w](const QPointF &anchor, const QPointF &handle) {
            const QPoint start = w.canvas()->toWidget(anchor).toPoint();
            const QPoint end = w.canvas()->toWidget(anchor + handle).toPoint();
            QTest::mousePress(w.canvas(), Qt::LeftButton, Qt::NoModifier, start);
            if (handle != QPointF()) {
                QMouseEvent move(QEvent::MouseMove, end, w.canvas()->mapToGlobal(end),
                                 Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
                QApplication::sendEvent(w.canvas(), &move);
            }
            QTest::mouseRelease(w.canvas(), Qt::LeftButton, Qt::NoModifier, end);
        };

        addNode(QPointF(20, 80), QPointF(30, -40));
        addNode(QPointF(150, 80), QPointF(10, 40));
        // Um nó e sua alça devem continuar editáveis antes da aplicação.
        drag(w.canvas(), QPointF(20, 80), QPointF(28, 72));
        drag(w.canvas(), QPointF(58, 32), QPointF(48, 22));
        QCOMPARE(w.document()->composite(), before); // prévia não altera os pixels
        QVERIFY(w.canvas()->busy());

        QTest::keyClick(w.canvas(), Qt::Key_Return);
        QVERIFY(!w.canvas()->busy());
        QCOMPARE(w.document()->undoStack()->count(), undoBefore + 1);
        QVERIFY(w.document()->composite().pixelColor(92, 42).blue() > 100);

        w.document()->undoStack()->undo();
        QCOMPARE(w.document()->composite(), before);
    }

    void bezierToolEscapeCancelsWithoutChangingTheDocument()
    {
        MainWindow w;
        w.document()->reset(QSize(100, 80), Qt::transparent);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.canvas()->fitToWindow();
        w.canvas()->setTool(Canvas::Tool::Bezier);
        const QImage before = w.document()->composite();
        const int undoBefore = w.document()->undoStack()->count();
        const QPoint point = w.canvas()->toWidget(QPointF(25, 30)).toPoint();
        QTest::mouseClick(w.canvas(), Qt::LeftButton, Qt::NoModifier, point);
        QVERIFY(w.canvas()->busy());
        QTest::keyClick(w.canvas(), Qt::Key_Escape);
        QVERIFY(!w.canvas()->busy());
        QCOMPARE(w.document()->composite(), before);
        QCOMPARE(w.document()->undoStack()->count(), undoBefore);
    }

    void oilPaintFilterIsAvailableAndAppliesItsSettings()
    {
        MainWindow w;
        w.document()->reset(QSize(9, 9), Qt::transparent);
        QImage source(9, 9, QImage::Format_ARGB32_Premultiplied);
        source.fill(Qt::blue);
        source.setPixelColor(4, 4, Qt::red);
        w.document()->replacePixels(1, w.document()->rect(), source,
                                    QStringLiteral("Base do filtro"));

        QAction *oilPaint = w.findChild<QAction *>(
            QStringLiteral("oilPaintFilterAction"));
        QVERIFY(oilPaint);
        QTimer::singleShot(0, [] {
            for (QWidget *widget : QApplication::topLevelWidgets()) {
                auto *dialog = qobject_cast<QDialog *>(widget);
                if (!dialog || dialog->windowTitle() != QStringLiteral("Pintura a óleo"))
                    continue;
                auto *radius = dialog->findChild<QSlider *>(
                    QStringLiteral("oilPaintRadiusSlider"));
                auto *levels = dialog->findChild<QSlider *>(
                    QStringLiteral("oilPaintLevelsSlider"));
                auto *buttons = dialog->findChild<QDialogButtonBox *>();
                if (radius && levels && buttons) {
                    radius->setValue(1);
                    levels->setValue(8);
                    buttons->button(QDialogButtonBox::Ok)->click();
                }
                return;
            }
        });
        const QImage before = w.document()->layer(1).image;
        oilPaint->trigger();
        const QImage after = w.document()->layer(1).image;
        QVERIFY(after != before);
        QCOMPARE(after.pixelColor(4, 4), QColor(Qt::blue));
    }

    void soloLayerButtonTogglesTemporaryIsolation()
    {
        MainWindow w;
        auto *solo = w.findChild<QToolButton *>(
            QStringLiteral("soloLayerButton"));
        QVERIFY(solo);
        QVERIFY(!solo->isChecked());
        QVERIFY(!w.document()->soloMode());

        solo->click();
        QVERIFY(solo->isChecked());
        QVERIFY(w.document()->soloMode());

        solo->click();
        QVERIFY(!solo->isChecked());
        QVERIFY(!w.document()->soloMode());
    }

    void brushStabilizerIsPerBrushAndPresetCompatible()
    {
        MainWindow w;
        auto *stabilizer = w.findChild<QSlider *>(
            QStringLiteral("brushStabilizerSlider"));
        QVERIFY(stabilizer);
        QCOMPARE(stabilizer->value(), 35); // Pincel básico: suavização moderada
        stabilizer->setValue(72);
        QCOMPARE(w.canvas()->brushSettings().stabilizer, qreal(0.72));

        w.canvas()->setTool(Canvas::Tool::Eraser);
        QCOMPARE(stabilizer->value(), 20);
        QCOMPARE(w.canvas()->settings().stabilizer, qreal(0.2));
        stabilizer->setValue(35);
        QCOMPARE(w.canvas()->settings().stabilizer, qreal(0.35));

        w.canvas()->setTool(Canvas::Tool::Brush);
        QCOMPARE(stabilizer->value(), 72);
        QCOMPARE(w.canvas()->brushSettings().stabilizer, qreal(0.72));
    }

    void customBrushTipControlsAreAvailable()
    {
        MainWindow w;
        auto *load = w.findChild<QPushButton *>(QStringLiteral("loadCustomBrushTipButton"));
        auto *clear = w.findChild<QPushButton *>(QStringLiteral("clearCustomBrushTipButton"));
        auto *shape = w.findChild<QComboBox *>(QStringLiteral("brushTipShapeCombo"));
        QVERIFY(load);
        QVERIFY(clear);
        QVERIFY(shape);
        QVERIFY(shape->isEnabled());
        QVERIFY(!clear->isEnabled());
    }

    void eraserRemovesAndMoveShifts()
    {
        MainWindow w;
        w.document()->reset(QSize(200, 150), Qt::white);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.canvas()->fitToWindow();
        drag(w.canvas(), {20, 50}, {180, 50});

        w.canvas()->setTool(Canvas::Tool::Move);
        drag(w.canvas(), {100, 50}, {100, 90});
        QCOMPARE(pixel(w, 100, 50), QColor(Qt::white));
        QVERIFY(pixel(w, 100, 90).lightness() < 100);

        w.canvas()->setTool(Canvas::Tool::Eraser);
        drag(w.canvas(), {20, 90}, {180, 90});
        QCOMPARE(pixel(w, 100, 90), QColor(Qt::white));
    }

    void rectangularSelectionMovesPixelsAndUndo()
    {
        MainWindow w;
        w.document()->reset(QSize(200, 150), Qt::white);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.canvas()->fitToWindow();
        w.canvas()->settings().size = 14;
        w.canvas()->setStabilizer(0.0);

        drag(w.canvas(), {20, 50}, {180, 50});
        w.canvas()->setTool(Canvas::Tool::SelectRect);
        drag(w.canvas(), {80, 40}, {120, 60});
        w.canvas()->setTool(Canvas::Tool::Move);
        drag(w.canvas(), {100, 50}, {140, 80});

        QCOMPARE(pixel(w, 100, 50), QColor(Qt::white));
        QVERIFY(pixel(w, 140, 80).lightness() < 100);

        w.document()->undoStack()->undo();
        QVERIFY(pixel(w, 100, 50).lightness() < 100);
        QCOMPARE(pixel(w, 140, 80), QColor(Qt::white));

        w.document()->undoStack()->redo();
        QCOMPARE(pixel(w, 100, 50), QColor(Qt::white));
        QVERIFY(pixel(w, 140, 80).lightness() < 100);
    }

    void drawingIsClippedToSelectionAndCanBeDeselected()
    {
        MainWindow w;
        w.document()->reset(QSize(200, 150), Qt::white);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.canvas()->fitToWindow();
        w.canvas()->settings().size = 12;
        w.canvas()->setStabilizer(0.0);

        w.canvas()->setTool(Canvas::Tool::SelectRect);
        drag(w.canvas(), {80, 40}, {120, 60});
        w.canvas()->setTool(Canvas::Tool::Brush);
        drag(w.canvas(), {20, 50}, {180, 50});

        QCOMPARE(pixel(w, 50, 50), QColor(Qt::white));
        QVERIFY(pixel(w, 100, 50).lightness() < 100);
        QCOMPARE(pixel(w, 150, 50), QColor(Qt::white));

        w.canvas()->clearSelection();
        drag(w.canvas(), {20, 80}, {180, 80});
        QVERIFY(pixel(w, 50, 80).lightness() < 100);
        QVERIFY(pixel(w, 150, 80).lightness() < 100);
    }

    void cropToSelectionResizesCanvasAndUndoRestoresIt()
    {
        MainWindow w;
        w.document()->reset(QSize(200, 150), Qt::white);
        QImage pixels = Document::blankImage(QSize(200, 150));
        pixels.setPixelColor(40, 40, Qt::red);
        w.document()->replacePixels(1, w.document()->rect(), pixels, QStringLiteral("Pixel de teste"));

        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.canvas()->fitToWindow();
        const QPoint widgetStart = w.canvas()->toWidget(QPointF(20, 30)).toPoint();
        const QPoint widgetEnd = w.canvas()->toWidget(QPointF(60, 70)).toPoint();
        const QPointF start = w.canvas()->toImage(widgetStart);
        const QPointF end = w.canvas()->toImage(widgetEnd);
        const QRect expectedArea = QRectF(start, end).normalized().toAlignedRect();
        w.canvas()->setTool(Canvas::Tool::SelectRect);
        drag(w.canvas(), {20, 30}, {60, 70});

        QVERIFY(w.canvas()->cropToSelection());
        QCOMPARE(w.document()->size(), expectedArea.size());
        QCOMPARE(pixel(w, 40 - expectedArea.x(), 40 - expectedArea.y()), QColor(Qt::red));

        w.document()->undoStack()->undo();
        QCOMPARE(w.document()->size(), QSize(200, 150));
        QCOMPARE(pixel(w, 40, 40), QColor(Qt::red));

        w.document()->undoStack()->redo();
        QCOMPARE(w.document()->size(), expectedArea.size());
        QCOMPARE(pixel(w, 40 - expectedArea.x(), 40 - expectedArea.y()), QColor(Qt::red));
    }

    void trimCanvasDialogAppliesNumericPositionAndDimensions()
    {
        MainWindow w;
        w.document()->reset(QSize(10, 8), Qt::transparent);
        QImage pixels = Document::blankImage(QSize(10, 8));
        pixels.setPixelColor(3, 3, Qt::blue);
        w.document()->replacePixels(1, w.document()->rect(), pixels,
                                    QStringLiteral("Pixel para corte"));

        QAction *trim = w.findChild<QAction *>(QStringLiteral("trimCanvasAction"));
        QVERIFY(trim);

        QTimer::singleShot(0, [] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            QVERIFY(dialog);
            auto *x = dialog->findChild<QSpinBox *>(QStringLiteral("trimPositionXSpinBox"));
            auto *y = dialog->findChild<QSpinBox *>(QStringLiteral("trimPositionYSpinBox"));
            auto *width = dialog->findChild<QSpinBox *>(QStringLiteral("trimWidthSpinBox"));
            auto *height = dialog->findChild<QSpinBox *>(QStringLiteral("trimHeightSpinBox"));
            auto *angle = dialog->findChild<QDoubleSpinBox *>(QStringLiteral("trimAngleSpinBox"));
            auto *buttons = dialog->findChild<QDialogButtonBox *>();
            QVERIFY(x);
            QVERIFY(y);
            QVERIFY(width);
            QVERIFY(height);
            QVERIFY(angle);
            QVERIFY(buttons);
            x->setValue(-2);
            y->setValue(-1);
            width->setValue(14);
            height->setValue(10);
            angle->setValue(0.0);
            buttons->button(QDialogButtonBox::Ok)->click();
        });

        trim->trigger();
        QCOMPARE(w.document()->size(), QSize(14, 10));
        QCOMPARE(pixel(w, 5, 4), QColor(Qt::blue));
        QCOMPARE(pixel(w, 0, 0).alpha(), 0);
        w.document()->undoStack()->undo();
        QCOMPARE(w.document()->size(), QSize(10, 8));
        QCOMPARE(pixel(w, 3, 3), QColor(Qt::blue));
    }

    void copyWithoutSelectionUsesDrawnContentBounds()
    {
        MainWindow w;
        const QSize pageSize(40, 30);
        w.document()->reset(pageSize, Qt::transparent);
        QVERIFY(w.canvas()->copySelection().isNull());

        QImage pixels = Document::blankImage(pageSize);
        pixels.setPixelColor(9, 7, QColor(20, 80, 160, 255));
        pixels.setPixelColor(13, 11, QColor(220, 90, 30, 128));
        // Cor RGB sem alfa não deve ampliar os limites da cópia.
        pixels.setPixelColor(4, 4, QColor(255, 0, 0, 0));
        w.document()->replacePixels(w.document()->activeIndex(), w.document()->rect(),
                                    pixels, QStringLiteral("Preparar cópia"));

        const QImage copied = w.canvas()->copySelection();
        QCOMPARE(copied.size(), QSize(5, 5));
        QCOMPARE(copied.pixelColor(0, 0), QColor(20, 80, 160, 255));
        QCOMPARE(copied.pixelColor(4, 4), pixels.pixelColor(13, 11));
        QCOMPARE(copied.pixelColor(1, 1).alpha(), 0);

        w.canvas()->selectAll();
        const QImage selectedCopy = w.canvas()->copySelection();
        QCOMPARE(selectedCopy.size(), pageSize);
        QCOMPARE(selectedCopy.pixelColor(9, 7), QColor(20, 80, 160, 255));
    }

    void freehandLassoMovePreservesPixelsOutsidePolygon()
    {
        MainWindow w;
        w.document()->reset(QSize(200, 150), Qt::white);
        QImage patch = Document::blankImage(QSize(20, 20));
        patch.fill(Qt::black);
        w.document()->replacePixels(1, QRect(30, 30, 20, 20), patch,
                                    QStringLiteral("Preparar teste"));

        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.canvas()->fitToWindow();
        w.canvas()->setTool(Canvas::Tool::SelectFree);
        lasso(w.canvas(), {{30, 30}, {50, 30}, {30, 50}, {30, 30}});

        w.canvas()->setTool(Canvas::Tool::Move);
        drag(w.canvas(), {34, 32}, {54, 32});
        QCOMPARE(pixel(w, 34, 32), QColor(Qt::white));
        QVERIFY(pixel(w, 54, 32).lightness() < 100);
        QCOMPARE(pixel(w, 47, 47), QColor(Qt::black));

        w.document()->undoStack()->undo();
        QCOMPARE(pixel(w, 34, 32), QColor(Qt::black));
        QCOMPARE(pixel(w, 54, 32), QColor(Qt::white));
        QCOMPARE(pixel(w, 47, 47), QColor(Qt::black));

        w.document()->undoStack()->redo();
        QCOMPARE(pixel(w, 34, 32), QColor(Qt::white));
        QVERIFY(pixel(w, 54, 32).lightness() < 100);
        QCOMPARE(pixel(w, 47, 47), QColor(Qt::black));
    }

    void freehandLassoDeletionPreservesPixelsOutsidePolygon()
    {
        MainWindow w;
        w.document()->reset(QSize(200, 150), Qt::white);
        QImage patch = Document::blankImage(QSize(20, 20));
        patch.fill(Qt::black);
        w.document()->replacePixels(1, QRect(30, 30, 20, 20), patch, QStringLiteral("Preparar teste"));

        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.canvas()->fitToWindow();
        w.canvas()->setTool(Canvas::Tool::SelectFree);
        lasso(w.canvas(), {{30, 30}, {50, 30}, {30, 50}, {30, 30}});

        w.canvas()->deleteSelection();
        QCOMPARE(pixel(w, 34, 34), QColor(Qt::white));
        QCOMPARE(pixel(w, 47, 47), QColor(Qt::black));

        w.document()->undoStack()->undo();
        QCOMPARE(pixel(w, 34, 34), QColor(Qt::black));
        QCOMPARE(pixel(w, 47, 47), QColor(Qt::black));
        w.document()->undoStack()->redo();
        QCOMPARE(pixel(w, 34, 34), QColor(Qt::white));
        QCOMPARE(pixel(w, 47, 47), QColor(Qt::black));
    }

    void textToolInsertsUndoableMultilineText()
    {
        MainWindow w;
        w.document()->reset(QSize(200, 150), Qt::white);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.canvas()->fitToWindow();

        QSignalSpy textRequests(w.canvas(), &Canvas::textRequested);
        QTimer::singleShot(0, [] {
            for (QWidget *widget : QApplication::topLevelWidgets()) {
                auto *dialog = qobject_cast<QDialog *>(widget);
                if (!dialog || dialog->windowTitle() != QStringLiteral("Inserir texto"))
                    continue;
                auto *editor = dialog->findChild<QTextEdit *>();
                auto *buttons = dialog->findChild<QDialogButtonBox *>();
                if (editor && buttons) {
                    editor->setPlainText(QStringLiteral("ArisPaint\nTexto"));
                    buttons->button(QDialogButtonBox::Ok)->click();
                }
                return;
            }
        });

        w.canvas()->setTool(Canvas::Tool::Text);
        const QPoint click = w.canvas()->toWidget(QPointF(40, 40)).toPoint();
        QTest::mouseClick(w.canvas(), Qt::LeftButton, {}, click);
        QCOMPARE(textRequests.count(), 1);

        const QPoint position = qvariant_cast<QPoint>(textRequests.takeFirst().at(0));
        QVERIFY(w.document()->rect().contains(position));

        const QImage afterInsert = w.document()->composite();
        int changedPixels = 0;
        for (int y = 35; y < 100; ++y) {
            for (int x = 35; x < 150; ++x) {
                if (afterInsert.pixelColor(x, y).lightness() < 220)
                    ++changedPixels;
            }
        }
        QVERIFY(changedPixels > 10);

        w.document()->undoStack()->undo();
        const QImage afterUndo = w.document()->composite();
        int remainingPixels = 0;
        for (int y = 35; y < 100; ++y) {
            for (int x = 35; x < 150; ++x) {
                if (afterUndo.pixelColor(x, y).lightness() < 220)
                    ++remainingPixels;
            }
        }
        QCOMPARE(remainingPixels, 0);

        w.document()->undoStack()->redo();
        const QImage afterRedo = w.document()->composite();
        int restoredPixels = 0;
        for (int y = 35; y < 100; ++y) {
            for (int x = 35; x < 150; ++x) {
                if (afterRedo.pixelColor(x, y).lightness() < 220)
                    ++restoredPixels;
            }
        }
        QVERIFY(restoredPixels > 10);
    }

    void textAlignmentUsesConfiguredTextBoxWidth()
    {
        MainWindow w;
        w.document()->reset(QSize(200, 150), Qt::white);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.canvas()->fitToWindow();

        QFont font(QStringLiteral("Sans Serif"));
        font.setPixelSize(20);
        QVERIFY(w.canvas()->insertTextAt(QPoint(20, 30), QStringLiteral("M"),
                                         font, 100, Qt::AlignRight | Qt::AlignTop));
        const QImage image = w.document()->composite();
        int minX = image.width();
        int maxX = -1;
        for (int y = 25; y < 65; ++y) {
            for (int x = 20; x < 120; ++x) {
                if (image.pixelColor(x, y).lightness() < 220) {
                    minX = qMin(minX, x);
                    maxX = qMax(maxX, x);
                }
            }
        }
        QVERIFY(maxX >= 100);
        QVERIFY(minX > 20);
    }

    void textInsertionRespectsActiveSelection()
    {
        MainWindow w;
        w.document()->reset(QSize(200, 150), Qt::white);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.canvas()->fitToWindow();
        w.canvas()->setTool(Canvas::Tool::SelectRect);
        drag(w.canvas(), {70, 45}, {95, 85});

        QFont font(QStringLiteral("Sans Serif"));
        font.setPixelSize(28);
        QVERIFY(w.canvas()->insertTextAt(QPoint(60, 48), QStringLiteral("MMMMMMMM"), font));

        const QImage composite = w.document()->composite();
        bool insideChanged = false;
        for (int y = 45; y < 85; ++y) {
            for (int x = 70; x < 95; ++x) {
                if (composite.pixelColor(x, y).lightness() < 220)
                    insideChanged = true;
            }
        }
        QVERIFY(insideChanged);
        for (int y = 0; y < composite.height(); ++y) {
            for (int x = 0; x < composite.width(); ++x) {
                if (x >= 70 && x < 95 && y >= 45 && y < 85)
                    continue;
                QCOMPARE(composite.pixelColor(x, y), QColor(Qt::white));
            }
        }
    }

    void deletingSelectionIsUndoable()
    {
        MainWindow w;
        w.document()->reset(QSize(200, 150), Qt::white);
        QImage patch = Document::blankImage(QSize(12, 8));
        patch.fill(Qt::black);
        w.document()->replacePixels(1, QRect(30, 30, 12, 8), patch, QStringLiteral("Preparar teste"));

        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.canvas()->fitToWindow();
        w.canvas()->setTool(Canvas::Tool::SelectRect);
        drag(w.canvas(), {30, 30}, {42, 38});

        w.canvas()->deleteSelection();
        QCOMPARE(pixel(w, 35, 34), QColor(Qt::white));

        w.document()->undoStack()->undo();
        QCOMPARE(pixel(w, 35, 34), QColor(Qt::black));
        w.document()->undoStack()->redo();
        QCOMPARE(pixel(w, 35, 34), QColor(Qt::white));
    }

    void selectionTransformFlipsPixelsAndUndo()
    {
        MainWindow w;
        w.document()->reset(QSize(200, 150), Qt::white);

        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.canvas()->fitToWindow();

        // Derive the image-space selection after widget-coordinate rounding.
        const QPoint widgetStart = w.canvas()->toWidget(QPointF(30, 30)).toPoint();
        const QPoint widgetEnd = w.canvas()->toWidget(QPointF(42, 38)).toPoint();
        const QPointF imageStart = w.canvas()->toImage(widgetStart);
        const QPointF imageEnd = w.canvas()->toImage(widgetEnd);
        const QRect selectionArea = QRectF(imageStart, imageEnd).normalized().toAlignedRect();
        QVERIFY(selectionArea.width() >= 5);
        QVERIFY(selectionArea.height() >= 5);

        QImage patch = Document::blankImage(selectionArea.size());
        for (int y = 2; y <= 4; ++y) {
            for (int x = 1; x <= 2; ++x)
                patch.setPixelColor(x, y, Qt::black);
        }
        w.document()->replacePixels(1, selectionArea, patch, QStringLiteral("Preparar teste"));

        w.canvas()->setTool(Canvas::Tool::SelectRect);
        drag(w.canvas(), {30, 30}, {42, 38});

        const QPoint sourcePixel(selectionArea.x() + 1, selectionArea.y() + 2);
        const QPoint flippedPixel(selectionArea.x() + selectionArea.width() - 2,
                                  selectionArea.y() + 2);
        QVERIFY(pixel(w, sourcePixel.x(), sourcePixel.y()).lightness() < 100);
        QCOMPARE(pixel(w, flippedPixel.x(), flippedPixel.y()), QColor(Qt::white));

        w.canvas()->flipSelection(Qt::Horizontal);
        QCOMPARE(pixel(w, sourcePixel.x(), sourcePixel.y()), QColor(Qt::white));
        QVERIFY(pixel(w, flippedPixel.x(), flippedPixel.y()).lightness() < 100);

        w.document()->undoStack()->undo();
        QVERIFY(pixel(w, sourcePixel.x(), sourcePixel.y()).lightness() < 100);
        QCOMPARE(pixel(w, flippedPixel.x(), flippedPixel.y()), QColor(Qt::white));

        w.document()->undoStack()->redo();
        QCOMPARE(pixel(w, sourcePixel.x(), sourcePixel.y()), QColor(Qt::white));
        QVERIFY(pixel(w, flippedPixel.x(), flippedPixel.y()).lightness() < 100);
    }

    void hiddenLayerIsNotPainted()
    {
        MainWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.document()->setLayerVisible(1, false);
        const int steps = w.document()->undoStack()->count();
        drag(w.canvas(), {100, 100}, {300, 100});
        QCOMPARE(w.document()->undoStack()->count(), steps);
    }

    void transformHandlesApplyAndCancel()
    {
        MainWindow w;
        w.document()->reset(QSize(200, 150), Qt::white);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        Canvas *c = w.canvas();
        c->fitToWindow();
        drag(c, {20, 50}, {180, 50});
        const QImage before = w.document()->composite();

        c->setTool(Canvas::Tool::Transform);
        QVERIFY(c->transforming());
        drag(c, {100, 50}, {100, 90});
        c->cancelTransform();
        QCOMPARE(w.document()->composite(), before);

        c->setTool(Canvas::Tool::Transform);
        drag(c, {100, 50}, {100, 90});
        c->setTool(Canvas::Tool::Brush); // aplica
        QCOMPARE(pixel(w, 100, 50), QColor(Qt::white));
        QVERIFY(pixel(w, 100, 90).lightness() < 100);
    }

    void eraserKeepsItsOwnSize()
    {
        MainWindow w;
        w.canvas()->settings().size = 7;
        w.canvas()->setTool(Canvas::Tool::Eraser);
        QCOMPARE(w.canvas()->settings().size, qreal(30));
        w.canvas()->setTool(Canvas::Tool::Brush);
        QCOMPARE(w.canvas()->settings().size, qreal(7));
    }

    void alphaLockKeepsTransparency()
    {
        MainWindow w;
        w.document()->reset(QSize(200, 150), Qt::white);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.canvas()->fitToWindow();
        w.document()->setLayerAlphaLock(1, true);
        drag(w.canvas(), {20, 50}, {180, 50});
        QCOMPARE(w.document()->layer(1).image.pixelColor(100, 50).alpha(), 0);
    }

    void magicWandSelectsContiguousArea()
    {
        MainWindow w;
        w.document()->reset(QSize(200, 150), Qt::white);
        QImage wall = Document::blankImage(QSize(4, 150));
        wall.fill(Qt::black);
        w.document()->replacePixels(1, QRect(100, 0, 4, 150), wall, QStringLiteral("Parede"));
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        Canvas *c = w.canvas();
        c->fitToWindow();
        c->setTool(Canvas::Tool::Wand);
        QTest::mouseClick(c, Qt::LeftButton, {}, c->toWidget(QPointF(30, 30)).toPoint());
        QVERIFY(c->hasSelection());
        c->setTool(Canvas::Tool::Brush);
        c->setStabilizer(0);
        drag(c, {20, 50}, {180, 50});
        QVERIFY(pixel(w, 50, 50).lightness() < 100);
        QCOMPARE(pixel(w, 150, 50), QColor(Qt::white));
    }

    void shortcutSettingsCanChangePersistAndRestore()
    {
        MainWindow window;
        auto *shortcutAction = window.findChild<QAction *>(
            QStringLiteral("shortcutSettingsAction"));
        auto *brush = window.findChild<QAction *>(
            QStringLiteral("brushToolAction"));
        QVERIFY(shortcutAction);
        QVERIFY(brush);
        QCOMPARE(brush->shortcut(), QKeySequence(QStringLiteral("B")));

        bool editorFound = false;
        QTimer::singleShot(0, [&] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dialog)
                return;
            auto *editor = dialog->findChild<QKeySequenceEdit *>(
                QStringLiteral("shortcutEditor_tool-0"));
            auto *buttons = dialog->findChild<QDialogButtonBox *>();
            if (!editor || !buttons) {
                dialog->reject();
                return;
            }
            editorFound = true;
            editor->setKeySequence(QKeySequence(QStringLiteral("Ctrl+Alt+B")));
            buttons->button(QDialogButtonBox::Ok)->click();
        });
        shortcutAction->trigger();
        QVERIFY(editorFound);
        QCOMPARE(brush->shortcut(), QKeySequence(QStringLiteral("Ctrl+Alt+B")));

        MainWindow reopened;
        auto *reopenedBrush = reopened.findChild<QAction *>(
            QStringLiteral("brushToolAction"));
        auto *reopenedSettings = reopened.findChild<QAction *>(
            QStringLiteral("shortcutSettingsAction"));
        QVERIFY(reopenedBrush);
        QVERIFY(reopenedSettings);
        QCOMPARE(reopenedBrush->shortcut(), QKeySequence(QStringLiteral("Ctrl+Alt+B")));

        bool resetFound = false;
        QTimer::singleShot(0, [&] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dialog)
                return;
            auto *restore = dialog->findChild<QPushButton *>(
                QStringLiteral("restoreShortcutDefaultsButton"));
            if (!restore) {
                dialog->reject();
                return;
            }
            resetFound = true;
            restore->click();
        });
        reopenedSettings->trigger();
        QVERIFY(resetFound);
        QCOMPARE(reopenedBrush->shortcut(), QKeySequence(QStringLiteral("B")));
    }

    void shortcutSettingsRejectConflictingKeys()
    {
        MainWindow window;
        auto *shortcutAction = window.findChild<QAction *>(
            QStringLiteral("shortcutSettingsAction"));
        auto *brush = window.findChild<QAction *>(
            QStringLiteral("brushToolAction"));
        QVERIFY(shortcutAction);
        QVERIFY(brush);
        const QKeySequence original = brush->shortcut();
        bool editorFound = false;
        bool warningShown = false;

        QTimer::singleShot(0, [&] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dialog)
                return;
            auto *editor = dialog->findChild<QKeySequenceEdit *>(
                QStringLiteral("shortcutEditor_tool-0"));
            auto *buttons = dialog->findChild<QDialogButtonBox *>();
            if (!editor || !buttons) {
                dialog->reject();
                return;
            }
            editorFound = true;
            editor->setKeySequence(QKeySequence::Open);
            QTimer::singleShot(0, [&] {
                auto *warning = qobject_cast<QMessageBox *>(
                    QApplication::activeModalWidget());
                if (!warning)
                    return;
                warningShown = true;
                warning->accept();
                QTimer::singleShot(0, [] {
                    auto *active = qobject_cast<QDialog *>(
                        QApplication::activeModalWidget());
                    if (active
                        && active->objectName() == QStringLiteral("shortcutSettingsDialog"))
                        active->reject();
                });
            });
            buttons->button(QDialogButtonBox::Ok)->click();
        });

        shortcutAction->trigger();
        QVERIFY(editorFound);
        QVERIFY(warningShown);
        QCOMPARE(brush->shortcut(), original);
    }

    void canvasAdjustsBrushSizeWithControlAltDrag()
    {
        MainWindow window;
        window.document()->reset(QSize(200, 150), Qt::white);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        Canvas *canvas = window.canvas();
        canvas->fitToWindow();
        canvas->setTool(Canvas::Tool::Brush);
        canvas->settings().size = 20.0;
        const int undoCount = window.document()->undoStack()->count();
        const QColor untouchedPixel =
            window.document()->activeLayer().image.pixelColor(100, 80);
        const QPoint start(80, 80);
        const QPoint end(120, 80);

        QTest::mousePress(canvas, Qt::LeftButton,
                          Qt::ControlModifier | Qt::AltModifier, start);
        QTest::mouseMove(canvas, end, 20);
        QTest::mouseRelease(canvas, Qt::LeftButton,
                            Qt::ControlModifier | Qt::AltModifier, end);

        QCOMPARE(canvas->settings().size, qreal(40.0));
        auto *sizeSlider = window.findChild<QSlider *>(
            QStringLiteral("brushSizeSlider"));
        QVERIFY(sizeSlider);
        QCOMPARE(sizeSlider->value(), 40);
        QCOMPARE(window.document()->undoStack()->count(), undoCount);
        QCOMPARE(window.document()->activeLayer().image.pixelColor(100, 80), untouchedPixel);
    }

    void canvasRotatesViewWithShiftSpaceDrag()
    {
        MainWindow w;
        w.document()->reset(QSize(200, 150), Qt::white);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        Canvas *canvas = w.canvas();
        canvas->fitToWindow();
        const qreal before = canvas->viewAngle();
        const QPointF center = QRectF(canvas->rect()).center();
        const QPoint start(qRound(center.x() + 80), qRound(center.y()));
        const QPoint end(qRound(center.x()), qRound(center.y() + 80));

        QTest::keyPress(canvas, Qt::Key_Space);
        QTest::mousePress(canvas, Qt::LeftButton, Qt::ShiftModifier, start);
        QTest::mouseMove(canvas, end, 20);
        QTest::mouseRelease(canvas, Qt::LeftButton, Qt::ShiftModifier, end);
        QTest::keyRelease(canvas, Qt::Key_Space);

        qreal delta = std::fmod(canvas->viewAngle() - before + 360.0, 360.0);
        QVERIFY2(qAbs(delta - 90.0) < 2.0,
                 qPrintable(QStringLiteral("Esperado ~90°, recebido %1°").arg(delta)));
        QCOMPARE(w.document()->undoStack()->count(), 0);
    }

    void droppingAnImageOnCanvasCreatesAPlacedLayer()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString imagePath = directory.filePath(QStringLiteral("importada.png"));
        QImage source(12, 10, QImage::Format_ARGB32_Premultiplied);
        source.fill(QColor(30, 180, 210));
        QVERIFY(source.save(imagePath));

        MainWindow window;
        window.document()->reset(QSize(200, 150), Qt::white);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        Canvas *canvas = window.canvas();
        canvas->fitToWindow();

        const QPointF imageCenter(85.0, 65.0);
        const QPoint dropPosition = canvas->toWidget(imageCenter).toPoint();
        const int previousLayers = window.document()->layerCount();
        const int previousUndoCommands = window.document()->undoStack()->count();

        QMimeData mime;
        mime.setUrls({QUrl::fromLocalFile(imagePath)});
        QDragEnterEvent enter(dropPosition, Qt::CopyAction, &mime,
                              Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(canvas, &enter);
        QVERIFY(enter.isAccepted());

        QDragMoveEvent move(dropPosition, Qt::CopyAction, &mime,
                            Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(canvas, &move);
        QVERIFY(move.isAccepted());

        QDropEvent drop(QPointF(dropPosition), Qt::CopyAction, &mime,
                        Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(canvas, &drop);
        QVERIFY(drop.isAccepted());
        QCOMPARE(window.document()->layerCount(), previousLayers + 1);
        QCOMPARE(window.document()->undoStack()->count(), previousUndoCommands + 1);
        QCOMPARE(window.document()->activeLayer().name, QStringLiteral("importada"));

        const QPoint sampled(qFloor(imageCenter.x()), qFloor(imageCenter.y()));
        QCOMPARE(window.document()->activeLayer().image.pixelColor(sampled),
                 QColor(30, 180, 210));
    }

    void rotatedAndFlippedViewStillPaintsUnderTheCursor()
    {
        MainWindow w;
        w.document()->reset(QSize(200, 150), Qt::white);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        Canvas *c = w.canvas();
        c->fitToWindow();
        c->rotateView(45);
        c->flipView();
        const QPointF back = c->toImage(c->toWidget(QPointF(30, 40)));
        QVERIFY(QLineF(back, QPointF(30, 40)).length() < 0.001);
        c->setStabilizer(0);
        drag(c, {60, 75}, {140, 75});
        QVERIFY(pixel(w, 100, 75).lightness() < 100);
    }

    void radialAndVerticalSymmetryRepeatTheStroke()
    {
        MainWindow w;
        w.document()->reset(QSize(200, 200), Qt::white);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        Canvas *c = w.canvas();
        c->fitToWindow();
        c->setSymmetry(false, false, 4);
        c->setStabilizer(0);
        drag(c, {100, 30}, {100, 60});
        QVERIFY(pixel(w, 100, 45).lightness() < 100);
        QVERIFY(pixel(w, 155, 100).lightness() < 100);
        QVERIFY(pixel(w, 100, 155).lightness() < 100);
        QVERIFY(pixel(w, 45, 100).lightness() < 100);
    }

    void drawingRulerMenuOffersSeparateArtworkColorControls()
    {
        MainWindow w;
        auto *rulerColor = w.findChild<QAction *>(QStringLiteral("rulerColorAction"));
        auto *symmetryColor = w.findChild<QAction *>(
            QStringLiteral("symmetryRulerColorAction"));
        QVERIFY(rulerColor);
        QVERIFY(symmetryColor);
        QCOMPARE(rulerColor->text(), QStringLiteral("Cor da régua..."));
        QCOMPARE(symmetryColor->text(), QStringLiteral("Cor da régua de simetria..."));
    }

    void symmetryOriginCanBeDraggedAndMirrorAxesRotated()
    {
        MainWindow w;
        w.resize(900, 700);
        w.document()->reset(QSize(200, 200), Qt::white);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        Canvas *c = w.canvas();
        c->fitToWindow();
        c->setSymmetry(true, false, 1);
        c->setStabilizer(0);

        const QPointF movedCenter(130, 100);
        QTest::mousePress(c, Qt::LeftButton, Qt::NoModifier,
                          c->toWidget(c->symmetryCenter()).toPoint());
        QTest::mouseMove(c, c->toWidget(movedCenter).toPoint(), 20);
        QTest::mouseRelease(c, Qt::LeftButton, Qt::NoModifier,
                            c->toWidget(movedCenter).toPoint());
        QVERIFY(QLineF(c->symmetryCenter(), movedCenter).length() < 1.0);

        auto *angle = w.findChild<QSlider *>(QStringLiteral("symmetryAngleSlider"));
        QVERIFY(angle);
        angle->setValue(90);
        QCOMPARE(c->symmetryAngle(), 90.0);

        c->setSymmetryCenter(QPointF(50, 50));
        drag(c, QPointF(80, 90), QPointF(80, 90));
        const QImage art = w.document()->composite();
        QVERIFY(art.pixelColor(80, 90) != QColor(Qt::white));
        QVERIFY(art.pixelColor(80, 10) != QColor(Qt::white));
        QCOMPARE(art.pixelColor(20, 90), QColor(Qt::white));

        auto *reset = w.findChild<QPushButton *>(QStringLiteral("resetSymmetryCenterButton"));
        QVERIFY(reset);
        reset->click();
        QVERIFY(QLineF(c->symmetryCenter(), QPointF(100, 100)).length() < 1.0);
    }

    void dockPanelsRemainAvailableWhileDrawing()
    {
        MainWindow w;
        auto *toolRail = w.findChild<QToolBar *>(QStringLiteral("primaryToolRail"));
        auto *colorDock = w.findChild<QDockWidget *>(QStringLiteral("panelDock_2"));
        auto *layerDock = w.findChild<QDockWidget *>(QStringLiteral("panelDock_3"));
        QVERIFY(toolRail);
        QVERIFY(colorDock);
        QVERIFY(layerDock);
        QCOMPARE(toolRail->orientation(), Qt::Vertical);
        QVERIFY(layerDock->features().testFlag(QDockWidget::DockWidgetFloatable));

        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        // Cor e Camadas começam visíveis no espaço Básico. Testa ocultar e reabrir.
        QVERIFY(!colorDock->isHidden());
        QVERIFY(!layerDock->isHidden());
        w.togglePanel(MainWindow::Panel::Color);
        QVERIFY(colorDock->isHidden());
        w.togglePanel(MainWindow::Panel::Color);
        QVERIFY(!colorDock->isHidden());
        w.togglePanel(MainWindow::Panel::Layers);
        QVERIFY(layerDock->isHidden());
        w.togglePanel(MainWindow::Panel::Layers);
        QVERIFY(!colorDock->isHidden());
        QVERIFY(!layerDock->isHidden());

        drag(w.canvas(), {100, 100}, {120, 100});
        QVERIFY(!colorDock->isHidden());
        QVERIFY(!layerDock->isHidden());
    }

    void toolButtonsAnimateHoverAndActiveStates()
    {
        MainWindow window;
        const auto buttons = window.findChildren<AnimatedToolButton *>();
        QVERIFY(!buttons.isEmpty());

        AnimatedToolButton *button = buttons.first();
        button->setMotionDuration(80);
        QEvent enter(QEvent::Enter);
        QCoreApplication::sendEvent(button, &enter);
        QTRY_VERIFY(button->hoverProgress() > 0.8);

        button->setCheckable(true);
        button->setChecked(true);
        QTRY_VERIFY(button->activeProgress() > 0.8);
    }

    void quickWheelCanBeDestroyedDuringAnimations()
    {
        auto *wheel = new QuickToolWheel(nullptr, false);
        wheel->showAnimated(QPoint(140, 120));
        QVERIFY(!wheel->isHidden());
        wheel->hideAnimated();
        delete wheel;
    }

    void quickWheelMapsMouseDirectionToSixSlots()
    {
        QuickToolWheel wheel;
        std::array<QuickToolWheel::Entry, 6> entries;
        for (int i = 0; i < 6; ++i)
            entries[size_t(i)].toolId = 100 + i;
        wheel.setEntries(entries);
        wheel.show();
        QVERIFY(QTest::qWaitForWindowExposed(&wheel));

        const QPoint center = wheel.mapToGlobal(wheel.rect().center());
        wheel.updateSelection(center + QPoint(0, -80));
        QCOMPARE(wheel.selectedIndex(), 0);
        QCOMPARE(wheel.selectedToolId(), 100);

        wheel.updateSelection(center + QPoint(70, -40));
        QCOMPARE(wheel.selectedIndex(), 1);
        QCOMPARE(wheel.selectedToolId(), 101);

        wheel.updateSelection(center);
        QCOMPARE(wheel.selectedIndex(), -1);
        QCOMPARE(wheel.selectedToolId(), -1);
    }

    void quickWheelSelectionMatchesVisualCenterWhenClamped()
    {
        QuickToolWheel wheel;
        wheel.show();
        QVERIFY(QTest::qWaitForWindowExposed(&wheel));

        const QPoint center = wheel.mapToGlobal(wheel.rect().center());
        const QPoint activationOrigin = center + QPoint(120, 0);
        wheel.setSelectionOrigin(activationOrigin);

        wheel.updateSelection(activationOrigin);
        QCOMPARE(wheel.selectedIndex(), -1);

        // A borda do monitor pode deslocar a roda para longe do cursor.
        // O movimento deve destacar o setor que realmente está sob o cursor.
        wheel.updateSelection(activationOrigin + QPoint(0, -80));
        QCOMPARE(wheel.selectedIndex(), 1);
    }

    void quickWheelAnimatesOpenAndClose()
    {
        QuickToolWheel wheel;
        wheel.setAppearance(300, 90, 34, true);
        wheel.setAdvancedAppearance(30, 0, true, true, 90);

        wheel.showAnimated(QPoint(400, 300));
        QVERIFY(!wheel.isHidden());
        QVERIFY(wheel.revealProgress() < 1.0);
        QTRY_VERIFY(qAbs(wheel.revealProgress() - 1.0) < 0.01);

        wheel.hideAnimated();
        QTRY_VERIFY(wheel.isHidden());
    }

    void quickWheelAppearanceCanBeCustomized()
    {
        QuickToolWheel wheel;
        wheel.setAppearance(380, 72, 48, false);
        wheel.setAccentColor(QColor(220, 80, 110));

        QCOMPARE(wheel.size(), QSize(380, 380));
        QCOMPARE(wheel.diameter(), 380);
        QCOMPARE(wheel.opacity(), 72);
        QCOMPARE(wheel.deadZone(), 48);
        QVERIFY(!wheel.labelsVisible());
    }

    void libraryFolderRenamePreservesFavoritesRecentsAndToolLearning()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());

        const QString oldFolder = directory.filePath(QStringLiteral("Estudos"));
        const QString newFolder = directory.filePath(QStringLiteral("Rascunhos"));
        QVERIFY(QDir().mkpath(oldFolder));
        const QString oldProject = QDir(oldFolder).filePath(QStringLiteral("Personagem.aris"));

        Document document;
        document.reset(QSize(80, 60), Qt::white);
        QString error;
        QVERIFY2(FileIO::saveProject(document, oldProject, &error), qPrintable(error));

        const QString oldAbsolute = QDir::cleanPath(QFileInfo(oldProject).absoluteFilePath());
        const QString newAbsolute = QDir::cleanPath(
            QDir(newFolder).filePath(QStringLiteral("Personagem.aris")));
        const auto usageScope = [](const QString &path) {
            const QString normalized = QDir::cleanPath(QFileInfo(path).absoluteFilePath());
            return QString::fromLatin1(QCryptographicHash::hash(
                normalized.toUtf8(), QCryptographicHash::Sha256).toHex());
        };

        QSettings settings(QSettings::IniFormat, QSettings::UserScope,
                           QStringLiteral("ArisPaint"), QStringLiteral("ArisPaint"));
        settings.setValue(QStringLiteral("library/favoriteProjects"),
                          QStringList{oldAbsolute});
        settings.setValue(QStringLiteral("library/recentProjects"),
                          QStringList{oldAbsolute});
        settings.setValue(QStringLiteral("quickWheel/artworkUsage/%1/%2")
                              .arg(usageScope(oldProject))
                              .arg(int(Canvas::Tool::Line)), 12);
        settings.sync();

        LibraryWindow library(directory.path());
        library.show();
        auto *projects = library.findChild<QListWidget *>(QStringLiteral("projectGrid"));
        QVERIFY(projects);

        QListWidgetItem *folderItem = nullptr;
        for (int i = 0; i < projects->count(); ++i) {
            if (projects->item(i)->text() == QStringLiteral("Estudos")) {
                folderItem = projects->item(i);
                break;
            }
        }
        QVERIFY(folderItem);
        const QPoint contextPosition = projects->visualItemRect(folderItem).center();

        QTimer::singleShot(0, [] {
            for (QWidget *widget : QApplication::topLevelWidgets()) {
                auto *menu = qobject_cast<QMenu *>(widget);
                if (!menu || !menu->isVisible())
                    continue;
                QAction *rename = nullptr;
                for (QAction *action : menu->actions()) {
                    if (action->text() == QStringLiteral("Renomear")) {
                        rename = action;
                        break;
                    }
                }
                if (!rename)
                    continue;

                QTimer::singleShot(0, [] {
                    for (QWidget *dialogWidget : QApplication::topLevelWidgets()) {
                        auto *dialog = qobject_cast<QInputDialog *>(dialogWidget);
                        if (!dialog || dialog->windowTitle() != QStringLiteral("Renomear"))
                            continue;
                        dialog->setTextValue(QStringLiteral("Rascunhos"));
                        dialog->accept();
                        return;
                    }
                });
                menu->setActiveAction(rename);
                QTest::keyClick(menu, Qt::Key_Return);
                return;
            }
        });

        QVERIFY(QMetaObject::invokeMethod(
            projects, "customContextMenuRequested", Qt::DirectConnection,
            Q_ARG(QPoint, contextPosition)));
        QTRY_VERIFY(QDir(newFolder).exists());
        QCOMPARE(settings.value(QStringLiteral("library/favoriteProjects")).toStringList(),
                 QStringList{newAbsolute});
        QCOMPARE(settings.value(QStringLiteral("library/recentProjects")).toStringList(),
                 QStringList{newAbsolute});
        QCOMPARE(settings.value(QStringLiteral("quickWheel/artworkUsage/%1/%2")
                                    .arg(usageScope(newAbsolute))
                                    .arg(int(Canvas::Tool::Line))).toInt(), 12);
        QVERIFY(!settings.contains(QStringLiteral("quickWheel/artworkUsage/%1/%2")
                                       .arg(usageScope(oldProject))
                                       .arg(int(Canvas::Tool::Line))));
    }

    void libraryExposesCreationAndSearchKeyboardShortcuts()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        LibraryWindow library(directory.path());

        auto *newShortcut = library.findChild<QShortcut *>(
            QStringLiteral("libraryNewShortcut"));
        auto *findShortcut = library.findChild<QShortcut *>(
            QStringLiteral("libraryFindShortcut"));
        QVERIFY(newShortcut);
        QVERIFY(findShortcut);
        QCOMPARE(newShortcut->key(), QKeySequence::New);
        QCOMPARE(findShortcut->key(), QKeySequence::Find);
    }

    void libraryPreviewAddsProjectToRecentHistory()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString projectPath = directory.filePath(QStringLiteral("Estudo.aris"));

        Document document;
        document.reset(QSize(96, 72), Qt::white);
        QString error;
        QVERIFY2(FileIO::saveProject(document, projectPath, &error), qPrintable(error));

        QSettings settings(QSettings::IniFormat, QSettings::UserScope,
                           QStringLiteral("ArisPaint"), QStringLiteral("ArisPaint"));
        settings.remove(QStringLiteral("library/recentProjects"));

        LibraryWindow library(directory.path());
        library.show();
        QVERIFY(QTest::qWaitForWindowExposed(&library));
        auto *projects = library.findChild<QListWidget *>(
            QStringLiteral("projectGrid"));
        QVERIFY(projects);

        QListWidgetItem *projectItem = nullptr;
        for (int i = 0; i < projects->count(); ++i) {
            if (projects->item(i)->text() == QStringLiteral("Estudo")) {
                projectItem = projects->item(i);
                break;
            }
        }
        QVERIFY(projectItem);

        QTimer::singleShot(0, [] {
            for (QWidget *widget : QApplication::topLevelWidgets()) {
                auto *dialog = qobject_cast<QDialog *>(widget);
                if (dialog && dialog->objectName()
                    == QStringLiteral("artworkViewerDialog")) {
                    dialog->reject();
                    return;
                }
            }
        });

        projects->setCurrentItem(projectItem);
        QTest::keyClick(projects, Qt::Key_Return);

        const QString expectedPath = QDir::cleanPath(
            QFileInfo(projectPath).absoluteFilePath());
        QCOMPARE(settings.value(QStringLiteral("library/recentProjects")).toStringList(),
                 QStringList{expectedPath});
    }

    void librarySortPreferencePersistsBetweenWindows()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());

        LibraryWindow first(directory.path());
        auto *firstSort = first.findChild<QComboBox *>(
            QStringLiteral("librarySortCombo"));
        QVERIFY(firstSort);
        QCOMPARE(firstSort->currentData().toInt(), 0);

        const int nameSort = firstSort->findData(2);
        QVERIFY(nameSort >= 0);
        firstSort->setCurrentIndex(nameSort);

        QSettings settings(QSettings::IniFormat, QSettings::UserScope,
                           QStringLiteral("ArisPaint"), QStringLiteral("ArisPaint"));
        QCOMPARE(settings.value(QStringLiteral("library/sortMode")).toInt(), 2);

        LibraryWindow second(directory.path());
        auto *secondSort = second.findChild<QComboBox *>(
            QStringLiteral("librarySortCombo"));
        QVERIFY(secondSort);
        QCOMPARE(secondSort->currentData().toInt(), 2);
    }

    void libraryFoldersCanBeOpenedUsingKeyboardActivation()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString folderPath = directory.filePath(QStringLiteral("Referencias"));
        QVERIFY(QDir().mkpath(folderPath));

        LibraryWindow library(directory.path());
        library.show();
        QVERIFY(QTest::qWaitForWindowExposed(&library));

        auto *projects = library.findChild<QListWidget *>(
            QStringLiteral("projectGrid"));
        auto *location = library.findChild<QLabel *>(
            QStringLiteral("librarySubtitle"));
        QVERIFY(projects);
        QVERIFY(location);

        QListWidgetItem *folderItem = nullptr;
        for (int i = 0; i < projects->count(); ++i) {
            if (projects->item(i)->text() == QStringLiteral("Referencias")) {
                folderItem = projects->item(i);
                break;
            }
        }
        QVERIFY(folderItem);
        projects->setCurrentItem(folderItem);
        QTest::keyClick(projects, Qt::Key_Return);
        QTRY_COMPARE(location->text(), QDir::toNativeSeparators(folderPath));
    }

    void libraryUsesPersistentNavigationSidebar()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        LibraryWindow window(directory.path());
        auto *navigation = window.findChild<QFrame *>(
            QStringLiteral("libraryNavigation"));
        auto *mainColumn = window.findChild<QWidget *>(
            QStringLiteral("libraryMainColumn"));
        auto *gallery = window.findChild<QToolButton *>(
            QStringLiteral("libraryHomeButton"));
        auto *recent = window.findChild<QToolButton *>(
            QStringLiteral("libraryRecentButton"));
        auto *favorites = window.findChild<QToolButton *>(
            QStringLiteral("libraryFavoritesButton"));
        auto *folder = window.findChild<QToolButton *>(
            QStringLiteral("openLibraryFolderButton"));
        QVERIFY(navigation);
        QVERIFY(mainColumn);
        QVERIFY(gallery);
        QVERIFY(recent);
        QVERIFY(favorites);
        QVERIFY(folder);
        QCOMPARE(navigation->width(), 176);
        QVERIFY(gallery->isChecked());

        recent->click();
        QVERIFY(recent->isChecked());
        QVERIFY(!gallery->isChecked());
        favorites->click();
        QVERIFY(favorites->isChecked());
        QVERIFY(!recent->isChecked());
        gallery->click();
        QVERIFY(gallery->isChecked());

        window.resize(820, 620);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QCOMPARE(navigation->width(), 152);
        QVERIFY(navigation->isVisible());
        QVERIFY(mainColumn->isVisible());
        QVERIFY(folder->isVisible());

        window.resize(720, 520);
        QTRY_COMPARE(navigation->width(), 132);
        QVERIFY(navigation->isVisible());
        QVERIFY(mainColumn->isVisible());
        QVERIFY(folder->isVisible());
        auto *openProject = window.findChild<QToolButton *>(
            QStringLiteral("openProjectButton"));
        QVERIFY(openProject);
        QTRY_VERIFY(openProject->isHidden());
    }

    void newCanvasPresetSelectionTracksManualDimensionChanges()
    {
        NewCanvasDialog dialog;
        const auto cards = dialog.findChildren<QToolButton *>(
            QStringLiteral("canvasPresetCard"));
        QVERIFY(cards.size() >= 4);

        auto cardForPreset = [&cards](const QString &preset) -> QToolButton * {
            for (QToolButton *card : cards) {
                if (card->property("presetDimensions").toString() == preset)
                    return card;
            }
            return nullptr;
        };

        QToolButton *custom = cardForPreset(QStringLiteral("custom"));
        QToolButton *qhd = cardForPreset(QStringLiteral("qhd"));
        QVERIFY(custom);
        QVERIFY(qhd);
        QVERIFY(custom->isChecked());

        qhd->click();
        QCOMPARE(dialog.canvasSize(), QSize(2560, 1440));
        QVERIFY(qhd->isChecked());
        QVERIFY(!custom->isChecked());

        auto *height = dialog.findChild<QSpinBox *>(
            QStringLiteral("newCanvasHeight"));
        QVERIFY(height);
        height->setValue(1200);
        QVERIFY(custom->isChecked());
        QVERIFY(!qhd->isChecked());
    }

    void newCanvasDialogPreviewTracksDimensionsAndBackground()
    {
        NewCanvasDialog dialog;
        auto *preview = dialog.findChild<QWidget *>(QStringLiteral("newCanvasPreview"));
        auto *width = dialog.findChild<QSpinBox *>(QStringLiteral("newCanvasWidth"));
        auto *height = dialog.findChild<QSpinBox *>(QStringLiteral("newCanvasHeight"));
        auto *background = dialog.findChild<QComboBox *>(
            QStringLiteral("newCanvasBackground"));
        QVERIFY(preview);
        QVERIFY(width);
        QVERIFY(height);
        QVERIFY(background);

        QCOMPARE(preview->property("previewWidth").toInt(), 1920);
        QCOMPARE(preview->property("previewHeight").toInt(), 1080);
        QVERIFY(qAbs(preview->property("previewAspectRatio").toDouble()
                     - (16.0 / 9.0)) < 0.001);

        width->setValue(1024);
        height->setValue(2048);
        QCOMPARE(preview->property("previewWidth").toInt(), 1024);
        QCOMPARE(preview->property("previewHeight").toInt(), 2048);
        QCOMPARE(preview->property("previewAspectRatio").toDouble(), 0.5);

        background->setCurrentIndex(1);
        QCOMPARE(preview->property("previewBackground").toString(),
                 QStringLiteral("transparent"));
    }

    void newCanvasCategoriesKeepPresetsAndControlsTogether()
    {
        NewCanvasDialog dialog;
        auto *categories = dialog.findChild<QTabWidget *>(
            QStringLiteral("newCanvasCategories"));
        QVERIFY(categories);
        QCOMPARE(categories->count(), 4);
        QCOMPARE(categories->tabText(0), QStringLiteral("Ilustração"));
        QCOMPARE(categories->tabText(1), QStringLiteral("Animação"));
        QCOMPARE(categories->tabText(2), QStringLiteral("Quadrinhos"));
        QCOMPARE(categories->tabText(3), QStringLiteral("Impressão"));

        const auto buttons = dialog.findChildren<QToolButton *>();
        auto findPreset = [&buttons](const QString &name) -> QToolButton * {
            for (QToolButton *button : buttons) {
                if (button->property("presetDimensions").toString() == name)
                    return button;
            }
            return nullptr;
        };
        auto *animation = findPreset(QStringLiteral("anim-wide"));
        auto *comic = findPreset(QStringLiteral("manuscript"));
        auto *print = findPreset(QStringLiteral("a4"));
        auto *fps = dialog.findChild<QSpinBox *>(QStringLiteral("newCanvasFps"));
        auto *pixelCount = dialog.findChild<QLabel *>(
            QStringLiteral("newCanvasPixelCount"));
        QVERIFY(animation);
        QVERIFY(comic);
        QVERIFY(print);
        QVERIFY(fps);
        QVERIFY(pixelCount);

        animation->click();
        QCOMPARE(categories->currentIndex(), 1);
        QCOMPARE(dialog.kind(), NewCanvasDialog::Kind::Animation);
        QCOMPARE(dialog.canvasSize(), QSize(1920, 1080));
        QVERIFY(!fps->isHidden());

        comic->click();
        QCOMPARE(categories->currentIndex(), 2);
        QCOMPARE(dialog.kind(), NewCanvasDialog::Kind::Manuscript);
        QCOMPARE(dialog.canvasSize(), Manga::canvasSize(Manga::Manuscript()));
        QVERIFY(fps->isHidden());

        print->click();
        QCOMPARE(categories->currentIndex(), 3);
        QCOMPARE(dialog.canvasSize(), QSize(2480, 3508));
        QCOMPARE(dialog.kind(), NewCanvasDialog::Kind::Illustration);
        QVERIFY(fps->isHidden());

        auto *width = dialog.findChild<QSpinBox *>(QStringLiteral("newCanvasWidth"));
        QVERIFY(width);
        width->setValue(1000);
        QCOMPARE(categories->currentIndex(), 0);
        auto *height = dialog.findChild<QSpinBox *>(QStringLiteral("newCanvasHeight"));
        QVERIFY(height);
        height->setValue(1000);
        QVERIFY(pixelCount->text().contains(QStringLiteral("1,00 MP"))
                || pixelCount->text().contains(QStringLiteral("1.00 MP")));
    }

    void quickWheelAutomaticModeRanksToolsUsedInTheCurrentArtwork()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString projectPath = directory.filePath(QStringLiteral("Ranking.aris"));
        Document document;
        document.reset(QSize(80, 60), Qt::white);
        QString error;
        QVERIFY2(FileIO::saveProject(document, projectPath, &error), qPrintable(error));

        const QString scope = QString::fromLatin1(QCryptographicHash::hash(
            QDir::cleanPath(QFileInfo(projectPath).absoluteFilePath()).toUtf8(),
            QCryptographicHash::Sha256).toHex());
        QSettings settings(QSettings::IniFormat, QSettings::UserScope,
                           QStringLiteral("ArisPaint"), QStringLiteral("ArisPaint"));
        settings.setValue(QStringLiteral("quickWheel/automatic"), true);
        settings.setValue(QStringLiteral("quickWheel/artworkUsage/%1/%2")
                              .arg(scope).arg(int(Canvas::Tool::Text)), 80);
        settings.setValue(QStringLiteral("quickWheel/artworkUsage/%1/%2")
                              .arg(scope).arg(int(Canvas::Tool::Smudge)), 60);
        settings.setValue(QStringLiteral("quickWheel/artworkUsage/%1/%2")
                              .arg(scope).arg(int(Canvas::Tool::Fill)), 40);
        // Dados globais legados não devem contaminar as sugestões deste projeto.
        settings.setValue(QStringLiteral("quickWheel/usage/%1")
                              .arg(int(Canvas::Tool::Eraser)), 1000);

        MainWindow window;
        window.openPath(projectPath);
        auto *wheel = window.findChild<QuickToolWheel *>(
            QStringLiteral("quickToolWheel"));
        QVERIFY(wheel);
        QCOMPARE(wheel->entries()[0].toolId, int(Canvas::Tool::Text));
        QCOMPARE(wheel->entries()[1].toolId, int(Canvas::Tool::Smudge));
        QCOMPARE(wheel->entries()[2].toolId, int(Canvas::Tool::Fill));
        QCOMPARE(wheel->entries()[3].toolId, int(Canvas::Tool::Brush));
    }

    void quickWheelUsageBelongsToOneArtworkAndSurvivesReopening()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString firstProject = directory.filePath(QStringLiteral("Primeiro.aris"));
        const QString secondProject = directory.filePath(QStringLiteral("Segundo.aris"));
        Document document;
        document.reset(QSize(120, 80), Qt::white);
        QString error;
        QVERIFY2(FileIO::saveProject(document, firstProject, &error), qPrintable(error));
        QVERIFY2(FileIO::saveProject(document, secondProject, &error), qPrintable(error));
        QSettings settings(QSettings::IniFormat, QSettings::UserScope,
                           QStringLiteral("ArisPaint"), QStringLiteral("ArisPaint"));
        settings.setValue(QStringLiteral("quickWheel/automatic"), true);
        auto first = std::make_unique<MainWindow>();
        first->openPath(firstProject);
        first->show();
        QVERIFY(QTest::qWaitForWindowExposed(first.get()));
        first->canvas()->fitToWindow();
        first->canvas()->setTool(Canvas::Tool::Line);
        drag(first->canvas(), {12, 12}, {95, 55});
        auto *firstWheel = first->findChild<QuickToolWheel *>(
            QStringLiteral("quickToolWheel"));
        QVERIFY(firstWheel);
        QCOMPARE(firstWheel->entries()[0].toolId, int(Canvas::Tool::Line));

        auto unrelated = std::make_unique<MainWindow>();
        unrelated->openPath(secondProject);
        auto *unrelatedWheel = unrelated->findChild<QuickToolWheel *>(
            QStringLiteral("quickToolWheel"));
        QVERIFY(unrelatedWheel);
        QCOMPARE(unrelatedWheel->entries()[0].toolId, int(Canvas::Tool::Brush));

        auto reopened = std::make_unique<MainWindow>();
        reopened->openPath(firstProject);
        auto *reopenedWheel = reopened->findChild<QuickToolWheel *>(
            QStringLiteral("quickToolWheel"));
        QVERIFY(reopenedWheel);
        QCOMPARE(reopenedWheel->entries()[0].toolId, int(Canvas::Tool::Line));
        reopened.reset();
        unrelated.reset();
        first.reset();
    }

    void quickWheelCustomModeUsesSavedToolOrder()
    {
        QSettings settings(QSettings::IniFormat, QSettings::UserScope,
                           QStringLiteral("ArisPaint"), QStringLiteral("ArisPaint"));
        settings.setValue(QStringLiteral("quickWheel/automatic"), false);
        settings.setValue(QStringLiteral("quickWheel/tools"), QStringList{
            QString::number(int(Canvas::Tool::Text)),
            QString::number(int(Canvas::Tool::Line)),
            QString::number(int(Canvas::Tool::Picker)),
            QString::number(int(Canvas::Tool::Eraser)),
            QString::number(int(Canvas::Tool::Fill)),
            QString::number(int(Canvas::Tool::Pencil))
        });

        MainWindow window;
        auto *wheel = window.findChild<QuickToolWheel *>(
            QStringLiteral("quickToolWheel"));
        QVERIFY(wheel);
        const int expected[] = {
            int(Canvas::Tool::Text), int(Canvas::Tool::Line),
            int(Canvas::Tool::Picker), int(Canvas::Tool::Eraser),
            int(Canvas::Tool::Fill), int(Canvas::Tool::Pencil)
        };
        for (int i = 0; i < 6; ++i)
            QCOMPARE(wheel->entries()[size_t(i)].toolId, expected[i]);
    }

    void quickWheelCustomSettingsPreventDuplicatesBeforeClosing()
    {
        QSettings settings(QSettings::IniFormat, QSettings::UserScope,
                           QStringLiteral("ArisPaint"), QStringLiteral("ArisPaint"));
        settings.setValue(QStringLiteral("quickWheel/automatic"), false);
        settings.setValue(QStringLiteral("quickWheel/tools"), QStringList{
            QString::number(int(Canvas::Tool::Brush)),
            QString::number(int(Canvas::Tool::Eraser)),
            QString::number(int(Canvas::Tool::Pencil)),
            QString::number(int(Canvas::Tool::Fill)),
            QString::number(int(Canvas::Tool::Picker)),
            QString::number(int(Canvas::Tool::Line))
        });

        MainWindow window;
        QAction *settingsAction = window.findChild<QAction *>(
            QStringLiteral("quickWheelSettingsAction"));
        QVERIFY(settingsAction);

        QTimer::singleShot(0, [] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            QVERIFY(dialog);
            auto *first = dialog->findChild<QComboBox *>(
                QStringLiteral("quickWheelSlot1Combo"));
            auto *second = dialog->findChild<QComboBox *>(
                QStringLiteral("quickWheelSlot2Combo"));
            auto *warning = dialog->findChild<QLabel *>(
                QStringLiteral("quickWheelDuplicateWarning"));
            auto *buttons = dialog->findChild<QDialogButtonBox *>();
            QVERIFY(first);
            QVERIFY(second);
            QVERIFY(warning);
            QVERIFY(buttons);

            second->setCurrentIndex(second->findData(first->currentData()));
            QVERIFY(dialog->isVisible());
            QVERIFY(!warning->isHidden());
            QVERIFY(!buttons->button(QDialogButtonBox::Ok)->isEnabled());

            second->setCurrentIndex(second->findData(int(Canvas::Tool::Eraser)));
            QVERIFY(warning->isHidden());
            QVERIFY(buttons->button(QDialogButtonBox::Ok)->isEnabled());
            buttons->button(QDialogButtonBox::Ok)->click();
        });

        settingsAction->trigger();
        const QStringList saved = settings.value(
            QStringLiteral("quickWheel/tools")).toStringList();
        QCOMPARE(saved.size(), 6);
        QCOMPARE(saved.at(0).toInt(), int(Canvas::Tool::Brush));
        QCOMPARE(saved.at(1).toInt(), int(Canvas::Tool::Eraser));
        settings.setValue(QStringLiteral("quickWheel/automatic"), true);
    }

    void quickWheelCustomModeAllowsOneToSixToolsAndPreservesEmptySlots()
    {
        QSettings settings(QSettings::IniFormat, QSettings::UserScope,
                           QStringLiteral("ArisPaint"), QStringLiteral("ArisPaint"));
        settings.setValue(QStringLiteral("quickWheel/automatic"), false);
        settings.setValue(QStringLiteral("quickWheel/tools"), QStringList{
            QString::number(int(Canvas::Tool::Brush)), QStringLiteral("-1"),
            QStringLiteral("-1"), QStringLiteral("-1"),
            QStringLiteral("-1"), QStringLiteral("-1")
        });

        MainWindow window;
        auto *wheel = window.findChild<QuickToolWheel *>(
            QStringLiteral("quickToolWheel"));
        QVERIFY(wheel);
        QCOMPARE(wheel->entries()[0].toolId, int(Canvas::Tool::Brush));
        for (int i = 1; i < 6; ++i)
            QCOMPARE(wheel->entries()[size_t(i)].toolId, -1);

        QAction *settingsAction = window.findChild<QAction *>(
            QStringLiteral("quickWheelSettingsAction"));
        QVERIFY(settingsAction);

        QTimer::singleShot(0, [] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            QVERIFY(dialog);
            auto *buttons = dialog->findChild<QDialogButtonBox *>();
            auto *warning = dialog->findChild<QLabel *>(
                QStringLiteral("quickWheelDuplicateWarning"));
            auto *mode = dialog->findChild<QComboBox *>(
                QStringLiteral("quickWheelModeCombo"));
            QVERIFY(buttons);
            QVERIFY(warning);
            QVERIFY(mode);

            for (int i = 1; i <= 6; ++i) {
                auto *slot = dialog->findChild<QComboBox *>(
                    QStringLiteral("quickWheelSlot%1Combo").arg(i));
                QVERIFY(slot);
                const int emptyIndex = slot->findData(-1);
                QVERIFY(emptyIndex >= 0);
                slot->setCurrentIndex(emptyIndex);
            }
            QVERIFY(!warning->isHidden());
            QVERIFY(!buttons->button(QDialogButtonBox::Ok)->isEnabled());

            // A validação das posições só se aplica quando o modo personalizado está ativo.
            mode->setCurrentIndex(0);
            QVERIFY(buttons->button(QDialogButtonBox::Ok)->isEnabled());
            mode->setCurrentIndex(1);
            QVERIFY(!buttons->button(QDialogButtonBox::Ok)->isEnabled());

            auto *first = dialog->findChild<QComboBox *>(
                QStringLiteral("quickWheelSlot1Combo"));
            QVERIFY(first);
            first->setCurrentIndex(first->findData(int(Canvas::Tool::Brush)));
            QVERIFY(warning->isHidden());
            QVERIFY(buttons->button(QDialogButtonBox::Ok)->isEnabled());
            buttons->button(QDialogButtonBox::Ok)->click();
        });

        settingsAction->trigger();
        const QStringList saved = settings.value(
            QStringLiteral("quickWheel/tools")).toStringList();
        QCOMPARE(saved.size(), 6);
        QCOMPARE(saved.at(0).toInt(), int(Canvas::Tool::Brush));
        for (int i = 1; i < 6; ++i)
            QCOMPARE(saved.at(i).toInt(), -1);
        QCOMPARE(wheel->entries()[0].toolId, int(Canvas::Tool::Brush));
        for (int i = 1; i < 6; ++i)
            QCOMPARE(wheel->entries()[size_t(i)].toolId, -1);
    }

    void quickWheelClosesWhenActivationKeyIsReleasedOutsideEditor()
    {
        MainWindow window;
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        window.canvas()->setFocus();

        auto *wheel = window.findChild<QuickToolWheel *>(
            QStringLiteral("quickToolWheel"));
        QVERIFY(wheel);
        QVERIFY(wheel->isHidden());

        QTest::keyPress(window.canvas(), Qt::Key_Q);
        QTRY_VERIFY(!wheel->isHidden());

        // Simula a mudança de foco antes de o usuário soltar a tecla.
        QWidget unrelatedWidget;
        QTest::keyRelease(&unrelatedWidget, Qt::Key_Q);
        QTRY_VERIFY(wheel->isHidden());
    }

    void quickWheelCanBeOpenedByHoldingItsActivationKey()
    {
        MainWindow window;
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        window.canvas()->setFocus();
        auto *wheel = window.findChild<QuickToolWheel *>(
            QStringLiteral("quickToolWheel"));
        QVERIFY(wheel);
        QVERIFY(wheel->isHidden());

        QTest::keyPress(window.canvas(), Qt::Key_Q);
        QTRY_VERIFY(!wheel->isHidden());
        QTest::keyRelease(window.canvas(), Qt::Key_Q);
        QTRY_VERIFY(wheel->isHidden());
    }

    void stabilizedStrokeKeepsPressureAtTheEnd()
    {
        MainWindow w;
        w.document()->reset(QSize(200, 150), Qt::white);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.canvas()->fitToWindow();

        w.canvas()->settings().size = 40;
        w.canvas()->settings().hardness = 1.0;
        w.canvas()->setStabilizer(0.95);
        drag(w.canvas(), {20, 60}, {180, 60});

        // The delayed stabilizer segment must preserve the final pen pressure.
        // A zero-pressure endpoint incorrectly made the last part of the line taper.
        QVERIFY(pixel(w, 150, 75).lightness() < 100);
    }

    void constantStabilizerCompletesFinalSegmentWithLegacyCorrectionDisabled()
    {
        MainWindow window;
        window.document()->reset(QSize(110, 80), Qt::white);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        window.canvas()->fitToWindow();

        BrushSettings &brush = window.canvas()->settings();
        brush.size = 10.0;
        brush.hardness = 1.0;
        brush.pressureSize = false;
        brush.antialias = false;
        brush.stabilizer = 0.0;
        brush.constantStabilizer = 100.0;
        brush.fastStabilizer = 0.0;
        window.canvas()->setColor(Qt::black);
        window.canvas()->setTool(Canvas::Tool::Brush);

        const QPoint start = window.canvas()->toWidget(QPointF(15.0, 25.0)).toPoint();
        const QPoint end = window.canvas()->toWidget(QPointF(90.0, 25.0)).toPoint();
        QTest::mousePress(window.canvas(), Qt::LeftButton, Qt::NoModifier, start);
        QTest::mouseRelease(window.canvas(), Qt::LeftButton, Qt::NoModifier, end);

        QVERIFY(pixel(window, 90, 25).lightness() < 100);
    }

    void mouseReleasePositionCompletesTheFinalBrushSegment()
    {
        MainWindow window;
        window.document()->reset(QSize(100, 80), Qt::white);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        window.canvas()->fitToWindow();

        BrushSettings &brush = window.canvas()->settings();
        brush.size = 10.0;
        brush.hardness = 1.0;
        brush.pressureSize = false;
        brush.antialias = false;
        window.canvas()->setStabilizer(0.0);

        const QPoint start = window.canvas()->toWidget(QPointF(15.0, 40.0)).toPoint();
        const QPoint end = window.canvas()->toWidget(QPointF(80.0, 40.0)).toPoint();
        QTest::mousePress(window.canvas(), Qt::LeftButton, Qt::NoModifier, start);
        // Alguns dispositivos emitem o release em uma posição mais recente,
        // sem mandar um MouseMove correspondente.
        QTest::mouseRelease(window.canvas(), Qt::LeftButton, Qt::NoModifier, end);

        QVERIFY(pixel(window, 65, 40).lightness() < 100);
        QVERIFY(pixel(window, 80, 40).lightness() < 100);
    }
    void gradientToolCreatesLinearBlendAndUndo()
    {
        MainWindow w;
        w.document()->reset(QSize(120, 80), Qt::white);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.canvas()->fitToWindow();
        w.canvas()->setColor(Qt::red);
        w.canvas()->setSecondaryColor(Qt::blue);
        w.canvas()->setGradientType(Canvas::GradientType::Linear);
        w.canvas()->setTool(Canvas::Tool::Gradient);

        drag(w.canvas(), {10, 40}, {110, 40});

        const QColor first = pixel(w, 10, 40);
        const QColor middle = pixel(w, 60, 40);
        const QColor last = pixel(w, 110, 40);
        QVERIFY(first.red() > 220 && first.blue() < 40);
        QVERIFY(middle.red() > 90 && middle.blue() > 90);
        QVERIFY(last.blue() > 220 && last.red() < 40);

        w.document()->undoStack()->undo();
        QCOMPARE(pixel(w, 60, 40), QColor(Qt::white));
    }

    void abandonedDrawingCanBeRecovered()
    {
        QTemporaryDir dir;
        const QString folder = dir.filePath(QStringLiteral("recuperacao"));
        QVERIFY(QDir().mkpath(folder));
        const QString abandoned = folder + QStringLiteral("/recuperacao-antiga.aris");
        Document source;
        source.reset(QSize(30, 20), Qt::white);
        source.addLayer();
        QString error;
        QVERIFY2(FileIO::saveProject(source, abandoned, &error), qPrintable(error));

        MainWindow w;
        w.startAutoSave(folder);
        QVERIFY(w.recover(abandoned));
        QCOMPARE(w.document()->size(), QSize(30, 20));
        QCOMPARE(w.document()->layerCount(), 3);
        QVERIFY(!w.document()->undoStack()->isClean());
        QVERIFY(!QFile::exists(abandoned));
        // A cópia passou a ser desta sessão.
        QCOMPARE(QDir(folder).entryList({QStringLiteral("*.aris")}).size(), 1);
    }

    void abandonedDrawingRecoveryRestoresItsSpeedpaint()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString folder = dir.filePath(QStringLiteral("recuperacao"));
        QVERIFY(QDir().mkpath(folder));
        const QString abandoned = folder + QStringLiteral("/recuperacao-com-video.aris");

        Document source;
        source.reset(QSize(40, 30), Qt::white);
        source.addLayer();
        QString error;
        QVERIFY2(FileIO::saveProject(source, abandoned, &error), qPrintable(error));

        ProcessRecorder original;
        QImage frame(40, 30, QImage::Format_RGB32);
        frame.fill(Qt::red);
        original.addFrame(frame);
        frame.fill(Qt::blue);
        original.addFrame(frame);
        QVERIFY2(original.saveArchive(abandoned + QStringLiteral(".speedpaint"), &error),
                 qPrintable(error));

        MainWindow window;
        window.startAutoSave(folder);
        QVERIFY(window.recover(abandoned));
        QCOMPARE(window.recordedFrames(), 2);
        QVERIFY(!QFile::exists(abandoned));

        const QStringList recoveryProjects = QDir(folder).entryList(
            {QStringLiteral("recuperacao-*.aris")}, QDir::Files);
        QCOMPARE(recoveryProjects.size(), 1);
        const QString newRecoveryPath = QDir(folder).filePath(recoveryProjects.first());
        QVERIFY(QFile::exists(newRecoveryPath));
        const QString newArchivePath = newRecoveryPath + QStringLiteral(".speedpaint");
        QVERIFY(QFile::exists(newArchivePath));

        ProcessRecorder restored;
        QVERIFY2(restored.loadArchive(newArchivePath, &error), qPrintable(error));
        QCOMPARE(restored.frameCount(), 2);
        const QImage latest = restored.frameAt(1);
        QVERIFY(!latest.isNull());
        QVERIFY(latest.pixelColor(20, 15).blue() > latest.pixelColor(20, 15).red());
    }

    void abandonedDrawingRecoveryPrefersNewerPendingSpeedpaint()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString folder = directory.path();
        const QString abandoned = directory.filePath(
            QStringLiteral("recuperacao-com-temporario.aris"));

        Document source;
        source.reset(QSize(40, 30), Qt::white);
        source.addLayer();
        QString error;
        QVERIFY2(FileIO::saveProject(source, abandoned, &error), qPrintable(error));

        const QString archivePath = abandoned + QStringLiteral(".speedpaint");
        const QString pendingPath = archivePath + QStringLiteral(".pending");
        ProcessRecorder previous;
        QImage frame(40, 30, QImage::Format_RGB32);
        frame.fill(Qt::red);
        previous.addFrame(frame);
        frame.fill(Qt::green);
        previous.addFrame(frame);
        QVERIFY2(previous.saveArchive(archivePath, &error), qPrintable(error));

        QTest::qWait(30);
        ProcessRecorder staged;
        frame.fill(Qt::red);
        staged.addFrame(frame);
        frame.fill(Qt::green);
        staged.addFrame(frame);
        frame.fill(Qt::blue);
        staged.addFrame(frame);
        QVERIFY2(staged.saveArchive(pendingPath, &error), qPrintable(error));
        QVERIFY(QFileInfo(pendingPath).lastModified()
                > QFileInfo(archivePath).lastModified());

        MainWindow window;
        window.startAutoSave(folder);
        QVERIFY(window.recover(abandoned));
        QCOMPARE(window.recordedFrames(), 3);
        QVERIFY(!QFileInfo::exists(abandoned));
        QVERIFY(!QFileInfo::exists(archivePath));
        QVERIFY(!QFileInfo::exists(pendingPath));

        const QStringList recoveryProjects = QDir(folder).entryList(
            {QStringLiteral("recuperacao-*.aris")}, QDir::Files);
        QCOMPARE(recoveryProjects.size(), 1);
        const QString newRecoveryPath = QDir(folder).filePath(recoveryProjects.first());
        const QString newArchivePath = newRecoveryPath + QStringLiteral(".speedpaint");
        QVERIFY(QFileInfo(newArchivePath).isFile());

        ProcessRecorder restored;
        QVERIFY2(restored.loadArchive(newArchivePath, &error), qPrintable(error));
        QCOMPARE(restored.frameCount(), 3);
        const QColor latest = restored.frameAt(2).pixelColor(20, 15);
        QVERIFY(latest.blue() > latest.red());
    }

    void abandonedDrawingRecoveryPreservesPendingWhenTimestampsMatch()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString folder = directory.path();
        const QString abandoned = directory.filePath(
            QStringLiteral("sessao-ambigua.aris"));

        Document source;
        source.reset(QSize(40, 30), Qt::white);
        source.addLayer();
        QString error;
        QVERIFY2(FileIO::saveProject(source, abandoned, &error), qPrintable(error));

        const QString archivePath = abandoned + QStringLiteral(".speedpaint");
        const QString pendingPath = archivePath + QStringLiteral(".pending");
        QImage frame(40, 30, QImage::Format_RGB32);

        ProcessRecorder primary;
        frame.fill(Qt::red);
        primary.addFrame(frame);
        frame.fill(Qt::green);
        primary.addFrame(frame);
        QVERIFY2(primary.saveArchive(archivePath, &error), qPrintable(error));

        ProcessRecorder pending;
        frame.fill(Qt::red);
        pending.addFrame(frame);
        frame.fill(Qt::green);
        pending.addFrame(frame);
        frame.fill(Qt::blue);
        pending.addFrame(frame);
        QVERIFY2(pending.saveArchive(pendingPath, &error), qPrintable(error));

        const QDateTime sharedTimestamp = QDateTime::fromMSecsSinceEpoch(
            1700000000000LL, QTimeZone(QByteArrayLiteral("UTC")));
        QFile primaryFile(archivePath);
        QVERIFY(primaryFile.open(QIODevice::ReadWrite));
        QVERIFY(primaryFile.setFileTime(
            sharedTimestamp, QFileDevice::FileModificationTime));
        primaryFile.close();
        QFile pendingFile(pendingPath);
        QVERIFY(pendingFile.open(QIODevice::ReadWrite));
        QVERIFY(pendingFile.setFileTime(
            sharedTimestamp, QFileDevice::FileModificationTime));
        pendingFile.close();
        QCOMPARE(QFileInfo(archivePath).lastModified(),
                 QFileInfo(pendingPath).lastModified());

        MainWindow window;
        window.startAutoSave(folder);
        QVERIFY(window.recover(abandoned));

        // A sessão usa o principal, mas a origem ambígua não pode ser apagada.
        QCOMPARE(window.recordedFrames(), 2);
        QVERIFY(window.statusBar()->currentMessage().contains(
            QStringLiteral("temporário com a mesma data foi mantido")));
        QVERIFY(QFileInfo(abandoned).isFile());
        QVERIFY(QFileInfo(archivePath).isFile());
        QVERIFY(QFileInfo(pendingPath).isFile());

        const QStringList recoveryProjects = QDir(folder).entryList(
            {QStringLiteral("recuperacao-*.aris")}, QDir::Files);
        QCOMPARE(recoveryProjects.size(), 1);
        const QString newArchivePath = QDir(folder).filePath(recoveryProjects.first())
            + QStringLiteral(".speedpaint");
        ProcessRecorder transferred;
        QVERIFY2(transferred.loadArchive(newArchivePath, &error), qPrintable(error));
        QCOMPARE(transferred.frameCount(), 2);

        ProcessRecorder preservedPending;
        QVERIFY2(preservedPending.loadArchive(pendingPath, &error), qPrintable(error));
        QCOMPARE(preservedPending.frameCount(), 3);
        QVERIFY(preservedPending.frameAt(2).pixelColor(20, 15).blue()
                > preservedPending.frameAt(2).pixelColor(20, 15).red());
    }

    void abandonedDrawingRecoveryIgnoresInvalidNewerPendingSpeedpaint()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString folder = directory.filePath(QStringLiteral("recovery"));
        QVERIFY(QDir().mkpath(folder));
        const QString abandoned = directory.filePath(
            QStringLiteral("abandoned-session.aris"));

        Document source;
        source.reset(QSize(40, 30), Qt::white);
        source.addLayer();
        QString error;
        QVERIFY2(FileIO::saveProject(source, abandoned, &error), qPrintable(error));

        const QString archivePath = abandoned + QStringLiteral(".speedpaint");
        ProcessRecorder original;
        QImage frame(40, 30, QImage::Format_RGB32);
        frame.fill(Qt::red);
        original.addFrame(frame);
        frame.fill(Qt::green);
        original.addFrame(frame);
        QVERIFY2(original.saveArchive(archivePath, &error), qPrintable(error));

        QTest::qWait(30);
        const QString pendingPath = archivePath + QStringLiteral(".pending");
        QFile corruptPending(pendingPath);
        QVERIFY(corruptPending.open(QIODevice::WriteOnly));
        QCOMPARE(corruptPending.write("truncated speedpaint"), qint64(20));
        corruptPending.close();
        QVERIFY(QFileInfo(pendingPath).lastModified()
                > QFileInfo(archivePath).lastModified());

        MainWindow window;
        window.startAutoSave(folder);
        QVERIFY(window.recover(abandoned));
        QCOMPARE(window.recordedFrames(), 2);
        QVERIFY(window.statusBar()->currentMessage().contains(
            QStringLiteral("temporária inválida")));

        const QStringList recoveryProjects = QDir(folder).entryList(
            {QStringLiteral("recuperacao-*.aris")}, QDir::Files);
        QCOMPARE(recoveryProjects.size(), 1);
        const QString newArchive = QDir(folder).filePath(recoveryProjects.first())
            + QStringLiteral(".speedpaint");
        ProcessRecorder restored;
        QVERIFY2(restored.loadArchive(newArchive, &error), qPrintable(error));
        QCOMPARE(restored.frameCount(), 2);
        const QColor latest = restored.frameAt(1).pixelColor(20, 15);
        QVERIFY(latest.green() > latest.red());
        QVERIFY(!QFile::exists(abandoned));
        QVERIFY(!QFile::exists(archivePath));
        QVERIFY(!QFile::exists(pendingPath));
    }

    void abandonedDrawingRecoveryKeepsOriginalWhenTransferCannotBeSaved()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString abandoned = directory.filePath(QStringLiteral("crashed-session.aris"));

        Document source;
        source.reset(QSize(40, 30), Qt::white);
        source.addLayer();
        QString error;
        QVERIFY2(FileIO::saveProject(source, abandoned, &error), qPrintable(error));

        ProcessRecorder original;
        QImage frame(40, 30, QImage::Format_RGB32);
        frame.fill(Qt::red);
        original.addFrame(frame);
        frame.fill(Qt::blue);
        original.addFrame(frame);
        const QString archivePath = abandoned + QStringLiteral(".speedpaint");
        QVERIFY2(original.saveArchive(archivePath, &error), qPrintable(error));

        const QString blockedFolder = directory.filePath(QStringLiteral("not-a-folder"));
        QFile blocker(blockedFolder);
        QVERIFY(blocker.open(QIODevice::WriteOnly));
        QCOMPARE(blocker.write("file"), qint64(4));
        blocker.close();

        MainWindow window;
        window.startAutoSave(blockedFolder);
        QVERIFY(window.recover(abandoned));
        QCOMPARE(window.recordedFrames(), 2);

        // A cópia da sessão anterior só pode ser descartada depois da nova
        // recuperação estar salva e protegida por sua trava.
        QVERIFY(QFile::exists(abandoned));
        QVERIFY(QFile::exists(archivePath));
        ProcessRecorder preserved;
        QVERIFY2(preserved.loadArchive(archivePath, &error), qPrintable(error));
        QCOMPARE(preserved.frameCount(), 2);
    }

    void abandonedDrawingRecoveryFallsBackToValidPendingSpeedpaint()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString folder = directory.filePath(QStringLiteral("recovery"));
        QVERIFY(QDir().mkpath(folder));
        const QString abandoned = directory.filePath(QStringLiteral("crashed-session-pending.aris"));

        Document source;
        source.reset(QSize(40, 30), Qt::white);
        source.addLayer();
        QString error;
        QVERIFY2(FileIO::saveProject(source, abandoned, &error), qPrintable(error));

        const QString archivePath = abandoned + QStringLiteral(".speedpaint");
        QFile corrupt(archivePath);
        QVERIFY(corrupt.open(QIODevice::WriteOnly));
        QCOMPARE(corrupt.write("truncated speedpaint"), qint64(20));
        corrupt.close();

        ProcessRecorder stagedRecorder;
        QImage frame(40, 30, QImage::Format_RGB32);
        frame.fill(Qt::red);
        stagedRecorder.addFrame(frame);
        frame.fill(Qt::blue);
        stagedRecorder.addFrame(frame);
        const QString pendingPath = archivePath + QStringLiteral(".pending");
        QVERIFY2(stagedRecorder.saveArchive(pendingPath, &error), qPrintable(error));

        MainWindow window;
        window.startAutoSave(folder);
        QVERIFY(window.recover(abandoned));
        QCOMPARE(window.recordedFrames(), 2);
        QVERIFY(!QFile::exists(abandoned));
        QVERIFY(!QFile::exists(archivePath));
        QVERIFY(!QFile::exists(pendingPath));

        const QStringList recoveryProjects = QDir(folder).entryList(
            {QStringLiteral("recuperacao-*.aris")}, QDir::Files);
        QCOMPARE(recoveryProjects.size(), 1);
        const QString newArchive = QDir(folder).filePath(recoveryProjects.first())
            + QStringLiteral(".speedpaint");
        ProcessRecorder restored;
        QVERIFY2(restored.loadArchive(newArchive, &error), qPrintable(error));
        QCOMPARE(restored.frameCount(), 2);
        const QImage latest = restored.frameAt(1);
        QVERIFY(latest.pixelColor(20, 15).blue() > latest.pixelColor(20, 15).red());
    }

    void abandonedDrawingRecoverySurvivesCorruptedSpeedpaint()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString folder = directory.filePath(QStringLiteral("recovery"));
        QVERIFY(QDir().mkpath(folder));
        const QString abandoned = directory.filePath(QStringLiteral("crashed-session.aris"));

        Document source;
        source.reset(QSize(40, 30), Qt::white);
        source.addLayer();
        QString error;
        QVERIFY2(FileIO::saveProject(source, abandoned, &error), qPrintable(error));

        const QString corruptArchive = abandoned + QStringLiteral(".speedpaint");
        QFile corrupt(corruptArchive);
        QVERIFY(corrupt.open(QIODevice::WriteOnly));
        QCOMPARE(corrupt.write("truncated speedpaint"), qint64(20));
        corrupt.close();

        MainWindow window;
        window.startAutoSave(folder);
        QVERIFY(window.recover(abandoned));
        QCOMPARE(window.document()->size(), QSize(40, 30));
        QCOMPARE(window.document()->layerCount(), 3);
        QVERIFY(window.recordedFrames() <= 1);
        QVERIFY(!QFile::exists(abandoned));

        // O desenho continua recuperável mesmo sem um Speedpaint válido.
        const QStringList recoveryProjects = QDir(folder).entryList(
            {QStringLiteral("recuperacao-*.aris")}, QDir::Files);
        QCOMPARE(recoveryProjects.size(), 1);
        const QString newRecoveryPath = QDir(folder).filePath(recoveryProjects.first());
        QVERIFY(QFile::exists(newRecoveryPath));
        QVERIFY(!QFile::exists(newRecoveryPath + QStringLiteral(".speedpaint")));
        QVERIFY(!QFile::exists(corruptArchive));
    }

    void openingProjectWithFoldersKeepsLayersAndFolders()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("pastas.aris"));
        Document source;
        source.reset(QSize(40, 30), Qt::white);
        QVERIFY(source.createGroup({0, 1}, QStringLiteral("Pasta")));
        QString error;
        QVERIFY2(FileIO::saveProject(source, path, &error), qPrintable(error));

        MainWindow w;
        w.openPath(path);
        QCOMPARE(w.document()->size(), QSize(40, 30));
        QCOMPARE(w.document()->groups().size(), 1);
        QCOMPARE(w.document()->layer(0).groupId, w.document()->groups().first().id);
    }

    void artworkViewerOffersPlaybackExportAndEditing()
    {
        QImage artwork(200, 120, QImage::Format_RGB32);
        artwork.fill(Qt::white);
        ArtworkViewerDialog viewer(QStringLiteral("Ilustração"), artwork,
                                   QSize(200, 120), QDateTime::currentDateTime(),
                                   true);
        auto *play = viewer.findChild<QPushButton *>(
            QStringLiteral("artworkViewerPlayButton"));
        auto *exportButton = viewer.findChild<QPushButton *>(
            QStringLiteral("artworkViewerExportButton"));
        auto *edit = viewer.findChild<QPushButton *>(
            QStringLiteral("artworkViewerEditButton"));
        QVERIFY(play);
        QVERIFY(exportButton);
        QVERIFY(edit);
        QVERIFY(play->isEnabled());
        QVERIFY(exportButton->isEnabled());

        play->click();
        QCOMPARE(viewer.requestedAction(), ArtworkViewerDialog::Action::PlaySpeedpaint);
    }

    void artworkViewerDisablesPlaybackWithoutARecording()
    {
        QImage artwork(200, 120, QImage::Format_RGB32);
        artwork.fill(Qt::white);
        ArtworkViewerDialog viewer(QStringLiteral("Ilustração"), artwork,
                                   QSize(200, 120), QDateTime::currentDateTime(),
                                   false);
        auto *play = viewer.findChild<QPushButton *>(
            QStringLiteral("artworkViewerPlayButton"));
        auto *exportButton = viewer.findChild<QPushButton *>(
            QStringLiteral("artworkViewerExportButton"));
        QVERIFY(play);
        QVERIFY(exportButton);
        QVERIFY(!play->isEnabled());
        QVERIFY(!exportButton->isEnabled());
    }

    void speedpaintCapturesFastCompletedStrokeImmediately()
    {
        MainWindow window;
        window.document()->reset(QSize(200, 100), Qt::white);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        window.canvas()->fitToWindow();

        auto *record = window.findChild<QAction *>(
            QStringLiteral("recordProcessAction"));
        QVERIFY(record);
        record->setChecked(true);
        const int framesBeforeStroke = window.recordedFrames();
        QVERIFY(framesBeforeStroke >= 1);

        Canvas *canvas = window.canvas();
        canvas->setTool(Canvas::Tool::Brush);
        canvas->settings().size = 18;
        canvas->settings().hardness = 1.0;
        canvas->setColor(Qt::black);

        // Este gesto é enviado sem espera: o temporizador de 125 ms não tem
        // oportunidade de capturar um quadro intermediário.
        drag(canvas, QPointF(20, 50), QPointF(180, 50));

        // O estado final precisa ser gravado no próprio encerramento do traço.
        QCOMPARE(window.recordedFrames(), framesBeforeStroke + 1);
        record->setChecked(false);
    }

    void completedStrokeIsPersistedToRecoveryWithoutWaitingForPeriodicAutosave()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString recoveryFolder = directory.path();
        QString recoveryPath;

        {
            MainWindow window;
            window.initializeNewDocument(QSize(200, 100), Qt::white);
            window.startAutoSave(recoveryFolder, 60000);
            window.show();
            QVERIFY(QTest::qWaitForWindowExposed(&window));
            window.canvas()->fitToWindow();
            window.canvas()->setTool(Canvas::Tool::Brush);
            window.canvas()->settings().size = 18;
            window.canvas()->settings().hardness = 1.0;
            window.canvas()->setColor(Qt::black);

            const QPoint strokeStart = window.canvas()
                ->toWidget(QPointF(20, 50)).toPoint();
            const QPoint strokeEnd = window.canvas()
                ->toWidget(QPointF(180, 50)).toPoint();
            QTest::mousePress(window.canvas(), Qt::LeftButton,
                              Qt::NoModifier, strokeStart);
            QTest::qWait(20); // separa o checkpoint do estado inicial
            QMouseEvent strokeMove(QEvent::MouseMove, strokeEnd,
                                   window.canvas()->mapToGlobal(strokeEnd),
                                   Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(window.canvas(), &strokeMove);
            QTest::mouseRelease(window.canvas(), Qt::LeftButton,
                                Qt::NoModifier, strokeEnd);

            // O timer periódico está configurado para 60 s. O arquivo precisa
            // surgir pelo salvamento curto disparado ao concluir o traço.
            QTRY_VERIFY_WITH_TIMEOUT(([&] {
                const QStringList projects = QDir(recoveryFolder).entryList(
                    {QStringLiteral("recuperacao-*.aris")}, QDir::Files);
                for (const QString &project : projects) {
                    const QString candidate = QDir(recoveryFolder).filePath(project);
                    if (QFileInfo(candidate).isFile()
                        && QFileInfo(candidate + QStringLiteral(".speedpaint")).isFile()) {
                        recoveryPath = candidate;
                        return true;
                    }
                }
                return false;
            })(), 7000);
        }

        QVERIFY(!recoveryPath.isEmpty());
        QVERIFY(AutoSave::orphans(recoveryFolder).contains(recoveryPath));

        ProcessRecorder restored;
        QString error;
        QVERIFY2(restored.loadArchive(
            recoveryPath + QStringLiteral(".speedpaint"), &error), qPrintable(error));
        QVERIFY(restored.frameCount() >= 2);
        QVERIFY(restored.projectSnapshotCount() >= 2);

        Document recovered;
        QVERIFY2(FileIO::loadProject(recovered, recoveryPath, &error), qPrintable(error));
        QVERIFY(recovered.layerCount() >= 2);
        AutoSave::discard(recoveryPath);
        QVERIFY(!QFileInfo::exists(recoveryPath));
    }

    void unsavedSpeedpaintIsProtectedWhenOpeningAnotherProject()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString currentPath = directory.filePath(QStringLiteral("Atual.aris"));
        const QString nextPath = directory.filePath(QStringLiteral("Proximo.aris"));

        Document source;
        source.reset(QSize(200, 100), Qt::white);
        QString error;
        QVERIFY2(FileIO::saveProject(source, currentPath, &error), qPrintable(error));
        source.reset(QSize(48, 36), Qt::white);
        QVERIFY2(FileIO::saveProject(source, nextPath, &error), qPrintable(error));

        MainWindow window;
        window.openPath(currentPath);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        window.canvas()->fitToWindow();
        window.canvas()->setTool(Canvas::Tool::Brush);
        drag(window.canvas(), QPointF(20, 30), QPointF(180, 30));
        QTRY_VERIFY(window.recordedFrames() >= 2);

        // Desfaz o traço até o documento voltar ao estado salvo, mas a gravação
        // ainda contém o processo que foi desfeito e continua sem ser salva.
        window.document()->undoStack()->undo();
        QTRY_VERIFY(window.document()->undoStack()->isClean());
        QVERIFY(window.recordedFrames() >= 2);
        QVERIFY(window.isWindowModified());

        bool confirmationShown = false;
        QTimer::singleShot(0, &window, [&confirmationShown] {
            for (QWidget *widget : QApplication::topLevelWidgets()) {
                auto *box = qobject_cast<QMessageBox *>(widget);
                if (!box || box->windowTitle() != QStringLiteral("Alterações não salvas"))
                    continue;
                confirmationShown = true;
                for (QAbstractButton *button : box->buttons()) {
                    if (button->text() == QStringLiteral("Cancelar")) {
                        button->click();
                        return;
                    }
                }
            }
        });

        window.openPath(nextPath);
        QVERIFY(confirmationShown);
        QCOMPARE(window.document()->size(), QSize(200, 100));
        QVERIFY(window.document()->undoStack()->isClean());
        QVERIFY(window.recordedFrames() >= 2);
    }

    void cancellingCloseKeepsSpeedpaintRecordingActiveAndExcludesDialogTime()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString projectPath = directory.filePath(QStringLiteral("close-cancel.aris"));

        Document source;
        source.reset(QSize(220, 110), Qt::white);
        QString error;
        QVERIFY2(FileIO::saveProject(source, projectPath, &error), qPrintable(error));

        MainWindow window;
        window.openPath(projectPath);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        Canvas *canvas = window.canvas();
        canvas->setTool(Canvas::Tool::Brush);
        canvas->settings().size = 18;
        canvas->settings().hardness = 1.0;
        canvas->setColor(Qt::black);

        auto drawTimedStroke = [canvas](int y) {
            const QPoint start = canvas->toWidget(QPointF(25, y)).toPoint();
            const QPoint end = canvas->toWidget(QPointF(195, y)).toPoint();
            QTest::mousePress(canvas, Qt::LeftButton, Qt::NoModifier, start);
            for (int step = 1; step <= 6; ++step) {
                const QPoint point(
                    start.x() + (end.x() - start.x()) * step / 6,
                    start.y() + (end.y() - start.y()) * step / 6);
                QMouseEvent move(QEvent::MouseMove, point, canvas->mapToGlobal(point),
                                 Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
                QApplication::sendEvent(canvas, &move);
                QTest::qWait(30);
            }
            QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, end);
        };

        auto *record = window.findChild<QAction *>(
            QStringLiteral("recordProcessAction"));
        QVERIFY(record);
        QVERIFY(record->isChecked());

        drawTimedStroke(28);
        QTRY_VERIFY(window.recordedFrames() >= 2);
        const int framesBeforeClose = window.recordedFrames();

        bool confirmationShown = false;
        QTimer::singleShot(0, &window, [&confirmationShown] {
            for (QWidget *widget : QApplication::topLevelWidgets()) {
                auto *box = qobject_cast<QMessageBox *>(widget);
                if (!box || box->windowTitle() != QStringLiteral("Alterações não salvas"))
                    continue;
                confirmationShown = true;
                for (QAbstractButton *button : box->buttons()) {
                    if (button->text() == QStringLiteral("Cancelar")) {
                        button->click();
                        return;
                    }
                }
            }
        });

        QVERIFY(!window.close());
        QVERIFY(confirmationShown);
        QVERIFY(window.isVisible());
        QVERIFY(record->isChecked());
        QCOMPARE(window.recordedFrames(), framesBeforeClose);

        // O tempo gasto sem desenhar depois de cancelar o fechamento não deve
        // entrar na duração nem gerar quadros por conta própria.
        QTest::qWait(500);
        QCOMPARE(window.recordedFrames(), framesBeforeClose);

        // O próximo gesto precisa iniciar outro segmento de captura normalmente.
        drawTimedStroke(78);
        QTRY_VERIFY(window.recordedFrames() > framesBeforeClose);
        record->setChecked(false);

        QAction *saveAction = nullptr;
        for (QAction *action : window.findChildren<QAction *>()) {
            if (action->text() == QStringLiteral("Salvar")) {
                saveAction = action;
                break;
            }
        }
        QVERIFY(saveAction);
        saveAction->trigger();

        ProcessRecorder restored;
        QVERIFY2(restored.loadArchive(projectPath + QStringLiteral(".speedpaint"),
                                      &error), qPrintable(error));
        QVERIFY(restored.frameCount() > framesBeforeClose);
        for (int i = 1; i < restored.frameCount(); ++i)
            QVERIFY(restored.timestampAt(i) > restored.timestampAt(i - 1));
        QVERIFY2(restored.durationMs() < 700,
                 qPrintable(QStringLiteral("Duração após cancelar fechamento: %1 ms")
                                .arg(restored.durationMs())));
    }

    void closingWithSaveReopensProjectAndCompleteSpeedpaint()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString projectPath = directory.filePath(QStringLiteral("close-save.aris"));

        Document source;
        source.reset(QSize(220, 110), Qt::white);
        QString error;
        QVERIFY2(FileIO::saveProject(source, projectPath, &error), qPrintable(error));

        MainWindow window;
        window.openPath(projectPath);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        Canvas *canvas = window.canvas();
        canvas->setTool(Canvas::Tool::Brush);
        canvas->settings().size = 18;
        canvas->settings().hardness = 1.0;
        canvas->setColor(Qt::black);

        const QPoint start = canvas->toWidget(QPointF(25, 55)).toPoint();
        const QPoint end = canvas->toWidget(QPointF(195, 55)).toPoint();
        QTest::mousePress(canvas, Qt::LeftButton, Qt::NoModifier, start);
        for (int step = 1; step <= 6; ++step) {
            const QPoint point(
                start.x() + (end.x() - start.x()) * step / 6,
                start.y() + (end.y() - start.y()) * step / 6);
            QMouseEvent move(QEvent::MouseMove, point, canvas->mapToGlobal(point),
                             Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(canvas, &move);
            QTest::qWait(30);
        }
        QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, end);
        QTRY_VERIFY(window.recordedFrames() >= 2);

        bool saveSelected = false;
        QTimer::singleShot(0, &window, [&saveSelected] {
            for (QWidget *widget : QApplication::topLevelWidgets()) {
                auto *box = qobject_cast<QMessageBox *>(widget);
                if (!box || box->windowTitle() != QStringLiteral("Alterações não salvas"))
                    continue;
                for (QAbstractButton *button : box->buttons()) {
                    if (button->text() == QStringLiteral("Salvar")) {
                        saveSelected = true;
                        button->click();
                        return;
                    }
                }
            }
        });

        QVERIFY(window.close());
        QVERIFY(saveSelected);
        QVERIFY(!window.isVisible());
        QVERIFY(QFileInfo::exists(projectPath));
        const QString archivePath = projectPath + QStringLiteral(".speedpaint");
        QVERIFY(QFileInfo::exists(archivePath));

        ProcessRecorder savedRecording;
        QVERIFY2(savedRecording.loadArchive(archivePath, &error), qPrintable(error));
        QVERIFY(savedRecording.frameCount() >= 2);
        const QImage lastFrame = savedRecording.frameAt(savedRecording.frameCount() - 1);
        QVERIFY(!lastFrame.isNull());
        QVERIFY(lastFrame.pixelColor(110, 55).red() < 100);

        MainWindow reopened;
        reopened.openPath(projectPath);
        QCOMPARE(reopened.recordedFrames(), savedRecording.frameCount());
        QVERIFY(reopened.canvas()->speedpaintFrame().pixelColor(110, 55).red() < 100);
        QCOMPARE(savedRecording.timestampAt(0), qint64(0));
        for (int i = 1; i < savedRecording.frameCount(); ++i)
            QVERIFY(savedRecording.timestampAt(i) > savedRecording.timestampAt(i - 1));
    }

    void saveAsKeepsWrittenProjectPathWhenSpeedpaintCommitFails()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString projectPath = directory.filePath(QStringLiteral("Destino.aris"));
        const QString blockedArchivePath = projectPath + QStringLiteral(".speedpaint");
        QVERIFY(QDir().mkpath(blockedArchivePath));

        MainWindow window;
        window.initializeNewDocument(QSize(180, 100), Qt::white);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        window.canvas()->setTool(Canvas::Tool::Brush);
        window.canvas()->settings().size = 18;
        window.canvas()->settings().hardness = 1.0;
        window.canvas()->setColor(Qt::black);
        drag(window.canvas(), QPointF(20, 50), QPointF(160, 50));
        QTRY_VERIFY(window.recordedFrames() >= 2);

        auto *saveAsAction = static_cast<QAction *>(nullptr);
        auto *saveAction = static_cast<QAction *>(nullptr);
        for (QAction *action : window.findChildren<QAction *>()) {
            if (action->text() == QStringLiteral("Salvar como…"))
                saveAsAction = action;
            else if (action->text() == QStringLiteral("Salvar"))
                saveAction = action;
        }
        QVERIFY(saveAsAction);
        QVERIFY(saveAction);

        bool fileDialogShown = false;
        bool warningShown = false;
        QTimer::singleShot(0, &window, [&] {
            auto *dialog = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
            if (!dialog)
                return;
            fileDialogShown = true;
            dialog->selectFile(projectPath);
            auto *buttons = dialog->findChild<QDialogButtonBox *>();
            if (!buttons)
                return;
            auto *confirm = buttons->button(QDialogButtonBox::Save);
            if (!confirm)
                return;

            QTimer::singleShot(0, &window, [&] {
                for (QWidget *widget : QApplication::topLevelWidgets()) {
                    auto *warning = qobject_cast<QMessageBox *>(widget);
                    if (!warning
                        || warning->windowTitle()
                            != QStringLiteral("Não foi possível atualizar o Speedpaint"))
                        continue;
                    warningShown = true;
                    warning->accept();
                    return;
                }
            });
            confirm->click();
        });

        saveAsAction->trigger();
        QVERIFY(fileDialogShown);
        QVERIFY(warningShown);
        QVERIFY(QFileInfo(projectPath).isFile());
        QVERIFY(window.windowTitle().contains(QStringLiteral("Destino.aris")));
        QVERIFY(window.isWindowModified());

        // O arquivo preparado precisa sobreviver à falha de confirmação.
        const QString pendingArchivePath = blockedArchivePath
            + QStringLiteral(".pending");
        QVERIFY(QFileInfo(pendingArchivePath).isFile());
        ProcessRecorder staged;
        QString stagedError;
        QVERIFY2(staged.loadArchive(pendingArchivePath, &stagedError),
                 qPrintable(stagedError));
        QVERIFY(staged.frameCount() >= 2);

        // Depois que o destino auxiliar deixa de bloquear a gravação, Salvar
        // deve concluir o par no mesmo projeto, não voltar ao caminho anterior.
        QDir blockedArchiveDirectory(blockedArchivePath);
        QVERIFY(blockedArchiveDirectory.removeRecursively());
        saveAction->trigger();

        const QString archivePath = projectPath + QStringLiteral(".speedpaint");
        QVERIFY(QFileInfo(archivePath).isFile());
        QVERIFY(!QFileInfo::exists(pendingArchivePath));
        ProcessRecorder restored;
        QString error;
        QVERIFY2(restored.loadArchive(archivePath, &error), qPrintable(error));
        QVERIFY(restored.frameCount() >= 2);
    }

    void openingProjectRecoversValidPendingSpeedpaintWhenPrimaryIsCorrupt()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString projectPath = directory.filePath(
            QStringLiteral("pending-recovery.aris"));

        Document source;
        source.reset(QSize(80, 60), Qt::white);
        QString error;
        QVERIFY2(FileIO::saveProject(source, projectPath, &error), qPrintable(error));

        const QString archivePath = projectPath + QStringLiteral(".speedpaint");
        QFile corruptArchive(archivePath);
        QVERIFY(corruptArchive.open(QIODevice::WriteOnly));
        QCOMPARE(corruptArchive.write("corrupted primary archive"), qint64(25));
        corruptArchive.close();

        ProcessRecorder staged;
        QImage frame(80, 60, QImage::Format_RGB32);
        frame.fill(Qt::red);
        staged.addFrame(frame);
        frame.fill(Qt::blue);
        staged.addFrame(frame);
        const QString pendingPath = archivePath + QStringLiteral(".pending");
        QVERIFY2(staged.saveArchive(pendingPath, &error), qPrintable(error));

        MainWindow window;
        window.openPath(projectPath);

        QCOMPARE(window.recordedFrames(), 2);
        QVERIFY(!window.isWindowModified());
        QVERIFY(QFileInfo::exists(archivePath));
        QVERIFY(!QFileInfo::exists(pendingPath));

        ProcessRecorder restored;
        QVERIFY2(restored.loadArchive(archivePath, &error), qPrintable(error));
        QCOMPARE(restored.frameCount(), 2);
        const QColor latest = restored.frameAt(1).pixelColor(40, 30);
        QVERIFY(latest.blue() > latest.red());

        auto *playback = window.findChild<QAction *>(
            QStringLiteral("viewSpeedpaintAction"));
        QVERIFY(playback);
        QVERIFY(playback->isEnabled());

        // A ilustração aberta continua sendo o projeto salvo. Os quadros
        // recuperados pertencem à reprodução, não substituem o canvas atual.
        const QColor projectPixel = window.document()->composite().pixelColor(40, 30);
        QVERIFY(projectPixel.red() > 240);
        QVERIFY(projectPixel.green() > 240);
        QVERIFY(projectPixel.blue() > 240);
    }

    void openingProjectPrefersNewerPendingSpeedpaintWhenPrimaryIsValid()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString projectPath = directory.filePath(
            QStringLiteral("newer-pending.aris"));

        Document document;
        document.reset(QSize(80, 60), Qt::white);
        QString error;
        QVERIFY2(FileIO::saveProject(document, projectPath, &error), qPrintable(error));

        const QString archivePath = projectPath + QStringLiteral(".speedpaint");
        ProcessRecorder previous;
        QImage frame(80, 60, QImage::Format_RGB32);
        frame.fill(Qt::red);
        previous.addFrame(frame);
        frame.fill(Qt::green);
        previous.addFrame(frame);
        QVERIFY2(previous.saveArchive(archivePath, &error), qPrintable(error));

        // Garante que o temporário represente uma tentativa posterior ao
        // arquivo principal, como ocorre quando o processo é interrompido
        // entre a preparação e a confirmação do novo Speedpaint.
        QTest::qWait(30);
        ProcessRecorder staged;
        frame.fill(Qt::red);
        staged.addFrame(frame);
        frame.fill(Qt::green);
        staged.addFrame(frame);
        frame.fill(Qt::blue);
        staged.addFrame(frame);
        const QString pendingPath = archivePath + QStringLiteral(".pending");
        QVERIFY2(staged.saveArchive(pendingPath, &error), qPrintable(error));
        QVERIFY(QFileInfo(pendingPath).lastModified()
                > QFileInfo(archivePath).lastModified());

        MainWindow window;
        window.openPath(projectPath);

        QCOMPARE(window.recordedFrames(), 3);
        QVERIFY(!window.isWindowModified());
        QVERIFY(QFileInfo(archivePath).isFile());
        QVERIFY(!QFileInfo::exists(pendingPath));

        ProcessRecorder restored;
        QVERIFY2(restored.loadArchive(archivePath, &error), qPrintable(error));
        QCOMPARE(restored.frameCount(), 3);
        const QColor latest = restored.frameAt(2).pixelColor(40, 30);
        QVERIFY(latest.blue() > latest.red());
    }

    void openingProjectKeepsValidPrimaryAndWarnsAboutInvalidNewerPendingSpeedpaint()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString projectPath = directory.filePath(
            QStringLiteral("invalid-newer-pending.aris"));

        Document document;
        document.reset(QSize(80, 60), Qt::white);
        QString error;
        QVERIFY2(FileIO::saveProject(document, projectPath, &error), qPrintable(error));

        const QString archivePath = projectPath + QStringLiteral(".speedpaint");
        ProcessRecorder original;
        QImage frame(80, 60, QImage::Format_RGB32);
        frame.fill(Qt::red);
        original.addFrame(frame);
        frame.fill(Qt::green);
        original.addFrame(frame);
        QVERIFY2(original.saveArchive(archivePath, &error), qPrintable(error));

        QTest::qWait(30);
        const QString pendingPath = archivePath + QStringLiteral(".pending");
        QFile corruptPending(pendingPath);
        QVERIFY(corruptPending.open(QIODevice::WriteOnly));
        QCOMPARE(corruptPending.write("truncated speedpaint"), qint64(20));
        corruptPending.close();
        QVERIFY(QFileInfo(pendingPath).lastModified()
                > QFileInfo(archivePath).lastModified());

        MainWindow window;
        window.openPath(projectPath);

        QCOMPARE(window.recordedFrames(), 2);
        QVERIFY(window.statusBar()->currentMessage().contains(
            QStringLiteral("temporário mais recente está inválido")));
        QVERIFY(QFileInfo(archivePath).isFile());
        QVERIFY(QFileInfo(pendingPath).isFile());

        ProcessRecorder restored;
        QVERIFY2(restored.loadArchive(archivePath, &error), qPrintable(error));
        QCOMPARE(restored.frameCount(), 2);
        const QColor latest = restored.frameAt(1).pixelColor(40, 30);
        QVERIFY(latest.green() > latest.red());
    }

    void openingProjectPreservesPrimaryAndPendingWhenTimestampsMatch()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString projectPath = directory.filePath(
            QStringLiteral("matching-timestamps.aris"));

        Document document;
        document.reset(QSize(80, 60), Qt::white);
        QString error;
        QVERIFY2(FileIO::saveProject(document, projectPath, &error), qPrintable(error));

        const QString archivePath = projectPath + QStringLiteral(".speedpaint");
        const QString pendingPath = archivePath + QStringLiteral(".pending");

        ProcessRecorder primary;
        QImage frame(80, 60, QImage::Format_RGB32);
        frame.fill(Qt::red);
        primary.addFrame(frame);
        frame.fill(Qt::green);
        primary.addFrame(frame);
        QVERIFY2(primary.saveArchive(archivePath, &error), qPrintable(error));

        ProcessRecorder pending;
        frame.fill(Qt::red);
        pending.addFrame(frame);
        frame.fill(Qt::green);
        pending.addFrame(frame);
        frame.fill(Qt::blue);
        pending.addFrame(frame);
        QVERIFY2(pending.saveArchive(pendingPath, &error), qPrintable(error));

        // Quando o sistema de arquivos não permite distinguir a ordem,
        // a aplicação deve manter os dois arquivos em vez de adivinhar.
        const QDateTime sharedTimestamp = QDateTime::fromMSecsSinceEpoch(
            1700000000000LL, QTimeZone(QByteArrayLiteral("UTC")));
        QFile primaryFile(archivePath);
        QVERIFY(primaryFile.open(QIODevice::ReadWrite));
        QVERIFY(primaryFile.setFileTime(
            sharedTimestamp, QFileDevice::FileModificationTime));
        primaryFile.close();
        QFile pendingFile(pendingPath);
        QVERIFY(pendingFile.open(QIODevice::ReadWrite));
        QVERIFY(pendingFile.setFileTime(
            sharedTimestamp, QFileDevice::FileModificationTime));
        pendingFile.close();
        QCOMPARE(QFileInfo(archivePath).lastModified(),
                 QFileInfo(pendingPath).lastModified());

        MainWindow window;
        window.openPath(projectPath);

        QCOMPARE(window.recordedFrames(), 2);
        QVERIFY(window.statusBar()->currentMessage().contains(
            QStringLiteral("temporário com a mesma data foi mantido")));
        QVERIFY(QFileInfo(archivePath).isFile());
        QVERIFY(QFileInfo(pendingPath).isFile());

        ProcessRecorder restoredPrimary;
        QVERIFY2(restoredPrimary.loadArchive(archivePath, &error), qPrintable(error));
        QCOMPARE(restoredPrimary.frameCount(), 2);
        const QColor primaryLatest = restoredPrimary.frameAt(1).pixelColor(40, 30);
        QVERIFY(primaryLatest.green() > primaryLatest.red());

        ProcessRecorder preservedPending;
        QVERIFY2(preservedPending.loadArchive(pendingPath, &error), qPrintable(error));
        QCOMPARE(preservedPending.frameCount(), 3);
        const QColor pendingLatest = preservedPending.frameAt(2).pixelColor(40, 30);
        QVERIFY(pendingLatest.blue() > pendingLatest.red());
    }

    void openingProjectKeepsNewerPrimaryWhenPendingIsOlder()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString projectPath = directory.filePath(
            QStringLiteral("older-pending.aris"));

        Document document;
        document.reset(QSize(80, 60), Qt::white);
        QString error;
        QVERIFY2(FileIO::saveProject(document, projectPath, &error), qPrintable(error));

        const QString archivePath = projectPath + QStringLiteral(".speedpaint");
        const QString pendingPath = archivePath + QStringLiteral(".pending");
        ProcessRecorder stalePending;
        QImage frame(80, 60, QImage::Format_RGB32);
        frame.fill(Qt::red);
        stalePending.addFrame(frame);
        frame.fill(Qt::green);
        stalePending.addFrame(frame);
        frame.fill(Qt::blue);
        stalePending.addFrame(frame);
        QVERIFY2(stalePending.saveArchive(pendingPath, &error), qPrintable(error));

        QTest::qWait(30);
        ProcessRecorder currentArchive;
        frame.fill(Qt::red);
        currentArchive.addFrame(frame);
        frame.fill(Qt::yellow);
        currentArchive.addFrame(frame);
        QVERIFY2(currentArchive.saveArchive(archivePath, &error), qPrintable(error));
        QVERIFY(QFileInfo(archivePath).lastModified()
                > QFileInfo(pendingPath).lastModified());

        MainWindow window;
        window.openPath(projectPath);

        QCOMPARE(window.recordedFrames(), 2);
        QVERIFY(!window.isWindowModified());
        QVERIFY(QFileInfo(pendingPath).isFile());

        // O principal continua sendo reproduzido, mas o temporário anterior
        // permanece íntegro como cópia até uma gravação confirmar a substituição.
        ProcessRecorder preservedPending;
        QVERIFY2(preservedPending.loadArchive(pendingPath, &error), qPrintable(error));
        QCOMPARE(preservedPending.frameCount(), 3);
        const QColor preservedLatest = preservedPending.frameAt(2).pixelColor(40, 30);
        QVERIFY(preservedLatest.blue() > preservedLatest.red());

        ProcessRecorder restored;
        QVERIFY2(restored.loadArchive(archivePath, &error), qPrintable(error));
        QCOMPARE(restored.frameCount(), 2);
        const QColor latest = restored.frameAt(1).pixelColor(40, 30);
        QVERIFY(latest.red() > 200);
        QVERIFY(latest.green() > 200);
        QVERIFY(latest.blue() < 80);
    }

    void openingProjectRestoresItsSpeedpaintRecording()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString projectPath = directory.filePath(QStringLiteral("Ilustracao.aris"));

        Document document;
        document.reset(QSize(64, 48), Qt::white);
        QString error;
        QVERIFY2(FileIO::saveProject(document, projectPath, &error), qPrintable(error));

        ProcessRecorder recording;
        QImage frame(64, 48, QImage::Format_RGB32);
        frame.fill(Qt::red);
        recording.addFrame(frame);
        frame.fill(Qt::blue);
        recording.addFrame(frame);
        QVERIFY2(recording.saveArchive(projectPath + QStringLiteral(".speedpaint"), &error),
                 qPrintable(error));

        MainWindow window;
        window.openPath(projectPath);
        QCOMPARE(window.recordedFrames(), 2); // a gravação é restaurada sem duplicar quadros
        auto *play = window.findChild<QAction *>(
            QStringLiteral("viewSpeedpaintAction"));
        QVERIFY(play);
        QVERIFY(play->isEnabled());
        auto *record = window.findChild<QAction *>(
            QStringLiteral("recordProcessAction"));
        QVERIFY(record);
        QVERIFY(record->isChecked());
    }

    void savingWithoutSpeedpaintRemovesStaleCompanionArchive()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString projectPath = directory.filePath(QStringLiteral("Projeto.aris"));

        Document document;
        document.reset(QSize(64, 48), Qt::white);
        QString error;
        QVERIFY2(FileIO::saveProject(document, projectPath, &error), qPrintable(error));

        MainWindow window;
        window.openPath(projectPath);
        QCOMPARE(window.recordedFrames(), 1);

        ProcessRecorder staleRecording;
        QImage frame(64, 48, QImage::Format_RGB32);
        frame.fill(Qt::red);
        staleRecording.addFrame(frame);
        frame.fill(Qt::blue);
        staleRecording.addFrame(frame);
        const QString staleArchive = projectPath + QStringLiteral(".speedpaint");
        QVERIFY2(staleRecording.saveArchive(staleArchive, &error), qPrintable(error));
        QVERIFY(QFileInfo::exists(staleArchive));
        const QString stalePendingArchive = staleArchive + QStringLiteral(".pending");
        QVERIFY2(staleRecording.saveArchive(stalePendingArchive, &error), qPrintable(error));
        QVERIFY(QFileInfo::exists(stalePendingArchive));

        QAction *saveAction = nullptr;
        for (QAction *action : window.findChildren<QAction *>()) {
            if (action->text() == QStringLiteral("Salvar")) {
                saveAction = action;
                break;
            }
        }
        QVERIFY(saveAction);
        saveAction->trigger();
        QVERIFY(!QFileInfo::exists(staleArchive));
        QVERIFY(!QFileInfo::exists(stalePendingArchive));
    }

    void failedProjectSaveWithoutCurrentSpeedpaintPreservesPendingArchive()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString projectPath = directory.filePath(QStringLiteral("blocked-save.aris"));

        Document document;
        document.reset(QSize(64, 48), Qt::white);
        QString error;
        QVERIFY2(FileIO::saveProject(document, projectPath, &error), qPrintable(error));

        MainWindow window;
        window.openPath(projectPath);
        QCOMPARE(window.recordedFrames(), 1);

        ProcessRecorder previousRecording;
        QImage frame(64, 48, QImage::Format_RGB32);
        frame.fill(Qt::red);
        previousRecording.addFrame(frame);
        frame.fill(Qt::blue);
        previousRecording.addFrame(frame);
        const QString pendingArchive = projectPath
            + QStringLiteral(".speedpaint.pending");
        QVERIFY2(previousRecording.saveArchive(pendingArchive, &error), qPrintable(error));

        // Transforme o destino em diretório para forçar a falha ao gravar
        // o projeto sem alterar o arquivo .pending que já existia.
        QVERIFY(QFile::remove(projectPath));
        QVERIFY(QDir().mkpath(projectPath));

        QAction *saveAction = nullptr;
        for (QAction *action : window.findChildren<QAction *>()) {
            if (action->text() == QStringLiteral("Salvar")) {
                saveAction = action;
                break;
            }
        }
        QVERIFY(saveAction);

        bool warningShown = false;
        QTimer::singleShot(0, &window, [&warningShown] {
            for (QWidget *widget : QApplication::topLevelWidgets()) {
                auto *warning = qobject_cast<QMessageBox *>(widget);
                if (!warning
                    || warning->windowTitle() != QStringLiteral("Não foi possível salvar"))
                    continue;
                warningShown = true;
                warning->accept();
                return;
            }
        });

        saveAction->trigger();
        QVERIFY(warningShown);
        QVERIFY(QFileInfo(pendingArchive).isFile());

        ProcessRecorder restored;
        QVERIFY2(restored.loadArchive(pendingArchive, &error), qPrintable(error));
        QCOMPARE(restored.frameCount(), 2);
        const QColor latest = restored.frameAt(1).pixelColor(20, 20);
        QVERIFY(latest.blue() > latest.red());
    }

    void failedProjectSaveWithCurrentSpeedpaintPreservesPendingArchive()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString projectPath = directory.filePath(QStringLiteral("blocked-recording.aris"));

        Document document;
        document.reset(QSize(180, 100), Qt::white);
        QString error;
        QVERIFY2(FileIO::saveProject(document, projectPath, &error), qPrintable(error));

        MainWindow window;
        window.openPath(projectPath);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        window.canvas()->setTool(Canvas::Tool::Brush);
        window.canvas()->settings().size = 18;
        window.canvas()->settings().hardness = 1.0;
        window.canvas()->setColor(Qt::black);
        drag(window.canvas(), QPointF(20, 50), QPointF(160, 50));
        QTRY_VERIFY(window.recordedFrames() >= 2);

        // Falha apenas o arquivo do projeto; o temporário do Speedpaint deve
        // continuar íntegro e disponível para uma nova tentativa.
        QVERIFY(QFile::remove(projectPath));
        QVERIFY(QDir().mkpath(projectPath));

        QAction *saveAction = nullptr;
        for (QAction *action : window.findChildren<QAction *>()) {
            if (action->text() == QStringLiteral("Salvar")) {
                saveAction = action;
                break;
            }
        }
        QVERIFY(saveAction);

        bool warningShown = false;
        QTimer::singleShot(0, &window, [&warningShown] {
            for (QWidget *widget : QApplication::topLevelWidgets()) {
                auto *warning = qobject_cast<QMessageBox *>(widget);
                if (!warning
                    || warning->windowTitle() != QStringLiteral("Não foi possível salvar"))
                    continue;
                warningShown = true;
                warning->accept();
                return;
            }
        });

        saveAction->trigger();
        QVERIFY(warningShown);

        const QString pendingPath = projectPath + QStringLiteral(".speedpaint.pending");
        QVERIFY(QFileInfo(pendingPath).isFile());
        ProcessRecorder staged;
        QVERIFY2(staged.loadArchive(pendingPath, &error), qPrintable(error));
        QVERIFY(staged.frameCount() >= 2);

        // Retire o bloqueio e repita o salvamento pelo mesmo destino.
        QVERIFY(QDir(projectPath).removeRecursively());
        saveAction->trigger();
        const QString archivePath = projectPath + QStringLiteral(".speedpaint");
        QVERIFY(QFileInfo(archivePath).isFile());
        QVERIFY(!QFileInfo::exists(pendingPath));

        ProcessRecorder committed;
        QVERIFY2(committed.loadArchive(archivePath, &error), qPrintable(error));
        QVERIFY(committed.frameCount() >= 2);
    }

    void discardingSpeedpaintImmediatelyClearsProjectAndRecoveryArchives()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString recoveryFolder = directory.filePath(QStringLiteral("recovery"));
        const QString projectPath = directory.filePath(QStringLiteral("discard.aris"));
        Document source;
        source.reset(QSize(200, 100), Qt::white);
        QString error;
        QVERIFY2(FileIO::saveProject(source, projectPath, &error), qPrintable(error));

        MainWindow window;
        window.openPath(projectPath);
        window.startAutoSave(recoveryFolder, 40);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));

        Canvas *canvas = window.canvas();
        canvas->setTool(Canvas::Tool::Brush);
        canvas->settings().size = 18;
        canvas->settings().hardness = 1.0;
        canvas->setColor(Qt::black);
        drag(canvas, QPointF(20, 50), QPointF(180, 50));
        QTRY_VERIFY(window.recordedFrames() >= 2);

        QString recoveryPath;
        QTRY_VERIFY(([&] {
            const QStringList projects = QDir(recoveryFolder).entryList(
                {QStringLiteral("recuperacao-*.aris")}, QDir::Files);
            for (const QString &project : projects) {
                const QString candidate = QDir(recoveryFolder).filePath(project);
                if (QFileInfo::exists(candidate + QStringLiteral(".speedpaint"))) {
                    recoveryPath = candidate;
                    return true;
                }
            }
            return false;
        })());
        QVERIFY(!recoveryPath.isEmpty());

        // Um .pending também pode sobreviver a uma interrupção durante um
        // salvamento anterior e não deve ressuscitar a gravação descartada.
        const QString pendingArchivePath = recoveryPath
            + QStringLiteral(".speedpaint.pending");
        QFile stalePending(pendingArchivePath);
        QVERIFY(stalePending.open(QIODevice::WriteOnly));
        QCOMPARE(stalePending.write("stale pending archive"), qint64(21));
        stalePending.close();

        const QString projectPendingPath = projectPath
            + QStringLiteral(".speedpaint.pending");
        QFile staleProjectPending(projectPendingPath);
        QVERIFY(staleProjectPending.open(QIODevice::WriteOnly));
        QCOMPARE(staleProjectPending.write("interrupted project archive"), qint64(27));
        staleProjectPending.close();

        QAction *discard = window.findChild<QAction *>(
            QStringLiteral("discardRecordingAction"));
        QVERIFY(discard);
        discard->trigger();

        // O descarte precisa refletir-se na cópia de recuperação antes de
        // retornar à interface; esperar pelo próximo autosave deixaria uma
        // janela em que uma queda restauraria a gravação descartada.
        QVERIFY(QFileInfo::exists(recoveryPath));
        QVERIFY(!QFileInfo::exists(recoveryPath + QStringLiteral(".speedpaint")));
        QVERIFY(!QFileInfo::exists(
            recoveryPath + QStringLiteral(".speedpaint.pending")));
        QVERIFY(!QFileInfo::exists(pendingArchivePath));
        QVERIFY(!QFileInfo::exists(projectPendingPath));
    }

    void newDocumentsStartRecordingSpeedpaintAutomatically()
    {
        MainWindow window;
        window.initializeNewDocument(QSize(120, 80), Qt::white);

        auto *record = window.findChild<QAction *>(
            QStringLiteral("recordProcessAction"));
        auto *play = window.findChild<QAction *>(
            QStringLiteral("viewSpeedpaintAction"));
        QVERIFY(record);
        QVERIFY(play);
        QVERIFY(record->isChecked());
        QCOMPARE(window.recordedFrames(), 1);
        QVERIFY(!play->isEnabled());
    }

    void speedpaintOffersFastSpeedsAndGifExport()
    {
        ProcessRecorder recorder;
        QImage frame(80, 60, QImage::Format_RGB32);
        frame.fill(Qt::red);
        recorder.addFrame(frame);
        frame.fill(Qt::blue);
        recorder.addFrame(frame);
        SpeedpaintDialog dialog(recorder);
        auto *speed = dialog.findChild<QComboBox *>(QStringLiteral("speedpaintSpeedCombo"));
        QVERIFY(speed);
        QCOMPARE(speed->itemData(speed->count() - 1).toInt(), 6400);
        auto *gif = dialog.findChild<QPushButton *>(QStringLiteral("speedpaintExportGifButton"));
        QVERIFY(gif && gif->isEnabled());
        ProcessRecorder empty;
        SpeedpaintDialog emptyDialog(empty);
        QVERIFY(!emptyDialog.findChild<QPushButton *>(QStringLiteral("speedpaintExportGifButton"))->isEnabled());
    }

    void speedpaintTimelineDisplaysElapsedAndTotalTime()
    {
        ProcessRecorder recorder;
        QImage frame(80, 60, QImage::Format_RGB32);
        frame.fill(Qt::red);
        recorder.addFrame(frame, 0);
        frame.fill(Qt::green);
        recorder.addFrame(frame, 1250);
        frame.fill(Qt::blue);
        recorder.addFrame(frame, 3723);

        SpeedpaintDialog dialog(recorder);
        auto *timeline = dialog.findChild<QSlider *>(
            QStringLiteral("speedpaintTimeline"));
        auto *position = dialog.findChild<QLabel *>(
            QStringLiteral("speedpaintFramePosition"));
        QVERIFY(timeline);
        QVERIFY(position);

        QCOMPARE(position->text(),
                 QStringLiteral("1 / 3  ·  00:00.000 / 00:03.723"));
        QVERIFY(position->toolTip().contains(QStringLiteral("00:00.000")));
        QVERIFY(position->toolTip().contains(QStringLiteral("00:03.723")));

        timeline->setValue(1);
        QCOMPARE(position->text(),
                 QStringLiteral("2 / 3  ·  00:01.250 / 00:03.723"));
        timeline->setValue(2);
        QCOMPARE(position->text(),
                 QStringLiteral("3 / 3  ·  00:03.723 / 00:03.723"));
    }

    void speedpaintPlaybackClockAdvancesBetweenSparseFrames()
    {
        ProcessRecorder recorder;
        QImage frame(80, 60, QImage::Format_RGB32);
        frame.fill(Qt::red);
        recorder.addFrame(frame, 0, true);
        frame.fill(Qt::blue);
        recorder.addFrame(frame, 1000, true);
        QVERIFY(recorder.addTimelineMarker(10, QStringLiteral("Marco inicial")));

        SpeedpaintDialog dialog(recorder);
        auto *position = dialog.findChild<QLabel *>(
            QStringLiteral("speedpaintFramePosition"));
        auto *play = dialog.findChild<QPushButton *>(
            QStringLiteral("speedpaintPlayButton"));
        auto *nextChapter = dialog.findChild<QPushButton *>(
            QStringLiteral("speedpaintNextChapterButton"));
        QVERIFY(position);
        QVERIFY(play);
        QVERIFY(nextChapter);
        const QString initialPosition = position->text();
        QVERIFY(nextChapter->isEnabled());

        play->click();
        QVERIFY(dialog.isPlaying());
        // O marcador fica para trás enquanto o cursor ainda está no primeiro
        // quadro. O texto e os controles precisam acompanhar o relógio real.
        QTRY_VERIFY_WITH_TIMEOUT(position->text() != initialPosition, 500);
        QCOMPARE(dialog.currentFrameIndex(), 0);
        QVERIFY(position->text().contains(QStringLiteral("/ 00:01.000")));
        QVERIFY(!position->text().contains(QStringLiteral("00:00.000")));
        QVERIFY(!nextChapter->isEnabled());

        play->click();
        QVERIFY(!dialog.isPlaying());
    }

    void speedpaintPlaybackPreviewUsesFastScaleOnlyWhilePlaying()
    {
        ProcessRecorder recorder;
        QImage frame(320, 240, QImage::Format_RGB32);
        frame.fill(Qt::red);
        recorder.addFrame(frame);
        frame.fill(Qt::green);
        recorder.addFrame(frame);
        frame.fill(Qt::blue);
        recorder.addFrame(frame);

        SpeedpaintDialog dialog(recorder);
        auto *preview = dialog.findChild<QLabel *>(
            QStringLiteral("speedpaintPreview"));
        auto *play = dialog.findChild<QPushButton *>(
            QStringLiteral("speedpaintPlayButton"));
        QVERIFY(preview);
        QVERIFY(play);
        QVERIFY(!preview->property("playbackRendering").toBool());
        QImage renderedPreview(preview->size(), QImage::Format_ARGB32_Premultiplied);
        renderedPreview.fill(Qt::transparent);
        preview->render(&renderedPreview);
        const QColor previewCenter = renderedPreview.pixelColor(renderedPreview.rect().center());
        QVERIFY(previewCenter.red() > 180);
        QVERIFY(previewCenter.green() < 100);

        play->click();
        QVERIFY(dialog.isPlaying());
        QVERIFY(preview->property("playbackRendering").toBool());

        play->click();
        QVERIFY(!dialog.isPlaying());
        QVERIFY(!preview->property("playbackRendering").toBool());

        auto *timeline = dialog.findChild<QSlider *>(
            QStringLiteral("speedpaintTimeline"));
        QVERIFY(timeline);
        timeline->setValue(1);
        QVERIFY(!preview->property("playbackRendering").toBool());
    }

    void speedpaintDialogSupportsScrubbingAndPlayback()
    {
        ProcessRecorder recorder;
        QImage frame(80, 60, QImage::Format_RGB32);
        frame.fill(Qt::red);
        recorder.addFrame(frame);
        frame.fill(Qt::green);
        recorder.addFrame(frame);
        frame.fill(Qt::blue);
        recorder.addFrame(frame);

        QVERIFY(recorder.addTimelineMarker(125, QStringLiteral("Esboço")));
        QVERIFY(recorder.setTimelineMarkerShortcut(
            125, QStringLiteral("Ctrl+Alt+1")));

        SpeedpaintDialog dialog(recorder);
        auto *timeline = dialog.findChild<QSlider *>(
            QStringLiteral("speedpaintTimeline"));
        auto *position = dialog.findChild<QLabel *>(
            QStringLiteral("speedpaintFramePosition"));
        auto *play = dialog.findChild<QPushButton *>(
            QStringLiteral("speedpaintPlayButton"));
        auto *previous = dialog.findChild<QPushButton *>(
            QStringLiteral("speedpaintPreviousFrameButton"));
        auto *next = dialog.findChild<QPushButton *>(
            QStringLiteral("speedpaintNextFrameButton"));
        auto *speed = dialog.findChild<QComboBox *>(
            QStringLiteral("speedpaintSpeedCombo"));
        auto *frameNumber = dialog.findChild<QSpinBox *>(
            QStringLiteral("speedpaintFrameNumber"));
        auto *zoom = dialog.findChild<QComboBox *>(
            QStringLiteral("speedpaintTimelineZoom"));
        auto *playbackOptions = dialog.findChild<QWidget *>(
            QStringLiteral("speedpaintPlaybackOptions"));
        auto *scroll = dialog.findChild<QScrollBar *>(
            QStringLiteral("speedpaintTimelineScroll"));
        QVERIFY(timeline);
        QVERIFY(position);
        QVERIFY(play);
        QVERIFY(previous);
        QVERIFY(next);
        QVERIFY(speed);
        QVERIFY(frameNumber);
        QVERIFY(zoom);
        QVERIFY(scroll);
        QVERIFY(playbackOptions);
        QVERIFY(playbackOptions->isAncestorOf(speed));
        QVERIFY(playbackOptions->isAncestorOf(
            dialog.findChild<QCheckBox *>(QStringLiteral("speedpaintLoopCheck"))));
        QCOMPARE(zoom->currentData().toInt(), 100);
        QCOMPARE(timeline->minimum(), 0);
        QCOMPARE(timeline->maximum(), 2);
        QVERIFY(scroll->isHidden());
        QCOMPARE(frameNumber->minimum(), 1);
        QCOMPARE(frameNumber->maximum(), 3);
        QCOMPARE(frameNumber->value(), 1);
        QCOMPARE(timeline->maximum(), 2);
        QCOMPARE(dialog.currentFrameIndex(), 0);
        QCOMPARE(position->text(), QStringLiteral("1 / 3  ·  00:00.000 / 00:00.250"));
        QVERIFY(!previous->isEnabled());
        QVERIFY(next->isEnabled());

        dialog.show();
        QVERIFY(QTest::qWaitForWindowExposed(&dialog));
        QTest::mouseMove(timeline, QPoint(timeline->width() / 2, timeline->height() / 2));
        QTRY_COMPARE(timeline->property("hoveredFrameIndex").toInt(), 1);
        auto *thumbnail = timeline->findChild<QLabel *>(
            QStringLiteral("speedpaintTimelineThumbnail"));
        auto *previewTime = timeline->findChild<QLabel *>(
            QStringLiteral("speedpaintTimelinePreviewTime"));
        QVERIFY(thumbnail);
        QVERIFY(previewTime);
        QCOMPARE(thumbnail->property("frameIndex").toInt(), 1);
        QVERIFY(thumbnail->isVisible());
        QVERIFY(previewTime->text().contains(QStringLiteral("00:00.125")));
        QVERIFY(previewTime->text().contains(QStringLiteral("Esboço")));
        QVERIFY(previewTime->text().contains(QStringLiteral("Atalho: Ctrl+Alt+1")));
        QCOMPARE(timeline->property("hoveredChapterLabel").toString(),
                 QStringLiteral("Esboço"));
        QCOMPARE(timeline->property("hoveredChapterShortcut").toString(),
                 QStringLiteral("Ctrl+Alt+1"));
        QCOMPARE(timeline->property("thumbnailCacheEntries").toInt(), 1);
        const QPoint lastFramePoint(timeline->width() - 8, timeline->height() / 2);
        QTest::mouseMove(timeline, lastFramePoint);
        QTRY_COMPARE(timeline->property("hoveredFrameIndex").toInt(), 2);
        const int cacheEntriesAfterSecondFrame =
            timeline->property("thumbnailCacheEntries").toInt();
        QCOMPARE(cacheEntriesAfterSecondFrame, 2);
        QTest::mouseMove(timeline, QPoint(timeline->width() / 2, timeline->height() / 2));
        QTRY_COMPARE(timeline->property("hoveredFrameIndex").toInt(), 1);
        QCOMPARE(timeline->property("thumbnailCacheHits").toInt(), 1);
        QCOMPARE(timeline->property("thumbnailCacheEntries").toInt(), 2);
        QEvent pointerLeave(QEvent::Leave);
        QApplication::sendEvent(timeline, &pointerLeave);
        QCOMPARE(timeline->property("hoveredFrameIndex").toInt(), -1);
        QCOMPARE(timeline->property("hoveredChapterLabel").toString(), QString());
        QCOMPARE(timeline->property("hoveredChapterShortcut").toString(), QString());
        QVERIFY(!timeline->findChild<QFrame *>(
            QStringLiteral("speedpaintTimelinePreview"))->isVisible());
        QTest::keyClick(&dialog, Qt::Key_Right);
        QCOMPARE(dialog.currentFrameIndex(), 1);
        QTest::keyClick(&dialog, Qt::Key_Left);
        QCOMPARE(dialog.currentFrameIndex(), 0);
        QTest::keyClick(&dialog, Qt::Key_End);
        QCOMPARE(dialog.currentFrameIndex(), 2);
        QCOMPARE(frameNumber->value(), 3);
        QTest::keyClick(&dialog, Qt::Key_Home);
        QCOMPARE(dialog.currentFrameIndex(), 0);
        QCOMPARE(frameNumber->value(), 1);
        frameNumber->setValue(2);
        QCOMPARE(dialog.currentFrameIndex(), 1);
        timeline->setValue(0);
        QCOMPARE(frameNumber->value(), 1);

        next->click();
        QCOMPARE(dialog.currentFrameIndex(), 1);
        QVERIFY(previous->isEnabled());
        previous->click();
        QCOMPARE(dialog.currentFrameIndex(), 0);
        QVERIFY(!previous->isEnabled());

        timeline->setValue(2);
        QVERIFY(!next->isEnabled());
        play->click();
        QVERIFY(dialog.isPlaying());
        next->click();
        QVERIFY(!dialog.isPlaying());
        QCOMPARE(dialog.currentFrameIndex(), 1);
        QVERIFY(previous->isEnabled());
        next->click();
        QCOMPARE(dialog.currentFrameIndex(), 2);
        QVERIFY(!next->isEnabled());
        timeline->setValue(0);

        QTest::keyClick(&dialog, Qt::Key_Space);
        QVERIFY(dialog.isPlaying());
        QTest::keyClick(&dialog, Qt::Key_Space);
        QVERIFY(!dialog.isPlaying());

        timeline->setValue(2);
        QCOMPARE(dialog.currentFrameIndex(), 2);
        QCOMPARE(position->text(), QStringLiteral("3 / 3  ·  00:00.250 / 00:00.250"));

        speed->setCurrentIndex(4);
        QCOMPARE(speed->currentData().toInt(), 800);
        // 8× é validado acima; use 0,5× para o teste de Pausar não depender
        // de uma janela de poucos milissegundos entre o primeiro e o último quadro.
        speed->setCurrentIndex(speed->findData(50));
        play->click(); // ao reproduzir no fim, reinicia do primeiro quadro
        QVERIFY(dialog.isPlaying());
        QCOMPARE(dialog.currentFrameIndex(), 0);
        QTRY_VERIFY_WITH_TIMEOUT(dialog.currentFrameIndex() > 0, 1000);
        play->click();
        QVERIFY(!dialog.isPlaying());

        speed->setCurrentIndex(speed->findData(50));
        timeline->setValue(0);
        play->click();
        QVERIFY(dialog.isPlaying());

        // Um clique no trilho altera a posição como uma navegação manual.
        const QPoint trackEnd(timeline->width() - 8, timeline->height() / 2);
        QTest::mouseClick(timeline, Qt::LeftButton, Qt::NoModifier, trackEnd);
        QVERIFY(!dialog.isPlaying());
        QCOMPARE(dialog.currentFrameIndex(), 1);
    }

    void speedpaintFrameNumberCanSeekPreciselyInLongRecordings()
    {
        ProcessRecorder recorder;
        QImage frame(32, 24, QImage::Format_RGB32);
        for (int index = 0; index < 700; ++index) {
            frame.fill(QColor::fromHsv(index % 360, 255, 255));
            frame.setPixelColor(index % frame.width(), (index / frame.width()) % frame.height(),
                                QColor::fromHsv((index * 17) % 360, 220, 245));
            recorder.addFrame(frame);
        }
        QVERIFY(recorder.frameCount() > 600);

        SpeedpaintDialog dialog(recorder);
        auto *timeline = dialog.findChild<QSlider *>(
            QStringLiteral("speedpaintTimeline"));
        auto *frameNumber = dialog.findChild<QSpinBox *>(
            QStringLiteral("speedpaintFrameNumber"));
        auto *position = dialog.findChild<QLabel *>(
            QStringLiteral("speedpaintFramePosition"));
        auto *zoom = dialog.findChild<QComboBox *>(
            QStringLiteral("speedpaintTimelineZoom"));
        auto *scroll = dialog.findChild<QScrollBar *>(
            QStringLiteral("speedpaintTimelineScroll"));
        QVERIFY(timeline);
        QVERIFY(frameNumber);
        QVERIFY(position);
        QVERIFY(zoom);
        QVERIFY(scroll);
        QCOMPARE(frameNumber->maximum(), recorder.frameCount());
        frameNumber->setValue(641);
        QCOMPARE(dialog.currentFrameIndex(), 640);
        QVERIFY(position->text().startsWith(QStringLiteral("641 /")));
        timeline->setValue(699);
        QCOMPARE(frameNumber->value(), 700);

        const int tenPercent = zoom->findData(10);
        QVERIFY(tenPercent >= 0);
        zoom->setCurrentIndex(tenPercent);
        QVERIFY(!scroll->isHidden());
        QCOMPARE(timeline->maximum() - timeline->minimum() + 1, 70);
        QVERIFY(timeline->minimum() <= dialog.currentFrameIndex());
        QVERIFY(dialog.currentFrameIndex() <= timeline->maximum());

        frameNumber->setValue(641);
        QCOMPARE(dialog.currentFrameIndex(), 640);
        QVERIFY(timeline->minimum() <= 640);
        QVERIFY(timeline->maximum() >= 640);

        frameNumber->setValue(100);
        QCOMPARE(dialog.currentFrameIndex(), 99);
        scroll->setValue(scroll->maximum());
        QCOMPARE(timeline->minimum(), scroll->maximum());
        QCOMPARE(dialog.currentFrameIndex(), timeline->minimum());
        frameNumber->setValue(641);
        QVERIFY(dialog.currentFrameIndex() >= timeline->minimum());
        QVERIFY(dialog.currentFrameIndex() <= timeline->maximum());

        zoom->setCurrentIndex(zoom->findData(100));
        QCOMPARE(timeline->minimum(), 0);
        QCOMPARE(timeline->maximum(), recorder.frameCount() - 1);
        QVERIFY(scroll->isHidden());
    }

    void speedpaintTimelineZoomKeepsTwoFramesVisibleWhenPossible()
    {
        ProcessRecorder recorder;
        QImage frame(32, 24, QImage::Format_RGB32);
        frame.fill(Qt::red);
        recorder.addFrame(frame);
        frame.fill(Qt::blue);
        recorder.addFrame(frame);

        SpeedpaintDialog dialog(recorder);
        auto *timeline = dialog.findChild<QSlider *>(
            QStringLiteral("speedpaintTimeline"));
        auto *zoom = dialog.findChild<QComboBox *>(
            QStringLiteral("speedpaintTimelineZoom"));
        QVERIFY(timeline);
        QVERIFY(zoom);

        const int fivePercent = zoom->findData(5);
        QVERIFY(fivePercent >= 0);
        zoom->setCurrentIndex(fivePercent);
        QCOMPARE(timeline->minimum(), 0);
        QCOMPARE(timeline->maximum(), 1);
    }

    void speedpaintCanJumpBetweenEditableStages()
    {
        ProcessRecorder recorder;
        QImage frame(40, 30, QImage::Format_RGB32);
        for (int index = 0; index < 700; ++index) {
            frame.fill(QColor::fromHsv(index % 360, 220, 240));
            recorder.addFrame(frame);
            if (index == 99 || index == 399 || index == 649)
                QVERIFY(recorder.addProjectSnapshot(
                    QByteArray::number(index), qint64(index) * 125));
        }
        const QVector<int> stages = recorder.projectSnapshotFrameIndices();
        QCOMPARE(stages.size(), 3);

        SpeedpaintDialog dialog(recorder);
        auto *timeline = dialog.findChild<QSlider *>(
            QStringLiteral("speedpaintTimeline"));
        auto *frameNumber = dialog.findChild<QSpinBox *>(
            QStringLiteral("speedpaintFrameNumber"));
        auto *zoom = dialog.findChild<QComboBox *>(
            QStringLiteral("speedpaintTimelineZoom"));
        auto *scroll = dialog.findChild<QScrollBar *>(
            QStringLiteral("speedpaintTimelineScroll"));
        auto *previous = dialog.findChild<QPushButton *>(
            QStringLiteral("speedpaintPreviousSnapshotButton"));
        auto *next = dialog.findChild<QPushButton *>(
            QStringLiteral("speedpaintNextSnapshotButton"));
        QVERIFY(timeline && frameNumber && zoom && scroll && previous && next);

        const int tenPercent = zoom->findData(10);
        QVERIFY(tenPercent >= 0);
        zoom->setCurrentIndex(tenPercent);
        frameNumber->setValue(stages.at(0) + 1); // quadro exibido começa em 1; índice interno começa em 0
        QCOMPARE(dialog.currentFrameIndex(), stages.at(0));
        QVERIFY(next->isEnabled());
        next->click();
        QCOMPARE(dialog.currentFrameIndex(), stages.at(1));
        QVERIFY(previous->isEnabled());
        next->click();
        QCOMPARE(dialog.currentFrameIndex(), stages.at(2));
        QVERIFY(!next->isEnabled());
        previous->click();
        QCOMPARE(dialog.currentFrameIndex(), stages.at(1));
    }

    void speedpaintTimelineShowsNamedChaptersAndNavigates()
    {
        ProcessRecorder recorder;
        QImage frame(80, 60, QImage::Format_RGB32);
        frame.fill(Qt::red);
        recorder.addFrame(frame, 0);
        frame.fill(Qt::green);
        recorder.addFrame(frame, 250);
        frame.fill(Qt::blue);
        recorder.addFrame(frame, 500);
        QVERIFY(recorder.addTimelineMarker(250, QStringLiteral("Esboço")));
        QVERIFY(recorder.addTimelineMarker(500, QStringLiteral("Cores finais")));
        QVERIFY(recorder.setTimelineMarkerColor(250, 0xFF34C759));
        QVERIFY(recorder.setTimelineMarkerGroup(250, QStringLiteral("Processo")));
        QVERIFY(recorder.setTimelineMarkerGroup(500, QStringLiteral("Processo")));
        QVERIFY(recorder.setTimelineMarkerShortcut(250, QStringLiteral("Ctrl+Alt+1")));

        SpeedpaintDialog dialog(recorder);
        auto *timeline = dialog.findChild<QSlider *>(
            QStringLiteral("speedpaintTimeline"));
        auto *chaptersButton = dialog.findChild<QToolButton *>(
            QStringLiteral("speedpaintChaptersButton"));
        auto *groupsContainer = dialog.findChild<QWidget *>(
            QStringLiteral("speedpaintTimelineGroups"));
        auto *previousChapter = dialog.findChild<QPushButton *>(
            QStringLiteral("speedpaintPreviousChapterButton"));
        auto *nextChapter = dialog.findChild<QPushButton *>(
            QStringLiteral("speedpaintNextChapterButton"));
        auto *previousChapterShortcut = dialog.findChild<QShortcut *>(
            QStringLiteral("speedpaintPreviousChapterShortcut"));
        auto *nextChapterShortcut = dialog.findChild<QShortcut *>(
            QStringLiteral("speedpaintNextChapterShortcut"));
        QVERIFY(timeline);
        QVERIFY(chaptersButton);
        QVERIFY(groupsContainer);
        QVERIFY(previousChapter);
        QVERIFY(nextChapter);
        QVERIFY(previousChapterShortcut);
        QVERIFY(nextChapterShortcut);
        QCOMPARE(previousChapterShortcut->key(),
                 QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_Left));
        QCOMPARE(nextChapterShortcut->key(),
                 QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_Right));
        QVERIFY(chaptersButton->menu());

        const QVariantList markerFrames =
            timeline->property("timelineMarkerFrameIndices").toList();
        QCOMPARE(markerFrames.size(), 2);
        QCOMPARE(markerFrames.at(0).toInt(), 1);
        QCOMPARE(markerFrames.at(1).toInt(), 2);
        const QVariantList markerColors =
            timeline->property("timelineMarkerColorValues").toList();
        QCOMPARE(markerColors.size(), 2);
        QCOMPARE(markerColors.at(0).toUInt(), quint32(0xFF34C759));
        QCOMPARE(markerColors.at(1).toUInt(), quint32(0xFF5B9CFF));

        QVERIFY(!previousChapter->isEnabled());
        QVERIFY(nextChapter->isEnabled());
        nextChapter->click();
        QCOMPARE(dialog.currentFrameIndex(), 1);
        // O primeiro capítulo não tem outro capítulo nomeado antes dele.
        QVERIFY(!previousChapter->isEnabled());
        QVERIFY(nextChapter->isEnabled());
        nextChapter->click();
        QCOMPARE(dialog.currentFrameIndex(), 2);
        QVERIFY(previousChapter->isEnabled());
        QVERIFY(!nextChapter->isEnabled());
        previousChapter->click();
        QCOMPARE(dialog.currentFrameIndex(), 1);

        const auto groupToggles = groupsContainer->findChildren<QToolButton *>(
            QStringLiteral("speedpaintTimelineGroupToggle"));
        QCOMPARE(groupToggles.size(), 1);
        QToolButton *processToggle = groupToggles.first();
        QCOMPARE(processToggle->property("timelineGroupName").toString(),
                 QStringLiteral("Processo"));
        QVERIFY(!processToggle->isChecked());
        QVERIFY(processToggle->text().contains(QStringLiteral("(2)")));
        QCOMPARE(timeline->property("timelineVisibleMarkerFrameIndices")
                     .toList().size(), 2);
        processToggle->click();
        QVERIFY(processToggle->isChecked());
        const QVariantList collapsedGroups =
            timeline->property("timelineCollapsedGroups").toList();
        QCOMPARE(collapsedGroups.size(), 1);
        QCOMPARE(collapsedGroups.first().toString(), QStringLiteral("Processo"));
        const QVariantList collapsedMarkers =
            timeline->property("timelineVisibleMarkerFrameIndices").toList();
        QCOMPARE(collapsedMarkers.size(), 1);
        QCOMPARE(collapsedMarkers.first().toInt(), 1);
        processToggle->click();
        QVERIFY(!processToggle->isChecked());
        QCOMPARE(timeline->property("timelineVisibleMarkerFrameIndices")
                     .toList().size(), 2);

        QMenu *chaptersMenu = chaptersButton->menu();
        chaptersMenu->popup(QPoint(20, 20));
        QTRY_VERIFY(chaptersMenu->isVisible());

        // Opening the menu refreshes chapter actions and replaces its QShortcut
        // objects, so capture the active shortcut only after the menu is built.
        QShortcut *chapterShortcut = dialog.findChild<QShortcut *>(
            QStringLiteral("speedpaintChapterShortcut_250"));
        QVERIFY(chapterShortcut);
        QCOMPARE(chapterShortcut->key(),
                 QKeySequence::fromString(QStringLiteral("Ctrl+Alt+1"),
                                          QKeySequence::PortableText));

        QMenu *processMenu = chaptersMenu->findChild<QMenu *>(
            QStringLiteral("speedpaintChapterGroupMenu_Processo"));
        QVERIFY(processMenu);
        bool hasRenameGroupAction = false;
        bool hasUngroupAction = false;
        for (QAction *action : processMenu->actions()) {
            hasRenameGroupAction |= action->objectName()
                == QStringLiteral("speedpaintRenameChapterGroupAction");
            hasUngroupAction |= action->objectName()
                == QStringLiteral("speedpaintUngroupChapterGroupAction");
        }
        QVERIFY(hasRenameGroupAction);
        QVERIFY(hasUngroupAction);
        QMenu *chapterMenu = processMenu->findChild<QMenu *>(
            QStringLiteral("speedpaintChapterMenu_250"));
        QVERIFY(chapterMenu);
        bool hasColorAction = false;
        for (QAction *action : chapterMenu->actions()) {
            if (action->objectName() == QStringLiteral("speedpaintChapterColorAction")) {
                hasColorAction = true;
                break;
            }
        }
        QVERIFY(hasColorAction);
        bool hasMoveToGroupAction = false;
        for (QAction *action : chapterMenu->actions()) {
            if (action->objectName() == QStringLiteral("speedpaintMoveChapterToGroupAction")) {
                hasMoveToGroupAction = true;
                break;
            }
        }
        QVERIFY(hasMoveToGroupAction);
        bool hasSetShortcutAction = false;
        for (QAction *action : chapterMenu->actions()) {
            hasSetShortcutAction |= action->objectName()
                == QStringLiteral("speedpaintSetChapterShortcutAction");
        }
        QVERIFY(hasSetShortcutAction);

        QAction *goToChapter = nullptr;
        for (QAction *action : chapterMenu->actions()) {
            if (action->objectName() == QStringLiteral("speedpaintGoToChapterAction")) {
                goToChapter = action;
                break;
            }
        }
        QVERIFY(goToChapter);
        timeline->setValue(0);
        goToChapter->trigger();
        QCOMPARE(dialog.currentFrameIndex(), 1);
        timeline->setValue(0);
        QVERIFY(QMetaObject::invokeMethod(
            chapterShortcut, "activated", Qt::DirectConnection));
        QCOMPARE(dialog.currentFrameIndex(), 1);
        QVERIFY(QMetaObject::invokeMethod(
            nextChapterShortcut, "activated", Qt::DirectConnection));
        QCOMPARE(dialog.currentFrameIndex(), 2);
        QVERIFY(QMetaObject::invokeMethod(
            previousChapterShortcut, "activated", Qt::DirectConnection));
        QCOMPARE(dialog.currentFrameIndex(), 1);
        chaptersMenu->hide();
    }

    void speedpaintChapterNavigationKeepsExactTimeBetweenFrames()
    {
        ProcessRecorder recorder;
        QImage frame(80, 60, QImage::Format_RGB32);
        frame.fill(Qt::red);
        recorder.addFrame(frame, 0);
        frame.fill(Qt::green);
        recorder.addFrame(frame, 250);
        frame.fill(Qt::blue);
        recorder.addFrame(frame, 500);
        QVERIFY(recorder.addTimelineMarker(100, QStringLiteral("Primeiro")));
        QVERIFY(recorder.addTimelineMarker(400, QStringLiteral("Segundo")));

        SpeedpaintDialog dialog(recorder);
        auto *timeline = dialog.findChild<QSlider *>(
            QStringLiteral("speedpaintTimeline"));
        auto *previousChapter = dialog.findChild<QPushButton *>(
            QStringLiteral("speedpaintPreviousChapterButton"));
        auto *nextChapter = dialog.findChild<QPushButton *>(
            QStringLiteral("speedpaintNextChapterButton"));
        auto *position = dialog.findChild<QLabel *>(
            QStringLiteral("speedpaintFramePosition"));
        auto *zoom = dialog.findChild<QComboBox *>(
            QStringLiteral("speedpaintTimelineZoom"));
        auto *scroll = dialog.findChild<QScrollBar *>(
            QStringLiteral("speedpaintTimelineScroll"));
        QVERIFY(timeline);
        QVERIFY(previousChapter);
        QVERIFY(nextChapter);
        QVERIFY(position);
        QVERIFY(zoom);
        QVERIFY(scroll);

        // O primeiro capítulo está entre 0 e 250 ms e, portanto, usa o quadro 0.
        QVERIFY(!previousChapter->isEnabled());
        QVERIFY(nextChapter->isEnabled());
        nextChapter->click();
        QCOMPARE(dialog.currentFrameIndex(), 0);
        QVERIFY(position->text().contains(QStringLiteral("00:00.100")));
        QVERIFY(!previousChapter->isEnabled());
        QVERIFY(nextChapter->isEnabled());

        // A navegação precisa avançar pelo horário exato do capítulo, não repetir o mesmo.
        nextChapter->click();
        QCOMPARE(dialog.currentFrameIndex(), 1);
        QVERIFY(position->text().contains(QStringLiteral("00:00.400")));
        QVERIFY(previousChapter->isEnabled());
        QVERIFY(!nextChapter->isEnabled());

        previousChapter->click();
        QCOMPARE(dialog.currentFrameIndex(), 0);
        QVERIFY(position->text().contains(QStringLiteral("00:00.100")));
        QVERIFY(!previousChapter->isEnabled());
        QVERIFY(nextChapter->isEnabled());

        // Ao deslocar a janela do zoom, a seleção muda para outro quadro e
        // não pode continuar exibindo o horário do capítulo anterior.
        zoom->setCurrentIndex(1); // 50%, duas capturas visíveis.
        QCOMPARE(scroll->maximum(), 1);
        scroll->setValue(1);
        QCOMPARE(dialog.currentFrameIndex(), 1);
        QVERIFY(position->text().contains(QStringLiteral("00:00.250")));

        // Uma seleção manual abandona o ponto exato e volta a usar o tempo do quadro.
        timeline->setValue(2);
        QCOMPARE(dialog.currentFrameIndex(), 2);
        QVERIFY(position->text().contains(QStringLiteral("00:00.500")));
        previousChapter->click();
        QCOMPARE(dialog.currentFrameIndex(), 1);
        previousChapter->click();
        QCOMPARE(dialog.currentFrameIndex(), 0);
    }

    void speedpaintPlaybackCanRepeatUntilStopped()
    {
        ProcessRecorder recorder;
        QImage frame(80, 60, QImage::Format_RGB32);
        frame.fill(Qt::red);
        recorder.addFrame(frame);
        frame.fill(Qt::green);
        recorder.addFrame(frame);
        frame.fill(Qt::blue);
        recorder.addFrame(frame);

        SpeedpaintDialog dialog(recorder);
        auto *loop = dialog.findChild<QCheckBox *>(
            QStringLiteral("speedpaintLoopCheck"));
        auto *speed = dialog.findChild<QComboBox *>(
            QStringLiteral("speedpaintSpeedCombo"));
        auto *play = dialog.findChild<QPushButton *>(
            QStringLiteral("speedpaintPlayButton"));
        QVERIFY(loop);
        QVERIFY(speed);
        QVERIFY(play);
        QVERIFY(!loop->isChecked());

        speed->setCurrentIndex(speed->findData(50)); // intervalo maior evita perder a volta entre verificações
        loop->setChecked(true);
        dialog.show();
        QVERIFY(QTest::qWaitForWindowExposed(&dialog));
        play->click();
        QTRY_VERIFY_WITH_TIMEOUT(dialog.currentFrameIndex() == 2, 1000);
        QTRY_VERIFY_WITH_TIMEOUT(dialog.currentFrameIndex() == 0, 1000);
        QVERIFY(dialog.isPlaying());

        play->click();
        QVERIFY(!dialog.isPlaying());
    }

    void speedpaintPlaybackHandlesTimestampsNearIntegerLimit()
    {
        ProcessRecorder recorder;
        QImage frame(80, 60, QImage::Format_RGB32);
        frame.fill(Qt::red);
        recorder.addFrame(frame, 0);
        frame.fill(Qt::green);
        recorder.addFrame(frame, std::numeric_limits<qint64>::max() - 1);
        frame.fill(Qt::blue);
        recorder.addFrame(frame, std::numeric_limits<qint64>::max());

        SpeedpaintDialog dialog(recorder);
        auto *timeline = dialog.findChild<QSlider *>(
            QStringLiteral("speedpaintTimeline"));
        auto *play = dialog.findChild<QPushButton *>(
            QStringLiteral("speedpaintPlayButton"));
        QVERIFY(timeline);
        QVERIFY(play);

        dialog.show();
        QVERIFY(QTest::qWaitForWindowExposed(&dialog));
        timeline->setValue(1);
        QCOMPARE(dialog.currentFrameIndex(), 1);
        play->click();
        QVERIFY(dialog.isPlaying());

        // O relógio deve saturar no fim da linha do tempo em vez de transbordar
        // para um timestamp negativo e voltar ao começo da gravação.
        QTRY_VERIFY_WITH_TIMEOUT(!dialog.isPlaying(), 1000);
        QCOMPARE(dialog.currentFrameIndex(), 2);
    }

    void videoExportDialogShowsRealRecordingFrames()
    {
        ProcessRecorder recorder;
        QImage frame(96, 64, QImage::Format_RGB32);
        for (const Qt::GlobalColor color : {
                 Qt::red, Qt::yellow, Qt::green, Qt::cyan, Qt::blue}) {
            frame.fill(color);
            recorder.addFrame(frame);
        }

        VideoExportDialog dialog(recorder);
        auto *stage = dialog.findChild<QComboBox *>(
            QStringLiteral("videoExportPreviewStage"));
        auto *preview = dialog.findChild<QLabel *>(
            QStringLiteral("videoExportPreviewImage"));
        auto *position = dialog.findChild<QLabel *>(
            QStringLiteral("videoExportPreviewPosition"));
        QVERIFY(stage);
        QVERIFY(preview);
        QVERIFY(position);
        QCOMPARE(stage->count(), 3);
        QCOMPARE(preview->property("sourceFrameIndex").toInt(), 0);
        QVERIFY(position->text().contains(QStringLiteral("Quadro 1 de 5")));

        stage->setCurrentIndex(1);
        QCOMPARE(preview->property("sourceFrameIndex").toInt(), 2);
        stage->setCurrentIndex(2);
        QCOMPARE(preview->property("sourceFrameIndex").toInt(), 4);
        QVERIFY(position->text().contains(QStringLiteral("Quadro 5 de 5")));
        QCOMPARE(preview->property("sourceFrameSize").toSize(), QSize(96, 64));
    }

    void videoExportDialogReturnsSelectedSettings()
    {
        VideoExportDialog dialog;
        auto *duration = dialog.findChild<QSpinBox *>(
            QStringLiteral("videoExportDuration"));
        auto *fps = dialog.findChild<QComboBox *>(
            QStringLiteral("videoExportFps"));
        auto *resolution = dialog.findChild<QComboBox *>(
            QStringLiteral("videoExportResolution"));
        auto *quality = dialog.findChild<QComboBox *>(
            QStringLiteral("videoExportQuality"));
        auto *summary = dialog.findChild<QLabel *>(
            QStringLiteral("videoExportSummary"));
        QVERIFY(duration);
        QVERIFY(fps);
        QVERIFY(resolution);
        QVERIFY(quality);
        QVERIFY(summary);

        const VideoExportOptions defaults = dialog.options();
        QCOMPARE(defaults.targetDurationSeconds, 30);
        QCOMPARE(defaults.fps, 30);
        QCOMPARE(defaults.maxDimension, 0);
        QCOMPARE(defaults.quality, 88);

        duration->setValue(45);
        fps->setCurrentIndex(fps->findData(60));
        resolution->setCurrentIndex(resolution->findData(720));
        quality->setCurrentIndex(quality->findData(75));

        const VideoExportOptions selected = dialog.options();
        QCOMPARE(selected.targetDurationSeconds, 45);
        QCOMPARE(selected.fps, 60);
        QCOMPARE(selected.maxDimension, 720);
        QCOMPARE(selected.quality, 75);
        QVERIFY(summary->text().contains(QStringLiteral("45 s")));
        QVERIFY(summary->text().contains(QStringLiteral("60 FPS")));
        QVERIFY(summary->text().contains(QStringLiteral("2700 quadros")));
        QVERIFY(summary->text().contains(QStringLiteral("720 px no lado maior")));
        QVERIFY(summary->text().contains(QStringLiteral("equilibrada")));
    }

    void videoExportDialogClampsVeryLongRecordingDuration()
    {
        ProcessRecorder recorder;
        QImage frame(32, 24, QImage::Format_RGB32);
        frame.fill(Qt::red);
        recorder.addFrame(frame, 0);
        frame.fill(Qt::green);
        recorder.addFrame(frame, std::numeric_limits<qint64>::max() / 2);
        frame.fill(Qt::blue);
        recorder.addFrame(frame, std::numeric_limits<qint64>::max());
        QCOMPARE(recorder.durationMs(), std::numeric_limits<qint64>::max());

        VideoExportDialog dialog(recorder);
        auto *duration = dialog.findChild<QSpinBox *>(
            QStringLiteral("videoExportDuration"));
        QVERIFY(duration);
        QCOMPARE(duration->minimum(), 5);
        QCOMPARE(duration->maximum(), 600);
        QCOMPARE(duration->value(), 600);
    }

    void speedpaintDialogSavesEditableArtworkAtSelectedPoint()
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
        recorder.addFrame(frame, 0);
        QVERIFY(recorder.addProjectSnapshot(initialState, 0));

        document.addLayer();
        const QByteArray laterState = FileIO::projectData(document, true, &error);
        QVERIFY2(!laterState.isEmpty(), qPrintable(error));
        frame.fill(Qt::blue);
        recorder.addFrame(frame, 1000);
        QVERIFY(recorder.addProjectSnapshot(laterState, 1000));

        SpeedpaintDialog dialog(recorder);
        auto *timeline = dialog.findChild<QSlider *>(
            QStringLiteral("speedpaintTimeline"));
        auto *saveArtwork = dialog.findChild<QAction *>(
            QStringLiteral("speedpaintSaveArtworkAction"));
        auto *moreActions = dialog.findChild<QToolButton *>(
            QStringLiteral("speedpaintMoreActionsButton"));
        QVERIFY(timeline);
        QVERIFY(saveArtwork);
        QVERIFY(moreActions);
        const QVariantList snapshotMarkers =
            timeline->property("snapshotFrameIndices").toList();
        QCOMPARE(snapshotMarkers.size(), 2);
        QCOMPARE(snapshotMarkers.at(0).toInt(), 0);
        QCOMPARE(snapshotMarkers.at(1).toInt(), 1);
        QVERIFY(moreActions->menu());
        QVERIFY(moreActions->menu()->actions().contains(saveArtwork));

        timeline->setValue(1);
        QVERIFY(saveArtwork->isEnabled());

        const QString path = directory.filePath(QStringLiteral("etapa-editavel.aris"));
        QVERIFY2(dialog.saveCurrentArtworkState(path, &error), qPrintable(error));

        Document restored;
        QVERIFY2(FileIO::loadProject(restored, path, &error), qPrintable(error));
        QCOMPARE(restored.layerCount(), 3);
    }

    void speedpaintDialogSavesTheCurrentlySelectedFrame()
    {
        ProcessRecorder recorder;
        QImage frame(80, 60, QImage::Format_RGB32);
        frame.fill(Qt::red);
        recorder.addFrame(frame);
        frame.fill(Qt::green);
        recorder.addFrame(frame);
        frame.fill(Qt::blue);
        recorder.addFrame(frame);

        SpeedpaintDialog dialog(recorder);
        auto *timeline = dialog.findChild<QSlider *>(
            QStringLiteral("speedpaintTimeline"));
        auto *saveButton = dialog.findChild<QAction *>(
            QStringLiteral("speedpaintSaveFrameAction"));
        QVERIFY(timeline);
        QVERIFY(saveButton);

        timeline->setValue(2);
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(QStringLiteral("selected-frame.png"));
        QString error;
        QVERIFY2(dialog.saveCurrentFrame(path, &error), qPrintable(error));

        const QImage saved(path);
        QVERIFY(!saved.isNull());
        const QColor sample = saved.pixelColor(20, 20);
        QVERIFY(sample.blue() > 180);
        QVERIFY(sample.red() < 80);
    }

    void canvasSpeedpaintFrameIncludesAnUnfinishedBrushStroke()
    {
        MainWindow window;
        window.document()->reset(QSize(200, 120), Qt::white);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));

        Canvas *canvas = window.canvas();
        canvas->setTool(Canvas::Tool::Brush);
        canvas->settings().size = 18;
        canvas->setColor(Qt::black);

        const QPoint start = canvas->toWidget(QPointF(30, 60)).toPoint();
        const QPoint end = canvas->toWidget(QPointF(150, 60)).toPoint();
        QTest::mousePress(canvas, Qt::LeftButton, Qt::NoModifier, start);
        QMouseEvent move(QEvent::MouseMove, end, canvas->mapToGlobal(end),
                         Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(canvas, &move);

        const QImage liveFrame = canvas->speedpaintFrame();
        QVERIFY(!liveFrame.isNull());
        QVERIFY(liveFrame.pixelColor(90, 60) != QColor(Qt::white));

        QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, end);
    }

    void processRecordingCapturesAnActiveStrokeBeforeRelease()
    {
        MainWindow window;
        window.document()->reset(QSize(200, 120), Qt::white);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));

        auto *record = window.findChild<QAction *>(QStringLiteral("recordProcessAction"));
        QVERIFY(record);
        record->setChecked(true);
        QCOMPARE(window.recordedFrames(), 1);

        Canvas *canvas = window.canvas();
        canvas->setTool(Canvas::Tool::Brush);
        canvas->settings().size = 18;
        canvas->setColor(Qt::black);

        const QPoint start = canvas->toWidget(QPointF(30, 60)).toPoint();
        const QPoint end = canvas->toWidget(QPointF(150, 60)).toPoint();
        QTest::mousePress(canvas, Qt::LeftButton, Qt::NoModifier, start);
        QMouseEvent move(QEvent::MouseMove, end, canvas->mapToGlobal(end),
                         Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(canvas, &move);

        QTest::qWait(200);
        QVERIFY(window.recordedFrames() >= 2); // captura o traço ainda pressionado
        QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, end);
        QTRY_VERIFY(window.recordedFrames() >= 2);

        record->setChecked(false);
    }

    void processRecordingCapturesStrokesOnlyWhileActive()
    {
        MainWindow w;
        w.document()->reset(QSize(200, 100), Qt::white);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        auto *record = w.findChild<QAction *>(QStringLiteral("recordProcessAction"));
        QVERIFY(record);
        record->setChecked(true);
        QCOMPARE(w.recordedFrames(), 1);

        w.canvas()->setTool(Canvas::Tool::Brush);
        drag(w.canvas(), QPointF(20, 30), QPointF(180, 30));
        QTRY_VERIFY(w.recordedFrames() >= 2);
        const int framesAfterStroke = w.recordedFrames();

        record->setChecked(false);
        const int framesAfterPause = w.recordedFrames();
        QVERIFY(framesAfterPause >= framesAfterStroke);
        drag(w.canvas(), QPointF(20, 60), QPointF(180, 60));
        QTest::qWait(400);
        QCOMPARE(w.recordedFrames(), framesAfterPause);

        record->setChecked(true);
        QCOMPARE(w.recordedFrames(), framesAfterPause); // retomar não duplica o último quadro
        w.document()->reset(QSize(50, 50), Qt::white);
        QVERIFY(!record->isChecked());
        const int framesBeforeDiscard = w.recordedFrames();
        QVERIFY(framesBeforeDiscard >= framesAfterPause);
        w.findChild<QAction *>(QStringLiteral("discardRecordingAction"))->trigger();
        QCOMPARE(w.recordedFrames(), 0);
    }

    void speedpaintArchiveRepeatedSavesAndReopeningKeepLatestFrames()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString projectPath = directory.filePath(
            QStringLiteral("repeated-speedpaint-saves.aris"));

        Document source;
        source.reset(QSize(240, 120), Qt::white);
        QString error;
        QVERIFY2(FileIO::saveProject(source, projectPath, &error), qPrintable(error));

        MainWindow window;
        window.openPath(projectPath);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        Canvas *canvas = window.canvas();
        canvas->setTool(Canvas::Tool::Brush);
        canvas->settings().size = 20;
        canvas->settings().hardness = 1.0;
        canvas->setColor(Qt::black);

        auto *record = window.findChild<QAction *>(
            QStringLiteral("recordProcessAction"));
        QAction *save = nullptr;
        for (QAction *action : window.findChildren<QAction *>()) {
            if (action->text() == QStringLiteral("Salvar")) {
                save = action;
                break;
            }
        }
        QVERIFY(record);
        QVERIFY(save);
        QVERIFY(record->isChecked());

        drag(canvas, QPointF(20, 25), QPointF(220, 25));
        QTRY_VERIFY(window.recordedFrames() >= 2);
        record->setChecked(false);
        save->trigger();

        ProcessRecorder firstSave;
        const QString archivePath = projectPath + QStringLiteral(".speedpaint");
        QVERIFY2(firstSave.loadArchive(archivePath, &error), qPrintable(error));
        const int firstFrameCount = firstSave.frameCount();
        QVERIFY(firstFrameCount >= 2);
        QImage firstLatest = firstSave.frameAt(firstFrameCount - 1);
        QVERIFY(!firstLatest.isNull());
        QVERIFY(firstLatest.pixelColor(120, 25).red() < 100);
        QVERIFY(firstLatest.pixelColor(120, 90).red() > 220);

        record->setChecked(true);
        QCOMPARE(window.recordedFrames(), firstFrameCount);
        drag(canvas, QPointF(20, 90), QPointF(220, 90));
        QTRY_VERIFY(window.recordedFrames() > firstFrameCount);
        record->setChecked(false);
        save->trigger();

        ProcessRecorder secondSave;
        QVERIFY2(secondSave.loadArchive(archivePath, &error), qPrintable(error));
        QVERIFY(secondSave.frameCount() > firstFrameCount);
        const QImage secondLatest = secondSave.frameAt(secondSave.frameCount() - 1);
        QVERIFY(!secondLatest.isNull());
        QVERIFY(secondLatest.pixelColor(120, 25).red() < 100);
        QVERIFY(secondLatest.pixelColor(120, 90).red() < 100);

        MainWindow reopened;
        reopened.openPath(projectPath);
        QCOMPARE(reopened.recordedFrames(), secondSave.frameCount());
        auto *reopenedRecord = reopened.findChild<QAction *>(
            QStringLiteral("recordProcessAction"));
        QVERIFY(reopenedRecord);
        QVERIFY(reopenedRecord->isChecked());
    }

    void processRecordingCapturesUndoAndRedoStates()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString projectPath = directory.filePath(
            QStringLiteral("undo-redo-speedpaint.aris"));

        Document source;
        source.reset(QSize(200, 100), Qt::white);
        QString error;
        QVERIFY2(FileIO::saveProject(source, projectPath, &error), qPrintable(error));

        MainWindow window;
        window.openPath(projectPath);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        auto *record = window.findChild<QAction *>(
            QStringLiteral("recordProcessAction"));
        QAction *save = nullptr;
        for (QAction *action : window.findChildren<QAction *>()) {
            if (action->text() == QStringLiteral("Salvar")) {
                save = action;
                break;
            }
        }
        QVERIFY(record);
        QVERIFY(save);
        QVERIFY(record->isChecked());

        window.canvas()->setTool(Canvas::Tool::Brush);
        window.canvas()->settings().size = 18;
        window.canvas()->settings().hardness = 1.0;
        window.canvas()->setColor(Qt::black);
        drag(window.canvas(), QPointF(20, 50), QPointF(180, 50));
        QTRY_VERIFY(window.recordedFrames() >= 2);
        save->trigger();

        const QString archivePath = projectPath + QStringLiteral(".speedpaint");
        ProcessRecorder afterStroke;
        QVERIFY2(afterStroke.loadArchive(archivePath, &error), qPrintable(error));
        const QImage paintedFrame = afterStroke.frameAt(afterStroke.frameCount() - 1);
        QVERIFY(!paintedFrame.isNull());
        QVERIFY(paintedFrame.pixelColor(100, 50).red() < 100);

        const int framesAfterStroke = window.recordedFrames();
        window.document()->undoStack()->undo();
        QTRY_VERIFY(window.recordedFrames() > framesAfterStroke);
        save->trigger();

        ProcessRecorder afterUndo;
        QVERIFY2(afterUndo.loadArchive(archivePath, &error), qPrintable(error));
        const QImage undoneFrame = afterUndo.frameAt(afterUndo.frameCount() - 1);
        QVERIFY(!undoneFrame.isNull());
        QVERIFY(undoneFrame.pixelColor(100, 50).red() > 220);

        const int framesAfterUndo = window.recordedFrames();
        window.document()->undoStack()->redo();
        QTRY_VERIFY(window.recordedFrames() > framesAfterUndo);
        save->trigger();

        ProcessRecorder afterRedo;
        QVERIFY2(afterRedo.loadArchive(archivePath, &error), qPrintable(error));
        QVERIFY(afterRedo.frameCount() > afterUndo.frameCount());
        const QImage redoneFrame = afterRedo.frameAt(afterRedo.frameCount() - 1);
        QVERIFY(!redoneFrame.isNull());
        QVERIFY(redoneFrame.pixelColor(100, 50).red() < 100);
        for (int i = 1; i < afterRedo.frameCount(); ++i)
            QVERIFY(afterRedo.timestampAt(i) > afterRedo.timestampAt(i - 1));
    }


    void processRecordingResumeExcludesTimeSpentPaused()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString projectPath = directory.filePath(
            QStringLiteral("pause-resume.aris"));

        Document source;
        source.reset(QSize(200, 100), Qt::white);
        QString error;
        QVERIFY2(FileIO::saveProject(source, projectPath, &error), qPrintable(error));

        MainWindow window;
        window.openPath(projectPath);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        auto *record = window.findChild<QAction *>(
            QStringLiteral("recordProcessAction"));
        QVERIFY(record);
        QVERIFY(record->isChecked());

        Canvas *canvas = window.canvas();
        canvas->setTool(Canvas::Tool::Brush);
        canvas->settings().size = 18;
        canvas->setColor(Qt::black);

        auto drawTimedStroke = [canvas](int y) {
            const QPoint start = canvas->toWidget(QPointF(25, y)).toPoint();
            const QPoint end = canvas->toWidget(QPointF(175, y)).toPoint();
            QTest::mousePress(canvas, Qt::LeftButton, Qt::NoModifier, start);
            for (int step = 1; step <= 6; ++step) {
                const QPoint point(
                    start.x() + (end.x() - start.x()) * step / 6,
                    start.y() + (end.y() - start.y()) * step / 6);
                QMouseEvent move(QEvent::MouseMove, point, canvas->mapToGlobal(point),
                                 Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
                QApplication::sendEvent(canvas, &move);
                QTest::qWait(30);
            }
            QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier, end);
        };

        drawTimedStroke(30);
        QTRY_VERIFY(window.recordedFrames() >= 2);
        record->setChecked(false);
        const int framesAfterFirstStroke = window.recordedFrames();
        QVERIFY(framesAfterFirstStroke >= 2);

        // O tempo entre gestos não deve fazer parte da linha do tempo ativa.
        QTest::qWait(750);

        record->setChecked(true);
        drawTimedStroke(70);
        QTRY_VERIFY(window.recordedFrames() > framesAfterFirstStroke);
        record->setChecked(false);

        QAction *saveAction = nullptr;
        for (QAction *action : window.findChildren<QAction *>()) {
            if (action->text() == QStringLiteral("Salvar")) {
                saveAction = action;
                break;
            }
        }
        QVERIFY(saveAction);
        saveAction->trigger();

        ProcessRecorder restored;
        QVERIFY2(restored.loadArchive(projectPath + QStringLiteral(".speedpaint"),
                                      &error), qPrintable(error));
        QVERIFY(restored.frameCount() >= 3);
        QCOMPARE(restored.timestampAt(0), qint64(0));
        for (int i = 1; i < restored.frameCount(); ++i)
            QVERIFY(restored.timestampAt(i) > restored.timestampAt(i - 1));

        // Dois gestos de 180 ms devem continuar abaixo de 700 ms, mesmo com
        // a pausa longa entre eles.
        QVERIFY2(restored.durationMs() < 700,
                 qPrintable(QStringLiteral("Duração gravada: %1 ms")
                                .arg(restored.durationMs())));
    }

    void parallelRulerStraightensTheStroke()
    {
        MainWindow w;
        w.document()->reset(QSize(200, 200), Qt::white);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        Canvas *c = w.canvas();
        auto *parallel = w.findChild<QAction *>(QStringLiteral("rulerParallelAction"));
        QVERIFY(parallel);
        parallel->trigger();
        QCOMPARE(c->drawingRuler().type, DrawingRuler::Type::Parallel);
        c->setTool(Canvas::Tool::Brush);
        c->settings().size = 6;
        drag(c, QPointF(20, 50), QPointF(180, 150)); // gesto em diagonal
        const QImage art = w.document()->composite();
        QVERIFY(art.pixelColor(150, 50) != QColor(Qt::white));  // seguiu na horizontal
        QCOMPARE(art.pixelColor(150, 131), QColor(Qt::white));  // e não em diagonal
    }

    void curvedRulerConstrainsBrushAndItsHandlesCanBeEdited()
    {
        MainWindow w;
        w.resize(900, 700);
        w.document()->reset(QSize(200, 200), Qt::white);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));

        QAction *curved = w.findChild<QAction *>(QStringLiteral("rulerCurvedAction"));
        QVERIFY(curved);
        curved->trigger();

        Canvas *c = w.canvas();
        DrawingRuler ruler = c->drawingRuler();
        QCOMPARE(ruler.type, DrawingRuler::Type::Curved);
        c->settings().size = 8.0;
        c->settings().opacity = 1.0;
        c->setColor(Qt::black);
        // Evita os pontos de extremidade: eles são alças de edição da régua.
        const QPointF strokeStart = ruler.curvePoint(0.08);
        const QPointF strokeEnd = ruler.curvePoint(0.92);
        drag(c, strokeStart, strokeEnd);

        const QImage art = w.document()->composite();
        const QPointF bend = ruler.curvePoint(0.25);
        const QPointF chord = strokeStart + (strokeEnd - strokeStart)
            * ((0.25 - 0.08) / (0.92 - 0.08));
        auto hasInkNear = [&art](const QPointF &point) {
            for (int y = qRound(point.y()) - 3; y <= qRound(point.y()) + 3; ++y) {
                for (int x = qRound(point.x()) - 3; x <= qRound(point.x()) + 3; ++x) {
                    if (art.rect().contains(x, y) && art.pixelColor(x, y) != QColor(Qt::white))
                        return true;
                }
            }
            return false;
        };
        QVERIFY(hasInkNear(bend));
        QVERIFY(!hasInkNear(chord));

        const QPointF movedControl(48, 55);
        QTest::mousePress(c, Qt::LeftButton, Qt::NoModifier,
                          c->toWidget(ruler.curveControl1).toPoint());
        QTest::mouseMove(c, c->toWidget(movedControl).toPoint(), 20);
        QTest::mouseRelease(c, Qt::LeftButton, Qt::NoModifier,
                            c->toWidget(movedControl).toPoint());
        QVERIFY(QLineF(c->drawingRuler().curveControl1, movedControl).length() < 1.0);
    }

    void draggingWithBalloonToolCreatesABalloonLayer()
    {
        MainWindow w;
        w.document()->reset(QSize(400, 400), Qt::white);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        auto *tool = w.findChild<QAction *>(QStringLiteral("balloonToolAction"));
        QVERIFY(tool);
        tool->trigger();
        QCOMPARE(w.canvas()->tool(), Canvas::Tool::Balloon);
        drag(w.canvas(), QPointF(100, 100), QPointF(300, 220));
        QTimer::singleShot(0, [] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dialog)
                return;
            dialog->findChild<QPlainTextEdit *>(QStringLiteral("balloonText"))
                ->setPlainText(QStringLiteral("Olá!"));
            dialog->accept();
        });
        Document *doc = w.document();
        QTRY_COMPARE(doc->layerCount(), 3);
        QCOMPARE(doc->layer(2).name, QStringLiteral("Balão: Olá!"));
        QCOMPARE(doc->activeIndex(), 1); // continua na camada em que se desenhava
        QCOMPARE(doc->layer(2).image.pixelColor(200, 105).alpha(), 255);
    }

    void timelineThumbnailCacheTracksEveryNonDestructiveEffect()
    {
        MainWindow w;
        Document *doc = w.document();
        doc->reset(QSize(64, 48), Qt::white);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.findChild<QAction *>(QStringLiteral("animationAction"))->trigger();
        auto *list = w.findChild<QListWidget *>(QStringLiteral("frameList"));
        QTRY_COMPARE(list->count(), 1);

        QImage art(doc->size(), QImage::Format_ARGB32_Premultiplied);
        art.fill(Qt::transparent);
        {
            QPainter painter(&art);
            painter.fillRect(QRect(22, 15, 20, 18), QColor(35, 65, 110, 255));
        }
        doc->replacePixels(1, doc->rect(), art, QStringLiteral("Arte"));
        QTRY_VERIFY(!list->item(0)->icon().isNull());
        QTest::qWait(220);
        const QImage before = list->item(0)->icon().pixmap(QSize(160, 112)).toImage();

        LayerAdjustments balance;
        balance.enabled = true;
        balance.midtonesMagentaGreen = 100;
        balance.preserveLuminosity = false;
        doc->setLayerAdjustments(1, balance);
        QTRY_VERIFY_WITH_TIMEOUT(
            list->item(0)->icon().pixmap(QSize(160, 112)).toImage() != before, 2000);
        const QImage afterBalance =
            list->item(0)->icon().pixmap(QSize(160, 112)).toImage();

        LayerEffects effects;
        effects.glowEnabled = true;
        effects.glowColor = QColor(255, 40, 190, 255);
        effects.glowSize = 18;
        effects.glowOpacity = 100;
        effects.shadowEnabled = true;
        effects.shadowColor = QColor(20, 30, 50, 255);
        effects.shadowOffsetX = 6;
        effects.shadowOffsetY = 5;
        effects.shadowBlur = 4;
        effects.shadowOpacity = 85;
        effects.outlineEnabled = true;
        effects.outlineColor = QColor(20, 220, 180, 255);
        effects.outlineSize = 4;
        doc->setLayerEffects(1, effects);
        QTRY_VERIFY_WITH_TIMEOUT(
            list->item(0)->icon().pixmap(QSize(160, 112)).toImage() != afterBalance, 2000);
    }

    void recordedActionAppearsInTheMenuAndRuns()
    {
        QSettings().remove(QStringLiteral("autoActions"));
        MainWindow w;
        Document *doc = w.document();
        doc->reset(QSize(100, 80), Qt::white);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.findChild<QAction *>(QStringLiteral("recordStepsAction"))->trigger();
        doc->addLayer();
        doc->setLayerOpacity(doc->activeIndex(), 0.3);
        QTimer::singleShot(200, &w, [] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            QVERIFY(dialog);
            dialog->accept();
        });
        w.findChild<QAction *>(QStringLiteral("recordStepsAction"))->trigger();
        QTRY_VERIFY(w.findChild<QAction *>(QStringLiteral("autoAction_0")));
        const int layers = doc->layerCount();
        w.findChild<QAction *>(QStringLiteral("autoAction_0"))->trigger();
        QCOMPARE(doc->layerCount(), layers + 1);
        QCOMPARE(doc->activeLayer().opacity, 0.3);
        QSettings().remove(QStringLiteral("autoActions"));
    }

    void pageManagerAddsAndSwitchesPages()
    {
        MainWindow w;
        Document *doc = w.document();
        doc->reset(QSize(100, 80), Qt::white);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        QTimer::singleShot(200, &w, [doc] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            QVERIFY(dialog);
            dialog->findChild<QPushButton *>(QStringLiteral("addPageButton"))->click();
            auto *list = dialog->findChild<QListWidget *>(QStringLiteral("pageList"));
            QCOMPARE(list->count(), 2);
            QCOMPARE(doc->currentPage(), 1);
            list->setCurrentRow(0);
            QCOMPARE(doc->currentPage(), 0);
            dialog->accept();
        });
        w.findChild<QAction *>(QStringLiteral("managePagesAction"))->trigger();
        QCOMPARE(doc->pageCount(), 2);
        w.findChild<QAction *>(QStringLiteral("nextPageAction"))->trigger();
        QCOMPARE(doc->currentPage(), 1);
        doc->undoStack()->setClean(); // para fechar sem perguntar
    }

    void vectorLayerKeepsStrokesEditable()
    {
        MainWindow w;
        Document *doc = w.document();
        doc->reset(QSize(200, 150), Qt::white);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.findChild<QAction *>(QStringLiteral("newVectorLayerAction"))->trigger();
        w.canvas()->settings().size = 10;
        w.canvas()->setStabilizer(0.0);
        drag(w.canvas(), {30, 40}, {120, 40});
        drag(w.canvas(), {30, 90}, {120, 90});
        auto strokes = [doc] {
            return LayerObject::unpack(doc->activeLayer().object, doc->activeLayer().image);
        };
        QCOMPARE(strokes().kind, LayerObject::Kind::Vector);
        QCOMPARE(strokes().strokes.size(), 2);
        QVERIFY(doc->composite().pixelColor(70, 40).lightness() < 100);
        doc->undoStack()->undo();
        QCOMPARE(strokes().strokes.size(), 1);
        doc->undoStack()->redo();

        QTimer::singleShot(200, &w, [] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            QVERIFY(dialog);
            auto *view = dialog->findChild<VectorView *>(QStringLiteral("vectorView"));
            QTest::mouseClick(view, Qt::LeftButton, {}, view->toWidget({70, 40}).toPoint());
            QCOMPARE(view->selected(), 0);
            dialog->findChild<QSlider *>(QStringLiteral("vectorWidth"))->setValue(30);
            dialog->accept();
        });
        w.findChild<QAction *>(QStringLiteral("editStrokesAction"))->trigger();
        QCOMPARE(strokes().strokes.at(0).width, 30.0);
        QVERIFY(doc->composite().pixelColor(70, 52).lightness() < 100);

        w.canvas()->setTool(Canvas::Tool::Eraser);
        drag(w.canvas(), {70, 80}, {70, 100});
        QCOMPARE(strokes().strokes.size(), 1);
        QCOMPARE(doc->composite().pixelColor(40, 90), QColor(Qt::white));
    }

    void vectorLayerDrawingAndEraserFollowSymmetry()
    {
        MainWindow w;
        Document *doc = w.document();
        doc->reset(QSize(200, 120), Qt::white);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.findChild<QAction *>(QStringLiteral("newVectorLayerAction"))->trigger();
        w.canvas()->settings().size = 8;
        w.canvas()->setStabilizer(0.0);
        w.canvas()->setSymmetry(true, false, 1);
        w.canvas()->setSymmetryCenter({80, 60});
        drag(w.canvas(), {25, 40}, {65, 40});

        auto strokes = [doc] {
            return LayerObject::unpack(doc->activeLayer().object, doc->activeLayer().image);
        };
        QCOMPARE(strokes().kind, LayerObject::Kind::Vector);
        QCOMPARE(strokes().strokes.size(), 2);
        QVERIFY(doc->composite().pixelColor(45, 40).lightness() < 100);
        QVERIFY(doc->composite().pixelColor(115, 40).lightness() < 100);

        w.canvas()->setTool(Canvas::Tool::Eraser);
        w.canvas()->settings().size = 16;
        drag(w.canvas(), {45, 40}, {45, 40});
        QCOMPARE(strokes().strokes.size(), 0);
        QCOMPARE(doc->composite().pixelColor(45, 40), QColor(Qt::white));
        QCOMPARE(doc->composite().pixelColor(115, 40), QColor(Qt::white));
    }

    void applicationIconUsesEmbeddedArtwork()
    {
        const QIcon icon = Icons::applicationIcon();
        QVERIFY(!icon.isNull());
        for (int size : {16, 24, 32, 48, 64, 128, 256}) {
            const QImage iconImage = Icons::applicationIconImage(size);
            QVERIFY(!iconImage.isNull());
            QCOMPARE(iconImage.size(), QSize(size, size));
            QVERIFY(iconImage.pixelColor(size / 2, size / 2).alpha() > 0);
            QCOMPARE(iconImage.pixelColor(0, 0).alpha(), 0);
            QVERIFY(iconImage.pixelColor(size / 2, 0).alpha() > 0);

            const QPixmap pixmap = icon.pixmap(QSize(size, size));
            QVERIFY(!pixmap.isNull());
            QCOMPARE(pixmap.size(), QSize(size, size));
        }
    }

    void vectorShapeToolsRemainEditableOnVectorLayers()
    {
        MainWindow w;
        Document *doc = w.document();
        doc->reset(QSize(160, 120), Qt::white);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.findChild<QAction *>(QStringLiteral("newVectorLayerAction"))->trigger();

        w.canvas()->settings().size = 6;
        w.canvas()->setFillShapes(true);
        w.canvas()->setTool(Canvas::Tool::Rectangle);
        drag(w.canvas(), {25, 20}, {85, 75});

        auto object = [doc] {
            return LayerObject::unpack(doc->activeLayer().object, doc->activeLayer().image);
        };
        QCOMPARE(object().kind, LayerObject::Kind::Vector);
        QCOMPARE(object().strokes.size(), 1);
        QVERIFY(object().strokes.first().closed);
        QVERIFY(object().strokes.first().filled);
        QCOMPARE(doc->composite().pixelColor(55, 45), QColor(Qt::black));

        w.canvas()->setFillShapes(false);
        w.canvas()->setTool(Canvas::Tool::Ellipse);
        drag(w.canvas(), {95, 20}, {145, 75});
        QCOMPARE(object().kind, LayerObject::Kind::Vector);
        QCOMPARE(object().strokes.size(), 2);
        QVERIFY(object().strokes.at(1).closed);
        QVERIFY(!object().strokes.at(1).filled);
        QVERIFY(doc->composite().pixelColor(120, 20).lightness() < 100);

        doc->undoStack()->undo();
        QCOMPARE(object().strokes.size(), 1);
        doc->undoStack()->redo();
        QCOMPARE(object().strokes.size(), 2);
    }

    void vectorEditorCanToggleClosedShapeFill()
    {
        Document doc;
        doc.reset(QSize(100, 80), Qt::white);
        VectorStroke shape;
        shape.points = {{10, 10}, {90, 10}, {90, 70}, {10, 70}};
        shape.width = 6;
        shape.closed = true;
        shape.filled = true;

        VectorDialog dialog(doc, doc.activeIndex(), {shape});
        auto *view = dialog.findChild<VectorView *>(QStringLiteral("vectorView"));
        auto *fill = dialog.findChild<QCheckBox *>(QStringLiteral("vectorFill"));
        QVERIFY(view);
        QVERIFY(fill);
        view->select(0);
        QVERIFY(fill->isEnabled());
        QVERIFY(fill->isChecked());

        fill->setChecked(false);
        QVERIFY(!dialog.strokes().first().filled);
        fill->setChecked(true);
        QVERIFY(dialog.strokes().first().filled);
        QCOMPARE(dialog.strokes().first().points, shape.points);
        QCOMPARE(dialog.strokes().first().closed, true);
    }

    void vectorEditorCanInsertNodesOnClosedShapeEdges()
    {
        Document doc;
        doc.reset(QSize(100, 80), Qt::white);
        VectorStroke shape;
        shape.points = {{10, 10}, {90, 10}, {90, 70}, {10, 70}};
        shape.width = 8;
        shape.widths = {2, 4, 6, 8};
        shape.closed = true;
        shape.filled = true;

        VectorView view(doc, doc.activeIndex(), {shape});
        view.resize(500, 400);
        view.select(0);
        view.show();
        QApplication::processEvents();

        QTest::mouseDClick(&view, Qt::LeftButton, Qt::NoModifier,
                           view.toWidget({10, 40}).toPoint());
        QCOMPARE(view.strokes().first().points.size(), 5);
        QCOMPARE(view.strokes().first().points.last(), QPointF(10, 40));
        QCOMPARE(view.strokes().first().widths.last(), qreal(5.0));
        QVERIFY(view.strokes().first().closed);
        QVERIFY(view.strokes().first().filled);
    }

    void vectorEditorKeepsPressureProfileWhenEditingNodes()
    {
        Document doc;
        doc.reset(QSize(100, 80), Qt::white);

        VectorStroke stroke;
        stroke.points = {{10, 40}, {90, 40}};
        stroke.width = 10;
        stroke.widths = {2, 10};
        stroke.color = Qt::red;

        VectorView view(doc, doc.activeIndex(), {stroke});
        view.resize(500, 400);
        view.select(0);
        view.show();
        QApplication::processEvents();
        const QPoint middle = view.toWidget({50, 40}).toPoint();
        QTest::mouseDClick(&view, Qt::LeftButton, Qt::NoModifier, middle);
        QCOMPARE(view.strokes().first().points.size(), 3);
        QCOMPARE(view.strokes().first().widths.size(), 3);
        QCOMPARE(view.strokes().first().widths.at(1), qreal(6.0));

        QTest::mouseClick(&view, Qt::RightButton, Qt::NoModifier, middle);
        QCOMPARE(view.strokes().first().points.size(), 2);
        QCOMPARE(view.strokes().first().widths.size(), 2);

        view.setWidth(20);
        QCOMPARE(view.strokes().first().widths.at(0), qreal(4.0));
        QCOMPARE(view.strokes().first().widths.at(1), qreal(20.0));
    }

    void timelineTreatsFolderAndAdjustmentLayersAsOneFrame()
    {
        MainWindow window;
        Document *document = window.document();
        document->reset(QSize(64, 48), Qt::white);
        document->addLayer();
        QVERIFY(document->createGroup({1, 2}, QStringLiteral("Quadro composto")));
        document->setActiveIndex(1);
        document->addAdjustmentLayer();
        QVERIFY(document->layer(document->activeIndex()).adjustmentLayer);

        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        window.findChild<QAction *>(QStringLiteral("animationAction"))->trigger();

        auto *list = window.findChild<QListWidget *>(QStringLiteral("frameList"));
        QTRY_COMPARE(list->count(), 1);

        // The two raster layers and their adjustment layer are a single frame.
        window.findChild<QToolButton *>(QStringLiteral("addFrameButton"))->click();
        QTRY_COMPARE(list->count(), 2);
        QCOMPARE(Animation::frames(*document).size(), 2);
        QVERIFY(!list->item(0)->icon().isNull());
        QVERIFY(!list->item(1)->icon().isNull());
    }

    void timelineShowsOneFrameAtATime()
    {
        MainWindow w;
        Document *doc = w.document();
        doc->reset(QSize(200, 150), Qt::white);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        auto *timeline = w.findChild<QFrame *>(QStringLiteral("timeline"));
        QVERIFY(timeline && timeline->isHidden());
        w.findChild<QAction *>(QStringLiteral("animationAction"))->trigger();
        QVERIFY(!timeline->isHidden());
        auto *list = w.findChild<QListWidget *>(QStringLiteral("frameList"));
        QTRY_COMPARE(list->count(), 1);
        w.canvas()->settings().size = 20;
        w.canvas()->setStabilizer(0.0);
        drag(w.canvas(), {40, 40}, {60, 40});
        w.findChild<QToolButton *>(QStringLiteral("addFrameButton"))->click();
        QTRY_COMPARE(list->count(), 2);
        // No quadro 2 o desenho do quadro 1 não aparece na imagem usada pelo conta-gotas.
        QCOMPARE(w.canvas()->shownComposite().pixelColor(50, 40), QColor(Qt::white));
        // ...mas aparece esmaecido na tela, pelo papel de seda.
        const QPoint at = w.canvas()->toWidget(QPointF(50, 40)).toPoint();
        QTRY_VERIFY(w.canvas()->grab().toImage().pixelColor(at * w.canvas()->devicePixelRatio())
                        != QColor(Qt::white));
        list->setCurrentRow(0);
        QVERIFY(w.canvas()->shownComposite().pixelColor(50, 40).lightness() < 100);

        w.findChild<QToolButton *>(QStringLiteral("playButton"))->click();
        QTest::qWait(300);
        w.findChild<QToolButton *>(QStringLiteral("playButton"))->click();
        w.findChild<QToolButton *>(QStringLiteral("removeFrameButton"))->click();
        QTRY_COMPARE(list->count(), 1);
        doc->undoStack()->undo();
        QTRY_COMPARE(list->count(), 2);
    }

    void timelineBatchEditsSelectedFrameDurationsInOneUndoStep()
    {
        MainWindow window;
        Document *document = window.document();
        document->reset(QSize(64, 48), Qt::white);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        window.findChild<QAction *>(QStringLiteral("animationAction"))->trigger();

        auto *list = window.findChild<QListWidget *>(QStringLiteral("frameList"));
        auto *hold = window.findChild<QSpinBox *>(QStringLiteral("frameHoldSpin"));
        auto *background = window.findChild<QCheckBox *>(
            QStringLiteral("fixedBackgroundCheck"));
        auto *info = window.findChild<QLabel *>(QStringLiteral("animationInfo"));
        QVERIFY(list && hold && background && info);
        QCOMPARE(list->selectionMode(), QAbstractItemView::ExtendedSelection);

        // Sem fundo fixo, a camada de base também participa da animação.
        background->setChecked(false);
        window.findChild<QToolButton *>(QStringLiteral("addFrameButton"))->click();
        window.findChild<QToolButton *>(QStringLiteral("addFrameButton"))->click();
        QTRY_COMPARE(list->count(), 4);
        QCOMPARE(Animation::holds(*document), (QVector<int>{1, 1, 1, 1}));

        list->setCurrentRow(2);
        list->clearSelection();
        list->item(0)->setSelected(true);
        list->item(2)->setSelected(true);
        QCOMPARE(list->selectedItems().size(), 2);
        QVERIFY(info->text().contains(QStringLiteral("2 selecionados")));
        QVERIFY(hold->toolTip().contains(QStringLiteral("Ctrl")));

        const int historyBefore = document->undoStack()->count();
        hold->setValue(4);
        QCOMPARE(Animation::holds(*document), (QVector<int>{4, 1, 4, 1}));
        QCOMPARE(document->undoStack()->count(), historyBefore + 1);
        QTRY_COMPARE(list->item(0)->text(), QStringLiteral("1 · 4t"));
        QVERIFY(list->item(0)->toolTip().contains(QStringLiteral("500 ms")));

        document->undoStack()->undo();
        QCOMPARE(Animation::holds(*document), (QVector<int>{1, 1, 1, 1}));
        document->undoStack()->redo();
        QCOMPARE(Animation::holds(*document), (QVector<int>{4, 1, 4, 1}));
    }

    void timelineNavigatesDirectlyByOneBasedFrameNumber()
    {
        MainWindow window;
        Document *document = window.document();
        document->reset(QSize(64, 48), Qt::white);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        window.findChild<QAction *>(QStringLiteral("animationAction"))->trigger();

        auto *list = window.findChild<QListWidget *>(QStringLiteral("frameList"));
        auto *frameNumber = window.findChild<QSpinBox *>(
            QStringLiteral("frameNumberSpin"));
        auto *background = window.findChild<QCheckBox *>(
            QStringLiteral("fixedBackgroundCheck"));
        QVERIFY(list && frameNumber && background);

        background->setChecked(false);
        window.findChild<QToolButton *>(QStringLiteral("addFrameButton"))->click();
        window.findChild<QToolButton *>(QStringLiteral("addFrameButton"))->click();
        QTRY_COMPARE(list->count(), 4);
        QCOMPARE(frameNumber->maximum(), 4);
        QVERIFY(frameNumber->toolTip().contains(QStringLiteral("Enter")));

        frameNumber->setValue(3);
        QTRY_COMPARE(document->activeIndex(), 2);
        QTRY_COMPARE(list->currentRow(), 2);
        QCOMPARE(frameNumber->value(), 3);

        frameNumber->setValue(4);
        QTRY_COMPARE(document->activeIndex(), 3);
        QTRY_COMPARE(list->currentRow(), 3);
        QCOMPARE(frameNumber->value(), 4);

        frameNumber->setValue(1);
        QTRY_COMPARE(document->activeIndex(), 0);
        QTRY_COMPARE(list->currentRow(), 0);
        QCOMPARE(frameNumber->value(), 1);

        list->setCurrentRow(1);
        QTRY_COMPARE(frameNumber->value(), 2);
        QCOMPARE(document->activeIndex(), 1);
    }

    void timelineMovesMultipleSelectedFramesTogetherAndUndoesAsOneStep()
    {
        MainWindow window;
        Document *document = window.document();
        document->reset(QSize(64, 48), Qt::white);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        window.findChild<QAction *>(QStringLiteral("animationAction"))->trigger();

        auto *list = window.findChild<QListWidget *>(QStringLiteral("frameList"));
        auto *background = window.findChild<QCheckBox *>(
            QStringLiteral("fixedBackgroundCheck"));
        auto *moveRight = window.findChild<QToolButton *>(
            QStringLiteral("frameRightButton"));
        auto *moveLeft = window.findChild<QToolButton *>(
            QStringLiteral("frameLeftButton"));
        QVERIFY(list && background && moveRight && moveLeft);
        background->setChecked(false);

        auto *add = window.findChild<QToolButton *>(QStringLiteral("addFrameButton"));
        for (int i = 0; i < 4; ++i)
            add->click();
        QTRY_COMPARE(list->count(), 6);

        QVector<QString> originalNames;
        for (int i = 0; i < document->layerCount(); ++i)
            originalNames.append(document->layer(i).name);
        QCOMPARE(originalNames.size(), 6);
        QVERIFY(originalNames.at(0) != originalNames.at(1));

        // Uma seleção que encosta no início não pode ser parcialmente movida.
        list->setCurrentRow(2);
        list->clearSelection();
        list->item(0)->setSelected(true);
        list->item(2)->setSelected(true);
        const int boundaryHistory = document->undoStack()->count();
        moveLeft->click();
        QCOMPARE(document->undoStack()->count(), boundaryHistory);
        for (int i = 0; i < originalNames.size(); ++i)
            QCOMPARE(document->layer(i).name, originalNames.at(i));

        list->setCurrentRow(3);
        list->clearSelection();
        list->item(1)->setSelected(true);
        list->item(3)->setSelected(true);
        QCOMPARE(list->selectedItems().size(), 2);
        const int historyBefore = document->undoStack()->count();

        moveRight->click();
        const QVector<QString> movedNames = {
            originalNames.at(0), originalNames.at(2), originalNames.at(1),
            originalNames.at(4), originalNames.at(3), originalNames.at(5)
        };
        for (int i = 0; i < movedNames.size(); ++i)
            QCOMPARE(document->layer(i).name, movedNames.at(i));
        QCOMPARE(document->undoStack()->count(), historyBefore + 1);
        QCOMPARE(list->selectedItems().size(), 2);
        QVERIFY(list->item(2)->isSelected());
        QVERIFY(list->item(4)->isSelected());

        document->undoStack()->undo();
        for (int i = 0; i < originalNames.size(); ++i)
            QCOMPARE(document->layer(i).name, originalNames.at(i));
        document->undoStack()->redo();
        for (int i = 0; i < movedNames.size(); ++i)
            QCOMPARE(document->layer(i).name, movedNames.at(i));

        // A seleção restaurada também pode voltar para a esquerda como lote.
        moveLeft->click();
        for (int i = 0; i < originalNames.size(); ++i)
            QCOMPARE(document->layer(i).name, originalNames.at(i));
        QCOMPARE(list->selectedItems().size(), 2);
        QVERIFY(list->item(1)->isSelected());
        QVERIFY(list->item(3)->isSelected());
    }

    void canvasAndAnimationTimelineUseResizableSplitter()
    {
        MainWindow window;
        auto *splitter = window.findChild<QSplitter *>(
            QStringLiteral("canvasTimelineSplitter"));
        auto *timeline = window.findChild<Timeline *>();
        QVERIFY(splitter);
        QVERIFY(timeline);
        QCOMPARE(splitter->orientation(), Qt::Vertical);
        QCOMPARE(splitter->handleWidth(), 8);
        QCOMPARE(splitter->widget(0), static_cast<QWidget *>(window.canvas()));
        QCOMPARE(splitter->widget(1), static_cast<QWidget *>(timeline));
        QVERIFY(!splitter->isCollapsible(0));
        QVERIFY(splitter->isCollapsible(1));
        QVERIFY(splitter->handle(1));
        QCOMPARE(splitter->handle(1)->accessibleName(),
                 QStringLiteral("Divisor entre desenho e linha do tempo"));
        QVERIFY(splitter->handle(1)->toolTip().contains(QStringLiteral("Arraste")));

        window.initializeNewDocument(QSize(320, 180), Qt::white);
        window.startAnimation(16);
        QVERIFY(!timeline->isHidden());

        window.resize(1180, 820);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QTRY_VERIFY(splitter->sizes().at(1) >= 150);
        splitter->setSizes({520, 220});
        QCoreApplication::processEvents();
        const QList<int> sizes = splitter->sizes();
        QCOMPARE(sizes.size(), 2);
        QVERIFY(sizes.at(0) > sizes.at(1));
        QVERIFY(splitter->handle(1)->isEnabled());
    }

    void animationTimelineSeparatesTransportAndPlaybackSettings()
    {
        Document document;
        document.reset(QSize(160, 120), Qt::white);
        AnimationSettings settings = document.animation();
        settings.enabled = true;
        settings.fps = 12;
        document.setAnimation(settings);
        document.addLayer();
        document.addLayer();
        Canvas canvas(&document);
        Timeline timeline(&document, &canvas);

        auto *playbackOptions = timeline.findChild<QFrame *>(
            QStringLiteral("animationPlaybackOptionsRow"));
        auto *fps = timeline.findChild<QSpinBox *>(QStringLiteral("fpsSpin"));
        auto *mode = timeline.findChild<QComboBox *>(
            QStringLiteral("playbackModeCombo"));
        auto *frameNumber = timeline.findChild<QSpinBox *>(
            QStringLiteral("frameNumberSpin"));
        auto *play = timeline.findChild<QToolButton *>(
            QStringLiteral("playButton"));
        auto *addFrame = timeline.findChild<QToolButton *>(
            QStringLiteral("addFrameButton"));
        QVERIFY(playbackOptions);
        QVERIFY(fps);
        QVERIFY(mode);
        QVERIFY(frameNumber);
        QVERIFY(play);
        QVERIFY(addFrame);
        QVERIFY(playbackOptions->isAncestorOf(fps));
        QVERIFY(playbackOptions->isAncestorOf(mode));
        QVERIFY(playbackOptions->isAncestorOf(frameNumber));
        QVERIFY(!playbackOptions->isAncestorOf(play));
        QVERIFY(!playbackOptions->isAncestorOf(addFrame));
    }

    void animationAudioTrackDialogEditsClipsAndReordersTracks()
    {
        MainWindow w;
        w.document()->reset(QSize(80, 60), Qt::white);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.findChild<QAction *>(QStringLiteral("animationAction"))->trigger();

        AnimationSettings settings = w.document()->animation();
        AudioTrack track;
        track.path = QStringLiteral("ambiente-a.wav");
        track.offsetMs = 250;
        track.volume = 75;
        track.trackId = 11;
        AudioTrack secondTrack;
        secondTrack.path = QStringLiteral("ambiente-b.wav");
        secondTrack.trackId = 22;
        settings.audio = {track, secondTrack};
        w.document()->setAnimation(settings);

        auto *audioButton = w.findChild<QToolButton *>(
            QStringLiteral("audioTracksButton"));
        QVERIFY(audioButton);
        QTimer::singleShot(0, &w, [&w] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            QVERIFY(dialog);
            auto *fadeIn = dialog->findChild<QSpinBox *>(QStringLiteral("audioFadeInSpin"));
            auto *fadeOut = dialog->findChild<QSpinBox *>(QStringLiteral("audioFadeOutSpin"));
            auto *trimStart = dialog->findChild<QSpinBox *>(QStringLiteral("audioTrimStartSpin"));
            auto *trimEnd = dialog->findChild<QSpinBox *>(QStringLiteral("audioTrimEndSpin"));
            auto *offset = dialog->findChild<QSpinBox *>(QStringLiteral("audioOffsetSpin"));
            auto *trackVolume = dialog->findChild<QSpinBox *>(QStringLiteral("audioTrackVolumeSpin"));
            auto *clipVolume = dialog->findChild<QSpinBox *>(QStringLiteral("audioVolumeSpin"));
            auto *masterVolume = dialog->findChild<QSpinBox *>(QStringLiteral("audioMasterVolumeSpin"));
            auto *trackMute = dialog->findChild<QCheckBox *>(QStringLiteral("audioTrackMuteCheck"));
            auto *clipMute = dialog->findChild<QCheckBox *>(QStringLiteral("audioClipMuteCheck"));
            auto *snap = dialog->findChild<QCheckBox *>(QStringLiteral("audioSnapCheck"));
            auto *moveDown = dialog->findChild<QPushButton *>(QStringLiteral("audioMoveDownButton"));
            auto *moveUp = dialog->findChild<QPushButton *>(QStringLiteral("audioMoveUpButton"));
            auto *clipTimeline = dialog->findChild<QWidget *>(QStringLiteral("audioClipTimeline"));
            auto *duplicate = dialog->findChild<QPushButton *>(QStringLiteral("audioDuplicateButton"));
            auto *reselect = dialog->findChild<QPushButton *>(QStringLiteral("audioReselectButton"));
            auto *zoom = dialog->findChild<QSlider *>(QStringLiteral("audioTimelineZoomSlider"));
            auto *laneHeight = dialog->findChild<QSpinBox *>(QStringLiteral("audioLaneHeightSpin"));
            auto *trackList = dialog->findChild<QListWidget *>(QStringLiteral("audioTrackList"));
            QVERIFY(fadeIn && fadeOut && trimStart && trimEnd && offset);
            QVERIFY(trackVolume && clipVolume && masterVolume);
            QVERIFY(trackMute && clipMute && snap && moveDown && moveUp);
            QVERIFY(clipTimeline && duplicate && reselect && zoom && laneHeight && trackList);
            QVERIFY(clipTimeline->isVisible());
            QVERIFY(duplicate->isEnabled());
            QVERIFY(reselect->isEnabled());
            QCOMPARE(trackList->count(), 2);
            QCOMPARE(trackList->currentRow(), 0);
            QVERIFY(moveDown->isEnabled());
            QVERIFY(!moveUp->isEnabled());

            masterVolume->setValue(65);
            trackVolume->setValue(80);
            trackMute->setChecked(true);
            clipMute->setChecked(true);
            QApplication::processEvents();
            const int basePlotWidth = qMax(1, clipTimeline->width() - 146);
            const int clipLeft = 134 + qRound(250.0 * basePlotWidth / 1000.0);
            const int clipRight = 134 + basePlotWidth;
            const int fadeHandleInset = qRound(qMin(12.0,
                (clipRight - clipLeft) * 0.3));

            // Um fade zerado pode ser criado diretamente pelo controle interno do clipe.
            const QPoint fadeInStart(clipLeft + fadeHandleInset, 45);
            const QPoint fadeInCreated(clipLeft + 42, 45);
            QTest::mousePress(clipTimeline, Qt::LeftButton, Qt::NoModifier, fadeInStart);
            QMouseEvent createFadeIn(QEvent::MouseMove, fadeInCreated,
                                     clipTimeline->mapToGlobal(fadeInCreated),
                                     Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(clipTimeline, &createFadeIn);
            QTest::mouseRelease(clipTimeline, Qt::LeftButton, Qt::NoModifier, fadeInCreated);
            QCOMPARE(fadeIn->value(), qRound(42.0 * 1000 / basePlotWidth));

            const QPoint fadeOutStart(clipRight - fadeHandleInset, 45);
            const QPoint fadeOutCreated(clipRight - 42, 45);
            QTest::mousePress(clipTimeline, Qt::LeftButton, Qt::NoModifier, fadeOutStart);
            QMouseEvent createFadeOut(QEvent::MouseMove, fadeOutCreated,
                                      clipTimeline->mapToGlobal(fadeOutCreated),
                                      Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(clipTimeline, &createFadeOut);
            QTest::mouseRelease(clipTimeline, Qt::LeftButton, Qt::NoModifier, fadeOutCreated);
            QCOMPARE(fadeOut->value(), qRound(42.0 * 1000 / basePlotWidth));

            // Fades existentes continuam aceitando ajuste fino com o mesmo controle.
            fadeIn->setValue(100);
            fadeOut->setValue(100);
            const int fadeOffset = qRound(100.0 * basePlotWidth / 1000.0);
            const int fadeDeltaMs = qRound(20.0 * 1000 / basePlotWidth);
            const QPoint fadeInHandle(clipLeft + fadeOffset, 45);
            const QPoint longerFadeIn = fadeInHandle + QPoint(20, 0);
            QTest::mousePress(clipTimeline, Qt::LeftButton, Qt::NoModifier, fadeInHandle);
            QMouseEvent fadeInMove(QEvent::MouseMove, longerFadeIn,
                                   clipTimeline->mapToGlobal(longerFadeIn),
                                   Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(clipTimeline, &fadeInMove);
            QTest::mouseRelease(clipTimeline, Qt::LeftButton, Qt::NoModifier, longerFadeIn);
            QCOMPARE(fadeIn->value(), 100 + fadeDeltaMs);

            const QPoint fadeOutHandle(clipRight - fadeOffset, 45);
            const QPoint longerFadeOut = fadeOutHandle - QPoint(20, 0);
            QTest::mousePress(clipTimeline, Qt::LeftButton, Qt::NoModifier, fadeOutHandle);
            QMouseEvent fadeOutMove(QEvent::MouseMove, longerFadeOut,
                                    clipTimeline->mapToGlobal(longerFadeOut),
                                    Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(clipTimeline, &fadeOutMove);
            QTest::mouseRelease(clipTimeline, Qt::LeftButton, Qt::NoModifier, longerFadeOut);
            QCOMPARE(fadeOut->value(), 100 + fadeDeltaMs);

            fadeIn->setValue(450);
            fadeOut->setValue(700);
            snap->setChecked(true);
            zoom->setValue(200);
            laneHeight->setValue(48);
            QVERIFY(clipTimeline->height() >= 28 + 48 * 2);

            // Move the selected clip body to the right on the time ruler.
            const int duration = 1000;
            const int plotWidth = qMax(1, clipTimeline->width() - 146);
            const int startX = 134 + qRound(250.0 * plotWidth / duration);
            const int endX = clipTimeline->width() - 12;
            const QPoint from((startX + endX) / 2, 45);
            const QPoint to = from + QPoint(8, 0);
            QTest::mousePress(clipTimeline, Qt::LeftButton, Qt::NoModifier, from);
            QMouseEvent move(QEvent::MouseMove, to, clipTimeline->mapToGlobal(to),
                             Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(clipTimeline, &move);
            QTest::mouseRelease(clipTimeline, Qt::LeftButton, Qt::NoModifier, to);

            trimStart->setValue(1200);
            trimEnd->setValue(1700);
            // Trim the visible right handle of the clip.
            const int endMs = offset->value() + 500;
            const int rightX = 134 + qRound(endMs * plotWidth / double(duration));
            const QPoint rightHandle(qMin(clipTimeline->width() - 8, rightX), 45);
            const QPoint shorter(rightHandle.x() - 6, rightHandle.y());
            QTest::mousePress(clipTimeline, Qt::LeftButton, Qt::NoModifier, rightHandle);
            QMouseEvent trimMove(QEvent::MouseMove, shorter, clipTimeline->mapToGlobal(shorter),
                                 Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(clipTimeline, &trimMove);
            QTest::mouseRelease(clipTimeline, Qt::LeftButton, Qt::NoModifier, shorter);
            QVERIFY(trimEnd->value() > trimStart->value());

            // Reorder the whole track, then duplicate its selected clip.
            moveDown->click();
            duplicate->click();
            QCOMPARE(trackList->count(), 2);
            QCOMPARE(trackList->currentRow(), 1);
            QVERIFY(trackList->item(1)->text().contains(QStringLiteral("2 clipe(s)")));
            QVERIFY(!moveDown->isEnabled());
            QVERIFY(moveUp->isEnabled());

            auto *buttons = dialog->findChild<QDialogButtonBox *>();
            QVERIFY(buttons);
            buttons->button(QDialogButtonBox::Ok)->click();
        });
        audioButton->click();

        const AnimationSettings result = w.document()->animation();
        QCOMPARE(result.audio.size(), 3);
        QCOMPARE(result.audio.at(0).path, QStringLiteral("ambiente-b.wav"));
        QCOMPARE(result.audio.at(1).path, QStringLiteral("ambiente-a.wav"));
        QCOMPARE(result.audio.at(2).path, QStringLiteral("ambiente-a.wav"));
        QCOMPARE(result.audio.at(1).trackId, result.audio.at(2).trackId);
        QVERIFY(result.audio.at(1).trackMuted);
        QCOMPARE(result.audio.at(1).trackVolume, 80);
        QVERIFY(result.audio.at(1).muted);
        QVERIFY(result.audio.at(2).muted);
        QVERIFY(result.audio.at(1).offsetMs > 250);
        QCOMPARE(result.audio.at(1).fadeInMs, 450);
        QCOMPARE(result.audio.at(1).fadeOutMs, 700);
        QCOMPARE(result.audio.at(1).trimStartMs, 1200);
        QVERIFY(result.audio.at(1).trimEndMs > 1200);
        QCOMPARE(result.masterVolume, 65);
        QVERIFY(result.snapClips);
    }

    void animationAudioTimelineDetectsSourceDuration()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString audioPath = directory.filePath(QStringLiteral("one-second.wav"));
        QFile audioFile(audioPath);
        QVERIFY(audioFile.open(QIODevice::WriteOnly));
        const QByteArray samples(44100 * 2, char(0)); // 1 s, PCM 16-bit mono, 44.1 kHz.
        QDataStream wave(&audioFile);
        wave.setByteOrder(QDataStream::LittleEndian);
        wave.writeRawData("RIFF", 4);
        wave << quint32(36 + samples.size());
        wave.writeRawData("WAVEfmt ", 8);
        wave << quint32(16) << quint16(1) << quint16(1)
             << quint32(44100) << quint32(88200) << quint16(2) << quint16(16);
        wave.writeRawData("data", 4);
        wave << quint32(samples.size());
        wave.writeRawData(samples.constData(), samples.size());
        QVERIFY(wave.status() == QDataStream::Ok);
        audioFile.close();

        MainWindow window;
        window.document()->reset(QSize(80, 60), Qt::white);
        window.document()->addLayer();
        AnimationSettings settings = window.document()->animation();
        AudioTrack clip;
        clip.path = audioPath;
        clip.trackId = 73;
        settings.audio = {clip};
        window.document()->setAnimation(settings);

        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        window.findChild<QAction *>(QStringLiteral("animationAction"))->trigger();
        auto *audioButton = window.findChild<QToolButton *>(
            QStringLiteral("audioTracksButton"));
        QVERIFY(audioButton);

        bool detected = false;
        QTimer::singleShot(0, &window, [&] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dialog)
                return;
            auto *duration = dialog->findChild<QLabel *>(
                QStringLiteral("audioClipDurationLabel"));
            if (!duration)
                return;
            auto *watcher = new QTimer(dialog);
            int attempts = 0;
            connect(watcher, &QTimer::timeout, dialog, [&, dialog, duration, watcher] {
                if (duration->text().contains(QStringLiteral("Duração do arquivo: 1.00 s"))) {
                    detected = true;
                    watcher->stop();
                    dialog->accept();
                } else if (++attempts >= 200) {
                    watcher->stop();
                    dialog->reject();
                }
            });
            watcher->start(25);
        });
        audioButton->click();
        QVERIFY(detected);
    }

    void animationTimelineControlsHoldOnionLoopAndPreview()
    {
        MainWindow w;
        Document *doc = w.document();
        doc->reset(QSize(200, 150), Qt::white);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.findChild<QAction *>(QStringLiteral("animationAction"))->trigger();
        auto *list = w.findChild<QListWidget *>(QStringLiteral("frameList"));
        QTRY_COMPARE(list->count(), 1);
        w.findChild<QToolButton *>(QStringLiteral("addFrameButton"))->click();
        w.findChild<QToolButton *>(QStringLiteral("addFrameButton"))->click();
        QTRY_COMPARE(list->count(), 3);

        auto *hold = w.findChild<QSpinBox *>(QStringLiteral("frameHoldSpin"));
        QVERIFY(hold && hold->isEnabled());
        hold->setValue(4);
        QCOMPARE(Animation::holds(*doc).value(2), 4);
        auto *info = w.findChild<QLabel *>(QStringLiteral("animationInfo"));
        QTRY_VERIFY(info->text().contains(QStringLiteral("3")));

        w.findChild<QSpinBox *>(QStringLiteral("onionBeforeSpin"))->setValue(3);
        w.findChild<QSpinBox *>(QStringLiteral("onionAfterSpin"))->setValue(0);
        auto *playbackMode = w.findChild<QComboBox *>(QStringLiteral("playbackModeCombo"));
        QVERIFY(playbackMode);
        playbackMode->setCurrentIndex(2); // uma vez
        QCOMPARE(doc->animation().onionBefore, 3);
        QCOMPARE(doc->animation().onionAfter, 0);
        QVERIFY(!doc->animation().loop);
        QVERIFY(!doc->animation().pingPong);

        playbackMode->setCurrentIndex(1); // ida e volta
        QVERIFY(doc->animation().loop);
        QVERIFY(doc->animation().pingPong);
        QCOMPARE(Animation::playbackMap({1, 1, 1}, doc->animation().pingPong),
                 (QVector<int>{0, 1, 2, 1}));
        playbackMode->setCurrentIndex(2); // volta para execução única antes do teste de parada
        QVERIFY(!doc->animation().loop);

        // Sem repetição a reprodução para sozinha no último quadro.
        w.findChild<QSpinBox *>(QStringLiteral("fpsSpin"))->setValue(30);
        hold->setValue(1);
        auto *play = w.findChild<QToolButton *>(QStringLiteral("playButton"));
        auto *playbackTimer = w.findChild<QTimer *>(
            QStringLiteral("animationPlaybackTimer"));
        QVERIFY(playbackTimer);
        QCOMPARE(playbackTimer->timerType(), Qt::PreciseTimer);
        play->click();
        QVERIFY(playbackTimer->isActive());
        QCOMPARE(playbackTimer->interval(), 17);
        QTRY_COMPARE_WITH_TIMEOUT(play->text(), QStringLiteral("Reproduzir"), 3000);

        AnimationSettings previewSettings = doc->animation();
        AudioTrack previewClip;
        previewClip.path = QStringLiteral("missing-preview-audio.wav");
        previewClip.trackId = 77;
        previewSettings.audio.append(previewClip);
        doc->setAnimation(previewSettings);

        w.findChild<QToolButton *>(QStringLiteral("previewAnimationButton"))->click();
        auto *preview = w.findChild<QDialog *>(QStringLiteral("animationPreview"));
        QVERIFY(preview && preview->isVisible());
        QVERIFY(preview->findChild<QSlider *>(QStringLiteral("previewSlider")));
        auto *previewAudio = preview->findChild<QCheckBox *>(
            QStringLiteral("previewAudioCheck"));
        QVERIFY(previewAudio && previewAudio->isEnabled());
        QVERIFY(previewAudio->isChecked());
        previewAudio->setChecked(false);
        QVERIFY(!previewAudio->isChecked());
        previewAudio->setChecked(true);
        auto *previewTimer = preview->findChild<QTimer *>(
            QStringLiteral("animationPreviewTimer"));
        QVERIFY(previewTimer);
        QCOMPARE(previewTimer->timerType(), Qt::PreciseTimer);
        QCOMPARE(previewTimer->interval(), 17);
        auto *previewView = preview->findChild<QLabel *>(
            QStringLiteral("previewView"));
        QVERIFY(previewView);
        // A prévia inicia automaticamente: verifica o estado após o primeiro tick,
        // evitando depender de se o timer já disparou entre show() e esta asserção.
        QTRY_VERIFY_WITH_TIMEOUT(
            previewView->property("previewPlaybackRendering").toBool(), 300);
        previewAudio->setChecked(false);
        auto *previewPlay = preview->findChild<QPushButton *>(
            QStringLiteral("previewPlayButton"));
        QVERIFY(previewPlay);
        previewPlay->click();
        QVERIFY(!previewView->property("previewPlaybackRendering").toBool());
        previewPlay->click();
        QVERIFY(previewView->property("previewPlaybackRendering").toBool());
        preview->close();

        // Com repetição, a reprodução deve continuar ativa mesmo após
        // atravessar mais de um ciclo completo de quadros.
        playbackMode->setCurrentIndex(0);
        list->setCurrentRow(0);
        QTRY_COMPARE(list->currentRow(), 0);
        play->click();
        QTest::qWait(250);
        QCOMPARE(play->text(), QStringLiteral("Parar"));
        play->click();
        QCOMPARE(play->text(), QStringLiteral("Reproduzir"));

        // O desfazer devolve as configurações da animação.
        doc->undoStack()->undo();
        doc->undoStack()->undo();
        QVERIFY(w.findChild<QToolButton *>(QStringLiteral("audioTracksButton")));
        QVERIFY(w.findChild<QToolButton *>(QStringLiteral("onionAppearanceButton")));
    }

    void galleryStartsAnimationAndManuscriptDocuments()
    {
        MainWindow w;
        w.initializeNewDocument(QSize(320, 180), Qt::white);
        w.startAnimation(18);
        QVERIFY(w.document()->animation().enabled);
        QCOMPARE(w.document()->animation().fps, 18);
        QVERIFY(!w.document()->undoStack()->canUndo());

        MainWindow m;
        const QSize page = Manga::canvasSize(Manga::Manuscript());
        m.initializeNewDocument(page, Qt::white);
        m.startManuscript();
        QStringList names;
        for (int i = 0; i < m.document()->layerCount(); ++i)
            names << m.document()->layer(i).name;
        QVERIFY(names.contains(QStringLiteral("Quadros")));
        QVERIFY(names.contains(QStringLiteral("Guias do manuscrito")));
        QCOMPARE(m.document()->pageCount(), 1);
    }

    void colorSlidersEditRgbAndHsbWithPlusMinusButtons()
    {
        MainWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        auto *sliders = w.findChild<QWidget *>(QStringLiteral("colorSliders"));
        QVERIFY(sliders);
        auto *red = sliders->findChild<QSlider *>(QStringLiteral("colorSlider0"));
        red->setValue(200);
        QCOMPARE(w.canvas()->color().red(), 200);
        sliders->findChild<QToolButton *>(QStringLiteral("colorSliderPlus0"))->click();
        QCOMPARE(w.canvas()->color().red(), 201);
        sliders->findChild<QToolButton *>(QStringLiteral("colorSliderMinus0"))->click();
        QCOMPARE(w.canvas()->color().red(), 200);

        sliders->findChild<QToolButton *>(QStringLiteral("colorModeHsb"))->click();
        auto *saturation = sliders->findChild<QSlider *>(QStringLiteral("colorSlider1"));
        QCOMPARE(saturation->maximum(), 100);
        saturation->setValue(0);
        QCOMPARE(w.canvas()->color().red(), w.canvas()->color().green()); // cinza
        QCOMPARE(sliders->findChild<QSlider *>(QStringLiteral("colorSlider3"))->value(), 100);
        // Uma cor definida de fora aparece nas barras.
        emit w.canvas()->colorPicked(QColor(10, 20, 30));
        sliders->findChild<QToolButton *>(QStringLiteral("colorModeRgb"))->click();
        QCOMPARE(sliders->findChild<QSlider *>(QStringLiteral("colorSlider2"))->value(), 30);
    }

    void viewOptionsPopupControlsGridGuidesAndZoomMode()
    {
        MainWindow w;
        w.document()->reset(QSize(100, 80), Qt::white);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.findChild<QToolButton *>(QStringLiteral("viewOptionsButton"))->click();
        auto *popup = w.findChild<QFrame *>(QStringLiteral("viewOptionsPopup"));
        QVERIFY(popup && popup->isVisible());
        QVERIFY(!popup->findChild<QCheckBox *>(QStringLiteral("viewGuidesCheck"))->isEnabled()); // sem guias
        QVERIFY(!popup->findChild<QCheckBox *>(QStringLiteral("viewReferenceCheck"))->isEnabled());
        popup->findChild<QCheckBox *>(QStringLiteral("viewGridCheck"))->setChecked(true);
        QVERIFY(w.canvas()->gridVisible());
        auto *spacing = popup->findChild<QComboBox *>(QStringLiteral("viewGridSpacing"));
        emit spacing->activated(spacing->findData(32));
        QCOMPARE(w.canvas()->gridSpacing(), 32);
        popup->findChild<QPushButton *>(QStringLiteral("viewZoomMode2"))->click();
        QCOMPARE(w.canvas()->zoomRenderMode(), 2);
        popup->close();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);

        // Com guias de manuscrito, o interruptor liga e desliga a camada.
        w.initializeNewDocument(Manga::canvasSize(Manga::Manuscript()), Qt::white);
        w.startManuscript();
        int guide = -1;
        for (int i = 0; i < w.document()->layerCount(); ++i)
            if (w.document()->layer(i).name == QStringLiteral("Guias do manuscrito"))
                guide = i;
        QVERIFY(guide >= 0);
        w.findChild<QToolButton *>(QStringLiteral("viewOptionsButton"))->click();
        popup = w.findChild<QFrame *>(QStringLiteral("viewOptionsPopup"));
        auto *guides = popup->findChild<QCheckBox *>(QStringLiteral("viewGuidesCheck"));
        QVERIFY(guides->isEnabled() && guides->isChecked());
        guides->setChecked(false);
        QVERIFY(!w.document()->layer(guide).visible);
        popup->close();
    }

    void seamlessPaintingCheckboxesReachTheBrush()
    {
        MainWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        auto *h = w.findChild<QCheckBox *>(QStringLiteral("tileHorizontalCheck"));
        auto *v = w.findChild<QCheckBox *>(QStringLiteral("tileVerticalCheck"));
        QVERIFY(h && v);
        h->setChecked(true);
        QVERIFY(w.canvas()->settings().tileX);
        QVERIFY(!w.canvas()->settings().tileY);
        v->setChecked(true);
        QVERIFY(w.canvas()->settings().tileY);
        h->setChecked(false);
        v->setChecked(false);
        QVERIFY(!w.canvas()->settings().tileX && !w.canvas()->settings().tileY);
    }

    void tileMenuOffsetsTheActiveLayerAndShowsThePreview()
    {
        MainWindow w;
        Document *doc = w.document();
        doc->reset(QSize(20, 10), Qt::white);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        QImage dot(20, 10, QImage::Format_ARGB32_Premultiplied);
        dot.fill(Qt::transparent);
        dot.setPixelColor(2, 3, Qt::red);
        doc->addImageLayer(dot, {0, 0}, QStringLiteral("p"));
        QTimer::singleShot(0, [] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dialog)
                return;
            dialog->findChild<QSpinBox *>(QStringLiteral("tileOffsetX"))->setValue(19);
            dialog->accept();
        });
        w.findChild<QAction *>(QStringLiteral("tileOffsetAction"))->trigger();
        QCOMPARE(doc->activeLayer().image.pixelColor(1, 3), QColor(Qt::red)); // 2 + 19 = 21 -> 1
        doc->undoStack()->undo();
        QCOMPARE(doc->activeLayer().image.pixelColor(2, 3), QColor(Qt::red));
        w.findChild<QAction *>(QStringLiteral("tilePreviewAction"))->trigger();
        auto *preview = w.findChild<QDialog *>(QStringLiteral("tilePreviewDialog"));
        QVERIFY(preview && preview->findChild<QLabel *>(QStringLiteral("tileSeamInfo")));
        preview->close();
    }

    void mangaMenuCreatesManuscriptTonesAndSpeedLines()
    {
        MainWindow w;
        Document *doc = w.document();
        doc->reset(QSize(200, 150), Qt::white);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        for (const char *name : {"mangaManuscriptAction", "mangaDivideAction", "mangaToneAction",
                                 "mangaSpeedLinesAction", "mangaThresholdAction"})
            QVERIFY2(w.findChild<QAction *>(QString::fromLatin1(name)), name);

        // Novo manuscrito: página própria, com tamanho, quadros e guias.
        QTimer::singleShot(0, [] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dialog)
                return;
            dialog->findChild<QComboBox *>(QStringLiteral("manuscriptPaper"))->setCurrentIndex(5);
            dialog->findChild<QComboBox *>(QStringLiteral("manuscriptDpi"))->setCurrentIndex(0);
            dialog->accept();
        });
        w.findChild<QAction *>(QStringLiteral("mangaManuscriptAction"))->trigger();
        QCOMPARE(doc->pageCount(), 2);
        const Manga::Manuscript m = [] {
            Manga::Manuscript spec;
            spec.trimWidthMm = 100;
            spec.trimHeightMm = 148;
            spec.dpi = 150;
            return spec;
        }();
        QCOMPARE(doc->size(), Manga::canvasSize(m));
        QStringList names;
        for (int i = 0; i < doc->layerCount(); ++i)
            names << doc->layer(i).name;
        QVERIFY(names.contains(QStringLiteral("Quadros")));
        QVERIFY(names.contains(QStringLiteral("Guias do manuscrito")));
        QVERIFY(!doc->activeLayer().locked); // a camada ativa é a de desenho

        // Dividir um quadro altera a camada de quadros.
        const int framesIndex = names.indexOf(QStringLiteral("Quadros"));
        doc->setActiveIndex(framesIndex);
        const QImage before = doc->activeLayer().image;
        QTimer::singleShot(0, [] {
            if (auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget()))
                dialog->accept();
        });
        w.findChild<QAction *>(QStringLiteral("mangaDivideAction"))->trigger();
        QVERIFY(doc->layer(framesIndex).image != before);
        doc->undoStack()->undo();
        QVERIFY(doc->layer(framesIndex).image == before);

        const int layers = doc->layerCount();
        QTimer::singleShot(0, [] {
            if (auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget()))
                dialog->accept();
        });
        w.findChild<QAction *>(QStringLiteral("mangaToneAction"))->trigger();
        QCOMPARE(doc->layerCount(), layers + 1);
        QVERIFY(doc->activeLayer().name.startsWith(QStringLiteral("Retícula")));
        QTimer::singleShot(0, [] {
            if (auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget()))
                dialog->accept();
        });
        w.findChild<QAction *>(QStringLiteral("mangaSpeedLinesAction"))->trigger();
        QCOMPARE(doc->layerCount(), layers + 2);
    }

    void textLayersCanBeEditedAgain()
    {
        MainWindow w;
        Document *doc = w.document();
        doc->reset(QSize(300, 200), Qt::white);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        auto fill = [](const QString &content) {
            QTimer::singleShot(0, [content] {
                auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                if (!dialog)
                    return;
                dialog->findChild<QTextEdit *>()->setPlainText(content);
                dialog->accept();
            });
        };
        fill(QStringLiteral("Primeiro"));
        emit w.canvas()->textRequested(QPoint(20, 20));
        QCOMPARE(doc->layerCount(), 3);
        QCOMPARE(doc->activeLayer().name, QStringLiteral("Texto: Primeiro"));
        const QImage first = doc->activeLayer().image;

        fill(QStringLiteral("Segundo texto"));
        w.findChild<QAction *>(QStringLiteral("editObjectAction"))->trigger();
        QCOMPARE(doc->layerCount(), 3); // altera a mesma camada
        QCOMPARE(doc->activeLayer().name, QStringLiteral("Texto: Segundo texto"));
        QVERIFY(doc->activeLayer().image != first);
        doc->undoStack()->undo();
        QCOMPARE(doc->activeLayer().image, first);
        QCOMPARE(doc->activeLayer().name, QStringLiteral("Texto: Primeiro"));
    }

    void clickingABalloonWithTheBalloonToolEditsIt()
    {
        MainWindow w;
        Document *doc = w.document();
        doc->reset(QSize(400, 300), Qt::white);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.canvas()->setTool(Canvas::Tool::Balloon);
        QString title;
        auto answer = [&title](const QString &content) {
            auto *timer = new QTimer(qApp);
            QObject::connect(timer, &QTimer::timeout, timer, [&title, content, timer] {
                auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                if (!dialog)
                    return;
                title = dialog->windowTitle();
                dialog->findChild<QPlainTextEdit *>()->setPlainText(content);
                dialog->accept();
                timer->deleteLater();
            });
            timer->start(20);
        };
        answer(QStringLiteral("Oi"));
        drag(w.canvas(), QPointF(100, 80), QPointF(300, 200));
        QTRY_COMPARE(doc->layerCount(), 3);
        answer(QStringLiteral("Tchau"));
        drag(w.canvas(), QPointF(200, 140), QPointF(200, 140));
        QTRY_COMPARE(doc->layer(2).name, QStringLiteral("Balão: Tchau"));
        QCOMPARE(title, QStringLiteral("Editar balão"));
        QCOMPARE(doc->layerCount(), 3);
    }

    void outlineFilterDrawsAroundTheArtAndCanBeUndone()
    {
        MainWindow w;
        Document *doc = w.document();
        doc->reset(QSize(100, 100), Qt::white);
        QImage square(20, 20, QImage::Format_ARGB32_Premultiplied);
        square.fill(Qt::white);
        doc->addImageLayer(square, QPoint(40, 40));
        const QImage before = doc->activeLayer().image;
        QTimer::singleShot(0, [] {
            if (auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget()))
                dialog->accept();
        });
        w.findChild<QAction *>(QStringLiteral("outlineFilterAction"))->trigger();
        QCOMPARE(doc->activeLayer().image.pixelColor(36, 50), QColor(Qt::black));
        doc->undoStack()->undo();
        QCOMPARE(doc->activeLayer().image, before);
    }

    void dialogsShareButtonsAndSliderValues()
    {
        QDialog dialog;
        auto *form = new QFormLayout(&dialog);
        auto *slider = new QSlider(Qt::Horizontal);
        slider->setRange(0, 300);
        slider->setValue(150);
        slider->setProperty("decimals", 2);
        form->addRow(QStringLiteral("Gama"), slider);
        auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
        form->addRow(buttons);
        UiKit::addSliderValues(&dialog);
        UiKit::addSliderValues(&dialog); // repetir não duplica
        const auto values = dialog.findChildren<QLabel *>(QStringLiteral("sliderValue"));
        QCOMPARE(values.size(), 1);
        QCOMPARE(values.first()->text(), QStringLiteral("1.50"));
        slider->setValue(200);
        QCOMPARE(values.first()->text(), QStringLiteral("2.00"));
        UiKit::standardizeButtons(buttons);
        QCOMPARE(buttons->button(QDialogButtonBox::Ok)->text(), QStringLiteral("Aplicar"));
        QCOMPARE(buttons->button(QDialogButtonBox::Cancel)->text(), QStringLiteral("Cancelar"));
        QVERIFY(buttons->button(QDialogButtonBox::Ok)->property("primary").toBool());
        QVERIFY(!buttons->button(QDialogButtonBox::Cancel)->property("primary").toBool());
    }

    void toolOptionsFollowTheSelectedToolAndMaskControlsNeedAMask()
    {
        MainWindow w;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        auto *sides = w.findChild<QSlider *>(QStringLiteral("shapeSidesSlider"));
        auto *gradient = w.findChild<QComboBox *>(QStringLiteral("gradientModeCombo"));
        QVERIFY(sides && gradient);
        w.canvas()->setTool(Canvas::Tool::Brush);
        QVERIFY(!sides->isVisible() && !gradient->isVisible());
        w.canvas()->setTool(Canvas::Tool::Star);
        QVERIFY(sides->isVisible() && !gradient->isVisible());
        w.canvas()->setTool(Canvas::Tool::Gradient);
        QVERIFY(!sides->isVisible() && gradient->isVisible());

        auto *enabled = w.findChild<QCheckBox *>(QStringLiteral("layerMaskEnabledCheck"));
        auto *add = w.findChild<QToolButton *>(QStringLiteral("addLayerMaskButton"));
        QVERIFY(enabled && add);
        QVERIFY(enabled->isHidden() && !add->isHidden());
        QVERIFY(w.document()->addLayerMask(w.document()->activeIndex()));
        QVERIFY(!enabled->isHidden() && add->isHidden());
    }

    void liquifyChangesOnlyTheSelectionAndCanBeUndone()
    {
        MainWindow w;
        Document *doc = w.document();
        doc->reset(QSize(300, 300), Qt::white);
        QImage stripe(20, 300, QImage::Format_ARGB32_Premultiplied);
        stripe.fill(Qt::black);
        doc->addImageLayer(stripe, QPoint(140, 0));
        const QImage before = doc->activeLayer().image;
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.canvas()->setTool(Canvas::Tool::SelectRect);
        drag(w.canvas(), QPointF(0, 0), QPointF(299, 150));
        QVERIFY(w.canvas()->hasSelection());
        QTimer::singleShot(0, [] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dialog)
                return;
            auto *view = dialog->findChild<LiquifyView *>();
            view->setRadius(80);
            view->setStrength(1.0);
            drag(view, {150, 150}, {200, 150});
            dialog->accept();
        });
        w.findChild<QAction *>(QStringLiteral("liquifyAction"))->trigger();
        const QImage after = doc->activeLayer().image;
        int inside = 0, outside = 0;
        for (int x = 170; x < 260; ++x) {
            inside += after.pixelColor(x, 140).alpha() > 200;
            outside += after.pixelColor(x, 160).alpha() > 0;
        }
        QVERIFY(inside > 5);   // empurrado
        QCOMPARE(outside, 0);  // fora da seleção
        doc->undoStack()->undo();
        QCOMPARE(doc->activeLayer().image, before);
    }

    void materialFillsOnlyTheSelectionOnANewLayer()
    {
        QTemporaryDir dir;
        MainWindow w;
        w.setMaterialFolder(dir.path());
        w.document()->reset(QSize(300, 300), Qt::white);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.canvas()->setTool(Canvas::Tool::SelectRect);
        drag(w.canvas(), QPointF(50, 60), QPointF(200, 220));
        QVERIFY(w.canvas()->hasSelection());
        QTimer::singleShot(0, [] {
            if (auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget()))
                dialog->accept();
        });
        w.findChild<QAction *>(QStringLiteral("materialsAction"))->trigger();
        Document *doc = w.document();
        QCOMPARE(doc->layerCount(), 3);
        QVERIFY(doc->activeLayer().name.startsWith(QStringLiteral("Material:")));
        const QImage layer = doc->activeLayer().image;
        int inside = 0, outside = 0;
        for (int y = 0; y < 300; ++y) {
            for (int x = 0; x < 300; ++x) {
                if (qAlpha(layer.pixel(x, y)) == 0)
                    continue;
                QRect(49, 59, 154, 164).contains(x, y) ? ++inside : ++outside;
            }
        }
        QVERIFY(inside > 100);
        QCOMPARE(outside, 0);
    }

    void comicFramesBecomeANewTopLayer()
    {
        MainWindow w;
        w.document()->reset(QSize(400, 600), Qt::white);
        QTimer::singleShot(0, [] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (dialog)
                dialog->accept();
        });
        w.findChild<QAction *>(QStringLiteral("comicFramesAction"))->trigger();
        Document *doc = w.document();
        QCOMPARE(doc->layerCount(), 3);
        QCOMPARE(doc->layer(2).name, QStringLiteral("Quadros"));
        QCOMPARE(doc->activeIndex(), 1);
    }

    void gridIsActuallyDrawnOverTheCanvas()
    {
        MainWindow w;
        w.document()->reset(QSize(256, 256), Qt::white);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        Canvas *c = w.canvas();
        const QImage plain = c->grab().toImage();
        c->setGridVisible(true);
        QVERIFY(c->grab().toImage() != plain);
    }

    void layerInsideHiddenFolderCannotBePainted()
    {
        MainWindow w;
        Document *doc = w.document();
        doc->reset(QSize(200, 100), Qt::white);
        QVERIFY(doc->createGroup({0, 1}, QStringLiteral("Pasta")));
        doc->setGroupVisible(doc->layer(1).groupId, false);
        QVERIFY(!doc->isLayerShown(1));
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.canvas()->setTool(Canvas::Tool::Brush);
        const int steps = doc->undoStack()->count();
        drag(w.canvas(), QPointF(20, 50), QPointF(180, 50));
        QCOMPARE(doc->undoStack()->count(), steps);
    }

    void gridToggleAndSpacingAreAccessibleFromTheInterface()
    {
        MainWindow w;
        QVERIFY(!w.canvas()->gridVisible());
        QCOMPARE(w.canvas()->gridSpacing(), 16);

        QAction *toggle = nullptr;
        for (QAction *action : w.findChildren<QAction *>()) {
            if (action->objectName() == QStringLiteral("toggleGridAction")) {
                toggle = action;
                break;
            }
        }
        QVERIFY(toggle);
        toggle->setChecked(true);
        QVERIFY(w.canvas()->gridVisible());

        QAction *spacing = nullptr;
        for (QAction *action : w.findChildren<QAction *>()) {
            if (action->objectName() == QStringLiteral("gridSpacing32Action")) {
                spacing = action;
                break;
            }
        }
        QVERIFY(spacing);
        spacing->trigger();
        QCOMPARE(w.canvas()->gridSpacing(), 32);

        // A grade é apenas visual e não pode alterar os pixels do desenho.
        const QImage before = w.document()->composite();
        w.canvas()->setGridVisible(false);
        w.canvas()->setGridVisible(true);
        QCOMPARE(w.document()->composite(), before);
    }

    void gridSpacingIsClampedToSafeRange()
    {
        MainWindow w;
        w.canvas()->setGridSpacing(-20);
        QCOMPARE(w.canvas()->gridSpacing(), 1);
        w.canvas()->setGridSpacing(999);
        QCOMPARE(w.canvas()->gridSpacing(), 256);
    }

    void brushStrokeSnapsToVisibleGuideWhenEnabled()
    {
        MainWindow w;
        w.document()->reset(QSize(100, 80), Qt::white);
        w.canvas()->addVerticalGuide(40.0);
        w.canvas()->setGuidesVisible(true);
        w.canvas()->setGuideSnappingEnabled(true);
        w.canvas()->settings().size = 4.0;
        w.canvas()->settings().opacity = 1.0;
        w.canvas()->settings().hardness = 1.0;
        w.canvas()->settings().stabilizer = 0.0;
        w.canvas()->setColor(Qt::red);
        w.canvas()->setTool(Canvas::Tool::Brush);

        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.canvas()->setActualSize(); // deixa a tolerância visual previsível no teste
        drag(w.canvas(), QPointF(43.0, 16.0), QPointF(43.0, 28.0));
        QCOMPARE(w.document()->composite().pixelColor(40, 22), QColor(Qt::red));
    }

    void rulerAndGuideOverlaysNeverChangeDocumentPixels()
    {
        MainWindow w;
        w.document()->reset(QSize(180, 120), Qt::white);
        const QImage before = w.document()->composite();

        QVERIFY(w.canvas()->addVerticalGuide(45));
        QVERIFY(w.canvas()->addHorizontalGuide(70));
        QVERIFY(!w.canvas()->addVerticalGuide(45));
        QVERIFY(!w.canvas()->addHorizontalGuide(70));
        QVERIFY(!w.canvas()->addVerticalGuide(-1));
        QVERIFY(!w.canvas()->addHorizontalGuide(121));
        QCOMPARE(w.canvas()->verticalGuideCount(), 1);
        QCOMPARE(w.canvas()->horizontalGuideCount(), 1);

        w.canvas()->setRulersVisible(true);
        w.canvas()->setGuidesVisible(true);
        w.canvas()->setPerspectiveGuidesVisible(true);
        w.canvas()->setVanishingPoint(QPointF(90, 35));
        QCOMPARE(w.canvas()->vanishingPoint(), QPointF(90, 35));
        w.canvas()->setVanishingPoint(QPointF(500, 500));
        QCOMPARE(w.canvas()->vanishingPoint(), QPointF(90, 35));

        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        QCOMPARE(w.document()->composite(), before);

        w.canvas()->setGuidesVisible(false);
        w.canvas()->setRulersVisible(false);
        w.canvas()->setPerspectiveGuidesVisible(false);
        QCOMPARE(w.document()->composite(), before);

        w.canvas()->clearGuides();
        QCOMPARE(w.canvas()->verticalGuideCount(), 0);
        QCOMPARE(w.canvas()->horizontalGuideCount(), 0);
    }

    void canvasPlaybackFrameDrawsDirectlyWithoutChangingDocument()
    {
        Document document;
        document.reset(QSize(32, 24), Qt::white);
        Canvas canvas(&document);
        canvas.resize(320, 240);
        canvas.show();
        QCoreApplication::processEvents();

        QImage playback(QSize(32, 24), QImage::Format_ARGB32_Premultiplied);
        playback.fill(QColor(220, 35, 45));
        canvas.setPlaybackImage(playback);

        QImage rendered(canvas.size(), QImage::Format_ARGB32_Premultiplied);
        rendered.fill(Qt::transparent);
        canvas.render(&rendered);
        const QPoint sample = canvas.toWidget(QPointF(16.0, 12.0)).toPoint();
        QCOMPARE(rendered.pixelColor(sample), QColor(220, 35, 45));
        QCOMPARE(document.composite().pixelColor(16, 12), QColor(Qt::white));

        canvas.setPlaybackImage(QImage());
        rendered.fill(Qt::transparent);
        canvas.render(&rendered);
        QCOMPARE(rendered.pixelColor(sample), QColor(Qt::white));
        canvas.close();
    }

    void guideSnappingRespectsVisibilityAndScreenDistance()
    {
        Document document;
        document.reset(QSize(160, 120), Qt::white);
        Canvas canvas(&document);
        canvas.resize(600, 440);
        QVERIFY(canvas.addVerticalGuide(45.0));
        QVERIFY(canvas.addHorizontalGuide(70.0));

        const QPointF nearby(48.0, 74.0);
        QCOMPARE(canvas.snapToGuides(nearby), nearby); // inicialmente desligado
        canvas.setGuideSnappingEnabled(true);
        QCOMPARE(canvas.snapToGuides(nearby), QPointF(45.0, 70.0));
        QCOMPARE(canvas.snapToGuides(QPointF(80.0, 95.0)), QPointF(80.0, 95.0));

        canvas.rotateView(37.0);
        QCOMPARE(canvas.snapToGuides(nearby), QPointF(45.0, 70.0));
        canvas.setGuidesVisible(false);
        QCOMPARE(canvas.snapToGuides(nearby), nearby);
        canvas.setGuidesVisible(true);
        canvas.setGuideSnappingEnabled(false);
        QCOMPARE(canvas.snapToGuides(nearby), nearby);
    }

    void guideSnappingActionIsAvailableAndPersisted()
    {
        MainWindow w;
        QAction *action = w.findChild<QAction *>(
            QStringLiteral("toggleGuideSnappingAction"));
        QVERIFY(action);
        QVERIFY(action->isCheckable());
        action->setChecked(true);
        QVERIFY(w.canvas()->guideSnappingEnabled());
        action->setChecked(false);
        QVERIFY(!w.canvas()->guideSnappingEnabled());
    }

    void rulerAndGuideActionsAreAvailableFromTheViewMenu()
    {
        MainWindow w;
        for (const QString &name : {
                 QStringLiteral("toggleRulersAction"),
                 QStringLiteral("toggleGuidesAction"),
                 QStringLiteral("togglePerspectiveGuidesAction")}) {
            QAction *action = w.findChild<QAction *>(name);
            QVERIFY2(action, qPrintable(name));
            action->setChecked(true);
            QVERIFY(action->isChecked());
        }
        QVERIFY(w.canvas()->rulersVisible());
        QVERIFY(w.canvas()->guidesVisible());
        QVERIFY(w.canvas()->perspectiveGuidesVisible());
    }

    void layerPanelDisplaysGroupsAndCanHideThem()
    {
        MainWindow w;
        w.document()->reset(QSize(20, 12), Qt::white);
        w.document()->addLayer();
        QVERIFY(w.document()->createGroup({1, 2}, QStringLiteral("Grupo UI")));
        const quint32 groupId = w.document()->layer(1).groupId;

        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.togglePanel(MainWindow::Panel::Layers);
        auto *list = w.findChild<QListWidget *>(QStringLiteral("layerList"));
        QVERIFY(list);
        QCOMPARE(list->count(), 4);
        QVERIFY(list->item(0)->text().contains(QStringLiteral("Grupo UI")));
        QVERIFY(list->item(0)->flags().testFlag(Qt::ItemIsUserCheckable));

        auto *panel = w.findChild<LayerPanel *>(QStringLiteral("layerPanel"));
        QVERIFY(panel);
        panel->toggleGroupCollapsed(groupId);
        QCOMPARE(list->count(), 2);
        panel->toggleGroupCollapsed(groupId);
        QCOMPARE(list->count(), 4);

        list->item(0)->setCheckState(Qt::Unchecked);
        QTRY_VERIFY(!w.document()->group(groupId)->visible);
        QCOMPARE(list->count(), 4);
        list->item(0)->setCheckState(Qt::Checked);
        QTRY_VERIFY(w.document()->group(groupId)->visible);

        list->setCurrentItem(list->item(0));
        auto *opacity = w.findChild<QSlider *>(QStringLiteral("groupOpacitySlider"));
        QVERIFY(opacity);
        opacity->setValue(35);
        QCOMPARE(qRound(w.document()->group(groupId)->opacity * 100), 35);
        QCOMPARE(w.document()->layer(1).opacity, qreal(1.0));
    }

    void layerPanelAssignsPersistentColorLabelsFromContextMenu()
    {
        MainWindow w;
        w.document()->reset(QSize(20, 12), Qt::white);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.togglePanel(MainWindow::Panel::Layers);

        auto *list = w.findChild<QListWidget *>(QStringLiteral("layerList"));
        QVERIFY(list);
        int targetRow = -1;
        for (int row = 0; row < list->count(); ++row) {
            const QListWidgetItem *item = list->item(row);
            if (item->data(Qt::UserRole).toInt() == 0
                && item->data(Qt::UserRole + 1).toInt() == 1) {
                targetRow = row;
                break;
            }
        }
        QVERIFY(targetRow >= 0);
        QListWidgetItem *target = list->item(targetRow);
        const QPoint position = list->visualItemRect(target).center();

        QTimer::singleShot(0, &w, [&w] {
            QMenu *menu = w.findChild<QMenu *>(
                QStringLiteral("layerLabelContextMenu"));
            if (!menu)
                return;
            QAction *teal = menu->findChild<QAction *>(
                QStringLiteral("layerLabelColor_ciano"));
            if (teal) {
                teal->trigger();
                menu->close();
            }
        });
        QVERIFY(QMetaObject::invokeMethod(
            list, "customContextMenuRequested", Qt::DirectConnection,
            Q_ARG(QPoint, position)));

        QCOMPARE(w.document()->layer(1).labelColor, QColor("#55b9c4"));
        bool found = false;
        for (int row = 0; row < list->count(); ++row) {
            const QListWidgetItem *item = list->item(row);
            if (item->data(Qt::UserRole).toInt() == 0
                && item->data(Qt::UserRole + 1).toInt() == 1) {
                found = true;
                QCOMPARE(item->data(Qt::UserRole + 3).value<QColor>(),
                         QColor("#55b9c4"));
                QVERIFY(!item->icon().isNull());
                break;
            }
        }
        QVERIFY(found);
    }

    void layerPanelContextMenuAppliesLabelColorsToSelectedFoldersAndLayers()
    {
        MainWindow w;
        w.document()->reset(QSize(20, 12), Qt::white);
        w.document()->addLayer();
        w.document()->addLayer();
        w.document()->addLayer();
        QVERIFY(w.document()->createGroup({1, 2}, QStringLiteral("Pasta do menu")));

        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.togglePanel(MainWindow::Panel::Layers);
        auto *list = w.findChild<QListWidget *>(QStringLiteral("layerList"));
        QVERIFY(list);

        const quint32 groupId = w.document()->layer(1).groupId;
        int folderRow = -1;
        int looseLayerRow = -1;
        for (int row = 0; row < list->count(); ++row) {
            const QListWidgetItem *item = list->item(row);
            const int kind = item->data(Qt::UserRole).toInt();
            const int index = item->data(Qt::UserRole + 1).toInt();
            if (kind == 1 && item->data(Qt::UserRole + 1).toUInt() == groupId)
                folderRow = row;
            if (kind == 0 && index == 3)
                looseLayerRow = row;
        }
        QVERIFY(folderRow >= 0);
        QVERIFY(looseLayerRow >= 0);

        // O clique direito no cabeçalho deve manter também a camada avulsa selecionada.
        list->clearSelection();
        list->item(folderRow)->setSelected(true);
        list->item(looseLayerRow)->setSelected(true);
        QCOMPARE(list->selectedItems().size(), 2);
        const QPoint contextPosition = list->visualItemRect(list->item(folderRow)).center();
        const int beforeApply = w.document()->undoStack()->index();

        QTimer::singleShot(0, &w, [&w] {
            QMenu *menu = w.findChild<QMenu *>(
                QStringLiteral("layerLabelContextMenu"));
            if (!menu)
                return;
            QAction *cyan = menu->findChild<QAction *>(
                QStringLiteral("layerLabelColor_ciano"));
            if (cyan) {
                cyan->trigger();
                menu->close();
            }
        });
        QVERIFY(QMetaObject::invokeMethod(
            list, "customContextMenuRequested", Qt::DirectConnection,
            Q_ARG(QPoint, contextPosition)));

        QCOMPARE(w.document()->undoStack()->index(), beforeApply + 1);
        QCOMPARE(w.document()->layer(1).labelColor, QColor("#55b9c4"));
        QCOMPARE(w.document()->layer(2).labelColor, QColor("#55b9c4"));
        QCOMPARE(w.document()->layer(3).labelColor, QColor("#55b9c4"));
        QCOMPARE(list->selectedItems().size(), 2);

        w.document()->undoStack()->undo();
        QVERIFY(!w.document()->layer(1).labelColor.isValid());
        QVERIFY(!w.document()->layer(2).labelColor.isValid());
        QVERIFY(!w.document()->layer(3).labelColor.isValid());
    }

    void layerPanelContextMenuDuplicatesSelectedFoldersAndLayers()
    {
        MainWindow w;
        w.document()->reset(QSize(20, 12), Qt::white);
        w.document()->addLayer();
        w.document()->addLayer();
        w.document()->addLayer();
        QVERIFY(w.document()->createGroup({1, 2}, QStringLiteral("Pasta para duplicar")));
        const quint32 groupId = w.document()->layer(1).groupId;
        const int originalLayerCount = w.document()->layerCount();

        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.togglePanel(MainWindow::Panel::Layers);
        auto *list = w.findChild<QListWidget *>(QStringLiteral("layerList"));
        QVERIFY(list);

        int folderRow = -1;
        int looseLayerRow = -1;
        for (int row = 0; row < list->count(); ++row) {
            const QListWidgetItem *item = list->item(row);
            const int kind = item->data(Qt::UserRole).toInt();
            const int index = item->data(Qt::UserRole + 1).toInt();
            if (kind == 1 && item->data(Qt::UserRole + 1).toUInt() == groupId)
                folderRow = row;
            if (kind == 0 && index == 3)
                looseLayerRow = row;
        }
        QVERIFY(folderRow >= 0);
        QVERIFY(looseLayerRow >= 0);
        list->clearSelection();
        list->item(folderRow)->setSelected(true);
        list->item(looseLayerRow)->setSelected(true);

        const int beforeUndo = w.document()->undoStack()->index();
        const QPoint contextPosition = list->visualItemRect(list->item(folderRow)).center();
        QTimer::singleShot(0, &w, [&w] {
            QMenu *menu = w.findChild<QMenu *>(
                QStringLiteral("layerLabelContextMenu"));
            if (!menu)
                return;
            QAction *duplicate = menu->findChild<QAction *>(
                QStringLiteral("layerContextDuplicateSelectedAction"));
            if (duplicate) {
                duplicate->trigger();
                menu->close();
            }
        });
        QVERIFY(QMetaObject::invokeMethod(
            list, "customContextMenuRequested", Qt::DirectConnection,
            Q_ARG(QPoint, contextPosition)));

        QCOMPARE(w.document()->undoStack()->index(), beforeUndo + 1);
        QCOMPARE(w.document()->layerCount(), originalLayerCount + 3);
        QCOMPARE(w.document()->groups().size(), 2);
        QVERIFY(w.document()->layer(1).groupId == groupId);
        QVERIFY(w.document()->layer(2).groupId == groupId);

        w.document()->undoStack()->undo();
        QCOMPARE(w.document()->layerCount(), originalLayerCount);
        QCOMPARE(w.document()->groups().size(), 1);
    }

    void layerPanelContextMenuDeletesSelectedFoldersAndLayers()
    {
        MainWindow w;
        w.document()->reset(QSize(20, 12), Qt::white);
        w.document()->addLayer();
        w.document()->addLayer();
        w.document()->addLayer();
        QVERIFY(w.document()->createGroup({1, 2}, QStringLiteral("Pasta para excluir")));
        const quint32 groupId = w.document()->layer(1).groupId;
        const int originalLayerCount = w.document()->layerCount();

        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.togglePanel(MainWindow::Panel::Layers);
        auto *list = w.findChild<QListWidget *>(QStringLiteral("layerList"));
        QVERIFY(list);

        int folderRow = -1;
        int looseLayerRow = -1;
        for (int row = 0; row < list->count(); ++row) {
            const QListWidgetItem *item = list->item(row);
            const int kind = item->data(Qt::UserRole).toInt();
            const int index = item->data(Qt::UserRole + 1).toInt();
            if (kind == 1 && item->data(Qt::UserRole + 1).toUInt() == groupId)
                folderRow = row;
            if (kind == 0 && index == 3)
                looseLayerRow = row;
        }
        QVERIFY(folderRow >= 0);
        QVERIFY(looseLayerRow >= 0);
        list->clearSelection();
        list->item(folderRow)->setSelected(true);
        list->item(looseLayerRow)->setSelected(true);

        const int beforeUndo = w.document()->undoStack()->index();
        const QPoint contextPosition = list->visualItemRect(list->item(folderRow)).center();
        QTimer::singleShot(0, &w, [&w] {
            QMenu *menu = w.findChild<QMenu *>(
                QStringLiteral("layerLabelContextMenu"));
            if (!menu)
                return;
            QAction *remove = menu->findChild<QAction *>(
                QStringLiteral("layerContextDeleteSelectedAction"));
            if (remove) {
                remove->trigger();
                menu->close();
            }
        });
        QVERIFY(QMetaObject::invokeMethod(
            list, "customContextMenuRequested", Qt::DirectConnection,
            Q_ARG(QPoint, contextPosition)));

        QCOMPARE(w.document()->undoStack()->index(), beforeUndo + 1);
        QCOMPARE(w.document()->layerCount(), originalLayerCount - 3);
        QCOMPARE(w.document()->groups().size(), 0);

        w.document()->undoStack()->undo();
        QCOMPARE(w.document()->layerCount(), originalLayerCount);
        QCOMPARE(w.document()->groups().size(), 1);
        QCOMPARE(w.document()->layer(1).groupId, groupId);
        QCOMPARE(w.document()->layer(2).groupId, groupId);
    }

    void layerPanelContextMenuMovesTheSelectedLayer()
    {
        MainWindow w;
        w.document()->reset(QSize(20, 12), Qt::white);
        w.document()->addLayer();
        w.document()->addLayer();
        w.document()->addLayer();
        const quint64 movingLayerId = w.document()->layer(3).id;

        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.togglePanel(MainWindow::Panel::Layers);
        auto *list = w.findChild<QListWidget *>(QStringLiteral("layerList"));
        QVERIFY(list);

        int movingRow = -1;
        for (int row = 0; row < list->count(); ++row) {
            const QListWidgetItem *item = list->item(row);
            if (item->data(Qt::UserRole).toInt() == 0
                && item->data(Qt::UserRole + 1).toInt() == 3) {
                movingRow = row;
                break;
            }
        }
        QVERIFY(movingRow >= 0);
        const QPoint contextPosition = list->visualItemRect(list->item(movingRow)).center();
        const int beforeUndo = w.document()->undoStack()->index();

        QTimer::singleShot(0, &w, [&w] {
            QMenu *menu = w.findChild<QMenu *>(
                QStringLiteral("layerLabelContextMenu"));
            if (!menu)
                return;
            QMenu *moveMenu = menu->findChild<QMenu *>(
                QStringLiteral("layerContextMoveSelectionMenu"));
            QAction *moveUp = moveMenu
                ? moveMenu->findChild<QAction *>(
                    QStringLiteral("layerContextMoveUpAction"))
                : nullptr;
            if (moveUp && moveUp->isEnabled()) {
                moveUp->trigger();
                menu->close();
            }
        });
        QVERIFY(QMetaObject::invokeMethod(
            list, "customContextMenuRequested", Qt::DirectConnection,
            Q_ARG(QPoint, contextPosition)));

        int movedTo = -1;
        for (int index = 0; index < w.document()->layerCount(); ++index) {
            if (w.document()->layer(index).id == movingLayerId) {
                movedTo = index;
                break;
            }
        }
        QCOMPARE(movedTo, 4);
        QCOMPARE(w.document()->undoStack()->index(), beforeUndo + 1);

        w.document()->undoStack()->undo();
        for (int index = 0; index < w.document()->layerCount(); ++index) {
            if (w.document()->layer(index).id == movingLayerId) {
                movedTo = index;
                break;
            }
        }
        QCOMPARE(movedTo, 3);
    }

    void layerPanelContextMenuUngroupsAnUnlockedFolder()
    {
        MainWindow w;
        w.document()->reset(QSize(20, 12), Qt::white);
        w.document()->addLayer();
        w.document()->addLayer();
        QVERIFY(w.document()->createGroup({1, 2}, QStringLiteral("Pasta para desagrupar")));
        const quint32 groupId = w.document()->layer(1).groupId;

        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.togglePanel(MainWindow::Panel::Layers);
        auto *list = w.findChild<QListWidget *>(QStringLiteral("layerList"));
        QVERIFY(list);

        int folderRow = -1;
        for (int row = 0; row < list->count(); ++row) {
            const QListWidgetItem *item = list->item(row);
            if (item->data(Qt::UserRole).toInt() == 1
                && item->data(Qt::UserRole + 1).toUInt() == groupId) {
                folderRow = row;
                break;
            }
        }
        QVERIFY(folderRow >= 0);
        const int beforeUndo = w.document()->undoStack()->index();
        const QPoint contextPosition = list->visualItemRect(list->item(folderRow)).center();

        QTimer::singleShot(0, &w, [&w] {
            QMenu *menu = w.findChild<QMenu *>(
                QStringLiteral("layerLabelContextMenu"));
            if (!menu)
                return;
            QAction *ungroup = menu->findChild<QAction *>(
                QStringLiteral("layerContextUngroupAction"));
            if (ungroup && ungroup->isEnabled()) {
                ungroup->trigger();
                menu->close();
            }
        });
        QVERIFY(QMetaObject::invokeMethod(
            list, "customContextMenuRequested", Qt::DirectConnection,
            Q_ARG(QPoint, contextPosition)));

        QCOMPARE(w.document()->undoStack()->index(), beforeUndo + 1);
        QCOMPARE(w.document()->groups().size(), 0);
        QCOMPARE(w.document()->layer(1).groupId, quint32(0));
        QCOMPARE(w.document()->layer(2).groupId, quint32(0));

        w.document()->undoStack()->undo();
        QCOMPARE(w.document()->groups().size(), 1);
        QCOMPARE(w.document()->layer(1).groupId, groupId);
        QCOMPARE(w.document()->layer(2).groupId, groupId);
    }

    void layerPanelAppliesLabelColorsToSelectedFoldersAndLayers()
    {
        MainWindow w;
        w.document()->reset(QSize(20, 12), Qt::white);
        w.document()->addLayer();
        w.document()->addLayer();
        w.document()->addLayer();
        QVERIFY(w.document()->createGroup({1, 2}, QStringLiteral("Pasta azul")));

        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.togglePanel(MainWindow::Panel::Layers);
        auto *list = w.findChild<QListWidget *>(QStringLiteral("layerList"));
        auto *menu = w.findChild<QMenu *>(QStringLiteral("layerBatchLabelColorMenu"));
        QVERIFY(list);
        QVERIFY(menu);
        QAction *blue = menu->findChild<QAction *>(
            QStringLiteral("layerBatchLabelColor_azul"));
        QAction *clear = menu->findChild<QAction *>(
            QStringLiteral("layerBatchLabelColor_none"));
        QVERIFY(blue);
        QVERIFY(clear);

        const quint32 groupId = w.document()->layer(1).groupId;
        const auto selectFolderAndLooseLayer = [list, groupId] {
            list->clearSelection();
            int folderRow = -1;
            int looseRow = -1;
            for (int row = 0; row < list->count(); ++row) {
                const QListWidgetItem *item = list->item(row);
                const int kind = item->data(Qt::UserRole).toInt();
                const int index = item->data(Qt::UserRole + 1).toInt();
                if (kind == 1 && item->data(Qt::UserRole + 1).toUInt() == groupId)
                    folderRow = row;
                if (kind == 0 && index == 3)
                    looseRow = row;
            }
            if (folderRow >= 0)
                list->item(folderRow)->setSelected(true);
            if (looseRow >= 0)
                list->item(looseRow)->setSelected(true);
            return folderRow >= 0 && looseRow >= 0;
        };
        const auto hasBothSelected = [list, groupId] {
            bool folderSelected = false;
            bool looseSelected = false;
            for (int row = 0; row < list->count(); ++row) {
                const QListWidgetItem *item = list->item(row);
                if (!item->isSelected())
                    continue;
                const int kind = item->data(Qt::UserRole).toInt();
                const int index = item->data(Qt::UserRole + 1).toInt();
                folderSelected = folderSelected
                    || (kind == 1 && item->data(Qt::UserRole + 1).toUInt() == groupId);
                looseSelected = looseSelected || (kind == 0 && index == 3);
            }
            return folderSelected && looseSelected;
        };

        QVERIFY(selectFolderAndLooseLayer());
        const int beforeApply = w.document()->undoStack()->index();
        blue->trigger();
        QCOMPARE(w.document()->undoStack()->index(), beforeApply + 1);
        QCOMPARE(w.document()->layer(1).labelColor, QColor("#6795df"));
        QCOMPARE(w.document()->layer(2).labelColor, QColor("#6795df"));
        QCOMPARE(w.document()->layer(3).labelColor, QColor("#6795df"));
        QVERIFY(hasBothSelected());

        w.document()->undoStack()->undo();
        QVERIFY(!w.document()->layer(1).labelColor.isValid());
        QVERIFY(!w.document()->layer(2).labelColor.isValid());
        QVERIFY(!w.document()->layer(3).labelColor.isValid());
        w.document()->undoStack()->redo();

        QVERIFY(selectFolderAndLooseLayer());
        clear->trigger();
        QVERIFY(!w.document()->layer(1).labelColor.isValid());
        QVERIFY(!w.document()->layer(2).labelColor.isValid());
        QVERIFY(!w.document()->layer(3).labelColor.isValid());
    }

    void layerPanelSummarizesBatchSelectionWithoutCountingFolderMembersTwice()
    {
        MainWindow w;
        w.document()->reset(QSize(20, 12), Qt::white);
        w.document()->addLayer();
        w.document()->addLayer();
        w.document()->addLayer();
        QVERIFY(w.document()->createGroup({1, 2}, QStringLiteral("Pasta do resumo")));

        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.togglePanel(MainWindow::Panel::Layers);
        auto *list = w.findChild<QListWidget *>(QStringLiteral("layerList"));
        auto *summary = w.findChild<QLabel *>(
            QStringLiteral("layerBatchSelectionStatus"));
        QVERIFY(list);
        QVERIFY(summary);
        // O painel mantém a camada ativa selecionada ao abrir.
        QCOMPARE(summary->text(), QStringLiteral("Seleção em lote: 1 camada"));

        const quint32 groupId = w.document()->layer(1).groupId;
        int folderRow = -1;
        int memberRow = -1;
        int looseLayerRow = -1;
        int activeLayerRow = -1;
        for (int row = 0; row < list->count(); ++row) {
            const QListWidgetItem *item = list->item(row);
            const int kind = item->data(Qt::UserRole).toInt();
            const int index = item->data(Qt::UserRole + 1).toInt();
            if (kind == 1 && item->data(Qt::UserRole + 1).toUInt() == groupId)
                folderRow = row;
            if (kind == 0 && index == 1)
                memberRow = row;
            if (kind == 0 && index == 3)
                looseLayerRow = row;
            if (kind == 0 && index == w.document()->activeIndex())
                activeLayerRow = row;
        }
        QVERIFY(folderRow >= 0);
        QVERIFY(memberRow >= 0);
        QVERIFY(looseLayerRow >= 0);
        QVERIFY(activeLayerRow >= 0);

        // A camada ativa começa selecionada; remova-a para isolar o cenário do teste.
        list->item(activeLayerRow)->setSelected(false);
        list->item(folderRow)->setSelected(true);
        list->item(memberRow)->setSelected(true);
        list->item(looseLayerRow)->setSelected(true);
        QCOMPARE(summary->text(),
                 QStringLiteral("Seleção em lote: 1 pasta · 1 camada"));

        // Sem o cabeçalho, os dois membros selecionados contam como camadas.
        list->item(folderRow)->setSelected(false);
        QCOMPARE(summary->text(), QStringLiteral("Seleção em lote: 2 camadas"));

        // Limpar a seleção múltipla retorna à camada ativa, que continua selecionada.
        list->selectionModel()->clear();
        QTRY_COMPARE(list->selectedItems().size(), 1);
        QTRY_COMPARE(summary->text(), QStringLiteral("Seleção em lote: 1 camada"));
    }

    void layerPanelAppliesBlendModesToSelectedFoldersAndLayers()
    {
        MainWindow w;
        w.document()->reset(QSize(20, 12), Qt::white);
        w.document()->addLayer();
        w.document()->addLayer();
        w.document()->addLayer();
        QVERIFY(w.document()->createGroup({1, 2}, QStringLiteral("Pasta de mesclagem")));

        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.togglePanel(MainWindow::Panel::Layers);
        auto *list = w.findChild<QListWidget *>(QStringLiteral("layerList"));
        auto *menu = w.findChild<QMenu *>(QStringLiteral("layerBatchBlendMenu"));
        QVERIFY(list);
        QVERIFY(menu);
        const QString actionName = QStringLiteral("layerBatchBlend_%1")
            .arg(int(QPainter::CompositionMode_Multiply));
        QAction *multiply = menu->findChild<QAction *>(actionName);
        QVERIFY(multiply);

        const quint32 groupId = w.document()->layer(1).groupId;
        const auto selectFolderAndLooseLayer = [list, groupId] {
            list->clearSelection();
            int folderRow = -1;
            int looseRow = -1;
            for (int row = 0; row < list->count(); ++row) {
                const QListWidgetItem *item = list->item(row);
                const int kind = item->data(Qt::UserRole).toInt();
                const int index = item->data(Qt::UserRole + 1).toInt();
                if (kind == 1 && item->data(Qt::UserRole + 1).toUInt() == groupId)
                    folderRow = row;
                if (kind == 0 && index == 3)
                    looseRow = row;
            }
            if (folderRow >= 0)
                list->item(folderRow)->setSelected(true);
            if (looseRow >= 0)
                list->item(looseRow)->setSelected(true);
            return folderRow >= 0 && looseRow >= 0;
        };
        const auto hasBothSelected = [list, groupId] {
            bool folderSelected = false;
            bool looseSelected = false;
            for (int row = 0; row < list->count(); ++row) {
                const QListWidgetItem *item = list->item(row);
                if (!item->isSelected())
                    continue;
                const int kind = item->data(Qt::UserRole).toInt();
                const int index = item->data(Qt::UserRole + 1).toInt();
                folderSelected = folderSelected
                    || (kind == 1 && item->data(Qt::UserRole + 1).toUInt() == groupId);
                looseSelected = looseSelected || (kind == 0 && index == 3);
            }
            return folderSelected && looseSelected;
        };

        QVERIFY(selectFolderAndLooseLayer());
        const int beforeApply = w.document()->undoStack()->index();
        multiply->trigger();
        QCOMPARE(w.document()->undoStack()->index(), beforeApply + 1);
        QCOMPARE(w.document()->layer(1).blend, QPainter::CompositionMode_Multiply);
        QCOMPARE(w.document()->layer(2).blend, QPainter::CompositionMode_Multiply);
        QCOMPARE(w.document()->layer(3).blend, QPainter::CompositionMode_Multiply);
        QVERIFY(hasBothSelected());

        w.document()->undoStack()->undo();
        QCOMPARE(w.document()->layer(1).blend, QPainter::CompositionMode_SourceOver);
        QCOMPARE(w.document()->layer(2).blend, QPainter::CompositionMode_SourceOver);
        QCOMPARE(w.document()->layer(3).blend, QPainter::CompositionMode_SourceOver);
    }

    void layerPanelSearchFiltersLayersAndFolders()
    {
        MainWindow w;
        w.document()->reset(QSize(20, 12), Qt::white);
        w.document()->addLayer();
        w.document()->addLayer();
        QVERIFY(w.document()->createGroup({1, 2}, QStringLiteral("Pasta UI")));
        const quint32 groupId = w.document()->layer(1).groupId;
        const int undoCount = w.document()->undoStack()->count();

        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.togglePanel(MainWindow::Panel::Layers);
        auto *list = w.findChild<QListWidget *>(QStringLiteral("layerList"));
        auto *search = w.findChild<QLineEdit *>(QStringLiteral("layerSearchEdit"));
        auto *panel = w.findChild<LayerPanel *>(QStringLiteral("layerPanel"));
        QVERIFY(list);
        QVERIFY(search);
        QVERIFY(panel);
        QCOMPARE(list->count(), 5);

        // A busca por membro mostra a pasta e apenas o resultado correspondente.
        search->setText(QStringLiteral("CAMADA 2"));
        QCOMPARE(list->count(), 2);
        QCOMPARE(list->item(0)->data(Qt::UserRole).toInt(), 1);
        QCOMPARE(list->item(1)->data(Qt::UserRole + 1).toInt(), 2);
        QVERIFY(list->item(0)->text().contains(QStringLiteral("Pasta UI")));

        // Buscar o nome da pasta mostra todos os seus membros.
        search->setText(QStringLiteral("pasta ui"));
        QCOMPARE(list->count(), 3);
        QCOMPARE(list->item(0)->data(Qt::UserRole).toInt(), 1);
        QCOMPARE(list->item(1)->data(Qt::UserRole + 1).toInt(), 2);
        QCOMPARE(list->item(2)->data(Qt::UserRole + 1).toInt(), 1);

        // A pesquisa respeita o estado recolhido da pasta.
        panel->toggleGroupCollapsed(groupId);
        QCOMPARE(list->count(), 1);
        search->setText(QStringLiteral("Camada 3"));
        QCOMPARE(list->count(), 1);
        QCOMPARE(list->item(0)->data(Qt::UserRole + 1).toInt(), 3);
        search->setText(QStringLiteral("nome que não existe"));
        QCOMPARE(list->count(), 0);

        search->clear();
        QCOMPARE(list->count(), 3);
        QCOMPARE(w.document()->undoStack()->count(), undoCount);
        QCOMPARE(w.document()->layerCount(), 4);
        QCOMPARE(w.document()->layer(1).groupId, groupId);
        QCOMPARE(w.document()->layer(2).groupId, groupId);
    }

    void layerPanelFiltersByVisibilityAndLayerFeatures()
    {
        MainWindow w;
        w.document()->reset(QSize(24, 16), Qt::white);
        w.document()->addLayer();
        w.document()->addLayer();

        w.document()->renameLayer(1, QStringLiteral("Line art"));
        w.document()->renameLayer(2, QStringLiteral("Color"));
        w.document()->renameLayer(3, QStringLiteral("Sketch"));
        w.document()->setLayerAlphaLock(1, true);
        w.document()->setLayerLabelColor(1, QColor("#6795df"));
        w.document()->setLayerClipping(2, true);
        QVERIFY(w.document()->addLayerMask(2));
        w.document()->setLayerVisible(3, false);
        QVERIFY(w.document()->createGroup({1, 2}, QStringLiteral("Artwork")));
        w.document()->setLayerLocked(1, true);

        const int undoCount = w.document()->undoStack()->count();
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.togglePanel(MainWindow::Panel::Layers);

        auto *list = w.findChild<QListWidget *>(QStringLiteral("layerList"));
        auto *search = w.findChild<QLineEdit *>(QStringLiteral("layerSearchEdit"));
        auto *filter = w.findChild<QComboBox *>(QStringLiteral("layerStateFilterCombo"));
        QVERIFY(list);
        QVERIFY(search);
        QVERIFY(filter);

        const auto layerIndices = [list] {
            QVector<int> indices;
            for (int row = 0; row < list->count(); ++row) {
                const QListWidgetItem *item = list->item(row);
                if (item->data(Qt::UserRole).toInt() == 0)
                    indices.append(item->data(Qt::UserRole + 1).toInt());
            }
            return indices;
        };

        QCOMPARE(layerIndices(), QVector<int>({3, 2, 1, 0}));

        filter->setCurrentIndex(filter->findData(1));
        QCOMPARE(layerIndices(), QVector<int>({2, 1, 0}));

        filter->setCurrentIndex(filter->findData(2));
        QCOMPARE(layerIndices(), QVector<int>({3}));

        filter->setCurrentIndex(filter->findData(3));
        QCOMPARE(layerIndices(), QVector<int>({2}));

        filter->setCurrentIndex(filter->findData(4));
        QCOMPARE(layerIndices(), QVector<int>({2}));

        filter->setCurrentIndex(filter->findData(5));
        QCOMPARE(layerIndices(), QVector<int>({1}));

        filter->setCurrentIndex(filter->findData(6));
        QCOMPARE(layerIndices(), QVector<int>({1}));

        filter->setCurrentIndex(filter->findData(7));
        QCOMPARE(layerIndices(), QVector<int>({1}));
        search->setText(QStringLiteral("LINE ART"));
        QCOMPARE(layerIndices(), QVector<int>({1}));

        search->setText(QStringLiteral("não corresponde"));
        QCOMPARE(layerIndices(), QVector<int>());
        search->clear();
        filter->setCurrentIndex(filter->findData(0));

        QCOMPARE(layerIndices(), QVector<int>({3, 2, 1, 0}));
        QCOMPARE(w.document()->undoStack()->count(), undoCount);
        QCOMPARE(w.document()->layerCount(), 4);
        QCOMPARE(w.document()->layer(1).groupId, w.document()->layer(2).groupId);
    }

    void layerPanelCreatesIndependentAdjustmentLayer()
    {
        MainWindow w;
        w.document()->reset(QSize(80, 60), Qt::transparent);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        auto *add = w.findChild<QToolButton *>(QStringLiteral("addAdjustmentLayerButton"));
        QVERIFY(add && add->isEnabled());
        add->click();

        QCOMPARE(w.document()->layerCount(), 3);
        QVERIFY(w.document()->activeLayer().adjustmentLayer);
        QVERIFY(w.document()->activeLayer().adjustments.enabled);
        const QImage before = w.document()->activeLayer().image.copy();
        QImage attempted(w.document()->size(), QImage::Format_ARGB32_Premultiplied);
        attempted.fill(Qt::red);
        w.document()->replacePixels(w.document()->activeIndex(), w.document()->rect(),
                                    attempted, QStringLiteral("Pintura bloqueada"));
        QCOMPARE(w.document()->activeLayer().image, before);
        auto *merge = w.findChild<QToolButton *>(QStringLiteral("mergeLayerButton"));
        QVERIFY(merge && !merge->isEnabled());
    }

    void layerAdjustmentDialogStoresEditableParameters()
    {
        MainWindow w;
        w.document()->reset(QSize(80, 60), Qt::transparent);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        auto *button = w.findChild<QToolButton *>(QStringLiteral("layerAdjustmentsButton"));
        QVERIFY(button && button->isEnabled());

        QTimer::singleShot(0, [] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dialog)
                return;
            auto *enabled = dialog->findChild<QCheckBox *>(
                QStringLiteral("layerAdjustmentsEnabledCheck"));
            auto *brightness = dialog->findChild<QSlider *>(
                QStringLiteral("layerAdjustmentBrightnessSlider"));
            auto *contrast = dialog->findChild<QSlider *>(
                QStringLiteral("layerAdjustmentContrastSlider"));
            auto *hue = dialog->findChild<QSlider *>(
                QStringLiteral("layerAdjustmentHueSlider"));
            auto *saturation = dialog->findChild<QSlider *>(
                QStringLiteral("layerAdjustmentSaturationSlider"));
            auto *shadowsCyanRed = dialog->findChild<QSlider *>(
                QStringLiteral("layerAdjustmentShadowsCyanRedSlider"));
            auto *shadowsMagentaGreen = dialog->findChild<QSlider *>(
                QStringLiteral("layerAdjustmentShadowsMagentaGreenSlider"));
            auto *shadowsYellowBlue = dialog->findChild<QSlider *>(
                QStringLiteral("layerAdjustmentShadowsYellowBlueSlider"));
            auto *midtonesCyanRed = dialog->findChild<QSlider *>(
                QStringLiteral("layerAdjustmentMidtonesCyanRedSlider"));
            auto *midtonesMagentaGreen = dialog->findChild<QSlider *>(
                QStringLiteral("layerAdjustmentMidtonesMagentaGreenSlider"));
            auto *midtonesYellowBlue = dialog->findChild<QSlider *>(
                QStringLiteral("layerAdjustmentMidtonesYellowBlueSlider"));
            auto *highlightsCyanRed = dialog->findChild<QSlider *>(
                QStringLiteral("layerAdjustmentHighlightsCyanRedSlider"));
            auto *highlightsMagentaGreen = dialog->findChild<QSlider *>(
                QStringLiteral("layerAdjustmentHighlightsMagentaGreenSlider"));
            auto *highlightsYellowBlue = dialog->findChild<QSlider *>(
                QStringLiteral("layerAdjustmentHighlightsYellowBlueSlider"));
            auto *preserveLuminosity = dialog->findChild<QCheckBox *>(
                QStringLiteral("layerAdjustmentPreserveLuminosityCheck"));
            auto *buttons = dialog->findChild<QDialogButtonBox *>(
                QStringLiteral("layerAdjustmentsDialogButtons"));
            if (enabled && brightness && contrast && hue && saturation
                && shadowsCyanRed && shadowsMagentaGreen && shadowsYellowBlue
                && midtonesCyanRed && midtonesMagentaGreen && midtonesYellowBlue
                && highlightsCyanRed && highlightsMagentaGreen && highlightsYellowBlue
                && preserveLuminosity && buttons) {
                enabled->setChecked(true);
                brightness->setValue(24);
                contrast->setValue(-12);
                hue->setValue(35);
                saturation->setValue(28);
                shadowsCyanRed->setValue(11);
                shadowsMagentaGreen->setValue(-12);
                shadowsYellowBlue->setValue(13);
                midtonesCyanRed->setValue(21);
                midtonesMagentaGreen->setValue(-22);
                midtonesYellowBlue->setValue(23);
                highlightsCyanRed->setValue(31);
                highlightsMagentaGreen->setValue(-32);
                highlightsYellowBlue->setValue(33);
                preserveLuminosity->setChecked(false);
                buttons->button(QDialogButtonBox::Ok)->click();
            } else {
                dialog->reject();
            }
        });
        button->click();

        const auto settings = w.document()->layer(1).adjustments;
        QVERIFY(settings.enabled);
        QCOMPARE(settings.brightness, 24);
        QCOMPARE(settings.contrast, -12);
        QCOMPARE(settings.hue, 35);
        QCOMPARE(settings.saturation, 28);
        QCOMPARE(settings.shadowsCyanRed, 11);
        QCOMPARE(settings.shadowsMagentaGreen, -12);
        QCOMPARE(settings.shadowsYellowBlue, 13);
        QCOMPARE(settings.midtonesCyanRed, 21);
        QCOMPARE(settings.midtonesMagentaGreen, -22);
        QCOMPARE(settings.midtonesYellowBlue, 23);
        QCOMPARE(settings.highlightsCyanRed, 31);
        QCOMPARE(settings.highlightsMagentaGreen, -32);
        QCOMPARE(settings.highlightsYellowBlue, 33);
        QVERIFY(!settings.preserveLuminosity);
        w.document()->undoStack()->undo();
        QVERIFY(!w.document()->layer(1).adjustments.enabled);
    }

    void layerEffectsDialogStoresEditableParameters()
    {
        MainWindow w;
        w.document()->reset(QSize(80, 60), Qt::transparent);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        auto *button = w.findChild<QToolButton *>(QStringLiteral("layerEffectsButton"));
        QVERIFY(button && button->isEnabled());

        QTimer::singleShot(0, [] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dialog)
                return;
            auto *outline = dialog->findChild<QCheckBox *>(
                QStringLiteral("layerOutlineEnabledCheck"));
            auto *outlineSize = dialog->findChild<QSpinBox *>(
                QStringLiteral("layerOutlineSizeSpin"));
            auto *shadow = dialog->findChild<QCheckBox *>(
                QStringLiteral("layerShadowEnabledCheck"));
            auto *shadowX = dialog->findChild<QSpinBox *>(
                QStringLiteral("layerShadowOffsetXSpin"));
            auto *shadowY = dialog->findChild<QSpinBox *>(
                QStringLiteral("layerShadowOffsetYSpin"));
            auto *shadowBlur = dialog->findChild<QSpinBox *>(
                QStringLiteral("layerShadowBlurSpin"));
            auto *shadowOpacity = dialog->findChild<QSpinBox *>(
                QStringLiteral("layerShadowOpacitySpin"));
            auto *glow = dialog->findChild<QCheckBox *>(
                QStringLiteral("layerGlowEnabledCheck"));
            auto *glowSize = dialog->findChild<QSpinBox *>(
                QStringLiteral("layerGlowSizeSpin"));
            auto *glowOpacity = dialog->findChild<QSpinBox *>(
                QStringLiteral("layerGlowOpacitySpin"));
            auto *buttons = dialog->findChild<QDialogButtonBox *>(
                QStringLiteral("layerEffectsDialogButtons"));
            if (outline && outlineSize && shadow && shadowX && shadowY && shadowBlur
                && shadowOpacity && glow && glowSize && glowOpacity && buttons) {
                outline->setChecked(true);
                outlineSize->setValue(5);
                shadow->setChecked(true);
                shadowX->setValue(-7);
                shadowY->setValue(11);
                shadowBlur->setValue(6);
                shadowOpacity->setValue(72);
                glow->setChecked(true);
                glowSize->setValue(14);
                glowOpacity->setValue(43);
                buttons->button(QDialogButtonBox::Ok)->click();
            } else {
                dialog->reject();
            }
        });
        button->click();

        const LayerEffects effects = w.document()->layer(1).effects;
        QVERIFY(effects.outlineEnabled);
        QCOMPARE(effects.outlineSize, 5);
        QVERIFY(effects.shadowEnabled);
        QCOMPARE(effects.shadowOffsetX, -7);
        QCOMPARE(effects.shadowOffsetY, 11);
        QCOMPARE(effects.shadowBlur, 6);
        QCOMPARE(effects.shadowOpacity, 72);
        QVERIFY(effects.glowEnabled);
        QCOMPARE(effects.glowSize, 14);
        QCOMPARE(effects.glowOpacity, 43);
        w.document()->undoStack()->undo();
        QVERIFY(!w.document()->layer(1).effects.hasEffects());
    }

    void layerContentLockCanBeToggledWithoutBlockingLayerProperties()
    {
        MainWindow w;
        w.document()->reset(QSize(16, 12), Qt::white);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.togglePanel(MainWindow::Panel::Layers);

        auto *lock = w.findChild<QCheckBox *>(QStringLiteral("layerContentLockCheck"));
        QVERIFY(lock);
        QVERIFY(!lock->isChecked());

        lock->setChecked(true);
        QVERIFY(w.document()->activeLayer().locked);
        const int lockedHistory = w.document()->undoStack()->count();

        w.document()->setLayerOpacity(w.document()->activeIndex(), 0.4);
        QCOMPARE(w.document()->activeLayer().opacity, 0.4);
        QVERIFY(w.document()->activeLayer().locked);

        lock->setChecked(false);
        QVERIFY(!w.document()->activeLayer().locked);
        QVERIFY(w.document()->undoStack()->count() > lockedHistory);
    }

    void layerFolderLockCanBeToggledFromTheSelectedFolder()
    {
        MainWindow w;
        w.document()->reset(QSize(20, 12), Qt::white);
        w.document()->addLayer();
        w.document()->addLayer();
        QVERIFY(w.document()->createGroup({1, 2}, QStringLiteral("Pasta protegida")));
        const quint32 groupId = w.document()->layer(1).groupId;

        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.togglePanel(MainWindow::Panel::Layers);

        auto *list = w.findChild<QListWidget *>(QStringLiteral("layerList"));
        auto *lock = w.findChild<QCheckBox *>(QStringLiteral("layerContentLockCheck"));
        QVERIFY(list);
        QVERIFY(lock);

        QListWidgetItem *folder = nullptr;
        for (int row = 0; row < list->count(); ++row) {
            if (list->item(row)->text().contains(QStringLiteral("Pasta protegida"))) {
                folder = list->item(row);
                break;
            }
        }
        QVERIFY(folder);
        list->setCurrentItem(folder);
        QCOMPARE(lock->text(), QStringLiteral("Bloquear edição da pasta"));
        QVERIFY(lock->isEnabled());
        QVERIFY(!lock->isChecked());

        lock->setChecked(true);
        QVERIFY(w.document()->group(groupId)->locked);
        QVERIFY(w.document()->isLayerLocked(1));
        QVERIFY(w.document()->isLayerLocked(2));
        QVERIFY(lock->isChecked());

        lock->setChecked(false);
        QVERIFY(!w.document()->group(groupId)->locked);
        QVERIFY(!w.document()->isLayerLocked(1));
        QVERIFY(!w.document()->isLayerLocked(2));
    }

    void layerPanelDeletesSelectedFoldersAndLayersInOneUndoStep()
    {
        MainWindow w;
        w.document()->reset(QSize(20, 12), Qt::white);
        w.document()->addLayer();
        w.document()->addLayer();
        QVERIFY(w.document()->createGroup({1, 2}, QStringLiteral("Pasta para excluir")));
        const quint32 groupId = w.document()->layer(1).groupId;

        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.togglePanel(MainWindow::Panel::Layers);
        auto *list = w.findChild<QListWidget *>(QStringLiteral("layerList"));
        auto *remove = w.findChild<QToolButton *>(
            QStringLiteral("deleteSelectedItemsButton"));
        QVERIFY(list);
        QVERIFY(remove);

        int looseRow = -1;
        int groupRow = -1;
        for (int row = 0; row < list->count(); ++row) {
            const QListWidgetItem *item = list->item(row);
            const int kind = item->data(Qt::UserRole).toInt();
            const int data = item->data(Qt::UserRole + 1).toInt();
            if (kind == 0 && data == 3)
                looseRow = row;
            if (kind == 1 && item->data(Qt::UserRole + 1).toUInt() == groupId)
                groupRow = row;
        }
        QVERIFY(looseRow >= 0);
        QVERIFY(groupRow >= 0);
        list->item(looseRow)->setSelected(true);
        list->item(groupRow)->setSelected(true);

        const int undoCount = w.document()->undoStack()->count();
        remove->click();
        QCOMPARE(w.document()->undoStack()->count(), undoCount + 1);
        QCOMPARE(w.document()->layerCount(), 1);
        QCOMPARE(w.document()->groups().size(), 0);
        QCOMPARE(w.document()->layer(0).name, QStringLiteral("Fundo"));

        w.document()->undoStack()->undo();
        QCOMPARE(w.document()->layerCount(), 4);
        QCOMPARE(w.document()->groups().size(), 1);
        QCOMPARE(w.document()->layer(1).groupId, groupId);
        QCOMPARE(w.document()->layer(2).groupId, groupId);
    }

    void layerPanelSetsSelectedOpacityInOneUndoStep()
    {
        MainWindow w;
        w.document()->reset(QSize(20, 12), Qt::white);
        w.document()->addLayer();
        w.document()->addLayer();
        QVERIFY(w.document()->createGroup({1, 2}, QStringLiteral("Pasta opacidade")));
        const quint32 groupId = w.document()->layer(1).groupId;
        w.document()->setLayerOpacity(1, 0.65);
        w.document()->setLayerOpacity(2, 0.35);

        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.togglePanel(MainWindow::Panel::Layers);
        auto *list = w.findChild<QListWidget *>(QStringLiteral("layerList"));
        auto *setOpacity = w.findChild<QToolButton *>(
            QStringLiteral("setSelectedOpacityButton"));
        QVERIFY(list);
        QVERIFY(setOpacity);

        int standaloneRow = -1;
        int groupRow = -1;
        for (int row = 0; row < list->count(); ++row) {
            const QListWidgetItem *item = list->item(row);
            const int kind = item->data(Qt::UserRole).toInt();
            const quint32 data = item->data(Qt::UserRole + 1).toUInt();
            if (kind == 0 && data == 3)
                standaloneRow = row;
            if (kind == 1 && data == groupId)
                groupRow = row;
        }
        QVERIFY(standaloneRow >= 0);
        QVERIFY(groupRow >= 0);
        list->item(standaloneRow)->setSelected(true);
        list->item(groupRow)->setSelected(true);

        QTimer::singleShot(0, [] {
            for (QWidget *widget : QApplication::topLevelWidgets()) {
                auto *dialog = qobject_cast<QInputDialog *>(widget);
                if (!dialog || dialog->windowTitle() != QStringLiteral("Opacidade em lote"))
                    continue;
                dialog->setIntValue(42);
                dialog->accept();
                return;
            }
        });

        const int undoCount = w.document()->undoStack()->count();
        setOpacity->click();
        QCOMPARE(w.document()->undoStack()->count(), undoCount + 1);
        QCOMPARE(qRound(w.document()->layer(3).opacity * 100), 42);
        QCOMPARE(qRound(w.document()->group(groupId)->opacity * 100), 42);
        QCOMPARE(w.document()->layer(1).opacity, qreal(0.65));
        QCOMPARE(w.document()->layer(2).opacity, qreal(0.35));

        w.document()->undoStack()->undo();
        QCOMPARE(w.document()->layer(3).opacity, qreal(1.0));
        QCOMPARE(w.document()->group(groupId)->opacity, qreal(1.0));
        QCOMPARE(w.document()->layer(1).opacity, qreal(0.65));
        QCOMPARE(w.document()->layer(2).opacity, qreal(0.35));
    }

    void layerPanelBulkVisibilityUsesOneUndoStep()
    {
        MainWindow w;
        w.document()->reset(QSize(20, 12), Qt::white);
        w.document()->addLayer();
        w.document()->addLayer();
        QVERIFY(w.document()->createGroup({1, 2}, QStringLiteral("Pasta em lote")));
        const quint32 groupId = w.document()->layer(1).groupId;

        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.togglePanel(MainWindow::Panel::Layers);
        auto *list = w.findChild<QListWidget *>(QStringLiteral("layerList"));
        auto *hide = w.findChild<QToolButton *>(
            QStringLiteral("hideSelectedLayersButton"));
        QVERIFY(list);
        QVERIFY(hide);

        int standaloneRow = -1;
        int groupRow = -1;
        for (int row = 0; row < list->count(); ++row) {
            const QListWidgetItem *item = list->item(row);
            const int kind = item->data(Qt::UserRole).toInt();
            const quint32 data = item->data(Qt::UserRole + 1).toUInt();
            if (kind == 0 && data == 3)
                standaloneRow = row;
            if (kind == 1 && data == groupId)
                groupRow = row;
        }
        QVERIFY(standaloneRow >= 0);
        QVERIFY(groupRow >= 0);
        list->item(standaloneRow)->setSelected(true);
        list->item(groupRow)->setSelected(true);

        const int undoCount = w.document()->undoStack()->count();
        hide->click();
        QCOMPARE(w.document()->undoStack()->count(), undoCount + 1);
        bool selectedStandalone = false;
        bool selectedFolder = false;
        for (int row = 0; row < list->count(); ++row) {
            const QListWidgetItem *item = list->item(row);
            if (!item->isSelected())
                continue;
            selectedStandalone = selectedStandalone
                || (item->data(Qt::UserRole).toInt() == 0
                    && item->data(Qt::UserRole + 1).toInt() == 3);
            selectedFolder = selectedFolder
                || (item->data(Qt::UserRole).toInt() == 1
                    && item->data(Qt::UserRole + 1).toUInt() == groupId);
        }
        QVERIFY(selectedStandalone);
        QVERIFY(selectedFolder);
        QVERIFY(!w.document()->layer(3).visible);
        QVERIFY(!w.document()->group(groupId)->visible);
        QVERIFY(w.document()->layer(1).visible);
        QVERIFY(w.document()->layer(2).visible);

        w.document()->undoStack()->undo();
        QVERIFY(w.document()->layer(3).visible);
        QVERIFY(w.document()->group(groupId)->visible);
        QVERIFY(w.document()->layer(1).visible);
        QVERIFY(w.document()->layer(2).visible);
    }


    void layerPanelTogglesClippingAndAlphaLockForSelectedFolders()
    {
        MainWindow w;
        w.document()->reset(QSize(20, 12), Qt::white);
        w.document()->addLayer();
        w.document()->addLayer();
        w.document()->addLayer();
        QVERIFY(w.document()->createGroup({1, 2}, QStringLiteral("Pasta de pintura")));
        const quint32 groupId = w.document()->layer(1).groupId;
        QVERIFY(w.document()->addLayerMask(1));
        QVERIFY(w.document()->addLayerMask(3));
        w.document()->addAdjustmentLayer();
        const int adjustmentIndex = w.document()->activeIndex();
        QVERIFY(w.document()->layer(adjustmentIndex).adjustmentLayer);

        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.togglePanel(MainWindow::Panel::Layers);
        auto *list = w.findChild<QListWidget *>(QStringLiteral("layerList"));
        auto *clipping = w.findChild<QToolButton *>(
            QStringLiteral("setSelectedClippingButton"));
        auto *alphaLock = w.findChild<QToolButton *>(
            QStringLiteral("setSelectedAlphaLockButton"));
        auto *masks = w.findChild<QToolButton *>(
            QStringLiteral("setSelectedMaskEnabledButton"));
        QVERIFY(list);
        QVERIFY(clipping);
        QVERIFY(alphaLock);
        QVERIFY(masks);

        const auto selectFolderAndLooseLayer = [list, groupId] {
            list->clearSelection();
            int folderRow = -1;
            int looseRow = -1;
            for (int row = 0; row < list->count(); ++row) {
                const QListWidgetItem *item = list->item(row);
                const int kind = item->data(Qt::UserRole).toInt();
                const int index = item->data(Qt::UserRole + 1).toInt();
                if (kind == 1 && item->data(Qt::UserRole + 1).toUInt() == groupId)
                    folderRow = row;
                if (kind == 0 && index == 3)
                    looseRow = row;
            }
            if (folderRow >= 0)
                list->item(folderRow)->setSelected(true);
            if (looseRow >= 0)
                list->item(looseRow)->setSelected(true);
            return folderRow >= 0 && looseRow >= 0;
        };
        const auto folderAndLooseStaySelected = [list, groupId] {
            bool folderSelected = false;
            bool looseSelected = false;
            for (int row = 0; row < list->count(); ++row) {
                const QListWidgetItem *item = list->item(row);
                if (!item->isSelected())
                    continue;
                const int kind = item->data(Qt::UserRole).toInt();
                const int index = item->data(Qt::UserRole + 1).toInt();
                folderSelected = folderSelected
                    || (kind == 1 && item->data(Qt::UserRole + 1).toUInt() == groupId);
                looseSelected = looseSelected || (kind == 0 && index == 3);
            }
            return folderSelected && looseSelected;
        };

        QVERIFY(selectFolderAndLooseLayer());
        const int originalHistory = w.document()->undoStack()->count();
        clipping->click();
        QCOMPARE(w.document()->undoStack()->count(), originalHistory + 1);
        QVERIFY(w.document()->layer(1).clipping);
        QVERIFY(w.document()->layer(2).clipping);
        QVERIFY(w.document()->layer(3).clipping);
        QVERIFY(!w.document()->layer(adjustmentIndex).clipping);
        QVERIFY(folderAndLooseStaySelected());

        // The same action toggles the whole selected set off when every target is on.
        QVERIFY(selectFolderAndLooseLayer());
        clipping->click();
        QCOMPARE(w.document()->undoStack()->count(), originalHistory + 2);
        QVERIFY(!w.document()->layer(1).clipping);
        QVERIFY(!w.document()->layer(2).clipping);
        QVERIFY(!w.document()->layer(3).clipping);

        QVERIFY(selectFolderAndLooseLayer());
        alphaLock->click();
        QCOMPARE(w.document()->undoStack()->count(), originalHistory + 3);
        QVERIFY(w.document()->layer(1).alphaLock);
        QVERIFY(w.document()->layer(2).alphaLock);
        QVERIFY(w.document()->layer(3).alphaLock);
        QVERIFY(!w.document()->layer(adjustmentIndex).alphaLock);
        QVERIFY(folderAndLooseStaySelected());

        QVERIFY(selectFolderAndLooseLayer());
        masks->click();
        QCOMPARE(w.document()->undoStack()->count(), originalHistory + 4);
        QVERIFY(!w.document()->layer(1).maskEnabled);
        QVERIFY(!w.document()->layer(3).maskEnabled);
        QVERIFY(w.document()->layer(2).mask.isNull());
        QVERIFY(folderAndLooseStaySelected());

        w.document()->undoStack()->undo();
        QVERIFY(w.document()->layer(1).maskEnabled);
        QVERIFY(w.document()->layer(3).maskEnabled);
        w.document()->undoStack()->undo();
        QVERIFY(!w.document()->layer(1).alphaLock);
        QVERIFY(!w.document()->layer(2).alphaLock);
        QVERIFY(!w.document()->layer(3).alphaLock);
        QVERIFY(!w.document()->layer(1).clipping);
        w.document()->undoStack()->undo();
        QVERIFY(w.document()->layer(1).clipping);
        QVERIFY(w.document()->layer(2).clipping);
        QVERIFY(w.document()->layer(3).clipping);
        w.document()->undoStack()->undo();
        QVERIFY(!w.document()->layer(1).clipping);
        QVERIFY(!w.document()->layer(2).clipping);
        QVERIFY(!w.document()->layer(3).clipping);
    }

    void layerPanelCanChooseAnIndependentClippingBase()
    {
        MainWindow w;
        w.document()->reset(QSize(24, 16), Qt::white);
        w.document()->addLayer();
        w.document()->setLayerClipping(w.document()->activeIndex(), true);
        const int clippedIndex = w.document()->activeIndex();
        const quint64 originalBaseId = w.document()->layer(clippedIndex - 1).id;
        QVERIFY(originalBaseId != 0);

        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.togglePanel(MainWindow::Panel::Layers);

        auto *list = w.findChild<QListWidget *>(QStringLiteral("layerList"));
        QVERIFY(list);
        auto *selector = w.findChild<QComboBox *>(
            QStringLiteral("layerClippingBaseCombo"));
        QVERIFY(selector);
        QVERIFY(selector->isEnabled());
        QCOMPARE(selector->count(), 2);

        const quint64 chosenBaseId = w.document()->layer(0).id;
        QVERIFY(chosenBaseId != 0);
        const int baseRow = selector->findData(
            QVariant::fromValue<qulonglong>(chosenBaseId));
        QVERIFY(baseRow >= 0);
        selector->setCurrentIndex(baseRow);

        QCOMPARE(w.document()->layer(clippedIndex).clippingBaseId, chosenBaseId);
        QCOMPARE(clippingBase(w.document()->layers(), clippedIndex), 0);
        QCOMPARE(selector->currentData().toULongLong(), chosenBaseId);

        QListWidgetItem *clippedItem = nullptr;
        for (int row = 0; row < list->count(); ++row) {
            QListWidgetItem *candidate = list->item(row);
            if (candidate->data(Qt::UserRole + 1).toInt() == clippedIndex) {
                clippedItem = candidate;
                break;
            }
        }
        QVERIFY(clippedItem);
        const QString layerInfo = clippedItem->data(Qt::UserRole + 31).toString();
        QVERIFY(layerInfo.contains(w.document()->layer(0).name));
        QVERIFY(clippedItem->toolTip().contains(w.document()->layer(0).name));

        // A relação também precisa ficar visível a partir da miniatura da
        // base, e não somente na linha da camada recortada.
        QListWidgetItem *baseItem = nullptr;
        const auto findBaseItem = [list, &baseItem] {
            baseItem = nullptr;
            for (int row = 0; row < list->count(); ++row) {
                QListWidgetItem *candidate = list->item(row);
                if (candidate->data(Qt::UserRole).toInt() == 0
                    && candidate->data(Qt::UserRole + 1).toInt() == 0) {
                    baseItem = candidate;
                    break;
                }
            }
        };
        findBaseItem();
        QVERIFY(baseItem);
        QStringList dependents = baseItem->data(Qt::UserRole + 5).toStringList();
        QCOMPARE(dependents.size(), 1);
        QCOMPARE(dependents.first(), w.document()->layer(clippedIndex).name);
        QVERIFY(baseItem->data(Qt::UserRole + 31).toString()
                    .contains(QStringLiteral("base de recorte (1)")));
        QVERIFY(baseItem->toolTip().contains(
            QStringLiteral("Base de recorte usada por 1 camada(s)")));
        QVERIFY(!baseItem->icon().isNull());

        // A mesma base pode atender várias camadas. A linha mantém um resumo
        // curto, enquanto a dica conserva os nomes completos dos dependentes.
        w.document()->addLayer();
        const int secondClippedIndex = w.document()->activeIndex();
        QVERIFY(secondClippedIndex > clippedIndex);
        QVERIFY(w.document()->setLayerClippingBase(secondClippedIndex, chosenBaseId));

        findBaseItem();
        QVERIFY(baseItem);
        dependents = baseItem->data(Qt::UserRole + 5).toStringList();
        QCOMPARE(dependents.size(), 2);
        QVERIFY(dependents.contains(w.document()->layer(clippedIndex).name));
        QVERIFY(dependents.contains(w.document()->layer(secondClippedIndex).name));
        const QString baseInfo = baseItem->data(Qt::UserRole + 31).toString();
        QVERIFY(baseInfo.contains(QStringLiteral("base de recorte (2)")));
        const QString baseTooltip = baseItem->toolTip();
        QVERIFY(baseTooltip.contains(w.document()->layer(clippedIndex).name));
        QVERIFY(baseTooltip.contains(w.document()->layer(secondClippedIndex).name));
    }

    void layerPanelTogglesEditingLockForSelectedItemsInOneUndoStep()
    {
        MainWindow w;
        w.document()->reset(QSize(20, 12), Qt::white);
        w.document()->addLayer();
        w.document()->addLayer();
        QVERIFY(w.document()->createGroup({1, 2}, QStringLiteral("Pasta protegida")));
        const quint32 groupId = w.document()->layer(1).groupId;

        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.togglePanel(MainWindow::Panel::Layers);
        auto *list = w.findChild<QListWidget *>(QStringLiteral("layerList"));
        auto *lock = w.findChild<QToolButton *>(QStringLiteral("setSelectedLockButton"));
        QVERIFY(list);
        QVERIFY(lock);

        const auto selectFolderAndLooseLayer = [list, groupId] {
            list->clearSelection();
            int folderRow = -1;
            int looseRow = -1;
            for (int row = 0; row < list->count(); ++row) {
                const QListWidgetItem *item = list->item(row);
                const int kind = item->data(Qt::UserRole).toInt();
                const int index = item->data(Qt::UserRole + 1).toInt();
                if (kind == 1 && item->data(Qt::UserRole + 1).toUInt() == groupId)
                    folderRow = row;
                if (kind == 0 && index == 3)
                    looseRow = row;
            }
            if (folderRow >= 0)
                list->item(folderRow)->setSelected(true);
            if (looseRow >= 0)
                list->item(looseRow)->setSelected(true);
            return folderRow >= 0 && looseRow >= 0;
        };
        const auto selectionWasRestored = [list, groupId] {
            bool folderSelected = false;
            bool looseSelected = false;
            for (int row = 0; row < list->count(); ++row) {
                const QListWidgetItem *item = list->item(row);
                if (!item->isSelected())
                    continue;
                const int kind = item->data(Qt::UserRole).toInt();
                const int index = item->data(Qt::UserRole + 1).toInt();
                folderSelected = folderSelected
                    || (kind == 1 && item->data(Qt::UserRole + 1).toUInt() == groupId);
                looseSelected = looseSelected || (kind == 0 && index == 3);
            }
            return folderSelected && looseSelected;
        };

        QVERIFY(selectFolderAndLooseLayer());
        const int beforeLock = w.document()->undoStack()->index();
        lock->click();
        QCOMPARE(w.document()->undoStack()->index(), beforeLock + 1);
        QVERIFY(w.document()->group(groupId)->locked);
        QVERIFY(!w.document()->layer(1).locked);
        QVERIFY(!w.document()->layer(2).locked);
        QVERIFY(w.document()->layer(3).locked);
        QVERIFY(selectionWasRestored());

        w.document()->undoStack()->undo();
        QVERIFY(!w.document()->group(groupId)->locked);
        QVERIFY(!w.document()->layer(3).locked);
        w.document()->undoStack()->redo();

        QVERIFY(selectFolderAndLooseLayer());
        const int beforeUnlock = w.document()->undoStack()->index();
        lock->click();
        QCOMPARE(w.document()->undoStack()->index(), beforeUnlock + 1);
        QVERIFY(!w.document()->group(groupId)->locked);
        QVERIFY(!w.document()->layer(3).locked);

        // Selecionar apenas um filho não remove o bloqueio herdado da pasta.
        w.document()->setGroupLocked(groupId, true);
        list->clearSelection();
        bool childSelected = false;
        for (int row = 0; row < list->count(); ++row) {
            QListWidgetItem *item = list->item(row);
            if (item->data(Qt::UserRole).toInt() == 0
                && item->data(Qt::UserRole + 1).toInt() == 1) {
                item->setSelected(true);
                childSelected = true;
                break;
            }
        }
        QVERIFY(childSelected);
        const int beforeInheritedLockAttempt = w.document()->undoStack()->index();
        lock->click();
        QCOMPARE(w.document()->undoStack()->index(), beforeInheritedLockAttempt);
        QVERIFY(w.document()->group(groupId)->locked);
        QVERIFY(!w.document()->layer(1).locked);
    }

    void layerPanelMovesSelectedItemsToTopAndBaseKeepingSelection()
    {
        MainWindow w;
        w.document()->reset(QSize(20, 12), Qt::white);
        // reset() já cria "Fundo" e "Camada 1".
        w.document()->addLayer();
        w.document()->addLayer();
        w.document()->addLayer();
        QVERIFY(w.document()->createGroup({1, 2}, QStringLiteral("Pasta de ordem")));
        const quint32 groupId = w.document()->layer(1).groupId;

        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.togglePanel(MainWindow::Panel::Layers);
        auto *list = w.findChild<QListWidget *>(QStringLiteral("layerList"));
        auto *toTop = w.findChild<QToolButton *>(
            QStringLiteral("moveSelectedItemsToTopButton"));
        auto *toBottom = w.findChild<QToolButton *>(
            QStringLiteral("moveSelectedItemsToBottomButton"));
        QVERIFY(list);
        QVERIFY(toTop);
        QVERIFY(toBottom);

        const auto findRows = [list, groupId](int looseIndex, int *folderRow, int *looseRow) {
            *folderRow = -1;
            *looseRow = -1;
            for (int row = 0; row < list->count(); ++row) {
                const QListWidgetItem *item = list->item(row);
                const int kind = item->data(Qt::UserRole).toInt();
                const int index = item->data(Qt::UserRole + 1).toInt();
                if (kind == 1 && item->data(Qt::UserRole + 1).toUInt() == groupId)
                    *folderRow = row;
                if (kind == 0 && index == looseIndex)
                    *looseRow = row;
            }
            return *folderRow >= 0 && *looseRow >= 0;
        };
        const auto selectRows = [list, &findRows](int looseIndex) {
            list->clearSelection();
            int folderRow = -1;
            int looseRow = -1;
            if (!findRows(looseIndex, &folderRow, &looseRow))
                return false;
            list->item(folderRow)->setSelected(true);
            list->item(looseRow)->setSelected(true);
            return true;
        };
        const auto hasSelection = [list, groupId](int looseIndex) {
            bool folderSelected = false;
            bool looseSelected = false;
            for (int row = 0; row < list->count(); ++row) {
                const QListWidgetItem *item = list->item(row);
                if (!item->isSelected())
                    continue;
                const int kind = item->data(Qt::UserRole).toInt();
                const int index = item->data(Qt::UserRole + 1).toInt();
                folderSelected = folderSelected
                    || (kind == 1 && item->data(Qt::UserRole + 1).toUInt() == groupId);
                looseSelected = looseSelected || (kind == 0 && index == looseIndex);
            }
            return folderSelected && looseSelected;
        };

        QVERIFY(selectRows(3));
        const int originalHistory = w.document()->undoStack()->count();
        toTop->click();
        QCOMPARE(w.document()->undoStack()->count(), originalHistory + 1);
        QCOMPARE(w.document()->layer(1).name, QStringLiteral("Camada 4"));
        QCOMPARE(w.document()->layer(2).groupId, groupId);
        QCOMPARE(w.document()->layer(3).groupId, groupId);
        QCOMPARE(w.document()->layer(4).name, QStringLiteral("Camada 3"));
        QVERIFY(hasSelection(4));

        w.document()->undoStack()->undo();
        QCOMPARE(w.document()->layer(1).groupId, groupId);
        QCOMPARE(w.document()->layer(2).groupId, groupId);
        QCOMPARE(w.document()->layer(3).name, QStringLiteral("Camada 3"));
        QCOMPARE(w.document()->layer(4).name, QStringLiteral("Camada 4"));

        QVERIFY(selectRows(4));
        const int beforeBottom = w.document()->undoStack()->index();
        toBottom->click();
        QCOMPARE(w.document()->undoStack()->index(), beforeBottom + 1);
        QCOMPARE(w.document()->layer(0).name, QStringLiteral("Fundo"));
        QCOMPARE(w.document()->layer(1).groupId, groupId);
        QCOMPARE(w.document()->layer(2).groupId, groupId);
        QCOMPARE(w.document()->layer(3).name, QStringLiteral("Camada 4"));
        QCOMPARE(w.document()->layer(4).name, QStringLiteral("Camada 3"));
        QVERIFY(hasSelection(3));

        w.document()->undoStack()->undo();
        QCOMPARE(w.document()->layer(3).name, QStringLiteral("Camada 3"));
        QCOMPARE(w.document()->layer(4).name, QStringLiteral("Camada 4"));
        w.document()->undoStack()->redo();
        QCOMPARE(w.document()->layer(3).name, QStringLiteral("Camada 4"));
        QCOMPARE(w.document()->layer(4).name, QStringLiteral("Camada 3"));
    }

    void layerPanelMovesSelectedLayerOneStepAcrossWholeFolder()
    {
        MainWindow w;
        w.document()->reset(QSize(20, 12), Qt::white);
        // A camada de desenho inicial faz parte das seis camadas úteis do teste.
        for (int i = 0; i < 5; ++i)
            w.document()->addLayer();
        QVERIFY(w.document()->createGroup({1, 2}, QStringLiteral("Pasta inferior")));
        const quint32 lowerGroup = w.document()->layer(1).groupId;
        QVERIFY(w.document()->createGroup({4, 5}, QStringLiteral("Pasta superior")));
        const quint32 upperGroup = w.document()->layer(4).groupId;

        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.togglePanel(MainWindow::Panel::Layers);
        auto *list = w.findChild<QListWidget *>(QStringLiteral("layerList"));
        auto *up = w.findChild<QToolButton *>(
            QStringLiteral("moveSelectedItemsUpButton"));
        auto *down = w.findChild<QToolButton *>(
            QStringLiteral("moveSelectedItemsDownButton"));
        QVERIFY(list);
        QVERIFY(up);
        QVERIFY(down);

        const auto selectLayer = [list, &w](int index) {
            list->clearSelection();
            // Alterar a camada ativa reconstrói a lista de forma síncrona;
            // só procure o QListWidgetItem depois dessa atualização.
            w.document()->setActiveIndex(index);
            for (int row = 0; row < list->count(); ++row) {
                QListWidgetItem *item = list->item(row);
                if (item->data(Qt::UserRole).toInt() == 0
                    && item->data(Qt::UserRole + 1).toInt() == index) {
                    item->setSelected(true);
                    return true;
                }
            }
            return false;
        };
        const auto selectedLayerIndex = [list] {
            for (int row = 0; row < list->count(); ++row) {
                const QListWidgetItem *item = list->item(row);
                if (item->isSelected() && item->data(Qt::UserRole).toInt() == 0)
                    return item->data(Qt::UserRole + 1).toInt();
            }
            return -1;
        };

        QVERIFY(selectLayer(3));
        const int beforeUp = w.document()->undoStack()->index();
        up->click();
        QCOMPARE(w.document()->undoStack()->index(), beforeUp + 1);
        QCOMPARE(w.document()->layer(3).groupId, upperGroup);
        QCOMPARE(w.document()->layer(4).groupId, upperGroup);
        QCOMPARE(w.document()->layer(5).name, QStringLiteral("Camada 3"));
        QCOMPARE(selectedLayerIndex(), 5);

        const int beforeDown = w.document()->undoStack()->index();
        down->click();
        QCOMPARE(w.document()->undoStack()->index(), beforeDown + 1);
        QCOMPARE(w.document()->layer(3).name, QStringLiteral("Camada 3"));
        QCOMPARE(w.document()->layer(4).groupId, upperGroup);
        QCOMPARE(w.document()->layer(5).groupId, upperGroup);
        QCOMPARE(selectedLayerIndex(), 3);

        w.document()->undoStack()->undo();
        w.document()->undoStack()->undo();
        QCOMPARE(w.document()->layer(3).name, QStringLiteral("Camada 3"));
        QCOMPARE(w.document()->layer(4).groupId, upperGroup);
        QCOMPARE(w.document()->layer(5).groupId, upperGroup);
        QCOMPARE(w.document()->layer(1).groupId, lowerGroup);
        QCOMPARE(w.document()->layer(2).groupId, lowerGroup);
    }

    void layerPanelDuplicatesSelectedFoldersAndLayersInOneUndoStep()
    {
        MainWindow w;
        w.document()->reset(QSize(20, 12), Qt::white);
        w.document()->addLayer();
        w.document()->addLayer();
        QVERIFY(w.document()->createGroup({1, 2}, QStringLiteral("Pasta UI")));
        const quint32 groupId = w.document()->layer(1).groupId;

        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.togglePanel(MainWindow::Panel::Layers);
        auto *list = w.findChild<QListWidget *>(QStringLiteral("layerList"));
        auto *duplicate = w.findChild<QToolButton *>(
            QStringLiteral("duplicateSelectedItemsButton"));
        QVERIFY(list);
        QVERIFY(duplicate);

        int standaloneRow = -1;
        int groupRow = -1;
        for (int row = 0; row < list->count(); ++row) {
            const QListWidgetItem *item = list->item(row);
            const int kind = item->data(Qt::UserRole).toInt();
            const quint32 data = item->data(Qt::UserRole + 1).toUInt();
            if (kind == 0 && data == 3)
                standaloneRow = row;
            if (kind == 1 && data == groupId)
                groupRow = row;
        }
        QVERIFY(standaloneRow >= 0);
        QVERIFY(groupRow >= 0);
        list->item(standaloneRow)->setSelected(true);
        list->item(groupRow)->setSelected(true);

        const int undoCount = w.document()->undoStack()->count();
        duplicate->click();
        QCOMPARE(w.document()->undoStack()->count(), undoCount + 1);
        QCOMPARE(w.document()->layerCount(), 7);
        QCOMPARE(w.document()->groups().size(), 2);

        quint32 copiedGroupId = 0;
        for (const LayerGroup &group : w.document()->groups()) {
            if (group.id != groupId)
                copiedGroupId = group.id;
        }
        QVERIFY(copiedGroupId != 0);
        QCOMPARE(w.document()->layer(1).groupId, groupId);
        QCOMPARE(w.document()->layer(2).groupId, groupId);
        QCOMPARE(w.document()->layer(3).groupId, copiedGroupId);
        QCOMPARE(w.document()->layer(4).groupId, copiedGroupId);
        QCOMPARE(w.document()->layer(6).name, QStringLiteral("Camada 3 (cópia)"));

        w.document()->undoStack()->undo();
        QCOMPARE(w.document()->layerCount(), 4);
        QCOMPARE(w.document()->groups().size(), 1);
        w.document()->undoStack()->redo();
        QCOMPARE(w.document()->layerCount(), 7);
        QCOMPARE(w.document()->groups().size(), 2);
    }

    void layerPanelMovesMultipleSelectedBlocksInOneUndoStep()
    {
        MainWindow w;
        w.document()->reset(QSize(20, 12), Qt::white);
        w.document()->addLayer();
        w.document()->addLayer();
        w.document()->addLayer();
        QVERIFY(w.document()->createGroup({1, 2}, QStringLiteral("Pasta UI")));
        const quint32 groupId = w.document()->layer(1).groupId;

        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.togglePanel(MainWindow::Panel::Layers);
        auto *list = w.findChild<QListWidget *>(QStringLiteral("layerList"));
        auto *panel = w.findChild<LayerPanel *>(QStringLiteral("layerPanel"));
        QVERIFY(list);
        QVERIFY(panel);

        int movingLayerRow = -1;
        int groupRow = -1;
        int targetLayerRow = -1;
        for (int row = 0; row < list->count(); ++row) {
            const QListWidgetItem *item = list->item(row);
            const int kind = item->data(Qt::UserRole).toInt();
            const int data = item->data(Qt::UserRole + 1).toInt();
            if (kind == 0 && data == 4)
                movingLayerRow = row;
            if (kind == 0 && data == 3)
                targetLayerRow = row;
            if (kind == 1 && item->data(Qt::UserRole + 1).toUInt() == groupId)
                groupRow = row;
        }
        QVERIFY(movingLayerRow >= 0);
        QVERIFY(groupRow >= 0);
        QVERIFY(targetLayerRow >= 0);

        const int undoCount = w.document()->undoStack()->count();
        panel->reorderItems(QList<int>{groupRow, movingLayerRow}, targetLayerRow, false);
        QCOMPARE(w.document()->undoStack()->count(), undoCount + 1);
        QCOMPARE(w.document()->layerCount(), 5);
        QCOMPARE(w.document()->layer(1).name, QStringLiteral("Camada 3"));
        QCOMPARE(w.document()->layer(2).groupId, groupId);
        QCOMPARE(w.document()->layer(3).groupId, groupId);
        QCOMPARE(w.document()->layer(4).name, QStringLiteral("Camada 4"));
        bool selectedFolder = false;
        bool selectedLooseLayer = false;
        for (int row = 0; row < list->count(); ++row) {
            const QListWidgetItem *item = list->item(row);
            if (!item->isSelected())
                continue;
            if (item->data(Qt::UserRole).toInt() == 1
                && item->data(Qt::UserRole + 1).toUInt() == groupId) {
                selectedFolder = true;
            }
            if (item->data(Qt::UserRole).toInt() == 0
                && item->data(Qt::UserRole + 1).toInt() == 4) {
                selectedLooseLayer = true;
            }
        }
        QVERIFY(selectedFolder);
        QVERIFY(selectedLooseLayer);

        w.document()->undoStack()->undo();
        QCOMPARE(w.document()->layer(1).groupId, groupId);
        QCOMPARE(w.document()->layer(2).groupId, groupId);
        QCOMPARE(w.document()->layer(3).name, QStringLiteral("Camada 3"));
        QCOMPARE(w.document()->layer(4).name, QStringLiteral("Camada 4"));

        w.document()->undoStack()->redo();
        QCOMPARE(w.document()->layer(1).name, QStringLiteral("Camada 3"));
        QCOMPARE(w.document()->layer(2).groupId, groupId);
        QCOMPARE(w.document()->layer(3).groupId, groupId);
        QCOMPARE(w.document()->layer(4).name, QStringLiteral("Camada 4"));
    }

    void layerPanelDragDropReordersLayersAndWholeFolders()
    {
        MainWindow w;
        w.document()->reset(QSize(20, 12), Qt::white);
        w.document()->addLayer();
        w.document()->addLayer();
        QVERIFY(w.document()->createGroup({1, 2}, QStringLiteral("Pasta UI")));
        const quint32 groupId = w.document()->layer(1).groupId;

        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.togglePanel(MainWindow::Panel::Layers);
        auto *list = w.findChild<QListWidget *>(QStringLiteral("layerList"));
        auto *panel = w.findChild<LayerPanel *>(QStringLiteral("layerPanel"));
        QVERIFY(list);
        QVERIFY(panel);
        QCOMPARE(list->count(), 5);

        int sourceRow = -1;
        int groupRow = -1;
        for (int row = 0; row < list->count(); ++row) {
            const QListWidgetItem *item = list->item(row);
            const int kind = item->data(Qt::UserRole).toInt();
            const quint32 data = item->data(Qt::UserRole + 1).toUInt();
            if (kind == 0 && data == 3)
                sourceRow = row;
            if (kind == 1 && data == groupId)
                groupRow = row;
        }
        QVERIFY(sourceRow >= 0);
        QVERIFY(groupRow >= 0);
        QVERIFY(list->item(sourceRow)->flags().testFlag(Qt::ItemIsDragEnabled));
        QVERIFY(list->item(groupRow)->flags().testFlag(Qt::ItemIsDragEnabled));
        QVERIFY(!list->item(groupRow + 1)->flags().testFlag(Qt::ItemIsDragEnabled));

        const int undoCount = w.document()->undoStack()->count();
        panel->reorderItems(sourceRow, groupRow, true);
        QCOMPARE(w.document()->undoStack()->count(), undoCount + 1);
        QCOMPARE(list->count(), 5);

        int reorderedGroupRow = -1;
        int movedLayerRow = -1;
        for (int row = 0; row < list->count(); ++row) {
            const QListWidgetItem *item = list->item(row);
            const int kind = item->data(Qt::UserRole).toInt();
            const quint32 data = item->data(Qt::UserRole + 1).toUInt();
            if (kind == 1 && data == groupId)
                reorderedGroupRow = row;
            if (kind == 0 && data == 1)
                movedLayerRow = row;
        }
        QVERIFY(reorderedGroupRow >= 0);
        QVERIFY(movedLayerRow > reorderedGroupRow + 2);
        QCOMPARE(w.document()->layer(2).groupId, groupId);
        QCOMPARE(w.document()->layer(3).groupId, groupId);

        // O cabeçalho move a pasta como um bloco para outra posição.
        panel->reorderItems(reorderedGroupRow, list->count() - 1, false);
        QCOMPARE(w.document()->layer(1).groupId, groupId);
        QCOMPARE(w.document()->layer(2).groupId, groupId);
        QCOMPARE(w.document()->layer(3).name, QStringLiteral("Camada 3"));
        w.document()->undoStack()->undo();

        w.document()->undoStack()->undo();
        QCOMPARE(w.document()->layer(3).name, QStringLiteral("Camada 3"));
        QCOMPARE(w.document()->layer(1).groupId, groupId);
        QCOMPARE(w.document()->layer(2).groupId, groupId);
        w.document()->undoStack()->redo();
        QCOMPARE(w.document()->layer(1).name, QStringLiteral("Camada 3"));
        QCOMPARE(w.document()->layer(2).groupId, groupId);
        QCOMPARE(w.document()->layer(3).groupId, groupId);
    }

    void referencePanelControlsPicksColorsAndFlips()
    {
        MainWindow w;
        w.document()->reset(QSize(200, 150), Qt::white);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        QImage reference(40, 20, QImage::Format_ARGB32_Premultiplied);
        reference.fill(Qt::red);
        for (int y = 0; y < 20; ++y)
            for (int x = 20; x < 40; ++x)
                reference.setPixelColor(x, y, Qt::blue);
        QApplication::clipboard()->setImage(reference);
        w.findChild<QAction *>(QStringLiteral("pasteReferenceAction"))->trigger();
        auto *panel = w.findChild<QDialog *>(QStringLiteral("referencePanel"));
        QVERIFY(panel && panel->isVisible());
        QVERIFY(w.canvas()->hasReferenceImage());

        auto *opacity = panel->findChild<QSlider *>(QStringLiteral("referenceOpacitySlider"));
        auto *scale = panel->findChild<QSlider *>(QStringLiteral("referenceScaleSlider"));
        opacity->setValue(30);
        scale->setValue(150);
        QCOMPARE(w.canvas()->referenceOpacity(), 0.30);
        QCOMPARE(w.canvas()->referenceScale(), 1.5);
        panel->findChild<QCheckBox *>(QStringLiteral("referenceVisibleCheck"))->setChecked(false);
        QVERIFY(!w.canvas()->referenceVisible());

        panel->findChild<QPushButton *>(QStringLiteral("referenceFlipButton"))->click();
        QCOMPARE(w.canvas()->referenceImage().pixelColor(2, 5), QColor(Qt::blue));

        // Clicar na miniatura pega a cor da referência.
        auto *thumb = panel->findChild<QLabel *>(QStringLiteral("referenceThumbnail"));
        QSignalSpy picked(panel, SIGNAL(colorPicked(QColor)));
        QTest::mouseClick(thumb, Qt::LeftButton, Qt::NoModifier,
                          QPoint(thumb->width() / 2 + 40, thumb->height() / 2));
        QTRY_VERIFY(picked.count() >= 1);
        QCOMPARE(picked.first().first().value<QColor>(), QColor(Qt::red)); // lado direito, após espelhar

        auto *pickedHex = panel->findChild<QLabel *>(
            QStringLiteral("referencePickedColorHex"));
        auto *pickedRgb = panel->findChild<QLabel *>(
            QStringLiteral("referencePickedColorRgb"));
        auto *copyHex = panel->findChild<QPushButton *>(
            QStringLiteral("referenceCopyColorButton"));
        auto *copyRgb = panel->findChild<QPushButton *>(
            QStringLiteral("referenceCopyRgbButton"));
        QVERIFY(pickedHex && pickedRgb && copyHex && copyRgb);
        QCOMPARE(pickedHex->text(), QStringLiteral("#ff0000"));
        QCOMPARE(pickedRgb->text(), QStringLiteral("RGB: 255, 0, 0"));
        QVERIFY(copyHex->isEnabled());
        QVERIFY(copyRgb->isEnabled());
        copyHex->click();
        QCOMPARE(QApplication::clipboard()->text(), QStringLiteral("#ff0000"));
        copyRgb->click();
        QCOMPARE(QApplication::clipboard()->text(), QStringLiteral("255, 0, 0"));

        panel->findChild<QPushButton *>(QStringLiteral("referenceRemoveButton"))->click();
        QVERIFY(!w.canvas()->hasReferenceImage());
        QVERIFY(!w.findChild<QAction *>(QStringLiteral("toggleReferenceVisibilityAction"))->isEnabled());
    }

    void referencePanelNumericTransformControlsStaySynchronized()
    {
        MainWindow w;
        w.document()->reset(QSize(200, 150), Qt::white);
        QImage reference(40, 20, QImage::Format_ARGB32_Premultiplied);
        reference.fill(Qt::green);
        QVERIFY(w.canvas()->setReferenceImage(reference));
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.showReferencePanel();

        auto *panel = w.findChild<ReferencePanel *>(
            QStringLiteral("referencePanel"));
        QVERIFY(panel);
        auto *x = panel->findChild<QDoubleSpinBox *>(
            QStringLiteral("referencePositionXSpin"));
        auto *y = panel->findChild<QDoubleSpinBox *>(
            QStringLiteral("referencePositionYSpin"));
        auto *scale = panel->findChild<QDoubleSpinBox *>(
            QStringLiteral("referenceScaleSpin"));
        auto *scaleSlider = panel->findChild<QSlider *>(
            QStringLiteral("referenceScaleSlider"));
        QVERIFY(x && y && scale && scaleSlider);

        x->setValue(12.5);
        y->setValue(-8.0);
        QCOMPARE(w.canvas()->referencePosition(), QPointF(12.5, -8.0));

        scale->setValue(225.0);
        QCOMPARE(w.canvas()->referenceScale(), qreal(2.25));
        QCOMPARE(scaleSlider->value(), 225);

        scaleSlider->setValue(175);
        QCOMPARE(w.canvas()->referenceScale(), qreal(1.75));
        QCOMPARE(scale->value(), qreal(175.0));

        w.canvas()->setReferencePosition(QPointF(42.5, 17.5));
        QCOMPARE(x->value(), qreal(42.5));
        QCOMPARE(y->value(), qreal(17.5));

        w.canvas()->centerReferenceImage();
        QCOMPARE(x->value(), qreal(65.0));
        QCOMPARE(y->value(), qreal(57.5));
    }

    void referencePanelSupportsFreeAngleRotation()
    {
        MainWindow w;
        w.document()->reset(QSize(200, 150), Qt::white);
        QImage reference(40, 20, QImage::Format_ARGB32_Premultiplied);
        reference.fill(Qt::red);
        QVERIFY(w.canvas()->setReferenceImage(reference));
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.showReferencePanel();

        auto *panel = w.findChild<ReferencePanel *>(
            QStringLiteral("referencePanel"));
        QVERIFY(panel);
        auto *x = panel->findChild<QDoubleSpinBox *>(
            QStringLiteral("referencePositionXSpin"));
        auto *y = panel->findChild<QDoubleSpinBox *>(
            QStringLiteral("referencePositionYSpin"));
        auto *scale = panel->findChild<QDoubleSpinBox *>(
            QStringLiteral("referenceScaleSpin"));
        auto *angle = panel->findChild<QDoubleSpinBox *>(
            QStringLiteral("referenceRotationAngleSpin"));
        auto *apply = panel->findChild<QPushButton *>(
            QStringLiteral("referenceRotateAngleButton"));
        QVERIFY(x && y && scale && angle && apply);

        x->setValue(30.0);
        y->setValue(40.0);
        scale->setValue(150.0);
        w.canvas()->setReferenceOpacity(0.3);
        const QPointF previousCenter = w.canvas()->referenceBounds().center();

        angle->setValue(45.0);
        apply->click();

        QVERIFY(w.canvas()->referenceImage().size() != QSize(40, 20));
        QVERIFY(qAbs(w.canvas()->referenceBounds().center().x()
                     - previousCenter.x()) < 0.001);
        QVERIFY(qAbs(w.canvas()->referenceBounds().center().y()
                     - previousCenter.y()) < 0.001);
        QCOMPARE(w.canvas()->referenceScale(), qreal(1.5));
        QCOMPARE(w.canvas()->referenceOpacity(), qreal(0.3));

        panel->findChild<QPushButton *>(
            QStringLiteral("referenceResetButton"))->click();
        QCOMPARE(w.canvas()->referenceImage().size(), QSize(40, 20));
    }

    void referencePanelSupportsMultipleImagesAndCanvasMode()
    {
        MainWindow w;
        w.document()->reset(QSize(40, 30), Qt::white);
        QImage first(10, 10, QImage::Format_ARGB32_Premultiplied);
        first.fill(Qt::red);
        QVERIFY(w.canvas()->setReferenceImage(first));
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.showReferencePanel();

        auto *panel = w.findChild<ReferencePanel *>(
            QStringLiteral("referencePanel"));
        QVERIFY(panel);
        QCOMPARE(panel->referenceCount(), 1);
        QCOMPARE(panel->currentReferenceIndex(), 0);

        QImage second(12, 8, QImage::Format_ARGB32_Premultiplied);
        second.fill(Qt::blue);
        QString error;
        QVERIFY2(panel->addReferenceImage(second, QStringLiteral("Azul"), &error),
                 qPrintable(error));
        QCOMPARE(panel->referenceCount(), 2);
        QCOMPARE(panel->currentReferenceIndex(), 1);
        QCOMPARE(w.canvas()->referenceImage().pixelColor(2, 2), QColor(Qt::blue));

        w.canvas()->setReferenceOpacity(0.3);
        w.canvas()->setReferenceScale(1.5);
        w.canvas()->setReferencePosition(QPointF(7, 8));
        panel->findChild<QPushButton *>(
            QStringLiteral("referencePreviousButton"))->click();
        QCOMPARE(panel->currentReferenceIndex(), 0);
        QCOMPARE(w.canvas()->referenceImage().pixelColor(2, 2), QColor(Qt::red));
        w.canvas()->setReferenceOpacity(0.7);
        w.canvas()->setReferenceScale(2.0);
        w.canvas()->setReferencePosition(QPointF(3, 4));

        panel->findChild<QPushButton *>(
            QStringLiteral("referenceNextButton"))->click();
        QCOMPARE(w.canvas()->referenceImage().pixelColor(2, 2), QColor(Qt::blue));
        QCOMPARE(w.canvas()->referenceOpacity(), qreal(0.3));
        QCOMPARE(w.canvas()->referenceScale(), qreal(1.5));
        QCOMPARE(w.canvas()->referencePosition(), QPointF(7, 8));

        panel->findChild<QPushButton *>(
            QStringLiteral("referenceResetButton"))->click();
        QCOMPARE(w.canvas()->referenceScale(), qreal(1.0));
        QCOMPARE(w.canvas()->referencePosition(), QPointF(14, 11));

        QSignalSpy picked(panel, SIGNAL(colorPicked(QColor)));
        panel->findChild<QPushButton *>(
            QStringLiteral("referenceModeButton"))->click();
        QVERIFY(panel->isCanvasMode());
        auto *thumbnail = panel->findChild<QLabel *>(
            QStringLiteral("referenceThumbnail"));
        QVERIFY(thumbnail);
        QCOMPARE(thumbnail->property("referencePreviewSource").toString(),
                 QStringLiteral("canvas"));
        QTest::mouseClick(thumbnail, Qt::LeftButton, Qt::NoModifier,
                          QPoint(thumbnail->width() / 2, thumbnail->height() / 2));
        QTRY_VERIFY(picked.count() >= 1);
        QCOMPARE(picked.last().first().value<QColor>(), QColor(Qt::white));

        panel->findChild<QPushButton *>(
            QStringLiteral("referenceModeButton"))->click();
        QVERIFY(!panel->isCanvasMode());
        panel->findChild<QPushButton *>(
            QStringLiteral("referenceRemoveButton"))->click();
        QCOMPARE(panel->referenceCount(), 1);
        QCOMPARE(w.canvas()->referenceImage().pixelColor(2, 2), QColor(Qt::red));
    }

    void referencePanelFlipsReferenceVertically()
    {
        MainWindow window;
        window.document()->reset(QSize(40, 40), Qt::white);

        QImage reference(12, 20, QImage::Format_ARGB32_Premultiplied);
        reference.fill(Qt::red);
        for (int y = 10; y < reference.height(); ++y) {
            for (int x = 0; x < reference.width(); ++x)
                reference.setPixelColor(x, y, Qt::blue);
        }
        QVERIFY(window.canvas()->setReferenceImage(reference));
        window.canvas()->setReferenceOpacity(0.42);
        window.canvas()->setReferenceScale(1.6);
        window.canvas()->setReferencePosition(QPointF(3, 7));

        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        window.showReferencePanel();

        auto *panel = window.findChild<ReferencePanel *>(
            QStringLiteral("referencePanel"));
        QVERIFY(panel);
        auto *flipVertical = panel->findChild<QPushButton *>(
            QStringLiteral("referenceFlipVerticalButton"));
        QVERIFY(flipVertical && flipVertical->isEnabled());

        const QPointF centerBefore = window.canvas()->referenceBounds().center();
        flipVertical->click();

        QCOMPARE(window.canvas()->referenceImage().pixelColor(4, 2), QColor(Qt::blue));
        QCOMPARE(window.canvas()->referenceImage().pixelColor(4, 17), QColor(Qt::red));
        QCOMPARE(window.canvas()->referenceOpacity(), qreal(0.42));
        QCOMPARE(window.canvas()->referenceScale(), qreal(1.6));
        QCOMPARE(window.canvas()->referenceBounds().center(), centerBefore);

        // Espelhamento vertical não deve substituir nem corromper a imagem original.
        panel->findChild<QPushButton *>(
            QStringLiteral("referenceResetButton"))->click();
        QCOMPARE(window.canvas()->referenceImage().pixelColor(4, 2), QColor(Qt::red));
        QCOMPARE(window.canvas()->referenceImage().pixelColor(4, 17), QColor(Qt::blue));
    }

    void referenceThumbnailStripSelectsReferencesDirectly()
    {
        MainWindow window;
        window.document()->reset(QSize(60, 40), Qt::white);

        QImage first(16, 12, QImage::Format_ARGB32_Premultiplied);
        first.fill(Qt::red);
        QVERIFY(window.canvas()->setReferenceImage(first));

        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        window.showReferencePanel();

        auto *panel = window.findChild<ReferencePanel *>(
            QStringLiteral("referencePanel"));
        QVERIFY(panel);
        QImage second(18, 10, QImage::Format_ARGB32_Premultiplied);
        second.fill(Qt::green);
        QImage third(12, 18, QImage::Format_ARGB32_Premultiplied);
        third.fill(Qt::blue);
        QString error;
        QVERIFY2(panel->addReferenceImage(second, QStringLiteral("Verde"), &error),
                 qPrintable(error));
        QVERIFY2(panel->addReferenceImage(third, QStringLiteral("Azul"), &error),
                 qPrintable(error));

        auto *strip = panel->findChild<QListWidget *>(
            QStringLiteral("referenceThumbnailStrip"));
        QVERIFY(strip);
        QCOMPARE(strip->count(), 3);
        QVERIFY(!strip->item(0)->icon().isNull());
        QVERIFY(!strip->item(1)->icon().isNull());
        QVERIFY(!strip->item(2)->icon().isNull());
        QCOMPARE(strip->item(1)->text(), QStringLiteral("Verde"));
        QCOMPARE(strip->currentRow(), 2);

        strip->setCurrentRow(0);
        QCOMPARE(panel->currentReferenceIndex(), 0);
        QCOMPARE(window.canvas()->referenceImage().pixelColor(2, 2), QColor(Qt::red));

        window.canvas()->setReferenceOpacity(0.37);
        window.canvas()->setReferenceScale(1.7);
        window.canvas()->setReferencePosition(QPointF(4, 6));
        strip->setCurrentRow(1);
        QCOMPARE(panel->currentReferenceIndex(), 1);
        QCOMPARE(window.canvas()->referenceImage().pixelColor(2, 2), QColor(Qt::green));

        strip->setCurrentRow(2);
        QCOMPARE(panel->currentReferenceIndex(), 2);
        QCOMPARE(window.canvas()->referenceImage().pixelColor(2, 2), QColor(Qt::blue));

        panel->findChild<QPushButton *>(
            QStringLiteral("referenceModeButton"))->click();
        QVERIFY(panel->isCanvasMode());
        strip->setCurrentRow(1);
        QVERIFY(!panel->isCanvasMode());
        QCOMPARE(panel->currentReferenceIndex(), 1);
        QCOMPARE(window.canvas()->referenceImage().pixelColor(2, 2), QColor(Qt::green));

        // Cada referência conserva seus próprios ajustes de transformação.
        QCOMPARE(window.canvas()->referenceOpacity(), qreal(0.5));
        QCOMPARE(window.canvas()->referenceScale(), qreal(1.0));
        QCOMPARE(window.canvas()->referencePosition(), QPointF(21, 15));

        // Ao voltar à primeira imagem, seus ajustes personalizados são restaurados.
        strip->setCurrentRow(0);
        QCOMPARE(panel->currentReferenceIndex(), 0);
        QCOMPARE(window.canvas()->referenceOpacity(), qreal(0.37));
        QCOMPARE(window.canvas()->referenceScale(), qreal(1.7));
        QCOMPARE(window.canvas()->referencePosition(), QPointF(4, 6));
        QVERIFY(panel->removeCurrentReference());
        QCOMPARE(panel->referenceCount(), 2);
        QCOMPARE(strip->count(), 2);
        QCOMPARE(panel->currentReferenceIndex(), 0);
        QCOMPARE(strip->currentRow(), 0);
        QCOMPARE(window.canvas()->referenceImage().pixelColor(2, 2), QColor(Qt::green));
    }

    void referencePanelRotatesImagesAndRestoresOriginalOrientation()
    {
        MainWindow window;
        window.document()->reset(QSize(80, 60), Qt::white);

        QImage reference(40, 20, QImage::Format_ARGB32_Premultiplied);
        reference.fill(Qt::red);
        for (int y = 0; y < reference.height(); ++y) {
            for (int x = 20; x < reference.width(); ++x)
                reference.setPixelColor(x, y, Qt::blue);
        }
        QVERIFY(window.canvas()->setReferenceImage(reference));
        window.canvas()->setReferencePosition(QPointF(13, 17));
        window.canvas()->setReferenceScale(1.5);
        window.canvas()->setReferenceOpacity(0.3);

        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        window.showReferencePanel();

        auto *panel = window.findChild<ReferencePanel *>(
            QStringLiteral("referencePanel"));
        QVERIFY(panel);
        auto *rotateRight = panel->findChild<QPushButton *>(
            QStringLiteral("referenceRotateRightButton"));
        auto *rotateLeft = panel->findChild<QPushButton *>(
            QStringLiteral("referenceRotateLeftButton"));
        QVERIFY(rotateRight && rotateRight->isEnabled());
        QVERIFY(rotateLeft && rotateLeft->isEnabled());

        const QPointF originalCenter = window.canvas()->referenceBounds().center();
        rotateRight->click();
        QCOMPARE(window.canvas()->referenceImage().size(), QSize(20, 40));
        QCOMPARE(window.canvas()->referenceScale(), 1.5);
        QCOMPARE(window.canvas()->referenceOpacity(), 0.3);
        QVERIFY(QLineF(originalCenter,
                       window.canvas()->referenceBounds().center()).length() < 0.01);

        rotateLeft->click();
        QCOMPARE(window.canvas()->referenceImage().size(), QSize(40, 20));
        QVERIFY(QLineF(originalCenter,
                       window.canvas()->referenceBounds().center()).length() < 0.01);

        panel->findChild<QPushButton *>(
            QStringLiteral("referenceResetButton"))->click();
        QCOMPARE(window.canvas()->referenceImage().size(), QSize(40, 20));
        QCOMPARE(window.canvas()->referenceImage().pixelColor(5, 10), QColor(Qt::red));
        QCOMPARE(window.canvas()->referenceImage().pixelColor(35, 10), QColor(Qt::blue));
        QCOMPARE(window.canvas()->referenceOpacity(), 0.3);
        QVERIFY(window.canvas()->referenceVisible());
    }

    void referenceLibraryPersistsImagesBetweenPanels()
    {
        QTemporaryDir libraryDirectory;
        QVERIFY(libraryDirectory.isValid());

        MainWindow window;
        window.document()->reset(QSize(50, 40), Qt::white);
        QImage reference(18, 12, QImage::Format_ARGB32_Premultiplied);
        reference.fill(QColor(25, 180, 90));
        QVERIFY(window.canvas()->setReferenceImage(reference));

        ReferencePanel firstPanel(
            window.canvas(), &window, libraryDirectory.path());
        firstPanel.show();
        auto *saveButton = firstPanel.findChild<QPushButton *>(
            QStringLiteral("referenceSaveLibraryButton"));
        QVERIFY(saveButton && saveButton->isEnabled());
        saveButton->click();
        QCOMPARE(firstPanel.libraryCount(), 1);
        saveButton->click();
        QCOMPARE(firstPanel.libraryCount(), 1);

        window.canvas()->clearReferenceImage();
        ReferencePanel reopenedPanel(
            window.canvas(), &window, libraryDirectory.path());
        QCOMPARE(reopenedPanel.referenceCount(), 0);
        QCOMPARE(reopenedPanel.libraryCount(), 1);

        reopenedPanel.show();
        auto *libraryButton = reopenedPanel.findChild<QPushButton *>(
            QStringLiteral("referenceLibraryButton"));
        QVERIFY(libraryButton);
        libraryButton->click();
        auto *libraryDialog = reopenedPanel.findChild<QDialog *>(
            QStringLiteral("referenceLibraryDialog"));
        QVERIFY(libraryDialog);
        QTRY_VERIFY(libraryDialog->isVisible());

        auto *libraryList = libraryDialog->findChild<QListWidget *>(
            QStringLiteral("referenceLibraryList"));
        auto *search = libraryDialog->findChild<QLineEdit *>(
            QStringLiteral("referenceLibrarySearch"));
        auto *categoryFilter = libraryDialog->findChild<QComboBox *>(
            QStringLiteral("referenceLibraryCategoryFilter"));
        auto *categoryEditor = libraryDialog->findChild<QComboBox *>(
            QStringLiteral("referenceLibraryCategoryEditor"));
        auto *load = libraryDialog->findChild<QPushButton *>(
            QStringLiteral("referenceLibraryLoadButton"));
        auto *rename = libraryDialog->findChild<QPushButton *>(
            QStringLiteral("referenceLibraryRenameButton"));
        auto *remove = libraryDialog->findChild<QPushButton *>(
            QStringLiteral("referenceLibraryDeleteButton"));
        QVERIFY(libraryList && search && categoryFilter && categoryEditor);
        QVERIFY(load && rename && remove);
        QCOMPARE(libraryList->count(), 1);
        QVERIFY(!libraryList->item(0)->icon().isNull());

        QTimer::singleShot(0, [] {
            for (QWidget *widget : QApplication::topLevelWidgets()) {
                auto *input = qobject_cast<QInputDialog *>(widget);
                if (input && input->windowTitle()
                    == QStringLiteral("Renomear referência")) {
                    input->setTextValue(QStringLiteral("Personagem - Turnaround"));
                    input->accept();
                    return;
                }
            }
        });
        rename->click();
        QVERIFY(libraryList->item(0)->text().contains(
            QStringLiteral("Personagem - Turnaround")));
        search->setText(QStringLiteral("Turnaround"));
        QCOMPARE(libraryList->count(), 1);
        search->clear();

        search->setText(QStringLiteral("nao-existe"));
        QCOMPARE(libraryList->count(), 1);
        QVERIFY(libraryList->item(0)->data(Qt::UserRole).toString().isEmpty());
        search->clear();
        QCOMPARE(libraryList->count(), 1);
        QVERIFY(!libraryList->item(0)->data(Qt::UserRole).toString().isEmpty());

        const int characterCategory = categoryEditor->findData(
            QStringLiteral("Personagens"));
        QVERIFY(characterCategory >= 0);
        categoryEditor->setCurrentIndex(characterCategory);
        QCOMPARE(categoryFilter->currentData().toString(), QString());
        const int filterCategory = categoryFilter->findData(
            QStringLiteral("Personagens"));
        QVERIFY(filterCategory >= 0);
        categoryFilter->setCurrentIndex(filterCategory);
        QCOMPARE(libraryList->count(), 1);

        load->click();
        QCOMPARE(reopenedPanel.referenceCount(), 1);
        QCOMPARE(window.canvas()->referenceImage().pixelColor(4, 4),
                 QColor(25, 180, 90));

        QTimer::singleShot(0, [] {
            for (QWidget *widget : QApplication::topLevelWidgets()) {
                auto *message = qobject_cast<QMessageBox *>(widget);
                if (message && message->windowTitle()
                    == QStringLiteral("Excluir referência salva")) {
                    message->button(QMessageBox::Yes)->click();
                    return;
                }
            }
        });
        remove->click();
        QCOMPARE(reopenedPanel.libraryCount(), 0);
        QCOMPARE(window.canvas()->referenceImage().pixelColor(4, 4),
                 QColor(25, 180, 90));
    }

    void referenceLibraryAddsMultipleSelectedImagesWithinPanelLimits()
    {
        QTemporaryDir libraryDirectory;
        QVERIFY(libraryDirectory.isValid());

        MainWindow window;
        window.document()->reset(QSize(48, 36), Qt::white);

        {
            ReferencePanel saver(
                window.canvas(), &window, libraryDirectory.path());
            auto *save = saver.findChild<QPushButton *>(
                QStringLiteral("referenceSaveLibraryButton"));
            QVERIFY(save);

            const QVector<QPair<QString, QColor>> samples = {
                {QStringLiteral("A - Vermelho"), QColor(Qt::red)},
                {QStringLiteral("B - Verde"), QColor(Qt::green)},
                {QStringLiteral("C - Azul"), QColor(Qt::blue)}
            };
            for (const auto &sample : samples) {
                QImage image(18, 12, QImage::Format_ARGB32_Premultiplied);
                image.fill(sample.second);
                QString error;
                QVERIFY2(saver.addReferenceImage(image, sample.first, &error),
                         qPrintable(error));
                save->click();
            }
            QCOMPARE(saver.libraryCount(), 3);
        }

        window.canvas()->clearReferenceImage();
        {
            ReferencePanel panel(
                window.canvas(), &window, libraryDirectory.path());
            panel.show();
            auto *openLibrary = panel.findChild<QPushButton *>(
                QStringLiteral("referenceLibraryButton"));
            QVERIFY(openLibrary);
            openLibrary->click();

            auto *dialog = panel.findChild<QDialog *>(
                QStringLiteral("referenceLibraryDialog"));
            auto *list = dialog ? dialog->findChild<QListWidget *>(
                QStringLiteral("referenceLibraryList")) : nullptr;
            auto *load = dialog ? dialog->findChild<QPushButton *>(
                QStringLiteral("referenceLibraryLoadButton")) : nullptr;
            auto *rename = dialog ? dialog->findChild<QPushButton *>(
                QStringLiteral("referenceLibraryRenameButton")) : nullptr;
            auto *remove = dialog ? dialog->findChild<QPushButton *>(
                QStringLiteral("referenceLibraryDeleteButton")) : nullptr;
            QVERIFY(dialog && list && load && rename && remove);
            QCOMPARE(list->selectionMode(), QAbstractItemView::ExtendedSelection);
            QCOMPARE(list->count(), 3);

            for (int row = 0; row < list->count(); ++row)
                list->item(row)->setSelected(true);

            QCOMPARE(list->selectedItems().size(), 3);
            auto *selectionHint = dialog->findChild<QLabel *>(
                QStringLiteral("referenceLibrarySelectionHint"));
            QVERIFY(selectionHint);
            QVERIFY(selectionHint->text().contains(QStringLiteral("Ctrl")));
            QCOMPARE(load->text(), QStringLiteral("Adicionar 3 ao painel"));
            QVERIFY(load->isEnabled());
            QVERIFY(!rename->isEnabled());
            QVERIFY(remove->isEnabled());
            QCOMPARE(remove->text(), QStringLiteral("Excluir 3"));

            load->click();
            QCOMPARE(panel.referenceCount(), 3);
            QCOMPARE(window.canvas()->referenceImage().pixelColor(4, 4),
                     QColor(Qt::blue));
        }

        // A batch must stop at the eight-image session limit without replacing
        // any of the references already open in the panel.
        window.canvas()->clearReferenceImage();
        {
            ReferencePanel limited(
                window.canvas(), &window, libraryDirectory.path());
            for (int i = 0; i < 7; ++i) {
                QImage image(2, 2, QImage::Format_ARGB32_Premultiplied);
                image.fill(QColor(10 + i * 20, 30 + i * 10, 50 + i * 5));
                QString error;
                QVERIFY2(limited.addReferenceImage(
                    image, QStringLiteral("Temporária %1").arg(i), &error),
                    qPrintable(error));
            }
            QCOMPARE(limited.referenceCount(), 7);

            limited.show();
            limited.findChild<QPushButton *>(
                QStringLiteral("referenceLibraryButton"))->click();
            auto *dialog = limited.findChild<QDialog *>(
                QStringLiteral("referenceLibraryDialog"));
            auto *list = dialog->findChild<QListWidget *>(
                QStringLiteral("referenceLibraryList"));
            auto *load = dialog->findChild<QPushButton *>(
                QStringLiteral("referenceLibraryLoadButton"));
            QVERIFY(list && load);
            for (int row = 0; row < list->count(); ++row)
                list->item(row)->setSelected(true);

            load->click();
            QCOMPARE(limited.referenceCount(), 8);
            auto *hint = limited.findChild<QLabel *>(
                QStringLiteral("referenceHint"));
            QVERIFY(hint);
            QVERIFY(hint->text().contains(QStringLiteral("O painel aceita até 8")));
        }
    }

    void referenceLibrarySupportsSortingByNameAndResolution()
    {
        QTemporaryDir libraryDirectory;
        QVERIFY(libraryDirectory.isValid());

        MainWindow window;
        window.document()->reset(QSize(100, 80), Qt::white);
        ReferencePanel panel(
            window.canvas(), &window, libraryDirectory.path());
        panel.show();

        QImage larger(30, 20, QImage::Format_ARGB32_Premultiplied);
        larger.fill(Qt::red);
        QString error;
        QVERIFY2(panel.addReferenceImage(
            larger, QStringLiteral("Zeta grande"), &error), qPrintable(error));
        auto *save = panel.findChild<QPushButton *>(
            QStringLiteral("referenceSaveLibraryButton"));
        QVERIFY(save && save->isEnabled());
        save->click();

        QImage smaller(10, 10, QImage::Format_ARGB32_Premultiplied);
        smaller.fill(Qt::blue);
        QVERIFY2(panel.addReferenceImage(
            smaller, QStringLiteral("Alpha pequena"), &error), qPrintable(error));
        save->click();
        QCOMPARE(panel.libraryCount(), 2);

        auto *openLibrary = panel.findChild<QPushButton *>(
            QStringLiteral("referenceLibraryButton"));
        QVERIFY(openLibrary);
        openLibrary->click();
        auto *dialog = panel.findChild<QDialog *>(
            QStringLiteral("referenceLibraryDialog"));
        QVERIFY(dialog && dialog->isVisible());
        auto *list = dialog->findChild<QListWidget *>(
            QStringLiteral("referenceLibraryList"));
        auto *sort = dialog->findChild<QComboBox *>(
            QStringLiteral("referenceLibrarySort"));
        auto *search = dialog->findChild<QLineEdit *>(
            QStringLiteral("referenceLibrarySearch"));
        QVERIFY(list && sort && search);
        QCOMPARE(list->count(), 2);

        const int nameAscending = sort->findData(0);
        const int nameDescending = sort->findData(1);
        const int largestFirst = sort->findData(2);
        const int smallestFirst = sort->findData(3);
        QVERIFY(nameAscending >= 0 && nameDescending >= 0
                && largestFirst >= 0 && smallestFirst >= 0);

        sort->setCurrentIndex(nameAscending);
        QVERIFY(list->item(0)->text().contains(QStringLiteral("Alpha pequena")));
        QVERIFY(list->item(1)->text().contains(QStringLiteral("Zeta grande")));

        sort->setCurrentIndex(nameDescending);
        QVERIFY(list->item(0)->text().contains(QStringLiteral("Zeta grande")));
        QVERIFY(list->item(1)->text().contains(QStringLiteral("Alpha pequena")));

        sort->setCurrentIndex(largestFirst);
        QVERIFY(list->item(0)->text().contains(QStringLiteral("Zeta grande")));
        QVERIFY(list->item(1)->text().contains(QStringLiteral("Alpha pequena")));

        sort->setCurrentIndex(smallestFirst);
        QVERIFY(list->item(0)->text().contains(QStringLiteral("Alpha pequena")));
        QVERIFY(list->item(1)->text().contains(QStringLiteral("Zeta grande")));

        QVERIFY(list->item(0)->text().contains(QStringLiteral("10x10")));
        QVERIFY(list->item(1)->text().contains(QStringLiteral("30x20")));
        search->setText(QStringLiteral("30x20"));
        QCOMPARE(list->count(), 1);
        QVERIFY(list->item(0)->text().contains(QStringLiteral("Zeta grande")));
        search->setText(QStringLiteral("Personagens"));
        QCOMPARE(list->count(), 1);
        QVERIFY(list->item(0)->text().contains(
            QStringLiteral("Nenhuma referência corresponde à busca")));
        search->clear();
        QCOMPARE(list->count(), 2);
    }

    void referenceLibrarySupportsCustomCategoryLifecycle()
    {
        QTemporaryDir libraryDirectory;
        QVERIFY(libraryDirectory.isValid());

        MainWindow window;
        window.document()->reset(QSize(80, 60), Qt::white);
        QImage image(16, 12, QImage::Format_ARGB32_Premultiplied);
        image.fill(QColor(80, 120, 220));
        QVERIFY(window.canvas()->setReferenceImage(image));

        ReferencePanel panel(
            window.canvas(), &window, libraryDirectory.path());
        panel.show();
        auto *save = panel.findChild<QPushButton *>(
            QStringLiteral("referenceSaveLibraryButton"));
        QVERIFY(save);
        save->click();
        QCOMPARE(panel.libraryCount(), 1);

        panel.findChild<QPushButton *>(
            QStringLiteral("referenceLibraryButton"))->click();
        auto *dialog = panel.findChild<QDialog *>(
            QStringLiteral("referenceLibraryDialog"));
        QVERIFY(dialog && dialog->isVisible());
        auto *list = dialog->findChild<QListWidget *>(
            QStringLiteral("referenceLibraryList"));
        auto *editor = dialog->findChild<QComboBox *>(
            QStringLiteral("referenceLibraryCategoryEditor"));
        auto *categoryManagement = dialog->findChild<QComboBox *>(
            QStringLiteral("referenceLibraryCategoryManagement"));
        auto *filter = dialog->findChild<QComboBox *>(
            QStringLiteral("referenceLibraryCategoryFilter"));
        auto *addCategory = dialog->findChild<QPushButton *>(
            QStringLiteral("referenceLibraryAddCategoryButton"));
        auto *renameCategory = dialog->findChild<QPushButton *>(
            QStringLiteral("referenceLibraryRenameCategoryButton"));
        auto *deleteCategory = dialog->findChild<QPushButton *>(
            QStringLiteral("referenceLibraryDeleteCategoryButton"));
        QVERIFY(list && editor && categoryManagement && filter && addCategory
                && renameCategory && deleteCategory);
        QCOMPARE(categoryManagement->currentData().toString(),
                 QStringLiteral("Geral"));
        QVERIFY(!renameCategory->isEnabled());
        QVERIFY(!deleteCategory->isEnabled());

        QTimer::singleShot(0, [] {
            for (QWidget *widget : QApplication::topLevelWidgets()) {
                auto *input = qobject_cast<QInputDialog *>(widget);
                if (input && input->windowTitle() == QStringLiteral("Nova categoria")) {
                    input->setTextValue(QStringLiteral("Estudos de luz"));
                    input->accept();
                    return;
                }
            }
        });
        addCategory->click();
        int categoryIndex = categoryManagement->findData(
            QStringLiteral("Estudos de luz"));
        QVERIFY(categoryIndex >= 0);
        categoryManagement->setCurrentIndex(categoryIndex);
        QVERIFY(filter->findData(QStringLiteral("Estudos de luz")) >= 0);
        QVERIFY(list->item(0)->text().contains(QStringLiteral("Geral")));

        // Assign the saved image to the category, then rename that category.
        list->setCurrentRow(0);
        editor->setCurrentIndex(editor->findData(QStringLiteral("Estudos de luz")));
        QVERIFY(list->item(0)->text().contains(QStringLiteral("Estudos de luz")));
        QTimer::singleShot(0, [] {
            for (QWidget *widget : QApplication::topLevelWidgets()) {
                auto *input = qobject_cast<QInputDialog *>(widget);
                if (input && input->windowTitle() == QStringLiteral("Renomear categoria")) {
                    input->setTextValue(QStringLiteral("Iluminação"));
                    input->accept();
                    return;
                }
            }
        });
        renameCategory->click();
        QVERIFY(categoryManagement->findData(QStringLiteral("Iluminação")) >= 0);
        QVERIFY(list->item(0)->text().contains(QStringLiteral("Iluminação")));

        // A second panel reads the custom category list from disk.
        {
            ReferencePanel reopened(window.canvas(), &window, libraryDirectory.path());
            reopened.show();
            reopened.findChild<QPushButton *>(
                QStringLiteral("referenceLibraryButton"))->click();
            auto *reopenedDialog = reopened.findChild<QDialog *>(
                QStringLiteral("referenceLibraryDialog"));
            QVERIFY(reopenedDialog && reopenedDialog->isVisible());
            auto *reopenedManager = reopenedDialog->findChild<QComboBox *>(
                QStringLiteral("referenceLibraryCategoryManagement"));
            QVERIFY(reopenedManager);
            QVERIFY(reopenedManager->findData(QStringLiteral("Iluminação")) >= 0);
        }

        // Deleting a category preserves its images by moving them to Geral.
        categoryManagement->setCurrentIndex(
            categoryManagement->findData(QStringLiteral("Iluminação")));
        QTimer::singleShot(0, [] {
            for (QWidget *widget : QApplication::topLevelWidgets()) {
                auto *message = qobject_cast<QMessageBox *>(widget);
                if (message && message->windowTitle() == QStringLiteral("Excluir categoria")) {
                    message->button(QMessageBox::Yes)->click();
                    return;
                }
            }
        });
        deleteCategory->click();
        QCOMPARE(panel.libraryCount(), 1);
        QVERIFY(list->item(0)->text().contains(QStringLiteral("Geral")));
        QCOMPARE(categoryManagement->currentData().toString(),
                 QStringLiteral("Geral"));

        QFile indexFile(QDir(libraryDirectory.path()).filePath(
            QStringLiteral("library.json")));
        QVERIFY(indexFile.open(QIODevice::ReadOnly));
        const QJsonDocument indexDocument = QJsonDocument::fromJson(indexFile.readAll());
        QCOMPARE(indexDocument.object().value(QStringLiteral("version")).toInt(), 3);
        const QJsonArray categories = indexDocument.object()
            .value(QStringLiteral("categories")).toArray();
        QVERIFY(categories.contains(QJsonValue(QStringLiteral("Geral"))));
        QVERIFY(!categories.contains(QJsonValue(QStringLiteral("Iluminação"))));
        QCOMPARE(indexDocument.object().value(QStringLiteral("items")).toArray()
                     .first().toObject().value(QStringLiteral("category")).toString(),
                 QStringLiteral("Geral"));
    }

    void referenceLibraryAppliesCategoryToMultipleImagesAndDeletesBatch()
    {
        QTemporaryDir libraryDirectory;
        QVERIFY(libraryDirectory.isValid());

        MainWindow window;
        window.document()->reset(QSize(64, 48), Qt::white);
        ReferencePanel panel(
            window.canvas(), &window, libraryDirectory.path());
        panel.show();

        auto *save = panel.findChild<QPushButton *>(
            QStringLiteral("referenceSaveLibraryButton"));
        QVERIFY(save);
        const QVector<QPair<QString, QColor>> samples = {
            {QStringLiteral("Estudo A"), QColor(Qt::red)},
            {QStringLiteral("Estudo B"), QColor(Qt::blue)}
        };
        for (const auto &sample : samples) {
            QImage image(16, 12, QImage::Format_ARGB32_Premultiplied);
            image.fill(sample.second);
            QString error;
            QVERIFY2(panel.addReferenceImage(image, sample.first, &error),
                     qPrintable(error));
            save->click();
        }
        QCOMPARE(panel.libraryCount(), 2);

        panel.findChild<QPushButton *>(
            QStringLiteral("referenceLibraryButton"))->click();
        auto *dialog = panel.findChild<QDialog *>(
            QStringLiteral("referenceLibraryDialog"));
        QVERIFY(dialog && dialog->isVisible());
        auto *list = dialog->findChild<QListWidget *>(
            QStringLiteral("referenceLibraryList"));
        auto *editor = dialog->findChild<QComboBox *>(
            QStringLiteral("referenceLibraryCategoryEditor"));
        auto *apply = dialog->findChild<QPushButton *>(
            QStringLiteral("referenceLibraryApplyCategoryButton"));
        auto *remove = dialog->findChild<QPushButton *>(
            QStringLiteral("referenceLibraryDeleteButton"));
        QVERIFY(list && editor && apply && remove);
        QCOMPARE(list->count(), 2);

        list->item(0)->setSelected(true);
        list->item(1)->setSelected(true);
        QCOMPARE(list->selectedItems().size(), 2);
        QVERIFY(editor->isEnabled());
        QVERIFY(apply->isEnabled());
        QVERIFY(remove->isEnabled());
        QCOMPARE(editor->currentData().toString(), QStringLiteral("Geral"));

        const int targetCategory = editor->findData(QStringLiteral("Personagens"));
        QVERIFY(targetCategory >= 0);
        editor->setCurrentIndex(targetCategory);
        // Mudar o seletor não altera uma seleção múltipla implicitamente.
        QVERIFY(list->item(0)->text().contains(QStringLiteral("Geral")));
        QVERIFY(list->item(1)->text().contains(QStringLiteral("Geral")));
        apply->click();
        QVERIFY(list->item(0)->text().contains(QStringLiteral("Personagens")));
        QVERIFY(list->item(1)->text().contains(QStringLiteral("Personagens")));

        QFile indexFile(QDir(libraryDirectory.path()).filePath(
            QStringLiteral("library.json")));
        QVERIFY(indexFile.open(QIODevice::ReadOnly));
        QJsonDocument document = QJsonDocument::fromJson(indexFile.readAll());
        indexFile.close();
        const QJsonArray items = document.object().value(
            QStringLiteral("items")).toArray();
        QCOMPARE(items.size(), 2);
        for (const QJsonValue &value : items) {
            QCOMPARE(value.toObject().value(QStringLiteral("category")).toString(),
                     QStringLiteral("Personagens"));
        }

        QTimer::singleShot(0, [] {
            for (QWidget *widget : QApplication::topLevelWidgets()) {
                auto *message = qobject_cast<QMessageBox *>(widget);
                if (message && message->windowTitle()
                    == QStringLiteral("Excluir referências salvas")) {
                    message->button(QMessageBox::Yes)->click();
                    return;
                }
            }
        });
        remove->click();
        QCOMPARE(panel.libraryCount(), 0);
        QVERIFY(list->count() == 1);
        QVERIFY(list->item(0)->text().contains(
            QStringLiteral("Nenhuma imagem salva")));
    }

    void referenceLibraryRejectsTamperedPng()
    {
        QTemporaryDir libraryDirectory;
        QVERIFY(libraryDirectory.isValid());

        MainWindow window;
        QImage original(14, 9, QImage::Format_ARGB32_Premultiplied);
        original.fill(QColor(20, 160, 70));
        QVERIFY(window.canvas()->setReferenceImage(original));

        ReferencePanel saver(window.canvas(), &window, libraryDirectory.path());
        auto *saveButton = saver.findChild<QPushButton *>(
            QStringLiteral("referenceSaveLibraryButton"));
        QVERIFY(saveButton);
        saveButton->click();
        QCOMPARE(saver.libraryCount(), 1);
        QFile savedIndex(QDir(libraryDirectory.path()).filePath(
            QStringLiteral("library.json")));
        QVERIFY(savedIndex.open(QIODevice::ReadOnly));
        const QJsonDocument savedDocument = QJsonDocument::fromJson(
            savedIndex.readAll());
        QCOMPARE(savedDocument.object().value(QStringLiteral("version")).toInt(), 3);
        const QJsonArray savedCategories = savedDocument.object()
            .value(QStringLiteral("categories")).toArray();
        QVERIFY(savedCategories.size() >= 5);
        QCOMPARE(savedCategories.first().toString(), QStringLiteral("Geral"));
        QCOMPARE(savedDocument.object().value(QStringLiteral("items")).toArray()
                     .first().toObject().value(QStringLiteral("category")).toString(),
                 QStringLiteral("Geral"));

        QFile indexFile(QDir(libraryDirectory.path()).filePath(
            QStringLiteral("library.json")));
        QVERIFY(indexFile.open(QIODevice::ReadOnly));
        const QJsonDocument indexDocument = QJsonDocument::fromJson(
            indexFile.readAll());
        QVERIFY(indexDocument.isObject());
        const QJsonArray entries = indexDocument.object()
            .value(QStringLiteral("items")).toArray();
        QCOMPARE(entries.size(), 1);
        const QString id = entries.first().toObject()
            .value(QStringLiteral("id")).toString();
        QVERIFY(!id.isEmpty());

        QImage tampered(14, 9, QImage::Format_ARGB32_Premultiplied);
        tampered.fill(Qt::red);
        const QString imagePath = QDir(libraryDirectory.path()).filePath(
            id + QStringLiteral(".png"));
        QVERIFY(tampered.save(imagePath, "PNG"));

        window.canvas()->clearReferenceImage();
        ReferencePanel reopened(window.canvas(), &window, libraryDirectory.path());
        reopened.show();
        auto *libraryButton = reopened.findChild<QPushButton *>(
            QStringLiteral("referenceLibraryButton"));
        QVERIFY(libraryButton);
        libraryButton->click();

        auto *libraryDialog = reopened.findChild<QDialog *>(
            QStringLiteral("referenceLibraryDialog"));
        QVERIFY(libraryDialog);
        QTRY_VERIFY(libraryDialog->isVisible());
        auto *libraryList = libraryDialog->findChild<QListWidget *>(
            QStringLiteral("referenceLibraryList"));
        auto *load = libraryDialog->findChild<QPushButton *>(
            QStringLiteral("referenceLibraryLoadButton"));
        QVERIFY(libraryList && load);
        QCOMPARE(libraryList->count(), 1);
        QVERIFY(libraryList->item(0)->icon().isNull());
        QVERIFY(load->isEnabled());
        load->click();

        QCOMPARE(reopened.referenceCount(), 0);
        auto *hint = reopened.findChild<QLabel *>(
            QStringLiteral("referenceHint"));
        QVERIFY(hint);
        QVERIFY(hint->text().contains(QStringLiteral("corrompida")));
    }

    void referenceImageIsMovableWithoutChangingTheArtwork()
{
        MainWindow w;
        w.document()->reset(QSize(200, 150), Qt::white);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.canvas()->fitToWindow();

        QImage reference(20, 16, QImage::Format_ARGB32_Premultiplied);
        reference.fill(Qt::red);
        const QImage artworkBefore = w.document()->composite();
        QVERIFY(w.canvas()->setReferenceImage(reference));
        QVERIFY(w.canvas()->hasReferenceImage());
        QVERIFY(w.canvas()->referenceVisible());
        QCOMPARE(w.canvas()->referencePosition(), QPointF(90, 67));

        w.canvas()->setTool(Canvas::Tool::Reference);
        drag(w.canvas(), {95, 72}, {125, 92});
        const QPointF moved = w.canvas()->referencePosition();
        QVERIFY(qAbs(moved.x() - 120.0) < 1.0);
        QVERIFY(qAbs(moved.y() - 87.0) < 1.0);
        QCOMPARE(w.document()->composite(), artworkBefore);

        w.canvas()->clearReferenceImage();
        QVERIFY(!w.canvas()->hasReferenceImage());
        QVERIFY(!w.canvas()->referenceVisible());
    }

    void referenceImageControlsClampScaleAndOpacity()
    {
        MainWindow w;
        QImage reference(10, 10, QImage::Format_ARGB32);
        reference.fill(Qt::blue);
        QVERIFY(w.canvas()->setReferenceImage(reference));

        w.canvas()->setReferenceOpacity(2.0);
        QCOMPARE(w.canvas()->referenceOpacity(), qreal(1.0));
        w.canvas()->setReferenceOpacity(-1.0);
        QCOMPARE(w.canvas()->referenceOpacity(), qreal(0.0));

        w.canvas()->setReferenceScale(99.0);
        QCOMPARE(w.canvas()->referenceScale(), qreal(8.0));
        w.canvas()->setReferenceScale(0.0);
        QCOMPARE(w.canvas()->referenceScale(), qreal(0.05));

        w.canvas()->setReferenceVisible(false);
        QVERIFY(!w.canvas()->referenceVisible());
        QVERIFY(w.canvas()->hasReferenceImage());
    }

    void recentColorHistoryLoadsUpToOneHundredEntriesAndCanBeCleared()
    {
        QSettings settings(QSettings::defaultFormat(), QSettings::UserScope,
                           QStringLiteral("ArisPaint"), QStringLiteral("ArisPaint"));
        const QString key = QStringLiteral("color/recentColors");
        QStringList stored;
        for (int i = 0; i < 101; ++i) {
            const QColor color = QColor::fromHsv(i * 3, 255, 255, 64 + (i % 192));
            stored.append(color.name(QColor::HexArgb));
            if (i == 3)
                stored.append(stored.first()); // Duplicatas não ocupam posições extras.
        }
        stored.append(QStringLiteral("cor-inválida"));
        settings.setValue(key, stored);
        settings.sync();
        QCOMPARE(settings.status(), QSettings::NoError);

        MainWindow window;
        auto *history = window.findChild<QWidget *>(
            QStringLiteral("recentColorHistoryGrid"));
        auto *clear = window.findChild<QPushButton *>(
            QStringLiteral("clearRecentColorsButton"));
        QVERIFY(history);
        QVERIFY(history->layout());
        QVERIFY(clear);
        QCOMPARE(history->layout()->count(), 100);

        auto *first = window.findChild<QToolButton *>(
            QStringLiteral("recentColorButton_0"));
        auto *last = window.findChild<QToolButton *>(
            QStringLiteral("recentColorButton_99"));
        QVERIFY(first);
        QVERIFY(last);
        QCOMPARE(first->toolTip(), stored.first().toUpper());
        QCOMPARE(first->accessibleName(),
                 QStringLiteral("Cor recente %1").arg(stored.first()));

        clear->click();
        QCOMPARE(history->layout()->count(), 0);
        settings.sync();
        QVERIFY(!settings.contains(key));

        MainWindow reopened;
        auto *reopenedHistory = reopened.findChild<QWidget *>(
            QStringLiteral("recentColorHistoryGrid"));
        QVERIFY(reopenedHistory);
        QVERIFY(reopenedHistory->layout());
        QCOMPARE(reopenedHistory->layout()->count(), 0);
    }

    void colorPalettesCanBeCreatedEditedAndPersisted()
    {
        MainWindow first;
        auto *paletteCombo = first.findChild<QComboBox *>(
            QStringLiteral("colorPaletteCombo"));
        auto *create = first.findChild<QPushButton *>(
            QStringLiteral("createColorPaletteButton"));
        auto *add = first.findChild<QPushButton *>(
            QStringLiteral("addColorToPaletteButton"));
        QVERIFY(paletteCombo);
        QVERIFY(create);
        QVERIFY(add);

        const QString name = QStringLiteral("Paleta-%1").arg(
            QUuid::createUuid().toString(QUuid::Id128).left(8));
        QTimer::singleShot(0, [name] {
            for (QWidget *widget : QApplication::topLevelWidgets()) {
                auto *dialog = qobject_cast<QInputDialog *>(widget);
                if (!dialog || dialog->windowTitle() != QStringLiteral("Nova paleta"))
                    continue;
                dialog->setTextValue(name);
                dialog->accept();
                return;
            }
        });
        create->click();
        QCOMPARE(paletteCombo->currentText(), name);

        first.canvas()->setColor(QColor("#ff00cc"));
        add->click();
        auto swatches = first.findChildren<QToolButton *>(
            QStringLiteral("paletteSwatchButton"));
        QCOMPARE(swatches.size(), 1);
        QCOMPARE(swatches.first()->property("colorHex").toString(),
                 QColor("#ff00cc").name(QColor::HexArgb));

        MainWindow second;
        auto *secondCombo = second.findChild<QComboBox *>(
            QStringLiteral("colorPaletteCombo"));
        QVERIFY(secondCombo);
        QVERIFY(secondCombo->findText(name) >= 0);
        secondCombo->setCurrentIndex(secondCombo->findText(name));
        auto persistedSwatches = second.findChildren<QToolButton *>(
            QStringLiteral("paletteSwatchButton"));
        QCOMPARE(persistedSwatches.size(), 1);
        QCOMPARE(persistedSwatches.first()->property("colorHex").toString(),
                 QColor("#ff00cc").name(QColor::HexArgb));

        auto *removePalette = second.findChild<QPushButton *>(
            QStringLiteral("deleteColorPaletteButton"));
        QVERIFY(removePalette);
        removePalette->click();
        QVERIFY(secondCombo->findText(name) < 0);
    }

    void colorPalettesExposeGplImportAndExportControls()
    {
        MainWindow w;
        auto *paletteCombo = w.findChild<QComboBox *>(
            QStringLiteral("colorPaletteCombo"));
        auto *importButton = w.findChild<QPushButton *>(
            QStringLiteral("importColorPaletteButton"));
        auto *exportButton = w.findChild<QPushButton *>(
            QStringLiteral("exportColorPaletteButton"));
        QVERIFY(paletteCombo);
        QVERIFY(importButton);
        QVERIFY(exportButton);
        QVERIFY(paletteCombo->findText(QStringLiteral("Básica")) >= 0);
        QVERIFY(!exportButton->isEnabled() || paletteCombo->count() > 0);
    }

    void fillGapClosureSettingReachesCanvas()
    {
        MainWindow w;
        auto *gapClosure = w.findChild<QComboBox *>(QStringLiteral("fillGapClosureCombo"));
        QVERIFY(gapClosure);
        QCOMPARE(w.canvas()->fillGapClosure(), 0);
        const int medium = gapClosure->findData(2);
        QVERIFY(medium >= 0);
        gapClosure->setCurrentIndex(medium);
        QCOMPARE(w.canvas()->fillGapClosure(), 2);
    }

    void colorPickerCanSampleAnAverageArea()
    {
        MainWindow w;
        w.document()->reset(QSize(9, 9), Qt::transparent);
        QImage pixels(9, 9, QImage::Format_ARGB32_Premultiplied);
        pixels.fill(Qt::transparent);
        pixels.setPixelColor(4, 4, Qt::red);
        pixels.setPixelColor(3, 3, Qt::red);
        pixels.setPixelColor(4, 3, Qt::red);
        pixels.setPixelColor(5, 3, Qt::red);
        for (int y = 3; y <= 5; ++y) {
            for (int x = 3; x <= 5; ++x) {
                if (pixels.pixelColor(x, y).alpha() == 0)
                    pixels.setPixelColor(x, y, Qt::blue);
            }
        }
        w.document()->replacePixels(1, w.document()->rect(), pixels,
                                    QStringLiteral("Cores para amostragem"));

        auto *sampleSize = w.findChild<QComboBox *>(QStringLiteral("colorSampleSizeCombo"));
        QVERIFY(sampleSize);
        const int averageIndex = sampleSize->findData(3);
        QVERIFY(averageIndex >= 0);
        sampleSize->setCurrentIndex(averageIndex);

        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.canvas()->fitToWindow();
        w.canvas()->setTool(Canvas::Tool::Picker);
        const QPoint target = w.canvas()->toWidget(QPointF(4.5, 4.5)).toPoint();
        QTest::mouseClick(w.canvas(), Qt::LeftButton, {}, target);
        QCOMPARE(w.canvas()->color(), QColor(113, 0, 141));
        QCOMPARE(w.canvas()->colorSampleSize(), 3);
    }

    void colorPickerCanSampleTheCurrentLayerAndQuickPick()
    {
        MainWindow w;
        w.document()->reset(QSize(9, 9), Qt::white);
        QImage pixels(9, 9, QImage::Format_ARGB32_Premultiplied);
        pixels.fill(Qt::transparent);
        pixels.setPixelColor(4, 4, QColor(230, 35, 45, 128));
        w.document()->replacePixels(1, w.document()->rect(), pixels,
                                    QStringLiteral("Amostragem de camada"));

        auto *source = w.findChild<QComboBox *>(
            QStringLiteral("colorSampleSourceCombo"));
        QVERIFY(source);
        const int layerIndex = source->findData(
            int(Canvas::ColorPickerReference::CurrentLayer));
        QVERIFY(layerIndex >= 0);
        source->setCurrentIndex(layerIndex);
        QCOMPARE(w.canvas()->colorPickerReference(),
                 Canvas::ColorPickerReference::CurrentLayer);

        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.canvas()->fitToWindow();
        w.canvas()->setTool(Canvas::Tool::Picker);
        const QPoint target = w.canvas()->toWidget(QPointF(4.5, 4.5)).toPoint();
        const QColor storedPixel = w.document()->activeLayer().image.pixelColor(4, 4);
        const QColor expectedColor(storedPixel.red(), storedPixel.green(), storedPixel.blue());
        QTest::mouseClick(w.canvas(), Qt::LeftButton, {}, target);
        QCOMPARE(w.canvas()->color(), expectedColor);

        // O clique direito temporário deve obedecer à mesma origem sem
        // substituir permanentemente a ferramenta ativa.
        w.canvas()->setTool(Canvas::Tool::Brush);
        QTest::mouseClick(w.canvas(), Qt::RightButton, {}, target);
        QCOMPARE(w.canvas()->tool(), Canvas::Tool::Brush);
        QCOMPARE(w.canvas()->color(), expectedColor);

        // Deixa a preferência global no padrão para não contaminar os testes seguintes.
        source->setCurrentIndex(source->findData(
            int(Canvas::ColorPickerReference::Canvas)));
    }

    void colorHarmonyCanBeGeneratedIntoSelectedPalette()
    {
        MainWindow w;
        auto *paletteCombo = w.findChild<QComboBox *>(QStringLiteral("colorPaletteCombo"));
        auto *create = w.findChild<QPushButton *>(QStringLiteral("createColorPaletteButton"));
        auto *harmonyCombo = w.findChild<QComboBox *>(QStringLiteral("colorHarmonyCombo"));
        auto *generate = w.findChild<QPushButton *>(QStringLiteral("generateColorHarmonyButton"));
        QVERIFY(paletteCombo);
        QVERIFY(create);
        QVERIFY(harmonyCombo);
        QVERIFY(generate);

        const QString name = QStringLiteral("Harmonia-%1").arg(
            QUuid::createUuid().toString(QUuid::Id128).left(8));
        QTimer::singleShot(0, [name] {
            for (QWidget *widget : QApplication::topLevelWidgets()) {
                auto *dialog = qobject_cast<QInputDialog *>(widget);
                if (!dialog || dialog->windowTitle() != QStringLiteral("Nova paleta"))
                    continue;
                dialog->setTextValue(name);
                dialog->accept();
                return;
            }
        });
        create->click();
        QCOMPARE(paletteCombo->currentText(), name);

        w.canvas()->setColor(QColor("#ff0000"));
        harmonyCombo->setCurrentIndex(harmonyCombo->findData(int(ColorHarmony::Triadic)));
        generate->click();
        const auto swatches = w.findChildren<QToolButton *>(
            QStringLiteral("paletteSwatchButton"));
        QCOMPARE(swatches.size(), 3);
        QCOMPARE(swatches.at(0)->property("colorHex").toString(),
                 QColor("#ff0000").name(QColor::HexArgb));
    }

    void levelsFilterPreviewsAndAppliesWithUndo()
    {
        MainWindow w;
        w.document()->reset(QSize(4, 1), Qt::white);
        QImage source(4, 1, QImage::Format_ARGB32_Premultiplied);
        source.setPixelColor(0, 0, QColor(0, 0, 0));
        source.setPixelColor(1, 0, QColor(64, 96, 128));
        source.setPixelColor(2, 0, QColor(192, 200, 220));
        source.setPixelColor(3, 0, QColor(255, 255, 255));
        w.document()->replacePixels(1, w.document()->rect(), source, QStringLiteral("Base de níveis"));

        QAction *levels = w.findChild<QAction *>(QStringLiteral("levelsFilterAction"));
        QVERIFY(levels);
        QTimer::singleShot(0, [] {
            for (QWidget *widget : QApplication::topLevelWidgets()) {
                auto *dialog = qobject_cast<QDialog *>(widget);
                if (!dialog || dialog->windowTitle() != QStringLiteral("Níveis"))
                    continue;
                auto *black = dialog->findChild<QSlider *>(
                    QStringLiteral("filterBlackPointSlider"));
                auto *white = dialog->findChild<QSlider *>(
                    QStringLiteral("filterWhitePointSlider"));
                auto *gamma = dialog->findChild<QSlider *>(
                    QStringLiteral("filterGammaSlider"));
                auto *buttons = dialog->findChild<QDialogButtonBox *>();
                if (black && white && gamma && buttons) {
                    black->setValue(24);
                    white->setValue(220);
                    gamma->setValue(180);
                    buttons->button(QDialogButtonBox::Ok)->click();
                }
                return;
            }
        });

        const QImage before = w.document()->layer(1).image;
        levels->trigger();
        const QImage after = w.document()->layer(1).image;
        QVERIFY(after != before);
        QCOMPARE(after.pixelColor(0, 0), QColor(0, 0, 0, 255));
        QVERIFY(after.pixelColor(1, 0).red() > before.pixelColor(1, 0).red());
        QCOMPARE(after.pixelColor(3, 0), QColor(255, 255, 255, 255));

        w.document()->undoStack()->undo();
        QCOMPARE(w.document()->layer(1).image, before);
    }

    void layerMaskCanBePaintedWithBrushAndUndone()
    {
        MainWindow w;
        w.document()->reset(QSize(60, 50), Qt::white);
        QImage red(60, 50, QImage::Format_ARGB32_Premultiplied);
        red.fill(Qt::red);
        w.document()->replacePixels(1, w.document()->rect(), red,
                                    QStringLiteral("Base para máscara"));

        auto *addMask = w.findChild<QToolButton *>(QStringLiteral("addLayerMaskButton"));
        auto *editMask = w.findChild<QCheckBox *>(QStringLiteral("editLayerMaskCheck"));
        auto *enableMask = w.findChild<QCheckBox *>(QStringLiteral("layerMaskEnabledCheck"));
        QVERIFY(addMask);
        QVERIFY(editMask);
        QVERIFY(enableMask);
        addMask->click();
        QVERIFY(!w.document()->layer(1).mask.isNull());
        QVERIFY(enableMask->isChecked());
        auto *removeMask = w.findChild<QToolButton *>(QStringLiteral("removeLayerMaskButton"));
        auto *invertMask = w.findChild<QToolButton *>(QStringLiteral("invertLayerMaskButton"));
        QVERIFY(removeMask && invertMask);
        QVERIFY(!addMask->isEnabled());
        QVERIFY(removeMask->isEnabled());
        QVERIFY(invertMask->isEnabled());

        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.canvas()->fitToWindow();
        w.canvas()->settings().size = 14;
        w.canvas()->settings().opacity = 1.0;
        w.canvas()->settings().hardness = 1.0;
        w.canvas()->settings().antialias = false;
        w.canvas()->setStabilizer(0.0);
        w.canvas()->setColor(Qt::black);
        editMask->setChecked(true);
        QVERIFY(w.canvas()->editingMask());

        drag(w.canvas(), QPointF(20, 25), QPointF(40, 25));
        const QImage paintedMask = w.document()->layer(1).mask;
        QVERIFY(qRed(paintedMask.pixel(30, 25)) < 100);
        QCOMPARE(pixel(w, 30, 25), QColor(Qt::white));
        QCOMPARE(pixel(w, 8, 8), QColor(Qt::red));

        w.document()->undoStack()->undo();
        QVERIFY(qRed(w.document()->layer(1).mask.pixel(30, 25)) > 240);
        QCOMPARE(pixel(w, 30, 25), QColor(Qt::red));

        editMask->setChecked(false);
        enableMask->setChecked(false);
        QCOMPARE(pixel(w, 30, 25), QColor(Qt::red));
    }

    void layerMaskMenuCreatesRevealAndHideMasksFromFeatheredSelection()
    {
        MainWindow w;
        w.document()->reset(QSize(200, 150), Qt::white);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.canvas()->fitToWindow();

        w.canvas()->setTool(Canvas::Tool::SelectRect);
        drag(w.canvas(), {80, 40}, {120, 60});
        QVERIFY(w.canvas()->hasSelection());
        QVERIFY(w.canvas()->featherSelection(3));

        auto *addMask = w.findChild<QToolButton *>(QStringLiteral("addLayerMaskButton"));
        auto *reveal = w.findChild<QAction *>(
            QStringLiteral("layerMaskRevealSelectionAction"));
        auto *hide = w.findChild<QAction *>(
            QStringLiteral("layerMaskHideSelectionAction"));
        QVERIFY(addMask);
        QVERIFY(reveal);
        QVERIFY(hide);
        QVERIFY(addMask->menu());
        QVERIFY(reveal->isEnabled());
        QVERIFY(hide->isEnabled());

        reveal->trigger();
        QVERIFY(!w.document()->layer(1).mask.isNull());
        const QImage revealMask = w.document()->layer(1).mask;
        bool hasPartialCoverage = false;
        for (int y = 0; y < revealMask.height() && !hasPartialCoverage; ++y) {
            for (int x = 0; x < revealMask.width(); ++x) {
                const int value = qRed(revealMask.pixel(x, y));
                if (value > 0 && value < 255) {
                    hasPartialCoverage = true;
                    break;
                }
            }
        }
        QVERIFY(hasPartialCoverage);

        QVERIFY(w.document()->removeLayerMask(1));
        hide->trigger();
        QVERIFY(!w.document()->layer(1).mask.isNull());
        const QImage hideMask = w.document()->layer(1).mask;
        for (int y = 0; y < revealMask.height(); ++y) {
            for (int x = 0; x < revealMask.width(); ++x) {
                const int revealed = qRed(revealMask.pixel(x, y));
                const int hidden = qRed(hideMask.pixel(x, y));
                QVERIFY2(qAbs(revealed + hidden - 255) <= 1,
                         qPrintable(QStringLiteral("Cobertura diferente em (%1, %2)")
                                        .arg(x).arg(y)));
            }
        }

        w.canvas()->clearSelection();
        QVERIFY(!reveal->isEnabled());
        QVERIFY(!hide->isEnabled());
    }

    void layerThumbnailClicksSwitchBetweenPixelsAndMaskEditing()
    {
        MainWindow w;
        w.document()->reset(QSize(80, 60), Qt::white);
        QVERIFY(w.document()->addLayerMask(1));

        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.togglePanel(MainWindow::Panel::Layers);

        auto *list = w.findChild<QListWidget *>(QStringLiteral("layerList"));
        auto *editMask = w.findChild<QCheckBox *>(QStringLiteral("editLayerMaskCheck"));
        auto *maskEnabled = w.findChild<QCheckBox *>(QStringLiteral("layerMaskEnabledCheck"));
        QVERIFY(list);
        QVERIFY(editMask);
        QVERIFY(maskEnabled);

        const auto layerOneRow = [list]() {
            for (int row = 0; row < list->count(); ++row) {
                const QListWidgetItem *item = list->item(row);
                if (item->data(Qt::UserRole).toInt() == 0
                    && item->data(Qt::UserRole + 1).toInt() == 1)
                    return row;
            }
            return -1;
        };

        const auto layerThumbnailImage = [list, &layerOneRow]() {
            const int layerRow = layerOneRow();
            return layerRow >= 0
                ? list->item(layerRow)->icon().pixmap(QSize(76, 48)).toImage()
                : QImage();
        };
        const QImage enabledThumbnail = layerThumbnailImage();
        QVERIFY(!enabledThumbnail.isNull());
        maskEnabled->setChecked(false);
        QTRY_VERIFY(!w.document()->layer(1).maskEnabled);
        const QImage disabledThumbnail = layerThumbnailImage();
        QVERIFY(!disabledThumbnail.isNull());
        QVERIFY(enabledThumbnail != disabledThumbnail);
        int disabledRow = layerOneRow();
        QVERIFY(disabledRow >= 0);
        const QString disabledTooltip = list->item(disabledRow)->toolTip();
        QVERIFY2(disabledTooltip.contains(
                     QStringLiteral("máscara raster desativada"), Qt::CaseInsensitive),
                 qPrintable(QStringLiteral("Dica da camada desativada: [%1]")
                                .arg(disabledTooltip)));
        maskEnabled->setChecked(true);
        QTRY_VERIFY(w.document()->layer(1).maskEnabled);
        int enabledRow = layerOneRow();
        QVERIFY(enabledRow >= 0);
        QVERIFY(list->item(enabledRow)->toolTip().contains(
            QStringLiteral("máscara raster ativa"), Qt::CaseInsensitive));

        int row = layerOneRow();
        QVERIFY(row >= 0);
        QRect itemRect = list->visualItemRect(list->item(row));
        QVERIFY(itemRect.isValid());

        // A miniatura estreita à direita escolhe a máscara.
        QTest::mouseClick(list->viewport(), Qt::LeftButton, Qt::NoModifier,
                          itemRect.topLeft() + QPoint(64, itemRect.height() / 2));
        QTRY_VERIFY(w.canvas()->editingMask());
        QVERIFY(editMask->isChecked());
        QCOMPARE(w.document()->activeIndex(), 1);

        row = layerOneRow();
        QVERIFY(row >= 0);
        itemRect = list->visualItemRect(list->item(row));

        // A miniatura principal retorna a edição aos pixels da camada.
        QTest::mouseClick(list->viewport(), Qt::LeftButton, Qt::NoModifier,
                          itemRect.topLeft() + QPoint(28, itemRect.height() / 2));
        QTRY_VERIFY(!w.canvas()->editingMask());
        QVERIFY(!editMask->isChecked());
        QCOMPARE(w.document()->activeIndex(), 1);
    }

    void layerMaskCanBeAppliedFromLayerPanel()
    {
        MainWindow w;
        w.document()->reset(QSize(40, 30), Qt::white);
        QImage red(40, 30, QImage::Format_ARGB32_Premultiplied);
        red.fill(Qt::red);
        w.document()->replacePixels(1, w.document()->rect(), red,
                                    QStringLiteral("Camada vermelha"));
        QVERIFY(w.document()->addLayerMask(1));

        QImage mask = w.document()->layer(1).mask.copy();
        mask.fill(Qt::white);
        for (int y = 0; y < mask.height(); ++y) {
            for (int x = 20; x < mask.width(); ++x)
                mask.setPixelColor(x, y, Qt::black);
        }
        w.document()->replaceMaskPixels(1, w.document()->rect(), mask,
                                        QStringLiteral("Metade oculta"));

        auto *apply = w.findChild<QToolButton *>(QStringLiteral("applyLayerMaskButton"));
        auto *remove = w.findChild<QToolButton *>(QStringLiteral("removeLayerMaskButton"));
        QVERIFY(apply);
        QVERIFY(remove);
        QVERIFY(apply->isEnabled());
        const QImage before = w.document()->composite();

        apply->click();
        QVERIFY(w.document()->layer(1).mask.isNull());
        QCOMPARE(w.document()->composite(), before);
        QVERIFY(!apply->isEnabled());

        w.document()->undoStack()->undo();
        QVERIFY(!w.document()->layer(1).mask.isNull());
        QCOMPARE(w.document()->composite(), before);
        QVERIFY(apply->isEnabled());
    }

    void colorBalanceFilterPreviewsAndAppliesWithUndo()
    {
        MainWindow w;
        w.document()->reset(QSize(3, 1), Qt::white);
        QImage source(3, 1, QImage::Format_ARGB32_Premultiplied);
        source.setPixelColor(0, 0, QColor(20, 30, 40));
        source.setPixelColor(1, 0, QColor(120, 130, 140));
        source.setPixelColor(2, 0, QColor(235, 225, 215));
        w.document()->replacePixels(1, w.document()->rect(), source,
                                    QStringLiteral("Base de balanço"));
        QAction *balance = w.findChild<QAction *>(
            QStringLiteral("colorBalanceFilterAction"));
        QVERIFY(balance);

        QTimer::singleShot(0, [] {
            for (QWidget *widget : QApplication::topLevelWidgets()) {
                auto *dialog = qobject_cast<QDialog *>(widget);
                if (!dialog || dialog->windowTitle() != QStringLiteral("Balanço de cores"))
                    continue;
                auto *shadows = dialog->findChild<QSlider *>(
                    QStringLiteral("colorBalanceShadowsRedSlider"));
                auto *midtones = dialog->findChild<QSlider *>(
                    QStringLiteral("colorBalanceMidtonesGreenSlider"));
                auto *highlights = dialog->findChild<QSlider *>(
                    QStringLiteral("colorBalanceHighlightsBlueSlider"));
                auto *preserve = dialog->findChild<QCheckBox *>(
                    QStringLiteral("colorBalancePreserveLuminosity"));
                auto *buttons = dialog->findChild<QDialogButtonBox *>();
                if (shadows && midtones && highlights && preserve && buttons) {
                    shadows->setValue(80);
                    midtones->setValue(80);
                    highlights->setValue(-80);
                    preserve->setChecked(false);
                    buttons->button(QDialogButtonBox::Ok)->click();
                }
                return;
            }
        });

        const QImage before = w.document()->layer(1).image;
        balance->trigger();
        const QImage after = w.document()->layer(1).image;
        QVERIFY(after.pixelColor(0, 0).red() > before.pixelColor(0, 0).red());
        QVERIFY(after.pixelColor(1, 0).green() > before.pixelColor(1, 0).green());
        QVERIFY(after.pixelColor(2, 0).blue() < before.pixelColor(2, 0).blue());
        w.document()->undoStack()->undo();
        QCOMPARE(w.document()->layer(1).image, before);
    }

    void curvesFilterPreviewsAndAppliesWithUndo()
    {
        MainWindow w;
        w.document()->reset(QSize(4, 1), Qt::white);
        QImage source(4, 1, QImage::Format_ARGB32_Premultiplied);
        source.setPixelColor(0, 0, QColor(0, 30, 60));
        source.setPixelColor(1, 0, QColor(128, 40, 70));
        source.setPixelColor(2, 0, QColor(210, 80, 90));
        source.setPixelColor(3, 0, QColor(255, 255, 255, 0));
        w.document()->replacePixels(1, w.document()->rect(), source,
                                    QStringLiteral("Base de curvas"));

        QAction *curves = w.findChild<QAction *>(QStringLiteral("curvesFilterAction"));
        QVERIFY(curves);
        QTimer::singleShot(0, [] {
            for (QWidget *widget : QApplication::topLevelWidgets()) {
                auto *dialog = qobject_cast<QDialog *>(widget);
                if (!dialog || dialog->windowTitle() != QStringLiteral("Curvas"))
                    continue;
                auto *editor = dialog->findChild<CurveEditor *>(
                    QStringLiteral("curveEditor"));
                auto *channel = dialog->findChild<QComboBox *>(
                    QStringLiteral("curveChannelCombo"));
                auto *buttons = dialog->findChild<QDialogButtonBox *>();
                if (editor && channel && buttons) {
                    channel->setCurrentIndex(channel->findData(int(Filters::CurveChannel::Red)));
                    editor->setPoints({{0.0, 0.0}, {128.0, 220.0}, {255.0, 255.0}});
                    buttons->button(QDialogButtonBox::Ok)->click();
                }
                return;
            }
        });

        const QImage before = w.document()->layer(1).image;
        curves->trigger();
        const QImage after = w.document()->layer(1).image;
        QVERIFY(after.pixelColor(1, 0).red() > before.pixelColor(1, 0).red());
        QCOMPARE(after.pixelColor(1, 0).green(), before.pixelColor(1, 0).green());
        QCOMPARE(after.pixelColor(1, 0).blue(), before.pixelColor(1, 0).blue());
        QCOMPARE(after.pixelColor(3, 0).alpha(), 0);
        w.document()->undoStack()->undo();
        QCOMPARE(w.document()->layer(1).image, before);
    }

    void radialGradientRespectsSelectionBounds()
    {
        MainWindow w;
        w.document()->reset(QSize(120, 80), Qt::white);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.canvas()->fitToWindow();
        w.canvas()->setTool(Canvas::Tool::SelectRect);
        drag(w.canvas(), {20, 10}, {100, 70});
        QVERIFY(w.canvas()->hasSelection());

        w.canvas()->setColor(Qt::red);
        w.canvas()->setSecondaryColor(Qt::blue);
        w.canvas()->setGradientType(Canvas::GradientType::Radial);
        w.canvas()->setTool(Canvas::Tool::Gradient);
        drag(w.canvas(), {60, 40}, {90, 40});

        const QColor center = pixel(w, 60, 40);
        const QColor edge = pixel(w, 90, 40);
        QVERIFY(center.red() > 220 && center.blue() < 40);
        QVERIFY(edge.blue() > 220 && edge.red() < 40);
        QCOMPARE(pixel(w, 10, 40), QColor(Qt::white));
    }
};

QTEST_MAIN(UiTest)
#include "test_ui.moc"
