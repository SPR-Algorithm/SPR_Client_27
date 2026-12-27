#include <QtTest>

#include "widgets/GameResultWidget.h"

class TestGameResultWidget : public QObject {
  Q_OBJECT

private slots:
  void testEscapeDismissesResult() {
    GameResultWidget widget;
    QSignalSpy closed(&widget, &GameResultWidget::closeRequested);
    widget.show();
    QTest::keyClick(&widget, Qt::Key_Escape);
    QVERIFY(!widget.isVisible());
    QCOMPARE(closed.count(), 1);
    widget.dismissResult();
    QCOMPARE(closed.count(), 1);
  }

  void testVisibleCloseButtonDismissesResult() {
    GameResultWidget widget;
    auto *button = widget.findChild<QPushButton *>(QStringLiteral("dismissResultButton"));
    QVERIFY(button);
    QSignalSpy closed(&widget, &GameResultWidget::closeRequested);
    widget.show();
    QTest::mouseClick(button, Qt::LeftButton);
    QVERIFY(!widget.isVisible());
    QCOMPARE(closed.count(), 1);
  }

  void testReportStaysCenteredAndCloseButtonFitsTitleBar() {
    QWidget host;
    host.resize(1280, 720);
    GameResultWidget report(&host);
    report.hide();
    host.show();
    report.setResolutionViewport(host.size());
    report.setPlayVictoryOnShow(false);
    report.setDetailedStats({{"modern", true}});
    report.setGameData(1, 1, 2, "06:25");
    report.showResult(GameResultWidget::BlueWin);
    auto *backdrop = host.findChild<QWidget *>("resultBackdrop");
    auto *close = report.findChild<QPushButton *>("dismissResultButton");
    QVERIFY(backdrop && backdrop->isVisible() && close);
    QCOMPARE(backdrop->geometry(), host.rect());
    QCOMPARE(report.size(), QSize(800, 533));
    QCOMPARE(report.pos(), QPoint(240, 93));
    QVERIFY(report.rect().contains(close->geometry()));
    QVERIFY(close->geometry().bottom() < report.height() * 56 / 800);
    const auto original = report.geometry();
    report.setSettlementReason(QStringLiteral("控制度"));
    report.showResult(GameResultWidget::BlueWin);
    QTest::qWait(100);
    QCOMPARE(report.geometry(), original);
    QCOMPARE(report.displayedResult(), GameResultWidget::BlueWin);
    QTest::keyClick(&report, Qt::Key_Escape);
    QVERIFY(!report.isVisible());
    QVERIFY(!backdrop->isVisible());
  }

  void testScoreProportions_data() {
    QTest::addColumn<int>("red");
    QTest::addColumn<int>("blue");
    QTest::addColumn<double>("fraction");
    QTest::newRow("no-points") << 0 << 0 << 0.5;
    QTest::newRow("all-red") << 1 << 0 << 1.;
    QTest::newRow("all-blue") << 0 << 1 << 0.;
    QTest::newRow("even") << 1 << 1 << 0.5;
    QTest::newRow("two-to-one") << 2 << 1 << 2./3;
    QTest::newRow("one-to-two") << 1 << 2 << 1./3;
  }

  void testScoreProportions() {
    QFETCH(int, red);
    QFETCH(int, blue);
    QFETCH(double, fraction);
    GameResultWidget report;
    report.setGameData(red, blue, 3, "07:00");
    QImage image(report.size(), QImage::Format_ARGB32_Premultiplied);
    report.render(&image);
    // 沿总比分条中线采样，避开倾斜接缝。
    const int edge = 20 + qRound(1160 * fraction);
    int incorrect = 0;
    for (int x = 21; x < 1179; ++x) {
      if (qAbs(x-edge) <= 4) continue;
      const auto color = image.pixelColor(x,211);
      if ((x < edge) != (color.red() > color.blue())) ++incorrect;
    }
    QCOMPARE(incorrect, 0);
  }

  void testMirroredComparisonSharesScaleAndHandlesMissingValues() {
    GameResultWidget report;
    report.setDetailedStats({{"modern", true}, {"control", true},
                             {"redControl", 200}, {"blueControl", 100},
                             {"redDamage", 100}, {"blueDamage", 200},
                             {"redHealth", 80}, {"blueHealth", 80},
                             {"redKills", 0}, {"blueKills", 0}});
    report.setEnhancedGameStats(600, -1, 0, 500, -1, -1, 0, 0, {});
    QImage image(report.size(), QImage::Format_ARGB32_Premultiplied);
    report.render(&image);
    // 避开数值和差值列，在左右玻璃条的同一距离上检查填充与留空。
    auto filled = [&image](bool blue, int row, int distance) {
      constexpr int centerY[] = {284, 368, 452, 520, 588, 659};
      const QColor c = image.pixelColor(blue ? 1180-distance : 20+distance, centerY[row]);
      return blue ? c.blue()-c.red() > 45 : c.red()-c.blue() > 38;
    };
    for (bool blue : {false, true}) {
      QVERIFY(filled(blue, 0, 209));
      QVERIFY(filled(blue, 1, 209));
      QCOMPARE(filled(blue, 0, 342), !blue);
      QCOMPARE(filled(blue, 1, 342), blue);
      QVERIFY(!filled(blue, 2, 342)); // 缺一侧数据，无法比较
      QCOMPARE(filled(blue, 3, 342), blue);
      QVERIFY(filled(blue, 4, 342));
      QVERIFY(!filled(blue, 5, 342));
    }
  }

  void testKillsAndRuneArmsUseSeparateTallies() {
    GameResultWidget report;
    report.setDetailedStats({{"modern", true}, {"control", true},
                             {"redKills", 1}, {"blueKills", 6}});
    report.setEnhancedGameStats(0, 0, 0, 0, -1, -1, 3, 1, {});
    QImage image(report.size(), QImage::Format_ARGB32_Premultiplied);
    report.render(&image);
    // 沿计数行统计亮起的独立色段，不依赖具体段宽和组间距。
    auto segments = [&image](int y, bool blue) {
      int count = 0;
      bool previous = false;
      for (int x=238; x<495; ++x) {
        const auto c = image.pixelColor(blue ? 1199-x : x, y);
        const bool lit = blue ? c.blue()-c.red()>70 : c.red()-c.blue()>70;
        if (!previous && lit) ++count;
        previous = lit;
      }
      return count;
    };
    QCOMPARE(segments(659, false), 1);
    QCOMPARE(segments(659, true), 6);
    QCOMPARE(segments(717, false), 3);
    QCOMPARE(segments(717, true), 1);
  }

  void testVictorySoundEnabledByDefault() {
    GameResultWidget widget;
    QVERIFY(widget.playVictoryOnShow());
  }

  void testVictorySoundCanBeDisabledExplicitly() {
    GameResultWidget widget;
    widget.setPlayVictoryOnShow(false);
    QVERIFY(!widget.playVictoryOnShow());
  }

  void testResolutionScalingUsesArbitraryViewport() {
    GameResultWidget widget;

    widget.setResolutionViewport(QSize(1600, 1000));

    QCOMPARE(widget.size(), QSize(1000, 667));
    QCOMPARE(widget.resolutionViewport(), QSize(1600, 1000));
  }

  void testResolutionScalingUsesLimitingDimension() {
    GameResultWidget widget;

    widget.setResolutionViewport(QSize(3440, 1440));

    QCOMPARE(widget.size(), QSize(1600, 1067));
  }

  void testInvalidResolutionViewportFallsBackToBaseline() {
    GameResultWidget widget;
    widget.setResolutionViewport(QSize(2560, 1440));

    widget.setResolutionViewport(QSize());

    QCOMPARE(widget.size(), GameResultWidget::designSize());
    QCOMPARE(widget.resolutionViewport(), QSize(1920, 1080));
  }
};

QTEST_MAIN(TestGameResultWidget)
#include "test_game_result_widget.moc"
